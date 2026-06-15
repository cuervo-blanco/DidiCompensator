#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

namespace didi_compensate::editor_sections {
class EditorAnalysisPanelComponent final : public juce::Component
{
public:
    static constexpr int minimumContentHeight = 700;

    juce::Label controlsHeaderLabel;
    juce::ToggleButton compensationToggle;
    juce::Label referenceChannelLabel;
    juce::ComboBox referenceChannelBox;
    juce::Label phaseAssistLabel;
    juce::ComboBox phaseAssistBox;
    juce::Label adaptiveFirModeLabel;
    juce::ComboBox adaptiveFirModeBox;
    juce::Label analysisWindowLabel;
    juce::ComboBox analysisWindowBox;
    juce::Label adaptiveFirTapsLabel;
    juce::ComboBox adaptiveFirTapsBox;
    juce::Label framesPerSecondLabel;
    juce::ComboBox framesPerSecondBox;
    juce::Label analysisThresholdLabel;
    juce::Slider analysisThresholdSlider;
    juce::Label minimumConfidenceLabel;
    juce::Slider minimumConfidenceSlider;
    juce::Label minimumConfidenceGuideLabel;
    juce::Label adaptiveFirMixLabel;
    juce::Slider adaptiveFirMixSlider;
    juce::Label adaptiveFirIntensityLabel;
    juce::Slider adaptiveFirIntensitySlider;
    juce::Label maxRangeLabel;
    juce::Label maxRangeValueLabel;
    juce::Label helpHeaderLabel;
    juce::Label helpValueLabel;
    juce::TextButton openUserGuideButton;

    EditorAnalysisPanelComponent();
    void resized() override;
    [[nodiscard]] int getPreferredContentHeight() const noexcept;
};
} // namespace didi_compensate::editor_sections
