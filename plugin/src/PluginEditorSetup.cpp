#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"
#include "editor/PluginEditorInternal.h"

#include <algorithm>

namespace didi_compensate {
using namespace plugin_editor;

void AudioPluginAudioProcessorEditor::configureChoiceBox(juce::ComboBox& box)
{
    box.setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
    box.setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
    box.setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
    box.setColour(juce::ComboBox::textColourId, textPrimaryColour());
    box.setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
}

void AudioPluginAudioProcessorEditor::configureViewport(juce::Viewport& viewport)
{
    viewport.setOpaque(false);
    viewport.setScrollBarsShown(true, false, true, false);
    viewport.setScrollBarThickness(10);
    viewport.getVerticalScrollBar().setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
    viewport.getVerticalScrollBar().setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
    viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
}

void AudioPluginAudioProcessorEditor::configureLabel(juce::Label& label, float fontHeight, bool bold)
{
    auto font = label.getFont().withHeight(fontHeight);
    label.setFont(bold ? font.boldened() : font);
    label.setJustificationType(juce::Justification::centredLeft);
    label.setColour(juce::Label::textColourId, textPrimaryColour());
}

void AudioPluginAudioProcessorEditor::configureValueLabel(juce::Label& label, float fontHeight)
{
    configureLabel(label, fontHeight, false);
    label.setColour(juce::Label::textColourId, textSecondaryColour());
}

void AudioPluginAudioProcessorEditor::configureSlider(juce::Slider& slider,
                                                      const juce::String& suffix,
                                                      int textBoxWidth)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, textBoxWidth, 24);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
    slider.setColour(juce::Slider::trackColourId, knobActiveArcColour());
    slider.setColour(juce::Slider::backgroundColourId, knobInactiveArcColour());
    slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void AudioPluginAudioProcessorEditor::configureKnobSlider(juce::Slider& slider,
                                                          const juce::String& suffix,
                                                          int textBoxWidth)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, textBoxWidth, 22);
    slider.setTextValueSuffix(suffix);
    slider.setTextBoxIsEditable(false);
    slider.setScrollWheelEnabled(false);
    slider.setMouseDragSensitivity(220);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
    slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
    slider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
    slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void AudioPluginAudioProcessorEditor::initialiseEditorFrame()
{
    setOpaque(true);
    editorLookAndFeel = std::make_unique<EditorLookAndFeel>();
    setLookAndFeel(editorLookAndFeel.get());
    setResizable(true, true);
    setResizeLimits(825, 488, 2200, 1300);
    statusBackgroundColour = surfaceBackgroundColour();
    statusBorderColour = buttonBorderColour();
}

void AudioPluginAudioProcessorEditor::initialiseViewports()
{
    controlsViewportContent = std::make_unique<ControlsViewportContent>();
    controlsViewport.setViewedComponent(controlsViewportContent.get(), false);
    configureViewport(controlsViewport);
    addAndMakeVisible(controlsViewport);
    controlsViewportContent->addMouseListener(this, true);

    channelViewportContent = std::make_unique<ChannelViewportContent>(*this);
    channelViewport.setViewedComponent(channelViewportContent.get(), false);
    configureViewport(channelViewport);
    addAndMakeVisible(channelViewport);
    channelViewportContent->addMouseListener(this, true);
}

void AudioPluginAudioProcessorEditor::initialiseHeaderComponents()
{
    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    configureLabel(titleLabel, titleFontHeight, true);

    subtitleLabel.setText("GCC-PHAT multichannel alignment dashboard", juce::dontSendNotification);
    configureLabel(subtitleLabel, subtitleFontHeight);
    subtitleLabel.setColour(juce::Label::textColourId, textSecondaryColour());

    presetHeaderLabel.setText({}, juce::dontSendNotification);
    configureLabel(presetHeaderLabel, 12.0f, true);
    presetHeaderLabel.setJustificationType(juce::Justification::centredLeft);
    presetHeaderLabel.setVisible(false);

    presetBox.onChange = [this] { handlePresetSelection(presetBox.getSelectedId()); };
    presetBox.setTextWhenNothingSelected(TRANS("Default"));
    configureChoiceBox(presetBox);

    presetPreviousButton.setButtonText("<");
    presetPreviousButton.onClick = [this] { selectPreviousPreset(); };
    presetPreviousButton.setEnabled(false);
    presetPreviousButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    presetPreviousButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    presetPreviousButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    presetPreviousButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());

    presetNextButton.setButtonText(">");
    presetNextButton.onClick = [this] { selectNextPreset(); };
    presetNextButton.setEnabled(false);
    presetNextButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    presetNextButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    presetNextButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    presetNextButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());

    appearanceToggleButton.setComponentID("appearance-toggle");
    appearanceToggleButton.setToggleState(resolveAppearanceMode(lastAppliedAppearanceMode) == ResolvedAppearance::light,
                                          juce::dontSendNotification);
    appearanceToggleButton.onClick = [this] { toggleAppearanceMode(); };

    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(presetPreviousButton);
    addAndMakeVisible(presetNextButton);
    addAndMakeVisible(appearanceToggleButton);
}

void AudioPluginAudioProcessorEditor::initialiseControlComponents()
{
    auto& controlsContainer = *controlsViewportContent;

    controlsHeaderLabel.setText("Analysis", juce::dontSendNotification);
    configureLabel(controlsHeaderLabel, sectionHeaderFontHeight, true);

    compensationToggle.setButtonText("Enable compensation");
    compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());

    referenceChannelLabel.setText("Reference channel", juce::dontSendNotification);
    configureLabel(referenceChannelLabel, fieldLabelFontHeight, true);
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        referenceChannelBox.addItem(processorRef.getChannelDisplayName(channel), channel + 1);
    }
    configureChoiceBox(referenceChannelBox);

    phaseAssistLabel.setText("Phase assist", juce::dontSendNotification);
    configureLabel(phaseAssistLabel, fieldLabelFontHeight, true);
    phaseAssistBox.addItem("Off", 1);
    phaseAssistBox.addItem("Broad", 2);
    phaseAssistBox.addItem("Cascade", 3);
    configureChoiceBox(phaseAssistBox);

    adaptiveFirModeLabel.setText("Adaptive mode", juce::dontSendNotification);
    configureLabel(adaptiveFirModeLabel, fieldLabelFontHeight, true);
    adaptiveFirModeBox.addItem("Off", 1);
    adaptiveFirModeBox.addItem("Auto", 2);
    adaptiveFirModeBox.addItem("Hold", 3);
    configureChoiceBox(adaptiveFirModeBox);

    analysisWindowLabel.setText("Analysis window", juce::dontSendNotification);
    configureLabel(analysisWindowLabel, fieldLabelFontHeight, true);
    analysisWindowBox.addItem("512 samples", 1);
    analysisWindowBox.addItem("1024 samples", 2);
    analysisWindowBox.addItem("2048 samples", 3);
    analysisWindowBox.addItem("4096 samples", 4);
    configureChoiceBox(analysisWindowBox);

    adaptiveFirTapsLabel.setText("Adaptive taps", juce::dontSendNotification);
    configureLabel(adaptiveFirTapsLabel, fieldLabelFontHeight, true);
    adaptiveFirTapsBox.addItem("24 taps", 1);
    adaptiveFirTapsBox.addItem("48 taps", 2);
    adaptiveFirTapsBox.addItem("96 taps", 3);
    adaptiveFirTapsBox.addItem("192 taps", 4);
    configureChoiceBox(adaptiveFirTapsBox);

    framesPerSecondLabel.setText("Frame rate", juce::dontSendNotification);
    configureLabel(framesPerSecondLabel, fieldLabelFontHeight, true);
    framesPerSecondBox.addItem("23.976 fps", 1);
    framesPerSecondBox.addItem("24 fps", 2);
    framesPerSecondBox.addItem("25 fps", 3);
    framesPerSecondBox.addItem("29.97 fps", 4);
    framesPerSecondBox.addItem("30 fps", 5);
    configureChoiceBox(framesPerSecondBox);

    analysisThresholdLabel.setText("Signal threshold", juce::dontSendNotification);
    configureLabel(analysisThresholdLabel, fieldLabelFontHeight, true);
    configureKnobSlider(analysisThresholdSlider, {}, 96);
    analysisThresholdSlider.textFromValueFunction = [](double value) { return juce::String(value, 1) + " dBFS"; };
    analysisThresholdSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("dBFS", false, false).trim().getDoubleValue();
    };

    minimumConfidenceLabel.setText("Confidence floor", juce::dontSendNotification);
    configureLabel(minimumConfidenceLabel, fieldLabelFontHeight, true);
    configureKnobSlider(minimumConfidenceSlider, {}, 84);
    minimumConfidenceSlider.textFromValueFunction = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
    minimumConfidenceSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };
    minimumConfidenceGuideLabel.setText({}, juce::dontSendNotification);
    configureValueLabel(minimumConfidenceGuideLabel, 11.5f);
    minimumConfidenceGuideLabel.setJustificationType(juce::Justification::centred);
    minimumConfidenceGuideLabel.setColour(juce::Label::textColourId, textSecondaryColour());
    minimumConfidenceGuideLabel.setVisible(false);

    adaptiveFirMixLabel.setText("Adaptive mix", juce::dontSendNotification);
    configureLabel(adaptiveFirMixLabel, fieldLabelFontHeight, true);
    configureKnobSlider(adaptiveFirMixSlider, {}, 84);
    adaptiveFirMixSlider.textFromValueFunction = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
    adaptiveFirMixSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };

    adaptiveFirIntensityLabel.setText("Adaptive strength", juce::dontSendNotification);
    configureLabel(adaptiveFirIntensityLabel, fieldLabelFontHeight, true);
    configureKnobSlider(adaptiveFirIntensitySlider, {}, 84);
    adaptiveFirIntensitySlider.textFromValueFunction = [](double value) {
        return juce::String(value * 100.0, 0) + "%";
    };
    adaptiveFirIntensitySlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };

    maxRangeLabel.setText("Compensation range", juce::dontSendNotification);
    configureLabel(maxRangeLabel, fieldLabelFontHeight, true);
    configureValueLabel(maxRangeValueLabel, 14.0f);

    helpHeaderLabel.setText("Quick guide", juce::dontSendNotification);
    configureLabel(helpHeaderLabel, fieldLabelFontHeight, true);
    configureValueLabel(helpValueLabel, 12.5f);
    helpValueLabel.setJustificationType(juce::Justification::topLeft);

    openUserGuideButton.setButtonText("Open user guide " + juce::String(juce::CharPointer_UTF8(externalLinkSymbol)));
    openUserGuideButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    openUserGuideButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    openUserGuideButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    openUserGuideButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());
    openUserGuideButton.onClick = [] { openUserGuide(); };

    controlsContainer.addAndMakeVisible(controlsHeaderLabel);
    controlsContainer.addAndMakeVisible(compensationToggle);
    controlsContainer.addAndMakeVisible(referenceChannelLabel);
    controlsContainer.addAndMakeVisible(referenceChannelBox);
    controlsContainer.addAndMakeVisible(phaseAssistLabel);
    controlsContainer.addAndMakeVisible(phaseAssistBox);
    controlsContainer.addAndMakeVisible(adaptiveFirModeLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirModeBox);
    controlsContainer.addAndMakeVisible(analysisWindowLabel);
    controlsContainer.addAndMakeVisible(analysisWindowBox);
    controlsContainer.addAndMakeVisible(adaptiveFirTapsLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirTapsBox);
    controlsContainer.addAndMakeVisible(framesPerSecondLabel);
    controlsContainer.addAndMakeVisible(framesPerSecondBox);
    controlsContainer.addAndMakeVisible(analysisThresholdLabel);
    controlsContainer.addAndMakeVisible(analysisThresholdSlider);
    controlsContainer.addAndMakeVisible(minimumConfidenceLabel);
    controlsContainer.addAndMakeVisible(minimumConfidenceSlider);
    controlsContainer.addAndMakeVisible(adaptiveFirMixLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirMixSlider);
    controlsContainer.addAndMakeVisible(adaptiveFirIntensityLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirIntensitySlider);
    controlsContainer.addAndMakeVisible(maxRangeLabel);
    controlsContainer.addAndMakeVisible(maxRangeValueLabel);
    controlsContainer.addAndMakeVisible(helpHeaderLabel);
    controlsContainer.addAndMakeVisible(helpValueLabel);
    controlsContainer.addAndMakeVisible(openUserGuideButton);
}

void AudioPluginAudioProcessorEditor::initialiseOverviewComponents()
{
    configureLabel(statusLabel, fieldLabelFontHeight, true);
    statusLabel.setJustificationType(juce::Justification::centredLeft);

    overviewHeaderLabel.setText({}, juce::dontSendNotification);
    configureLabel(overviewHeaderLabel, sectionHeaderFontHeight, true);
    overviewHeaderLabel.setVisible(false);

    statusTitleLabel.setText("Status", juce::dontSendNotification);
    configureLabel(statusTitleLabel, fieldLabelFontHeight, true);
    statusLabel.setJustificationType(juce::Justification::topLeft);

    addedDelayTitleLabel.setText("Added delay", juce::dontSendNotification);
    configureLabel(addedDelayTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(addedDelayValueLabel, 19.0f);
    addedDelayValueLabel.setJustificationType(juce::Justification::topLeft);
    addedDelayValueLabel.setMinimumHorizontalScale(0.8f);
    addedDelayTitleLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    addedDelayValueLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    addedDelayTitleLabel.setInterceptsMouseClicks(true, false);
    addedDelayValueLabel.setInterceptsMouseClicks(true, false);
    addedDelayTitleLabel.addMouseListener(this, false);
    addedDelayValueLabel.addMouseListener(this, false);

    outputSkewTitleLabel.setText("Output skew", juce::dontSendNotification);
    configureLabel(outputSkewTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(outputSkewValueLabel, 14.0f);
    outputSkewValueLabel.setJustificationType(juce::Justification::topLeft);
    outputSkewValueLabel.setMinimumHorizontalScale(0.8f);
    outputSkewTitleLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    outputSkewValueLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    outputSkewTitleLabel.setInterceptsMouseClicks(true, false);
    outputSkewValueLabel.setInterceptsMouseClicks(true, false);
    outputSkewTitleLabel.addMouseListener(this, false);
    outputSkewValueLabel.addMouseListener(this, false);

    analysisStateTitleLabel.setText("Phase Assist", juce::dontSendNotification);
    configureLabel(analysisStateTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(analysisStateValueLabel, 13.5f);
    analysisStateValueLabel.setMinimumHorizontalScale(0.72f);

    sampleRateTitleLabel.setText("Adaptive FIR", juce::dontSendNotification);
    configureLabel(sampleRateTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(sampleRateValueLabel, 13.5f);
    sampleRateValueLabel.setMinimumHorizontalScale(0.72f);

    polarityStateTitleLabel.setText("Polarity summary", juce::dontSendNotification);
    configureLabel(polarityStateTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(polarityStateValueLabel, 15.0f);
    polarityStateValueLabel.setJustificationType(juce::Justification::topLeft);
    polarityStateValueLabel.setMinimumHorizontalScale(0.72f);

    weakestPathTitleLabel.setText("Weakest path", juce::dontSendNotification);
    configureLabel(weakestPathTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(weakestPathValueLabel, 15.0f);
    weakestPathValueLabel.setJustificationType(juce::Justification::topLeft);
    weakestPathValueLabel.setMinimumHorizontalScale(0.72f);
    configureValueLabel(weakestPathDetailLabel, 12.5f);
    weakestPathDetailLabel.setJustificationType(juce::Justification::topLeft);
    weakestPathDetailLabel.setMinimumHorizontalScale(0.72f);

    correlationTitleLabel.setText("Overall correlation (post)", juce::dontSendNotification);
    configureLabel(correlationTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(correlationValueLabel, 15.0f);
    correlationValueLabel.setJustificationType(juce::Justification::centredRight);

    addAndMakeVisible(statusLabel);
    addAndMakeVisible(statusTitleLabel);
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
    addAndMakeVisible(weakestPathTitleLabel);
    addAndMakeVisible(weakestPathValueLabel);
    addAndMakeVisible(weakestPathDetailLabel);
    addAndMakeVisible(correlationTitleLabel);
    addAndMakeVisible(correlationValueLabel);
}

void AudioPluginAudioProcessorEditor::initialiseChannelComponents(juce::AudioProcessorValueTreeState& parameters)
{
    auto& channelContainer = *channelViewportContent;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto index = static_cast<size_t>(channel);

        channelNumberLabels[index].setText(juce::String(channel + 1), juce::dontSendNotification);
        configureValueLabel(channelNumberLabels[index], channelNumberFontHeight);
        channelNumberLabels[index].setJustificationType(juce::Justification::centred);

        channelTitleLabels[index].setText(processorRef.getChannelDisplayName(channel), juce::dontSendNotification);
        configureLabel(channelTitleLabels[index], channelTitleFontHeight, true);
        channelTitleLabels[index].setEditable(true, true, false);
        channelTitleLabels[index].onTextChange = [this, channel] {
            processorRef.setChannelDisplayName(channel, channelTitleLabels[static_cast<size_t>(channel)].getText());
            refreshChannelSelectorChoices();
            refreshTelemetry();
        };

        configureLabel(channelRoleLabels[index], channelRoleFontHeight);
        configureValueLabel(lagValueLabels[index], channelLagFontHeight);
        configureValueLabel(targetDelayValueLabels[index], channelValueFontHeight);
        configureValueLabel(appliedDelayValueLabels[index], channelValueFontHeight);
        configureValueLabel(inputLevelValueLabels[index], channelValueFontHeight);
        configureValueLabel(outputLevelValueLabels[index], channelValueFontHeight);
        configureValueLabel(confidenceValueLabels[index], channelValueFontHeight);
        configureValueLabel(polarityValueLabels[index], channelValueFontHeight);
        configureValueLabel(channelCorrelationValueLabels[index], channelValueFontHeight);
        targetDelayValueLabels[index].setJustificationType(juce::Justification::centred);
        appliedDelayValueLabels[index].setJustificationType(juce::Justification::centred);
        inputLevelValueLabels[index].setJustificationType(juce::Justification::centred);
        outputLevelValueLabels[index].setJustificationType(juce::Justification::centred);
        confidenceValueLabels[index].setJustificationType(juce::Justification::centred);
        polarityValueLabels[index].setJustificationType(juce::Justification::centred);
        channelCorrelationValueLabels[index].setJustificationType(juce::Justification::centred);
        lagValueLabels[index].setMinimumHorizontalScale(0.72f);
        targetDelayValueLabels[index].setMinimumHorizontalScale(0.75f);
        appliedDelayValueLabels[index].setMinimumHorizontalScale(0.75f);
        inputLevelValueLabels[index].setMinimumHorizontalScale(0.75f);
        outputLevelValueLabels[index].setMinimumHorizontalScale(0.75f);
        confidenceValueLabels[index].setMinimumHorizontalScale(0.75f);
        polarityValueLabels[index].setMinimumHorizontalScale(0.75f);
        channelCorrelationValueLabels[index].setMinimumHorizontalScale(0.75f);

        channelGainLabels[index].setText({}, juce::dontSendNotification);
        configureLabel(channelGainLabels[index], channelGainLabelFontHeight, true);
        channelGainLabels[index].setJustificationType(juce::Justification::centred);
        channelGainLabels[index].setVisible(false);

        auto& channelGainSlider = channelGainSliders[index];
        channelGainSlider.setComponentID("channel-gain-" + juce::String(channel + 1));
        channelGainSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        channelGainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
        channelGainSlider.setTextValueSuffix(" dB");
        channelGainSlider.setDoubleClickReturnValue(true, 0.0);
        channelGainSlider.setMouseDragSensitivity(240);
        channelGainSlider.setTextBoxIsEditable(false);
        channelGainSlider.setScrollWheelEnabled(false);
        channelGainSlider.setRotaryParameters(
            juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
        channelGainSlider.setColour(juce::Slider::thumbColourId, knobPointerColour());
        channelGainSlider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
        channelGainSlider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
        channelGainSlider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
        channelGainSlider.setColour(juce::Slider::textBoxBackgroundColourId, fieldBackgroundColour());
        channelGainSlider.setColour(juce::Slider::textBoxOutlineColourId, fieldBorderColour());
        channelGainSlider.textFromValueFunction = [](double value) {
            const auto prefix = value > 0.0 ? "+" : "";
            return prefix + juce::String(value, 1) + " dB";
        };
        channelGainSlider.valueFromTextFunction = [](const juce::String& text) {
            return text.upToFirstOccurrenceOf("dB", false, false).trim().getDoubleValue();
        };

        channelCorrelationColours[index] = accentNeutralColour();

        channelAlignmentButtons[index].setButtonText("Align");
        channelAlignmentButtons[index].setComponentID("channel-align-switch");
        channelAlignmentButtons[index].setColour(juce::ToggleButton::textColourId, textPrimaryColour());
        channelAlignmentButtons[index].setColour(juce::ToggleButton::tickDisabledColourId, accentTealColour());
        channelAlignmentButtons[index].setColour(juce::ToggleButton::tickColourId, accentTealColour());
        channelAlignmentButtons[index].onClick = [this, channel] {
            const auto enabled = channelAlignmentButtons[static_cast<size_t>(channel)].getToggleState();
            const auto inputChannelCount = processorRef.getUiState().inputChannelCount.load(std::memory_order_relaxed);
            const auto selectedReferenceChannel = juce::roundToInt(processorRef.getValueTreeState()
                                                                       .getRawParameterValue("referenceChannel")
                                                                       ->load(std::memory_order_relaxed));
            processorRef.setChannelAlignmentEnabled(channel, enabled);

            if(channel == selectedReferenceChannel && ! enabled) {
                auto replacementChannel = selectedReferenceChannel;
                auto foundReplacement = false;
                for(int candidate = 0; candidate < inputChannelCount; ++candidate) {
                    if(candidate != channel && processorRef.isChannelAlignmentEnabled(candidate)) {
                        replacementChannel = candidate;
                        foundReplacement = true;
                        break;
                    }
                }

                if(foundReplacement) {
                    if(auto* parameter = processorRef.getValueTreeState().getParameter("referenceChannel")) {
                        parameter->setValueNotifyingHost(
                            parameter->convertTo0to1(static_cast<float>(replacementChannel)));
                    }
                }
            }

            refreshTelemetry();
        };

        polarityInvertButtons[index].setButtonText(juce::String(juce::CharPointer_UTF8("\xcf\x86")));
        polarityInvertButtons[index].setClickingTogglesState(true);
        polarityInvertButtons[index].setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
        polarityInvertButtons[index].setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
        polarityInvertButtons[index].setColour(juce::TextButton::textColourOffId, textPrimaryColour());
        polarityInvertButtons[index].setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());

        inputLevelBars[index] = std::make_unique<VerticalMeterComponent>(
            inputLevelProgress[index], VerticalMeterComponent::Style::audioLevel, &inputClipIndicators[index]);
        outputLevelBars[index] = std::make_unique<VerticalMeterComponent>(
            outputLevelProgress[index], VerticalMeterComponent::Style::audioLevel, &outputClipIndicators[index]);
        confidenceBars[index] = std::make_unique<VerticalMeterComponent>(confidenceProgress[index],
                                                                         VerticalMeterComponent::Style::confidence);

        channelContainer.addAndMakeVisible(*inputLevelBars[index]);
        channelContainer.addAndMakeVisible(*outputLevelBars[index]);
        channelContainer.addAndMakeVisible(*confidenceBars[index]);

        channelContainer.addAndMakeVisible(channelNumberLabels[index]);
        channelContainer.addAndMakeVisible(channelTitleLabels[index]);
        channelContainer.addAndMakeVisible(channelRoleLabels[index]);
        channelContainer.addAndMakeVisible(lagValueLabels[index]);
        channelContainer.addAndMakeVisible(targetDelayValueLabels[index]);
        channelContainer.addAndMakeVisible(appliedDelayValueLabels[index]);
        channelContainer.addAndMakeVisible(inputLevelValueLabels[index]);
        channelContainer.addAndMakeVisible(outputLevelValueLabels[index]);
        channelContainer.addAndMakeVisible(confidenceValueLabels[index]);
        channelContainer.addAndMakeVisible(polarityValueLabels[index]);
        channelContainer.addAndMakeVisible(channelCorrelationValueLabels[index]);
        channelContainer.addAndMakeVisible(channelGainSliders[index]);
        channelContainer.addAndMakeVisible(channelAlignmentButtons[index]);
        channelContainer.addAndMakeVisible(polarityInvertButtons[index]);

        channelGainAttachments[index] = std::make_unique<SliderAttachment>(
            parameters, getChannelPostGainParameterId(channel), channelGainSliders[index]);
        polarityInvertAttachments[index] = std::make_unique<ButtonAttachment>(
            parameters, getInvertChannelPolarityParameterId(channel), polarityInvertButtons[index]);

        registerHelpText(channelTitleLabels[index], "help.channel.card");
        registerHelpText(channelNumberLabels[index], "help.channel.card");
        registerHelpText(channelRoleLabels[index], "help.channel.role");
        registerHelpText(channelAlignmentButtons[index], "help.channel.align");
        registerHelpText(lagValueLabels[index], "help.channel.lag");
        registerHelpText(targetDelayValueLabels[index], "help.channel.targetDelay");
        registerHelpText(appliedDelayValueLabels[index], "help.channel.appliedDelay");
        registerHelpText(inputLevelValueLabels[index], "help.channel.input");
        registerHelpText(outputLevelValueLabels[index], "help.channel.output");
        registerHelpText(confidenceValueLabels[index], "help.channel.confidence");
        registerHelpText(*inputLevelBars[index], "help.channel.input");
        registerHelpText(*outputLevelBars[index], "help.channel.outputBar");
        registerHelpText(*confidenceBars[index], "help.channel.confidence");
        registerHelpText(channelGainSliders[index], "help.channel.gain");
        registerHelpText(polarityValueLabels[index], "help.channel.polarity");
        registerHelpText(channelCorrelationValueLabels[index], "help.channel.correlation");
        registerHelpText(polarityInvertButtons[index], "help.channel.invert");
    }
}

void AudioPluginAudioProcessorEditor::initialiseHelpEntries()
{
    const auto addSharedHelp = [this](const juce::String& text, auto&... components) {
        (registerHelpText(components, text), ...);
    };

    addSharedHelp("help.compensation", compensationToggle, statusLabel);
    addSharedHelp("help.default", presetBox, presetPreviousButton, presetNextButton);
    addSharedHelp("help.appearance", appearanceToggleButton);
    addSharedHelp("help.phaseAssist.status", analysisStateTitleLabel, analysisStateValueLabel);
    addSharedHelp("help.phaseAssist", phaseAssistLabel, phaseAssistBox);
    addSharedHelp("help.referenceChannel", referenceChannelLabel, referenceChannelBox);
    addSharedHelp("help.adaptiveFir.mode", adaptiveFirModeLabel, adaptiveFirModeBox);
    addSharedHelp("help.analysisWindow", analysisWindowLabel, analysisWindowBox);
    addSharedHelp("help.adaptiveFir.taps", adaptiveFirTapsLabel, adaptiveFirTapsBox);
    addSharedHelp("help.frameRate", framesPerSecondLabel, framesPerSecondBox);
    addSharedHelp("help.threshold", analysisThresholdLabel, analysisThresholdSlider);
    addSharedHelp("help.confidenceFloor", minimumConfidenceLabel, minimumConfidenceSlider);
    addSharedHelp("help.adaptiveFir.mix", adaptiveFirMixLabel, adaptiveFirMixSlider);
    addSharedHelp("help.adaptiveFir.intensity", adaptiveFirIntensityLabel, adaptiveFirIntensitySlider);
    addSharedHelp("help.range", maxRangeLabel, maxRangeValueLabel);
    addSharedHelp("help.default", openUserGuideButton);
    addSharedHelp("help.compensation", statusTitleLabel);
    addSharedHelp("help.addedDelay", addedDelayTitleLabel, addedDelayValueLabel);
    addSharedHelp("help.outputSkew", outputSkewTitleLabel, outputSkewValueLabel);
    addSharedHelp("help.adaptiveFir.status", sampleRateTitleLabel, sampleRateValueLabel);
    addSharedHelp("help.correlationSummary", weakestPathTitleLabel, weakestPathValueLabel);
    addSharedHelp("help.correlationSummary", weakestPathDetailLabel);
    addSharedHelp("help.correlationSummary", correlationTitleLabel, correlationValueLabel);
    addSharedHelp("help.overview",
                  statusTitleLabel,
                  addedDelayTitleLabel,
                  outputSkewTitleLabel,
                  polarityStateTitleLabel,
                  weakestPathTitleLabel,
                  correlationTitleLabel);

    currentHelpText = getDefaultHelpText();
    helpValueLabel.setText(currentHelpText, juce::dontSendNotification);
}

void AudioPluginAudioProcessorEditor::createParameterAttachments(juce::AudioProcessorValueTreeState& parameters)
{
    compensationAttachment = std::make_unique<ButtonAttachment>(parameters, "compensationEnabled", compensationToggle);
    referenceChannelAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "referenceChannel", referenceChannelBox);
    phaseAssistAttachment = std::make_unique<ComboBoxAttachment>(parameters, "phaseAssistMode", phaseAssistBox);
    adaptiveFirModeAttachment = std::make_unique<ComboBoxAttachment>(parameters, "adaptiveFirMode", adaptiveFirModeBox);
    analysisWindowAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "analysisWindowSize", analysisWindowBox);
    adaptiveFirTapsAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "adaptiveFirTapCount", adaptiveFirTapsBox);
    framesPerSecondAttachment = std::make_unique<ComboBoxAttachment>(parameters, "framesPerSecond", framesPerSecondBox);
    analysisThresholdAttachment =
        std::make_unique<SliderAttachment>(parameters, "analysisThreshold", analysisThresholdSlider);
    minimumConfidenceAttachment =
        std::make_unique<SliderAttachment>(parameters, "minimumConfidence", minimumConfidenceSlider);
    adaptiveFirMixAttachment = std::make_unique<SliderAttachment>(parameters, "adaptiveFirMix", adaptiveFirMixSlider);
    adaptiveFirIntensityAttachment =
        std::make_unique<SliderAttachment>(parameters, "adaptiveFirIntensity", adaptiveFirIntensitySlider);
}

} // namespace didi_compensate
