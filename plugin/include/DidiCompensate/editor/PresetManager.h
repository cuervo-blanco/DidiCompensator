#pragma once

#include "DidiCompensate/editor/EditorTheme.h"
#include "DidiCompensate/editor/components/Header.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace didi_compensate::editor {
class PresetManager final
{
public:
    enum class ActionKind { none, loadFromDisk, saveToDisk, resetToDefault, loadRecent };

    struct Action {
        ActionKind kind {ActionKind::none};
        juce::File file;
    };

    void refreshChoices(components::Header& header);
    [[nodiscard]] bool shouldIgnoreSelectionCallback() const noexcept;
    [[nodiscard]] Action actionForSelection(int selectedId) const;
    [[nodiscard]] Action actionForPrevious() const;
    [[nodiscard]] Action actionForNext() const;
    [[nodiscard]] bool isMenuSelectionId(int selectedId) const noexcept;
    void populateMenu(juce::PopupMenu& menu) const;
    [[nodiscard]] juce::File suggestedSaveFile() const;
    [[nodiscard]] juce::File initialLoadDirectory() const;
    void restoreCurrentSelection(components::Header& header) const;
    void rememberSavedFile(const juce::File& destination);
    void rememberLoadedFile(const juce::File& sourceFile);
    void rememberDefaultSelection();

private:
    [[nodiscard]] int recentPresetLimit() const noexcept;
    [[nodiscard]] int currentPresetIndex() const noexcept;
    [[nodiscard]] Action actionForPresetIndex(int presetIndex) const;
    void rememberPresetFile(const juce::File& file);

    juce::String currentPresetDisplayName {"Default"};
    juce::File currentPresetFile;
    std::vector<juce::File> recentPresetFiles;
    int currentPresetSelectionId {plugin_editor::presetDefaultItemId};
    bool suppressSelectionCallback {false};
};
} // namespace didi_compensate::editor
