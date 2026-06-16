#pragma once

#include "DidiCompensate/AppearanceMode.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>

namespace didi_compensate::plugin_editor {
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
[[nodiscard]] juce::Colour getCorrelationColour(float correlation, bool available) noexcept;
[[nodiscard]] juce::Colour getConfidenceFloorColour(double value) noexcept;
} // namespace didi_compensate::plugin_editor
