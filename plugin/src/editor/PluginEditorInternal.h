#pragma once

#include "DidiCompensate/AppearanceMode.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>

namespace didi_compensate {
class AudioPluginAudioProcessorEditor;

namespace plugin_editor {
    enum class ResolvedAppearance { dark, light };

    struct EditorDimensions {
        int width;
        int height;
    };

    inline constexpr int presetDefaultItemId = 1;
    inline constexpr int presetRecentItemBaseId = 100;
    inline constexpr int presetLoadItemId = 10001;
    inline constexpr int presetSaveItemId = 10002;
    inline constexpr int presetResetItemId = 10003;
    inline constexpr auto externalLinkSymbol = "\xE2\x86\x97";
    inline constexpr float titleFontHeight = 28.0f;
    inline constexpr float subtitleFontHeight = 15.0f;
    inline constexpr float sectionHeaderFontHeight = 18.0f;
    inline constexpr float fieldLabelFontHeight = 13.0f;
    inline constexpr float channelNumberFontHeight = 15.0f;
    inline constexpr float channelTitleFontHeight = 16.0f;
    inline constexpr float channelRoleFontHeight = 12.0f;
    inline constexpr float channelValueFontHeight = 12.5f;
    inline constexpr float channelLagFontHeight = 14.0f;
    inline constexpr float channelGainLabelFontHeight = 11.5f;
    inline constexpr int channelPolarityButtonSize = 30;
    inline constexpr int channelMeterWidth = 14;
    inline constexpr double meterFloorDb = -96.0;
    inline constexpr std::array<int, 11> channelColumnWeights {4, 23, 10, 17, 10, 10, 8, 8, 9, 7, 14};

    void setCurrentAppearanceMode(AppearanceMode mode) noexcept;
    [[nodiscard]] AppearanceMode getCurrentAppearanceMode() noexcept;
    [[nodiscard]] ResolvedAppearance resolveAppearanceMode(AppearanceMode mode) noexcept;
    [[nodiscard]] bool useDarkAppearance() noexcept;

    [[nodiscard]] juce::Colour appBackgroundColour();
    [[nodiscard]] juce::Colour panelBackgroundColour();
    [[nodiscard]] juce::Colour surfaceBackgroundColour();
    [[nodiscard]] juce::Colour raisedSectionColour();
    [[nodiscard]] juce::Colour controlOutlineColour();
    [[nodiscard]] juce::Colour textPrimaryColour();
    [[nodiscard]] juce::Colour textSecondaryColour();
    [[nodiscard]] juce::Colour disabledTextColour();
    [[nodiscard]] juce::Colour textMutedColour();
    [[nodiscard]] juce::Colour accentPurpleColour();
    [[nodiscard]] juce::Colour accentTealColour();
    [[nodiscard]] juce::Colour accentGreenColour();
    [[nodiscard]] juce::Colour accentAmberColour();
    [[nodiscard]] juce::Colour accentRedColour();
    [[nodiscard]] juce::Colour accentNeutralColour();
    [[nodiscard]] juce::Colour buttonBackgroundColour();
    [[nodiscard]] juce::Colour buttonBorderColour();
    [[nodiscard]] juce::Colour buttonHoverColour();
    [[nodiscard]] juce::Colour buttonPressedColour();
    [[nodiscard]] juce::Colour buttonActiveBackgroundColour();
    [[nodiscard]] juce::Colour buttonActiveTextColour();
    [[nodiscard]] juce::Colour fieldBackgroundColour();
    [[nodiscard]] juce::Colour fieldBorderColour();
    [[nodiscard]] juce::Colour fieldFocusedBorderColour();
    [[nodiscard]] const juce::Image& getHeaderLogoImage();
    [[nodiscard]] juce::Colour placeholderTextColour();
    [[nodiscard]] juce::Colour knobBodyColour();
    [[nodiscard]] juce::Colour knobInnerFaceColour();
    [[nodiscard]] juce::Colour knobHighlightColour();
    [[nodiscard]] juce::Colour knobPointerColour();
    [[nodiscard]] juce::Colour knobInactiveArcColour();
    [[nodiscard]] juce::Colour knobActiveArcColour();
    [[nodiscard]] juce::Colour meterBackgroundColour();
    [[nodiscard]] juce::Colour meterOutlineColour();
    [[nodiscard]] juce::Colour meterGridColour();
    [[nodiscard]] juce::Colour meterGreenColour();
    [[nodiscard]] juce::Colour meterYellowColour();
    [[nodiscard]] juce::Colour meterRedColour();
    [[nodiscard]] juce::Colour confidenceMeterColour();
    [[nodiscard]] juce::Colour peakMarkerColour();
    [[nodiscard]] juce::Colour correlationMidColour();
    [[nodiscard]] juce::Colour listeningBackgroundColour();
    [[nodiscard]] juce::Colour listeningTextColour();
    [[nodiscard]] juce::Colour lockedBackgroundColour();
    [[nodiscard]] juce::Colour lockedBorderColour();
    [[nodiscard]] juce::Colour lockedTextColour();
    [[nodiscard]] juce::Colour warningBackgroundColour();
    [[nodiscard]] juce::Colour warningBorderColour();
    [[nodiscard]] juce::Colour warningTextColour();
    [[nodiscard]] juce::Colour errorBackgroundColour();
    [[nodiscard]] juce::Colour errorBorderColour();
    [[nodiscard]] juce::Colour errorTextColour();
    [[nodiscard]] juce::Colour bypassedBackgroundColour();
    [[nodiscard]] juce::Colour bypassedTextColour();

    [[nodiscard]] EditorDimensions getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept;
    [[nodiscard]] juce::String getInvertChannelPolarityParameterId(int channel);
    [[nodiscard]] juce::String getChannelPostGainParameterId(int channel);
    [[nodiscard]] juce::Colour getCorrelationColour(float correlation, bool available) noexcept;
    [[nodiscard]] juce::Colour getConfidenceFloorColour(double value) noexcept;
    [[nodiscard]] double levelToMeterProgress(float rms) noexcept;
    [[nodiscard]] double smoothVisualProgress(double currentValue,
                                              double targetValue,
                                              double riseSmoothing,
                                              double fallSmoothing) noexcept;
    [[nodiscard]] juce::String getDefaultHelpText();
    [[nodiscard]] juce::String translateHelpKey(const juce::String& key);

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
    [[nodiscard]] juce::File createBundledUserGuideFile();

    template <size_t Count>
    void drawVerticalScaleLabels(juce::Graphics& g,
                                 juce::Rectangle<int> bounds,
                                 const std::array<juce::String, Count>& labels,
                                 juce::Colour colour);

    class ChannelViewportContent final : public juce::Component
    {
    public:
        explicit ChannelViewportContent(AudioPluginAudioProcessorEditor& ownerIn);
        void paint(juce::Graphics& g) override;

    private:
        AudioPluginAudioProcessorEditor& owner;
    };

    class ControlsViewportContent final : public juce::Component
    {
    public:
        ControlsViewportContent();
    };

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
        EditorLookAndFeel();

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
        [[nodiscard]] juce::Font getComboBoxFont(juce::ComboBox&) override;
        void drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&) override;
        void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;
    };

    template <size_t Count>
    std::array<juce::Rectangle<int>, Count> splitHorizontalByWeights(juce::Rectangle<int> bounds,
                                                                     const std::array<int, Count>& weights)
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

            const auto width = juce::roundToInt(static_cast<float>(bounds.getWidth())
                                                * static_cast<float>(weights[index]) / static_cast<float>(totalWeight));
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
} // namespace plugin_editor
} // namespace didi_compensate
