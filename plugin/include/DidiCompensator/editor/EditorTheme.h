#pragma once

#include "DidiCompensator/AppearanceMode.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>

namespace didi_compensator::plugin_editor {
enum class ResolvedAppearance { dark, light };

// Drawing helpers use a lexical context owned by the current editor/look-and-feel.
// Nested draws restore the previous context, so separate instances never change
// each other's palette. The fallback mode is for standalone application chrome.
class ScopedTheme
{
public:
    explicit ScopedTheme(AppearanceMode mode) noexcept;
    explicit ScopedTheme(const juce::Component& component) noexcept;
    ~ScopedTheme();
    ScopedTheme(const ScopedTheme&) = delete;
    auto operator=(const ScopedTheme&) -> ScopedTheme& = delete;

private:
    int previous;
};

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
[[nodiscard]] auto getCurrentAppearanceMode() noexcept -> AppearanceMode;
[[nodiscard]] auto resolveAppearanceMode(AppearanceMode mode) noexcept -> ResolvedAppearance;
[[nodiscard]] auto useDarkAppearance() noexcept -> bool;

[[nodiscard]] auto appBackgroundColour() -> juce::Colour;
[[nodiscard]] auto panelBackgroundColour() -> juce::Colour;
[[nodiscard]] auto surfaceBackgroundColour() -> juce::Colour;
[[nodiscard]] auto raisedSectionColour() -> juce::Colour;
[[nodiscard]] auto controlOutlineColour() -> juce::Colour;
[[nodiscard]] auto textPrimaryColour() -> juce::Colour;
[[nodiscard]] auto textSecondaryColour() -> juce::Colour;
[[nodiscard]] auto disabledTextColour() -> juce::Colour;
[[nodiscard]] auto textMutedColour() -> juce::Colour;
[[nodiscard]] auto accentPurpleColour() -> juce::Colour;
[[nodiscard]] auto accentTealColour() -> juce::Colour;
[[nodiscard]] auto accentGreenColour() -> juce::Colour;
[[nodiscard]] auto accentAmberColour() -> juce::Colour;
[[nodiscard]] auto accentRedColour() -> juce::Colour;
[[nodiscard]] auto accentNeutralColour() -> juce::Colour;
[[nodiscard]] auto buttonBackgroundColour() -> juce::Colour;
[[nodiscard]] auto buttonBorderColour() -> juce::Colour;
[[nodiscard]] auto buttonHoverColour() -> juce::Colour;
[[nodiscard]] auto buttonPressedColour() -> juce::Colour;
[[nodiscard]] auto buttonActiveBackgroundColour() -> juce::Colour;
[[nodiscard]] auto buttonActiveTextColour() -> juce::Colour;
[[nodiscard]] auto fieldBackgroundColour() -> juce::Colour;
[[nodiscard]] auto fieldBorderColour() -> juce::Colour;
[[nodiscard]] auto fieldFocusedBorderColour() -> juce::Colour;
[[nodiscard]] auto getHeaderLogoImage() -> const juce::Image&;
[[nodiscard]] auto placeholderTextColour() -> juce::Colour;
[[nodiscard]] auto knobBodyColour() -> juce::Colour;
[[nodiscard]] auto knobInnerFaceColour() -> juce::Colour;
[[nodiscard]] auto knobHighlightColour() -> juce::Colour;
[[nodiscard]] auto knobPointerColour() -> juce::Colour;
[[nodiscard]] auto knobInactiveArcColour() -> juce::Colour;
[[nodiscard]] auto knobActiveArcColour() -> juce::Colour;
[[nodiscard]] auto meterBackgroundColour() -> juce::Colour;
[[nodiscard]] auto meterOutlineColour() -> juce::Colour;
[[nodiscard]] auto meterGridColour() -> juce::Colour;
[[nodiscard]] auto meterGreenColour() -> juce::Colour;
[[nodiscard]] auto meterYellowColour() -> juce::Colour;
[[nodiscard]] auto meterRedColour() -> juce::Colour;
[[nodiscard]] auto confidenceMeterColour() -> juce::Colour;
[[nodiscard]] auto peakMarkerColour() -> juce::Colour;
[[nodiscard]] auto correlationMidColour() -> juce::Colour;
[[nodiscard]] auto listeningBackgroundColour() -> juce::Colour;
[[nodiscard]] auto listeningTextColour() -> juce::Colour;
[[nodiscard]] auto lockedBackgroundColour() -> juce::Colour;
[[nodiscard]] auto lockedBorderColour() -> juce::Colour;
[[nodiscard]] auto lockedTextColour() -> juce::Colour;
[[nodiscard]] auto warningBackgroundColour() -> juce::Colour;
[[nodiscard]] auto warningBorderColour() -> juce::Colour;
[[nodiscard]] auto warningTextColour() -> juce::Colour;
[[nodiscard]] auto errorBackgroundColour() -> juce::Colour;
[[nodiscard]] auto errorBorderColour() -> juce::Colour;
[[nodiscard]] auto errorTextColour() -> juce::Colour;
[[nodiscard]] auto bypassedBackgroundColour() -> juce::Colour;
[[nodiscard]] auto bypassedTextColour() -> juce::Colour;

[[nodiscard]] auto getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept -> EditorDimensions;
[[nodiscard]] auto getCorrelationColour(float correlation, bool available) noexcept -> juce::Colour;
[[nodiscard]] auto getConfidenceFloorColour(double value) noexcept -> juce::Colour;
} // namespace didi_compensator::plugin_editor
