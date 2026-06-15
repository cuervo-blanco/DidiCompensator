#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"
#include "editor/PluginEditorInternal.h"

namespace didi_compensate {
using namespace plugin_editor;

void AudioPluginAudioProcessorEditor::refreshAppearance()
{
    syncAppearanceFromProcessor(true);
}

void AudioPluginAudioProcessorEditor::syncAppearanceFromProcessor(bool force)
{
    const auto processorAppearance = processorRef.getAppearanceMode();
    const auto resolvedDarkAppearance = resolveAppearanceMode(processorAppearance) == ResolvedAppearance::dark;

    if(! force && processorAppearance == lastAppliedAppearanceMode
       && resolvedDarkAppearance == lastResolvedDarkAppearance) {
        return;
    }

    lastAppliedAppearanceMode = processorAppearance;
    lastResolvedDarkAppearance = resolvedDarkAppearance;
    setGlobalAppearanceMode(lastAppliedAppearanceMode);
    applyAppearance();
}

void AudioPluginAudioProcessorEditor::toggleAppearanceMode()
{
    const auto targetMode = appearanceToggleButton.getToggleState() ? AppearanceMode::light : AppearanceMode::dark;
    processorRef.setAppearanceMode(targetMode);
    syncAppearanceFromProcessor(true);
}

void AudioPluginAudioProcessorEditor::updateAppearanceToggleState()
{
    appearanceToggleButton.setToggleState(resolveAppearanceMode(lastAppliedAppearanceMode) == ResolvedAppearance::light,
                                          juce::dontSendNotification);
}

void AudioPluginAudioProcessorEditor::applyAppearance()
{
    setLookAndFeel(nullptr);
    editorLookAndFeel = std::make_unique<EditorLookAndFeel>();
    setLookAndFeel(editorLookAndFeel.get());
    lastResolvedDarkAppearance = useDarkAppearance();

    statusBackgroundColour = surfaceBackgroundColour();
    statusBorderColour = buttonBorderColour();

    const auto styleChoiceBox = [](juce::ComboBox& box) {
        box.setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
        box.setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
        box.setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
        box.setColour(juce::ComboBox::textColourId, textPrimaryColour());
        box.setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    };
    const auto styleTextButton = [](juce::TextButton& button) {
        button.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
        button.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
        button.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
        button.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());
    };
    const auto stylePrimaryLabel = [](juce::Label& label) {
        label.setColour(juce::Label::textColourId, textPrimaryColour());
    };
    const auto styleSecondaryLabel = [](juce::Label& label) {
        label.setColour(juce::Label::textColourId, textSecondaryColour());
    };
    const auto styleTransparentKnob = [](juce::Slider& slider) {
        slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
        slider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
        slider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
        slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    };
    const auto styleFieldKnob = [](juce::Slider& slider) {
        slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
        slider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
        slider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
        slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
        slider.setColour(juce::Slider::textBoxBackgroundColourId, fieldBackgroundColour());
        slider.setColour(juce::Slider::textBoxOutlineColourId, fieldBorderColour());
    };
    const auto styleViewport = [](juce::Viewport& viewport) {
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
    };

    styleViewport(controlsViewport);
    styleViewport(channelViewport);

    stylePrimaryLabel(titleLabel);
    styleSecondaryLabel(subtitleLabel);
    stylePrimaryLabel(statusLabel);
    stylePrimaryLabel(controlsHeaderLabel);
    stylePrimaryLabel(referenceChannelLabel);
    stylePrimaryLabel(phaseAssistLabel);
    stylePrimaryLabel(adaptiveFirModeLabel);
    stylePrimaryLabel(analysisWindowLabel);
    stylePrimaryLabel(adaptiveFirTapsLabel);
    stylePrimaryLabel(framesPerSecondLabel);
    stylePrimaryLabel(analysisThresholdLabel);
    stylePrimaryLabel(minimumConfidenceLabel);
    styleSecondaryLabel(minimumConfidenceGuideLabel);
    stylePrimaryLabel(adaptiveFirMixLabel);
    stylePrimaryLabel(adaptiveFirIntensityLabel);
    stylePrimaryLabel(maxRangeLabel);
    stylePrimaryLabel(helpHeaderLabel);
    styleSecondaryLabel(helpValueLabel);
    stylePrimaryLabel(statusTitleLabel);
    stylePrimaryLabel(addedDelayTitleLabel);
    stylePrimaryLabel(outputSkewTitleLabel);
    stylePrimaryLabel(analysisStateTitleLabel);
    stylePrimaryLabel(sampleRateTitleLabel);
    stylePrimaryLabel(polarityStateTitleLabel);
    stylePrimaryLabel(weakestPathTitleLabel);
    stylePrimaryLabel(weakestPathValueLabel);
    styleSecondaryLabel(weakestPathDetailLabel);
    stylePrimaryLabel(correlationTitleLabel);
    stylePrimaryLabel(maxRangeValueLabel);

    compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    appearanceToggleButton.setColour(juce::ToggleButton::textColourId, textPrimaryColour());

    styleChoiceBox(presetBox);
    styleChoiceBox(referenceChannelBox);
    styleChoiceBox(phaseAssistBox);
    styleChoiceBox(adaptiveFirModeBox);
    styleChoiceBox(analysisWindowBox);
    styleChoiceBox(adaptiveFirTapsBox);
    styleChoiceBox(framesPerSecondBox);

    styleTextButton(presetPreviousButton);
    styleTextButton(presetNextButton);
    styleTextButton(openUserGuideButton);

    styleTransparentKnob(analysisThresholdSlider);
    styleTransparentKnob(minimumConfidenceSlider);
    styleTransparentKnob(adaptiveFirMixSlider);
    styleTransparentKnob(adaptiveFirIntensitySlider);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        styleFieldKnob(channelGainSliders[static_cast<size_t>(channel)]);
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::textColourId,
                                                                        textPrimaryColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickDisabledColourId,
                                                                        accentTealColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickColourId,
                                                                        accentTealColour());
        styleTextButton(polarityInvertButtons[static_cast<size_t>(channel)]);
    }

    updateAppearanceToggleState();
    refreshTelemetry();
    updateHelpText();
    repaint();

    if(controlsViewportContent != nullptr) {
        controlsViewportContent->repaint();
    }

    if(channelViewportContent != nullptr) {
        channelViewportContent->repaint();
    }
}

void AudioPluginAudioProcessorEditor::refreshTranslatedStrings()
{
    applyTranslations();
    syncAppearanceFromProcessor(true);
    refreshTelemetry();
    updateHelpText();
    resized();
    repaint();
}

void AudioPluginAudioProcessorEditor::applyTranslations()
{
    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    subtitleLabel.setText(TRANS("GCC-PHAT multichannel alignment dashboard"), juce::dontSendNotification);
    presetHeaderLabel.setText({}, juce::dontSendNotification);
    presetBox.setTextWhenNothingSelected(TRANS("Default"));
    refreshPresetChoices();
    controlsHeaderLabel.setText(TRANS("Analysis"), juce::dontSendNotification);
    compensationToggle.setButtonText(TRANS("Enable compensation"));
    referenceChannelLabel.setText(TRANS("Reference channel"), juce::dontSendNotification);
    phaseAssistLabel.setText(TRANS("Phase assist"), juce::dontSendNotification);
    adaptiveFirModeLabel.setText(TRANS("Adaptive mode"), juce::dontSendNotification);
    analysisWindowLabel.setText(TRANS("Analysis window"), juce::dontSendNotification);
    adaptiveFirTapsLabel.setText(TRANS("Adaptive taps"), juce::dontSendNotification);
    framesPerSecondLabel.setText(TRANS("Frame rate"), juce::dontSendNotification);
    analysisThresholdLabel.setText(TRANS("Signal threshold"), juce::dontSendNotification);
    minimumConfidenceLabel.setText(TRANS("Confidence floor"), juce::dontSendNotification);
    minimumConfidenceGuideLabel.setText({}, juce::dontSendNotification);
    adaptiveFirMixLabel.setText(TRANS("Adaptive mix"), juce::dontSendNotification);
    adaptiveFirIntensityLabel.setText(TRANS("Adaptive strength"), juce::dontSendNotification);
    maxRangeLabel.setText(TRANS("Compensation range"), juce::dontSendNotification);
    helpHeaderLabel.setText(TRANS("Quick guide"), juce::dontSendNotification);
    openUserGuideButton.setButtonText(TRANS("Open user guide") + " "
                                      + juce::String(juce::CharPointer_UTF8(externalLinkSymbol)));
    overviewHeaderLabel.setText({}, juce::dontSendNotification);
    statusTitleLabel.setText(TRANS("Status"), juce::dontSendNotification);
    addedDelayTitleLabel.setText(TRANS("Added delay"), juce::dontSendNotification);
    outputSkewTitleLabel.setText(TRANS("Output skew"), juce::dontSendNotification);
    analysisStateTitleLabel.setText(TRANS("Phase Assist"), juce::dontSendNotification);
    sampleRateTitleLabel.setText(TRANS("Adaptive FIR"), juce::dontSendNotification);
    polarityStateTitleLabel.setText(TRANS("Polarity summary"), juce::dontSendNotification);
    weakestPathTitleLabel.setText(TRANS("Weakest path"), juce::dontSendNotification);
    correlationTitleLabel.setText(TRANS("Overall correlation (post)"), juce::dontSendNotification);

    refreshChannelSelectorChoices();
    phaseAssistBox.changeItemText(1, TRANS("Off"));
    phaseAssistBox.changeItemText(2, TRANS("Broad"));
    phaseAssistBox.changeItemText(3, TRANS("Cascade"));
    adaptiveFirModeBox.changeItemText(1, TRANS("Off"));
    adaptiveFirModeBox.changeItemText(2, TRANS("Auto"));
    adaptiveFirModeBox.changeItemText(3, TRANS("Hold"));
    analysisWindowBox.changeItemText(1, "512 " + juce::translate("samples"));
    analysisWindowBox.changeItemText(2, "1024 " + juce::translate("samples"));
    analysisWindowBox.changeItemText(3, "2048 " + juce::translate("samples"));
    analysisWindowBox.changeItemText(4, "4096 " + juce::translate("samples"));
    adaptiveFirTapsBox.changeItemText(1, "24 " + juce::translate("taps"));
    adaptiveFirTapsBox.changeItemText(2, "48 " + juce::translate("taps"));
    adaptiveFirTapsBox.changeItemText(3, "96 " + juce::translate("taps"));
    adaptiveFirTapsBox.changeItemText(4, "192 " + juce::translate("taps"));
    framesPerSecondBox.changeItemText(1, "23.976 " + juce::translate("fps"));
    framesPerSecondBox.changeItemText(2, "24 " + juce::translate("fps"));
    framesPerSecondBox.changeItemText(3, "25 " + juce::translate("fps"));
    framesPerSecondBox.changeItemText(4, "29.97 " + juce::translate("fps"));
    framesPerSecondBox.changeItemText(5, "30 " + juce::translate("fps"));

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelAlignmentButtons[static_cast<size_t>(channel)].setButtonText(TRANS("Align"));
        channelGainLabels[static_cast<size_t>(channel)].setText({}, juce::dontSendNotification);
        channelTitleLabels[static_cast<size_t>(channel)].setText(processorRef.getChannelDisplayName(channel),
                                                                 juce::dontSendNotification);
    }

    if(currentHelpText.isEmpty() || currentHelpText == getDefaultHelpText()) {
        currentHelpText = getDefaultHelpText();
        helpValueLabel.setText(currentHelpText, juce::dontSendNotification);
    }
}

void AudioPluginAudioProcessorEditor::refreshChannelSelectorChoices()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        referenceChannelBox.changeItemText(channel + 1, processorRef.getChannelDisplayName(channel));
    }
}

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

bool AudioPluginAudioProcessorEditor::isChannelAreaVerticallyScrollable() const noexcept
{
    if(channelViewportContent == nullptr) {
        return false;
    }

    return channelViewportContent->getHeight() > channelViewport.getHeight();
}

} // namespace didi_compensate
