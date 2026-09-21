#pragma once
#include "AudioSettings.h"
#include "EditorHost.h"
#include "MenuModel.h"

namespace juce {
class StandalonePluginHolder;
}
namespace didi_compensator {
class AudioPluginAudioProcessorEditor;
}

namespace didi_compensator::standalone {
class Window final : public juce::DocumentWindow, private MenuModel::Actions
{
public:
    Window(const juce::String& title,
           juce::PropertySet& settings,
           Language language,
           AppearanceMode appearance,
           std::function<void(Language)> languageSelected,
           std::function<void(AppearanceMode)> appearanceSelected);
    ~Window() override;
    void savePluginState();
    void setLanguage(Language language);
    void setAppearanceMode(AppearanceMode appearance);
    auto getMenuBarModel() -> juce::MenuBarModel*
    {
        return &menus;
    }
    void closeButtonPressed() override;
    void resized() override;

private:
    class DecoratorConstrainer final : public juce::BorderedComponentBoundsConstrainer
    {
    public:
        explicit DecoratorConstrainer(const Window& owner) : window(owner) {}
        auto getWrappedConstrainer() const -> juce::ComponentBoundsConstrainer* override;
        auto getAdditionalBorder() const -> juce::BorderSize<int> override;
        void attach(EditorHost* host)
        {
            content = host;
        }

    private:
        const Window& window;
        juce::Component::SafePointer<EditorHost> content;
    };

    auto dashboard() const -> AudioPluginAudioProcessorEditor*;
    auto editorHost() const -> EditorHost*;
    auto menuState() const -> MenuModel::State override;
    auto presetMenu() const -> juce::PopupMenu override;
    auto selectPreset(int id) -> bool override;
    void showAudioSettings() override;
    void openUserGuide() override;
    void resizeEditor(int width, int height) override;
    void selectLanguage(Language language) override;
    void selectAppearance(AppearanceMode appearance) override;

    // Content/dialogs borrow the holder and theme. Destruction explicitly removes
    // them before these dependencies (including DocumentWindow's owned content).
    Theme theme;
    juce::TextButton optionsButton;
    DecoratorConstrainer constrainer {*this};
    Language currentLanguage;
    std::function<void(Language)> languageSelected;
    std::function<void(AppearanceMode)> appearanceSelected;
    std::unique_ptr<juce::StandalonePluginHolder> holder;
    std::unique_ptr<AudioSettingsDialog> audioSettings;
    MenuModel menus {*this};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Window)
};
} // namespace didi_compensator::standalone
