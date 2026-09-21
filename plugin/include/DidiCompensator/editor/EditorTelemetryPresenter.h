#pragma once

#include "DidiCompensator/PluginProcessor.h"
#include "DidiCompensator/editor/components/ChannelRow.h"
#include "DidiCompensator/editor/components/OverviewPanel.h"

#include <array>

namespace didi_compensator::editor {
struct TelemetryPresentation {
    std::array<components::ChannelRowState, AudioPluginAudioProcessor::maximumSupportedChannelCount> channelRows;
    std::array<bool, AudioPluginAudioProcessor::maximumSupportedChannelCount> referenceChannelSelectable {};
    components::OverviewPanelState overview;
    juce::String maxRangeText;
    juce::Colour confidenceFloorColour;
};

class EditorTelemetryPresenter final
{
public:
    [[nodiscard]] auto build(const AudioPluginAudioProcessor& processor,
                             double framesPerSecond,
                             int timeDisplayModeIndex) -> TelemetryPresentation;

private:
    [[nodiscard]] auto formatSamplesAndMilliseconds(float samples, float sampleRate, int decimals = 1) const
        -> juce::String;
    [[nodiscard]] auto formatTimeReadout(float samples,
                                         float sampleRate,
                                         double framesPerSecond,
                                         int timeDisplayModeIndex,
                                         int sampleDecimals = 1) const -> juce::String;
    [[nodiscard]] auto formatMeterLevel(double meterProgress) const -> juce::String;
    [[nodiscard]] auto levelToMeterProgress(float rms) const noexcept -> double;
    [[nodiscard]] auto smoothVisualProgress(double currentValue,
                                            double targetValue,
                                            double riseSmoothing,
                                            double fallSmoothing) const noexcept -> double;

    std::array<double, AudioPluginAudioProcessor::maximumSupportedChannelCount> inputLevelProgress {};
    std::array<double, AudioPluginAudioProcessor::maximumSupportedChannelCount> outputLevelProgress {};
    std::array<double, AudioPluginAudioProcessor::maximumSupportedChannelCount> confidenceProgress {};
    std::array<bool, AudioPluginAudioProcessor::maximumSupportedChannelCount> inputClipIndicators {};
    std::array<bool, AudioPluginAudioProcessor::maximumSupportedChannelCount> outputClipIndicators {};
    std::array<int, AudioPluginAudioProcessor::maximumSupportedChannelCount> inputClipHoldFrames {};
    std::array<int, AudioPluginAudioProcessor::maximumSupportedChannelCount> outputClipHoldFrames {};
    float smoothedCorrelationDisplay {0.0f};
    bool correlationSmoothingInitialized {false};
    std::array<juce::Colour, AudioPluginAudioProcessor::maximumSupportedChannelCount> channelCorrelationColours {};
    std::array<float, AudioPluginAudioProcessor::maximumSupportedChannelCount> smoothedChannelCorrelations {};
    std::array<float, AudioPluginAudioProcessor::maximumSupportedChannelCount> targetChannelCorrelations {};
    std::array<bool, AudioPluginAudioProcessor::maximumSupportedChannelCount> channelCorrelationSmoothingInitialized {};
    std::array<bool, AudioPluginAudioProcessor::maximumSupportedChannelCount> channelCorrelationAvailable {};
    float smoothedPhaseAssistBeforeCorrelation {0.0f};
    float smoothedPhaseAssistAfterCorrelation {0.0f};
    float smoothedAdaptiveFirBeforeCorrelation {0.0f};
    float smoothedAdaptiveFirAfterCorrelation {0.0f};
    double smoothedAdaptiveFirLearningProgress {0.0};
    double smoothedAdaptiveFirSettledProgress {0.0};
    bool analysisVisualsInitialized {false};
};
} // namespace didi_compensator::editor
