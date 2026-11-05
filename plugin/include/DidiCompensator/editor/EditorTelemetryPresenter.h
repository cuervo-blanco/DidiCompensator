#pragma once

#include "DidiCompensator/editor/components/ChannelRow.h"
#include "DidiCompensator/editor/components/OverviewPanel.h"
#include "DidiCompensator/processing/Telemetry.h"

#include <array>

namespace didi_compensator::editor {
// Everything one presentation frame reads, gathered by the editor in a single pass.
struct TelemetryInput {
    processing::UiState state;
    std::array<bool, processing::maximumSupportedChannelCount> channelAlignmentEnabled {};
    // Display names as the processor reports them: the user's name, or the default "Channel N".
    std::array<juce::String, processing::maximumSupportedChannelCount> channelNames;
};

struct TelemetryPresentation {
    std::array<components::ChannelRowState, processing::maximumSupportedChannelCount> channelRows;
    std::array<bool, processing::maximumSupportedChannelCount> referenceChannelSelectable {};
    components::OverviewPanelState overview;
    juce::String maxRangeText;
    juce::Colour confidenceFloorColour;
};

class EditorTelemetryPresenter final
{
public:
    [[nodiscard]] auto build(const TelemetryInput& input, double framesPerSecond, int timeDisplayModeIndex)
        -> TelemetryPresentation;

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

    std::array<double, processing::maximumSupportedChannelCount> inputLevelProgress {};
    std::array<double, processing::maximumSupportedChannelCount> outputLevelProgress {};
    std::array<double, processing::maximumSupportedChannelCount> confidenceProgress {};
    std::array<bool, processing::maximumSupportedChannelCount> inputClipIndicators {};
    std::array<bool, processing::maximumSupportedChannelCount> outputClipIndicators {};
    std::array<int, processing::maximumSupportedChannelCount> inputClipHoldFrames {};
    std::array<int, processing::maximumSupportedChannelCount> outputClipHoldFrames {};
    float smoothedCorrelationDisplay {0.0f};
    bool correlationSmoothingInitialized {false};
    std::array<juce::Colour, processing::maximumSupportedChannelCount> channelCorrelationColours {};
    std::array<float, processing::maximumSupportedChannelCount> smoothedChannelCorrelations {};
    std::array<float, processing::maximumSupportedChannelCount> targetChannelCorrelations {};
    std::array<bool, processing::maximumSupportedChannelCount> channelCorrelationSmoothingInitialized {};
    std::array<bool, processing::maximumSupportedChannelCount> channelCorrelationAvailable {};
    float smoothedPhaseAssistBeforeCorrelation {0.0f};
    float smoothedPhaseAssistAfterCorrelation {0.0f};
    float smoothedAdaptiveFirBeforeCorrelation {0.0f};
    float smoothedAdaptiveFirAfterCorrelation {0.0f};
    double smoothedAdaptiveFirLearningProgress {0.0};
    double smoothedAdaptiveFirSettledProgress {0.0};
    bool analysisVisualsInitialized {false};
};
} // namespace didi_compensator::editor
