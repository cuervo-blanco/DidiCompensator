#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace didi_compensator::editor::components {
class AnalysisPanel final : public juce::Component
{
public:
    using HelpRegistrar = std::function<void(juce::Component&, const juce::String&)>;
    static constexpr int minimumContentHeight = 788;

    AnalysisPanel();

    void applyTheme();
    void refreshStaticText();
    void setHelpText(const juce::String& text);
    void setMaxRangeText(const juce::String& text);
    void setReferenceChannelName(int itemId, const juce::String& name);
    void setReferenceChannelEnabled(int itemId, bool enabled);
    void setMinimumConfidenceAccent(juce::Colour colour);
    void setOpenUserGuideHandler(std::function<void()> handler);
    [[nodiscard]] auto selectedFramesPerSecondId() const noexcept -> int;
    void registerHelpTargets(const HelpRegistrar& registerHelp);

    auto compensationToggleControl() noexcept -> juce::ToggleButton&;
    auto referenceChannelControl() noexcept -> juce::ComboBox&;
    auto phaseAssistControl() noexcept -> juce::ComboBox&;
    auto adaptiveFirModeControl() noexcept -> juce::ComboBox&;
    auto analysisWindowControl() noexcept -> juce::ComboBox&;
    auto lookaheadControl() noexcept -> juce::ComboBox&;
    auto trackingResponseControl() noexcept -> juce::ComboBox&;
    auto adaptiveFirTapsControl() noexcept -> juce::ComboBox&;
    auto framesPerSecondControl() noexcept -> juce::ComboBox&;
    auto analysisThresholdControl() noexcept -> juce::Slider&;
    auto minimumConfidenceControl() noexcept -> juce::Slider&;
    auto adaptiveFirMixControl() noexcept -> juce::Slider&;
    auto adaptiveFirIntensityControl() noexcept -> juce::Slider&;

    void resized() override;
    [[nodiscard]] auto getPreferredContentHeight() const noexcept -> int;

private:
    void updateTrackingWarning();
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
    juce::Label lookaheadLabel;
    juce::ComboBox lookaheadBox;
    juce::Label trackingResponseLabel;
    juce::ComboBox trackingResponseBox;
    juce::Label trackingWarningLabel;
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
} // namespace didi_compensator::editor::components
