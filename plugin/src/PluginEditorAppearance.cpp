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
    const auto targetMode =
        headerSection.appearanceToggleButton.getToggleState() ? AppearanceMode::light : AppearanceMode::dark;
    processorRef.setAppearanceMode(targetMode);
    syncAppearanceFromProcessor(true);
}

void AudioPluginAudioProcessorEditor::updateAppearanceToggleState()
{
    headerSection.appearanceToggleButton.setToggleState(
        resolveAppearanceMode(lastAppliedAppearanceMode) == ResolvedAppearance::light, juce::dontSendNotification);
}

void AudioPluginAudioProcessorEditor::applyAppearance()
{
    auto& header = headerSection;
    auto& analysis = analysisSection;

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

    stylePrimaryLabel(header.titleLabel);
    styleSecondaryLabel(header.subtitleLabel);
    stylePrimaryLabel(statusLabel);
    stylePrimaryLabel(analysis.controlsHeaderLabel);
    stylePrimaryLabel(analysis.referenceChannelLabel);
    stylePrimaryLabel(analysis.phaseAssistLabel);
    stylePrimaryLabel(analysis.adaptiveFirModeLabel);
    stylePrimaryLabel(analysis.analysisWindowLabel);
    stylePrimaryLabel(analysis.adaptiveFirTapsLabel);
    stylePrimaryLabel(analysis.framesPerSecondLabel);
    stylePrimaryLabel(analysis.analysisThresholdLabel);
    stylePrimaryLabel(analysis.minimumConfidenceLabel);
    styleSecondaryLabel(analysis.minimumConfidenceGuideLabel);
    stylePrimaryLabel(analysis.adaptiveFirMixLabel);
    stylePrimaryLabel(analysis.adaptiveFirIntensityLabel);
    stylePrimaryLabel(analysis.maxRangeLabel);
    stylePrimaryLabel(analysis.helpHeaderLabel);
    styleSecondaryLabel(analysis.helpValueLabel);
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
    stylePrimaryLabel(analysis.maxRangeValueLabel);

    analysis.compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    header.appearanceToggleButton.setColour(juce::ToggleButton::textColourId, textPrimaryColour());

    styleChoiceBox(header.presetBox);
    styleChoiceBox(analysis.referenceChannelBox);
    styleChoiceBox(analysis.phaseAssistBox);
    styleChoiceBox(analysis.adaptiveFirModeBox);
    styleChoiceBox(analysis.analysisWindowBox);
    styleChoiceBox(analysis.adaptiveFirTapsBox);
    styleChoiceBox(analysis.framesPerSecondBox);

    styleTextButton(header.presetPreviousButton);
    styleTextButton(header.presetNextButton);
    styleTextButton(analysis.openUserGuideButton);

    styleTransparentKnob(analysis.analysisThresholdSlider);
    styleTransparentKnob(analysis.minimumConfidenceSlider);
    styleTransparentKnob(analysis.adaptiveFirMixSlider);
    styleTransparentKnob(analysis.adaptiveFirIntensitySlider);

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

    analysisSection.repaint();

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
    auto& header = headerSection;
    auto& analysis = analysisSection;

    header.titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    header.subtitleLabel.setText(TRANS("GCC-PHAT multichannel alignment dashboard"), juce::dontSendNotification);
    header.presetHeaderLabel.setText({}, juce::dontSendNotification);
    header.presetBox.setTextWhenNothingSelected(TRANS("Default"));
    refreshPresetChoices();
    analysis.controlsHeaderLabel.setText(TRANS("Analysis"), juce::dontSendNotification);
    analysis.compensationToggle.setButtonText(TRANS("Enable compensation"));
    analysis.referenceChannelLabel.setText(TRANS("Reference channel"), juce::dontSendNotification);
    analysis.phaseAssistLabel.setText(TRANS("Phase assist"), juce::dontSendNotification);
    analysis.adaptiveFirModeLabel.setText(TRANS("Adaptive mode"), juce::dontSendNotification);
    analysis.analysisWindowLabel.setText(TRANS("Analysis window"), juce::dontSendNotification);
    analysis.adaptiveFirTapsLabel.setText(TRANS("Adaptive taps"), juce::dontSendNotification);
    analysis.framesPerSecondLabel.setText(TRANS("Frame rate"), juce::dontSendNotification);
    analysis.analysisThresholdLabel.setText(TRANS("Signal threshold"), juce::dontSendNotification);
    analysis.minimumConfidenceLabel.setText(TRANS("Confidence floor"), juce::dontSendNotification);
    analysis.minimumConfidenceGuideLabel.setText({}, juce::dontSendNotification);
    analysis.adaptiveFirMixLabel.setText(TRANS("Adaptive mix"), juce::dontSendNotification);
    analysis.adaptiveFirIntensityLabel.setText(TRANS("Adaptive strength"), juce::dontSendNotification);
    analysis.maxRangeLabel.setText(TRANS("Compensation range"), juce::dontSendNotification);
    analysis.helpHeaderLabel.setText(TRANS("Quick guide"), juce::dontSendNotification);
    analysis.openUserGuideButton.setButtonText(TRANS("Open user guide") + " "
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
    analysis.phaseAssistBox.changeItemText(1, TRANS("Off"));
    analysis.phaseAssistBox.changeItemText(2, TRANS("Broad"));
    analysis.phaseAssistBox.changeItemText(3, TRANS("Cascade"));
    analysis.adaptiveFirModeBox.changeItemText(1, TRANS("Off"));
    analysis.adaptiveFirModeBox.changeItemText(2, TRANS("Auto"));
    analysis.adaptiveFirModeBox.changeItemText(3, TRANS("Hold"));
    analysis.analysisWindowBox.changeItemText(1, "512 " + juce::translate("samples"));
    analysis.analysisWindowBox.changeItemText(2, "1024 " + juce::translate("samples"));
    analysis.analysisWindowBox.changeItemText(3, "2048 " + juce::translate("samples"));
    analysis.analysisWindowBox.changeItemText(4, "4096 " + juce::translate("samples"));
    analysis.adaptiveFirTapsBox.changeItemText(1, "24 " + juce::translate("taps"));
    analysis.adaptiveFirTapsBox.changeItemText(2, "48 " + juce::translate("taps"));
    analysis.adaptiveFirTapsBox.changeItemText(3, "96 " + juce::translate("taps"));
    analysis.adaptiveFirTapsBox.changeItemText(4, "192 " + juce::translate("taps"));
    analysis.framesPerSecondBox.changeItemText(1, "23.976 " + juce::translate("fps"));
    analysis.framesPerSecondBox.changeItemText(2, "24 " + juce::translate("fps"));
    analysis.framesPerSecondBox.changeItemText(3, "25 " + juce::translate("fps"));
    analysis.framesPerSecondBox.changeItemText(4, "29.97 " + juce::translate("fps"));
    analysis.framesPerSecondBox.changeItemText(5, "30 " + juce::translate("fps"));

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelAlignmentButtons[static_cast<size_t>(channel)].setButtonText(TRANS("Align"));
        channelGainLabels[static_cast<size_t>(channel)].setText({}, juce::dontSendNotification);
        channelTitleLabels[static_cast<size_t>(channel)].setText(processorRef.getChannelDisplayName(channel),
                                                                 juce::dontSendNotification);
    }

    if(currentHelpText.isEmpty() || currentHelpText == getDefaultHelpText()) {
        currentHelpText = getDefaultHelpText();
        analysis.helpValueLabel.setText(currentHelpText, juce::dontSendNotification);
    }
}

void AudioPluginAudioProcessorEditor::refreshChannelSelectorChoices()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        analysisSection.referenceChannelBox.changeItemText(channel + 1, processorRef.getChannelDisplayName(channel));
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
