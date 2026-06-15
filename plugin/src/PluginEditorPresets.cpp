#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"
#include "editor/PluginEditorInternal.h"

#include <algorithm>

namespace didi_compensate {
using namespace plugin_editor;

void AudioPluginAudioProcessorEditor::refreshPresetChoices()
{
    auto& header = headerSection;
    suppressPresetSelectionCallback = true;
    header.presetBox.clear(juce::dontSendNotification);
    header.presetBox.addItem(TRANS("Default"), presetDefaultItemId);

    for(size_t index = 0; index < recentPresetFiles.size(); ++index) {
        auto presetName = recentPresetFiles[index].getFileNameWithoutExtension();
        if(presetName.isEmpty()) {
            presetName = TRANS("Untitled");
        }

        header.presetBox.addItem(presetName, presetRecentItemBaseId + static_cast<int>(index));
    }

    header.presetBox.addSeparator();
    header.presetBox.addItem(TRANS("Load preset..."), presetLoadItemId);
    header.presetBox.addItem(TRANS("Save preset..."), presetSaveItemId);
    header.presetBox.addItem(TRANS("Reset to default state"), presetResetItemId);

    const auto recentPresetLimit = presetRecentItemBaseId + static_cast<int>(recentPresetFiles.size());
    if(currentPresetSelectionId != presetDefaultItemId
       && (currentPresetSelectionId < presetRecentItemBaseId || currentPresetSelectionId >= recentPresetLimit)) {
        currentPresetSelectionId = presetDefaultItemId;
    }

    header.presetBox.setSelectedId(currentPresetSelectionId, juce::dontSendNotification);
    suppressPresetSelectionCallback = false;

    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    header.presetPreviousButton.setEnabled(presetEntryCount > 1);
    header.presetNextButton.setEnabled(presetEntryCount > 1);
}

void AudioPluginAudioProcessorEditor::handlePresetSelection(int selectedId)
{
    if(suppressPresetSelectionCallback) {
        return;
    }

    if(selectedId == presetLoadItemId) {
        headerSection.presetBox.setSelectedId(currentPresetSelectionId, juce::dontSendNotification);
        loadStateFromFile();
        return;
    }

    if(selectedId == presetSaveItemId) {
        headerSection.presetBox.setSelectedId(currentPresetSelectionId, juce::dontSendNotification);
        saveCurrentStateToFile();
        return;
    }

    if(selectedId == presetResetItemId || selectedId == presetDefaultItemId) {
        resetToDefaultState();
        return;
    }

    if(selectedId >= presetRecentItemBaseId) {
        const auto presetIndex = selectedId - presetRecentItemBaseId;
        if(presetIndex >= 0 && presetIndex < static_cast<int>(recentPresetFiles.size())) {
            loadPresetFromFile(recentPresetFiles[static_cast<size_t>(presetIndex)]);
        }
    }
}

void AudioPluginAudioProcessorEditor::selectPreviousPreset()
{
    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    if(presetEntryCount <= 1) {
        return;
    }

    auto currentPresetIndex = 0;
    if(currentPresetSelectionId >= presetRecentItemBaseId) {
        currentPresetIndex = currentPresetSelectionId - presetRecentItemBaseId + 1;
    }

    const auto previousPresetIndex = (currentPresetIndex + presetEntryCount - 1) % presetEntryCount;
    if(previousPresetIndex == 0) {
        resetToDefaultState();
        return;
    }

    loadPresetFromFile(recentPresetFiles[static_cast<size_t>(previousPresetIndex - 1)]);
}

void AudioPluginAudioProcessorEditor::selectNextPreset()
{
    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    if(presetEntryCount <= 1) {
        return;
    }

    auto currentPresetIndex = 0;
    if(currentPresetSelectionId >= presetRecentItemBaseId) {
        currentPresetIndex = currentPresetSelectionId - presetRecentItemBaseId + 1;
    }

    const auto nextPresetIndex = (currentPresetIndex + 1) % presetEntryCount;
    if(nextPresetIndex == 0) {
        resetToDefaultState();
        return;
    }

    loadPresetFromFile(recentPresetFiles[static_cast<size_t>(nextPresetIndex - 1)]);
}

void AudioPluginAudioProcessorEditor::saveCurrentStateToFile()
{
    auto suggestedFile = currentPresetFile != juce::File {}
                             ? currentPresetFile
                             : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                   .getChildFile(currentPresetDisplayName.isNotEmpty() ? currentPresetDisplayName
                                                                                       : juce::String("DidiCompensate"))
                                   .withFileExtension("json");
    presetFileChooser = std::make_unique<juce::FileChooser>(TRANS("Save preset"), suggestedFile, "*.json");
    const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                       | juce::FileBrowserComponent::warnAboutOverwriting;
    presetFileChooser->launchAsync(
        flags,
        [safeThis =
             juce::Component::SafePointer<AudioPluginAudioProcessorEditor>(this)](const juce::FileChooser& chooser) {
            if(safeThis == nullptr) {
                return;
            }

            auto destination = chooser.getResult();
            safeThis->presetFileChooser.reset();

            if(destination == juce::File {}) {
                return;
            }

            if(! destination.hasFileExtension("json")) {
                destination = destination.withFileExtension("json");
            }

            juce::MemoryBlock stateData;
            safeThis->processorRef.getStateInformation(stateData);
            if(destination.replaceWithData(stateData.getData(), stateData.getSize())) {
                safeThis->setPresetDisplayName(destination.getFileNameWithoutExtension());
                const auto existingPreset =
                    std::find(safeThis->recentPresetFiles.begin(), safeThis->recentPresetFiles.end(), destination);
                if(existingPreset == safeThis->recentPresetFiles.end()) {
                    safeThis->recentPresetFiles.push_back(destination);
                }

                const auto selectedPreset =
                    std::find(safeThis->recentPresetFiles.begin(), safeThis->recentPresetFiles.end(), destination);
                safeThis->currentPresetFile = destination;
                safeThis->currentPresetSelectionId =
                    presetRecentItemBaseId
                    + static_cast<int>(std::distance(safeThis->recentPresetFiles.begin(), selectedPreset));
                safeThis->refreshPresetChoices();
                return;
            }

            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                   TRANS("Error whilst saving"),
                                                   TRANS("Couldn't write to the specified file!"));
        });
}

void AudioPluginAudioProcessorEditor::loadStateFromFile()
{
    auto initialDirectory = currentPresetFile.getParentDirectory();
    if(! initialDirectory.isDirectory()) {
        initialDirectory = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    }

    presetFileChooser = std::make_unique<juce::FileChooser>(TRANS("Load a preset"), initialDirectory, "*.json");
    const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    presetFileChooser->launchAsync(flags,
                                   [safeThis = juce::Component::SafePointer<AudioPluginAudioProcessorEditor>(this)](
                                       const juce::FileChooser& chooser) {
                                       if(safeThis == nullptr) {
                                           return;
                                       }

                                       const auto source = chooser.getResult();
                                       safeThis->presetFileChooser.reset();

                                       if(source == juce::File {}) {
                                           return;
                                       }

                                       safeThis->loadPresetFromFile(source);
                                   });
}

void AudioPluginAudioProcessorEditor::loadPresetFromFile(const juce::File& sourceFile)
{
    if(sourceFile == juce::File {}) {
        return;
    }

    juce::MemoryBlock stateData;
    if(! sourceFile.loadFileAsData(stateData)) {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                               TRANS("Error whilst loading"),
                                               TRANS("Couldn't read from the specified file!"));
        return;
    }

    processorRef.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
    refreshChannelSelectorChoices();
    refreshTelemetry();
    resized();
    repaint();
    setPresetDisplayName(sourceFile.getFileNameWithoutExtension());

    const auto existingPreset = std::find(recentPresetFiles.begin(), recentPresetFiles.end(), sourceFile);
    if(existingPreset == recentPresetFiles.end()) {
        recentPresetFiles.push_back(sourceFile);
    }

    const auto selectedPreset = std::find(recentPresetFiles.begin(), recentPresetFiles.end(), sourceFile);
    currentPresetFile = sourceFile;
    currentPresetSelectionId =
        presetRecentItemBaseId + static_cast<int>(std::distance(recentPresetFiles.begin(), selectedPreset));
    refreshPresetChoices();
}

void AudioPluginAudioProcessorEditor::resetToDefaultState()
{
    processorRef.resetToDefaultState();
    refreshChannelSelectorChoices();
    refreshTelemetry();
    resized();
    repaint();
    currentPresetFile = juce::File {};
    currentPresetSelectionId = presetDefaultItemId;
    setPresetDisplayName(TRANS("Default"));
    refreshPresetChoices();
}

void AudioPluginAudioProcessorEditor::setPresetDisplayName(const juce::String& displayName)
{
    currentPresetDisplayName = displayName.isNotEmpty() ? displayName : "Default";
}

} // namespace didi_compensate
