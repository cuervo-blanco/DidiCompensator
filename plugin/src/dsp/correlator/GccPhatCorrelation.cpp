#include "DidiCompensator/dsp/correlator/GccPhatCorrelation.h"

#include "DidiCompensator/core/Utils.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp::correlator {
namespace {
    // Private tuning. Each value and its literal type (float or double) is
    // part of the estimator's behaviour; change them only to retune.

    // Analysis window: Hamming times an exponential taper over the window.
    // Taper gain = windowTaperFloor + windowTaperDepth * exp(-windowTaperRate * progress),
    // progress 0..1 across the window (rate in 1/window length).
    constexpr float windowTaperFloor = 0.25f;
    constexpr float windowTaperDepth = 0.75f;
    constexpr float windowTaperRate = 3.5f;

    // Coherence history retention per decay unit (0..1, higher = slower).
    constexpr float coherenceSmoothing = 0.85f;
    // PHAT bin weight = floor + depth * coherence^2: incoherent bins keep 12 %.
    constexpr float coherenceWeightFloor = 0.12f;
    constexpr float coherenceWeightDepth = 0.88f;
    // Spectral weight (summed magnitudes, their products, or one bin's float
    // magnitude promoted to double) treated as none; compared in double.
    constexpr double negligibleSpectralWeight = 1.0e-9;
    // Dominant-bin share of total spectral weight (0..1) needed for a tonal estimate.
    constexpr double minimumDominantBinShare = 1.0e-3;
    // Dominant-bin angular frequency (radians/sample) too low to unwrap a lag.
    constexpr double negligibleAngularFrequency = 1.0e-9;
    // Parabolic peak fit: curvature below which the peak is taken as flat.
    constexpr float negligibleCurvature = 1.0e-9f;
    // Lags (curve bins) either side of a peak excluded from its runner-up.
    constexpr int peakExclusionRadius = 1;

    auto spectralMagnitude(const std::complex<float>& value) noexcept -> float
    {
        // Double intermediates cover the full finite float range without the
        // scaling branches of hypotf in the inner bin loops.
        const auto real = static_cast<double>(value.real());
        const auto imaginary = static_cast<double>(value.imag());
        return static_cast<float>(std::sqrt(real * real + imaginary * imaginary));
    }

    auto estimateSubSampleOffset(const std::vector<float>& curve, int peakIndex) -> float
    {
        if(peakIndex <= 0 || peakIndex >= static_cast<int>(curve.size()) - 1) {
            return 0.0f;
        }

        const auto left = curve[static_cast<size_t>(peakIndex - 1)];
        const auto center = curve[static_cast<size_t>(peakIndex)];
        const auto right = curve[static_cast<size_t>(peakIndex + 1)];

        const auto denominator = 2.0f * (left - (2.0f * center) + right);
        if(std::abs(denominator) < negligibleCurvature) {
            return 0.0f;
        }

        return juce::jlimit(-1.0f, 1.0f, (left - right) / denominator);
    }
} // namespace

void GccPhatCorrelation::prepare(int maximumWindowSize, int channelCount)
{
    windowWeights.resize(static_cast<size_t>(maximumWindowSize));
    correlationCurve.reserve(static_cast<size_t>(2 * maximumWindowSize + 1));

    fftSize = static_cast<int>(core::nextPowerOfTwo(static_cast<uint32_t>(maximumWindowSize * 2)));
    fftOrder = static_cast<int>(core::log2Ceil(static_cast<uint32_t>(fftSize)));
    fftPlans.clear();
    fftPlans.resize(static_cast<size_t>(fftOrder + 1));
    for(int order = 1; order <= fftOrder; ++order) {
        fftPlans[static_cast<size_t>(order)] = std::make_unique<juce::dsp::FFT>(order);
    }
    fft = nullptr;

    referenceFftData.allocate(static_cast<size_t>(2 * fftSize), true);
    targetFftData.allocate(static_cast<size_t>(2 * fftSize), true);
    correlationFftData.allocate(static_cast<size_t>(2 * fftSize), true);
    referenceSpectrum.allocate(static_cast<size_t>(fftSize), true);
    targetSpectrum.allocate(static_cast<size_t>(fftSize), true);
    smoothedReferenceAutoPowerByChannel.assign(static_cast<size_t>(channelCount),
                                               std::vector<float>(static_cast<size_t>(fftSize), 0.0f));
    smoothedTargetAutoPowerByChannel.assign(static_cast<size_t>(channelCount),
                                            std::vector<float>(static_cast<size_t>(fftSize), 0.0f));
    smoothedCrossPowerByChannel.assign(
        static_cast<size_t>(channelCount),
        std::vector<std::complex<float>>(static_cast<size_t>(fftSize), std::complex<float> {}));
}

void GccPhatCorrelation::setWindowSize(int newWindowSize, int maxDelaySamples)
{
    windowSize = newWindowSize;
    for(int sample = 0; sample < windowSize; ++sample) {
        const auto progress = windowSize > 1 ? static_cast<float>(sample) / static_cast<float>(windowSize - 1) : 0.0f;
        windowWeights[static_cast<size_t>(sample)] =
            (0.54f - 0.46f * std::cos(juce::MathConstants<float>::twoPi * progress))
            * (windowTaperFloor + windowTaperDepth * std::exp(-windowTaperRate * progress));
    }
    fftSize = static_cast<int>(core::nextPowerOfTwo(static_cast<uint32_t>(windowSize * 2)));
    fftOrder = static_cast<int>(core::log2Ceil(static_cast<uint32_t>(fftSize)));
    fft = fftPlans[static_cast<size_t>(fftOrder)].get();
    correlationCurve.resize(static_cast<size_t>(2 * maxDelaySamples + 1));
}

void GccPhatCorrelation::resetCoherence()
{
    for(auto& powerCurve : smoothedReferenceAutoPowerByChannel) {
        std::fill(powerCurve.begin(), powerCurve.end(), 0.0f);
    }

    for(auto& powerCurve : smoothedTargetAutoPowerByChannel) {
        std::fill(powerCurve.begin(), powerCurve.end(), 0.0f);
    }

    for(auto& spectrumCurve : smoothedCrossPowerByChannel) {
        std::fill(spectrumCurve.begin(), spectrumCurve.end(), std::complex<float> {});
    }
}

auto GccPhatCorrelation::correlate(int referenceChannel,
                                   const float* referenceSamples,
                                   const float* targetSamples,
                                   int coherenceChannel,
                                   double stepSeconds,
                                   int maxDelaySamples) -> float
{
    const auto timeCoherenceSmoothing = decayOverStep(coherenceSmoothing, stepSeconds);
    const auto rebuildReference = cachedReferenceSpectrum != referenceChannel;
    if(rebuildReference)
        juce::FloatVectorOperations::clear(referenceFftData.get(), 2 * fftSize);
    juce::FloatVectorOperations::clear(targetFftData.get(), 2 * fftSize);
    juce::FloatVectorOperations::clear(correlationFftData.get(), 2 * fftSize);

    for(int sample = 0; sample < windowSize; ++sample) {
        const auto index = static_cast<size_t>(sample);
        const auto window = windowWeights[index];
        if(rebuildReference)
            referenceFftData[index] = referenceSamples[sample] * window;
        targetFftData[index] = targetSamples[sample] * window;
    }
    if(rebuildReference) {
        fft->performRealOnlyForwardTransform(referenceFftData.get(), true);
        cachedReferenceSpectrum = referenceChannel;
    }
    fft->performRealOnlyForwardTransform(targetFftData.get(), true);

    // Coherence histories exist only for measured paths.
    const auto tracksCoherence = coherenceChannel >= 0;
    const auto historyIndex = static_cast<size_t>(tracksCoherence ? coherenceChannel : 0);
    auto* smoothedReferenceAutoPower =
        tracksCoherence ? smoothedReferenceAutoPowerByChannel[historyIndex].data() : nullptr;
    auto* smoothedTargetAutoPower = tracksCoherence ? smoothedTargetAutoPowerByChannel[historyIndex].data() : nullptr;
    auto* smoothedCrossPower = tracksCoherence ? smoothedCrossPowerByChannel[historyIndex].data() : nullptr;

    double coherenceWeightedSum = 0.0;
    double coherenceWeightTotal = 0.0;

    // Real transforms need only the independent half-spectrum. JUCE's inverse
    // reconstructs the conjugate bins; no complex FFT of redundant data is needed.
    for(int bin = 0; bin <= fftSize / 2; ++bin) {
        const auto index = static_cast<size_t>(bin);
        const auto mirrored = bin > 0 && bin < fftSize / 2;
        const auto multiplicity = mirrored ? 2.0 : 1.0;
        if(rebuildReference)
            referenceSpectrum[index] = {referenceFftData[2 * index], referenceFftData[2 * index + 1]};
        targetSpectrum[index] = {targetFftData[2 * index], targetFftData[2 * index + 1]};
        const auto crossPower = referenceSpectrum[index] * std::conj(targetSpectrum[index]);
        const auto magnitude = spectralMagnitude(crossPower);
        if(magnitude <= spectrumEpsilon) {
            continue;
        }

        auto coherenceWeight = 1.0f;
        auto clampedCoherence = 0.0f;

        if(tracksCoherence) {
            const auto referencePower = std::norm(referenceSpectrum[index]);
            const auto targetPower = std::norm(targetSpectrum[index]);

            smoothedReferenceAutoPower[index] = (timeCoherenceSmoothing * smoothedReferenceAutoPower[index])
                                                + ((1.0f - timeCoherenceSmoothing) * referencePower);
            smoothedTargetAutoPower[index] = (timeCoherenceSmoothing * smoothedTargetAutoPower[index])
                                             + ((1.0f - timeCoherenceSmoothing) * targetPower);
            smoothedCrossPower[index] =
                (timeCoherenceSmoothing * smoothedCrossPower[index]) + ((1.0f - timeCoherenceSmoothing) * crossPower);

            const auto denominator = smoothedReferenceAutoPower[index] * smoothedTargetAutoPower[index];
            const auto coherence =
                denominator > spectrumEpsilon ? std::norm(smoothedCrossPower[index]) / denominator : 0.0f;
            clampedCoherence = juce::jlimit(0.0f, 1.0f, coherence);
            coherenceWeightedSum +=
                multiplicity * static_cast<double>(clampedCoherence) * static_cast<double>(magnitude);
            coherenceWeightTotal += multiplicity * static_cast<double>(magnitude);

            coherenceWeight = coherenceWeightFloor + (coherenceWeightDepth * clampedCoherence * clampedCoherence);
        }

        const auto weighted = (crossPower / magnitude) * coherenceWeight;
        correlationFftData[2 * index] = weighted.real();
        correlationFftData[2 * index + 1] = weighted.imag();
    }

    const auto averageCoherence = coherenceWeightTotal > negligibleSpectralWeight
                                      ? static_cast<float>(coherenceWeightedSum / coherenceWeightTotal)
                                      : 0.0f;

    fft->performRealOnlyInverseTransform(correlationFftData.get());

    for(int lag = -maxDelaySamples; lag <= maxDelaySamples; ++lag) {
        const auto fftIndex = lag >= 0 ? lag : fftSize + lag;
        const auto value = std::abs(correlationFftData[static_cast<size_t>(fftIndex)]);
        correlationCurve[static_cast<size_t>(lag + maxDelaySamples)] = value;
    }

    return averageCoherence;
}

auto GccPhatCorrelation::findPeak(int startIndex, int endIndex, int maxDelaySamples, float minimumConfidence) const
    -> CorrelationPeak
{
    CorrelationPeak candidate;
    if(correlationCurve.empty()) {
        return candidate;
    }

    const auto curveSize = static_cast<int>(correlationCurve.size());
    startIndex = juce::jlimit(0, curveSize - 1, startIndex);
    endIndex = juce::jlimit(0, curveSize - 1, endIndex);
    if(startIndex > endIndex) {
        return candidate;
    }

    // A new maximum is rare across a curve: keep the scan a predictable branch,
    // not a select chained through every element.
    for(int index = startIndex; index <= endIndex; ++index) {
        const auto value = correlationCurve[static_cast<size_t>(index)];
        if(value > candidate.bestValue) [[unlikely]] {
            candidate.bestValue = value;
            candidate.curveIndex = index;
        }
    }

    if(candidate.bestValue <= spectrumEpsilon) {
        return candidate;
    }

    auto secondBestValue = 0.0f;
    for(int index = 0; index < curveSize; ++index) {
        if(std::abs(index - candidate.curveIndex) <= peakExclusionRadius) {
            continue;
        }

        secondBestValue = std::max(secondBestValue, correlationCurve[static_cast<size_t>(index)]);
    }

    candidate.confidence =
        candidate.bestValue > spectrumEpsilon ? (candidate.bestValue - secondBestValue) / candidate.bestValue : 0.0f;
    const auto coarseLag = candidate.curveIndex - maxDelaySamples;
    candidate.lagSamples =
        -(static_cast<float>(coarseLag) + estimateSubSampleOffset(correlationCurve, candidate.curveIndex));
    candidate.lagSamples =
        juce::jlimit(static_cast<float>(-maxDelaySamples), static_cast<float>(maxDelaySamples), candidate.lagSamples);
    candidate.valid = candidate.confidence >= minimumConfidence;
    return candidate;
}

auto GccPhatCorrelation::estimateFromDominantPhase(int maxDelaySamples, float minimumConfidence) const -> LagEstimate
{
    const auto maxPositiveBin = fftSize / 2;
    if(maxPositiveBin <= 1 || maxDelaySamples <= 0) {
        return {};
    }

    double totalWeight = 0.0;
    double dominantWeight = 0.0;
    int dominantBin = 0;

    for(int bin = 1; bin < maxPositiveBin; ++bin) {
        const auto weight = static_cast<double>(spectralMagnitude(referenceSpectrum[static_cast<size_t>(bin)]))
                            * static_cast<double>(spectralMagnitude(targetSpectrum[static_cast<size_t>(bin)]));
        totalWeight += weight;
        if(weight > dominantWeight) {
            dominantWeight = weight;
            dominantBin = bin;
        }
    }

    if(dominantBin <= 0 || dominantWeight <= negligibleSpectralWeight || totalWeight <= negligibleSpectralWeight) {
        return {};
    }

    const auto crossPower = referenceSpectrum[static_cast<size_t>(dominantBin)]
                            * std::conj(targetSpectrum[static_cast<size_t>(dominantBin)]);
    const auto confidence = dominantWeight / totalWeight;
    if(spectralMagnitude(crossPower) <= negligibleSpectralWeight || confidence <= minimumDominantBinShare) {
        return {};
    }

    const auto angularFrequency =
        (juce::MathConstants<double>::twoPi * static_cast<double>(dominantBin)) / static_cast<double>(fftSize);
    if(angularFrequency <= negligibleAngularFrequency) {
        return {};
    }

    const auto phase = std::atan2(static_cast<double>(crossPower.imag()), static_cast<double>(crossPower.real()));
    const auto wrappedLag = static_cast<float>(phase / angularFrequency);

    return {juce::jlimit(static_cast<float>(-maxDelaySamples), static_cast<float>(maxDelaySamples), wrappedLag),
            static_cast<float>(confidence),
            static_cast<float>(confidence),
            confidence >= static_cast<double>(minimumConfidence)};
}
} // namespace didi_compensator::dsp::correlator
