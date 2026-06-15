#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"
#include "editor/PluginEditorInternal.h"

namespace didi_compensate {
using namespace plugin_editor;

void AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(AppearanceMode mode) noexcept
{
    setCurrentAppearanceMode(mode);
}

AppearanceMode AudioPluginAudioProcessorEditor::getGlobalAppearanceMode() noexcept
{
    return getCurrentAppearanceMode();
}

void AudioPluginAudioProcessorEditor::openUserGuide()
{
    const auto guideFile = createBundledUserGuideFile();
    if(guideFile.existsAsFile()) {
        juce::URL(guideFile).launchInDefaultBrowser();
    }
}

AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    auto& parameters = processorRef.getValueTreeState();

    lastAppliedAppearanceMode = processorRef.getAppearanceMode();
    setGlobalAppearanceMode(lastAppliedAppearanceMode);
    lastResolvedDarkAppearance = useDarkAppearance();

    initialiseEditorFrame();
    initialiseViewports();
    initialiseHeaderComponents();
    initialiseControlComponents();
    initialiseOverviewComponents();
    initialiseChannelComponents(parameters);
    initialiseHelpEntries();
    createParameterAttachments(parameters);

    refreshPresetChoices();
    applyTranslations();
    applyAppearance();
    refreshChannelSelectorChoices();
    lastVisibleChannelCount = getVisibleChannelCount();

    const auto editorDimensions = getEditorDimensionsForChannelCount(lastVisibleChannelCount);
    setSize(editorDimensions.width, editorDimensions.height);

    refreshTelemetry();
    updateHelpText();
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor()
{
    if(controlsViewportContent != nullptr) {
        controlsViewportContent->removeMouseListener(this);
    }

    if(channelViewportContent != nullptr) {
        channelViewportContent->removeMouseListener(this);
    }

    setLookAndFeel(nullptr);
}

} // namespace didi_compensate
