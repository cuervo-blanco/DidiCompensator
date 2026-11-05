#include "DidiCompensator/standalone/Theme.h"
#include "DidiCompensator/editor/EditorTheme.h"

namespace didi_compensator::standalone {
// The palette functions resolve the lexical ScopedTheme first and otherwise the process-wide mode the
// standalone application sets, so window chrome follows plugin_editor::setCurrentAppearanceMode().
using namespace plugin_editor;

auto Theme::backgroundColour() noexcept -> juce::Colour
{
    return appBackgroundColour();
}

Theme::Theme()
{
    refreshColours();
}

void Theme::refreshColours()
{
    setColour(juce::PopupMenu::backgroundColourId, panelBackgroundColour());
    setColour(juce::PopupMenu::textColourId, textPrimaryColour());
    setColour(juce::PopupMenu::highlightedBackgroundColourId, buttonActiveBackgroundColour());
    setColour(juce::PopupMenu::highlightedTextColourId, buttonActiveTextColour());
    setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
    setColour(juce::ComboBox::textColourId, textPrimaryColour());
    setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
    setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
    setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    setColour(juce::Label::textColourId, textPrimaryColour());
    setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::backgroundColourId, fieldBackgroundColour());
    setColour(juce::TextEditor::textColourId, textPrimaryColour());
    setColour(juce::TextEditor::outlineColourId, fieldBorderColour());
    setColour(juce::TextEditor::focusedOutlineColourId, fieldFocusedBorderColour());
    setColour(juce::TextEditor::highlightColourId, buttonActiveBackgroundColour());
    setColour(juce::TextEditor::highlightedTextColourId, buttonActiveTextColour());
    setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());
    setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    setColour(juce::ToggleButton::tickColourId, buttonActiveBackgroundColour());
    setColour(juce::ToggleButton::tickDisabledColourId, buttonBorderColour());
    setColour(juce::ListBox::backgroundColourId, fieldBackgroundColour());
    setColour(juce::ListBox::outlineColourId, fieldBorderColour());
    setColour(juce::ListBox::textColourId, textPrimaryColour());
    setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
    setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
    setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
    setColour(juce::GroupComponent::outlineColourId, controlOutlineColour());
    setColour(juce::GroupComponent::textColourId, textSecondaryColour());
    setColour(juce::AlertWindow::backgroundColourId, panelBackgroundColour());
    setColour(juce::AlertWindow::textColourId, textPrimaryColour());
    setColour(juce::AlertWindow::outlineColourId, controlOutlineColour());
}

void Theme::drawButtonBackground(juce::Graphics& g,
                                 juce::Button& button,
                                 const juce::Colour&,
                                 bool shouldDrawButtonAsHighlighted,
                                 bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    auto fill = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
    auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();

    if(! button.isEnabled()) {
        fill = surfaceBackgroundColour();
        border = buttonBorderColour();
    } else if(shouldDrawButtonAsDown) {
        fill = button.getToggleState() ? buttonActiveBackgroundColour().darker(0.16f) : buttonPressedColour();
    } else if(shouldDrawButtonAsHighlighted) {
        fill = button.getToggleState() ? buttonActiveBackgroundColour().brighter(0.08f) : buttonHoverColour();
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

    g.setColour(button.isEnabled() ? textPrimaryColour() : disabledTextColour());
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(button.getButtonText(), bounds, juce::Justification::centredLeft, false);

    auto fill = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
    auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();
    auto knob = button.getToggleState() ? buttonActiveTextColour() : textSecondaryColour().brighter(0.24f);

    if(! button.isEnabled()) {
        fill = surfaceBackgroundColour();
        border = buttonBorderColour();
        knob = disabledTextColour();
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
    auto fill = fieldBackgroundColour();
    auto border = buttonBorderColour();

    if(ticked) {
        fill = buttonActiveBackgroundColour();
        border = fieldFocusedBorderColour();
    } else if(shouldDrawButtonAsDown) {
        fill = buttonPressedColour();
    } else if(shouldDrawButtonAsHighlighted) {
        fill = buttonHoverColour();
    }

    if(! isEnabled) {
        fill = surfaceBackgroundColour();
        border = buttonBorderColour();
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(border);
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    if(ticked) {
        auto tick = getTickShape(0.75f);
        g.setColour(buttonActiveTextColour());
        g.fillPath(tick, tick.getTransformToScaleToFit(bounds.reduced(4.0f, 4.5f), false));
    }
}

void Theme::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(panelBackgroundColour());
    g.setColour(controlOutlineColour());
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
        g.setColour(controlOutlineColour().withAlpha(0.7f));
        g.drawLine(static_cast<float>(area.getX() + 6),
                   static_cast<float>(area.getCentreY()),
                   static_cast<float>(area.getRight() - 6),
                   static_cast<float>(area.getCentreY()),
                   1.0f);
        return;
    }

    auto itemBounds = area.reduced(3, 1);
    if(isHighlighted && isActive) {
        g.setColour(buttonActiveBackgroundColour());
        g.fillRect(itemBounds);
        g.setColour(fieldFocusedBorderColour());
        g.drawRect(itemBounds, 1);
    }

    auto colour = textColour != nullptr ? *textColour : (isActive ? textPrimaryColour() : disabledTextColour());
    if(isHighlighted && isActive) {
        colour = buttonActiveTextColour();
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
    g.setColour(fieldBackgroundColour());
    g.fillRoundedRectangle(bounds, 4.0f);

    auto outline = box.hasKeyboardFocus(true) ? fieldFocusedBorderColour() : fieldBorderColour();
    if(! box.isEnabled()) {
        outline = buttonBorderColour();
    } else if(isButtonDown) {
        outline = fieldFocusedBorderColour().brighter(0.12f);
    }

    g.setColour(outline);
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    const auto arrowArea =
        juce::Rectangle<float>(static_cast<float>(width - 24), 0.0f, 24.0f, static_cast<float>(height));
    juce::Path arrow;
    arrow.startNewSubPath(arrowArea.getCentreX() - 4.0f, arrowArea.getCentreY() - 2.0f);
    arrow.lineTo(arrowArea.getCentreX(), arrowArea.getCentreY() + 3.0f);
    arrow.lineTo(arrowArea.getCentreX() + 4.0f, arrowArea.getCentreY() - 2.0f);
    g.setColour(textSecondaryColour());
    g.strokePath(arrow, juce::PathStrokeType(1.7f));
}

auto Theme::getComboBoxFont(juce::ComboBox&) -> juce::Font
{
    return juce::FontOptions(13.0f);
}

void Theme::drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&)
{
    g.setColour(placeholderTextColour());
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
