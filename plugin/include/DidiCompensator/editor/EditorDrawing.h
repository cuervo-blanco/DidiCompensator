#pragma once

#include "DidiCompensator/editor/EditorTheme.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>

namespace didi_compensator {
class AudioPluginAudioProcessorEditor;
}

namespace didi_compensator::plugin_editor {
void drawComparisonLane(juce::Graphics& g,
                        juce::Rectangle<int> bounds,
                        float beforeValue,
                        float afterValue,
                        bool available,
                        juce::Colour accentColour);
void drawStageComparisonReadout(juce::Graphics& g,
                                juce::Rectangle<int> bounds,
                                float beforeValue,
                                float afterValue,
                                bool available,
                                juce::Colour afterColour);
void drawMetricChip(juce::Graphics& g,
                    juce::Rectangle<int> bounds,
                    const juce::String& label,
                    const juce::String& valueText,
                    double progress,
                    juce::Colour accentColour);
void drawDashboardCard(juce::Graphics& g, juce::Rectangle<int> bounds);
void drawCorrelationMeter(juce::Graphics& g,
                          juce::Rectangle<int> bounds,
                          float displayValue,
                          bool available,
                          juce::Colour markerColour);

template <size_t Count>
auto splitHorizontalByWeights(juce::Rectangle<int> bounds, const std::array<int, Count>& weights)
    -> std::array<juce::Rectangle<int>, Count>
{
    std::array<juce::Rectangle<int>, Count> result {};

    auto totalWeight = 0;
    for(const auto weight : weights) {
        totalWeight += weight;
    }

    auto remaining = bounds;
    for(size_t index = 0; index < Count; ++index) {
        if(index == Count - 1 || totalWeight <= 0) {
            result[index] = remaining;
            break;
        }

        const auto width = juce::roundToInt(static_cast<float>(bounds.getWidth()) * static_cast<float>(weights[index])
                                            / static_cast<float>(totalWeight));
        result[index] = remaining.removeFromLeft(std::min(width, remaining.getWidth()));
    }

    return result;
}

template <size_t Count>
void drawVerticalScaleLabels(juce::Graphics& g,
                             juce::Rectangle<int> bounds,
                             const std::array<juce::String, Count>& labels,
                             juce::Colour colour)
{
    if(bounds.isEmpty()) {
        return;
    }

    g.setColour(colour);
    g.setFont(9.0f);

    for(size_t index = 0; index < Count; ++index) {
        const auto ratio = Count == 1 ? 0.0f : static_cast<float>(index) / static_cast<float>(Count - 1);
        const auto y = juce::roundToInt(bounds.getY() + (bounds.getHeight() * ratio));
        auto rowBounds = juce::Rectangle<int>(bounds.getX(), y - 6, bounds.getWidth(), 12);
        if(index == 0) {
            rowBounds.setY(bounds.getY() - 1);
        } else if(index == Count - 1) {
            rowBounds.setY(bounds.getBottom() - rowBounds.getHeight() + 1);
        }

        g.drawText(labels[index], rowBounds, juce::Justification::centredRight, false);
    }
}

template <size_t Count>
void drawVerticalScaleLabelsAtPositions(juce::Graphics& g,
                                        juce::Rectangle<int> bounds,
                                        const std::array<juce::String, Count>& labels,
                                        const std::array<float, Count>& positions,
                                        juce::Colour colour)
{
    if(bounds.isEmpty()) {
        return;
    }

    g.setColour(colour);
    g.setFont(9.0f);

    for(size_t index = 0; index < Count; ++index) {
        const auto ratio = juce::jlimit(0.0f, 1.0f, positions[index]);
        const auto y = juce::roundToInt(bounds.getY() + (bounds.getHeight() * ratio));
        auto rowBounds = juce::Rectangle<int>(bounds.getX(), y - 6, bounds.getWidth(), 12);
        if(ratio <= 0.0f) {
            rowBounds.setY(bounds.getY() - 1);
        } else if(ratio >= 1.0f) {
            rowBounds.setY(bounds.getBottom() - rowBounds.getHeight() + 1);
        }

        g.drawText(labels[index], rowBounds, juce::Justification::centredRight, false);
    }
}

class VerticalMeterComponent final : public juce::Component
{
public:
    enum class Style { audioLevel, confidence };

    VerticalMeterComponent(double& progressIn, Style styleIn, const bool* clipActiveIn = nullptr);
    void paint(juce::Graphics& g) override;

private:
    double& progress;
    Style style;
    const bool* clipActive;
};

class EditorLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit EditorLookAndFeel(AppearanceMode mode = getCurrentAppearanceMode());
    [[nodiscard]] auto appearanceMode() const noexcept -> AppearanceMode
    {
        return appearance;
    }

    void drawRotarySlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override;
    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;
    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics& g,
                           const juce::Rectangle<int>& area,
                           bool isSeparator,
                           bool isActive,
                           bool isHighlighted,
                           bool isTicked,
                           bool hasSubMenu,
                           const juce::String& text,
                           const juce::String& shortcutKeyText,
                           const juce::Drawable* icon,
                           const juce::Colour* textColour) override;
    void drawComboBox(juce::Graphics& g,
                      int width,
                      int height,
                      bool isButtonDown,
                      int buttonX,
                      int buttonY,
                      int buttonW,
                      int buttonH,
                      juce::ComboBox& box) override;
    auto createComboBoxTextBox(juce::ComboBox& box) -> juce::Label* override;
    [[nodiscard]] auto getComboBoxFont(juce::ComboBox&) -> juce::Font override;
    void drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;

private:
    AppearanceMode appearance;
};
} // namespace didi_compensator::plugin_editor
