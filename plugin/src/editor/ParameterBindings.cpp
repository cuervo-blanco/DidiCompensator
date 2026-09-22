#include "DidiCompensator/editor/ParameterBindings.h"

#include "EditorSupport.h"

namespace didi_compensator::editor {
using namespace plugin_editor;

void ParameterBindings::bind(juce::AudioProcessorValueTreeState& parameters,
                             components::AnalysisPanel& analysisPanel,
                             components::ChannelTable& channelTable)
{
    compensationAttachment = std::make_unique<ButtonAttachment>(
        parameters, "compensationEnabled", analysisPanel.compensationToggleControl());
    referenceChannelAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "referenceChannel", analysisPanel.referenceChannelControl());
    phaseAssistAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "phaseAssistMode", analysisPanel.phaseAssistControl());
    adaptiveFirModeAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "adaptiveFirMode", analysisPanel.adaptiveFirModeControl());
    analysisWindowAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "analysisWindowSize", analysisPanel.analysisWindowControl());
    lookaheadAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "lookahead", analysisPanel.lookaheadControl());
    trackingResponseAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "trackingResponse", analysisPanel.trackingResponseControl());
    adaptiveFirTapsAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "adaptiveFirTapCount", analysisPanel.adaptiveFirTapsControl());
    framesPerSecondAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "framesPerSecond", analysisPanel.framesPerSecondControl());
    analysisThresholdAttachment =
        std::make_unique<SliderAttachment>(parameters, "analysisThreshold", analysisPanel.analysisThresholdControl());
    minimumConfidenceAttachment =
        std::make_unique<SliderAttachment>(parameters, "minimumConfidence", analysisPanel.minimumConfidenceControl());
    adaptiveFirMixAttachment =
        std::make_unique<SliderAttachment>(parameters, "adaptiveFirMix", analysisPanel.adaptiveFirMixControl());
    adaptiveFirIntensityAttachment = std::make_unique<SliderAttachment>(
        parameters, "adaptiveFirIntensity", analysisPanel.adaptiveFirIntensityControl());

    for(int channel = 0; channel < components::ChannelTable::channelDisplayCount; ++channel) {
        const auto index = static_cast<size_t>(channel);
        auto& row = channelTable.rowAt(channel);

        channelGainAttachments[index] =
            std::make_unique<SliderAttachment>(parameters, getChannelPostGainParameterId(channel), row.gainSlider());
        polarityInvertAttachments[index] = std::make_unique<ButtonAttachment>(
            parameters, getInvertChannelPolarityParameterId(channel), row.polarityButton());
    }
}
} // namespace didi_compensator::editor
