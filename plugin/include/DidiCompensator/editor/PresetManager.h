#pragma once

#include "DidiCompensator/editor/EditorTheme.h"
#include "DidiCompensator/editor/components/Header.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace didi_compensator::editor {
class PresetManager final
{
public:
    enum class ActionKind { none, loadFromDisk, saveToDisk, resetToDefault, loadRecent };

    struct Action {
        ActionKind kind {ActionKind::none};
        juce::File file;
    };

    void refreshChoices(components::Header& header);
    [[nodiscard]] auto shouldIgnoreSelectionCallback() const noexcept -> bool;
    [[nodiscard]] auto actionForSelection(int selectedId) const -> Action;
    [[nodiscard]] auto actionForPrevious() const -> Action;
    [[nodiscard]] auto actionForNext() const -> Action;
    [[nodiscard]] auto isMenuSelectionId(int selectedId) const noexcept -> bool;
    void populateMenu(juce::PopupMenu& menu) const;
    [[nodiscard]] auto suggestedSaveFile() const -> juce::File;
    [[nodiscard]] auto initialLoadDirectory() const -> juce::File;
    void restoreCurrentSelection(components::Header& header) const;
    void rememberSavedFile(const juce::File& destination);
    void rememberLoadedFile(const juce::File& sourceFile);
    void rememberDefaultSelection();

private:
    [[nodiscard]] auto recentPresetLimit() const noexcept -> int;
    [[nodiscard]] auto currentPresetIndex() const noexcept -> int;
    [[nodiscard]] auto actionForPresetIndex(int presetIndex) const -> Action;
    void rememberPresetFile(const juce::File& file);

    juce::String currentPresetDisplayName {"Default"};
    juce::File currentPresetFile;
    std::vector<juce::File> recentPresetFiles;
    int currentPresetSelectionId {plugin_editor::presetDefaultItemId};
    bool suppressSelectionCallback {false};
};
} // namespace didi_compensator::editor
