#include "DidiCompensator/standalone/Theme.h"
#include "DidiCompensator/PluginEditor.h"

namespace didi_compensator::standalone {
namespace {
    auto standaloneUsesDarkAppearance() noexcept -> bool
    {
        switch(AudioPluginAudioProcessorEditor::getGlobalAppearanceMode()) {
            case AppearanceMode::system:
                return juce::Desktop::getInstance().isDarkModeActive();
            case AppearanceMode::light:
                return false;
            case AppearanceMode::dark:
            default:
                return true;
        }
    }

    auto standalonePanelBackgroundColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B)
                                              : juce::Colour::fromRGB(0xEB, 0xEE, 0xEE);
    }

    auto standaloneSurfaceBackgroundColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x20, 0x26, 0x2A)
                                              : juce::Colour::fromRGB(0xE1, 0xE5, 0xE5);
    }

    auto standaloneRaisedSectionColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x2E, 0x36, 0x3A)
                                              : juce::Colour::fromRGB(0xCD, 0xD3, 0xD5);
    }

    auto standaloneControlOutlineColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x42, 0x4B, 0x50)
                                              : juce::Colour::fromRGB(0x97, 0xA0, 0xA5);
    }

    auto standaloneTextPrimaryColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0xE1, 0xE5, 0xE5)
                                              : juce::Colour::fromRGB(0x12, 0x15, 0x17);
    }

    auto standaloneTextSecondaryColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0xAE, 0xB6, 0xB8)
                                              : juce::Colour::fromRGB(0x47, 0x50, 0x55);
    }

    auto standaloneDisabledTextColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70)
                                              : juce::Colour::fromRGB(0x90, 0x97, 0x9B);
    }

    auto standaloneButtonBackgroundColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x25, 0x2C, 0x30)
                                              : juce::Colour::fromRGB(0xF5, 0xF7, 0xF7);
    }

    auto standaloneButtonBorderColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49)
                                              : juce::Colour::fromRGB(0xA0, 0xA9, 0xAE);
    }

    auto standaloneButtonHoverColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x30, 0x39, 0x3E)
                                              : juce::Colour::fromRGB(0xE8, 0xEC, 0xEC);
    }

    auto standaloneButtonPressedColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x14, 0x15)
                                              : juce::Colour::fromRGB(0xD7, 0xDD, 0xDE);
    }

    auto standaloneButtonActiveBackgroundColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x68, 0x2F, 0xB1)
                                              : juce::Colour::fromRGB(0x6E, 0x58, 0xF4);
    }

    auto standaloneButtonActiveTextColour() noexcept -> juce::Colour
    {
        return juce::Colour::fromRGB(0xF0, 0xF5, 0xF5);
    }

    auto standaloneFieldBackgroundColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23)
                                              : juce::Colour::fromRGB(0xFA, 0xFA, 0xFA);
    }

    auto standaloneFieldBorderColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x35, 0x40, 0x45)
                                              : juce::Colour::fromRGB(0x94, 0x9D, 0xA2);
    }

    auto standaloneFieldFocusedBorderColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x68, 0x2F, 0xB1)
                                              : juce::Colour::fromRGB(0x87, 0x73, 0xFF);
    }

    auto standalonePlaceholderTextColour() noexcept -> juce::Colour
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x73, 0x7D, 0x82)
                                              : juce::Colour::fromRGB(0x7A, 0x84, 0x8A);
    }

} // namespace
auto Theme::backgroundColour() noexcept -> juce::Colour
{
    return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x12, 0x15, 0x17)
                                          : juce::Colour::fromRGB(0xF4, 0xF6, 0xF6);
}

Theme::Theme()
{
    refreshColours();
}

void Theme::refreshColours()
{
    setColour(juce::PopupMenu::backgroundColourId, standalonePanelBackgroundColour());
    setColour(juce::PopupMenu::textColourId, standaloneTextPrimaryColour());
    setColour(juce::PopupMenu::highlightedBackgroundColourId, standaloneButtonActiveBackgroundColour());
    setColour(juce::PopupMenu::highlightedTextColourId, standaloneButtonActiveTextColour());
    setColour(juce::ComboBox::backgroundColourId, standaloneFieldBackgroundColour());
    setColour(juce::ComboBox::textColourId, standaloneTextPrimaryColour());
    setColour(juce::ComboBox::outlineColourId, standaloneFieldBorderColour());
    setColour(juce::ComboBox::focusedOutlineColourId, standaloneFieldFocusedBorderColour());
    setColour(juce::ComboBox::arrowColourId, standaloneTextSecondaryColour());
    setColour(juce::Label::textColourId, standaloneTextPrimaryColour());
    setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::backgroundColourId, standaloneFieldBackgroundColour());
    setColour(juce::TextEditor::textColourId, standaloneTextPrimaryColour());
    setColour(juce::TextEditor::outlineColourId, standaloneFieldBorderColour());
    setColour(juce::TextEditor::focusedOutlineColourId, standaloneFieldFocusedBorderColour());
    setColour(juce::TextEditor::highlightColourId, standaloneButtonActiveBackgroundColour());
    setColour(juce::TextEditor::highlightedTextColourId, standaloneButtonActiveTextColour());
    setColour(juce::TextButton::buttonColourId, standaloneButtonBackgroundColour());
    setColour(juce::TextButton::textColourOffId, standaloneTextPrimaryColour());
    setColour(juce::TextButton::textColourOnId, standaloneButtonActiveTextColour());
    setColour(juce::ToggleButton::textColourId, standaloneTextPrimaryColour());
    setColour(juce::ToggleButton::tickColourId, standaloneButtonActiveBackgroundColour());
    setColour(juce::ToggleButton::tickDisabledColourId, standaloneButtonBorderColour());
    setColour(juce::ListBox::backgroundColourId, standaloneFieldBackgroundColour());
    setColour(juce::ListBox::outlineColourId, standaloneFieldBorderColour());
    setColour(juce::ListBox::textColourId, standaloneTextPrimaryColour());
    setColour(juce::ScrollBar::backgroundColourId, standalonePanelBackgroundColour());
    setColour(juce::ScrollBar::trackColourId, standalonePanelBackgroundColour());
    setColour(juce::ScrollBar::thumbColourId, standaloneRaisedSectionColour());
    setColour(juce::GroupComponent::outlineColourId, standaloneControlOutlineColour());
    setColour(juce::GroupComponent::textColourId, standaloneTextSecondaryColour());
    setColour(juce::AlertWindow::backgroundColourId, standalonePanelBackgroundColour());
    setColour(juce::AlertWindow::textColourId, standaloneTextPrimaryColour());
    setColour(juce::AlertWindow::outlineColourId, standaloneControlOutlineColour());
}

void Theme::drawButtonBackground(juce::Graphics& g,
                                 juce::Button& button,
                                 const juce::Colour&,
                                 bool shouldDrawButtonAsHighlighted,
                                 bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    auto fill = button.getToggleState() ? standaloneButtonActiveBackgroundColour() : standaloneButtonBackgroundColour();
    auto border = button.getToggleState() ? standaloneFieldFocusedBorderColour() : standaloneButtonBorderColour();

    if(! button.isEnabled()) {
        fill = standaloneSurfaceBackgroundColour();
        border = standaloneButtonBorderColour();
    } else if(shouldDrawButtonAsDown) {
        fill = button.getToggleState() ? standaloneButtonActiveBackgroundColour().darker(0.16f)
                                       : standaloneButtonPressedColour();
    } else if(shouldDrawButtonAsHighlighted) {
        fill = button.getToggleState() ? standaloneButtonActiveBackgroundColour().brighter(0.08f)
                                       : standaloneButtonHoverColour();
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(border);
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
}

void Theme::drawToggleButton(juce::Graphics& g,
                             juce::ToggleButton& button,
                             bool shouldDrawButtonAsHighlighted,
                             bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds();
    auto switchBounds = bounds.removeFromLeft(std::min(44, bounds.getWidth())).reduced(0, 2).toFloat();
    bounds.removeFromLeft(8);

    g.setColour(button.isEnabled() ? standaloneTextPrimaryColour() : standaloneDisabledTextColour());
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(button.getButtonText(), bounds, juce::Justification::centredLeft, false);

    auto fill = button.getToggleState() ? standaloneButtonActiveBackgroundColour() : standaloneButtonBackgroundColour();
    auto border = button.getToggleState() ? standaloneFieldFocusedBorderColour() : standaloneButtonBorderColour();
    auto knob =
        button.getToggleState() ? standaloneButtonActiveTextColour() : standaloneTextSecondaryColour().brighter(0.24f);

    if(! button.isEnabled()) {
        fill = standaloneSurfaceBackgroundColour();
        border = standaloneButtonBorderColour();
        knob = standaloneDisabledTextColour();
    } else if(shouldDrawButtonAsDown) {
        fill = fill.darker(0.15f);
    } else if(shouldDrawButtonAsHighlighted) {
        fill = fill.brighter(0.08f);
    }

    const auto radius = switchBounds.getHeight() * 0.5f;
    g.setColour(fill);
    g.fillRoundedRectangle(switchBounds, radius);
    g.setColour(border);
    g.drawRoundedRectangle(switchBounds, radius, 1.0f);

    auto knobBounds = switchBounds.reduced(1.0f);
    const auto knobSize = knobBounds.getHeight();
    const auto knobX = button.getToggleState() ? knobBounds.getRight() - knobSize : knobBounds.getX();
    knobBounds.setX(knobX);
    knobBounds.setWidth(knobSize);
    g.setColour(knob);
    g.fillEllipse(knobBounds);
}

void Theme::drawTickBox(juce::Graphics& g,
                        juce::Component& component,
                        float x,
                        float y,
                        float w,
                        float h,
                        bool ticked,
                        bool isEnabled,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused(component);

    auto bounds = juce::Rectangle<float>(x, y, w, h).reduced(0.5f);
    auto fill = standaloneFieldBackgroundColour();
    auto border = standaloneButtonBorderColour();

    if(ticked) {
        fill = standaloneButtonActiveBackgroundColour();
        border = standaloneFieldFocusedBorderColour();
    } else if(shouldDrawButtonAsDown) {
        fill = standaloneButtonPressedColour();
    } else if(shouldDrawButtonAsHighlighted) {
        fill = standaloneButtonHoverColour();
    }

    if(! isEnabled) {
        fill = standaloneSurfaceBackgroundColour();
        border = standaloneButtonBorderColour();
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(border);
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    if(ticked) {
        auto tick = getTickShape(0.75f);
        g.setColour(standaloneButtonActiveTextColour());
        g.fillPath(tick, tick.getTransformToScaleToFit(bounds.reduced(4.0f, 4.5f), false));
    }
}

void Theme::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(standalonePanelBackgroundColour());
    g.setColour(standaloneControlOutlineColour());
    g.drawRect(0, 0, width, height, 1);
}

void Theme::drawPopupMenuItem(juce::Graphics& g,
                              const juce::Rectangle<int>& area,
                              bool isSeparator,
                              bool isActive,
                              bool isHighlighted,
                              bool isTicked,
                              bool hasSubMenu,
                              const juce::String& text,
                              const juce::String& shortcutKeyText,
                              const juce::Drawable* icon,
                              const juce::Colour* textColour)
{
    if(isSeparator) {
        g.setColour(standaloneControlOutlineColour().withAlpha(0.7f));
        g.drawLine(static_cast<float>(area.getX() + 6),
                   static_cast<float>(area.getCentreY()),
                   static_cast<float>(area.getRight() - 6),
                   static_cast<float>(area.getCentreY()),
                   1.0f);
        return;
    }

    auto itemBounds = area.reduced(3, 1);
    if(isHighlighted && isActive) {
        g.setColour(standaloneButtonActiveBackgroundColour());
        g.fillRect(itemBounds);
        g.setColour(standaloneFieldFocusedBorderColour());
        g.drawRect(itemBounds, 1);
    }

    auto colour = textColour != nullptr ? *textColour
                                        : (isActive ? standaloneTextPrimaryColour() : standaloneDisabledTextColour());
    if(isHighlighted && isActive) {
        colour = standaloneButtonActiveTextColour();
    }

    g.setColour(colour);
    g.setFont(juce::FontOptions(13.0f));
    auto textBounds = itemBounds.reduced(10, 0);
    if(isTicked) {
        g.drawText(
            juce::CharPointer_UTF8("\xE2\x9C\x93"), textBounds.removeFromLeft(18), juce::Justification::centred, false);
    }

    if(icon != nullptr) {
        icon->drawWithin(g, textBounds.removeFromLeft(18).toFloat(), juce::RectanglePlacement::centred, 1.0f);
        textBounds.removeFromLeft(6);
    }

    auto shortcutBounds = textBounds.removeFromRight(80);
    g.drawText(text, textBounds, juce::Justification::centredLeft, false);
    g.setColour(colour.withAlpha(0.7f));
    g.drawText(shortcutKeyText, shortcutBounds, juce::Justification::centredRight, false);

    if(hasSubMenu) {
        g.drawText(">", itemBounds.removeFromRight(18), juce::Justification::centred, false);
    }
}

void Theme::drawComboBox(juce::Graphics& g,
                         int width,
                         int height,
                         bool isButtonDown,
                         int buttonX,
                         int buttonY,
                         int buttonW,
                         int buttonH,
                         juce::ComboBox& box)
{
    juce::ignoreUnused(buttonX, buttonY, buttonW, buttonH);
    auto bounds =
        juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    g.setColour(standaloneFieldBackgroundColour());
    g.fillRoundedRectangle(bounds, 4.0f);

    auto outline = box.hasKeyboardFocus(true) ? standaloneFieldFocusedBorderColour() : standaloneFieldBorderColour();
    if(! box.isEnabled()) {
        outline = standaloneButtonBorderColour();
    } else if(isButtonDown) {
        outline = standaloneFieldFocusedBorderColour().brighter(0.12f);
    }

    g.setColour(outline);
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    const auto arrowArea =
        juce::Rectangle<float>(static_cast<float>(width - 24), 0.0f, 24.0f, static_cast<float>(height));
    juce::Path arrow;
    arrow.startNewSubPath(arrowArea.getCentreX() - 4.0f, arrowArea.getCentreY() - 2.0f);
    arrow.lineTo(arrowArea.getCentreX(), arrowArea.getCentreY() + 3.0f);
    arrow.lineTo(arrowArea.getCentreX() + 4.0f, arrowArea.getCentreY() - 2.0f);
    g.setColour(standaloneTextSecondaryColour());
    g.strokePath(arrow, juce::PathStrokeType(1.7f));
}

auto Theme::getComboBoxFont(juce::ComboBox&) -> juce::Font
{
    return juce::FontOptions(13.0f);
}

void Theme::drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&)
{
    g.setColour(standalonePlaceholderTextColour());
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(box.getTextWhenNothingSelected(),
               juce::Rectangle<int>(8, 1, box.getWidth() - 32, box.getHeight() - 2),
               juce::Justification::centredLeft,
               true);
}

void Theme::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(8, 1, box.getWidth() - 32, box.getHeight() - 2);
    label.setFont(juce::FontOptions(13.0f));
}
} // namespace didi_compensator::standalone
