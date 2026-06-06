#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace didi_compensate {
namespace {
    struct EditorDimensions {
        int width;
        int height;
    };

    EditorDimensions getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept
    {
        return visibleChannelCount <= 2 ? EditorDimensions {980, 780} : EditorDimensions {1160, 900};
    }

    juce::String getInvertChannelPolarityParameterId(int channel)
    {
        return "invertChannel" + juce::String(channel + 1) + "Polarity";
    }

    juce::Colour getCorrelationColour(float correlation, bool available) noexcept
    {
        if(! available) {
            return juce::Colour::fromRGB(140, 155, 161);
        }

        if(correlation >= 0.25f) {
            return juce::Colour::fromRGB(92, 198, 164);
        }

        if(correlation <= -0.25f) {
            return juce::Colour::fromRGB(242, 189, 87);
        }

        return juce::Colour::fromRGB(90, 166, 242);
    }

    juce::Colour getConfidenceFloorColour(double value) noexcept
    {
        if(value < 0.25) {
            return juce::Colour::fromRGB(92, 198, 164);
        }

        if(value < 0.60) {
            return juce::Colour::fromRGB(90, 166, 242);
        }

        return juce::Colour::fromRGB(242, 189, 87);
    }

    double levelToMeterProgress(float rms) noexcept
    {
        const auto decibels = juce::Decibels::gainToDecibels(std::max(rms, 1.0e-6f), -60.0f);
        return juce::jmap(static_cast<double>(decibels), -60.0, 0.0, 0.0, 1.0);
    }

    float getSafeCornerRadius(juce::Rectangle<float> bounds, float requestedRadius) noexcept
    {
        const auto minDimension = std::min(bounds.getWidth(), bounds.getHeight());
        if(minDimension <= 0.0f) {
            return 0.0f;
        }

        return juce::jlimit(0.0f, minDimension * 0.5f, requestedRadius);
    }

    void fillRoundedRectangleSafe(juce::Graphics& g, juce::Rectangle<float> bounds, float requestedRadius)
    {
        if(bounds.getWidth() <= 0.0f || bounds.getHeight() <= 0.0f) {
            return;
        }

        const auto radius = getSafeCornerRadius(bounds, requestedRadius);
        if(radius <= 0.0f) {
            g.fillRect(bounds);
            return;
        }

        g.fillRoundedRectangle(bounds, radius);
    }

    void drawRoundedRectangleSafe(juce::Graphics& g,
                                  juce::Rectangle<float> bounds,
                                  float requestedRadius,
                                  float lineThickness)
    {
        if(bounds.getWidth() <= 0.0f || bounds.getHeight() <= 0.0f || lineThickness <= 0.0f) {
            return;
        }

        const auto radius = getSafeCornerRadius(bounds, requestedRadius);
        if(radius <= 0.0f) {
            g.drawRect(bounds, lineThickness);
            return;
        }

        g.drawRoundedRectangle(bounds, radius, lineThickness);
    }
} // namespace

AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    auto& parameters = processorRef.getValueTreeState();

    setOpaque(true);

    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    configureLabel(titleLabel, 28.0f, true);

    subtitleLabel.setText("GCC-PHAT stereo and quad alignment dashboard", juce::dontSendNotification);
    configureLabel(subtitleLabel, 15.0f);
    subtitleLabel.setColour(juce::Label::textColourId, juce::Colour::fromRGB(176, 197, 201));

    configureLabel(statusLabel, 13.0f, true);
    statusLabel.setJustificationType(juce::Justification::centred);

    controlsHeaderLabel.setText("Controls", juce::dontSendNotification);
    configureLabel(controlsHeaderLabel, 18.0f, true);

    compensationToggle.setButtonText("Enable compensation");
    compensationToggle.setColour(juce::ToggleButton::textColourId, juce::Colour::fromRGB(238, 244, 244));
    addAndMakeVisible(compensationToggle);

    adaptiveFirToggle.setButtonText("Adaptive FIR match");
    adaptiveFirToggle.setColour(juce::ToggleButton::textColourId, juce::Colour::fromRGB(238, 244, 244));
    addAndMakeVisible(adaptiveFirToggle);

    referenceChannelLabel.setText("Reference channel", juce::dontSendNotification);
    configureLabel(referenceChannelLabel, 13.0f, true);
    referenceChannelBox.addItem("Channel 1", 1);
    referenceChannelBox.addItem("Channel 2", 2);
    referenceChannelBox.addItem("Channel 3", 3);
    referenceChannelBox.addItem("Channel 4", 4);
    addAndMakeVisible(referenceChannelBox);

    phaseAssistLabel.setText("Phase assist", juce::dontSendNotification);
    configureLabel(phaseAssistLabel, 13.0f, true);
    phaseAssistBox.addItem("Off", 1);
    phaseAssistBox.addItem("Broad", 2);
    phaseAssistBox.addItem("Cascade", 3);
    addAndMakeVisible(phaseAssistBox);

    adaptiveFirModeLabel.setText("Adaptive mode", juce::dontSendNotification);
    configureLabel(adaptiveFirModeLabel, 13.0f, true);
    adaptiveFirModeBox.addItem("Learn", 1);
    adaptiveFirModeBox.addItem("Freeze", 2);
    addAndMakeVisible(adaptiveFirModeBox);

    analysisWindowLabel.setText("Analysis window", juce::dontSendNotification);
    configureLabel(analysisWindowLabel, 13.0f, true);
    analysisWindowBox.addItem("512 samples", 1);
    analysisWindowBox.addItem("1024 samples", 2);
    analysisWindowBox.addItem("2048 samples", 3);
    analysisWindowBox.addItem("4096 samples", 4);
    addAndMakeVisible(analysisWindowBox);

    framesPerSecondLabel.setText("Frame rate", juce::dontSendNotification);
    configureLabel(framesPerSecondLabel, 13.0f, true);
    framesPerSecondBox.addItem("23.976 fps", 1);
    framesPerSecondBox.addItem("24 fps", 2);
    framesPerSecondBox.addItem("25 fps", 3);
    framesPerSecondBox.addItem("29.97 fps", 4);
    framesPerSecondBox.addItem("30 fps", 5);
    addAndMakeVisible(framesPerSecondBox);

    analysisThresholdLabel.setText("Signal threshold", juce::dontSendNotification);
    configureLabel(analysisThresholdLabel, 13.0f, true);
    configureSlider(analysisThresholdSlider, {}, 88);
    analysisThresholdSlider.textFromValueFunction = [](double value) { return juce::String(value, 1) + " dBFS"; };
    analysisThresholdSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("dBFS", false, false).trim().getDoubleValue();
    };

    minimumConfidenceLabel.setText("Confidence floor", juce::dontSendNotification);
    configureLabel(minimumConfidenceLabel, 13.0f, true);
    configureSlider(minimumConfidenceSlider, " %", 116);
    minimumConfidenceSlider.textFromValueFunction = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
    minimumConfidenceSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };
    minimumConfidenceGuideLabel.setText("Updates faster  <->  Holds steadier", juce::dontSendNotification);
    configureValueLabel(minimumConfidenceGuideLabel, 11.5f);
    minimumConfidenceGuideLabel.setJustificationType(juce::Justification::centred);
    minimumConfidenceGuideLabel.setColour(juce::Label::textColourId, juce::Colour::fromRGB(176, 197, 201));

    adaptiveFirMixLabel.setText("Adaptive mix", juce::dontSendNotification);
    configureLabel(adaptiveFirMixLabel, 13.0f, true);
    configureSlider(adaptiveFirMixSlider, " %");
    adaptiveFirMixSlider.textFromValueFunction = [](double value) { return juce::String(value * 100.0, 0) + " %"; };
    adaptiveFirMixSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };

    maxRangeLabel.setText("Compensation range", juce::dontSendNotification);
    configureLabel(maxRangeLabel, 13.0f, true);
    configureValueLabel(maxRangeValueLabel, 14.0f);

    helpHeaderLabel.setText("Quick guide", juce::dontSendNotification);
    configureLabel(helpHeaderLabel, 13.0f, true);
    configureValueLabel(helpValueLabel, 12.5f);
    helpValueLabel.setJustificationType(juce::Justification::topLeft);

    overviewHeaderLabel.setText("Alignment Overview", juce::dontSendNotification);
    configureLabel(overviewHeaderLabel, 18.0f, true);

    addedDelayTitleLabel.setText("Added delay", juce::dontSendNotification);
    configureLabel(addedDelayTitleLabel, 13.0f, true);
    configureValueLabel(addedDelayValueLabel, 19.0f);
    addedDelayValueLabel.setJustificationType(juce::Justification::topLeft);

    outputSkewTitleLabel.setText("Output skew", juce::dontSendNotification);
    configureLabel(outputSkewTitleLabel, 13.0f, true);
    configureValueLabel(outputSkewValueLabel, 14.0f);

    analysisStateTitleLabel.setText("Analyzer", juce::dontSendNotification);
    configureLabel(analysisStateTitleLabel, 13.0f, true);
    configureValueLabel(analysisStateValueLabel, 15.0f);

    sampleRateTitleLabel.setText("Adaptive FIR", juce::dontSendNotification);
    configureLabel(sampleRateTitleLabel, 13.0f, true);
    configureValueLabel(sampleRateValueLabel, 15.0f);

    polarityStateTitleLabel.setText("Polarity summary", juce::dontSendNotification);
    configureLabel(polarityStateTitleLabel, 13.0f, true);
    configureValueLabel(polarityStateValueLabel, 15.0f);

    correlationTitleLabel.setText("Worst correlation (post)", juce::dontSendNotification);
    configureLabel(correlationTitleLabel, 13.0f, true);
    configureValueLabel(correlationValueLabel, 15.0f);
    correlationValueLabel.setJustificationType(juce::Justification::centredRight);

    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(controlsHeaderLabel);
    addAndMakeVisible(referenceChannelLabel);
    addAndMakeVisible(phaseAssistLabel);
    addAndMakeVisible(adaptiveFirModeLabel);
    addAndMakeVisible(analysisThresholdLabel);
    addAndMakeVisible(minimumConfidenceLabel);
    addAndMakeVisible(adaptiveFirMixLabel);
    addAndMakeVisible(maxRangeLabel);
    addAndMakeVisible(maxRangeValueLabel);
    addAndMakeVisible(helpHeaderLabel);
    addAndMakeVisible(helpValueLabel);
    addAndMakeVisible(overviewHeaderLabel);
    addAndMakeVisible(addedDelayTitleLabel);
    addAndMakeVisible(addedDelayValueLabel);
    addAndMakeVisible(outputSkewTitleLabel);
    addAndMakeVisible(outputSkewValueLabel);
    addAndMakeVisible(analysisStateTitleLabel);
    addAndMakeVisible(analysisStateValueLabel);
    addAndMakeVisible(sampleRateTitleLabel);
    addAndMakeVisible(sampleRateValueLabel);
    addAndMakeVisible(polarityStateTitleLabel);
    addAndMakeVisible(polarityStateValueLabel);
    addAndMakeVisible(correlationTitleLabel);
    addAndMakeVisible(correlationValueLabel);
    addAndMakeVisible(analysisWindowLabel);
    addAndMakeVisible(analysisWindowBox);
    addAndMakeVisible(framesPerSecondLabel);
    addAndMakeVisible(framesPerSecondBox);
    addAndMakeVisible(analysisThresholdSlider);
    addAndMakeVisible(minimumConfidenceSlider);
    addAndMakeVisible(minimumConfidenceGuideLabel);
    addAndMakeVisible(adaptiveFirMixSlider);

    currentHelpText =
        "Hover any control or readout to see what it means. Lower output skew is better, while added delay shows "
        "the latency introduced to align the paths.";
    helpValueLabel.setText(currentHelpText, juce::dontSendNotification);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelTitleLabels[static_cast<size_t>(channel)].setText("Channel " + juce::String(channel + 1),
                                                                 juce::dontSendNotification);
        configureLabel(channelTitleLabels[static_cast<size_t>(channel)], 18.0f, true);

        configureLabel(channelRoleLabels[static_cast<size_t>(channel)], 13.0f, true);
        configureValueLabel(lagValueLabels[static_cast<size_t>(channel)], 22.0f);
        configureValueLabel(targetDelayValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(appliedDelayValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(inputLevelValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(outputLevelValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(confidenceValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(polarityValueLabels[static_cast<size_t>(channel)], 13.0f);
        configureValueLabel(channelCorrelationValueLabels[static_cast<size_t>(channel)], 13.0f);
        channelCorrelationColours[static_cast<size_t>(channel)] = juce::Colour::fromRGB(140, 155, 161);
        polarityInvertButtons[static_cast<size_t>(channel)].setButtonText("φ");
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::textColourId,
                                                                      juce::Colour::fromRGB(238, 244, 244));
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickDisabledColourId,
                                                                      juce::Colour::fromRGB(90, 166, 242));
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickColourId,
                                                                      juce::Colour::fromRGB(92, 198, 164));

        inputLevelBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(inputLevelProgress[static_cast<size_t>(channel)]);
        outputLevelBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(outputLevelProgress[static_cast<size_t>(channel)]);
        confidenceBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(confidenceProgress[static_cast<size_t>(channel)]);
        delayBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(delayProgress[static_cast<size_t>(channel)]);

        inputLevelBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);
        outputLevelBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);
        confidenceBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);
        delayBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);

        inputLevelBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                                juce::Colour::fromRGB(92, 198, 164));
        outputLevelBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                                 juce::Colour::fromRGB(242, 189, 87));
        confidenceBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                                juce::Colour::fromRGB(242, 189, 87));
        delayBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                           juce::Colour::fromRGB(90, 166, 242));

        for(auto* bar : {inputLevelBars[static_cast<size_t>(channel)].get(),
                         outputLevelBars[static_cast<size_t>(channel)].get(),
                         confidenceBars[static_cast<size_t>(channel)].get(),
                         delayBars[static_cast<size_t>(channel)].get()}) {
            bar->setColour(juce::ProgressBar::backgroundColourId, juce::Colour::fromRGB(38, 58, 62));
            addAndMakeVisible(*bar);
        }

        addAndMakeVisible(channelTitleLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(channelRoleLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(lagValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(targetDelayValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(appliedDelayValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(inputLevelValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(outputLevelValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(confidenceValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(polarityValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(channelCorrelationValueLabels[static_cast<size_t>(channel)]);
        addAndMakeVisible(polarityInvertButtons[static_cast<size_t>(channel)]);

        polarityInvertAttachments[static_cast<size_t>(channel)] =
            std::make_unique<ButtonAttachment>(parameters,
                                               getInvertChannelPolarityParameterId(channel),
                                               polarityInvertButtons[static_cast<size_t>(channel)]);

        registerHelpText(channelTitleLabels[static_cast<size_t>(channel)],
                         "This card shows one input path. The reference path is the timing anchor, and every other "
                         "path is delay-compensated against it.");
        registerHelpText(channelRoleLabels[static_cast<size_t>(channel)],
                         "Reference path means this lane is the timing anchor. Measured path means this lane is being "
                         "compensated against the reference.");
        registerHelpText(lagValueLabels[static_cast<size_t>(channel)],
                         "Measured lag before compensation. If the measured path is late, the plugin delays the "
                         "earlier path to meet it.");
        registerHelpText(targetDelayValueLabels[static_cast<size_t>(channel)],
                         "The compensation the analyzer currently wants for this path, based on the latest accepted "
                         "lag estimate.");
        registerHelpText(appliedDelayValueLabels[static_cast<size_t>(channel)],
                         "The delay that is actually being applied right now. This can briefly trail the target while "
                         "the plugin smooths the transition.");
        registerHelpText(inputLevelValueLabels[static_cast<size_t>(channel)],
                         "Input level for this path over the current input block. If the signal stays below the "
                         "threshold, the analyzer will not trust it.");
        registerHelpText(outputLevelValueLabels[static_cast<size_t>(channel)],
                         "Output level for this path after compensation, phase assist, adaptive FIR, and any manual "
                         "polarity inversion.");
        registerHelpText(confidenceValueLabels[static_cast<size_t>(channel)],
                         "How sure the analyzer is that the detected lag is reliable. Higher is better.");
        registerHelpText(*inputLevelBars[static_cast<size_t>(channel)],
                         "Input level for this path over the current input block. If the signal stays below the "
                         "threshold, the analyzer will not trust it.");
        registerHelpText(*outputLevelBars[static_cast<size_t>(channel)],
                         "Output level for this path after all active processing.");
        registerHelpText(*confidenceBars[static_cast<size_t>(channel)],
                         "How sure the analyzer is that the detected lag is reliable. Higher is better.");
        registerHelpText(*delayBars[static_cast<size_t>(channel)],
                         "Applied compensation for this path, shown relative to the current compensation range.");
        registerHelpText(polarityValueLabels[static_cast<size_t>(channel)],
                         "Polarity status for this path relative to the reference after the analyzer has aligned the "
                         "lag. It warns when the path may be inverted.");
        registerHelpText(channelCorrelationValueLabels[static_cast<size_t>(channel)],
                         "Post-compensation similarity between this path and the reference at zero lag. Closer to +1 "
                         "means they are lining up well.");
        registerHelpText(polarityInvertButtons[static_cast<size_t>(channel)],
                         "Manually invert this path's polarity. This is applied after delay compensation so you can "
                         "correct an obviously inverted mic without disturbing the lag estimate.");
    }

    const auto addSharedHelp = [this](const juce::String& text, auto&... components) {
        (registerHelpText(components, text), ...);
    };

    addSharedHelp("Turns delay compensation on or off. When bypassed, the plugin still analyzes but stops adding "
                  "alignment delay.",
                  compensationToggle,
                  statusLabel);
    addSharedHelp("The analyzer always runs in the reverb-robust tracking mode now. It favors the direct sound and "
                  "tries not to jump toward strong reflections or wet tails.",
                  analysisStateTitleLabel,
                  analysisStateValueLabel);
    addSharedHelp("Phase Assist is the optional post-delay phase correction stage. Broad uses one gentle all-pass "
                  "section, while Cascade uses a two-band all-pass chain that can follow more complex residual phase "
                  "mismatch. Off leaves the signal untouched after delay alignment.",
                  phaseAssistLabel,
                  phaseAssistBox);
    addSharedHelp("Enables the optional post-alignment adaptive FIR matcher. Watch its progress and strength in the "
                  "Adaptive FIR tile: progress shows how close it is to learning-ready, while strength shows how far "
                  "the current filter has moved away from passthrough.",
                  adaptiveFirToggle);
    addSharedHelp("Selects which input path acts as the timing anchor. All other paths are delay-compensated against "
                  "this one.",
                  referenceChannelLabel,
                  referenceChannelBox);
    addSharedHelp("Learn updates the FIR only during stable, high-confidence sections. Freeze stops learning and "
                  "holds the current filter shape. The Adaptive FIR tile reports warmup progress, current shape, and "
                  "how much the filter is still moving before it settles.",
                  adaptiveFirModeLabel,
                  adaptiveFirModeBox);
    addSharedHelp("How much audio the analyzer uses at once. Larger windows are more robust and allow larger delay "
                  "corrections, while smaller windows react faster but reduce the range.",
                  analysisWindowLabel,
                  analysisWindowBox);
    addSharedHelp("Used to convert added delay into film frames. It does not affect the DSP, only the displayed frame "
                  "readout.",
                  framesPerSecondLabel,
                  framesPerSecondBox);
    addSharedHelp("Minimum input level in dBFS needed before the analyzer trusts the material. Raise it to ignore weak "
                  "noise; lower it if the plugin is refusing soft dialogue.",
                  analysisThresholdLabel,
                  analysisThresholdSlider);
    addSharedHelp("Minimum certainty required before a lag estimate is accepted. Move left to let the delay update "
                  "faster. Move right to hold steadier and reject shaky guesses more often.",
                  minimumConfidenceLabel,
                  minimumConfidenceSlider,
                  minimumConfidenceGuideLabel);
    addSharedHelp("Wet/dry balance for the adaptive FIR stage. Lower values keep the correction subtle, while higher "
                  "values make the learned match more audible.",
                  adaptiveFirMixLabel,
                  adaptiveFirMixSlider);
    addSharedHelp("The largest delay the plugin can correct with the current analysis window. Smaller analysis windows "
                  "reduce this range.",
                  maxRangeLabel,
                  maxRangeValueLabel);
    addSharedHelp("Extra latency currently being added to align the active paths. This is the number to watch if you "
                  "care about monitoring delay or frame offset to picture.",
                  addedDelayTitleLabel,
                  addedDelayValueLabel);
    addSharedHelp("Residual mismatch after processing. Lower is better. If compensation is working well, this should "
                  "settle near zero.",
                  outputSkewTitleLabel,
                  outputSkewValueLabel);
    addSharedHelp("Adaptive FIR status. Warmup shows how close the learner is to engaging, shape shows how far the "
                  "current filter has moved away from dry passthrough, and move shows how much the learned filter is "
                  "still changing before it settles enough to freeze.",
                  sampleRateTitleLabel,
                  sampleRateValueLabel);
    addSharedHelp("Shows the weakest post-compensation correlation across all measured paths. Closer to +1 means the "
                  "worst remaining path is still lining up well with the reference.",
                  correlationTitleLabel,
                  correlationValueLabel);
    addSharedHelp("This overview summarizes all measured paths together: analyzer state, total added delay, residual "
                  "skew, polarity warnings, and the weakest post-compensation correlation.",
                  overviewHeaderLabel);

    compensationAttachment = std::make_unique<ButtonAttachment>(parameters, "compensationEnabled", compensationToggle);
    adaptiveFirAttachment = std::make_unique<ButtonAttachment>(parameters, "adaptiveFirEnabled", adaptiveFirToggle);
    referenceChannelAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "referenceChannel", referenceChannelBox);
    phaseAssistAttachment = std::make_unique<ComboBoxAttachment>(parameters, "phaseAssistMode", phaseAssistBox);
    adaptiveFirModeAttachment = std::make_unique<ComboBoxAttachment>(parameters, "adaptiveFirMode", adaptiveFirModeBox);
    analysisWindowAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "analysisWindowSize", analysisWindowBox);
    framesPerSecondAttachment = std::make_unique<ComboBoxAttachment>(parameters, "framesPerSecond", framesPerSecondBox);
    analysisThresholdAttachment =
        std::make_unique<SliderAttachment>(parameters, "analysisThreshold", analysisThresholdSlider);
    minimumConfidenceAttachment =
        std::make_unique<SliderAttachment>(parameters, "minimumConfidence", minimumConfidenceSlider);
    adaptiveFirMixAttachment = std::make_unique<SliderAttachment>(parameters, "adaptiveFirMix", adaptiveFirMixSlider);

    lastVisibleChannelCount = getVisibleChannelCount();
    const auto editorDimensions = getEditorDimensionsForChannelCount(lastVisibleChannelCount);
    setSize(editorDimensions.width, editorDimensions.height);
    refreshTelemetry();
    updateHelpText();
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

bool AudioPluginAudioProcessorEditor::isPolarityToggleVisibleForChannel(int channel) const noexcept
{
    if(channel < 0 || channel >= channelDisplayCount) {
        return false;
    }

    return polarityInvertButtons[static_cast<size_t>(channel)].isVisible();
}

bool AudioPluginAudioProcessorEditor::isPolarityToggleEnabledForChannel(int channel) const noexcept
{
    if(channel < 0 || channel >= channelDisplayCount) {
        return false;
    }

    return polarityInvertButtons[static_cast<size_t>(channel)].isEnabled();
}

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    juce::ColourGradient background(juce::Colour::fromRGB(10, 23, 29),
                                    0.0f,
                                    0.0f,
                                    juce::Colour::fromRGB(17, 37, 44),
                                    0.0f,
                                    static_cast<float>(getHeight()),
                                    false);
    background.addColour(0.55, juce::Colour::fromRGB(20, 42, 49));
    g.setGradientFill(background);
    g.fillAll();

    auto drawCard = [&g](juce::Rectangle<int> bounds) {
        if(bounds.isEmpty()) {
            return;
        }

        const auto floatBounds = bounds.toFloat();
        g.setColour(juce::Colour::fromRGBA(7, 14, 18, 210));
        fillRoundedRectangleSafe(g, floatBounds, 18.0f);
        g.setColour(juce::Colour::fromRGBA(125, 162, 167, 48));
        drawRoundedRectangleSafe(g, floatBounds.reduced(0.5f), 18.0f, 1.0f);
    };

    drawCard(controlsCardBounds);
    drawCard(overviewCardBounds);
    for(const auto& channelBounds : channelCardBounds) {
        drawCard(channelBounds);
    }

    g.setColour(juce::Colour::fromRGBA(255, 255, 255, 16));
    g.fillRect(headerBounds.withTrimmedTop(headerBounds.getHeight() - 1));

    const auto statusBounds = statusLabel.getBounds().toFloat();
    if(statusBounds.getWidth() > 0.0f && statusBounds.getHeight() > 0.0f) {
        g.setColour(statusColour.withAlpha(0.22f));
        fillRoundedRectangleSafe(g, statusBounds, statusBounds.getHeight() * 0.5f);
        g.setColour(statusColour.withAlpha(0.9f));
        drawRoundedRectangleSafe(g, statusBounds, statusBounds.getHeight() * 0.5f, 1.0f);
    }

    const auto drawCorrelationMeter =
        [&g](juce::Rectangle<int> bounds, float displayValue, bool available, juce::Colour colour) {
            if(bounds.isEmpty()) {
                return;
            }

            const auto trackBounds = bounds.toFloat();
            const auto centerX = trackBounds.getCentreX();
            const auto indicatorX =
                available ? juce::jmap(
                    juce::jlimit(-1.0f, 1.0f, displayValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
                          : centerX;

            g.setColour(juce::Colour::fromRGB(38, 58, 62));
            fillRoundedRectangleSafe(g, trackBounds, trackBounds.getHeight() * 0.5f);
            g.setColour(juce::Colour::fromRGBA(255, 255, 255, 26));
            drawRoundedRectangleSafe(g, trackBounds.reduced(0.5f), trackBounds.getHeight() * 0.5f, 1.0f);
            g.setColour(juce::Colour::fromRGBA(255, 255, 255, 52));
            g.drawLine(centerX, trackBounds.getY() - 1.0f, centerX, trackBounds.getBottom() + 1.0f, 1.2f);

            if(available) {
                auto fillBounds = trackBounds.reduced(1.0f, 3.0f);
                if(indicatorX >= centerX) {
                    fillBounds.setLeft(centerX);
                    fillBounds.setRight(indicatorX);
                } else {
                    fillBounds.setLeft(indicatorX);
                    fillBounds.setRight(centerX);
                }

                if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
                    g.setColour(colour.withAlpha(0.32f));
                    fillRoundedRectangleSafe(g, fillBounds, fillBounds.getHeight() * 0.5f);
                }
            }

            constexpr auto indicatorRadius = 5.5f;
            g.setColour(available ? colour : juce::Colour::fromRGB(140, 155, 161));
            g.fillEllipse(indicatorX - indicatorRadius,
                          trackBounds.getCentreY() - indicatorRadius,
                          indicatorRadius * 2.0f,
                          indicatorRadius * 2.0f);
            g.setColour(juce::Colour::fromRGBA(255, 255, 255, 188));
            g.drawEllipse(indicatorX - indicatorRadius,
                          trackBounds.getCentreY() - indicatorRadius,
                          indicatorRadius * 2.0f,
                          indicatorRadius * 2.0f,
                          1.0f);
        };

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        drawCorrelationMeter(channelCorrelationMeterBounds[static_cast<size_t>(channel)],
                             smoothedChannelCorrelations[static_cast<size_t>(channel)],
                             channelCorrelationAvailable[static_cast<size_t>(channel)],
                             channelCorrelationColours[static_cast<size_t>(channel)]);
    }

    if(! correlationMeterBounds.isEmpty()) {
        auto meterBounds = correlationMeterBounds.reduced(6, 0);
        const auto trackBounds = meterBounds.removeFromTop(24).toFloat();
        const auto labelBounds = meterBounds;
        const auto centerX = trackBounds.getCentreX();
        const auto indicatorX = correlationEstimateAvailable
                                    ? juce::jmap(juce::jlimit(-1.0f, 1.0f, smoothedCorrelationDisplay),
                                                 -1.0f,
                                                 1.0f,
                                                 trackBounds.getX(),
                                                 trackBounds.getRight())
                                    : centerX;

        if(trackBounds.getWidth() > 0.0f && trackBounds.getHeight() > 0.0f) {
            g.setColour(juce::Colour::fromRGB(38, 58, 62));
            fillRoundedRectangleSafe(g, trackBounds, trackBounds.getHeight() * 0.5f);

            g.setColour(juce::Colour::fromRGBA(255, 255, 255, 26));
            drawRoundedRectangleSafe(g, trackBounds.reduced(0.5f), trackBounds.getHeight() * 0.5f, 1.0f);
        }

        g.setColour(juce::Colour::fromRGBA(255, 255, 255, 52));
        g.drawLine(centerX, trackBounds.getY() - 1.0f, centerX, trackBounds.getBottom() + 1.0f, 1.5f);

        if(correlationEstimateAvailable) {
            auto fillBounds = trackBounds.reduced(1.0f, 4.0f);
            if(indicatorX >= centerX) {
                fillBounds.setLeft(centerX);
                fillBounds.setRight(indicatorX);
            } else {
                fillBounds.setLeft(indicatorX);
                fillBounds.setRight(centerX);
            }

            if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
                g.setColour(correlationMeterColour.withAlpha(0.32f));
                fillRoundedRectangleSafe(g, fillBounds, fillBounds.getHeight() * 0.5f);
            }
        }

        const auto indicatorRadius = 7.0f;
        const auto indicatorY = trackBounds.getCentreY();
        const auto indicatorColour =
            correlationEstimateAvailable ? correlationMeterColour : juce::Colour::fromRGB(140, 155, 161);
        g.setColour(indicatorColour);
        g.fillEllipse(
            indicatorX - indicatorRadius, indicatorY - indicatorRadius, indicatorRadius * 2.0f, indicatorRadius * 2.0f);
        g.setColour(juce::Colour::fromRGBA(255, 255, 255, 188));
        g.drawEllipse(indicatorX - indicatorRadius,
                      indicatorY - indicatorRadius,
                      indicatorRadius * 2.0f,
                      indicatorRadius * 2.0f,
                      1.2f);

        g.setColour(juce::Colour::fromRGB(176, 197, 201));
        g.setFont(12.0f);
        g.drawText("-1.0",
                   juce::Rectangle<int>(labelBounds.getX(), labelBounds.getY(), 40, labelBounds.getHeight()),
                   juce::Justification::centredLeft,
                   false);
        g.drawText("0",
                   juce::Rectangle<int>(
                       correlationMeterBounds.getCentreX() - 12, labelBounds.getY(), 24, labelBounds.getHeight()),
                   juce::Justification::centred,
                   false);
        g.drawText("+1.0",
                   juce::Rectangle<int>(labelBounds.getRight() - 44, labelBounds.getY(), 44, labelBounds.getHeight()),
                   juce::Justification::centredRight,
                   false);
    }
}

void AudioPluginAudioProcessorEditor::resized()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        if(inputLevelBars[static_cast<size_t>(channel)] == nullptr
           || confidenceBars[static_cast<size_t>(channel)] == nullptr
           || delayBars[static_cast<size_t>(channel)] == nullptr) {
            return;
        }
    }

    auto bounds = getLocalBounds().reduced(18);

    auto headerArea = bounds.removeFromTop(72);
    headerBounds = headerArea;
    titleLabel.setBounds(headerArea.removeFromTop(34));
    subtitleLabel.setBounds(headerArea.removeFromTop(22));
    statusLabel.setBounds(getWidth() - 190, 24, 148, 30);

    const auto visibleChannelCount = getVisibleChannelCount();
    auto contentBounds = bounds;
    controlsCardBounds = contentBounds.removeFromLeft(300);
    contentBounds.removeFromLeft(14);

    overviewCardBounds = contentBounds.removeFromTop(260);
    contentBounds.removeFromTop(14);

    for(auto& channelBounds : channelCardBounds) {
        channelBounds = {};
    }

    constexpr int channelGap = 14;
    const auto gridColumns = visibleChannelCount <= 2 ? visibleChannelCount : 2;
    const auto gridRows = std::max(1, (visibleChannelCount + gridColumns - 1) / gridColumns);
    const auto cellWidth = (contentBounds.getWidth() - (channelGap * (gridColumns - 1))) / gridColumns;
    const auto cellHeight = (contentBounds.getHeight() - (channelGap * (gridRows - 1))) / gridRows;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto isVisible = channel < visibleChannelCount;
        setChannelCardVisible(channel, isVisible);

        if(! isVisible) {
            continue;
        }

        const auto row = channel / gridColumns;
        const auto column = channel % gridColumns;
        channelCardBounds[static_cast<size_t>(channel)] =
            juce::Rectangle<int>(contentBounds.getX() + (column * (cellWidth + channelGap)),
                                 contentBounds.getY() + (row * (cellHeight + channelGap)),
                                 cellWidth,
                                 cellHeight);
    }

    auto controlsBounds = controlsCardBounds.reduced(20);
    controlsHeaderLabel.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(10);
    compensationToggle.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(8);
    adaptiveFirToggle.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(12);

    const auto splitRow = [](juce::Rectangle<int> row, int leftWidth) {
        leftWidth = juce::jlimit(0, row.getWidth(), leftWidth);
        auto left = row.removeFromLeft(leftWidth);
        row.removeFromLeft(12);
        return std::pair {left, row};
    };

    auto referenceHeaderRow = controlsBounds.removeFromTop(18);
    auto referenceValueRow = controlsBounds.removeFromTop(28);
    auto [referenceHeaderLeft, referenceHeaderRight] =
        splitRow(referenceHeaderRow, (referenceHeaderRow.getWidth() - 12) / 2);
    auto [referenceValueLeft, referenceValueRight] =
        splitRow(referenceValueRow, (referenceValueRow.getWidth() - 12) / 2);
    referenceChannelLabel.setBounds(referenceHeaderLeft);
    framesPerSecondLabel.setBounds(referenceHeaderRight);
    referenceChannelBox.setBounds(referenceValueLeft);
    framesPerSecondBox.setBounds(referenceValueRight);
    controlsBounds.removeFromTop(12);

    auto phaseHeaderRow = controlsBounds.removeFromTop(18);
    auto phaseValueRow = controlsBounds.removeFromTop(28);
    auto [phaseHeaderLeft, phaseHeaderRight] = splitRow(phaseHeaderRow, (phaseHeaderRow.getWidth() - 12) / 2);
    auto [phaseValueLeft, phaseValueRight] = splitRow(phaseValueRow, (phaseValueRow.getWidth() - 12) / 2);
    phaseAssistLabel.setBounds(phaseHeaderLeft);
    adaptiveFirModeLabel.setBounds(phaseHeaderRight);
    phaseAssistBox.setBounds(phaseValueLeft);
    adaptiveFirModeBox.setBounds(phaseValueRight);
    controlsBounds.removeFromTop(12);

    analysisWindowLabel.setBounds(controlsBounds.removeFromTop(18));
    analysisWindowBox.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(10);

    analysisThresholdLabel.setBounds(controlsBounds.removeFromTop(14));
    analysisThresholdSlider.setBounds(controlsBounds.removeFromTop(32));
    controlsBounds.removeFromTop(2);
    minimumConfidenceLabel.setBounds(controlsBounds.removeFromTop(14));
    minimumConfidenceSlider.setBounds(controlsBounds.removeFromTop(32));
    minimumConfidenceGuideLabel.setBounds(controlsBounds.removeFromTop(14));
    controlsBounds.removeFromTop(2);
    adaptiveFirMixLabel.setBounds(controlsBounds.removeFromTop(14));
    adaptiveFirMixSlider.setBounds(controlsBounds.removeFromTop(32));
    controlsBounds.removeFromTop(10);
    helpHeaderLabel.setBounds(controlsBounds.removeFromTop(18));
    controlsBounds.removeFromTop(6);
    helpValueLabel.setBounds(controlsBounds);

    auto overviewBounds = overviewCardBounds.reduced(20);
    overviewHeaderLabel.setBounds(overviewBounds.removeFromTop(28));
    overviewBounds.removeFromTop(8);

    auto summaryBounds = overviewBounds.removeFromTop(112);
    auto skewBounds =
        summaryBounds.removeFromLeft(juce::roundToInt(static_cast<float>(summaryBounds.getWidth()) * 0.42f));
    addedDelayTitleLabel.setBounds(skewBounds.removeFromTop(22));
    addedDelayValueLabel.setBounds(skewBounds.removeFromTop(48));
    skewBounds.removeFromTop(6);
    outputSkewTitleLabel.setBounds(skewBounds.removeFromTop(16));
    outputSkewValueLabel.setBounds(skewBounds.removeFromTop(18));

    auto metricsBounds = summaryBounds;
    auto topMetrics = metricsBounds.removeFromTop(46);
    auto leftMetric = topMetrics.removeFromLeft(topMetrics.getWidth() / 2);
    analysisStateTitleLabel.setBounds(leftMetric.removeFromTop(18));
    analysisStateValueLabel.setBounds(leftMetric);
    sampleRateTitleLabel.setBounds(topMetrics.removeFromTop(18));
    sampleRateValueLabel.setBounds(topMetrics);

    metricsBounds.removeFromTop(8);
    auto bottomMetrics = metricsBounds.removeFromTop(46);
    auto leftBottomMetric = bottomMetrics.removeFromLeft(bottomMetrics.getWidth() / 2);
    maxRangeLabel.setBounds(leftBottomMetric.removeFromTop(18));
    maxRangeValueLabel.setBounds(leftBottomMetric);
    polarityStateTitleLabel.setBounds(bottomMetrics.removeFromTop(18));
    polarityStateValueLabel.setBounds(bottomMetrics);

    metricsBounds.removeFromTop(12);
    auto correlationHeaderBounds = overviewBounds.removeFromTop(24);
    correlationValueLabel.setBounds(correlationHeaderBounds.removeFromRight(72));
    correlationHeaderBounds.removeFromRight(10);
    correlationTitleLabel.setBounds(correlationHeaderBounds);
    overviewBounds.removeFromTop(6);
    correlationMeterBounds = overviewBounds.removeFromTop(40);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = {};

        if(channel >= visibleChannelCount || channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto cardBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(20);

        auto headerRow = cardBounds.removeFromTop(24);
        auto invertBounds = headerRow.removeFromRight(28);
        channelTitleLabels[static_cast<size_t>(channel)].setBounds(headerRow.removeFromLeft(112));
        channelRoleLabels[static_cast<size_t>(channel)].setBounds(headerRow);
        polarityInvertButtons[static_cast<size_t>(channel)].setBounds(invertBounds);
        cardBounds.removeFromTop(8);

        lagValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(22));
        cardBounds.removeFromTop(6);

        inputLevelValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(15));
        inputLevelBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(10));
        cardBounds.removeFromTop(2);

        outputLevelValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(15));
        outputLevelBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(10));
        cardBounds.removeFromTop(2);

        confidenceValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(15));
        confidenceBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(10));
        cardBounds.removeFromTop(2);

        polarityValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(16));
        cardBounds.removeFromTop(4);

        channelCorrelationValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(16));
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = cardBounds.removeFromTop(14);
        cardBounds.removeFromTop(4);

        appliedDelayValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(16));
        delayBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(12));
        cardBounds.removeFromTop(4);

        targetDelayValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(16));
    }
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
    const auto visibleChannelCount = getVisibleChannelCount();
    if(visibleChannelCount != lastVisibleChannelCount) {
        lastVisibleChannelCount = visibleChannelCount;
        const auto editorDimensions = getEditorDimensionsForChannelCount(lastVisibleChannelCount);
        setSize(editorDimensions.width, editorDimensions.height);
    }

    refreshTelemetry();
    updateHelpText();
}

void AudioPluginAudioProcessorEditor::configureLabel(juce::Label& label, float fontHeight, bool bold)
{
    auto font = label.getFont().withHeight(fontHeight);
    label.setFont(bold ? font.boldened() : font);
    label.setJustificationType(juce::Justification::centredLeft);
    label.setColour(juce::Label::textColourId, juce::Colour::fromRGB(238, 244, 244));
}

void AudioPluginAudioProcessorEditor::configureValueLabel(juce::Label& label, float fontHeight)
{
    configureLabel(label, fontHeight, false);
    label.setColour(juce::Label::textColourId, juce::Colour::fromRGB(205, 226, 229));
}

void AudioPluginAudioProcessorEditor::configureSlider(juce::Slider& slider,
                                                      const juce::String& suffix,
                                                      int textBoxWidth)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, textBoxWidth, 24);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::thumbColourId, juce::Colour::fromRGB(238, 244, 244));
    slider.setColour(juce::Slider::trackColourId, juce::Colour::fromRGB(70, 179, 143));
    slider.setColour(juce::Slider::backgroundColourId, juce::Colour::fromRGB(38, 58, 62));
}

void AudioPluginAudioProcessorEditor::registerHelpText(juce::Component& component, juce::String text)
{
    helpEntries.emplace_back(&component, std::move(text));
}

juce::String AudioPluginAudioProcessorEditor::getHoveredHelpText() const
{
    for(auto it = helpEntries.rbegin(); it != helpEntries.rend(); ++it) {
        if(it->first != nullptr && it->first->isShowing() && it->first->isMouseOver(true)) {
            return it->second;
        }
    }

    return {};
}

int AudioPluginAudioProcessorEditor::getVisibleChannelCount() const
{
    const auto activeChannelCount = processorRef.getTotalNumInputChannels();
    if(activeChannelCount <= 0) {
        return 2;
    }

    return juce::jlimit(2, channelDisplayCount, activeChannelCount);
}

void AudioPluginAudioProcessorEditor::setChannelCardVisible(int channel, bool shouldBeVisible)
{
    const auto index = static_cast<size_t>(channel);
    channelTitleLabels[index].setVisible(shouldBeVisible);
    channelRoleLabels[index].setVisible(shouldBeVisible);
    lagValueLabels[index].setVisible(shouldBeVisible);
    targetDelayValueLabels[index].setVisible(shouldBeVisible);
    appliedDelayValueLabels[index].setVisible(shouldBeVisible);
    inputLevelValueLabels[index].setVisible(shouldBeVisible);
    outputLevelValueLabels[index].setVisible(shouldBeVisible);
    confidenceValueLabels[index].setVisible(shouldBeVisible);
    polarityValueLabels[index].setVisible(shouldBeVisible);
    channelCorrelationValueLabels[index].setVisible(shouldBeVisible);
    polarityInvertButtons[index].setVisible(shouldBeVisible);

    if(inputLevelBars[index] != nullptr) {
        inputLevelBars[index]->setVisible(shouldBeVisible);
    }
    if(outputLevelBars[index] != nullptr) {
        outputLevelBars[index]->setVisible(shouldBeVisible);
    }
    if(confidenceBars[index] != nullptr) {
        confidenceBars[index]->setVisible(shouldBeVisible);
    }
    if(delayBars[index] != nullptr) {
        delayBars[index]->setVisible(shouldBeVisible);
    }
}

void AudioPluginAudioProcessorEditor::updateHelpText()
{
    auto helpText = getHoveredHelpText();
    if(helpText.isEmpty()) {
        helpText =
            "Hover any control or readout to see what it means. Lower output skew is better, while added delay shows "
            "the latency introduced to align the paths.";
    }

    if(helpText != currentHelpText) {
        currentHelpText = helpText;
        helpValueLabel.setText(currentHelpText, juce::dontSendNotification);
    }
}

juce::String
    AudioPluginAudioProcessorEditor::formatSamplesAndMilliseconds(float samples, float sampleRate, int decimals) const
{
    const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
    return juce::String(samples, decimals) + " smp | " + juce::String(milliseconds, 2) + " ms";
}

juce::String AudioPluginAudioProcessorEditor::formatDelayWithFrames(float samples,
                                                                    float sampleRate,
                                                                    double framesPerSecond,
                                                                    int sampleDecimals) const
{
    const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
    const auto frameCount = sampleRate > 0.0f && framesPerSecond > 0.0
                                ? (static_cast<double>(samples) / static_cast<double>(sampleRate)) * framesPerSecond
                                : 0.0;
    const auto fpsText = std::abs(framesPerSecond - std::round(framesPerSecond)) < 1.0e-6
                             ? juce::String(framesPerSecond, 0)
                             : juce::String(framesPerSecond, 3);
    return juce::String(samples, sampleDecimals) + " smp | " + juce::String(milliseconds, 2) + " ms\n"
           + juce::String(frameCount, 2) + " fr @ " + fpsText + " fps";
}

double AudioPluginAudioProcessorEditor::getSelectedFramesPerSecond() const
{
    switch(framesPerSecondBox.getSelectedId()) {
        case 1:
            return 23.976;
        case 2:
            return 24.0;
        case 3:
            return 25.0;
        case 4:
            return 29.97;
        case 5:
            return 30.0;
        default:
            return 24.0;
    }
}

juce::String AudioPluginAudioProcessorEditor::formatRms(float rms) const
{
    const auto decibels = juce::Decibels::gainToDecibels(std::max(rms, 1.0e-6f), -100.0f);
    return juce::String(decibels, 1) + " dBFS";
}

void AudioPluginAudioProcessorEditor::refreshTelemetry()
{
    const auto& state = processorRef.getUiState();
    const auto sampleRate = state.sampleRateHz.load(std::memory_order_relaxed);
    const auto inputChannelCount = state.inputChannelCount.load(std::memory_order_relaxed);
    const auto referenceChannel = state.referenceChannel.load(std::memory_order_relaxed);
    const auto analysisPrimed = state.analysisPrimed.load(std::memory_order_relaxed);
    const auto compensationEnabled = state.compensationEnabled.load(std::memory_order_relaxed);
    const auto alignmentError = state.alignmentErrorSamples.load(std::memory_order_relaxed);
    const auto maximumAppliedDelay = state.maximumAppliedDelaySamples.load(std::memory_order_relaxed);
    const auto minimumConfidence = state.minimumConfidence.load(std::memory_order_relaxed);
    const auto maxDelaySamples = state.maxDelaySamples.load(std::memory_order_relaxed);
    const auto postCorrelation = state.postCorrelation.load(std::memory_order_relaxed);
    const auto postCorrelationAvailable = state.postCorrelationAvailable.load(std::memory_order_relaxed);
    const auto phaseAssistModeIndex = state.phaseAssistModeIndex.load(std::memory_order_relaxed);
    const auto adaptiveFirEnabled = state.adaptiveFirEnabled.load(std::memory_order_relaxed);
    const auto adaptiveFirModeIndex = state.adaptiveFirModeIndex.load(std::memory_order_relaxed);
    const auto adaptiveFirLearning = state.adaptiveFirLearning.load(std::memory_order_relaxed);
    const auto adaptiveFirGateOpen = state.adaptiveFirGateOpen.load(std::memory_order_relaxed);
    const auto adaptiveFirActive = state.adaptiveFirActive.load(std::memory_order_relaxed);
    const auto phaseAssistAverageStrength = state.phaseAssistAverageStrength.load(std::memory_order_relaxed);
    const auto phaseAssistAverageImprovement = state.phaseAssistAverageImprovement.load(std::memory_order_relaxed);
    const auto adaptiveFirLearningProgress = state.adaptiveFirLearningProgress.load(std::memory_order_relaxed);
    const auto adaptiveFirStrength = state.adaptiveFirStrength.load(std::memory_order_relaxed);
    const auto adaptiveFirMovement = state.adaptiveFirMovement.load(std::memory_order_relaxed);
    const auto framesPerSecond = getSelectedFramesPerSecond();
    const auto selectorChannelCount =
        inputChannelCount > 0 ? juce::jlimit(2, channelDisplayCount, inputChannelCount) : 2;

    const auto confidenceFloorColour = getConfidenceFloorColour(minimumConfidence);
    minimumConfidenceSlider.setColour(juce::Slider::trackColourId, confidenceFloorColour);
    minimumConfidenceSlider.setColour(juce::Slider::thumbColourId, confidenceFloorColour.brighter(0.35f));

    juce::String polarityStateText {"Waiting for estimate"};
    auto polarityStateColour = juce::Colour::fromRGB(205, 226, 229);
    auto correlationText = juce::String("--");
    juce::String adaptiveFirText {"Off"};

    for(int itemId = 1; itemId <= channelDisplayCount; ++itemId) {
        referenceChannelBox.setItemEnabled(itemId, itemId <= selectorChannelCount);
    }

    correlationEstimateAvailable = postCorrelationAvailable;
    correlationMeterColour = getCorrelationColour(postCorrelation, correlationEstimateAvailable);
    targetCorrelationDisplay = correlationEstimateAvailable ? postCorrelation : 0.0f;
    if(! correlationSmoothingInitialized) {
        smoothedCorrelationDisplay = targetCorrelationDisplay;
        correlationSmoothingInitialized = true;
    } else {
        constexpr auto smoothingAmount = 0.24f;
        smoothedCorrelationDisplay += smoothingAmount * (targetCorrelationDisplay - smoothedCorrelationDisplay);
    }

    auto anySignal = false;
    auto anyAcceptedEstimate = false;
    auto measuredChannelCount = 0;
    auto lockedMeasuredChannelCount = 0;
    auto phaseAssistActiveCount = 0;
    auto inverseWarningCount = 0;
    auto inverseCorrectedCount = 0;
    auto manualInvertCount = 0;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelTitleLabels[static_cast<size_t>(channel)].setText("Channel " + juce::String(channel + 1),
                                                                 juce::dontSendNotification);

        if(channel >= inputChannelCount) {
            channelRoleLabels[static_cast<size_t>(channel)].setText("Unavailable", juce::dontSendNotification);
            lagValueLabels[static_cast<size_t>(channel)].setText("Not active in current layout",
                                                                 juce::dontSendNotification);
            targetDelayValueLabels[static_cast<size_t>(channel)].setText("Target compensation: --",
                                                                         juce::dontSendNotification);
            appliedDelayValueLabels[static_cast<size_t>(channel)].setText("Applied compensation: --",
                                                                          juce::dontSendNotification);
            inputLevelValueLabels[static_cast<size_t>(channel)].setText("Input: --", juce::dontSendNotification);
            outputLevelValueLabels[static_cast<size_t>(channel)].setText("Output: --", juce::dontSendNotification);
            confidenceValueLabels[static_cast<size_t>(channel)].setText("Confidence: --", juce::dontSendNotification);
            polarityValueLabels[static_cast<size_t>(channel)].setText("Polarity: --", juce::dontSendNotification);
            channelCorrelationValueLabels[static_cast<size_t>(channel)].setText("Correlation: --",
                                                                                juce::dontSendNotification);
            polarityInvertButtons[static_cast<size_t>(channel)].setEnabled(false);
            inputLevelProgress[static_cast<size_t>(channel)] = 0.0;
            outputLevelProgress[static_cast<size_t>(channel)] = 0.0;
            confidenceProgress[static_cast<size_t>(channel)] = 0.0;
            delayProgress[static_cast<size_t>(channel)] = 0.0;
            channelCorrelationAvailable[static_cast<size_t>(channel)] = false;
            targetChannelCorrelations[static_cast<size_t>(channel)] = 0.0f;
            smoothedChannelCorrelations[static_cast<size_t>(channel)] = 0.0f;
            channelCorrelationColours[static_cast<size_t>(channel)] = juce::Colour::fromRGB(140, 155, 161);
            continue;
        }

        const auto& channelState = state.channels[static_cast<size_t>(channel)];
        const auto lag = channelState.trackedLagSamples.load(std::memory_order_relaxed);
        const auto confidence = channelState.confidence.load(std::memory_order_relaxed);
        const auto rms = channelState.inputRms.load(std::memory_order_relaxed);
        const auto outputRms = channelState.outputRms.load(std::memory_order_relaxed);
        const auto targetDelay = channelState.targetDelaySamples.load(std::memory_order_relaxed);
        const auto appliedDelay = channelState.appliedDelaySamples.load(std::memory_order_relaxed);
        const auto channelPostCorrelation = channelState.postCorrelation.load(std::memory_order_relaxed);
        const auto signalPresent = channelState.signalPresent.load(std::memory_order_relaxed);
        const auto estimateAccepted = channelState.estimateAccepted.load(std::memory_order_relaxed);
        const auto channelPostCorrelationAvailable =
            channelState.postCorrelationAvailable.load(std::memory_order_relaxed);
        const auto polarityInvertEnabled = channelState.polarityInvertEnabled.load(std::memory_order_relaxed);
        const auto potentialPolarityInversion = channelState.potentialPolarityInversion.load(std::memory_order_relaxed);
        const auto channelPhaseAssistActive = channelState.phaseAssistActive.load(std::memory_order_relaxed);

        if(channel != referenceChannel) {
            ++measuredChannelCount;
            anySignal = anySignal || signalPresent;
            anyAcceptedEstimate = anyAcceptedEstimate || estimateAccepted;
            lockedMeasuredChannelCount += estimateAccepted ? 1 : 0;
            phaseAssistActiveCount += channelPhaseAssistActive ? 1 : 0;
        }

        if(channel == referenceChannel) {
            channelRoleLabels[static_cast<size_t>(channel)].setText("Reference path", juce::dontSendNotification);
        } else {
            channelRoleLabels[static_cast<size_t>(channel)].setText("Measured path", juce::dontSendNotification);
        }

        if(channel == referenceChannel) {
            lagValueLabels[static_cast<size_t>(channel)].setText("Reference lane", juce::dontSendNotification);
        } else if(! analysisPrimed) {
            lagValueLabels[static_cast<size_t>(channel)].setText("Filling analysis window", juce::dontSendNotification);
        } else if(! signalPresent) {
            lagValueLabels[static_cast<size_t>(channel)].setText("Signal below threshold", juce::dontSendNotification);
        } else if(! estimateAccepted) {
            lagValueLabels[static_cast<size_t>(channel)].setText("Lag estimate is ambiguous",
                                                                 juce::dontSendNotification);
        } else if(lag >= 0.0f) {
            lagValueLabels[static_cast<size_t>(channel)].setText(
                "Late by " + formatSamplesAndMilliseconds(lag, sampleRate), juce::dontSendNotification);
        } else {
            lagValueLabels[static_cast<size_t>(channel)].setText(
                "Early by " + formatSamplesAndMilliseconds(std::abs(lag), sampleRate), juce::dontSendNotification);
        }

        targetDelayValueLabels[static_cast<size_t>(channel)].setText(
            "Target compensation: " + formatSamplesAndMilliseconds(targetDelay, sampleRate, 2),
            juce::dontSendNotification);
        appliedDelayValueLabels[static_cast<size_t>(channel)].setText(
            "Applied compensation: " + formatSamplesAndMilliseconds(appliedDelay, sampleRate, 2),
            juce::dontSendNotification);
        inputLevelValueLabels[static_cast<size_t>(channel)].setText("Input: " + formatRms(rms),
                                                                    juce::dontSendNotification);
        outputLevelValueLabels[static_cast<size_t>(channel)].setText("Output: " + formatRms(outputRms),
                                                                     juce::dontSendNotification);
        confidenceValueLabels[static_cast<size_t>(channel)].setText(
            "Confidence: " + juce::String(confidence * 100.0f, 1) + "%", juce::dontSendNotification);

        juce::String polarityText;
        juce::Colour polarityColour {juce::Colour::fromRGB(205, 226, 229)};
        if(channel == referenceChannel) {
            if(polarityInvertEnabled) {
                polarityText = "Polarity: reference inverted";
                polarityColour = juce::Colour::fromRGB(90, 166, 242);
                ++manualInvertCount;
            } else {
                polarityText = "Polarity: reference path";
                polarityColour = juce::Colour::fromRGB(140, 155, 161);
            }
        } else if(! analysisPrimed) {
            polarityText = "Polarity: waiting for history";
            polarityColour = juce::Colour::fromRGB(90, 166, 242);
        } else if(! signalPresent) {
            polarityText = "Polarity: need signal";
            polarityColour = juce::Colour::fromRGB(214, 132, 75);
        } else if(! estimateAccepted) {
            polarityText = "Polarity: need stable lag";
            polarityColour = juce::Colour::fromRGB(242, 189, 87);
        } else if(potentialPolarityInversion && polarityInvertEnabled) {
            polarityText = "Polarity: inverse corrected";
            polarityColour = juce::Colour::fromRGB(92, 198, 164);
            ++inverseCorrectedCount;
        } else if(potentialPolarityInversion) {
            polarityText = "Polarity: potential inverse";
            polarityColour = juce::Colour::fromRGB(242, 189, 87);
            ++inverseWarningCount;
        } else if(polarityInvertEnabled) {
            polarityText = "Polarity: manual invert";
            polarityColour = juce::Colour::fromRGB(90, 166, 242);
            ++manualInvertCount;
        } else {
            polarityText = "Polarity: normal";
            polarityColour = juce::Colour::fromRGB(92, 198, 164);
        }

        polarityValueLabels[static_cast<size_t>(channel)].setText(polarityText, juce::dontSendNotification);
        polarityValueLabels[static_cast<size_t>(channel)].setColour(juce::Label::textColourId, polarityColour);

        channelCorrelationAvailable[static_cast<size_t>(channel)] =
            channel != referenceChannel && channelPostCorrelationAvailable;
        targetChannelCorrelations[static_cast<size_t>(channel)] =
            channel != referenceChannel ? channelPostCorrelation : 0.0f;
        if(! channelCorrelationSmoothingInitialized[static_cast<size_t>(channel)]) {
            smoothedChannelCorrelations[static_cast<size_t>(channel)] =
                targetChannelCorrelations[static_cast<size_t>(channel)];
            channelCorrelationSmoothingInitialized[static_cast<size_t>(channel)] = true;
        } else {
            constexpr auto smoothingAmount = 0.24f;
            smoothedChannelCorrelations[static_cast<size_t>(channel)] +=
                smoothingAmount
                * (targetChannelCorrelations[static_cast<size_t>(channel)]
                   - smoothedChannelCorrelations[static_cast<size_t>(channel)]);
        }
        channelCorrelationColours[static_cast<size_t>(channel)] =
            getCorrelationColour(targetChannelCorrelations[static_cast<size_t>(channel)],
                                 channelCorrelationAvailable[static_cast<size_t>(channel)]);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setText(
            channel == referenceChannel ? "Correlation: anchor path"
                                        : (channelCorrelationAvailable[static_cast<size_t>(channel)]
                                               ? "Correlation: " + juce::String(channelPostCorrelation, 2)
                                               : "Correlation: --"),
            juce::dontSendNotification);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setColour(
            juce::Label::textColourId,
            channel == referenceChannel ? juce::Colour::fromRGB(140, 155, 161)
                                        : channelCorrelationColours[static_cast<size_t>(channel)]);
        polarityInvertButtons[static_cast<size_t>(channel)].setEnabled(true);

        inputLevelProgress[static_cast<size_t>(channel)] = levelToMeterProgress(rms);
        outputLevelProgress[static_cast<size_t>(channel)] = levelToMeterProgress(outputRms);
        confidenceProgress[static_cast<size_t>(channel)] = juce::jlimit(0.0, 1.0, static_cast<double>(confidence));
        delayProgress[static_cast<size_t>(channel)] =
            maxDelaySamples > 0
                ? juce::jlimit(0.0, 1.0, static_cast<double>(appliedDelay) / static_cast<double>(maxDelaySamples))
                : 0.0;
    }

    if(measuredChannelCount <= 0) {
        polarityStateText = "Need measured path";
        polarityStateColour = juce::Colour::fromRGB(214, 132, 75);
        correlationEstimateAvailable = false;
    } else if(! analysisPrimed) {
        polarityStateText = "Waiting for history";
        polarityStateColour = juce::Colour::fromRGB(90, 166, 242);
    } else if(inverseWarningCount > 0) {
        polarityStateText = "Potential inverse on " + juce::String(inverseWarningCount)
                            + (inverseWarningCount == 1 ? " path" : " paths");
        polarityStateColour = juce::Colour::fromRGB(242, 189, 87);
    } else if(inverseCorrectedCount > 0) {
        polarityStateText = "Inverse corrected on " + juce::String(inverseCorrectedCount)
                            + (inverseCorrectedCount == 1 ? " path" : " paths");
        polarityStateColour = juce::Colour::fromRGB(92, 198, 164);
    } else if(manualInvertCount > 0) {
        polarityStateText =
            "Manual invert on " + juce::String(manualInvertCount) + (manualInvertCount == 1 ? " path" : " paths");
        polarityStateColour = juce::Colour::fromRGB(90, 166, 242);
    } else if(! anySignal) {
        polarityStateText = "No measured signal";
        polarityStateColour = juce::Colour::fromRGB(214, 132, 75);
    } else if(! anyAcceptedEstimate) {
        polarityStateText = "Waiting for stable lag";
        polarityStateColour = juce::Colour::fromRGB(242, 189, 87);
    } else {
        polarityStateText = "No inverse warnings";
        polarityStateColour = juce::Colour::fromRGB(92, 198, 164);
    }

    correlationText = correlationEstimateAvailable ? juce::String(postCorrelation, 2) : "--";

    if(! compensationEnabled) {
        statusLabel.setText("Bypassed", juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(140, 155, 161);
    } else if(! analysisPrimed) {
        statusLabel.setText("Listening", juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(90, 166, 242);
    } else if(! anySignal) {
        statusLabel.setText("Need Signal", juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(214, 132, 75);
    } else if(! anyAcceptedEstimate) {
        statusLabel.setText("Ambiguous", juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(242, 189, 87);
    } else if(alignmentError <= 0.5f) {
        statusLabel.setText("Locked", juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(92, 198, 164);
    } else {
        statusLabel.setText("Adjusting", juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(90, 166, 242);
    }

    if(! adaptiveFirEnabled) {
        adaptiveFirText = "Off";
    } else if(adaptiveFirModeIndex == 0) {
        if(adaptiveFirLearning) {
            adaptiveFirText = "Learning | shape " + juce::String(adaptiveFirStrength * 100.0f, 0) + "% | move "
                              + juce::String(adaptiveFirMovement * 100.0f, 0) + "%";
        } else if(adaptiveFirGateOpen) {
            adaptiveFirText = "Warmup " + juce::String(adaptiveFirLearningProgress * 100.0f, 0) + "% | shape "
                              + juce::String(adaptiveFirStrength * 100.0f, 0) + "%";
        } else {
            adaptiveFirText = "Hold | shape " + juce::String(adaptiveFirStrength * 100.0f, 0) + "% | move "
                              + juce::String(adaptiveFirMovement * 100.0f, 0) + "%";
        }
    } else {
        adaptiveFirText = adaptiveFirActive ? "Frozen | shape " + juce::String(adaptiveFirStrength * 100.0f, 0)
                                                  + "% | move " + juce::String(adaptiveFirMovement * 100.0f, 0) + "%"
                                            : "Frozen idle";
    }

    statusLabel.setColour(juce::Label::textColourId, statusColour.brighter(0.8f));
    addedDelayValueLabel.setText(formatDelayWithFrames(maximumAppliedDelay, sampleRate, framesPerSecond, 2),
                                 juce::dontSendNotification);
    outputSkewValueLabel.setText(formatSamplesAndMilliseconds(alignmentError, sampleRate, 2),
                                 juce::dontSendNotification);
    juce::String analyzerSummary;
    if(! analysisPrimed) {
        analyzerSummary = "Gathering history";
    } else {
        analyzerSummary = measuredChannelCount > 0 ? "Locked " + juce::String(lockedMeasuredChannelCount) + "/"
                                                         + juce::String(measuredChannelCount)
                                                   : "No measured path";
        analyzerSummary += " | floor " + juce::String(minimumConfidence * 100.0f, 0) + "%";

        if(phaseAssistModeIndex == 0) {
            analyzerSummary += " | phase off";
        } else if(phaseAssistActiveCount > 0) {
            analyzerSummary += " | phase " + juce::String(phaseAssistActiveCount) + " @"
                               + juce::String(phaseAssistAverageStrength * 100.0f, 0) + "% +"
                               + juce::String(phaseAssistAverageImprovement, 2);
        } else {
            analyzerSummary += phaseAssistModeIndex == 1 ? " | phase broad armed" : " | phase cascade armed";
        }
    }
    analysisStateValueLabel.setText(analyzerSummary, juce::dontSendNotification);
    sampleRateValueLabel.setText(adaptiveFirText, juce::dontSendNotification);
    polarityStateValueLabel.setText(polarityStateText, juce::dontSendNotification);
    polarityStateValueLabel.setColour(juce::Label::textColourId, polarityStateColour);
    correlationTitleLabel.setText("Worst correlation (post)", juce::dontSendNotification);
    correlationValueLabel.setText(correlationText, juce::dontSendNotification);
    correlationValueLabel.setColour(juce::Label::textColourId,
                                    correlationEstimateAvailable ? correlationMeterColour
                                                                 : juce::Colour::fromRGB(140, 155, 161));
    maxRangeValueLabel.setText(formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0),
                               juce::dontSendNotification);

    repaint();
}
} // namespace didi_compensate
