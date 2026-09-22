#include "DidiCompensator/processing/AlignmentEngine.h"
#include "DidiCompensator/core/Utils.h"
#include <utility>
#include "DidiCompensator/processing/DelayPlanner.h"
namespace didi_compensator::processing {
namespace {
    constexpr std::array<int, 4> analysisWindowOptions {512, 1024, 2048, 4096};
    constexpr std::array<int, 4> adaptiveFirTapOptions {24, 48, 96, 192};
    constexpr float maximumDelayStepPerBlockFactor = 0.33f;
    auto getAnalysisWindowFromIndex(int i) -> int
    {
        return analysisWindowOptions[static_cast<size_t>(juce::jlimit(0, 3, i))];
    }
    auto getAdaptiveFirTapCountFromIndex(int i) -> int
    {
        return adaptiveFirTapOptions[static_cast<size_t>(juce::jlimit(0, 3, i))];
    }
    auto analysisThresholdDbToGain(float value) -> float
    {
        return juce::Decibels::decibelsToGain(juce::jlimit(-96.0f, 0.0f, value));
    }
} // namespace
void AlignmentEngine::prepare(double sampleRate, int samplesPerBlock, int channels, const Settings& settings)
{
    const auto previous = adaptiveFirFilter.calibration();
    if(previous.valid)
        retainedCalibration = previous;
    runtimeSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    blockSettings = settings;
    processedSamples = 0;
    telemetryCollector.reset();
    const auto maxInputChannels = juce::jlimit(2, maximumSupportedChannelCount, channels);
    expectedBlockSize = samplesPerBlock > 0 ? samplesPerBlock : 512;
    delayEstimator.prepare(analysisWindowOptions.back(), maxInputChannels);
    outputStage.prepare(runtimeSampleRate, maxInputChannels, expectedBlockSize);
    lookahead.prepare(runtimeSampleRate,
                      maxInputChannels,
                      expectedBlockSize,
                      lookaheadSamples(settings.lookaheadIndex, runtimeSampleRate));
    delayHistory.resize(maxInputChannels);
    const double targetMs = 2.0;
    interpolationSamples = juce::jlimit(16, 256, juce::roundToInt(runtimeSampleRate * (targetMs / 1000.0)));
    const auto ringSize = core::nextPowerOfTwo(
        static_cast<uint32_t>(analysisWindowOptions.back() / 2 + 2 * expectedBlockSize + interpolationSamples));
    delayLine.allocate(maxInputChannels, ringSize);
    for(size_t channel = 0; channel < phaseAssistStages.size(); ++channel) {
        phaseAssistStages[channel].prepare(runtimeSampleRate,
                                           std::max(expectedBlockSize, 256),
                                           static_cast<double>(channel) / maximumSupportedChannelCount
                                               * (512.0 / 48000.0));
    }
    const auto taps = getAdaptiveFirTapCountFromIndex(blockSettings.adaptiveFirTapIndex);
    if(taps != adaptiveFirFilter.getTapCount())
        retainedCalibration = {};
    adaptiveFirFilter.setTapCount(taps);
    adaptiveFirFilter.prepare(runtimeSampleRate, std::max(expectedBlockSize, 256));
    adaptiveFirFilter.restoreCalibration(retainedCalibration);
    configureAnalysisPipeline(runtimeSampleRate, expectedBlockSize, maxInputChannels, true);
    prepared = true;
    updateTelemetry();
}
void AlignmentEngine::releaseResources()
{
    for(auto& phaseAssistStage : phaseAssistStages) {
        phaseAssistStage.reset();
    }
    adaptiveFirFilter.suspend();
    telemetryCollector.reset();
    prepared = false;
}
void AlignmentEngine::applySettings(const Settings& next) noexcept
{
    analysisPipelineDirty = analysisPipelineDirty || next.enabled != blockSettings.enabled
                            || next.analysisWindowIndex != blockSettings.analysisWindowIndex;
    trackingRefreshRequested = trackingRefreshRequested
                               || std::abs(next.analysisThreshold - blockSettings.analysisThreshold) > 1.0e-6f
                               || std::abs(next.minimumConfidence - blockSettings.minimumConfidence) > 1.0e-6f;
    resetRequested = resetRequested || next.resetGeneration != blockSettings.resetGeneration;
    blockSettings = next;
}
void AlignmentEngine::process(juce::AudioBuffer<float>& buffer,
                              const Settings& settings,
                              const CalibrationTransfer& calibration)
{
    if(! prepared)
        return;
    if(buffer.getNumChannels() < inputChannelCount) {
        // A layout change requires prepare; do not access missing host channels.
        telemetryCollector.reset();
        return;
    }
    for(int channel = inputChannelCount; channel < buffer.getNumChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());
    applySettings(settings);
    blockCalibrationRequest = calibration;

    juce::ScopedNoDenormals noDenormals;

    if(buffer.getNumSamples() <= 0) {
        return;
    }
    // A host may deliver more samples than its advertised maximum. Process bounded
    // views of that memory without growing DSP buffers on the audio thread.
    if(buffer.getNumSamples() > expectedBlockSize || buffer.getNumChannels() != inputChannelCount) {
        std::array<float*, maximumSupportedChannelCount> channels {};
        const auto count = inputChannelCount;
        for(int offset = 0; offset < buffer.getNumSamples(); offset += expectedBlockSize) {
            const auto samples = std::min(expectedBlockSize, buffer.getNumSamples() - offset);
            for(int channel = 0; channel < count; ++channel) {
                channels[static_cast<size_t>(channel)] = buffer.getWritePointer(channel, offset);
            }
            juce::AudioBuffer<float> view(channels.data(), count, samples);
            processAudioBlock(view);
        }
        updateTelemetry();
        return;
    }
    processAudioBlock(buffer);
    updateTelemetry();
}
void AlignmentEngine::processAudioBlock(juce::AudioBuffer<float>& buffer)
{
    if(std::exchange(resetRequested, false)) {
        delayEstimator.clear();
        for(auto& stage : phaseAssistStages)
            stage.reset();
        adaptiveFirFilter.reset();
        retainedCalibration = {};
        analysisPipelineDirty = true;
    }

    const auto forcePipelineRefresh = std::exchange(analysisPipelineDirty, false);
    configureAnalysisPipeline(runtimeSampleRate, expectedBlockSize, inputChannelCount, forcePipelineRefresh);

    const auto safeChannels = std::min(inputChannelCount, buffer.getNumChannels());
    telemetryCollector.captureInput(buffer, inputChannelCount, runtimeSampleRate);
    delayEstimator.pushBuffer(&buffer);

    if(std::exchange(trackingRefreshRequested, false)) {
        delayEstimator.invalidateTracking();
    }

    delayEstimator.setConfiguration(getSelectedReferenceChannel(),
                                    blockSettings.analysisThreshold,
                                    blockSettings.minimumConfidence,
                                    dsp::trackingResponseFromIndex(blockSettings.trackingResponseIndex));
    const auto previewSamples = lookaheadSamples(blockSettings.lookaheadIndex, runtimeSampleRate);
    if(delayEstimator.analyze()) {
        std::array<dsp::CrossCorrelator::ChannelAnalysisState, maximumSupportedChannelCount> paths {};
        for(int channel = 0; channel < inputChannelCount; ++channel)
            paths[static_cast<size_t>(channel)] = delayEstimator.getChannelAnalysisState(channel);
        const auto targets =
            DelayPlanner::targets(std::span(paths).first(static_cast<size_t>(inputChannelCount)), maxDelaySamples);
        for(int channel = 0; channel < inputChannelCount; ++channel)
            delayHistory.targetDelaySamples.set(channel, targets[static_cast<size_t>(channel)]);
    }

    lookahead.process(buffer, previewSamples);
    outputStage.capture(buffer, blockSettings);
    delayLine.store(&buffer, 0);

    const auto compensationEnabled = blockSettings.compensationEnabled;
    const auto phaseAssistMode = static_cast<dsp::PhaseAssist::Mode>(blockSettings.phaseAssistMode);
    const auto adaptiveFirMode = static_cast<dsp::AdaptiveFirFilter::Mode>(blockSettings.adaptiveFirMode);
    const auto adaptiveFirTapCount = getAdaptiveFirTapCountFromIndex(blockSettings.adaptiveFirTapIndex);
    if(adaptiveFirTapCount != adaptiveFirFilter.getTapCount())
        retainedCalibration = {};
    adaptiveFirFilter.setTapCount(adaptiveFirTapCount);
    const auto& requested = blockCalibrationRequest;
    if(requested.generation > appliedCalibration.generation) {
        adaptiveFirFilter.reset();
        retainedCalibration = requested.calibration;
        adaptiveFirFilter.restoreCalibration(retainedCalibration);
        appliedCalibration = requested;
    }
    const auto adaptiveFirStageEnabled = adaptiveFirMode != dsp::AdaptiveFirFilter::Mode::off;
    const auto adaptiveFirMix = blockSettings.adaptiveFirMix;
    const auto adaptiveFirIntensity = blockSettings.adaptiveFirIntensity;
    const auto referenceChannel = getSelectedReferenceChannel();
    const auto focusChannel = getSelectedFocusChannel(referenceChannel);
    const auto transitionSamples = buffer.getNumSamples();
    auto delayTransitionError = 0.0f;

    for(int channel = 0; channel < safeChannels; ++channel) {
        const auto appliedDelay = delayHistory.appliedDelaySamples.getUnchecked(channel);
        const auto targetDelay = ! outputStage.wetActive(channel) ? 0.0f
                                 : (! compensationEnabled || ! isChannelAvailableForAlignment(channel))
                                     ? appliedDelay
                                     : delayHistory.targetDelaySamples.getUnchecked(channel);
        const auto steppedDelay = stepAppliedDelayTowardTarget(appliedDelay, targetDelay, buffer.getNumSamples());
        delayTransitionError = std::max(delayTransitionError, std::abs(targetDelay - steppedDelay));

        buffer.clear(channel, 0, buffer.getNumSamples());
        if(std::abs(steppedDelay - appliedDelay) > 1.0e-3f && transitionSamples > 1) {
            delayLine.fetchInterpolated(
                &buffer, channel, channel, buffer.getNumSamples(), appliedDelay, steppedDelay, transitionSamples);
        } else {
            delayLine.fetch(&buffer, channel, channel, buffer.getNumSamples(), steppedDelay);
        }

        delayHistory.appliedDelaySamples.set(channel, steppedDelay);
    }

    const auto focusState = focusChannel >= 0 ? delayEstimator.getChannelAnalysisState(focusChannel)
                                              : dsp::CrossCorrelator::ChannelAnalysisState {};

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        if(channel >= safeChannels || channel == referenceChannel || ! outputStage.wetActive(channel)) {
            phaseAssistStages[static_cast<size_t>(channel)].reset();
            continue;
        }

        const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
        phaseAssistStages[static_cast<size_t>(channel)].processBlock(
            buffer,
            referenceChannel,
            channel,
            phaseAssistMode,
            compensationEnabled && isChannelAvailableForAlignment(channel) && analysisState.signalPresent
                && analysisState.estimateAccepted && ! analysisState.estimateHeld);
    }

    auto adaptiveGateCorrelationValid = false;
    const auto adaptiveGateCorrelation =
        focusChannel >= 0
            ? TelemetryCollector::correlation(buffer, referenceChannel, focusChannel, &adaptiveGateCorrelationValid)
            : 0.0f;
    const auto analysisThresholdDb = blockSettings.analysisThreshold;
    const auto analysisThreshold = analysisThresholdDbToGain(analysisThresholdDb);
    const auto minimumConfidence = blockSettings.minimumConfidence;
    const auto reverbHeavy =
        focusState.coherence < 0.22f || (adaptiveGateCorrelationValid && std::abs(adaptiveGateCorrelation) < 0.18f);
    dsp::AdaptiveFirFilter::GateState adaptiveGate;
    adaptiveGate.analysisPrimed = delayEstimator.isAnalysisPrimed();
    adaptiveGate.signalPresent = focusState.signalPresent;
    adaptiveGate.levelStable = focusState.rms >= analysisThreshold;
    adaptiveGate.lagLocked = focusState.estimateAccepted && ! focusState.estimateHeld && delayTransitionError <= 1.5f;
    adaptiveGate.confidenceStable = focusState.confidence >= std::max(0.25f, minimumConfidence + 0.05f);
    adaptiveGate.correlationStable = adaptiveGateCorrelationValid && std::abs(adaptiveGateCorrelation) >= 0.35f;
    adaptiveGate.coherenceStable = focusState.coherence >= 0.30f;
    adaptiveGate.reverbHeavy = reverbHeavy;

    if(focusChannel >= 0 && outputStage.wetActive(focusChannel)) {
        adaptiveFirFilter.processBlock(buffer,
                                       referenceChannel,
                                       focusChannel,
                                       adaptiveFirStageEnabled,
                                       compensationEnabled ? adaptiveFirMode : dsp::AdaptiveFirFilter::Mode::hold,
                                       adaptiveFirMix,
                                       adaptiveFirIntensity,
                                       adaptiveGate);
    } else {
        adaptiveFirFilter.suspend();
    }

    outputStage.apply(buffer);
    processedSamples += static_cast<uint64_t>(buffer.getNumSamples());

    telemetryCollector.captureOutput(
        buffer, inputChannelCount, runtimeSampleRate, referenceChannel, blockSettings, delayEstimator);
}
void AlignmentEngine::configureAnalysisPipeline(double sampleRate,
                                                int samplesPerBlock,
                                                int channelCount,
                                                bool forceRebuild)
{
    auto newExpectedBlockSize = samplesPerBlock;
    if(newExpectedBlockSize <= 0) {
        newExpectedBlockSize = 512;
    }

    const auto requestedWindowSize = getSelectedAnalysisWindowSamples();
    const auto newAnalysisWindowSize = requestedWindowSize;
    const auto newMaxDelaySamples = std::max(1, newAnalysisWindowSize / 2);
    const auto newInputChannelCount = std::max(0, channelCount);

    if(! forceRebuild && expectedBlockSize == newExpectedBlockSize && analysisWindowSize == newAnalysisWindowSize
       && maxDelaySamples == newMaxDelaySamples && inputChannelCount == newInputChannelCount) {
        return;
    }

    expectedBlockSize = newExpectedBlockSize;
    analysisWindowSize = newAnalysisWindowSize;
    maxDelaySamples = newMaxDelaySamples;
    inputChannelCount = newInputChannelCount;

    delayEstimator.initialize(sampleRate);
    delayEstimator.setMaximumDelay(maxDelaySamples);
    delayEstimator.setAnalysisSize(expectedBlockSize, analysisWindowSize, inputChannelCount);
    delayEstimator.setConfiguration(
        getSelectedReferenceChannel(), blockSettings.analysisThreshold, blockSettings.minimumConfidence);

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(isChannelAvailableForAlignment(channel)) {
            delayEstimator.enableAnalysisForChannel(channel);
        } else {
            delayEstimator.disableAnalysisForChannel(channel);
            delayHistory.targetDelaySamples.set(channel, 0.0f);
        }
    }
}
auto AlignmentEngine::getSelectedAnalysisWindowSamples() const noexcept -> int
{
    const auto optionIndex = blockSettings.analysisWindowIndex;
    return getAnalysisWindowFromIndex(optionIndex);
}
auto AlignmentEngine::getSelectedReferenceChannel() const noexcept -> int
{
    const auto selectedChannel = juce::jlimit(0, std::max(0, inputChannelCount - 1), blockSettings.referenceChannel);
    if(isChannelAvailableForAlignment(selectedChannel)) {
        return selectedChannel;
    }

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(isChannelAvailableForAlignment(channel)) {
            return channel;
        }
    }

    return selectedChannel;
}
auto AlignmentEngine::getSelectedFocusChannel(int referenceChannel) const noexcept -> int
{
    const auto saved = calibration().calibration;
    if(saved.valid && blockSettings.adaptiveFirMode == 2 && std::abs(saved.sampleRate - runtimeSampleRate) > 0.5)
        return -1;
    if(saved.valid && saved.reference == referenceChannel && isChannelAvailableForAlignment(saved.target))
        return saved.target;
    if(saved.valid && blockSettings.adaptiveFirMode == 2)
        return -1;
    auto fallbackChannel = -1;
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel != referenceChannel && isChannelAvailableForAlignment(channel)) {
            fallbackChannel = channel;
            break;
        }
    }
    if(fallbackChannel < 0) {
        return -1;
    }

    if(inputChannelCount <= 2) {
        return fallbackChannel;
    }

    auto bestChannel = fallbackChannel;
    auto bestScore = std::numeric_limits<float>::lowest();

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel == referenceChannel || ! isChannelAvailableForAlignment(channel)) {
            continue;
        }

        const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
        auto score = 0.0f;
        score += analysisState.analysisEnabled ? 0.25f : 0.0f;
        score += analysisState.signalPresent ? 0.75f : 0.0f;
        score += analysisState.estimateAccepted ? 2.0f : 0.0f;
        score += analysisState.confidence * 2.0f;
        score += analysisState.coherence;
        score += juce::jlimit(0.0f, 1.0f, analysisState.rms / 0.10f);
        score += 0.25f * std::abs(analysisState.trackedLagSamples);

        if(score > bestScore) {
            bestScore = score;
            bestChannel = channel;
        }
    }

    return bestChannel;
}
auto AlignmentEngine::isChannelAvailableForAlignment(int channel) const noexcept -> bool
{
    return channel >= 0 && channel < inputChannelCount && blockSettings.enabled[static_cast<size_t>(channel)];
}
auto AlignmentEngine::stepAppliedDelayTowardTarget(float currentDelay,
                                                   float targetDelay,
                                                   int blockLength) const noexcept -> float
{
    const auto maxStep = static_cast<float>(std::max(1, blockLength)) * maximumDelayStepPerBlockFactor;
    const auto delta = targetDelay - currentDelay;

    if(std::abs(delta) <= maxStep) {
        return targetDelay;
    }

    return currentDelay + std::copysign(maxStep, delta);
}
void AlignmentEngine::updateTelemetry() noexcept
{
    const auto live = adaptiveFirFilter.calibration();
    if(live.valid)
        retainedCalibration = live;
    telemetryCollector.finish(blockSettings,
                              runtimeSampleRate,
                              inputChannelCount,
                              analysisWindowSize,
                              maxDelaySamples,
                              getSelectedReferenceChannel(),
                              delayHistory,
                              delayEstimator,
                              phaseAssistStages,
                              adaptiveFirFilter);
    telemetryCollector.setContext(blockSettings.generation, processedSamples);
}
} // namespace didi_compensator::processing
