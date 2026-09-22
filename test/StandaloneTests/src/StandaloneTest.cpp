#include <doctest/doctest.h>
#include <DidiCompensator/PluginEditor.h>
#include <DidiCompensator/PluginProcessor.h>
#include <DidiCompensator/standalone/AudioSettings.h>
#include <DidiCompensator/standalone/EditorHost.h>
#include <DidiCompensator/standalone/MenuModel.h>
#include <DidiCompensator/standalone/Preferences.h>

using namespace didi_compensator;
using namespace didi_compensator::standalone;

namespace {
struct Environment {
    juce::ScopedJuceInitialiser_GUI gui;
    AppearanceMode previousAppearance = AudioPluginAudioProcessorEditor::getGlobalAppearanceMode();
    Environment()
    {
        Localization::apply(Language::englishUs);
    }
    ~Environment()
    {
        Localization::apply(Language::englishUs);
        AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(previousAppearance);
    }
};

struct Actions final : MenuModel::Actions {
    MenuModel::State state {Language::englishUs, AppearanceMode::dark, {0, 0, 1100, 650}};
    int audioRequests = 0, guideRequests = 0, presetRequests = 0, resizeRequests = 0;
    int languageRequests = 0, appearanceRequests = 0;
    bool hasPresets = true;
    auto menuState() const -> MenuModel::State override
    {
        return state;
    }
    auto presetMenu() const -> juce::PopupMenu override
    {
        juce::PopupMenu menu;
        if(hasPresets)
            menu.addItem(20001, "Default");
        return menu;
    }
    auto selectPreset(int id) -> bool override
    {
        if(id != 20001)
            return false;
        ++presetRequests;
        return true;
    }
    void showAudioSettings() override
    {
        ++audioRequests;
    }
    void openUserGuide() override
    {
        ++guideRequests;
    }
    void resizeEditor(int width, int height) override
    {
        ++resizeRequests;
        state.editorBounds.setSize(width, height);
    }
    void selectLanguage(Language language) override
    {
        ++languageRequests;
        state.language = language;
    }
    void selectAppearance(AppearanceMode appearance) override
    {
        ++appearanceRequests;
        state.appearance = appearance;
    }
};

auto item(const juce::PopupMenu& menu, const juce::String& text) -> juce::PopupMenu::Item
{
    for(juce::PopupMenu::MenuItemIterator it(menu, true); it.next();)
        if(it.getItem().text == text)
            return it.getItem();
    return {};
}
void setMute(juce::Value& value, bool muted)
{
    value = muted;
    value.getValueSource().sendChangeMessage(true);
}
} // namespace

TEST_CASE("standalone preferences keep legacy storage keys and survive reload without touching plugin state")
{
    juce::PropertySet storage;
    storage.setValue("filterState", "opaque saved processor state");
    storage.setValue("windowX", 230);
    Preferences preferences(storage);
    CHECK(preferences.language() == Language::englishUs);
    CHECK(preferences.appearance() == AppearanceMode::dark);
    for(const auto& choice : Localization::choices()) {
        preferences.setLanguage(choice.language);
        for(auto mode : {AppearanceMode::system, AppearanceMode::dark, AppearanceMode::light}) {
            preferences.setAppearance(mode);
            juce::PropertySet restored;
            const auto xml = storage.createXml("settings");
            restored.restoreFromXml(*xml);
            CHECK(Preferences(restored).language() == choice.language);
            CHECK(Preferences(restored).appearance() == mode);
            CHECK(restored.getValue("standaloneLanguage") == choice.code);
            CHECK(restored.getValue("filterState") == "opaque saved processor state");
            CHECK(restored.getIntValue("windowX") == 230);
        }
    }
    storage.setValue("standaloneLanguage", "ES-pr");
    storage.setValue("standaloneAppearance", "LIGHT");
    CHECK(preferences.language() == Language::spanishPr);
    CHECK(preferences.appearance() == AppearanceMode::light);
    storage.setValue("standaloneLanguage", "unknown");
    storage.setValue("standaloneAppearance", "unknown");
    CHECK(preferences.language() == Language::englishUs);
    CHECK(preferences.appearance() == AppearanceMode::dark);
}

TEST_CASE("standalone menus preserve nested choices and dispatch every window size")
{
    Environment environment;
    Actions actions;
    MenuModel menus(actions);
    CHECK(menus.getMenuBarNames() == juce::StringArray {"Audio", "Window", "Help"});
    auto window = menus.getMenuForIndex(1, {});
    CHECK(window.getNumItems() == 3);
    REQUIRE(item(window, "Resize").subMenu != nullptr);
    CHECK(item(window, "Resize").subMenu->getNumItems() == 6);
    REQUIRE(item(window, "Appearance").subMenu != nullptr);
    CHECK(item(window, "Appearance").subMenu->getNumItems() == 3);
    REQUIRE(item(window, "Language").subMenu != nullptr);
    CHECK(item(window, "Language").subMenu->getNumItems() == 3);
    CHECK(item(window, "100% (1100 x 650)").isTicked);
    const std::array<juce::Point<int>, 6> sizes {
        {{825, 488}, {990, 585}, {1100, 650}, {1375, 813}, {1650, 975}, {2200, 1300}}};
    auto resize = *item(window, "Resize").subMenu;
    size_t index = 0;
    for(juce::PopupMenu::MenuItemIterator it(resize); it.next(); ++index) {
        menus.menuItemSelected(it.getItem().itemID, 1);
        CHECK(actions.state.editorBounds.getWidth() == sizes[index].x);
        CHECK(actions.state.editorBounds.getHeight() == sizes[index].y);
        CHECK(item(menus.getMenuForIndex(1, {}), it.getItem().text).isTicked);
    }
    CHECK(actions.resizeRequests == 6);
    auto audio = menus.getMenuForIndex(0, {});
    REQUIRE(item(audio, "Presets").subMenu != nullptr);
    menus.select(item(audio, "Default").itemID);
    menus.select(item(audio, "Audio Settings...").itemID);
    menus.select(item(menus.getMenuForIndex(2, {}), "Open user guide").itemID);
    CHECK(actions.presetRequests == 1);
    CHECK(actions.audioRequests == 1);
    CHECK(actions.guideRequests == 1);
    actions.hasPresets = false;
    CHECK(menus.getMenuForIndex(0, {}).getNumItems() == 1);
    CHECK(menus.optionsMenu().getNumItems() == 3);
    CHECK(menus.getMenuForIndex(99, {}).getNumItems() == 0);
    for(const int invalid : {0, -1, 29999, 30003, 30103, 30206, 30302})
        menus.select(invalid);
    CHECK(actions.resizeRequests == 6);
    CHECK(actions.languageRequests == 0);
    CHECK(actions.appearanceRequests == 0);
    CHECK(actions.audioRequests == 1);
    CHECK(actions.guideRequests == 1);
    CHECK(actions.presetRequests == 1);
}

TEST_CASE("appearance menu uses live processor-facing state after an editor toggle")
{
    Environment environment;
    Actions actions;
    MenuModel menus(actions);
    const auto darkId = item(menus.getMenuForIndex(1, {}), "Dark").itemID;
    menus.select(darkId);
    CHECK(actions.appearanceRequests == 0);
    // The header toggle can change appearance without a menu action.
    actions.state.appearance = AppearanceMode::light;
    CHECK(item(menus.getMenuForIndex(1, {}), "Light").isTicked);
    menus.select(darkId);
    CHECK(actions.state.appearance == AppearanceMode::dark);
    CHECK(actions.appearanceRequests == 1);
    menus.select(item(menus.getMenuForIndex(1, {}), "System").itemID);
    CHECK(actions.state.appearance == AppearanceMode::system);
    CHECK(item(menus.getMenuForIndex(1, {}), "System").isTicked);
}

TEST_CASE("language catalog preserves translations and menu selection")
{
    Environment environment;
    Actions actions;
    MenuModel menus(actions);
    const auto languages = *item(menus.getMenuForIndex(1, {}), "Language").subMenu;
    size_t index = 0;
    for(juce::PopupMenu::MenuItemIterator it(languages); it.next(); ++index) {
        menus.select(it.getItem().itemID);
        CHECK(actions.state.language == Localization::choices()[index].language);
    }
    Localization::apply(Language::spanishPr);
    CHECK(menus.getMenuBarNames()[1] == "Ventana");
    CHECK(TRANS("Audio Settings") == "Ajustes de audio");
    CHECK(TRANS("Tracking response") == "Respuesta de seguimiento");
    CHECK(TRANS("Ultra Slow") == "Ultralenta");
    Localization::apply(Language::frenchCa);
    CHECK(TRANS("Audio Settings") != "Audio Settings");
    CHECK(TRANS("Tracking response") == "Réactivité du suivi");
    CHECK(TRANS("Ultra Fast") == "Ultrarapide");
    Localization::apply(Language::englishUs);
    CHECK(TRANS("Audio Settings") == "Audio Settings");
}

TEST_CASE("editor host detaches the active editor and mute listener across repeated lifetimes")
{
    Environment environment;
    AudioPluginAudioProcessor processor;
    juce::Value muted(true);
    for(int iteration = 0; iteration < 4; ++iteration) {
        {
            EditorHost host(processor, muted, true, [] {});
            REQUIRE(processor.getActiveEditor() != nullptr);
            CHECK(host.getEditorBounds().getWidth() == 1100);
            CHECK(host.getEditorBounds().getHeight() == 650);
            CHECK(host.getHeight() == 680);
            setMute(muted, false);
            CHECK(host.getHeight() == 650);
            for(const auto size : {juce::Point<int>(825, 488), {1100, 650}, {2200, 1300}}) {
                host.setEditorSize(size.x, size.y);
                CHECK(host.getWidth() == size.x);
                CHECK(host.getHeight() == size.y);
                CHECK(host.getEditorBounds().getWidth() == size.x);
                CHECK(host.getEditorBounds().getHeight() == size.y);
            }
            CHECK(host.getEditorConstrainer() == processor.getActiveEditor()->getConstrainer());
            host.refreshTranslations();
        }
        CHECK(processor.getActiveEditor() == nullptr);
        setMute(muted, true);
    }
    EditorHost noFeedback(processor, muted, false, [] {});
    CHECK(noFeedback.getHeight() == 650);
}

TEST_CASE("standalone theme preserves dark light and system colours")
{
    Environment environment;
    Theme theme;
    for(const auto mode : {AppearanceMode::dark, AppearanceMode::light, AppearanceMode::system}) {
        AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(mode);
        theme.refreshColours();
        const auto dark = mode == AppearanceMode::dark
                          || (mode == AppearanceMode::system && juce::Desktop::getInstance().isDarkModeActive());
        CHECK(Theme::backgroundColour() == juce::Colour(dark ? 0xff121517 : 0xfff4f6f6));
        CHECK(theme.findColour(juce::ComboBox::textColourId) == juce::Colour(dark ? 0xffe1e5e5 : 0xff121517));
    }
}

TEST_CASE("audio settings owns no device and closes before its dependencies")
{
    Environment environment;
    INFO("Native dialog tests require access to the desktop/Window Server.");
    REQUIRE(juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr);
    Theme theme;
    juce::AudioDeviceManager devices;
    juce::Value muted(true);
    juce::Component parent;
    juce::Component::SafePointer<juce::DialogWindow> observed;
    for(int iteration = 0; iteration < 3; ++iteration) {
        AudioSettingsDialog settings(devices, muted, true, 8, theme);
        settings.show(parent);
        observed = dynamic_cast<juce::DialogWindow*>(juce::Component::getCurrentlyModalComponent());
        REQUIRE(observed != nullptr);
        auto* first = observed.getComponent();
        settings.show(parent);
        CHECK(juce::Component::getCurrentlyModalComponent() == first);
        CHECK(devices.getCurrentAudioDevice() == nullptr);
        AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(AppearanceMode::light);
        settings.refreshAppearance();
        CHECK(observed->getBackgroundColour() == Theme::backgroundColour());
        settings.close();
        CHECK(observed == nullptr);
        settings.show(parent);
        observed = dynamic_cast<juce::DialogWindow*>(juce::Component::getCurrentlyModalComponent());
        REQUIRE(observed != nullptr);
        // Leave open: the controller must destroy the dialog, not just schedule it.
    }
    CHECK(observed == nullptr);
    CHECK(devices.getCurrentAudioDevice() == nullptr);
    setMute(muted, false);
}
