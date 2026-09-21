#include "DidiCompensator/editor/components/Header.h"

#include "DidiCompensator/editor/EditorTheme.h"

#include <algorithm>

namespace didi_compensator::editor::components {
using namespace plugin_editor;

namespace {
    void configureLabel(juce::Label& label, float fontHeight, bool bold = false)
    {
        auto font = label.getFont().withHeight(fontHeight);
        label.setFont(bold ? font.boldened() : font);
        label.setJustificationType(juce::Justification::centredLeft);
    }

    void styleChoiceBox(juce::ComboBox& box)
    {
        box.setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
        box.setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
        box.setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
        box.setColour(juce::ComboBox::textColourId, textPrimaryColour());
        box.setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    }

    void styleTextButton(juce::TextButton& button)
    {
        button.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
        button.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
        button.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
        button.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());
    }
} // namespace

Header::Header()
{
    setComponentID("editor-header");
    setOpaque(false);

    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(presetPreviousButton);
    addAndMakeVisible(presetNextButton);
    addAndMakeVisible(appearanceToggleButton);

    configureLabel(titleLabel, titleFontHeight, true);
    configureLabel(subtitleLabel, subtitleFontHeight);

    presetPreviousButton.setButtonText("<");
    presetNextButton.setButtonText(">");
    appearanceToggleButton.setComponentID("appearance-toggle");

    applyTheme();
}

void Header::applyTheme()
{
    const ScopedTheme theme(*this);
    titleLabel.setColour(juce::Label::textColourId, textPrimaryColour());
    subtitleLabel.setColour(juce::Label::textColourId, textSecondaryColour());
    appearanceToggleButton.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    styleChoiceBox(presetBox);
    styleTextButton(presetPreviousButton);
    styleTextButton(presetNextButton);
}

void Header::setTitleText(const juce::String& text)
{
    titleLabel.setText(text, juce::dontSendNotification);
}

void Header::setSubtitleText(const juce::String& text)
{
    subtitleLabel.setText(text, juce::dontSendNotification);
}

void Header::setPresetPlaceholderText(const juce::String& text)
{
    presetBox.setTextWhenNothingSelected(text);
}

void Header::setPresetSelectionHandler(std::function<void(int)> handler)
{
    presetBox.onChange = [this, callback = std::move(handler)]() {
        if(callback) {
            callback(presetBox.getSelectedId());
        }
    };
}

void Header::setPreviousPresetHandler(std::function<void()> handler)
{
    presetPreviousButton.onClick = [callback = std::move(handler)]() {
        if(callback) {
            callback();
        }
    };
}

void Header::setNextPresetHandler(std::function<void()> handler)
{
    presetNextButton.onClick = [callback = std::move(handler)]() {
        if(callback) {
            callback();
        }
    };
}

void Header::setAppearanceToggleHandler(std::function<void(bool)> handler)
{
    appearanceToggleButton.onClick = [this, callback = std::move(handler)]() {
        if(callback) {
            callback(appearanceToggleButton.getToggleState());
        }
    };
}

void Header::setAppearanceToggleState(bool shouldUseLightMode, juce::NotificationType notification)
{
    appearanceToggleButton.setToggleState(shouldUseLightMode, notification);
}

auto Header::appearanceToggleState() const noexcept -> bool
{
    return appearanceToggleButton.getToggleState();
}

void Header::setPresetSelection(int selectedId, juce::NotificationType notification)
{
    presetBox.setSelectedId(selectedId, notification);
}

auto Header::selectedPresetId() const noexcept -> int
{
    return presetBox.getSelectedId();
}

void Header::setPresetNavigationEnabled(bool enabled)
{
    presetPreviousButton.setEnabled(enabled);
    presetNextButton.setEnabled(enabled);
}

void Header::registerHelpTargets(const HelpRegistrar& registerHelp)
{
    registerHelp(presetBox, "help.default");
    registerHelp(presetPreviousButton, "help.default");
    registerHelp(presetNextButton, "help.default");
    registerHelp(appearanceToggleButton, "help.appearance");
}

auto Header::presetSelector() noexcept -> juce::ComboBox&
{
    return presetBox;
}

auto Header::previousPresetButton() noexcept -> juce::TextButton&
{
    return presetPreviousButton;
}

auto Header::nextPresetButton() noexcept -> juce::TextButton&
{
    return presetNextButton;
}

void Header::resized()
{
    auto bounds = getLocalBounds();
    auto titleArea = bounds.removeFromLeft(std::min(424, bounds.getWidth()));
    titleLabel.setBounds(titleArea.removeFromTop(30));
    subtitleLabel.setBounds(titleArea.removeFromTop(18));

    auto presetInner = bounds.reduced(0, 4);
    auto presetRow = juce::Rectangle<int>(presetInner.getRight() - 368, presetInner.getCentreY() - 14, 368, 28)
                         .withTrimmedLeft(std::max(0, 368 - presetInner.getWidth()));
    appearanceToggleButton.setBounds(presetRow.removeFromRight(64));
    presetRow.removeFromRight(8);
    presetNextButton.setBounds(presetRow.removeFromRight(28));
    presetRow.removeFromRight(6);
    presetPreviousButton.setBounds(presetRow.removeFromRight(28));
    presetRow.removeFromRight(6);
    presetBox.setBounds(presetRow);
}
} // namespace didi_compensator::editor::components
