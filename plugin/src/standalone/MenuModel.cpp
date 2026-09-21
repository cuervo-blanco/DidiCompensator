#include "DidiCompensator/standalone/MenuModel.h"
#include <array>

namespace didi_compensator::standalone {
namespace {
    constexpr int languageBase = 30000, appearanceBase = 30100, sizeBase = 30200;
    constexpr int audioSettingsId = 30300, userGuideId = 30301;
    struct SizeChoice {
        const char* label;
        int width;
        int height;
    };
    constexpr std::array sizes {
        SizeChoice {"75%  (825 x 488)", 825, 488},
        SizeChoice {"90%  (990 x 585)", 990, 585},
        SizeChoice {"100% (1100 x 650)", 1100, 650},
        SizeChoice {"125% (1375 x 813)", 1375, 813},
        SizeChoice {"150% (1650 x 975)", 1650, 975},
        SizeChoice {"200% (2200 x 1300)", 2200, 1300},
    };
    struct AppearanceChoice {
        AppearanceMode mode;
        const char* name;
    };
    constexpr std::array appearances {
        AppearanceChoice {AppearanceMode::system, "System"},
        AppearanceChoice {AppearanceMode::dark, "Dark"},
        AppearanceChoice {AppearanceMode::light, "Light"},
    };
} // namespace

auto MenuModel::getMenuBarNames() -> juce::StringArray
{
    return {TRANS("Audio"), TRANS("Window"), TRANS("Help")};
}
auto MenuModel::getMenuForIndex(int index, const juce::String&) -> juce::PopupMenu
{
    switch(index) {
        case 0:
            return audioMenu();
        case 1:
            return windowMenu();
        case 2:
            return helpMenu();
        default:
            return {};
    }
}
void MenuModel::menuItemSelected(int id, int)
{
    select(id);
}
auto MenuModel::audioMenu() const -> juce::PopupMenu
{
    juce::PopupMenu menu;
    menu.addItem(audioSettingsId, TRANS("Audio Settings..."));
    if(const auto presets = actions.presetMenu(); presets.getNumItems() > 0) {
        menu.addSeparator();
        menu.addSubMenu(TRANS("Presets"), presets);
    }
    return menu;
}
auto MenuModel::windowMenu() const -> juce::PopupMenu
{
    const auto state = actions.menuState();
    juce::PopupMenu resize, appearance, language, menu;
    for(size_t i = 0; i < sizes.size(); ++i) {
        const auto& size = sizes[i];
        resize.addItem(sizeBase + static_cast<int>(i),
                       size.label,
                       true,
                       state.editorBounds.getWidth() == size.width && state.editorBounds.getHeight() == size.height);
    }
    for(size_t i = 0; i < appearances.size(); ++i) {
        const auto& choice = appearances[i];
        appearance.addItem(
            appearanceBase + static_cast<int>(i), TRANS(choice.name), true, state.appearance == choice.mode);
    }
    const auto choices = Localization::choices();
    for(size_t i = 0; i < choices.size(); ++i) {
        language.addItem(
            languageBase + static_cast<int>(i), choices[i].displayName, true, state.language == choices[i].language);
    }
    menu.addSubMenu(TRANS("Resize"), resize);
    menu.addSubMenu(TRANS("Appearance"), appearance);
    menu.addSubMenu(TRANS("Language"), language);
    return menu;
}
auto MenuModel::helpMenu() const -> juce::PopupMenu
{
    juce::PopupMenu menu;
    menu.addItem(userGuideId, TRANS("Open user guide"));
    return menu;
}
auto MenuModel::optionsMenu() const -> juce::PopupMenu
{
    juce::PopupMenu menu;
    menu.addSubMenu(TRANS("Options"), audioMenu());
    menu.addSubMenu(TRANS("Window"), windowMenu());
    menu.addSubMenu(TRANS("Help"), helpMenu());
    return menu;
}
void MenuModel::select(int id)
{
    if(id <= 0)
        return;
    if(actions.selectPreset(id))
        return;
    const auto state = actions.menuState();
    if(id >= appearanceBase && id < appearanceBase + static_cast<int>(appearances.size())) {
        const auto selected = appearances[static_cast<size_t>(id - appearanceBase)].mode;
        if(selected != state.appearance)
            actions.selectAppearance(selected);
    } else if(id >= languageBase && id < languageBase + static_cast<int>(Localization::choices().size())) {
        const auto selected = Localization::choices()[static_cast<size_t>(id - languageBase)].language;
        if(selected != state.language)
            actions.selectLanguage(selected);
    } else if(id >= sizeBase && id < sizeBase + static_cast<int>(sizes.size())) {
        const auto size = sizes[static_cast<size_t>(id - sizeBase)];
        actions.resizeEditor(size.width, size.height);
    } else if(id == audioSettingsId) {
        actions.showAudioSettings();
    } else if(id == userGuideId) {
        actions.openUserGuide();
    }
}
} // namespace didi_compensator::standalone
