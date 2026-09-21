#include "DidiCompensator/editor/PresetManager.h"

#include <algorithm>

namespace didi_compensator::editor {
using namespace plugin_editor;

void PresetManager::refreshChoices(components::Header& header)
{
    suppressSelectionCallback = true;
    header.presetSelector().clear(juce::dontSendNotification);
    header.presetSelector().addItem(TRANS("Default"), presetDefaultItemId);

    for(size_t index = 0; index < recentPresetFiles.size(); ++index) {
        auto presetName = recentPresetFiles[index].getFileNameWithoutExtension();
        if(presetName.isEmpty()) {
            presetName = TRANS("Untitled");
        }

        header.presetSelector().addItem(presetName, presetRecentItemBaseId + static_cast<int>(index));
    }

    header.presetSelector().addSeparator();
    header.presetSelector().addItem(TRANS("Load preset..."), presetLoadItemId);
    header.presetSelector().addItem(TRANS("Save preset..."), presetSaveItemId);
    header.presetSelector().addItem(TRANS("Reset to default state"), presetResetItemId);

    if(currentPresetSelectionId != presetDefaultItemId
       && (currentPresetSelectionId < presetRecentItemBaseId || currentPresetSelectionId >= recentPresetLimit())) {
        currentPresetSelectionId = presetDefaultItemId;
    }

    header.setPresetSelection(currentPresetSelectionId, juce::dontSendNotification);
    header.setPresetNavigationEnabled(1 + static_cast<int>(recentPresetFiles.size()) > 1);
    suppressSelectionCallback = false;
}

auto PresetManager::shouldIgnoreSelectionCallback() const noexcept -> bool
{
    return suppressSelectionCallback;
}

auto PresetManager::actionForSelection(int selectedId) const -> PresetManager::Action
{
    if(selectedId == presetLoadItemId) {
        return {.kind = ActionKind::loadFromDisk};
    }

    if(selectedId == presetSaveItemId) {
        return {.kind = ActionKind::saveToDisk};
    }

    if(selectedId == presetResetItemId || selectedId == presetDefaultItemId) {
        return {.kind = ActionKind::resetToDefault};
    }

    if(selectedId >= presetRecentItemBaseId) {
        const auto presetIndex = selectedId - presetRecentItemBaseId;
        if(presetIndex >= 0 && presetIndex < static_cast<int>(recentPresetFiles.size())) {
            return {.kind = ActionKind::loadRecent, .file = recentPresetFiles[static_cast<size_t>(presetIndex)]};
        }
    }

    return {};
}

auto PresetManager::actionForPrevious() const -> PresetManager::Action
{
    return actionForPresetIndex(currentPresetIndex() - 1);
}

auto PresetManager::actionForNext() const -> PresetManager::Action
{
    return actionForPresetIndex(currentPresetIndex() + 1);
}

auto PresetManager::isMenuSelectionId(int selectedId) const noexcept -> bool
{
    if(selectedId == presetDefaultItemId || selectedId == presetLoadItemId || selectedId == presetSaveItemId
       || selectedId == presetResetItemId) {
        return true;
    }

    return selectedId >= presetRecentItemBaseId && selectedId < recentPresetLimit();
}

void PresetManager::populateMenu(juce::PopupMenu& menu) const
{
    menu.addItem(juce::PopupMenu::Item(TRANS("Default"))
                     .setID(presetDefaultItemId)
                     .setEnabled(true)
                     .setTicked(currentPresetSelectionId == presetDefaultItemId));

    for(size_t index = 0; index < recentPresetFiles.size(); ++index) {
        auto presetName = recentPresetFiles[index].getFileNameWithoutExtension();
        if(presetName.isEmpty()) {
            presetName = TRANS("Untitled");
        }

        const auto menuItemId = presetRecentItemBaseId + static_cast<int>(index);
        menu.addItem(juce::PopupMenu::Item(presetName)
                         .setID(menuItemId)
                         .setEnabled(true)
                         .setTicked(currentPresetSelectionId == menuItemId));
    }

    menu.addSeparator();
    menu.addItem(juce::PopupMenu::Item(TRANS("Load preset...")).setID(presetLoadItemId).setEnabled(true));
    menu.addItem(juce::PopupMenu::Item(TRANS("Save preset...")).setID(presetSaveItemId).setEnabled(true));
    menu.addItem(juce::PopupMenu::Item(TRANS("Reset to default state")).setID(presetResetItemId).setEnabled(true));
}

auto PresetManager::suggestedSaveFile() const -> juce::File
{
    const auto displayName =
        currentPresetDisplayName.isNotEmpty() ? currentPresetDisplayName : juce::String("DidiCompensator");
    return (currentPresetFile != juce::File {} ? currentPresetFile
                                               : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                                     .getChildFile(displayName)
                                                     .withFileExtension("json"));
}

auto PresetManager::initialLoadDirectory() const -> juce::File
{
    auto initialDirectory = currentPresetFile.getParentDirectory();
    if(! initialDirectory.isDirectory()) {
        initialDirectory = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    }

    return initialDirectory;
}

void PresetManager::restoreCurrentSelection(components::Header& header) const
{
    header.setPresetSelection(currentPresetSelectionId, juce::dontSendNotification);
}

void PresetManager::rememberSavedFile(const juce::File& destination)
{
    rememberPresetFile(destination);
}

void PresetManager::rememberLoadedFile(const juce::File& sourceFile)
{
    rememberPresetFile(sourceFile);
}

void PresetManager::rememberDefaultSelection()
{
    currentPresetDisplayName = TRANS("Default");
    currentPresetFile = juce::File {};
    currentPresetSelectionId = presetDefaultItemId;
}

auto PresetManager::recentPresetLimit() const noexcept -> int
{
    return presetRecentItemBaseId + static_cast<int>(recentPresetFiles.size());
}

auto PresetManager::currentPresetIndex() const noexcept -> int
{
    if(currentPresetSelectionId >= presetRecentItemBaseId) {
        return currentPresetSelectionId - presetRecentItemBaseId + 1;
    }

    return 0;
}

auto PresetManager::actionForPresetIndex(int presetIndex) const -> PresetManager::Action
{
    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    if(presetEntryCount <= 1) {
        return {};
    }

    const auto wrappedIndex = (presetIndex % presetEntryCount + presetEntryCount) % presetEntryCount;
    if(wrappedIndex == 0) {
        return {.kind = ActionKind::resetToDefault};
    }

    return {.kind = ActionKind::loadRecent, .file = recentPresetFiles[static_cast<size_t>(wrappedIndex - 1)]};
}

void PresetManager::rememberPresetFile(const juce::File& file)
{
    if(file == juce::File {}) {
        return;
    }

    currentPresetDisplayName = file.getFileNameWithoutExtension();
    if(currentPresetDisplayName.isEmpty()) {
        currentPresetDisplayName = TRANS("Untitled");
    }

    const auto existingPreset = std::find(recentPresetFiles.begin(), recentPresetFiles.end(), file);
    if(existingPreset == recentPresetFiles.end()) {
        recentPresetFiles.push_back(file);
    }

    const auto selectedPreset = std::find(recentPresetFiles.begin(), recentPresetFiles.end(), file);
    currentPresetFile = file;
    currentPresetSelectionId =
        presetRecentItemBaseId + static_cast<int>(std::distance(recentPresetFiles.begin(), selectedPreset));
}
} // namespace didi_compensator::editor
