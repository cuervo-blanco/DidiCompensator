#include "DidiCompensator/processing/TelemetryCollector.h"
#include "DidiCompensator/processing/LookaheadBuffer.h"
#include <limits>
namespace didi_compensator::processing {
namespace {
    constexpr float clipDetectionThreshold = 0.999f;
    constexpr double clipHoldSeconds = 0.25;
    void updateClipIndicatorHold(int& holdCounter, bool clipped, int samples, double sampleRate) noexcept
    {
        if(clipped) {
            holdCounter = juce::roundToInt(sampleRate * clipHoldSeconds);
            return;
        }

        holdCounter = std::max(0, holdCounter - samples);
    }
} // namespace
auto TelemetryCollector::correlation(const juce::AudioBuffer<float>& buffer,
                                     int firstChannel,
                                     int secondChannel,
                                     bool* valid) noexcept -> float
{
    if(valid != nullptr) {
        *valid = false;
    }

    if(firstChannel < 0 || secondChannel < 0 || firstChannel >= buffer.getNumChannels()
       || secondChannel >= buffer.getNumChannels()) {
        return 0.0f;
    }

    const auto numSamples = buffer.getNumSamples();
    if(numSamples <= 0) {
        return 0.0f;
    }

    const auto* firstSamples = buffer.getReadPointer(firstChannel);
    const auto* secondSamples = buffer.getReadPointer(secondChannel);

    double crossSum = 0.0;
    double firstPower = 0.0;
    double secondPower = 0.0;

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto firstValue = firstSamples[sample];
        const auto secondValue = secondSamples[sample];
        crossSum += static_cast<double>(firstValue) * static_cast<double>(secondValue);
        firstPower += static_cast<double>(firstValue) * static_cast<double>(firstValue);
        secondPower += static_cast<double>(secondValue) * static_cast<double>(secondValue);
    }

    const auto denominator = std::sqrt(firstPower * secondPower);
    if(denominator <= 1.0e-9) {
        return 0.0f;
    }

    if(valid != nullptr) {
        *valid = true;
    }

    return juce::jlimit(-1.0f, 1.0f, static_cast<float>(crossSum / denominator));
}
void TelemetryCollector::captureInput(const juce::AudioBuffer<float>& buffer,
                                      int inputChannelCount,
                                      double runtimeSampleRate) noexcept
{
    const auto safeChannels = std::min(inputChannelCount, buffer.getNumChannels());
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        const auto inputRms = channel < safeChannels ? buffer.getRMSLevel(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto inputPeak = channel < safeChannels ? buffer.getMagnitude(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto inputClipped = channel < safeChannels && inputPeak >= clipDetectionThreshold;
        updateClipIndicatorHold(
            inputClipHoldBlocks[static_cast<size_t>(channel)], inputClipped, buffer.getNumSamples(), runtimeSampleRate);
        uiState.channels[static_cast<size_t>(channel)].inputRms = inputRms;
        uiState.channels[static_cast<size_t>(channel)].inputClipped =
            inputClipHoldBlocks[static_cast<size_t>(channel)] > 0;
    }
}
void TelemetryCollector::captureOutput(const juce::AudioBuffer<float>& buffer,
                                       int inputChannelCount,
                                       double runtimeSampleRate,
                                       int referenceChannel,
                                       const Settings& blockSettings,
                                       const dsp::CrossCorrelator& delayEstimator) noexcept
{
    const auto safeChannels = std::min(inputChannelCount, buffer.getNumChannels());
    auto postCorrelationValid = false;
    std::array<float, maximumSupportedChannelCount> channelPostCorrelations {};
    std::array<bool, maximumSupportedChannelCount> channelPostCorrelationAvailable {};
    for(int channel = 0; channel < safeChannels; ++channel) {
        if(channel == referenceChannel) {
            channelPostCorrelations[static_cast<size_t>(channel)] = 1.0f;
            channelPostCorrelationAvailable[static_cast<size_t>(channel)] = true;
            continue;
        }

        if(! blockSettings.enabled[static_cast<size_t>(channel)]) {
            channelPostCorrelations[static_cast<size_t>(channel)] = 0.0f;
            channelPostCorrelationAvailable[static_cast<size_t>(channel)] = false;
            continue;
        }

        auto correlationValid = false;
        channelPostCorrelations[static_cast<size_t>(channel)] =
            correlation(buffer, referenceChannel, channel, &correlationValid);
        channelPostCorrelationAvailable[static_cast<size_t>(channel)] = correlationValid;
    }

    auto overallMeasuredCorrelation = 0.0f;
    auto overallMeasuredCorrelationAvailable = false;
    auto weightedCorrelationSum = 0.0f;
    auto weightSum = 0.0f;
    auto fallbackCorrelationSum = 0.0f;
    auto fallbackCorrelationCount = 0;
    for(int channel = 0; channel < safeChannels; ++channel) {
        if(channel == referenceChannel || ! channelPostCorrelationAvailable[static_cast<size_t>(channel)]) {
            continue;
        }

        const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
        const auto weight = juce::jlimit(0.0f, 1.0f, analysisState.confidence);
        weightedCorrelationSum += weight * channelPostCorrelations[static_cast<size_t>(channel)];
        weightSum += weight;
        fallbackCorrelationSum += channelPostCorrelations[static_cast<size_t>(channel)];
        ++fallbackCorrelationCount;
    }

    if(weightSum > 1.0e-6f) {
        overallMeasuredCorrelation = weightedCorrelationSum / weightSum;
        overallMeasuredCorrelationAvailable = true;
    } else if(fallbackCorrelationCount > 0) {
        overallMeasuredCorrelation = fallbackCorrelationSum / static_cast<float>(fallbackCorrelationCount);
        overallMeasuredCorrelationAvailable = true;
    }
    postCorrelationValid = overallMeasuredCorrelationAvailable;

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        uiState.channels[static_cast<size_t>(channel)].postCorrelation =
            channelPostCorrelations[static_cast<size_t>(channel)];
        uiState.channels[static_cast<size_t>(channel)].postCorrelationAvailable =
            channelPostCorrelationAvailable[static_cast<size_t>(channel)];
    }

    uiState.postCorrelation = overallMeasuredCorrelation;
    uiState.postCorrelationAvailable = postCorrelationValid;
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        const auto outputRms = channel < safeChannels ? buffer.getRMSLevel(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto outputPeak = channel < safeChannels ? buffer.getMagnitude(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto outputClipped = channel < safeChannels && outputPeak >= clipDetectionThreshold;
        updateClipIndicatorHold(outputClipHoldBlocks[static_cast<size_t>(channel)],
                                outputClipped,
                                buffer.getNumSamples(),
                                runtimeSampleRate);
        uiState.channels[static_cast<size_t>(channel)].outputRms = outputRms;
        uiState.channels[static_cast<size_t>(channel)].outputClipped =
            outputClipHoldBlocks[static_cast<size_t>(channel)] > 0;
    }
}
void TelemetryCollector::finish(const Settings& blockSettings,
                                double sampleRate,
                                int inputChannelCount,
                                int analysisWindowSize,
                                int maxDelaySamples,
                                int referenceChannel,
                                const core::DelayHistory& delayHistory,
                                const dsp::CrossCorrelator& delayEstimator,
                                const std::array<dsp::PhaseAssist, maximumSupportedChannelCount>& phaseAssistStages,
                                const dsp::AdaptiveFirFilter& adaptiveFirFilter) noexcept
{
    const auto compensationEnabled = blockSettings.compensationEnabled;

    uiState.sampleRateHz = static_cast<float>(sampleRate);
    uiState.analysisThreshold = blockSettings.analysisThreshold;
    uiState.minimumConfidence = blockSettings.minimumConfidence;
    uiState.alignmentErrorSamples = 0.0f;
    uiState.maximumAppliedDelaySamples = 0.0f;
    uiState.inputChannelCount = inputChannelCount;
    uiState.referenceChannel = referenceChannel;
    uiState.analysisWindowSamples = analysisWindowSize;
    uiState.maxDelaySamples = maxDelaySamples;
    uiState.lookaheadSamples = lookaheadSamples(blockSettings.lookaheadIndex, sampleRate);
    uiState.compensationEnabled = compensationEnabled;
    uiState.phaseAssistModeIndex = blockSettings.phaseAssistMode;
    const auto adaptiveFirModeIndex = blockSettings.adaptiveFirMode;
    uiState.adaptiveFirEnabled = adaptiveFirModeIndex != 0;
    uiState.adaptiveFirModeIndex = adaptiveFirModeIndex;
    uiState.adaptiveFirMix = blockSettings.adaptiveFirMix;
    uiState.adaptiveFirLearning = compensationEnabled && adaptiveFirFilter.isLearning();
    uiState.adaptiveFirGateOpen = compensationEnabled && adaptiveFirFilter.isGateOpen();
    uiState.adaptiveFirActive = compensationEnabled && adaptiveFirFilter.isActive();
    uiState.adaptiveFirLearningProgress = compensationEnabled ? adaptiveFirFilter.getLearningProgress() : 0.0f;
    uiState.adaptiveFirSettledProgress = compensationEnabled ? adaptiveFirFilter.getSettledProgress() : 0.0f;
    uiState.adaptiveFirBeforeCorrelation = compensationEnabled ? adaptiveFirFilter.getBeforeCorrelation() : 0.0f;
    uiState.adaptiveFirAfterCorrelation = compensationEnabled ? adaptiveFirFilter.getAfterCorrelation() : 0.0f;
    uiState.analysisPrimed = delayEstimator.isAnalysisPrimed();

    float minimumArrival = std::numeric_limits<float>::max();
    float maximumArrival = std::numeric_limits<float>::lowest();
    float maximumAppliedDelay = 0.0f;
    auto hasArrival = false;
    auto anyPhaseAssistActive = false;
    auto measuredAlignmentChannelCount = 0;
    auto phaseAssistActiveCount = 0;
    auto phaseAssistStrengthSum = 0.0f;
    auto phaseAssistImprovementSum = 0.0f;
    auto phaseAssistBeforeCorrelationSum = 0.0f;
    auto phaseAssistAfterCorrelationSum = 0.0f;

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        auto& channelState = uiState.channels[static_cast<size_t>(channel)];

        if(channel < inputChannelCount) {
            const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
            const auto targetDelay = channel < delayHistory.targetDelaySamples.size()
                                         ? delayHistory.targetDelaySamples.getUnchecked(channel)
                                         : 0;
            const auto appliedDelay = compensationEnabled && channel < delayHistory.appliedDelaySamples.size()
                                          ? delayHistory.appliedDelaySamples.getUnchecked(channel)
                                          : 0;

            channelState.trackedLagSamples = analysisState.trackedLagSamples;
            channelState.confidence = analysisState.confidence;
            channelState.coherence = analysisState.coherence;
            channelState.polarityCorrelation = analysisState.polarityCorrelation;
            channelState.targetDelaySamples = targetDelay;
            channelState.appliedDelaySamples = appliedDelay;
            channelState.signalPresent = analysisState.signalPresent;
            channelState.analysisEnabled = analysisState.analysisEnabled;
            channelState.estimateAccepted = analysisState.estimateAccepted;
            channelState.estimateHeld = analysisState.estimateHeld;
            channelState.polarityInvertEnabled = blockSettings.inverted[static_cast<size_t>(channel)];
            channelState.channelAlignmentEnabled = blockSettings.enabled[static_cast<size_t>(channel)];
            channelState.potentialPolarityInversion = analysisState.potentialPolarityInversion;
            const auto phaseAssistActive = compensationEnabled && channel != referenceChannel
                                           && phaseAssistStages[static_cast<size_t>(channel)].isActive();
            channelState.phaseAssistActive = phaseAssistActive;

            const auto arrival = analysisState.trackedLagSamples + appliedDelay;
            if(blockSettings.enabled[static_cast<size_t>(channel)]) {
                minimumArrival = std::min(minimumArrival, arrival);
                maximumArrival = std::max(maximumArrival, arrival);
                maximumAppliedDelay = std::max(maximumAppliedDelay, appliedDelay);
                hasArrival = true;
            }
            anyPhaseAssistActive = anyPhaseAssistActive || phaseAssistActive;

            if(channel != referenceChannel && blockSettings.enabled[static_cast<size_t>(channel)]) {
                ++measuredAlignmentChannelCount;
                phaseAssistActiveCount += phaseAssistActive ? 1 : 0;
                phaseAssistStrengthSum += phaseAssistStages[static_cast<size_t>(channel)].getStrength();
                phaseAssistImprovementSum += phaseAssistStages[static_cast<size_t>(channel)].getImprovement();
                phaseAssistBeforeCorrelationSum +=
                    phaseAssistStages[static_cast<size_t>(channel)].getBeforeCorrelation();
                phaseAssistAfterCorrelationSum += phaseAssistStages[static_cast<size_t>(channel)].getAfterCorrelation();
            }
        } else {
            channelState.trackedLagSamples = 0.0f;
            channelState.confidence = 0.0f;
            channelState.inputRms = 0.0f;
            channelState.outputRms = 0.0f;
            channelState.coherence = 0.0f;
            channelState.polarityCorrelation = 0.0f;
            channelState.targetDelaySamples = 0.0f;
            channelState.appliedDelaySamples = 0.0f;
            channelState.signalPresent = false;
            channelState.analysisEnabled = false;
            channelState.estimateAccepted = false;
            channelState.estimateHeld = false;
            channelState.postCorrelation = 0.0f;
            channelState.postCorrelationAvailable = false;
            channelState.inputClipped = false;
            channelState.outputClipped = false;
            channelState.polarityInvertEnabled = false;
            channelState.channelAlignmentEnabled = false;
            channelState.potentialPolarityInversion = false;
            channelState.phaseAssistActive = false;
        }
    }

    if(hasArrival) {
        uiState.alignmentErrorSamples = maximumArrival - minimumArrival;
    }
    uiState.maximumAppliedDelaySamples = maximumAppliedDelay;
    uiState.phaseAssistActive = anyPhaseAssistActive;
    uiState.phaseAssistActiveCount = phaseAssistActiveCount;
    uiState.phaseAssistAverageStrength =
        measuredAlignmentChannelCount > 0 ? phaseAssistStrengthSum / static_cast<float>(measuredAlignmentChannelCount)
                                          : 0.0f;
    uiState.phaseAssistAverageImprovement =
        measuredAlignmentChannelCount > 0
            ? phaseAssistImprovementSum / static_cast<float>(measuredAlignmentChannelCount)
            : 0.0f;
    uiState.phaseAssistAverageBeforeCorrelation =
        measuredAlignmentChannelCount > 0
            ? phaseAssistBeforeCorrelationSum / static_cast<float>(measuredAlignmentChannelCount)
            : 0.0f;
    uiState.phaseAssistAverageAfterCorrelation =
        measuredAlignmentChannelCount > 0
            ? phaseAssistAfterCorrelationSum / static_cast<float>(measuredAlignmentChannelCount)
            : 0.0f;
}
} // namespace didi_compensator::processing
