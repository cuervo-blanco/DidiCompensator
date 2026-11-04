#include "DidiCompensator/editor/ParameterBindings.h"

#include "DidiCompensator/ParameterIds.h"

namespace didi_compensator::editor {
void ParameterBindings::bind(juce::AudioProcessorValueTreeState& parameters,
                             components::AnalysisPanel& analysisPanel,
                             components::ChannelTable& channelTable)
{
    compensationAttachment = std::make_unique<ButtonAttachment>(
        parameters, parameter_ids::compensationEnabled, analysisPanel.compensationToggleControl());
    referenceChannelAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::referenceChannel, analysisPanel.referenceChannelControl());
    phaseAssistAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::phaseAssistMode, analysisPanel.phaseAssistControl());
    adaptiveFirModeAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::adaptiveFirMode, analysisPanel.adaptiveFirModeControl());
    analysisWindowAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::analysisWindowSize, analysisPanel.analysisWindowControl());
    lookaheadAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, parameter_ids::lookahead, analysisPanel.lookaheadControl());
    trackingResponseAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::trackingResponse, analysisPanel.trackingResponseControl());
    adaptiveFirTapsAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::adaptiveFirTapCount, analysisPanel.adaptiveFirTapsControl());
    framesPerSecondAttachment = std::make_unique<ComboBoxAttachment>(
        parameters, parameter_ids::framesPerSecond, analysisPanel.framesPerSecondControl());
    analysisThresholdAttachment = std::make_unique<SliderAttachment>(
        parameters, parameter_ids::analysisThreshold, analysisPanel.analysisThresholdControl());
    minimumConfidenceAttachment = std::make_unique<SliderAttachment>(
        parameters, parameter_ids::minimumConfidence, analysisPanel.minimumConfidenceControl());
    adaptiveFirMixAttachment = std::make_unique<SliderAttachment>(
        parameters, parameter_ids::adaptiveFirMix, analysisPanel.adaptiveFirMixControl());
    adaptiveFirIntensityAttachment = std::make_unique<SliderAttachment>(
        parameters, parameter_ids::adaptiveFirIntensity, analysisPanel.adaptiveFirIntensityControl());

    for(int channel = 0; channel < components::ChannelTable::channelDisplayCount; ++channel) {
        const auto index = static_cast<size_t>(channel);
        auto& row = channelTable.rowAt(channel);

        channelGainAttachments[index] =
            std::make_unique<SliderAttachment>(parameters, parameter_ids::channelPostGain(channel), row.gainSlider());
        polarityInvertAttachments[index] = std::make_unique<ButtonAttachment>(
            parameters, parameter_ids::invertChannelPolarity(channel), row.polarityButton());
    }
}
} // namespace didi_compensator::editor
