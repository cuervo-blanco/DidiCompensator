#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

namespace didi_compensate::editor_sections {
class EditorHeaderComponent final : public juce::Component
{
public:
    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::Label presetHeaderLabel;
    juce::ComboBox presetBox;
    juce::TextButton presetPreviousButton;
    juce::TextButton presetNextButton;
    juce::ToggleButton appearanceToggleButton;

    EditorHeaderComponent();
    void resized() override;
};
} // namespace didi_compensate::editor_sections
