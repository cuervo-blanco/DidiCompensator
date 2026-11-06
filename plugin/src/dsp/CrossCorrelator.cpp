#include "DidiCompensator/dsp/CrossCorrelator.h"

#include "DidiCompensator/dsp/correlator/LagTracker.h"
#include "DidiCompensator/dsp/correlator/WaveformMatching.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp {
namespace {
    // Private tuning. Each value and its literal type (float or double) is
    // part of the estimator's behaviour; change them only to retune. Each
    // component keeps the tuning only it uses; shared values are in
    // correlator/Common.h and correlator/WaveformMatching.h.

    // Analysis cadence.
    // Shortest pair quantum in samples at referenceSampleRate: with many
    // measured paths the one-pair-per-quantum sweep never runs faster than this.
    constexpr double minimumAnalysisQuantumSamples = 32.0;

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
    history.prepare(inputChannelCount, preparedWindowSize);
    pathStates.resize(static_cast<size_t>(inputChannelCount));
    correlation.prepare(preparedWindowSize, inputChannelCount);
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
    history.setWindowSize(windowSize);
    maxDelayInSamples = std::min(maxDelayInSamples, windowSize - 1);
    correlation.setWindowSize(windowSize, maxDelayInSamples);
    clear();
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
    correlation.invalidateReferenceSpectrum();
    history.clear();
    for(int channel = 0; channel < inputChannelCount; ++channel)
        pathStates[static_cast<size_t>(channel)].clearAll();
    correlation.resetCoherence();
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
    correlation.invalidateReferenceSpectrum();
    history.push(buffer);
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

auto CrossCorrelator::trackingStep() const noexcept -> correlator::TrackingStep
{
    return {.stepSeconds = analysisStepSeconds,
            .sampleRate = sampleRate,
            .minimumConfidence = getCurrentMinimumConfidence(),
            .response = trackingResponse,
            .maxDelaySamples = maxDelayInSamples,
            .windowSize = analysisWindowSize};
}

void CrossCorrelator::resetTrackingState()
{
    for(int channel = 0; channel < inputChannelCount; ++channel)
        pathStates[static_cast<size_t>(channel)].clearTrack();
}

auto CrossCorrelator::stabilizeLagEstimate(int targetChannel, const LagEstimate& rawEstimate) -> LagEstimate
{
    if(targetChannel < 0 || targetChannel >= inputChannelCount) {
        return rawEstimate;
    }

    return correlator::stabilizeLagEstimate(pathStates[static_cast<size_t>(targetChannel)],
                                            rawEstimate,
                                            history,
                                            clampReferenceChannel(),
                                            targetChannel,
                                            trackingStep());
}

auto CrossCorrelator::estimateLagGccPhat(int referenceChannel, int targetChannel) -> LagEstimate
{
    if(referenceChannel == targetChannel || analysisWindowSize <= 0 || ! correlation.isConfigured()) {
        return {};
    }

    const auto* referenceSamples = history.linearSamples(referenceChannel);
    const auto* targetSamples = history.linearSamples(targetChannel);

    const auto threshold = getCurrentAnalysisThreshold();
    if(correlator::AnalysisHistory::rms(referenceSamples, analysisWindowSize) < threshold
       || correlator::AnalysisHistory::rms(targetSamples, analysisWindowSize) < threshold) {
        return {};
    }

    // Only a measured path has a coherence history and a committed track.
    const auto* path = targetChannel >= 0 && targetChannel < inputChannelCount
                           ? &pathStates[static_cast<size_t>(targetChannel)]
                           : nullptr;
    const auto step = trackingStep();
    const auto averageCoherence = correlation.correlate(referenceChannel,
                                                        referenceSamples,
                                                        targetSamples,
                                                        path != nullptr ? targetChannel : -1,
                                                        analysisStepSeconds,
                                                        maxDelayInSamples);

    auto selectedCandidate =
        correlation.findPeak(0, correlation.curveSize() - 1, maxDelayInSamples, step.minimumConfidence);
    if(path != nullptr && path->trackedLagInitialized && ! path->reacquiring) {
        if(const auto held = correlator::followTrack(correlation, *path, selectedCandidate, step))
            return *held;
    }

    if(selectedCandidate.valid) {
        selectedCandidate.lagSamples =
            correlator::matchWaveformDelay(referenceSamples,
                                           targetSamples,
                                           analysisWindowSize,
                                           maxDelayInSamples,
                                           static_cast<float>(maxDelayInSamples - selectedCandidate.curveIndex),
                                           selectedCandidate.lagSamples);
    }

    const auto tonalEstimateBase = correlation.estimateFromDominantPhase(maxDelayInSamples, step.minimumConfidence);
    const auto tonalEstimate = LagEstimate {
        tonalEstimateBase.lagSamples, tonalEstimateBase.confidence, averageCoherence, tonalEstimateBase.valid};

    const auto gccEstimate = LagEstimate {
        selectedCandidate.lagSamples, selectedCandidate.confidence, averageCoherence, selectedCandidate.valid};
    if(gccEstimate.valid) {
        // Waveform fits are compared only when there is a tonal estimate to compare.
        if(tonalEstimate.valid) {
            const auto gccAlignedCorrelation = correlator::alignedCorrelation(
                referenceSamples, targetSamples, analysisWindowSize, gccEstimate.lagSamples);
            const auto tonalAlignedCorrelation = correlator::alignedCorrelation(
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

    if(path != nullptr && path->trackedLagInitialized) {
        return correlator::holdCommittedLag(*path, step);
    }

    return gccEstimate;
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
    return history.isPrimed();
}

auto CrossCorrelator::analyze() -> bool
{
    estimatesLastAnalysis = 0;
    if(inputChannelCount <= 0) {
        return false;
    }

    if(! history.isPrimed()) {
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
                                  juce::roundToInt(sampleRate / correlator::referenceSampleRate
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
        path.rms = correlator::AnalysisHistory::rms(history.linearSamples(channel), analysisWindowSize);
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
        correlation.resetCoherence();
        lastReferenceChannel = referenceChannel;
    }

    auto& reference = pathStates[static_cast<size_t>(referenceChannel)];
    reference.becomeReference();

    const auto* referenceSamples = history.linearSamples(referenceChannel);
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

            const auto polarityCorrelation = correlator::alignedCorrelation(
                referenceSamples, history.linearSamples(channel), analysisWindowSize, estimate.lagSamples);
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
