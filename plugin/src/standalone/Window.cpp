#include "DidiCompensator/standalone/Window.h"
#include "DidiCompensator/PluginEditor.h"
#include "DidiCompensator/PluginProcessor.h"
#include "DidiCompensator/editor/EditorTheme.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace didi_compensator::standalone {
namespace {
    auto preferredChannels() -> juce::Array<juce::StandalonePluginHolder::PluginInOuts>
    {
        juce::Array<juce::StandalonePluginHolder::PluginInOuts> channels;
        for(int count = AudioPluginAudioProcessor::maximumSupportedChannelCount; count >= 2; --count)
            channels.add({static_cast<short>(count), static_cast<short>(count)});
        return channels;
    }
    auto restoredBounds(const juce::PropertySet& settings, int width, int height) -> juce::Rectangle<int>
    {
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto x = settings.getIntValue("windowX", -100), y = settings.getIntValue("windowY", -100);
        if(x != -100 && y != -100) {
            if(const auto* display = displays.getDisplayForRect({x, y, width, height})) {
                const auto limits = display->userBounds.getSmallestIntegerContainer();
                return {juce::jlimit(limits.getX(), juce::jmax(limits.getX(), limits.getRight() - width), x),
                        juce::jlimit(limits.getY(), juce::jmax(limits.getY(), limits.getBottom() - height), y),
                        width,
                        height};
            }
        }
        if(const auto* display = displays.getPrimaryDisplay()) {
            const auto area = display->userBounds.getSmallestIntegerContainer();
            return {area.getCentreX() - width / 2, area.getCentreY() - height / 2, width, height};
        }
        return {0, 0, width, height};
    }
} // namespace

Window::Window(const juce::String& title,
               juce::PropertySet& settings,
               Language language,
               AppearanceMode appearance,
               std::function<void(Language)> onLanguage,
               std::function<void(AppearanceMode)> onAppearance)
    : juce::DocumentWindow(title, Theme::backgroundColour(), juce::DocumentWindow::allButtons),
      optionsButton(TRANS("Options")),
      currentLanguage(language),
      languageSelected(std::move(onLanguage)),
      appearanceSelected(std::move(onAppearance))
{
    const auto hasSavedPluginState = settings.containsKey("filterState");
    setLookAndFeel(&theme);
    setConstrainer(&constrainer);
#if JUCE_MAC
    setUsingNativeTitleBar(true);
    setTitleBarButtonsRequired(juce::DocumentWindow::allButtons, true);
    setTitleBarTextCentred(true);
#else
    setTitleBarButtonsRequired(juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);
    juce::Component::addAndMakeVisible(optionsButton);
    optionsButton.setTriggeredOnMouseDown(true);
    optionsButton.onClick = [this] {
        menus.optionsMenu().showMenuAsync(juce::PopupMenu::Options(),
                                          [safe = juce::Component::SafePointer<Window>(this)](int id) {
                                              if(safe != nullptr)
                                                  safe->menus.select(id);
                                          });
    };
#endif
    plugin_editor::setCurrentAppearanceMode(appearance);
    holder = std::make_unique<juce::StandalonePluginHolder>(
        &settings, false, juce::String(), nullptr, preferredChannels(), false);
    if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(holder->processor.get())) {
        if(! hasSavedPluginState)
            processor->setAppearanceMode(appearance);
        else
            appearance = processor->getAppearanceMode();
    }
    plugin_editor::setCurrentAppearanceMode(appearance);
    theme.refreshColours();
    audioSettings = std::make_unique<AudioSettingsDialog>(holder->deviceManager,
                                                          holder->getMuteInputValue(),
                                                          holder->getProcessorHasPotentialFeedbackLoop(),
                                                          AudioPluginAudioProcessor::maximumSupportedChannelCount,
                                                          theme);
    auto content = std::make_unique<EditorHost>(*holder->processor,
                                                holder->getMuteInputValue(),
                                                holder->getProcessorHasPotentialFeedbackLoop(),
                                                [this] { showAudioSettings(); });
    constrainer.attach(content.get());
    setContentOwned(content.release(), true);
    // Header toggles and preset loads change the processor's mode; apply them like a menu selection.
    if(auto* editor = dashboard())
        editor->onAppearanceChanged = [this](AppearanceMode mode) { selectAppearance(mode); };
    setBackgroundColour(Theme::backgroundColour());
    setBoundsConstrained(restoredBounds(settings, getWidth(), getHeight()));
#if JUCE_MAC
    setResizable(true, false);
#else
    if(auto* editor = holder->processor->getActiveEditor())
        setResizable(editor->isResizable(), false);
#endif
    setResizeLimits(825, 488, 2200, 1300);
}

Window::~Window()
{
    juce::PopupMenu::dismissAllActiveMenus();
    audioSettings.reset();
    if(auto* settings = holder->settings.get()) {
        settings->setValue("windowX", getX());
        settings->setValue("windowY", getY());
    }
    holder->stopPlaying();
    constrainer.attach(nullptr);
    setConstrainer(nullptr);
    clearContentComponent();
    holder.reset();
    setLookAndFeel(nullptr);
}
void Window::savePluginState()
{
    holder->savePluginState();
}
void Window::closeButtonPressed()
{
    savePluginState();
    juce::JUCEApplicationBase::quit();
}
void Window::resized()
{
    juce::DocumentWindow::resized();
#if ! JUCE_MAC
    const auto height = getTitleBarHeight() - 8;
    optionsButton.changeWidthToFitText(height);
    optionsButton.setBounds(8, 6, juce::jmax(72, optionsButton.getWidth() + 18), height);
#endif
}
auto Window::DecoratorConstrainer::getWrappedConstrainer() const -> juce::ComponentBoundsConstrainer*
{
    return content != nullptr ? content->getEditorConstrainer() : nullptr;
}
auto Window::DecoratorConstrainer::getAdditionalBorder() const -> juce::BorderSize<int>
{
    return content != nullptr ? content->computeBorder(window) : juce::BorderSize<int>();
}
auto Window::editorHost() const -> EditorHost*
{
    return dynamic_cast<EditorHost*>(getContentComponent());
}
auto Window::dashboard() const -> AudioPluginAudioProcessorEditor*
{
    return dynamic_cast<AudioPluginAudioProcessorEditor*>(holder->processor->getActiveEditor());
}
auto Window::menuState() const -> MenuModel::State
{
    const auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(holder->processor.get());
    const auto* content = editorHost();
    return {currentLanguage,
            processor != nullptr ? processor->getAppearanceMode() : AppearanceMode::dark,
            content != nullptr ? content->getEditorBounds() : juce::Rectangle<int>()};
}
auto Window::presetMenu() const -> juce::PopupMenu
{
    if(auto* editor = dashboard())
        return editor->createPresetMenu();
    return {};
}
auto Window::selectPreset(int id) -> bool
{
    if(auto* editor = dashboard(); editor != nullptr && editor->isPresetMenuItemId(id)) {
        editor->handlePresetMenuSelection(id);
        return true;
    }
    return false;
}
void Window::showAudioSettings()
{
    audioSettings->show(*this);
}
void Window::openUserGuide()
{
    AudioPluginAudioProcessorEditor::openUserGuide();
}
void Window::resizeEditor(int width, int height)
{
    if(auto* content = editorHost())
        content->setEditorSize(width, height);
}
void Window::selectLanguage(Language language)
{
    if(languageSelected)
        languageSelected(language);
}
void Window::selectAppearance(AppearanceMode appearance)
{
    if(appearanceSelected)
        appearanceSelected(appearance);
}
void Window::setLanguage(Language language)
{
    currentLanguage = language;
#if ! JUCE_MAC
    optionsButton.setButtonText(TRANS("Options"));
#endif
    // A new selector picks up translated device labels without disturbing the device.
    audioSettings->close();
    if(auto* content = editorHost())
        content->refreshTranslations();
    menus.menuItemsChanged();
    resized();
    repaint();
}
void Window::setAppearanceMode(AppearanceMode appearance)
{
    if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(holder->processor.get()))
        processor->setAppearanceMode(appearance);
    plugin_editor::setCurrentAppearanceMode(appearance);
    theme.refreshColours();
    if(auto* editor = dashboard())
        editor->refreshAppearance();
    audioSettings->refreshAppearance();
    setBackgroundColour(Theme::backgroundColour());
    menus.menuItemsChanged();
    resized();
    repaint();
}
} // namespace didi_compensator::standalone
