#include "DidiCompensate/editor/EditorTheme.h"

#include <BinaryData.h>

namespace didi_compensate::plugin_editor {
namespace {
    AppearanceMode currentAppearanceMode = AppearanceMode::dark;

    const juce::Image& getLightHeaderLogoImage()
    {
        static const auto logoImage = juce::ImageCache::getFromMemory(BinaryData::DidiCompensate_Logo_002_png,
                                                                      BinaryData::DidiCompensate_Logo_002_pngSize);
        return logoImage;
    }

    const juce::Image& getDarkHeaderLogoImage()
    {
        static const auto logoImage = juce::ImageCache::getFromMemory(
            BinaryData::DidiCompensate_Logo_002_dark_mode_png, BinaryData::DidiCompensate_Logo_002_dark_mode_pngSize);
        return logoImage;
    }
} // namespace

void setCurrentAppearanceMode(AppearanceMode mode) noexcept
{
    currentAppearanceMode = mode;
}

AppearanceMode getCurrentAppearanceMode() noexcept
{
    return currentAppearanceMode;
}

ResolvedAppearance resolveAppearanceMode(AppearanceMode mode) noexcept
{
    switch(mode) {
        case AppearanceMode::system:
            return juce::Desktop::getInstance().isDarkModeActive() ? ResolvedAppearance::dark
                                                                   : ResolvedAppearance::light;
        case AppearanceMode::light:
            return ResolvedAppearance::light;
        case AppearanceMode::dark:
        default:
            return ResolvedAppearance::dark;
    }
}

bool useDarkAppearance() noexcept
{
    return resolveAppearanceMode(currentAppearanceMode) == ResolvedAppearance::dark;
}

juce::Colour appBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x12, 0x15, 0x17) : juce::Colour::fromRGB(0xF4, 0xF6, 0xF6);
}

juce::Colour panelBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B) : juce::Colour::fromRGB(0xEB, 0xEE, 0xEE);
}

juce::Colour surfaceBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x20, 0x26, 0x2A) : juce::Colour::fromRGB(0xE1, 0xE5, 0xE5);
}

juce::Colour raisedSectionColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2E, 0x36, 0x3A) : juce::Colour::fromRGB(0xCD, 0xD3, 0xD5);
}

juce::Colour controlOutlineColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x42, 0x4B, 0x50) : juce::Colour::fromRGB(0x97, 0xA0, 0xA5);
}

juce::Colour textPrimaryColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xE1, 0xE5, 0xE5) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

juce::Colour textSecondaryColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xAE, 0xB6, 0xB8) : juce::Colour::fromRGB(0x47, 0x50, 0x55);
}

juce::Colour disabledTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70) : juce::Colour::fromRGB(0x90, 0x97, 0x9B);
}

juce::Colour textMutedColour()
{
    return disabledTextColour();
}

juce::Colour accentPurpleColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x68, 0x2F, 0xB1) : juce::Colour::fromRGB(0x7C, 0x63, 0xFF);
}

juce::Colour accentTealColour()
{
    return accentPurpleColour();
}

juce::Colour accentGreenColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x39, 0xBC, 0x58) : juce::Colour::fromRGB(0x16, 0xB3, 0x46);
}

juce::Colour accentAmberColour()
{
    return juce::Colour::fromRGB(0xE9, 0xC1, 0x45);
}

juce::Colour accentRedColour()
{
    return juce::Colour::fromRGB(0xD8, 0x2F, 0x2F);
}

juce::Colour accentNeutralColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70) : juce::Colour::fromRGB(0x7C, 0x85, 0x8A);
}

juce::Colour buttonBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x25, 0x2C, 0x30) : juce::Colour::fromRGB(0xF5, 0xF7, 0xF7);
}

juce::Colour buttonBorderColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49) : juce::Colour::fromRGB(0xA0, 0xA9, 0xAE);
}

juce::Colour buttonHoverColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x30, 0x39, 0x3E) : juce::Colour::fromRGB(0xE8, 0xEC, 0xEC);
}

juce::Colour buttonPressedColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x14, 0x15) : juce::Colour::fromRGB(0xD7, 0xDD, 0xDE);
}

juce::Colour buttonActiveBackgroundColour()
{
    return useDarkAppearance() ? accentPurpleColour() : juce::Colour::fromRGB(0x6E, 0x58, 0xF4);
}

juce::Colour buttonActiveTextColour()
{
    return juce::Colour::fromRGB(0xF0, 0xF5, 0xF5);
}

juce::Colour fieldBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23) : juce::Colour::fromRGB(0xFA, 0xFA, 0xFA);
}

juce::Colour fieldBorderColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x35, 0x40, 0x45) : juce::Colour::fromRGB(0x94, 0x9D, 0xA2);
}

juce::Colour fieldFocusedBorderColour()
{
    return useDarkAppearance() ? accentPurpleColour() : juce::Colour::fromRGB(0x87, 0x73, 0xFF);
}

const juce::Image& getHeaderLogoImage()
{
    return useDarkAppearance() ? getDarkHeaderLogoImage() : getLightHeaderLogoImage();
}

juce::Colour placeholderTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x73, 0x7D, 0x82) : juce::Colour::fromRGB(0x7A, 0x84, 0x8A);
}

juce::Colour knobBodyColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x00, 0x00, 0x00) : juce::Colour::fromRGB(0xFF, 0xFF, 0xFF);
}

juce::Colour knobInnerFaceColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2B, 0x31, 0x35) : juce::Colour::fromRGB(0xF3, 0xF5, 0xF5);
}

juce::Colour knobHighlightColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x74, 0x7B, 0x80) : juce::Colour::fromRGB(0xC4, 0xCB, 0xCE);
}

juce::Colour knobPointerColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xC7, 0xD0, 0xD0) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

juce::Colour knobInactiveArcColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49) : juce::Colour::fromRGB(0xAE, 0xB6, 0xB8);
}

juce::Colour knobActiveArcColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xD9, 0xDD, 0xDF) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

juce::Colour meterBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B) : juce::Colour::fromRGB(0xF0, 0xF3, 0xF3);
}

juce::Colour meterOutlineColour()
{
    return useDarkAppearance() ? appBackgroundColour() : juce::Colour::fromRGB(0xD4, 0xDA, 0xDB);
}

juce::Colour meterGridColour()
{
    return useDarkAppearance() ? appBackgroundColour() : juce::Colour::fromRGB(0xD5, 0xDC, 0xDD);
}

juce::Colour meterGreenColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x35, 0xB8, 0x55) : juce::Colour::fromRGB(0x18, 0xC0, 0x4C);
}

juce::Colour meterYellowColour()
{
    return juce::Colour::fromRGB(0xD8, 0xB7, 0x43);
}

juce::Colour meterRedColour()
{
    return juce::Colour::fromRGB(0xD6, 0x21, 0x28);
}

juce::Colour confidenceMeterColour()
{
    return juce::Colour::fromRGB(0xC6, 0x9C, 0x58);
}

juce::Colour peakMarkerColour()
{
    return juce::Colour::fromRGB(0xD6, 0xDC, 0xDC);
}

juce::Colour correlationMidColour()
{
    return juce::Colour::fromRGB(0x62, 0x6B, 0x70);
}

juce::Colour listeningBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23) : juce::Colour::fromRGB(0xEC, 0xE8, 0xFF);
}

juce::Colour listeningTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xA9, 0xB6, 0xD7) : juce::Colour::fromRGB(0x2B, 0x49, 0xD7);
}

juce::Colour lockedBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x24, 0x18) : juce::Colour::fromRGB(0xD9, 0xFA, 0xE2);
}

juce::Colour lockedBorderColour()
{
    return juce::Colour::fromRGB(0x4C, 0x83, 0x61);
}

juce::Colour lockedTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xC9, 0xF1, 0xCF) : juce::Colour::fromRGB(0x0D, 0x8F, 0x35);
}

juce::Colour warningBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2A, 0x25, 0x14) : juce::Colour::fromRGB(0xFF, 0xF1, 0xC8);
}

juce::Colour warningBorderColour()
{
    return juce::Colour::fromRGB(0x8A, 0x74, 0x40);
}

juce::Colour warningTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xF0, 0xE0, 0xA1) : juce::Colour::fromRGB(0xA7, 0x73, 0x00);
}

juce::Colour errorBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2A, 0x15, 0x15) : juce::Colour::fromRGB(0xFF, 0xE0, 0xDF);
}

juce::Colour errorBorderColour()
{
    return juce::Colour::fromRGB(0x8B, 0x52, 0x52);
}

juce::Colour errorTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xF0, 0xB9, 0xB9) : juce::Colour::fromRGB(0xBC, 0x1F, 0x28);
}

juce::Colour bypassedBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1A, 0x1E, 0x20) : juce::Colour::fromRGB(0xE8, 0xEC, 0xEE);
}

juce::Colour bypassedTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x78, 0x82, 0x87) : juce::Colour::fromRGB(0x7A, 0x84, 0x89);
}

EditorDimensions getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept
{
    juce::ignoreUnused(visibleChannelCount);
    return EditorDimensions {1100, 650};
}

juce::Colour getCorrelationColour(float correlation, bool available) noexcept
{
    if(! available) {
        return accentNeutralColour();
    }

    const auto clampedCorrelation = juce::jlimit(-1.0f, 1.0f, correlation);
    if(clampedCorrelation >= 0.0f) {
        return accentNeutralColour().interpolatedWith(meterGreenColour(), clampedCorrelation);
    }

    return accentNeutralColour().interpolatedWith(meterRedColour(), std::abs(clampedCorrelation));
}

juce::Colour getConfidenceFloorColour(double value) noexcept
{
    if(value < 0.25) {
        return confidenceMeterColour().darker(0.3f);
    }

    if(value < 0.60) {
        return confidenceMeterColour();
    }

    return accentAmberColour().brighter(0.08f);
}
} // namespace didi_compensate::plugin_editor
