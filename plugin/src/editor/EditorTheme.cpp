#include "DidiCompensator/editor/EditorTheme.h"
#include "DidiCompensator/editor/EditorDrawing.h"

#include <BinaryData.h>

namespace didi_compensator::plugin_editor {
namespace {
    std::atomic<AppearanceMode> standaloneAppearanceMode {AppearanceMode::dark};
    thread_local int drawingAppearance = -1;

    auto getLightHeaderLogoImage() -> const juce::Image&
    {
        static const auto logoImage = juce::ImageCache::getFromMemory(BinaryData::DidiCompensator_Logo_002_png,
                                                                      BinaryData::DidiCompensator_Logo_002_pngSize);
        return logoImage;
    }

    auto getDarkHeaderLogoImage() -> const juce::Image&
    {
        static const auto logoImage = juce::ImageCache::getFromMemory(
            BinaryData::DidiCompensator_Logo_002_dark_mode_png, BinaryData::DidiCompensator_Logo_002_dark_mode_pngSize);
        return logoImage;
    }
} // namespace

void setCurrentAppearanceMode(AppearanceMode mode) noexcept
{
    standaloneAppearanceMode.store(mode);
}

auto getCurrentAppearanceMode() noexcept -> AppearanceMode
{
    return drawingAppearance < 0 ? standaloneAppearanceMode.load() : static_cast<AppearanceMode>(drawingAppearance);
}

ScopedTheme::ScopedTheme(AppearanceMode mode) noexcept : previous(drawingAppearance)
{
    drawingAppearance = static_cast<int>(mode);
}

ScopedTheme::ScopedTheme(const juce::Component& component) noexcept
    : ScopedTheme([&component] {
          if(const auto* theme = dynamic_cast<const EditorLookAndFeel*>(&component.getLookAndFeel()))
              return theme->appearanceMode();
          return getCurrentAppearanceMode();
      }())
{
}

ScopedTheme::~ScopedTheme()
{
    drawingAppearance = previous;
}

auto resolveAppearanceMode(AppearanceMode mode) noexcept -> ResolvedAppearance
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

auto useDarkAppearance() noexcept -> bool
{
    return resolveAppearanceMode(getCurrentAppearanceMode()) == ResolvedAppearance::dark;
}

auto appBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x12, 0x15, 0x17) : juce::Colour::fromRGB(0xF4, 0xF6, 0xF6);
}

auto panelBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B) : juce::Colour::fromRGB(0xEB, 0xEE, 0xEE);
}

auto surfaceBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x20, 0x26, 0x2A) : juce::Colour::fromRGB(0xE1, 0xE5, 0xE5);
}

auto raisedSectionColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2E, 0x36, 0x3A) : juce::Colour::fromRGB(0xCD, 0xD3, 0xD5);
}

auto controlOutlineColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x42, 0x4B, 0x50) : juce::Colour::fromRGB(0x97, 0xA0, 0xA5);
}

auto textPrimaryColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xE1, 0xE5, 0xE5) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

auto textSecondaryColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xAE, 0xB6, 0xB8) : juce::Colour::fromRGB(0x47, 0x50, 0x55);
}

auto disabledTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70) : juce::Colour::fromRGB(0x90, 0x97, 0x9B);
}

auto textMutedColour() -> juce::Colour
{
    return disabledTextColour();
}

auto accentPurpleColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x68, 0x2F, 0xB1) : juce::Colour::fromRGB(0x7C, 0x63, 0xFF);
}

auto accentTealColour() -> juce::Colour
{
    return accentPurpleColour();
}

auto accentGreenColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x39, 0xBC, 0x58) : juce::Colour::fromRGB(0x16, 0xB3, 0x46);
}

auto accentAmberColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xE9, 0xC1, 0x45);
}

auto accentRedColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xD8, 0x2F, 0x2F);
}

auto accentNeutralColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70) : juce::Colour::fromRGB(0x7C, 0x85, 0x8A);
}

auto buttonBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x25, 0x2C, 0x30) : juce::Colour::fromRGB(0xF5, 0xF7, 0xF7);
}

auto buttonBorderColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49) : juce::Colour::fromRGB(0xA0, 0xA9, 0xAE);
}

auto buttonHoverColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x30, 0x39, 0x3E) : juce::Colour::fromRGB(0xE8, 0xEC, 0xEC);
}

auto buttonPressedColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x14, 0x15) : juce::Colour::fromRGB(0xD7, 0xDD, 0xDE);
}

auto buttonActiveBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? accentPurpleColour() : juce::Colour::fromRGB(0x6E, 0x58, 0xF4);
}

auto buttonActiveTextColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xF0, 0xF5, 0xF5);
}

auto fieldBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23) : juce::Colour::fromRGB(0xFA, 0xFA, 0xFA);
}

auto fieldBorderColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x35, 0x40, 0x45) : juce::Colour::fromRGB(0x94, 0x9D, 0xA2);
}

auto fieldFocusedBorderColour() -> juce::Colour
{
    return useDarkAppearance() ? accentPurpleColour() : juce::Colour::fromRGB(0x87, 0x73, 0xFF);
}

auto getHeaderLogoImage() -> const juce::Image&
{
    return useDarkAppearance() ? getDarkHeaderLogoImage() : getLightHeaderLogoImage();
}

auto placeholderTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x73, 0x7D, 0x82) : juce::Colour::fromRGB(0x7A, 0x84, 0x8A);
}

auto knobBodyColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x00, 0x00, 0x00) : juce::Colour::fromRGB(0xFF, 0xFF, 0xFF);
}

auto knobInnerFaceColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2B, 0x31, 0x35) : juce::Colour::fromRGB(0xF3, 0xF5, 0xF5);
}

auto knobHighlightColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x74, 0x7B, 0x80) : juce::Colour::fromRGB(0xC4, 0xCB, 0xCE);
}

auto knobPointerColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xC7, 0xD0, 0xD0) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

auto knobInactiveArcColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49) : juce::Colour::fromRGB(0xAE, 0xB6, 0xB8);
}

auto knobActiveArcColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xD9, 0xDD, 0xDF) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

auto meterBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B) : juce::Colour::fromRGB(0xF0, 0xF3, 0xF3);
}

auto meterOutlineColour() -> juce::Colour
{
    return useDarkAppearance() ? appBackgroundColour() : juce::Colour::fromRGB(0xD4, 0xDA, 0xDB);
}

auto meterGridColour() -> juce::Colour
{
    return useDarkAppearance() ? appBackgroundColour() : juce::Colour::fromRGB(0xD5, 0xDC, 0xDD);
}

auto meterGreenColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x35, 0xB8, 0x55) : juce::Colour::fromRGB(0x18, 0xC0, 0x4C);
}

auto meterYellowColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xD8, 0xB7, 0x43);
}

auto meterRedColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xD6, 0x21, 0x28);
}

auto confidenceMeterColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xC6, 0x9C, 0x58);
}

auto peakMarkerColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0xD6, 0xDC, 0xDC);
}

auto correlationMidColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0x62, 0x6B, 0x70);
}

auto listeningBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23) : juce::Colour::fromRGB(0xEC, 0xE8, 0xFF);
}

auto listeningTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xA9, 0xB6, 0xD7) : juce::Colour::fromRGB(0x2B, 0x49, 0xD7);
}

auto lockedBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x24, 0x18) : juce::Colour::fromRGB(0xD9, 0xFA, 0xE2);
}

auto lockedBorderColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0x4C, 0x83, 0x61);
}

auto lockedTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xC9, 0xF1, 0xCF) : juce::Colour::fromRGB(0x0D, 0x8F, 0x35);
}

auto warningBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2A, 0x25, 0x14) : juce::Colour::fromRGB(0xFF, 0xF1, 0xC8);
}

auto warningBorderColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0x8A, 0x74, 0x40);
}

auto warningTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xF0, 0xE0, 0xA1) : juce::Colour::fromRGB(0xA7, 0x73, 0x00);
}

auto errorBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2A, 0x15, 0x15) : juce::Colour::fromRGB(0xFF, 0xE0, 0xDF);
}

auto errorBorderColour() -> juce::Colour
{
    return juce::Colour::fromRGB(0x8B, 0x52, 0x52);
}

auto errorTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xF0, 0xB9, 0xB9) : juce::Colour::fromRGB(0xBC, 0x1F, 0x28);
}

auto bypassedBackgroundColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1A, 0x1E, 0x20) : juce::Colour::fromRGB(0xE8, 0xEC, 0xEE);
}

auto bypassedTextColour() -> juce::Colour
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x78, 0x82, 0x87) : juce::Colour::fromRGB(0x7A, 0x84, 0x89);
}

auto getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept -> EditorDimensions
{
    juce::ignoreUnused(visibleChannelCount);
    return EditorDimensions {1100, 650};
}

auto getCorrelationColour(float correlation, bool available) noexcept -> juce::Colour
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

auto getConfidenceFloorColour(double value) noexcept -> juce::Colour
{
    if(value < 0.25) {
        return confidenceMeterColour().darker(0.3f);
    }

    if(value < 0.60) {
        return confidenceMeterColour();
    }

    return accentAmberColour().brighter(0.08f);
}
} // namespace didi_compensator::plugin_editor
