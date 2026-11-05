#include <doctest/doctest.h>
#include <DidiCompensator/PluginEditor.h>
#include <DidiCompensator/PluginProcessor.h>
#include <DidiCompensator/editor/EditorTheme.h>
#include <DidiCompensator/editor/HoverHelp.h>
#include <DidiCompensator/standalone/AudioSettings.h>
#include <DidiCompensator/standalone/EditorHost.h>
#include <DidiCompensator/standalone/MenuModel.h>
#include <DidiCompensator/standalone/Preferences.h>

#include <array>
#include <functional>
#include <set>
#include <vector>

using namespace didi_compensator;
using namespace didi_compensator::standalone;

namespace {
struct Environment {
    juce::ScopedJuceInitialiser_GUI gui;
    AppearanceMode previousAppearance = plugin_editor::getCurrentAppearanceMode();
    Environment()
    {
        Localization::apply(Language::englishUs);
    }
    ~Environment()
    {
        Localization::apply(Language::englishUs);
        plugin_editor::setCurrentAppearanceMode(previousAppearance);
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
auto findById(juce::Component& root, const juce::String& id) -> juce::Component*
{
    if(root.getComponentID() == id)
        return &root;
    for(auto* child : root.getChildren())
        if(auto* found = findById(*child, id))
            return found;
    return nullptr;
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
    struct Expected {
        int id;
        juce::uint32 dark, light;
    };
    // Every colour Theme::refreshColours() sets, as ARGB.
    const std::array<Expected, 35> colours {{
        {juce::PopupMenu::backgroundColourId, 0xff15191b, 0xffebeeee},
        {juce::PopupMenu::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::PopupMenu::highlightedBackgroundColourId, 0xff682fb1, 0xff6e58f4},
        {juce::PopupMenu::highlightedTextColourId, 0xfff0f5f5, 0xfff0f5f5},
        {juce::ComboBox::backgroundColourId, 0xff1b2023, 0xfffafafa},
        {juce::ComboBox::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::ComboBox::outlineColourId, 0xff354045, 0xff949da2},
        {juce::ComboBox::focusedOutlineColourId, 0xff682fb1, 0xff8773ff},
        {juce::ComboBox::arrowColourId, 0xffaeb6b8, 0xff475055},
        {juce::Label::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::Label::backgroundColourId, 0x00000000, 0x00000000},
        {juce::Label::outlineColourId, 0x00000000, 0x00000000},
        {juce::TextEditor::backgroundColourId, 0xff1b2023, 0xfffafafa},
        {juce::TextEditor::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::TextEditor::outlineColourId, 0xff354045, 0xff949da2},
        {juce::TextEditor::focusedOutlineColourId, 0xff682fb1, 0xff8773ff},
        {juce::TextEditor::highlightColourId, 0xff682fb1, 0xff6e58f4},
        {juce::TextEditor::highlightedTextColourId, 0xfff0f5f5, 0xfff0f5f5},
        {juce::TextButton::buttonColourId, 0xff252c30, 0xfff5f7f7},
        {juce::TextButton::textColourOffId, 0xffe1e5e5, 0xff121517},
        {juce::TextButton::textColourOnId, 0xfff0f5f5, 0xfff0f5f5},
        {juce::ToggleButton::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::ToggleButton::tickColourId, 0xff682fb1, 0xff6e58f4},
        {juce::ToggleButton::tickDisabledColourId, 0xff3a4449, 0xffa0a9ae},
        {juce::ListBox::backgroundColourId, 0xff1b2023, 0xfffafafa},
        {juce::ListBox::outlineColourId, 0xff354045, 0xff949da2},
        {juce::ListBox::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::ScrollBar::backgroundColourId, 0xff15191b, 0xffebeeee},
        {juce::ScrollBar::trackColourId, 0xff15191b, 0xffebeeee},
        {juce::ScrollBar::thumbColourId, 0xff2e363a, 0xffcdd3d5},
        {juce::GroupComponent::outlineColourId, 0xff424b50, 0xff97a0a5},
        {juce::GroupComponent::textColourId, 0xffaeb6b8, 0xff475055},
        {juce::AlertWindow::backgroundColourId, 0xff15191b, 0xffebeeee},
        {juce::AlertWindow::textColourId, 0xffe1e5e5, 0xff121517},
        {juce::AlertWindow::outlineColourId, 0xff424b50, 0xff97a0a5},
    }};
    // Fills that only the draw methods use; each pixel is inside the filled shape.
    const auto pixel =
        [](int width, int height, juce::Point<int> at, const std::function<void(juce::Graphics&)>& draw) {
            juce::Image image(juce::Image::ARGB, width, height, true);
            {
                juce::Graphics g(image);
                draw(g);
            }
            return image.getPixelAt(at.x, at.y);
        };
    Theme theme;
    juce::TextButton button;
    button.setBounds(0, 0, 40, 20);
    juce::ToggleButton toggle;
    toggle.setBounds(0, 0, 120, 24);
    toggle.setEnabled(false);
    for(const auto mode : {AppearanceMode::dark, AppearanceMode::light, AppearanceMode::system}) {
        plugin_editor::setCurrentAppearanceMode(mode);
        theme.refreshColours();
        const auto dark = mode == AppearanceMode::dark
                          || (mode == AppearanceMode::system && juce::Desktop::getInstance().isDarkModeActive());
        const auto expect = [dark](juce::uint32 darkArgb, juce::uint32 lightArgb) {
            return juce::Colour(dark ? darkArgb : lightArgb);
        };
        INFO("mode " << static_cast<int>(mode));
        CHECK(Theme::backgroundColour() == expect(0xff121517, 0xfff4f6f6));
        for(const auto& colour : colours) {
            INFO("colour id 0x" << juce::String::toHexString(colour.id));
            CHECK(theme.findColour(colour.id) == expect(colour.dark, colour.light));
        }
        const auto buttonFill = [&](bool highlighted, bool down) {
            return pixel(40, 20, {20, 10}, [&](juce::Graphics& g) {
                theme.drawButtonBackground(g, button, {}, highlighted, down);
            });
        };
        CHECK(buttonFill(true, false) == expect(0xff30393e, 0xffe8ecec));
        CHECK(buttonFill(false, true) == expect(0xff101415, 0xffd7ddde));
        button.setEnabled(false);
        CHECK(buttonFill(false, false) == expect(0xff20262a, 0xffe1e5e5));
        button.setEnabled(true);
        // The disabled switch knob is centred at (10, 12).
        CHECK(pixel(120, 24, {10, 12}, [&](juce::Graphics& g) { theme.drawToggleButton(g, toggle, false, false); })
              == expect(0xff626b70, 0xff90979b));
        CHECK(pixel(60, 30, {30, 15}, [&](juce::Graphics& g) { theme.drawPopupMenuBackground(g, 60, 30); })
              == expect(0xff15191b, 0xffebeeee));
        CHECK(pixel(60, 30, {0, 15}, [&](juce::Graphics& g) { theme.drawPopupMenuBackground(g, 60, 30); })
              == expect(0xff424b50, 0xff97a0a5));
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
        plugin_editor::setCurrentAppearanceMode(AppearanceMode::light);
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

TEST_CASE("editor reports header and preset appearance changes to the standalone host once")
{
    Environment environment;
    plugin_editor::setCurrentAppearanceMode(AppearanceMode::dark);
    AudioPluginAudioProcessor processor;
    processor.setAppearanceMode(AppearanceMode::dark);
    juce::Value muted(false);
    EditorHost host(processor, muted, false, [] {});
    auto* editor = dynamic_cast<AudioPluginAudioProcessorEditor*>(processor.getActiveEditor());
    REQUIRE(editor != nullptr);
    auto* toggle = dynamic_cast<juce::Button*>(findById(*editor, "appearance-toggle"));
    REQUIRE(toggle != nullptr);
    std::vector<AppearanceMode> reported;
    // Like the standalone window, apply a reported mode as a menu selection, which refreshes the editor again.
    editor->onAppearanceChanged = [&](AppearanceMode mode) {
        reported.push_back(mode);
        processor.setAppearanceMode(mode);
        editor->refreshAppearance();
    };

    toggle->setToggleState(true, juce::sendNotificationSync);
    CHECK(processor.getAppearanceMode() == AppearanceMode::light);
    CHECK(reported == std::vector {AppearanceMode::light});

    // A mode the host applied itself is not reported back.
    processor.setAppearanceMode(AppearanceMode::dark);
    editor->refreshAppearance();
    CHECK_FALSE(toggle->getToggleState());
    CHECK(reported.size() == 1);

    toggle->setToggleState(true, juce::sendNotificationSync);
    CHECK(reported == std::vector {AppearanceMode::light, AppearanceMode::light});

    // Resetting restores the default session appearance (dark) and reports it without waiting for the timer.
    editor->handlePresetMenuSelection(plugin_editor::presetResetItemId);
    CHECK(processor.getAppearanceMode() == AppearanceMode::dark);
    CHECK_FALSE(toggle->getToggleState());
    CHECK(reported == std::vector {AppearanceMode::light, AppearanceMode::light, AppearanceMode::dark});
}

TEST_CASE("every hover help text has its own translation in each non-English catalog")
{
    Environment environment;
    for(const auto& choice : Localization::choices()) {
        if(choice.language == Language::englishUs)
            continue;
        Localization::apply(choice.language);
        const auto* mappings = juce::LocalisedStrings::getCurrentMappings();
        REQUIRE(mappings != nullptr);
        const auto keys = mappings->getMappings().getAllKeys();
        const auto values = mappings->getMappings().getAllValues();
        for(const auto& help : editor::helpTexts()) {
            INFO(choice.code << " " << help.key);
            const juce::String english(help.english);
            const auto index = keys.indexOf(english); // exact match; a stale English key does not count
            REQUIRE(index >= 0);
            CHECK(values[index].isNotEmpty());
            CHECK(values[index] != english);
            CHECK(editor::translateHelpKey(help.key) == values[index]);
        }
    }
}

TEST_CASE("hover help keys registered by editor components resolve to their English text")
{
    Environment environment;
    editor::components::Header header;
    editor::components::AnalysisPanel analysis;
    editor::components::OverviewPanel overview;
    editor::components::ChannelTable channels;
    std::set<juce::String> registered;
    const auto collect = [&registered](juce::Component&, const juce::String& key) { registered.insert(key); };
    header.registerHelpTargets(collect);
    analysis.registerHelpTargets(collect);
    overview.registerHelpTargets(collect);
    channels.registerHelpTargets(collect);

    std::set<juce::String> unregistered;
    for(const auto& help : editor::helpTexts()) {
        INFO(help.key);
        CHECK(editor::translateHelpKey(help.key) == juce::String(help.english));
        if(registered.erase(help.key) == 0)
            CHECK(unregistered.insert(help.key).second);
    }
    CHECK(registered.empty()); // every registered key has a table entry
    CHECK(unregistered == std::set<juce::String> {"help.channel.delayBar"}); // the delay bar has no hover target
    CHECK(editor::translateHelpKey("help.unknown") == "help.unknown");
}
