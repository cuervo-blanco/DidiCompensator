#include "DidiCompensator/dsp/CrossCorrelator.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp {
namespace {
    // Private tuning. Each value and its literal type (float or double) is
    // part of the estimator's behaviour; change them only to retune.
    // referenceSampleRate, the analysis cadence and the fallback sample rate
    // are private CrossCorrelator members, shared with the header defaults.

    // Per-step factors (coherenceSmoothing, holdConfidenceDecay) are stated
    // per decay unit: this many samples at referenceSampleRate (2.67 ms), and
    // are raised to the elapsed step measured in that unit. Shares its value
    // with the analysis cadence but is a separate policy.
    constexpr double decayReferenceSamples = 128.0;

    // Analysis cadence.
    // Shortest pair quantum in samples at referenceSampleRate: with many
    // measured paths the one-pair-per-quantum sweep never runs faster than this.
    constexpr double minimumAnalysisQuantumSamples = 32.0;

    // Analysis window: Hamming times an exponential taper over the window.
    // Taper gain = windowTaperFloor + windowTaperDepth * exp(-windowTaperRate * progress),
    // progress 0..1 across the window (rate in 1/window length).
    constexpr float windowTaperFloor = 0.25f;
    constexpr float windowTaperDepth = 0.75f;
    constexpr float windowTaperRate = 3.5f;

    // GCC-PHAT and tonal estimation.
    // Float magnitude/energy/peak below which a value counts as silence (linear).
    constexpr float spectrumEpsilon = 1.0e-9f;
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

    // Waveform matching (aligned correlation and two-tap refinement).
    // Aligned correlation needs at least 1/minimumOverlapDivisor of the window.
    constexpr int minimumOverlapDivisor = 4;
    // Interpolation fraction (samples) below which the earlier sample is used as is.
    constexpr float interpolationSnapSamples = 1.0e-6f;
    // Correlation rounding tolerance: ties and "exact" integer matches.
    constexpr double correlationRoundingTolerance = 1.0e-12;
    // Two-tap fit: determinant <= ratio * aa * bb is singular (relative).
    constexpr double twoTapSingularityRatio = 1e-8;
    // Two-tap fit: summed tap gain below this (linear) is no match.
    constexpr double minimumTwoTapGain = 1e-9;
    // Two-tap fit: residual energy above this fraction of the target's is no match.
    constexpr double twoTapResidualRatio = 1e-8;

    // Local tracking around the committed lag inside the GCC stage.
    // Tracking radius = maxDelay / divisor, clamped to [minimum, maximum] (samples).
    constexpr int minimumTrackingRadiusSamples = 16;
    constexpr int maximumTrackingRadiusSamples = 48;
    constexpr int trackingRadiusDivisor = 64;
    // A local peak this fraction of the global one keeps the track (linear).
    constexpr float localPeakCompetitiveRatio = 0.30f;
    // A global jump needs this multiple of the local peak (linear).
    constexpr float jumpPeakStrengthRatio = 1.60f;
    // A global jump needs confidence >= max(minimum, floor + bias) (0..1).
    constexpr float jumpConfidenceBias = 0.20f;
    constexpr float minimumJumpConfidence = 0.55f;

    // Stabilization of committed lags and jump confirmation.
    // Change (samples) treated as no change at all.
    constexpr float unchangedLagToleranceSamples = 1.0e-6f;
    // Jump classes (samples at the running rate, not rescaled): up to
    // immediate is filtered without confirmation; larger jumps need more.
    constexpr float immediateJumpThresholdSamples = 6.0f;
    constexpr float mediumJumpThresholdSamples = 24.0f;
    constexpr float largeJumpThresholdSamples = 96.0f;
    // Confirmation weight per jump class; the far class takes a tracking
    // profile's full confirmationSeconds, the others a proportional share.
    // immediateJumpConfirmations is defensive (see getRequiredJumpConfirmations).
    constexpr int immediateJumpConfirmations = 1;
    constexpr int mediumJumpConfirmations = 2;
    constexpr int largeJumpConfirmations = 4;
    constexpr int farJumpConfirmations = 6;
    constexpr double fullConfirmationCount = static_cast<double>(farJumpConfirmations);
    // Pending proposals within this many samples at referenceSampleRate
    // (rescaled to the running rate) count as the same proposal.
    constexpr float pendingLagToleranceSamples = 10.0f;
    // |Aligned correlation| (0..1) thresholds for comparing old and new lags:
    // a pending lag above exact replaces an old lag that is no longer strong;
    // an old lag above strong survives any worse proposal; a jump below
    // minimumJump shares no audio; above convincing, a jump must improve the
    // fit by more than minimumJumpMatchImprovement.
    constexpr double exactWaveformMatch = 0.99999;
    constexpr double strongWaveformMatch = 0.95;
    constexpr double minimumJumpWaveformMatch = 0.5;
    constexpr double convincingWaveformMatch = 0.8;
    constexpr double minimumJumpMatchImprovement = 0.01;

    // Held estimates (see CrossCorrelator::heldConfidence).
    // Held confidence and coherence retention per decay unit (0..1).
    constexpr float holdConfidenceDecay = 0.85f;
    // A held estimate never reports more confidence than this (0..1).
    constexpr float maximumHeldConfidence = 0.99f;

    // Polarity and tonal fallback (aligned correlation, -1..1).
    // At or below: the aligned paths look polarity-inverted.
    constexpr float polarityInversionThreshold = -0.35f;
    // The tonal estimate replaces a GCC one weaker than weakGccCorrelation (or
    // inverted) when it is stronger than strongTonalCorrelation and beats the
    // GCC correlation by more than tonalCorrelationAdvantage; it keeps at
    // least tonalOverrideConfidenceScale of the GCC confidence.
    constexpr float weakGccCorrelation = 0.5f;
    constexpr float strongTonalCorrelation = 0.75f;
    constexpr float tonalCorrelationAdvantage = 0.25f;
    constexpr float tonalOverrideConfidenceScale = 0.85f;

    auto spectralMagnitude(const std::complex<float>& value) noexcept -> float
    {
        // Double intermediates cover the full finite float range without the
        // scaling branches of hypotf in the inner bin loops.
        const auto real = static_cast<double>(value.real());
        const auto imaginary = static_cast<double>(value.imag());
        return static_cast<float>(std::sqrt(real * real + imaginary * imaginary));
    }

    auto getRequiredJumpConfirmations(float jumpMagnitudeSamples) -> int
    {
        // Defensive: not reached through stabilizeLagEstimate, which handles
        // these jumps before asking for a count.
        if(jumpMagnitudeSamples <= immediateJumpThresholdSamples) {
            return immediateJumpConfirmations;
        }

        if(jumpMagnitudeSamples <= mediumJumpThresholdSamples) {
            return mediumJumpConfirmations;
        }

        if(jumpMagnitudeSamples <= largeJumpThresholdSamples) {
            return largeJumpConfirmations;
        }

        return farJumpConfirmations;
    }
} // namespace

void CrossCorrelator::initialize(double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : fallbackSampleRate;
}

void CrossCorrelator::prepare(int maximumWindowSize, int channelCount)
{
    inputChannelCount = std::max(1, channelCount);
    preparedChannelCount = inputChannelCount;
    preparedWindowSize = std::max(1, maximumWindowSize);
    analysisBuffer.prepare(inputChannelCount, preparedWindowSize);
    linearAnalysis.setSize(inputChannelCount, preparedWindowSize);
    windowWeights.resize(static_cast<size_t>(preparedWindowSize));
    correlationCurve.reserve(static_cast<size_t>(2 * preparedWindowSize + 1));

    pathStates.resize(static_cast<size_t>(inputChannelCount));

    fftSize = static_cast<int>(core::nextPowerOfTwo(static_cast<uint32_t>(preparedWindowSize * 2)));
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
    smoothedReferenceAutoPowerByChannel.assign(static_cast<size_t>(inputChannelCount),
                                               std::vector<float>(static_cast<size_t>(fftSize), 0.0f));
    smoothedTargetAutoPowerByChannel.assign(static_cast<size_t>(inputChannelCount),
                                            std::vector<float>(static_cast<size_t>(fftSize), 0.0f));
    smoothedCrossPowerByChannel.assign(
        static_cast<size_t>(inputChannelCount),
        std::vector<std::complex<float>>(static_cast<size_t>(fftSize), std::complex<float> {}));
}

void CrossCorrelator::setAnalysisSize(int newBlockSize, int windowSize, int channelCount)
{
    jassert(windowSize > 0 && windowSize <= preparedWindowSize && channelCount > 0
            && channelCount <= preparedChannelCount);
    if(windowSize <= 0 || windowSize > preparedWindowSize || channelCount <= 0 || channelCount > preparedChannelCount) {
        return;
    }
    blockSize = std::max(1, newBlockSize);
    inputChannelCount = channelCount;
    analysisWindowSize = windowSize;
    for(int sample = 0; sample < windowSize; ++sample) {
        const auto progress = windowSize > 1 ? static_cast<float>(sample) / static_cast<float>(windowSize - 1) : 0.0f;
        windowWeights[static_cast<size_t>(sample)] =
            (0.54f - 0.46f * std::cos(juce::MathConstants<float>::twoPi * progress))
            * (windowTaperFloor + windowTaperDepth * std::exp(-windowTaperRate * progress));
    }
    analysisBuffer.setWindowSize(windowSize);
    fftSize = static_cast<int>(core::nextPowerOfTwo(static_cast<uint32_t>(windowSize * 2)));
    fftOrder = static_cast<int>(core::log2Ceil(static_cast<uint32_t>(fftSize)));
    fft = fftPlans[static_cast<size_t>(fftOrder)].get();
    maxDelayInSamples = std::min(maxDelayInSamples, windowSize - 1);
    correlationCurve.resize(static_cast<size_t>(2 * maxDelayInSamples + 1));
    clear();
}

auto CrossCorrelator::getLinearSamples(int channel) noexcept -> const float*
{
    auto* samples = linearAnalysis.getWritePointer(channel);
    analysisBuffer.copyLinearBuffer(channel, samples);
    return samples;
}

void CrossCorrelator::setConfiguration(int reference,
                                       float thresholdDb,
                                       float confidence,
                                       TrackingResponse response) noexcept
{
    if(response != trackingResponse) {
        for(auto& path : pathStates)
            path.clearPendingEvidence();
        trackingResponse = response;
    }
    defaultReferenceChannel = reference;
    defaultAnalysisThresholdDb = thresholdDb;
    defaultMinimumConfidence = confidence;
}

void CrossCorrelator::clear()
{
    samplesSinceAnalysis = 0;
    nextAnalysisChannel = 0;
    estimatesLastAnalysis = 0;
    cachedReferenceSpectrum = -1;
    analysisBuffer.clear();
    for(int channel = 0; channel < inputChannelCount; ++channel)
        pathStates[static_cast<size_t>(channel)].clearAll();
    resetCoherenceState();
    lastReferenceChannel = -1;
}

void CrossCorrelator::enableAnalysisForChannel(int channel)
{
    jassert(channel >= 0 && channel < static_cast<int>(pathStates.size()));
    if(channel >= 0 && channel < static_cast<int>(pathStates.size()))
        pathStates[static_cast<size_t>(channel)].analysisEnabled = true;
}

void CrossCorrelator::disableAnalysisForChannel(int channel)
{
    jassert(channel >= 0 && channel < static_cast<int>(pathStates.size()));
    if(channel >= 0 && channel < static_cast<int>(pathStates.size()))
        pathStates[static_cast<size_t>(channel)].analysisEnabled = false;
}

void CrossCorrelator::pushBuffer(juce::AudioBuffer<float>* buffer)
{
    cachedReferenceSpectrum = -1;
    analysisBuffer.pushBuffer(buffer);
    if(buffer != nullptr) {
        const auto advance = [this, buffer](int samples) {
            return static_cast<int>(std::min<int64_t>(juce::roundToInt(sampleRate),
                                                      static_cast<int64_t>(samples) + buffer->getNumSamples()));
        };
        samplesSinceAnalysis = advance(samplesSinceAnalysis);
        for(int channel = 0; channel < inputChannelCount; ++channel) {
            auto& path = pathStates[static_cast<size_t>(channel)];
            path.samplesSinceEstimate = advance(path.samplesSinceEstimate);
        }
    }
}

void CrossCorrelator::invalidateTracking()
{
    // A new threshold/floor invalidates confidence, not the established timing.
    for(int channel = 0; channel < inputChannelCount; ++channel)
        pathStates[static_cast<size_t>(channel)].invalidateLock();
}

auto CrossCorrelator::clampReferenceChannel() const -> int
{
    const auto loadedValue = defaultReferenceChannel;
    const auto clampedChannel = juce::jlimit(0, std::max(0, inputChannelCount - 1), loadedValue);
    if(inputChannelCount > 0 && pathStates[static_cast<size_t>(clampedChannel)].analysisEnabled) {
        return clampedChannel;
    }

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(pathStates[static_cast<size_t>(channel)].analysisEnabled) {
            return channel;
        }
    }

    return clampedChannel;
}

auto CrossCorrelator::getCurrentAnalysisThreshold() const -> float
{
    const auto thresholdDb = defaultAnalysisThresholdDb;
    return juce::Decibels::decibelsToGain(processing::clampAnalysisThresholdDb(thresholdDb));
}

auto CrossCorrelator::getCurrentMinimumConfidence() const -> float
{
    return defaultMinimumConfidence;
}

auto CrossCorrelator::calculateRms(const float* samples, int numSamples) const -> float
{
    if(samples == nullptr || numSamples <= 0) {
        return 0.0f;
    }

    double sumSquares = 0.0;
    for(int sample = 0; sample < numSamples; ++sample) {
        const auto value = samples[sample];
        sumSquares += static_cast<double>(value) * static_cast<double>(value);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(numSamples)));
}

auto CrossCorrelator::sampleFromLinearBuffer(const float* samples, int numSamples, double sampleIndex) const -> float
{
    if(samples == nullptr || numSamples <= 0 || sampleIndex < 0.0
       || sampleIndex > static_cast<double>(numSamples - 1)) {
        return 0.0f;
    }

    const auto baseIndex = static_cast<int>(std::floor(sampleIndex));
    const auto nextIndex = std::min(baseIndex + 1, numSamples - 1);
    const auto fraction = static_cast<float>(sampleIndex - static_cast<double>(baseIndex));
    const auto firstSample = samples[baseIndex];

    if(fraction <= interpolationSnapSamples) {
        return firstSample;
    }

    return juce::jmap(fraction, firstSample, samples[nextIndex]);
}

auto CrossCorrelator::calculateAlignedCorrelation(const float* referenceSamples,
                                                  const float* targetSamples,
                                                  int numSamples,
                                                  float lagSamples) const -> double
{
    if(referenceSamples == nullptr || targetSamples == nullptr || numSamples <= 1) {
        return 0.0f;
    }

    double crossSum = 0.0;
    double referencePower = 0.0;
    double targetPower = 0.0;
    int overlapCount = 0;

    // Match the output stage: delay the earlier waveform, rather than advance
    // (and interpolate a second time) the already delayed waveform.
    const auto delay = std::abs(static_cast<double>(lagSamples));
    for(int sample = static_cast<int>(std::ceil(delay)); sample < numSamples; ++sample) {
        const auto referenceValue = lagSamples >= 0
                                        ? sampleFromLinearBuffer(referenceSamples, numSamples, sample - delay)
                                        : referenceSamples[sample];
        const auto targetValue =
            lagSamples < 0 ? sampleFromLinearBuffer(targetSamples, numSamples, sample - delay) : targetSamples[sample];
        crossSum += static_cast<double>(referenceValue) * static_cast<double>(targetValue);
        referencePower += static_cast<double>(referenceValue) * static_cast<double>(referenceValue);
        targetPower += static_cast<double>(targetValue) * static_cast<double>(targetValue);
        ++overlapCount;
    }

    const auto denominator = std::sqrt(referencePower * targetPower);
    if(overlapCount < numSamples / minimumOverlapDivisor || denominator <= spectrumEpsilon) {
        return 0.0f;
    }

    return juce::jlimit(-1.0, 1.0, crossSum / denominator);
}

auto CrossCorrelator::refineMatchingDelay(const float* reference, const float* target, float lag) const -> float
{
    const auto* early = lag >= 0 ? reference : target;
    const auto* late = lag >= 0 ? target : reference;
    const auto whole = static_cast<int>(std::floor(std::abs(lag)));
    double aa = 0, ab = 0, bb = 0, ay = 0, by = 0, yy = 0;
    for(int n = whole + 1; n < analysisWindowSize; ++n) {
        const double a = early[n - whole], b = early[n - whole - 1], y = late[n];
        aa += a * a;
        ab += a * b;
        bb += b * b;
        ay += a * y;
        by += b * y;
        yy += y * y;
    }
    const auto determinant = aa * bb - ab * ab;
    if(yy <= spectrumEpsilon || determinant <= twoTapSingularityRatio * aa * bb)
        return lag;

    // Fit y = gain * ((1-f) * a + f * b). Only a near-exact two-tap
    // match may override PHAT; do not fit coloration or silence as new timing.
    const auto aWeight = (ay * bb - by * ab) / determinant;
    const auto bWeight = (by * aa - ay * ab) / determinant;
    const auto gain = aWeight + bWeight;
    if(std::abs(gain) < minimumTwoTapGain)
        return lag;
    const auto fraction = bWeight / gain;
    const auto residual = yy - aWeight * ay - bWeight * by;
    if(! std::isfinite(fraction) || fraction < 0 || fraction > 1 || residual > yy * twoTapResidualRatio)
        return lag;
    return std::copysign(std::min(static_cast<float>(maxDelayInSamples), static_cast<float>(whole + fraction)), lag);
}

auto CrossCorrelator::estimateSubSampleOffset(const std::vector<float>& curve, int peakIndex) const -> float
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

void CrossCorrelator::resetCoherenceState()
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

void CrossCorrelator::resetTrackingState()
{
    for(int channel = 0; channel < inputChannelCount; ++channel)
        pathStates[static_cast<size_t>(channel)].clearTrack();
}

auto CrossCorrelator::decayOverAnalysisStep(float base) const -> float
{
    return static_cast<float>(std::pow(base, analysisStepSeconds * referenceSampleRate / decayReferenceSamples));
}

auto CrossCorrelator::heldConfidence(float previous, float floor) const -> float
{
    return std::min(maximumHeldConfidence, std::max(floor, previous * decayOverAnalysisStep(holdConfidenceDecay)));
}

auto CrossCorrelator::stabilizeLagEstimate(int targetChannel, const LagEstimate& incoming)
    -> CrossCorrelator::LagEstimate
{
    auto rawEstimate = incoming;
    if(targetChannel < 0 || targetChannel >= inputChannelCount) {
        return rawEstimate;
    }

    auto& path = pathStates[static_cast<size_t>(targetChannel)];
    const auto hasCommittedTrack = path.trackedLagInitialized;
    if(! hasCommittedTrack) {
        path.clearPendingEvidence();
        return rawEstimate;
    }

    const auto previousLag = path.committedLagSamples;
    const auto previousConfidence = path.confidence;
    const auto previousCoherence = path.coherence;
    auto& memory = path.trackingMemory;

    // PHAT peak contrast can vanish in a voiced syllable while a pending delay
    // still matches the new overlapping samples nearly exactly. This is fresh
    // waveform evidence, not credit for a held or disconnected observation.
    if(memory.observations() > 0) {
        const auto* reference = getLinearSamples(clampReferenceChannel());
        const auto* target = getLinearSamples(targetChannel);
        const auto pendingMatch =
            std::abs(calculateAlignedCorrelation(reference, target, analysisWindowSize, memory.proposal()));
        const auto oldMatch = std::abs(calculateAlignedCorrelation(reference, target, analysisWindowSize, previousLag));
        if(pendingMatch > exactWaveformMatch && oldMatch < strongWaveformMatch)
            rawEstimate = {memory.proposal(), memory.proposalConfidence(), rawEstimate.coherence, true, false};
    }

    // Unlike the GCC stage's holds, this hold decays coherence too, and never
    // below the fresh observation's.
    const auto holdPrevious = [&]() -> LagEstimate {
        return {.lagSamples = previousLag,
                .confidence = heldConfidence(previousConfidence, getCurrentMinimumConfidence()),
                .coherence =
                    std::max(previousCoherence * decayOverAnalysisStep(holdConfidenceDecay), rawEstimate.coherence),
                .valid = true,
                .held = true};
    };
    if(! rawEstimate.valid || rawEstimate.held || ! std::isfinite(rawEstimate.lagSamples)) {
        path.clearPendingEvidence();
        return holdPrevious();
    }

    if(std::abs(rawEstimate.lagSamples - previousLag) < unchangedLagToleranceSamples) {
        path.clearPendingEvidence();
        return rawEstimate;
    }

    // Windowed PHAT peaks can move on consonants even when the overlapping
    // waveforms still match. Evidence for a new delay must beat a strong old fit.
    const auto* reference = getLinearSamples(clampReferenceChannel());
    const auto* target = getLinearSamples(targetChannel);
    const auto previousMatch =
        std::abs(calculateAlignedCorrelation(reference, target, analysisWindowSize, previousLag));
    const auto proposedMatch =
        std::abs(calculateAlignedCorrelation(reference, target, analysisWindowSize, rawEstimate.lagSamples));
    const auto jumpMagnitude = std::abs(rawEstimate.lagSamples - previousLag);
    // Peak contrast alone is not proof of common audio. Repeating an unrelated
    // peak must not eventually pass the large-jump confirmation counter.
    if(jumpMagnitude > immediateJumpThresholdSamples && proposedMatch < minimumJumpWaveformMatch) {
        path.clearPendingEvidence();
        return holdPrevious();
    }
    if(previousMatch > strongWaveformMatch && proposedMatch + correlationRoundingTolerance < previousMatch) {
        path.clearPendingEvidence();
        // This is a fresh validation of the old timing, not an uncertain hold.
        return {previousLag, rawEstimate.confidence, rawEstimate.coherence, true, false};
    }

    // Periodic voices can support several equally strong delays. A different
    // peak needs to improve on an already convincing fit, not merely equal it.
    if(jumpMagnitude > immediateJumpThresholdSamples && previousMatch > convincingWaveformMatch
       && proposedMatch <= previousMatch + minimumJumpMatchImprovement) {
        path.clearPendingEvidence();
        return holdPrevious();
    }

    const auto profile = trackingProfile(trackingResponse);
    if(jumpMagnitude <= immediateJumpThresholdSamples) {
        auto filtered = rawEstimate;
        filtered.lagSamples = memory.filterSmallChange(rawEstimate.lagSamples, previousLag, profile.medianWidth);
        return filtered;
    }

    const auto required =
        profile.confirmationSeconds * getRequiredJumpConfirmations(jumpMagnitude) / fullConfirmationCount;
    if(! memory.confirm(rawEstimate.lagSamples,
                        analysisStepSeconds,
                        required,
                        pendingLagToleranceSamples * static_cast<float>(sampleRate / referenceSampleRate),
                        rawEstimate.confidence)) {
        return holdPrevious();
    }

    path.clearPendingEvidence();
    return rawEstimate;
}

auto CrossCorrelator::estimateLagFromDominantPhase() const -> CrossCorrelator::LagEstimate
{
    const auto maxPositiveBin = fftSize / 2;
    if(maxPositiveBin <= 1 || maxDelayInSamples <= 0) {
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

    return {juce::jlimit(static_cast<float>(-maxDelayInSamples), static_cast<float>(maxDelayInSamples), wrappedLag),
            static_cast<float>(confidence),
            static_cast<float>(confidence),
            confidence >= static_cast<double>(getCurrentMinimumConfidence())};
}

auto CrossCorrelator::estimateLagGccPhat(int referenceChannel, int targetChannel) -> CrossCorrelator::LagEstimate
{
    const auto timeCoherenceSmoothing = decayOverAnalysisStep(coherenceSmoothing);
    if(referenceChannel == targetChannel || analysisWindowSize <= 0 || fft == nullptr) {
        return {};
    }

    const auto* referenceSamples = getLinearSamples(referenceChannel);
    const auto* targetSamples = getLinearSamples(targetChannel);

    const auto threshold = getCurrentAnalysisThreshold();
    if(calculateRms(referenceSamples, analysisWindowSize) < threshold
       || calculateRms(targetSamples, analysisWindowSize) < threshold) {
        return {};
    }

    constexpr auto robustModeEnabled = true;
    const auto rebuildReference = cachedReferenceSpectrum != referenceChannel;
    if(rebuildReference)
        juce::FloatVectorOperations::clear(referenceFftData.get(), 2 * fftSize);
    juce::FloatVectorOperations::clear(targetFftData.get(), 2 * fftSize);
    juce::FloatVectorOperations::clear(correlationFftData.get(), 2 * fftSize);

    for(int sample = 0; sample < analysisWindowSize; ++sample) {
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

        if(targetChannel >= 0 && targetChannel < inputChannelCount) {
            auto& smoothedReferenceAutoPower = smoothedReferenceAutoPowerByChannel[static_cast<size_t>(targetChannel)];
            auto& smoothedTargetAutoPower = smoothedTargetAutoPowerByChannel[static_cast<size_t>(targetChannel)];
            auto& smoothedCrossPower = smoothedCrossPowerByChannel[static_cast<size_t>(targetChannel)];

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

            if(robustModeEnabled) {
                coherenceWeight = coherenceWeightFloor + (coherenceWeightDepth * clampedCoherence * clampedCoherence);
            }
        }

        const auto weighted = (crossPower / magnitude) * coherenceWeight;
        correlationFftData[2 * index] = weighted.real();
        correlationFftData[2 * index + 1] = weighted.imag();
    }

    const auto averageCoherence = coherenceWeightTotal > negligibleSpectralWeight
                                      ? static_cast<float>(coherenceWeightedSum / coherenceWeightTotal)
                                      : 0.0f;

    fft->performRealOnlyInverseTransform(correlationFftData.get());

    for(int lag = -maxDelayInSamples; lag <= maxDelayInSamples; ++lag) {
        const auto fftIndex = lag >= 0 ? lag : fftSize + lag;
        const auto value = std::abs(correlationFftData[static_cast<size_t>(fftIndex)]);
        correlationCurve[static_cast<size_t>(lag + maxDelayInSamples)] = value;
    }

    struct CorrelationCandidate {
        float lagSamples {0.0f};
        float bestValue {0.0f};
        float confidence {0.0f};
        int curveIndex {0};
        bool valid {false};
    };

    const auto minimumConfidence = getCurrentMinimumConfidence();
    const auto evaluateCandidate = [&](int startIndex, int endIndex) {
        CorrelationCandidate candidate;
        if(correlationCurve.empty()) {
            return candidate;
        }

        const auto curveSize = static_cast<int>(correlationCurve.size());
        startIndex = juce::jlimit(0, curveSize - 1, startIndex);
        endIndex = juce::jlimit(0, curveSize - 1, endIndex);
        if(startIndex > endIndex) {
            return candidate;
        }

        for(int index = startIndex; index <= endIndex; ++index) {
            const auto value = correlationCurve[static_cast<size_t>(index)];
            if(value > candidate.bestValue) {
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

        candidate.confidence = candidate.bestValue > spectrumEpsilon
                                   ? (candidate.bestValue - secondBestValue) / candidate.bestValue
                                   : 0.0f;
        const auto coarseLag = candidate.curveIndex - maxDelayInSamples;
        candidate.lagSamples =
            -(static_cast<float>(coarseLag) + estimateSubSampleOffset(correlationCurve, candidate.curveIndex));
        candidate.lagSamples = juce::jlimit(
            static_cast<float>(-maxDelayInSamples), static_cast<float>(maxDelayInSamples), candidate.lagSamples);
        candidate.valid = candidate.confidence >= minimumConfidence;
        return candidate;
    };

    auto selectedCandidate = evaluateCandidate(0, static_cast<int>(correlationCurve.size()) - 1);

    if(robustModeEnabled && targetChannel >= 0 && targetChannel < inputChannelCount
       && pathStates[static_cast<size_t>(targetChannel)].trackedLagInitialized
       && ! pathStates[static_cast<size_t>(targetChannel)].reacquiring) {
        const auto& path = pathStates[static_cast<size_t>(targetChannel)];
        const auto previousLag = path.committedLagSamples;
        const auto previousConfidence = path.confidence;
        const auto trackingRadius =
            juce::jlimit(minimumTrackingRadiusSamples,
                         maximumTrackingRadiusSamples,
                         std::max(minimumTrackingRadiusSamples, maxDelayInSamples / trackingRadiusDivisor));
        const auto trackedIndex = juce::jlimit(
            0, static_cast<int>(correlationCurve.size()) - 1, maxDelayInSamples - juce::roundToInt(previousLag));
        const auto localCandidate = evaluateCandidate(trackedIndex - trackingRadius, trackedIndex + trackingRadius);

        const auto globalNearTracked =
            selectedCandidate.bestValue > spectrumEpsilon
            && std::abs(selectedCandidate.lagSamples - previousLag) <= static_cast<float>(trackingRadius);
        const auto localCompetitive =
            localCandidate.bestValue > spectrumEpsilon
            && (selectedCandidate.bestValue <= spectrumEpsilon
                || localCandidate.bestValue >= (selectedCandidate.bestValue * localPeakCompetitiveRatio));
        const auto allowJump =
            selectedCandidate.valid
            && selectedCandidate.confidence >= std::max(minimumJumpConfidence, minimumConfidence + jumpConfidenceBias)
            && (localCandidate.bestValue <= spectrumEpsilon
                || selectedCandidate.bestValue >= (localCandidate.bestValue * jumpPeakStrengthRatio));

        if(globalNearTracked) {
            // Keep the normal solution when it already agrees with the current track.
        } else if(localCompetitive) {
            selectedCandidate = localCandidate;
            selectedCandidate.valid = true;
            selectedCandidate.confidence =
                std::max(localCandidate.confidence, heldConfidence(previousConfidence, minimumConfidence));
        } else if(! allowJump) {
            // Hold the committed lag; its coherence stays undecayed here.
            return {.lagSamples = previousLag,
                    .confidence = heldConfidence(previousConfidence, minimumConfidence),
                    .coherence = path.coherence,
                    .valid = true,
                    .held = true};
        }

        if(selectedCandidate.valid
           && std::abs(selectedCandidate.lagSamples - previousLag) <= static_cast<float>(trackingRadius)) {
            selectedCandidate.lagSamples =
                previousLag
                + (trackingProfile(trackingResponse).localBlend * (selectedCandidate.lagSamples - previousLag));
            selectedCandidate.lagSamples = juce::jlimit(static_cast<float>(-maxDelayInSamples),
                                                        static_cast<float>(maxDelayInSamples),
                                                        selectedCandidate.lagSamples);
        }
    }

    // Do not modulate an exact integer match with a biased fractional PHAT peak.
    // A genuinely fractional or coloured path keeps its fractional estimate.
    if(selectedCandidate.valid) {
        const auto integerLag = static_cast<float>(maxDelayInSamples - selectedCandidate.curveIndex);
        const auto integerMatch =
            std::abs(calculateAlignedCorrelation(referenceSamples, targetSamples, analysisWindowSize, integerLag));
        if(integerMatch >= 1.0 - correlationRoundingTolerance)
            selectedCandidate.lagSamples = integerLag;
        else
            selectedCandidate.lagSamples =
                refineMatchingDelay(referenceSamples, targetSamples, selectedCandidate.lagSamples);
    }

    const auto tonalEstimateBase = estimateLagFromDominantPhase();
    const auto tonalEstimate = LagEstimate {
        tonalEstimateBase.lagSamples, tonalEstimateBase.confidence, averageCoherence, tonalEstimateBase.valid};

    const auto gccEstimate = LagEstimate {
        selectedCandidate.lagSamples, selectedCandidate.confidence, averageCoherence, selectedCandidate.valid};
    if(gccEstimate.valid) {
        const auto gccAlignedCorrelation =
            calculateAlignedCorrelation(referenceSamples, targetSamples, analysisWindowSize, gccEstimate.lagSamples);

        if(tonalEstimate.valid) {
            const auto tonalAlignedCorrelation = calculateAlignedCorrelation(
                referenceSamples, targetSamples, analysisWindowSize, tonalEstimate.lagSamples);
            const auto gccLooksPhaseInverted = gccAlignedCorrelation <= polarityInversionThreshold;
            const auto gccLooksWeak = std::abs(gccAlignedCorrelation) < weakGccCorrelation;
            const auto tonalLooksStrong = tonalAlignedCorrelation > strongTonalCorrelation;
            const auto tonalLooksBetter = tonalAlignedCorrelation > (gccAlignedCorrelation + tonalCorrelationAdvantage);

            if((gccLooksPhaseInverted || gccLooksWeak) && tonalLooksStrong && tonalLooksBetter) {
                return {tonalEstimate.lagSamples,
                        std::max(tonalEstimate.confidence, gccEstimate.confidence * tonalOverrideConfidenceScale),
                        averageCoherence,
                        true};
            }
        }

        return gccEstimate;
    }

    if(tonalEstimate.valid) {
        return tonalEstimate;
    }

    if(robustModeEnabled && targetChannel >= 0 && targetChannel < inputChannelCount
       && pathStates[static_cast<size_t>(targetChannel)].trackedLagInitialized) {
        const auto& path = pathStates[static_cast<size_t>(targetChannel)];
        const auto previousLag = path.committedLagSamples;
        const auto previousConfidence = path.confidence;
        // Hold the committed lag; its coherence stays undecayed here too.
        return {.lagSamples = previousLag,
                .confidence = heldConfidence(previousConfidence, minimumConfidence),
                .coherence = path.coherence,
                .valid = true,
                .held = true};
    }

    return tonalEstimate.valid ? tonalEstimate : gccEstimate;
}

auto CrossCorrelator::estimateLagForChannel(int referenceChannel, int targetChannel, float* confidence) -> float
{
    const auto estimate = estimateLagGccPhat(referenceChannel, targetChannel);
    if(confidence != nullptr) {
        *confidence = estimate.confidence;
    }
    return estimate.lagSamples;
}

auto CrossCorrelator::getChannelAnalysisState(int channel) const -> ChannelAnalysisState
{
    if(channel < 0 || channel >= inputChannelCount)
        return {};
    const auto& path = pathStates[static_cast<size_t>(channel)];
    return {.trackedLagSamples = path.committedLagSamples,
            .confidence = path.confidence,
            .coherence = path.coherence,
            .rms = path.rms,
            .polarityCorrelation = path.polarityCorrelation,
            .signalPresent = path.signalDetected,
            .analysisEnabled = path.analysisEnabled,
            .estimateAccepted = path.estimateAccepted,
            .estimateHeld = path.estimateHeld,
            .potentialPolarityInversion = path.potentialPolarityInversion};
}

auto CrossCorrelator::isAnalysisPrimed() const noexcept -> bool
{
    return analysisBuffer.isPrimed();
}

auto CrossCorrelator::analyze() -> bool
{
    estimatesLastAnalysis = 0;
    if(inputChannelCount <= 0) {
        return false;
    }

    if(! analysisBuffer.isPrimed()) {
        samplesSinceAnalysis = 0;
        for(int channel = 0; channel < inputChannelCount; ++channel)
            pathStates[static_cast<size_t>(channel)].samplesSinceEstimate = 0;
        return false;
    }

    const auto referenceChannel = clampReferenceChannel();
    int measuredChannels = 0;
    for(int channel = 0; channel < inputChannelCount; ++channel)
        if(channel != referenceChannel && pathStates[static_cast<size_t>(channel)].analysisEnabled)
            ++measuredChannels;
    // At most one FFT pair per quantum. A stereo pair keeps its 2.67 ms cadence;
    // eight channels complete a sweep in 4.67 ms instead of bursting all seven
    // pairs into one short callback. Elapsed time is tracked separately per pair.
    const auto quantum = std::max(1,
                                  juce::roundToInt(sampleRate / referenceSampleRate
                                                   * std::max(minimumAnalysisQuantumSamples,
                                                              analysisCadenceSamples / std::max(1, measuredChannels))));
    if(samplesSinceAnalysis < quantum)
        return false;
    const auto elapsedSamples = samplesSinceAnalysis;
    auto remainingEstimates = std::min(measuredChannels, elapsedSamples / quantum);
    samplesSinceAnalysis = 0;

    const auto threshold = getCurrentAnalysisThreshold();
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        auto& path = pathStates[static_cast<size_t>(channel)];
        path.rms = calculateRms(getLinearSamples(channel), analysisWindowSize);
        path.signalDetected = path.rms >= threshold;
    }

    auto anyActiveAnalysisChannel = false;
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        anyActiveAnalysisChannel = anyActiveAnalysisChannel || pathStates[static_cast<size_t>(channel)].analysisEnabled;
    }

    if(! anyActiveAnalysisChannel) {
        for(int channel = 0; channel < inputChannelCount; ++channel)
            pathStates[static_cast<size_t>(channel)].clearTrack();
        return true;
    }

    if(referenceChannel != lastReferenceChannel) {
        resetTrackingState();
        resetCoherenceState();
        lastReferenceChannel = referenceChannel;
    }

    auto& reference = pathStates[static_cast<size_t>(referenceChannel)];
    reference.becomeReference();

    const auto* referenceSamples = getLinearSamples(referenceChannel);
    const auto referenceSignalPresent = reference.signalDetected;

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel == referenceChannel) {
            continue;
        }

        auto& path = pathStates[static_cast<size_t>(channel)];
        if(! path.analysisEnabled) {
            path.clearTrack();
            continue;
        }

        if(! referenceSignalPresent || ! path.signalDetected) {
            // Silence is not evidence that the microphones have moved to zero
            // separation. Keep timing, but withdraw all fresh-lock indicators.
            path.withdrawLock();
            continue;
        }
    }

    for(int visited = 0; visited < inputChannelCount && remainingEstimates > 0; ++visited) {
        const auto channel = nextAnalysisChannel;
        nextAnalysisChannel = (nextAnalysisChannel + 1) % inputChannelCount;
        // prepare() with fewer channels can leave the cursor past the last path.
        if(channel == referenceChannel || static_cast<size_t>(channel) >= pathStates.size()
           || ! pathStates[static_cast<size_t>(channel)].analysisEnabled)
            continue;
        auto& path = pathStates[static_cast<size_t>(channel)];
        --remainingEstimates;
        analysisStepSeconds = path.samplesSinceEstimate / sampleRate;
        path.samplesSinceEstimate = 0;
        if(! referenceSignalPresent || ! path.signalDetected)
            continue;

        ++estimatesLastAnalysis;
        const auto estimate = stabilizeLagEstimate(channel, estimateLagGccPhat(referenceChannel, channel));
        path.confidence = estimate.confidence;
        path.coherence = estimate.coherence;
        path.estimateAccepted = estimate.valid;
        path.estimateHeld = estimate.held;
        if(estimate.valid) {
            path.committedLagSamples = estimate.lagSamples;
            path.trackedLagInitialized = true;
            if(! estimate.held)
                path.reacquiring = false;

            const auto polarityCorrelation = calculateAlignedCorrelation(
                referenceSamples, getLinearSamples(channel), analysisWindowSize, estimate.lagSamples);
            path.polarityCorrelation = static_cast<float>(polarityCorrelation);
            path.potentialPolarityInversion = path.signalDetected && polarityCorrelation <= polarityInversionThreshold;
        } else {
            path.coherence = 0.0f;
            path.polarityCorrelation = 0.0f;
            path.potentialPolarityInversion = false;
        }
    }

    return true;
}
} // namespace didi_compensator::dsp
