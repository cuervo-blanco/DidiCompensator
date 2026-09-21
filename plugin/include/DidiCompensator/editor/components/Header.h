#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace didi_compensator::editor::components {
class Header final : public juce::Component
{
public:
    using HelpRegistrar = std::function<void(juce::Component&, const juce::String&)>;

    Header();

    void applyTheme();
    void setTitleText(const juce::String& text);
    void setSubtitleText(const juce::String& text);
    void setPresetPlaceholderText(const juce::String& text);
    void setPresetSelectionHandler(std::function<void(int)> handler);
    void setPreviousPresetHandler(std::function<void()> handler);
    void setNextPresetHandler(std::function<void()> handler);
    void setAppearanceToggleHandler(std::function<void(bool)> handler);
    void setAppearanceToggleState(bool shouldUseLightMode,
                                  juce::NotificationType notification = juce::dontSendNotification);
    [[nodiscard]] auto appearanceToggleState() const noexcept -> bool;
    void setPresetSelection(int selectedId, juce::NotificationType notification = juce::dontSendNotification);
    [[nodiscard]] auto selectedPresetId() const noexcept -> int;
    void setPresetNavigationEnabled(bool enabled);
    void registerHelpTargets(const HelpRegistrar& registerHelp);

    auto presetSelector() noexcept -> juce::ComboBox&;
    auto previousPresetButton() noexcept -> juce::TextButton&;
    auto nextPresetButton() noexcept -> juce::TextButton&;

    void resized() override;

private:
    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::ComboBox presetBox;
    juce::TextButton presetPreviousButton;
    juce::TextButton presetNextButton;
    juce::ToggleButton appearanceToggleButton;
};
} // namespace didi_compensator::editor::components
