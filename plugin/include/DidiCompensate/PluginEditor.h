#pragma once

#include "DidiCompensate/AppearanceMode.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <memory>
#include <utility>
#include <vector>

namespace didi_compensate {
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

    static void setGlobalAppearanceMode(AppearanceMode mode) noexcept;
    [[nodiscard]] static AppearanceMode getGlobalAppearanceMode() noexcept;
    static void openUserGuide();
    void refreshAppearance();

    void paint(juce::Graphics&) override;
    void resized() override;
    void paintChannelArea(juce::Graphics&);
    void refreshTranslatedStrings();
    [[nodiscard]] bool isPolarityToggleVisibleForChannel(int channel) const noexcept;
    [[nodiscard]] bool isPolarityToggleEnabledForChannel(int channel) const noexcept;
    [[nodiscard]] bool isChannelAreaVerticallyScrollable() const noexcept;

private:
    static constexpr int channelDisplayCount = 8;

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void configureChoiceBox(juce::ComboBox& box);
    void configureViewport(juce::Viewport& viewport);
    void configureLabel(juce::Label& label, float fontHeight, bool bold = false);
    void configureValueLabel(juce::Label& label, float fontHeight);
    void configureSlider(juce::Slider& slider, const juce::String& suffix, int textBoxWidth = 72);
    void configureKnobSlider(juce::Slider& slider, const juce::String& suffix, int textBoxWidth = 72);
    void initialiseEditorFrame();
    void initialiseViewports();
    void initialiseHeaderComponents();
    void initialiseControlComponents();
    void initialiseOverviewComponents();
    void initialiseChannelComponents(juce::AudioProcessorValueTreeState& parameters);
    void initialiseHelpEntries();
    void createParameterAttachments(juce::AudioProcessorValueTreeState& parameters);
    void cycleTimeDisplayMode();
    void refreshPresetChoices();
    void handlePresetSelection(int selectedId);
    void selectPreviousPreset();
    void selectNextPreset();
    void saveCurrentStateToFile();
    void loadStateFromFile();
    void loadPresetFromFile(const juce::File& sourceFile);
    void resetToDefaultState();
    void setPresetDisplayName(const juce::String& displayName);
    void registerHelpText(juce::Component& component, juce::String text);
    void updateHelpText();
    void applyAppearance();
    void syncAppearanceFromProcessor(bool force = false);
    void toggleAppearanceMode();
    void updateAppearanceToggleState();
    void refreshTelemetry();
    void applyTranslations();
    void refreshChannelSelectorChoices();
    [[nodiscard]] juce::String getHoveredHelpText() const;
    [[nodiscard]] int getVisibleChannelCount() const;
    void setChannelCardVisible(int channel, bool shouldBeVisible);

    [[nodiscard]] juce::String formatSamplesAndMilliseconds(float samples, float sampleRate, int decimals = 1) const;
    [[nodiscard]] juce::String
        formatDelayWithFrames(float samples, float sampleRate, double framesPerSecond, int sampleDecimals = 1) const;
    [[nodiscard]] juce::String
        formatTimeReadout(float samples, float sampleRate, double framesPerSecond, int sampleDecimals = 1) const;
    [[nodiscard]] double getSelectedFramesPerSecond() const;
    [[nodiscard]] juce::String formatMeterLevel(double meterProgress) const;

    AudioPluginAudioProcessor& processorRef;

    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::Label statusLabel;
    juce::Label presetHeaderLabel;
    juce::ComboBox presetBox;
    juce::TextButton presetPreviousButton;
    juce::TextButton presetNextButton;
    juce::ToggleButton appearanceToggleButton;

    juce::Label controlsHeaderLabel;
    juce::ToggleButton compensationToggle;
    juce::Label referenceChannelLabel;
    juce::ComboBox referenceChannelBox;
    juce::Label phaseAssistLabel;
    juce::ComboBox phaseAssistBox;
    juce::Label adaptiveFirModeLabel;
    juce::ComboBox adaptiveFirModeBox;
    juce::Label analysisWindowLabel;
    juce::ComboBox analysisWindowBox;
    juce::Label adaptiveFirTapsLabel;
    juce::ComboBox adaptiveFirTapsBox;
    juce::Label framesPerSecondLabel;
    juce::ComboBox framesPerSecondBox;
    juce::Label analysisThresholdLabel;
    juce::Slider analysisThresholdSlider;
    juce::Label minimumConfidenceLabel;
    juce::Slider minimumConfidenceSlider;
    juce::Label minimumConfidenceGuideLabel;
    juce::Label adaptiveFirMixLabel;
    juce::Slider adaptiveFirMixSlider;
    juce::Label adaptiveFirIntensityLabel;
    juce::Slider adaptiveFirIntensitySlider;
    juce::Label maxRangeLabel;
    juce::Label maxRangeValueLabel;
    juce::Label helpHeaderLabel;
    juce::Label helpValueLabel;
    juce::TextButton openUserGuideButton;

    juce::Label overviewHeaderLabel;
    juce::Label statusTitleLabel;
    juce::Label addedDelayTitleLabel;
    juce::Label addedDelayValueLabel;
    juce::Label outputSkewTitleLabel;
    juce::Label outputSkewValueLabel;
    juce::Label analysisStateTitleLabel;
    juce::Label analysisStateValueLabel;
    juce::Label sampleRateTitleLabel;
    juce::Label sampleRateValueLabel;
    juce::Label polarityStateTitleLabel;
    juce::Label polarityStateValueLabel;
    juce::Label weakestPathTitleLabel;
    juce::Label weakestPathValueLabel;
    juce::Label weakestPathDetailLabel;
    juce::Label correlationTitleLabel;
    juce::Label correlationValueLabel;
    juce::Viewport controlsViewport;
    std::unique_ptr<juce::Component> controlsViewportContent;
    juce::Viewport channelViewport;
    std::unique_ptr<juce::Component> channelViewportContent;

    std::array<juce::Label, channelDisplayCount> channelNumberLabels;
    std::array<juce::Label, channelDisplayCount> channelTitleLabels;
    std::array<juce::Label, channelDisplayCount> channelRoleLabels;
    std::array<juce::Label, channelDisplayCount> lagValueLabels;
    std::array<juce::Label, channelDisplayCount> targetDelayValueLabels;
    std::array<juce::Label, channelDisplayCount> appliedDelayValueLabels;
    std::array<juce::Label, channelDisplayCount> inputLevelValueLabels;
    std::array<juce::Label, channelDisplayCount> outputLevelValueLabels;
    std::array<juce::Label, channelDisplayCount> confidenceValueLabels;
    std::array<juce::Label, channelDisplayCount> polarityValueLabels;
    std::array<juce::Label, channelDisplayCount> channelCorrelationValueLabels;
    std::array<juce::Label, channelDisplayCount> channelGainLabels;
    std::array<juce::Slider, channelDisplayCount> channelGainSliders;
    std::array<juce::ToggleButton, channelDisplayCount> channelAlignmentButtons;
    std::array<juce::TextButton, channelDisplayCount> polarityInvertButtons;

    std::array<double, channelDisplayCount> inputLevelProgress {};
    std::array<double, channelDisplayCount> outputLevelProgress {};
    std::array<double, channelDisplayCount> confidenceProgress {};
    std::array<bool, channelDisplayCount> inputClipIndicators {};
    std::array<bool, channelDisplayCount> outputClipIndicators {};
    std::array<int, channelDisplayCount> inputClipHoldFrames {};
    std::array<int, channelDisplayCount> outputClipHoldFrames {};

    std::array<std::unique_ptr<juce::Component>, channelDisplayCount> inputLevelBars;
    std::array<std::unique_ptr<juce::Component>, channelDisplayCount> outputLevelBars;
    std::array<std::unique_ptr<juce::Component>, channelDisplayCount> confidenceBars;

    std::unique_ptr<ButtonAttachment> compensationAttachment;
    std::unique_ptr<ComboBoxAttachment> referenceChannelAttachment;
    std::unique_ptr<ComboBoxAttachment> phaseAssistAttachment;
    std::unique_ptr<ComboBoxAttachment> adaptiveFirModeAttachment;
    std::unique_ptr<ComboBoxAttachment> analysisWindowAttachment;
    std::unique_ptr<ComboBoxAttachment> adaptiveFirTapsAttachment;
    std::unique_ptr<ComboBoxAttachment> framesPerSecondAttachment;
    std::unique_ptr<SliderAttachment> analysisThresholdAttachment;
    std::unique_ptr<SliderAttachment> minimumConfidenceAttachment;
    std::unique_ptr<SliderAttachment> adaptiveFirMixAttachment;
    std::unique_ptr<SliderAttachment> adaptiveFirIntensityAttachment;
    std::array<std::unique_ptr<SliderAttachment>, channelDisplayCount> channelGainAttachments;
    std::array<std::unique_ptr<ButtonAttachment>, channelDisplayCount> polarityInvertAttachments;

    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> logoBounds;
    juce::Rectangle<int> presetAreaBounds;
    juce::Rectangle<int> controlsCardBounds;
    juce::Rectangle<int> overviewCardBounds;
    juce::Rectangle<int> channelSectionBounds;
    juce::Rectangle<int> channelTableHeaderBounds;
    juce::Rectangle<int> correlationMeterBounds;
    juce::Rectangle<int> phaseAssistComparisonBounds;
    juce::Rectangle<int> adaptiveFirComparisonBounds;
    juce::Rectangle<int> adaptiveFirTelemetryBounds;
    std::array<juce::Rectangle<int>, 6> overviewTopMetricBounds;
    std::array<juce::Rectangle<int>, 2> overviewStageBounds;
    std::array<juce::Rectangle<int>, channelDisplayCount> channelCardBounds;
    std::array<juce::Rectangle<int>, channelDisplayCount> channelCorrelationMeterBounds;
    std::array<juce::Rectangle<int>, 11> channelHeaderColumnBounds;
    std::vector<std::pair<juce::Component*, juce::String>> helpEntries;
    juce::String currentHelpText;
    juce::String currentPresetDisplayName {"Default"};
    juce::File currentPresetFile;
    std::vector<juce::File> recentPresetFiles;
    int currentPresetSelectionId {1};
    bool suppressPresetSelectionCallback {false};
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    AppearanceMode lastAppliedAppearanceMode {AppearanceMode::dark};
    bool lastResolvedDarkAppearance {true};

    juce::Colour statusColour {juce::Colour::fromRGB(0xBF, 0xE8, 0xC5)};
    juce::Colour correlationMeterColour {juce::Colour::fromRGB(0x3F, 0xD4, 0x6C)};
    float smoothedCorrelationDisplay {0.0f};
    float targetCorrelationDisplay {0.0f};
    bool correlationSmoothingInitialized {false};
    bool correlationEstimateAvailable {false};
    std::array<juce::Colour, channelDisplayCount> channelCorrelationColours;
    std::array<float, channelDisplayCount> smoothedChannelCorrelations {};
    std::array<float, channelDisplayCount> targetChannelCorrelations {};
    std::array<bool, channelDisplayCount> channelCorrelationSmoothingInitialized {};
    std::array<bool, channelDisplayCount> channelCorrelationAvailable {};
    float smoothedPhaseAssistBeforeCorrelation {0.0f};
    float smoothedPhaseAssistAfterCorrelation {0.0f};
    float smoothedAdaptiveFirBeforeCorrelation {0.0f};
    float smoothedAdaptiveFirAfterCorrelation {0.0f};
    float displayedPhaseAssistBeforeCorrelation {0.0f};
    float displayedPhaseAssistAfterCorrelation {0.0f};
    float displayedAdaptiveFirBeforeCorrelation {0.0f};
    float displayedAdaptiveFirAfterCorrelation {0.0f};
    double smoothedAdaptiveFirLearningProgress {0.0};
    double smoothedAdaptiveFirSettledProgress {0.0};
    bool analysisVisualsInitialized {false};
    bool phaseAssistComparisonAvailable {false};
    bool adaptiveFirComparisonAvailable {false};
    int lastVisibleChannelCount {0};
    int analysisTextThrottleCounter {0};
    juce::String displayedPhaseAssistSummary;
    juce::String displayedAdaptiveFirSummary;
    juce::Colour statusBackgroundColour;
    juce::Colour statusBorderColour;
    std::unique_ptr<juce::LookAndFeel_V4> editorLookAndFeel;
    int timeDisplayModeIndex {1};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessorEditor)
};

} // namespace didi_compensate
