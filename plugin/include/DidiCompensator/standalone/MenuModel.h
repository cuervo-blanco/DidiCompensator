#pragma once
#include "DidiCompensator/AppearanceMode.h"
#include "Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace didi_compensator::standalone {

class MenuModel final : public juce::MenuBarModel
{
public:
    struct State {
        Language language;
        AppearanceMode appearance;
        juce::Rectangle<int> editorBounds;
    };

    // The window implements actions; menus do not own or cache an editor/processor.
    class Actions
    {
    public:
        virtual ~Actions() = default;
        virtual auto menuState() const -> State = 0;
        virtual auto presetMenu() const -> juce::PopupMenu = 0;
        virtual auto selectPreset(int id) -> bool = 0;
        virtual void showAudioSettings() = 0;
        virtual void openUserGuide() = 0;
        virtual void resizeEditor(int width, int height) = 0;
        virtual void selectLanguage(Language language) = 0;
        virtual void selectAppearance(AppearanceMode appearance) = 0;
    };

    explicit MenuModel(Actions& actionsToUse) : actions(actionsToUse) {}
    auto getMenuBarNames() -> juce::StringArray override;
    auto getMenuForIndex(int index, const juce::String&) -> juce::PopupMenu override;
    void menuItemSelected(int id, int) override;
    auto optionsMenu() const -> juce::PopupMenu;
    void select(int id);

private:
    auto audioMenu() const -> juce::PopupMenu;
    auto windowMenu() const -> juce::PopupMenu;
    auto helpMenu() const -> juce::PopupMenu;
    Actions& actions;
};
} // namespace didi_compensator::standalone
