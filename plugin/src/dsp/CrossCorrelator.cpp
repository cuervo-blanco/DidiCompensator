#include "DidiCompensator/dsp/CrossCorrelator.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp {
namespace {
    constexpr float spectrumEpsilon = 1.0e-9f;
    constexpr float minimumAnalysisThresholdDb = -96.0f;
    constexpr float coherenceSmoothing = 0.85f;
    constexpr float polarityInversionThreshold = -0.35f;
    constexpr float localPeakCompetitiveRatio = 0.30f;
    constexpr float jumpPeakStrengthRatio = 1.60f;
    constexpr float jumpConfidenceBias = 0.20f;
    constexpr float minimumJumpConfidence = 0.55f;
    constexpr float holdConfidenceDecay = 0.85f;
    constexpr float immediateJumpThresholdSamples = 6.0f;
    constexpr float pendingLagToleranceSamples = 10.0f;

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
        if(jumpMagnitudeSamples <= immediateJumpThresholdSamples) {
            return 1;
        }

        if(jumpMagnitudeSamples <= 24.0f) {
            return 2;
        }

        if(jumpMagnitudeSamples <= 96.0f) {
            return 4;
        }

        return 6;
    }
} // namespace

void CrossCorrelator::initialize(double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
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

    activeChannelsForAnalysis.resize(inputChannelCount);
    committedLagSamples.resize(inputChannelCount);
    lastConfidenceByChannel.resize(inputChannelCount);
    lastCoherenceByChannel.resize(inputChannelCount);
    lastRmsByChannel.resize(inputChannelCount);
    lastPolarityCorrelationByChannel.resize(inputChannelCount);
    trackingMemoryByChannel.resize(static_cast<size_t>(inputChannelCount));
    samplesSinceEstimateByChannel.resize(inputChannelCount);
    signalDetectedByChannel.resize(inputChannelCount);
    acceptedEstimateByChannel.resize(inputChannelCount);
    heldEstimateByChannel.resize(inputChannelCount);
    potentialPolarityInversionByChannel.resize(inputChannelCount);
    trackedLagInitializedByChannel.resize(inputChannelCount);
    reacquiringByChannel.resize(inputChannelCount);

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
            * (0.25f + 0.75f * std::exp(-3.5f * progress));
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
        for(auto& memory : trackingMemoryByChannel)
            memory.reset();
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
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        activeChannelsForAnalysis.set(channel, false);
        committedLagSamples.set(channel, 0.0f);
        lastConfidenceByChannel.set(channel, 0.0f);
        lastCoherenceByChannel.set(channel, 0.0f);
        lastRmsByChannel.set(channel, 0.0f);
        lastPolarityCorrelationByChannel.set(channel, 0.0f);
        clearPendingLagState(channel);
        samplesSinceEstimateByChannel.set(channel, 0);
        signalDetectedByChannel.set(channel, false);
        acceptedEstimateByChannel.set(channel, false);
        heldEstimateByChannel.set(channel, false);
        potentialPolarityInversionByChannel.set(channel, false);
        trackedLagInitializedByChannel.set(channel, false);
        reacquiringByChannel.set(channel, false);
    }
    resetCoherenceState();
    lastReferenceChannel = -1;
}

void CrossCorrelator::enableAnalysisForChannel(int channel)
{
    activeChannelsForAnalysis.set(channel, true);
}

void CrossCorrelator::disableAnalysisForChannel(int channel)
{
    activeChannelsForAnalysis.set(channel, false);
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
        for(int channel = 0; channel < inputChannelCount; ++channel)
            samplesSinceEstimateByChannel.set(channel, advance(samplesSinceEstimateByChannel[channel]));
    }
}

void CrossCorrelator::invalidateTracking()
{
    // A new threshold/floor invalidates confidence, not the established timing.
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        clearPendingLagState(channel);
        lastConfidenceByChannel.set(channel, 0.0f);
        lastCoherenceByChannel.set(channel, 0.0f);
        acceptedEstimateByChannel.set(channel, false);
        heldEstimateByChannel.set(channel, false);
        reacquiringByChannel.set(channel, true);
    }
}

auto CrossCorrelator::getActiveChannelsForAnalysis() const -> const juce::Array<bool>&
{
    return activeChannelsForAnalysis;
}

auto CrossCorrelator::clampReferenceChannel() const -> int
{
    const auto loadedValue = defaultReferenceChannel;
    const auto clampedChannel = juce::jlimit(0, std::max(0, inputChannelCount - 1), loadedValue);
    if(inputChannelCount > 0 && activeChannelsForAnalysis.getUnchecked(clampedChannel)) {
        return clampedChannel;
    }

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(activeChannelsForAnalysis.getUnchecked(channel)) {
            return channel;
        }
    }

    return clampedChannel;
}

auto CrossCorrelator::getCurrentAnalysisThreshold() const -> float
{
    const auto thresholdDb = defaultAnalysisThresholdDb;
    return juce::Decibels::decibelsToGain(juce::jlimit(minimumAnalysisThresholdDb, 0.0f, thresholdDb));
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

    if(fraction <= 1.0e-6f) {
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
    if(overlapCount < numSamples / 4 || denominator <= spectrumEpsilon) {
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
    if(yy <= spectrumEpsilon || determinant <= 1e-8 * aa * bb)
        return lag;

    // Fit y = gain * ((1-f) * a + f * b). Only a near-exact two-tap
    // match may override PHAT; do not fit coloration or silence as new timing.
    const auto aWeight = (ay * bb - by * ab) / determinant;
    const auto bWeight = (by * aa - ay * ab) / determinant;
    const auto gain = aWeight + bWeight;
    if(std::abs(gain) < 1e-9)
        return lag;
    const auto fraction = bWeight / gain;
    const auto residual = yy - aWeight * ay - bWeight * by;
    if(! std::isfinite(fraction) || fraction < 0 || fraction > 1 || residual > yy * 1e-8)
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
    if(std::abs(denominator) < 1.0e-9f) {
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
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        trackedLagInitializedByChannel.set(channel, false);
        reacquiringByChannel.set(channel, false);
        acceptedEstimateByChannel.set(channel, false);
        heldEstimateByChannel.set(channel, false);
        lastConfidenceByChannel.set(channel, 0.0f);
        lastCoherenceByChannel.set(channel, 0.0f);
        lastPolarityCorrelationByChannel.set(channel, 0.0f);
        potentialPolarityInversionByChannel.set(channel, false);
        committedLagSamples.set(channel, 0.0f);
        clearPendingLagState(channel);
    }
}

void CrossCorrelator::clearPendingLagState(int channel)
{
    if(channel < 0 || channel >= inputChannelCount) {
        return;
    }

    trackingMemoryByChannel[static_cast<size_t>(channel)].reset();
}

auto CrossCorrelator::stabilizeLagEstimate(int targetChannel, const LagEstimate& incoming)
    -> CrossCorrelator::LagEstimate
{
    auto rawEstimate = incoming;
    if(targetChannel < 0 || targetChannel >= inputChannelCount) {
        return rawEstimate;
    }

    const auto hasCommittedTrack = trackedLagInitializedByChannel.getUnchecked(targetChannel);
    if(! hasCommittedTrack) {
        clearPendingLagState(targetChannel);
        return rawEstimate;
    }

    const auto previousLag = committedLagSamples.getUnchecked(targetChannel);
    const auto previousConfidence = lastConfidenceByChannel.getUnchecked(targetChannel);
    const auto previousCoherence = lastCoherenceByChannel.getUnchecked(targetChannel);
    auto& memory = trackingMemoryByChannel[static_cast<size_t>(targetChannel)];

    // PHAT peak contrast can vanish in a voiced syllable while a pending delay
    // still matches the new overlapping samples nearly exactly. This is fresh
    // waveform evidence, not credit for a held or disconnected observation.
    if(memory.observations() > 0) {
        const auto* reference = getLinearSamples(clampReferenceChannel());
        const auto* target = getLinearSamples(targetChannel);
        const auto pendingMatch =
            std::abs(calculateAlignedCorrelation(reference, target, analysisWindowSize, memory.proposal()));
        const auto oldMatch = std::abs(calculateAlignedCorrelation(reference, target, analysisWindowSize, previousLag));
        if(pendingMatch > 0.99999 && oldMatch < 0.95)
            rawEstimate = {memory.proposal(), memory.proposalConfidence(), rawEstimate.coherence, true, false};
    }

    const auto holdPrevious = [&]() -> LagEstimate {
        return {.lagSamples = previousLag,
                .confidence = std::min(0.99f,
                                       std::max(getCurrentMinimumConfidence(),
                                                previousConfidence
                                                    * static_cast<float>(std::pow(
                                                        holdConfidenceDecay, analysisStepSeconds * 48000.0 / 128.0)))),
                .coherence = std::max(
                    previousCoherence
                        * static_cast<float>(std::pow(holdConfidenceDecay, analysisStepSeconds * 48000.0 / 128.0)),
                    rawEstimate.coherence),
                .valid = true,
                .held = true};
    };
    if(! rawEstimate.valid || rawEstimate.held || ! std::isfinite(rawEstimate.lagSamples)) {
        clearPendingLagState(targetChannel);
        return holdPrevious();
    }

    if(std::abs(rawEstimate.lagSamples - previousLag) < 1.0e-6f) {
        clearPendingLagState(targetChannel);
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
    if(jumpMagnitude > immediateJumpThresholdSamples && proposedMatch < 0.5) {
        clearPendingLagState(targetChannel);
        return holdPrevious();
    }
    if(previousMatch > 0.95 && proposedMatch + 1.0e-12 < previousMatch) {
        clearPendingLagState(targetChannel);
        // This is a fresh validation of the old timing, not an uncertain hold.
        return {previousLag, rawEstimate.confidence, rawEstimate.coherence, true, false};
    }

    // Periodic voices can support several equally strong delays. A different
    // peak needs to improve on an already convincing fit, not merely equal it.
    if(jumpMagnitude > immediateJumpThresholdSamples && previousMatch > 0.8 && proposedMatch <= previousMatch + 0.01) {
        clearPendingLagState(targetChannel);
        return holdPrevious();
    }

    const auto profile = trackingProfile(trackingResponse);
    if(jumpMagnitude <= immediateJumpThresholdSamples) {
        auto filtered = rawEstimate;
        filtered.lagSamples = memory.filterSmallChange(rawEstimate.lagSamples, previousLag, profile.medianWidth);
        return filtered;
    }

    const auto required = profile.confirmationSeconds * getRequiredJumpConfirmations(jumpMagnitude) / 6.0;
    if(! memory.confirm(rawEstimate.lagSamples,
                        analysisStepSeconds,
                        required,
                        pendingLagToleranceSamples * static_cast<float>(sampleRate / 48000.0),
                        rawEstimate.confidence)) {
        return holdPrevious();
    }

    clearPendingLagState(targetChannel);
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

    if(dominantBin <= 0 || dominantWeight <= 1.0e-9 || totalWeight <= 1.0e-9) {
        return {};
    }

    const auto crossPower = referenceSpectrum[static_cast<size_t>(dominantBin)]
                            * std::conj(targetSpectrum[static_cast<size_t>(dominantBin)]);
    const auto confidence = dominantWeight / totalWeight;
    if(spectralMagnitude(crossPower) <= 1.0e-9 || confidence <= 1.0e-3) {
        return {};
    }

    const auto angularFrequency =
        (juce::MathConstants<double>::twoPi * static_cast<double>(dominantBin)) / static_cast<double>(fftSize);
    if(angularFrequency <= 1.0e-9) {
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
    const auto timeCoherenceSmoothing =
        static_cast<float>(std::pow(coherenceSmoothing, analysisStepSeconds * 48000.0 / 128.0));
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
                coherenceWeight = 0.12f + (0.88f * clampedCoherence * clampedCoherence);
            }
        }

        const auto weighted = (crossPower / magnitude) * coherenceWeight;
        correlationFftData[2 * index] = weighted.real();
        correlationFftData[2 * index + 1] = weighted.imag();
    }

    const auto averageCoherence =
        coherenceWeightTotal > 1.0e-9 ? static_cast<float>(coherenceWeightedSum / coherenceWeightTotal) : 0.0f;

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
            if(std::abs(index - candidate.curveIndex) <= 1) {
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
       && trackedLagInitializedByChannel.getUnchecked(targetChannel)
       && ! reacquiringByChannel.getUnchecked(targetChannel)) {
        const auto previousLag = committedLagSamples.getUnchecked(targetChannel);
        const auto previousConfidence = lastConfidenceByChannel.getUnchecked(targetChannel);
        const auto trackingRadius = juce::jlimit(16, 48, std::max(16, maxDelayInSamples / 64));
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
                std::max(localCandidate.confidence,
                         std::min(0.99f,
                                  std::max(minimumConfidence,
                                           previousConfidence
                                               * static_cast<float>(std::pow(holdConfidenceDecay,
                                                                             analysisStepSeconds * 48000.0 / 128.0)))));
        } else if(! allowJump) {
            return {.lagSamples = previousLag,
                    .confidence =
                        std::min(0.99f,
                                 std::max(minimumConfidence,
                                          previousConfidence
                                              * static_cast<float>(std::pow(holdConfidenceDecay,
                                                                            analysisStepSeconds * 48000.0 / 128.0)))),
                    .coherence = lastCoherenceByChannel.getUnchecked(targetChannel),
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
        if(integerMatch >= 1.0 - 1.0e-12)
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
            const auto gccLooksWeak = std::abs(gccAlignedCorrelation) < 0.5f;
            const auto tonalLooksStrong = tonalAlignedCorrelation > 0.75f;
            const auto tonalLooksBetter = tonalAlignedCorrelation > (gccAlignedCorrelation + 0.25f);

            if((gccLooksPhaseInverted || gccLooksWeak) && tonalLooksStrong && tonalLooksBetter) {
                return {tonalEstimate.lagSamples,
                        std::max(tonalEstimate.confidence, gccEstimate.confidence * 0.85f),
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
       && trackedLagInitializedByChannel.getUnchecked(targetChannel)) {
        const auto previousLag = committedLagSamples.getUnchecked(targetChannel);
        const auto previousConfidence = lastConfidenceByChannel.getUnchecked(targetChannel);
        return {.lagSamples = previousLag,
                .confidence = std::min(0.99f,
                                       std::max(minimumConfidence,
                                                previousConfidence
                                                    * static_cast<float>(std::pow(
                                                        holdConfidenceDecay, analysisStepSeconds * 48000.0 / 128.0)))),
                .coherence = lastCoherenceByChannel.getUnchecked(targetChannel),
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
    return {.trackedLagSamples = committedLagSamples.getUnchecked(channel),
            .confidence = lastConfidenceByChannel.getUnchecked(channel),
            .coherence = lastCoherenceByChannel.getUnchecked(channel),
            .rms = lastRmsByChannel.getUnchecked(channel),
            .polarityCorrelation = lastPolarityCorrelationByChannel.getUnchecked(channel),
            .signalPresent = signalDetectedByChannel.getUnchecked(channel),
            .analysisEnabled = activeChannelsForAnalysis.getUnchecked(channel),
            .estimateAccepted = acceptedEstimateByChannel.getUnchecked(channel),
            .estimateHeld = heldEstimateByChannel.getUnchecked(channel),
            .potentialPolarityInversion = potentialPolarityInversionByChannel.getUnchecked(channel)};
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
            samplesSinceEstimateByChannel.set(channel, 0);
        return false;
    }

    const auto referenceChannel = clampReferenceChannel();
    int measuredChannels = 0;
    for(int channel = 0; channel < inputChannelCount; ++channel)
        if(channel != referenceChannel && activeChannelsForAnalysis[channel])
            ++measuredChannels;
    // At most one FFT pair per quantum. A stereo pair keeps its 2.67 ms cadence;
    // eight channels complete a sweep in 4.67 ms instead of bursting all seven
    // pairs into one short callback. Elapsed time is tracked separately per pair.
    const auto quantum =
        std::max(1, juce::roundToInt(sampleRate / 48000.0 * std::max(32.0, 128.0 / std::max(1, measuredChannels))));
    if(samplesSinceAnalysis < quantum)
        return false;
    const auto elapsedSamples = samplesSinceAnalysis;
    auto remainingEstimates = std::min(measuredChannels, elapsedSamples / quantum);
    samplesSinceAnalysis = 0;

    const auto threshold = getCurrentAnalysisThreshold();
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        const auto rms = calculateRms(getLinearSamples(channel), analysisWindowSize);
        lastRmsByChannel.set(channel, rms);
        signalDetectedByChannel.set(channel, rms >= threshold);
    }

    auto anyActiveAnalysisChannel = false;
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        anyActiveAnalysisChannel = anyActiveAnalysisChannel || activeChannelsForAnalysis.getUnchecked(channel);
    }

    if(! anyActiveAnalysisChannel) {
        for(int channel = 0; channel < inputChannelCount; ++channel) {
            committedLagSamples.set(channel, 0.0f);
            lastConfidenceByChannel.set(channel, 0.0f);
            lastCoherenceByChannel.set(channel, 0.0f);
            acceptedEstimateByChannel.set(channel, false);
            heldEstimateByChannel.set(channel, false);
            lastPolarityCorrelationByChannel.set(channel, 0.0f);
            potentialPolarityInversionByChannel.set(channel, false);
            trackedLagInitializedByChannel.set(channel, false);
            reacquiringByChannel.set(channel, false);
            clearPendingLagState(channel);
        }
        return true;
    }

    if(referenceChannel != lastReferenceChannel) {
        resetTrackingState();
        resetCoherenceState();
        lastReferenceChannel = referenceChannel;
    }

    committedLagSamples.set(referenceChannel, 0.0f);
    lastConfidenceByChannel.set(referenceChannel, 1.0f);
    lastCoherenceByChannel.set(referenceChannel, 1.0f);
    acceptedEstimateByChannel.set(referenceChannel, signalDetectedByChannel.getUnchecked(referenceChannel));
    heldEstimateByChannel.set(referenceChannel, false);
    lastPolarityCorrelationByChannel.set(referenceChannel, 1.0f);
    potentialPolarityInversionByChannel.set(referenceChannel, false);
    trackedLagInitializedByChannel.set(referenceChannel, false);
    reacquiringByChannel.set(referenceChannel, false);
    clearPendingLagState(referenceChannel);

    const auto* referenceSamples = getLinearSamples(referenceChannel);
    const auto referenceSignalPresent = signalDetectedByChannel.getUnchecked(referenceChannel);

    const auto clearMeasuredChannel = [this](int channel) {
        committedLagSamples.set(channel, 0.0f);
        lastConfidenceByChannel.set(channel, 0.0f);
        lastCoherenceByChannel.set(channel, 0.0f);
        acceptedEstimateByChannel.set(channel, false);
        heldEstimateByChannel.set(channel, false);
        lastPolarityCorrelationByChannel.set(channel, 0.0f);
        potentialPolarityInversionByChannel.set(channel, false);
        trackedLagInitializedByChannel.set(channel, false);
        reacquiringByChannel.set(channel, false);
        clearPendingLagState(channel);
    };

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel == referenceChannel) {
            continue;
        }

        if(! activeChannelsForAnalysis.getUnchecked(channel)) {
            clearMeasuredChannel(channel);
            continue;
        }

        if(! referenceSignalPresent || ! signalDetectedByChannel.getUnchecked(channel)) {
            // Silence is not evidence that the microphones have moved to zero
            // separation. Keep timing, but withdraw all fresh-lock indicators.
            reacquiringByChannel.set(channel, true);
            acceptedEstimateByChannel.set(channel, false);
            heldEstimateByChannel.set(channel, false);
            lastConfidenceByChannel.set(channel, 0.0f);
            lastCoherenceByChannel.set(channel, 0.0f);
            lastPolarityCorrelationByChannel.set(channel, 0.0f);
            potentialPolarityInversionByChannel.set(channel, false);
            clearPendingLagState(channel);
            continue;
        }
    }

    for(int visited = 0; visited < inputChannelCount && remainingEstimates > 0; ++visited) {
        const auto channel = nextAnalysisChannel;
        nextAnalysisChannel = (nextAnalysisChannel + 1) % inputChannelCount;
        if(channel == referenceChannel || ! activeChannelsForAnalysis[channel])
            continue;
        --remainingEstimates;
        analysisStepSeconds = samplesSinceEstimateByChannel[channel] / sampleRate;
        samplesSinceEstimateByChannel.set(channel, 0);
        if(! referenceSignalPresent || ! signalDetectedByChannel[channel])
            continue;

        ++estimatesLastAnalysis;
        const auto estimate = stabilizeLagEstimate(channel, estimateLagGccPhat(referenceChannel, channel));
        lastConfidenceByChannel.set(channel, estimate.confidence);
        lastCoherenceByChannel.set(channel, estimate.coherence);
        acceptedEstimateByChannel.set(channel, estimate.valid);
        heldEstimateByChannel.set(channel, estimate.held);
        if(estimate.valid) {
            committedLagSamples.set(channel, estimate.lagSamples);
            trackedLagInitializedByChannel.set(channel, true);
            if(! estimate.held)
                reacquiringByChannel.set(channel, false);

            const auto polarityCorrelation = calculateAlignedCorrelation(
                referenceSamples, getLinearSamples(channel), analysisWindowSize, estimate.lagSamples);
            lastPolarityCorrelationByChannel.set(channel, static_cast<float>(polarityCorrelation));
            potentialPolarityInversionByChannel.set(channel,
                                                    signalDetectedByChannel.getUnchecked(channel)
                                                        && polarityCorrelation <= polarityInversionThreshold);
        } else {
            lastCoherenceByChannel.set(channel, 0.0f);
            lastPolarityCorrelationByChannel.set(channel, 0.0f);
            potentialPolarityInversionByChannel.set(channel, false);
        }
    }

    return true;
}
} // namespace didi_compensator::dsp
