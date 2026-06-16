#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace didi_compensate::editor::components {
class AnalysisPanel final : public juce::Component
{
public:
    using HelpRegistrar = std::function<void(juce::Component&, const juce::String&)>;
    static constexpr int minimumContentHeight = 700;

    AnalysisPanel();

    void applyTheme();
    void refreshStaticText();
    void setHelpText(const juce::String& text);
    void setMaxRangeText(const juce::String& text);
    void setReferenceChannelName(int itemId, const juce::String& name);
    void setReferenceChannelEnabled(int itemId, bool enabled);
    void setMinimumConfidenceAccent(juce::Colour colour);
    void setOpenUserGuideHandler(std::function<void()> handler);
    [[nodiscard]] int selectedFramesPerSecondId() const noexcept;
    void registerHelpTargets(const HelpRegistrar& registerHelp);

    juce::ToggleButton& compensationToggleControl() noexcept;
    juce::ComboBox& referenceChannelControl() noexcept;
    juce::ComboBox& phaseAssistControl() noexcept;
    juce::ComboBox& adaptiveFirModeControl() noexcept;
    juce::ComboBox& analysisWindowControl() noexcept;
    juce::ComboBox& adaptiveFirTapsControl() noexcept;
    juce::ComboBox& framesPerSecondControl() noexcept;
    juce::Slider& analysisThresholdControl() noexcept;
    juce::Slider& minimumConfidenceControl() noexcept;
    juce::Slider& adaptiveFirMixControl() noexcept;
    juce::Slider& adaptiveFirIntensityControl() noexcept;

    void resized() override;
    [[nodiscard]] int getPreferredContentHeight() const noexcept;

private:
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
};
} // namespace didi_compensate::editor::components
