#include "DidiCompensator/editor/EditorDrawing.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::plugin_editor {
namespace {
    constexpr auto appearanceToggleComponentId = "appearance-toggle";

    void drawMoonIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, juce::Colour cutoutColour)
    {
        const auto diameter = std::min(bounds.getWidth(), bounds.getHeight()) * 0.72f;
        const auto x = bounds.getCentreX() - (diameter * 0.5f);
        const auto y = bounds.getCentreY() - (diameter * 0.5f);
        const auto offset = diameter * 0.22f;

        g.setColour(colour);
        g.fillEllipse(x, y, diameter, diameter);
        g.setColour(cutoutColour);
        g.fillEllipse(x + offset, y - (diameter * 0.04f), diameter, diameter);
    }

    void drawSunIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
    {
        const auto radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.18f;
        const auto centre = bounds.getCentre();
        const auto rayInner = radius + 1.0f;
        const auto rayOuter = radius + 4.0f;

        g.setColour(colour);
        g.fillEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

        for(int rayIndex = 0; rayIndex < 8; ++rayIndex) {
            const auto angle = juce::MathConstants<float>::twoPi * static_cast<float>(rayIndex) / 8.0f;
            const auto startX = centre.x + std::cos(angle) * rayInner;
            const auto startY = centre.y + std::sin(angle) * rayInner;
            const auto endX = centre.x + std::cos(angle) * rayOuter;
            const auto endY = centre.y + std::sin(angle) * rayOuter;
            g.drawLine(startX, startY, endX, endY, 1.2f);
        }
    }
} // namespace

void drawComparisonLane(juce::Graphics& g,
                        juce::Rectangle<int> bounds,
                        float beforeValue,
                        float afterValue,
                        bool available,
                        juce::Colour accentColour)
{
    if(bounds.isEmpty()) {
        return;
    }

    const auto trackBounds = bounds.toFloat();
    const auto centerX = trackBounds.getCentreX();
    const auto beforeX =
        available ? juce::jmap(
            juce::jlimit(-1.0f, 1.0f, beforeValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
                  : centerX;
    const auto afterX =
        available
            ? juce::jmap(juce::jlimit(-1.0f, 1.0f, afterValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
            : centerX;

    g.setColour(meterBackgroundColour());
    g.fillRect(trackBounds);
    g.setColour(controlOutlineColour().withAlpha(0.45f));
    g.drawRect(trackBounds, 1.0f);
    g.setColour(textSecondaryColour().withAlpha(0.35f));
    g.drawLine(centerX, trackBounds.getY(), centerX, trackBounds.getBottom(), 1.0f);

    if(available) {
        auto fillBounds = trackBounds.reduced(1.0f, 3.0f);
        fillBounds.setLeft(std::min(beforeX, afterX));
        fillBounds.setRight(std::max(beforeX, afterX));

        if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
            g.setColour(accentColour.withAlpha(0.24f));
            g.fillRect(fillBounds);
        }
    }

    constexpr auto beforeRadius = 4.2f;
    constexpr auto afterRadius = 5.3f;
    g.setColour(available ? textSecondaryColour() : textMutedColour());
    g.fillEllipse(
        beforeX - beforeRadius, trackBounds.getCentreY() - beforeRadius, beforeRadius * 2.0f, beforeRadius * 2.0f);
    g.setColour(available ? accentColour : accentNeutralColour());
    g.fillEllipse(afterX - afterRadius, trackBounds.getCentreY() - afterRadius, afterRadius * 2.0f, afterRadius * 2.0f);
}

void drawStageComparisonReadout(juce::Graphics& g,
                                juce::Rectangle<int> bounds,
                                float beforeValue,
                                float afterValue,
                                bool available,
                                juce::Colour afterColour)
{
    if(bounds.isEmpty()) {
        return;
    }

    auto labelRow = bounds.removeFromTop(16);
    auto valueRow = bounds.removeFromTop(30);
    constexpr int arrowWidth = 28;
    const auto columnWidth = std::max(1, (labelRow.getWidth() - arrowWidth) / 2);

    auto beforeLabelBounds = labelRow.removeFromLeft(columnWidth);
    labelRow.removeFromLeft(arrowWidth);
    auto afterLabelBounds = labelRow;

    auto beforeValueBounds = valueRow.removeFromLeft(columnWidth);
    auto arrowValueBounds = valueRow.removeFromLeft(arrowWidth);
    auto afterValueBounds = valueRow;

    g.setColour(textSecondaryColour());
    g.setFont(11.0f);
    g.drawText(juce::translate("Before"), beforeLabelBounds, juce::Justification::centred, false);
    g.drawText(juce::translate("After"), afterLabelBounds, juce::Justification::centred, false);

    g.setColour(textSecondaryColour().withAlpha(0.85f));
    g.setFont(18.0f);
    g.drawText(
        juce::String(juce::CharPointer_UTF8("\xE2\x86\x92")), arrowValueBounds, juce::Justification::centred, false);

    g.setFont(19.0f);
    g.setColour(available ? textPrimaryColour() : disabledTextColour());
    g.drawText(available ? juce::String(beforeValue, 4) : juce::String("--"),
               beforeValueBounds,
               juce::Justification::centred,
               false);
    g.setColour(available ? afterColour : disabledTextColour());
    g.drawText(available ? juce::String(afterValue, 4) : juce::String("--"),
               afterValueBounds,
               juce::Justification::centred,
               false);
}

void drawMetricChip(juce::Graphics& g,
                    juce::Rectangle<int> bounds,
                    const juce::String& label,
                    const juce::String& valueText,
                    double progress,
                    juce::Colour accentColour)
{
    if(bounds.isEmpty()) {
        return;
    }

    const auto floatBounds = bounds.toFloat();
    if(floatBounds.isEmpty()) {
        return;
    }

    g.setColour(meterBackgroundColour());
    g.fillRect(floatBounds);
    g.setColour(controlOutlineColour().withAlpha(0.45f));
    g.drawRect(floatBounds, 1.0f);

    auto fillBounds = floatBounds.reduced(1.0f, 1.0f);
    fillBounds.setWidth(fillBounds.getWidth() * static_cast<float>(juce::jlimit(0.0, 1.0, progress)));
    if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
        g.setColour(accentColour.withAlpha(0.28f));
        g.fillRect(fillBounds);
    }

    auto textBounds = bounds.reduced(8, 0);
    auto valueBounds = textBounds.removeFromRight(44);
    g.setColour(textSecondaryColour());
    g.setFont(10.0f);
    g.drawText(label, textBounds, juce::Justification::centredLeft, false);
    g.setColour(textPrimaryColour());
    g.setFont(10.5f);
    g.drawText(valueText, valueBounds, juce::Justification::centredRight, false);
}

void drawDashboardCard(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    if(bounds.isEmpty()) {
        return;
    }

    g.setColour(appBackgroundColour());
    g.fillRect(bounds);
}

void drawCorrelationMeter(juce::Graphics& g,
                          juce::Rectangle<int> bounds,
                          float displayValue,
                          bool available,
                          juce::Colour markerColour)
{
    if(bounds.isEmpty()) {
        return;
    }

    const auto trackBounds = bounds.toFloat();
    const auto centerX = trackBounds.getCentreX();
    const auto indicatorX =
        available ? juce::jmap(
            juce::jlimit(-1.0f, 1.0f, displayValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
                  : centerX;

    juce::ColourGradient gradient(meterRedColour(),
                                  trackBounds.getX(),
                                  trackBounds.getCentreY(),
                                  meterGreenColour(),
                                  trackBounds.getRight(),
                                  trackBounds.getCentreY(),
                                  false);
    gradient.addColour(0.5, correlationMidColour());
    g.setGradientFill(gradient);
    g.fillRect(trackBounds);
    if(! available) {
        g.setColour(appBackgroundColour().withAlpha(0.48f));
        g.fillRect(trackBounds);
    }

    g.setColour(textSecondaryColour().withAlpha(0.35f));
    g.drawLine(centerX, trackBounds.getY() - 1.0f, centerX, trackBounds.getBottom() + 1.0f, 1.2f);

    const auto markerHeight = std::max(trackBounds.getHeight() * 3.0f, trackBounds.getHeight() + 10.0f);
    auto markerBounds =
        juce::Rectangle<float>(indicatorX - 1.0f, trackBounds.getCentreY() - (markerHeight * 0.5f), 2.0f, markerHeight);
    g.setColour(available ? markerColour : disabledTextColour());
    g.fillRect(markerBounds);
}

VerticalMeterComponent::VerticalMeterComponent(double& progressIn, Style styleIn, const bool* clipActiveIn)
    : progress(progressIn), style(styleIn), clipActive(clipActiveIn)
{
    setOpaque(false);
}

void VerticalMeterComponent::paint(juce::Graphics& g)
{
    const ScopedTheme theme(*this);
    auto bounds = getLocalBounds().toFloat();
    if(bounds.isEmpty()) {
        return;
    }

    g.setColour(meterBackgroundColour());
    g.fillRect(bounds);
    g.setColour(meterOutlineColour());
    g.drawRect(bounds, 1.0f);

    auto meterBounds = bounds.reduced(2.0f);
    if(meterBounds.isEmpty()) {
        return;
    }

    const auto clampedProgress = static_cast<float>(juce::jlimit(0.0, 1.0, progress));
    auto fillBounds = meterBounds;
    const auto fillHeight = fillBounds.getHeight() * clampedProgress;
    fillBounds.removeFromTop(fillBounds.getHeight() - fillHeight);

    if(fillBounds.getHeight() > 0.0f) {
        if(style == Style::audioLevel) {
            juce::ColourGradient levelGradient(meterRedColour(),
                                               meterBounds.getCentreX(),
                                               meterBounds.getY(),
                                               meterGreenColour(),
                                               meterBounds.getCentreX(),
                                               meterBounds.getBottom(),
                                               false);
            levelGradient.addColour(0.28, meterYellowColour());
            g.setGradientFill(levelGradient);
        } else {
            g.setColour(confidenceMeterColour());
        }

        g.fillRect(fillBounds);
    }

    g.setColour(meterGridColour());
    for(int markerIndex = 1; markerIndex < 20; ++markerIndex) {
        const auto marker = static_cast<float>(markerIndex) / 20.0f;
        const auto y = bounds.getBottom() - (bounds.getHeight() * marker);
        g.drawLine(bounds.getX() + 1.0f, y, bounds.getRight() - 1.0f, y, 0.55f);
    }

    if(style == Style::audioLevel && clampedProgress > 0.0f) {
        const auto peakY = fillBounds.getY();
        g.setColour(peakMarkerColour());
        g.drawHorizontalLine(juce::roundToInt(peakY), bounds.getX() + 1.0f, bounds.getRight() - 1.0f);
    }

    if(style == Style::audioLevel && clipActive != nullptr && *clipActive) {
        auto clipBounds = bounds.toNearestInt().removeFromTop(5).reduced(2, 1).toFloat();
        if(! clipBounds.isEmpty()) {
            g.setColour(meterRedColour().brighter(0.2f));
            g.fillRect(clipBounds);
        }
    }
}

EditorLookAndFeel::EditorLookAndFeel(AppearanceMode mode) : appearance(mode)
{
    const ScopedTheme theme(appearance);
    setColour(juce::PopupMenu::backgroundColourId, panelBackgroundColour());
    setColour(juce::PopupMenu::textColourId, textPrimaryColour());
    setColour(juce::PopupMenu::highlightedBackgroundColourId, buttonActiveBackgroundColour());
    setColour(juce::PopupMenu::highlightedTextColourId, buttonActiveTextColour());
    setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
    setColour(juce::ComboBox::textColourId, textPrimaryColour());
    setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
    setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
    setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
    setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
    setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
}

void EditorLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                         int x,
                                         int y,
                                         int width,
                                         int height,
                                         float sliderPosProportional,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle,
                                         juce::Slider& slider)
{
    const ScopedTheme theme(appearance);
    const auto side = static_cast<float>(std::min(width, height));
    auto bounds = juce::Rectangle<float>(static_cast<float>(x) + ((static_cast<float>(width) - side) * 0.5f),
                                         static_cast<float>(y) + ((static_cast<float>(height) - side) * 0.5f),
                                         side,
                                         side);
    const auto radius = (std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f) - 1.0f;
    const auto center = bounds.getCentre();
    const auto angle = rotaryStartAngle + (sliderPosProportional * (rotaryEndAngle - rotaryStartAngle));

    auto outerArc = bounds.reduced(radius * 0.11f);
    const auto arcThickness = radius * 0.12f;
    juce::Path inactiveArc;
    inactiveArc.addCentredArc(center.x,
                              center.y,
                              outerArc.getWidth() * 0.5f,
                              outerArc.getHeight() * 0.5f,
                              0.0f,
                              rotaryStartAngle,
                              rotaryEndAngle,
                              true);
    g.setColour(slider.isEnabled() ? knobInactiveArcColour() : disabledTextColour().withAlpha(0.45f));
    g.strokePath(inactiveArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved));

    juce::Path activeArc;
    activeArc.addCentredArc(center.x,
                            center.y,
                            outerArc.getWidth() * 0.5f,
                            outerArc.getHeight() * 0.5f,
                            0.0f,
                            rotaryStartAngle,
                            angle,
                            true);
    g.setColour(slider.isEnabled() ? knobActiveArcColour() : disabledTextColour().withAlpha(0.6f));
    g.strokePath(activeArc, juce::PathStrokeType(arcThickness, juce::PathStrokeType::curved));

    g.setColour(slider.isEnabled() ? knobBodyColour() : knobBodyColour().interpolatedWith(disabledTextColour(), 0.30f));
    g.fillEllipse(bounds.reduced(radius * 0.14f));

    auto faceBounds = bounds.reduced(radius * 0.33f);
    g.setColour(slider.isEnabled() ? knobInnerFaceColour()
                                   : knobInnerFaceColour().interpolatedWith(disabledTextColour(), 0.40f));
    g.fillEllipse(faceBounds);

    juce::Path highlightArc;
    const auto highlightBounds = faceBounds.reduced(faceBounds.getWidth() * 0.04f, faceBounds.getHeight() * 0.04f);
    highlightArc.addCentredArc(center.x,
                               center.y,
                               highlightBounds.getWidth() * 0.5f,
                               highlightBounds.getHeight() * 0.5f,
                               0.0f,
                               juce::MathConstants<float>::pi * 1.10f,
                               juce::MathConstants<float>::pi * 1.90f,
                               true);
    g.setColour(slider.isEnabled() ? knobHighlightColour() : knobHighlightColour().withAlpha(0.40f));
    g.strokePath(highlightArc, juce::PathStrokeType(std::max(1.2f, radius * 0.055f), juce::PathStrokeType::curved));

    juce::Path pointer;
    const auto pointerLength = radius * 0.42f;
    const auto pointerThickness = std::max(1.4f, radius * 0.055f);
    pointer.addRectangle(-pointerThickness * 0.5f, -(faceBounds.getHeight() * 0.5f), pointerThickness, pointerLength);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(center.x, center.y));

    g.setColour(slider.isEnabled() ? knobPointerColour() : disabledTextColour());
    g.fillPath(pointer);
}

void EditorLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    const ScopedTheme theme(appearance);
    auto bounds = button.getLocalBounds().toFloat();
    auto fill = backgroundColour;

    if(button.getToggleState()) {
        fill = buttonActiveBackgroundColour();
    } else if(shouldDrawButtonAsDown) {
        fill = buttonPressedColour();
    } else if(shouldDrawButtonAsHighlighted) {
        fill = buttonHoverColour();
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 5.0f);
    g.setColour(button.getToggleState() ? buttonActiveBackgroundColour() : buttonBorderColour());
    g.drawRoundedRectangle(bounds.reduced(0.5f), 5.0f, 1.0f);
}

void EditorLookAndFeel::drawToggleButton(juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool shouldDrawButtonAsHighlighted,
                                         bool shouldDrawButtonAsDown)
{
    const ScopedTheme theme(appearance);
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);

    if(button.getComponentID() == appearanceToggleComponentId) {
        auto switchBounds = bounds.reduced(1.0f, 2.0f);
        auto fill = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
        auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();
        auto knob = button.getToggleState() ? buttonActiveTextColour() : textPrimaryColour();

        if(! button.isEnabled()) {
            fill = fill.interpolatedWith(disabledTextColour(), 0.55f);
            border = border.interpolatedWith(disabledTextColour(), 0.45f);
            knob = disabledTextColour();
        } else if(shouldDrawButtonAsDown) {
            fill = fill.darker(0.14f);
        } else if(shouldDrawButtonAsHighlighted) {
            fill = fill.brighter(0.08f);
        }

        const auto radius = switchBounds.getHeight() * 0.5f;
        g.setColour(fill);
        g.fillRoundedRectangle(switchBounds, radius);
        g.setColour(border);
        g.drawRoundedRectangle(switchBounds, radius, 1.0f);

        const auto iconAreaWidth = switchBounds.getWidth() * 0.5f;
        auto moonBounds =
            juce::Rectangle<float>(switchBounds.getX(), switchBounds.getY(), iconAreaWidth, switchBounds.getHeight())
                .reduced(6.0f, 4.0f);
        auto sunBounds =
            juce::Rectangle<float>(
                switchBounds.getX() + iconAreaWidth, switchBounds.getY(), iconAreaWidth, switchBounds.getHeight())
                .reduced(6.0f, 4.0f);
        drawMoonIcon(g, moonBounds, textSecondaryColour().withAlpha(0.70f), fill);
        drawSunIcon(g, sunBounds, textSecondaryColour().withAlpha(0.70f));

        auto knobBounds = switchBounds.reduced(1.5f);
        const auto knobSize = knobBounds.getHeight();
        knobBounds.setX(button.getToggleState() ? knobBounds.getRight() - knobSize : knobBounds.getX());
        knobBounds.setWidth(knobSize);
        g.setColour(knob);
        g.fillEllipse(knobBounds);

        auto knobIconBounds = knobBounds.reduced(knobBounds.getWidth() * 0.18f, knobBounds.getHeight() * 0.18f);
        const auto knobIconColour =
            button.getToggleState() ? buttonActiveBackgroundColour().brighter(0.18f) : appBackgroundColour();
        if(button.getToggleState()) {
            drawSunIcon(g, knobIconBounds, knobIconColour);
        } else {
            drawMoonIcon(g, knobIconBounds, knobIconColour, knob);
        }
        return;
    }

    auto switchArea = bounds;
    switchArea.setWidth(std::min(46.0f, bounds.getWidth()));
    auto textArea = bounds;
    textArea.removeFromLeft(switchArea.getWidth() + 8.0f);

    const auto switchHeight = juce::jlimit(18.0f, 24.0f, switchArea.getHeight() - 4.0f);
    const auto switchWidth = switchHeight * 1.9f;
    auto switchBounds = juce::Rectangle<float>(
        switchArea.getX(), switchArea.getCentreY() - (switchHeight * 0.5f), switchWidth, switchHeight);

    auto backgroundColour = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
    auto borderColour = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBorderColour();
    auto knobColour = button.getToggleState() ? buttonActiveTextColour() : textSecondaryColour();

    if(! button.isEnabled()) {
        backgroundColour = backgroundColour.interpolatedWith(disabledTextColour(), 0.55f);
        borderColour = borderColour.interpolatedWith(disabledTextColour(), 0.45f);
        knobColour = disabledTextColour();
    } else if(shouldDrawButtonAsDown) {
        backgroundColour = backgroundColour.darker(0.18f);
    } else if(shouldDrawButtonAsHighlighted) {
        backgroundColour = backgroundColour.brighter(0.08f);
    }

    g.setColour(backgroundColour);
    g.fillRoundedRectangle(switchBounds, switchBounds.getHeight() * 0.5f);
    g.setColour(borderColour);
    g.drawRoundedRectangle(switchBounds.reduced(0.5f), switchBounds.getHeight() * 0.5f, 1.0f);

    const auto knobDiameter = switchBounds.getHeight() - 2.0f;
    const auto knobX =
        button.getToggleState() ? switchBounds.getRight() - knobDiameter - 1.0f : switchBounds.getX() + 1.0f;
    auto knobBounds = juce::Rectangle<float>(knobX, switchBounds.getY() + 1.0f, knobDiameter, knobDiameter);
    g.setColour(knobColour);
    g.fillEllipse(knobBounds);

    g.setColour(button.isEnabled() ? textPrimaryColour() : disabledTextColour());
    g.setFont(juce::FontOptions(std::max(12.5f, button.getHeight() * 0.5f)));
    g.drawText(button.getButtonText(), textArea.toNearestInt(), juce::Justification::centredLeft, false);
}

void EditorLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    const ScopedTheme theme(appearance);
    g.fillAll(panelBackgroundColour());
    g.setColour(controlOutlineColour().withAlpha(0.65f));
    g.drawRect(0, 0, width, height, 1);
}

void EditorLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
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
    const ScopedTheme theme(appearance);
    juce::ignoreUnused(icon, hasSubMenu);

    if(isSeparator) {
        g.setColour(controlOutlineColour().withAlpha(0.45f));
        g.drawLine(static_cast<float>(area.getX() + 8),
                   static_cast<float>(area.getCentreY()),
                   static_cast<float>(area.getRight() - 8),
                   static_cast<float>(area.getCentreY()),
                   1.0f);
        return;
    }

    auto itemBounds = area.reduced(4, 1).toFloat();
    if(isHighlighted) {
        g.setColour(buttonActiveBackgroundColour());
        g.fillRoundedRectangle(itemBounds, 4.0f);
    }

    auto foreground = textColour != nullptr ? *textColour : textPrimaryColour();
    if(! isActive) {
        foreground = disabledTextColour();
    } else if(isHighlighted) {
        foreground = buttonActiveTextColour();
    }

    g.setColour(foreground);
    g.setFont(13.0f);
    auto textBounds = area.reduced(12, 0);
    if(isTicked) {
        g.drawText(juce::String(juce::CharPointer_UTF8("\xE2\x9C\x93")),
                   textBounds.removeFromLeft(18),
                   juce::Justification::centred,
                   false);
    } else {
        textBounds.removeFromLeft(18);
    }

    g.drawText(text, textBounds.removeFromLeft(textBounds.getWidth() - 72), juce::Justification::centredLeft, false);
    g.setColour(foreground.withAlpha(0.65f));
    g.drawText(shortcutKeyText, textBounds, juce::Justification::centredRight, false);
}

void EditorLookAndFeel::drawComboBox(juce::Graphics& g,
                                     int width,
                                     int height,
                                     bool isButtonDown,
                                     int buttonX,
                                     int buttonY,
                                     int buttonW,
                                     int buttonH,
                                     juce::ComboBox& box)
{
    const ScopedTheme theme(appearance);
    juce::ignoreUnused(buttonX, buttonY, buttonW, buttonH);

    auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(fieldBackgroundColour());
    g.fillRoundedRectangle(bounds, 4.0f);

    const auto outline =
        box.hasKeyboardFocus(true) ? fieldFocusedBorderColour() : controlOutlineColour().withAlpha(0.9f);
    g.setColour(outline);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);

    auto arrowArea = juce::Rectangle<float>(bounds.getRight() - 22.0f, 0.0f, 18.0f, bounds.getHeight());
    juce::Path arrow;
    const auto arrowCenter = arrowArea.getCentre();
    arrow.startNewSubPath(arrowCenter.x - 4.0f, arrowCenter.y - 2.0f);
    arrow.lineTo(arrowCenter.x, arrowCenter.y + 3.0f);
    arrow.lineTo(arrowCenter.x + 4.0f, arrowCenter.y - 2.0f);

    g.setColour(isButtonDown ? textPrimaryColour() : textSecondaryColour());
    g.strokePath(arrow, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

auto EditorLookAndFeel::createComboBoxTextBox(juce::ComboBox&) -> juce::Label*
{
    const ScopedTheme theme(appearance);
    auto* label = new juce::Label({}, {});
    label->setColour(juce::Label::textColourId, textPrimaryColour());
    label->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    label->setColour(juce::Label::outlineWhenEditingColourId, juce::Colours::transparentBlack);
    return label;
}

auto EditorLookAndFeel::getComboBoxFont(juce::ComboBox&) -> juce::Font
{
    const ScopedTheme theme(appearance);
    return juce::FontOptions(14.0f);
}

void EditorLookAndFeel::drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&)
{
    const ScopedTheme theme(appearance);
    g.setColour(placeholderTextColour());
    g.setFont(getComboBoxFont(box));
    g.drawText(box.getTextWhenNothingSelected(),
               box.getLocalBounds().reduced(10, 0).withTrimmedRight(22),
               juce::Justification::centredLeft,
               false);
}

void EditorLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    const ScopedTheme theme(appearance);
    label.setBounds(box.getLocalBounds().reduced(10, 0).withTrimmedRight(22));
    label.setFont(getComboBoxFont(box));
    label.setColour(juce::Label::textColourId, box.findColour(juce::ComboBox::textColourId));
    label.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label.setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
}
} // namespace didi_compensator::plugin_editor
