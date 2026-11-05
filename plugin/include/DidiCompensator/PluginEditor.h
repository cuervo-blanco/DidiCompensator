#pragma once

#include "DidiCompensator/AppearanceMode.h"
#include "DidiCompensator/editor/components/AnalysisPanel.h"
#include "DidiCompensator/editor/components/ChannelTable.h"
#include "DidiCompensator/editor/components/Header.h"
#include "DidiCompensator/editor/components/OverviewPanel.h"
#include "DidiCompensator/editor/EditorTelemetryPresenter.h"
#include "DidiCompensator/editor/HoverHelp.h"
#include "DidiCompensator/editor/ParameterBindings.h"
#include "DidiCompensator/editor/PresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <functional>
#include <memory>
namespace didi_compensator {
class AudioPluginAudioProcessor;

/**
 * Dashboard-style editor for controls and analysis telemetry.
 *
 * The editor does not own DSP state. It reads the processor's published
 * UiState snapshot, smooths the visual presentation, and binds JUCE controls
 * to the parameter tree.
 */
class AudioPluginAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor&);
    ~AudioPluginAudioProcessorEditor() override;

    static void openUserGuide();
    // Re-applies the processor's appearance after the host changed it; does not call onAppearanceChanged.
    void refreshAppearance();

    // Called on the message thread after the editor applies an appearance mode that did not come from
    // refreshAppearance(): the header toggle, a loaded or reset preset, or processor state restored elsewhere.
    std::function<void(AppearanceMode)> onAppearanceChanged;

    void paint(juce::Graphics&) override;
    void resized() override;
    void refreshTranslatedStrings();
    [[nodiscard]] auto createPresetMenu() const -> juce::PopupMenu;
    [[nodiscard]] auto isPresetMenuItemId(int selectedId) const noexcept -> bool;
    void handlePresetMenuSelection(int selectedId);
    [[nodiscard]] auto isPolarityToggleVisibleForChannel(int channel) const noexcept -> bool;
    [[nodiscard]] auto isPolarityToggleEnabledForChannel(int channel) const noexcept -> bool;
    [[nodiscard]] auto isChannelAreaVerticallyScrollable() const noexcept -> bool;

private:
    static constexpr int channelDisplayCount = processing::maximumSupportedChannelCount;

    void timerCallback() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void initialiseEditorFrame();
    void initialiseViewports();
    void initialiseHeaderComponents();
    void initialiseControlComponents();
    void initialiseOverviewComponents();
    void initialiseChannelComponents(juce::AudioProcessorValueTreeState& parameters);
    void initialiseHelpEntries();
    void configureOverviewTimeCyclingTarget(juce::Component& component);
    void cycleTimeDisplayMode();
    void refreshPresetChoices();
    void handlePresetSelection(int selectedId);
    void handleChannelTitleChange(int channel, juce::Label& titleLabel, const juce::String& newTitle);
    void handleChannelAlignmentToggle(int channel, juce::ToggleButton& alignmentButton);
    void selectPreviousPreset();
    void selectNextPreset();
    void saveCurrentStateToFile();
    void loadStateFromFile();
    void loadPresetFromFile(const juce::File& sourceFile);
    void resetToDefaultState();
    void applyAppearance();
    void syncAppearanceFromProcessor(bool force = false);
    void toggleAppearanceMode();
    void updateAppearanceToggleState();
    void refreshHelpText();
    void refreshTelemetry();
    void applyTranslations();
    void refreshReferenceChannelChoices();
    void refreshChannelTitleLabels();
    void refreshUiAfterStateChange(bool shouldResizeEditor);
    [[nodiscard]] auto getVisibleChannelCount() const -> int;
    [[nodiscard]] auto getSelectedFramesPerSecond() const -> double;

    AudioPluginAudioProcessor& processorRef;

    editor::components::Header headerSection;
    editor::components::AnalysisPanel analysisSection;
    editor::components::OverviewPanel overviewSection;
    editor::components::ChannelTable channelTableSection;
    editor::EditorTelemetryPresenter telemetryPresenter;
    editor::HoverHelp hoverHelp;
    editor::ParameterBindings parameterBindings;
    editor::PresetManager presetManager;
    juce::Viewport controlsViewport;

    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> logoBounds;
    juce::Rectangle<int> controlsCardBounds;
    juce::Rectangle<int> overviewCardBounds;
    juce::Rectangle<int> channelSectionBounds;
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    AppearanceMode lastAppliedAppearanceMode {AppearanceMode::dark};
    bool lastResolvedDarkAppearance {true};
    int lastVisibleChannelCount {0};
    std::unique_ptr<juce::LookAndFeel_V4> editorLookAndFeel;
    int timeDisplayModeIndex {1};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessorEditor)
};

} // namespace didi_compensator
