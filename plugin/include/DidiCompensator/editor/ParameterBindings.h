#pragma once

#include "DidiCompensator/editor/components/AnalysisPanel.h"
#include "DidiCompensator/editor/components/ChannelTable.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>

namespace didi_compensator::editor {
class ParameterBindings final
{
public:
    void bind(juce::AudioProcessorValueTreeState& parameters,
              components::AnalysisPanel& analysisPanel,
              components::ChannelTable& channelTable);

private:
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    std::unique_ptr<ButtonAttachment> compensationAttachment;
    std::unique_ptr<ComboBoxAttachment> referenceChannelAttachment;
    std::unique_ptr<ComboBoxAttachment> phaseAssistAttachment;
    std::unique_ptr<ComboBoxAttachment> adaptiveFirModeAttachment;
    std::unique_ptr<ComboBoxAttachment> analysisWindowAttachment;
    std::unique_ptr<ComboBoxAttachment> lookaheadAttachment;
    std::unique_ptr<ComboBoxAttachment> trackingResponseAttachment;
    std::unique_ptr<ComboBoxAttachment> adaptiveFirTapsAttachment;
    std::unique_ptr<ComboBoxAttachment> framesPerSecondAttachment;
    std::unique_ptr<SliderAttachment> analysisThresholdAttachment;
    std::unique_ptr<SliderAttachment> minimumConfidenceAttachment;
    std::unique_ptr<SliderAttachment> adaptiveFirMixAttachment;
    std::unique_ptr<SliderAttachment> adaptiveFirIntensityAttachment;
    std::array<std::unique_ptr<SliderAttachment>, components::ChannelTable::channelDisplayCount> channelGainAttachments;
    std::array<std::unique_ptr<ButtonAttachment>, components::ChannelTable::channelDisplayCount>
        polarityInvertAttachments;
};
} // namespace didi_compensator::editor
