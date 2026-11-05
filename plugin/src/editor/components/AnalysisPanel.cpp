#include "DidiCompensator/editor/components/AnalysisPanel.h"

#include "DidiCompensator/editor/EditorTheme.h"
#include "DidiCompensator/processing/Options.h"

#include <algorithm>

namespace didi_compensator::editor::components {
using namespace plugin_editor;

namespace {
    auto optionLabel(int value, const char* unit) -> juce::String
    {
        return juce::String(value) + " " + juce::translate(unit);
    }

    auto framesPerSecondItemText(size_t index) -> juce::String
    {
        return juce::String(processing::framesPerSecondOptions[index].label) + " " + juce::translate("fps");
    }

    void configureLabel(juce::Label& label, float fontHeight, bool bold = false)
    {
        auto font = label.getFont().withHeight(fontHeight);
        label.setFont(bold ? font.boldened() : font);
        label.setJustificationType(juce::Justification::centredLeft);
    }

    void configureChoiceBox(juce::ComboBox& box)
    {
        box.setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
        box.setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
        box.setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
        box.setColour(juce::ComboBox::textColourId, textPrimaryColour());
        box.setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    }

    void configureKnobSlider(juce::Slider& slider, int textBoxWidth)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, textBoxWidth, 22);
        slider.setTextBoxIsEditable(false);
        slider.setScrollWheelEnabled(false);
        slider.setMouseDragSensitivity(220);
        slider.setRotaryParameters(
            juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
        slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
        slider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
        slider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
        slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void setPrimaryLabelColour(juce::Label& label)
    {
        label.setColour(juce::Label::textColourId, textPrimaryColour());
    }

    void setSecondaryLabelColour(juce::Label& label)
    {
        label.setColour(juce::Label::textColourId, textSecondaryColour());
    }

    void styleTextButton(juce::TextButton& button)
    {
        button.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
        button.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
        button.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
        button.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());
    }
} // namespace

AnalysisPanel::AnalysisPanel()
{
    setComponentID("analysis-panel");
    setOpaque(false);

    addAndMakeVisible(controlsHeaderLabel);
    addAndMakeVisible(compensationToggle);
    addAndMakeVisible(referenceChannelLabel);
    addAndMakeVisible(referenceChannelBox);
    addAndMakeVisible(phaseAssistLabel);
    addAndMakeVisible(phaseAssistBox);
    addAndMakeVisible(adaptiveFirModeLabel);
    addAndMakeVisible(adaptiveFirModeBox);
    addAndMakeVisible(analysisWindowLabel);
    addAndMakeVisible(analysisWindowBox);
    addAndMakeVisible(lookaheadLabel);
    addAndMakeVisible(lookaheadBox);
    lookaheadBox.setComponentID("lookahead-selector");
    addAndMakeVisible(trackingResponseLabel);
    addAndMakeVisible(trackingResponseBox);
    addAndMakeVisible(trackingWarningLabel);
    trackingResponseBox.setComponentID("tracking-response-selector");
    trackingWarningLabel.setComponentID("tracking-response-warning");
    trackingResponseBox.onChange = [this] { updateTrackingWarning(); };
    addAndMakeVisible(adaptiveFirTapsLabel);
    addAndMakeVisible(adaptiveFirTapsBox);
    addAndMakeVisible(framesPerSecondLabel);
    addAndMakeVisible(framesPerSecondBox);
    addAndMakeVisible(analysisThresholdLabel);
    addAndMakeVisible(analysisThresholdSlider);
    addAndMakeVisible(minimumConfidenceLabel);
    addAndMakeVisible(minimumConfidenceSlider);
    addAndMakeVisible(adaptiveFirMixLabel);
    addAndMakeVisible(adaptiveFirMixSlider);
    addAndMakeVisible(adaptiveFirIntensityLabel);
    addAndMakeVisible(adaptiveFirIntensitySlider);
    addAndMakeVisible(maxRangeLabel);
    addAndMakeVisible(maxRangeValueLabel);
    addAndMakeVisible(helpHeaderLabel);
    addAndMakeVisible(helpValueLabel);
    addAndMakeVisible(openUserGuideButton);

    configureLabel(controlsHeaderLabel, sectionHeaderFontHeight, true);
    configureLabel(referenceChannelLabel, fieldLabelFontHeight, true);
    configureLabel(phaseAssistLabel, fieldLabelFontHeight, true);
    configureLabel(adaptiveFirModeLabel, fieldLabelFontHeight, true);
    configureLabel(analysisWindowLabel, fieldLabelFontHeight, true);
    configureLabel(lookaheadLabel, fieldLabelFontHeight, true);
    configureLabel(trackingResponseLabel, fieldLabelFontHeight, true);
    configureLabel(trackingWarningLabel, 11.0f);
    configureLabel(adaptiveFirTapsLabel, fieldLabelFontHeight, true);
    configureLabel(framesPerSecondLabel, fieldLabelFontHeight, true);
    configureLabel(analysisThresholdLabel, fieldLabelFontHeight, true);
    configureLabel(minimumConfidenceLabel, fieldLabelFontHeight, true);
    configureLabel(adaptiveFirMixLabel, fieldLabelFontHeight, true);
    configureLabel(adaptiveFirIntensityLabel, fieldLabelFontHeight, true);
    configureLabel(maxRangeLabel, fieldLabelFontHeight, true);
    configureLabel(helpHeaderLabel, fieldLabelFontHeight, true);
    configureLabel(maxRangeValueLabel, 14.0f);
    configureLabel(helpValueLabel, 12.5f);
    helpValueLabel.setJustificationType(juce::Justification::topLeft);

    for(int channel = 0; channel < processing::maximumSupportedChannelCount; ++channel) {
        referenceChannelBox.addItem(TRANS("Channel") + " " + juce::String(channel + 1), channel + 1);
    }
    for(size_t index = 0; index < processing::phaseAssistModeNames.size(); ++index)
        phaseAssistBox.addItem(juce::translate(processing::phaseAssistModeNames[index]), static_cast<int>(index) + 1);
    for(size_t index = 0; index < processing::adaptiveFirModeNames.size(); ++index)
        adaptiveFirModeBox.addItem(juce::translate(processing::adaptiveFirModeNames[index]),
                                   static_cast<int>(index) + 1);
    for(size_t index = 0; index < processing::analysisWindowOptions.size(); ++index)
        analysisWindowBox.addItem(optionLabel(processing::analysisWindowOptions[index], "samples"),
                                  static_cast<int>(index) + 1);
    for(size_t index = 0; index < processing::lookaheadMilliseconds.size(); ++index) {
        const auto ms = processing::lookaheadMilliseconds[index];
        lookaheadBox.addItem(ms == 0 ? TRANS("Off") : juce::String(ms) + " ms", static_cast<int>(index) + 1);
    }
    for(size_t index = 0; index < processing::adaptiveFirTapOptions.size(); ++index)
        adaptiveFirTapsBox.addItem(optionLabel(processing::adaptiveFirTapOptions[index], "taps"),
                                   static_cast<int>(index) + 1);
    for(size_t index = 0; index < processing::trackingResponseNames.size(); ++index)
        trackingResponseBox.addItem(juce::translate(processing::trackingResponseNames[index]),
                                    static_cast<int>(index) + 1);
    for(size_t index = 0; index < processing::framesPerSecondOptions.size(); ++index)
        framesPerSecondBox.addItem(framesPerSecondItemText(index), static_cast<int>(index) + 1);

    configureChoiceBox(referenceChannelBox);
    configureChoiceBox(phaseAssistBox);
    configureChoiceBox(adaptiveFirModeBox);
    configureChoiceBox(analysisWindowBox);
    configureChoiceBox(lookaheadBox);
    configureChoiceBox(trackingResponseBox);
    configureChoiceBox(adaptiveFirTapsBox);
    configureChoiceBox(framesPerSecondBox);

    configureKnobSlider(analysisThresholdSlider, 96);
    analysisThresholdSlider.textFromValueFunction = [](double value) { return juce::String(value, 1) + " dBFS"; };
    analysisThresholdSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("dBFS", false, false).trim().getDoubleValue();
    };

    configureKnobSlider(minimumConfidenceSlider, 84);
    minimumConfidenceSlider.textFromValueFunction = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
    minimumConfidenceSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };

    configureKnobSlider(adaptiveFirMixSlider, 84);
    adaptiveFirMixSlider.textFromValueFunction = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
    adaptiveFirMixSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };

    configureKnobSlider(adaptiveFirIntensitySlider, 84);
    adaptiveFirIntensitySlider.textFromValueFunction = [](double value) {
        return juce::String(value * 100.0, 0) + "%";
    };
    adaptiveFirIntensitySlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("%", false, false).trim().getDoubleValue() / 100.0;
    };

    compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    refreshStaticText();
    applyTheme();
}

void AnalysisPanel::applyTheme()
{
    const ScopedTheme theme(*this);
    setPrimaryLabelColour(controlsHeaderLabel);
    setPrimaryLabelColour(referenceChannelLabel);
    setPrimaryLabelColour(phaseAssistLabel);
    setPrimaryLabelColour(adaptiveFirModeLabel);
    setPrimaryLabelColour(analysisWindowLabel);
    setPrimaryLabelColour(lookaheadLabel);
    setPrimaryLabelColour(trackingResponseLabel);
    trackingWarningLabel.setColour(juce::Label::textColourId, warningTextColour());
    setPrimaryLabelColour(adaptiveFirTapsLabel);
    setPrimaryLabelColour(framesPerSecondLabel);
    setPrimaryLabelColour(analysisThresholdLabel);
    setPrimaryLabelColour(minimumConfidenceLabel);
    setPrimaryLabelColour(adaptiveFirMixLabel);
    setPrimaryLabelColour(adaptiveFirIntensityLabel);
    setPrimaryLabelColour(maxRangeLabel);
    setPrimaryLabelColour(helpHeaderLabel);
    setPrimaryLabelColour(maxRangeValueLabel);
    setSecondaryLabelColour(helpValueLabel);
    compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    configureChoiceBox(referenceChannelBox);
    configureChoiceBox(phaseAssistBox);
    configureChoiceBox(adaptiveFirModeBox);
    configureChoiceBox(analysisWindowBox);
    configureChoiceBox(lookaheadBox);
    configureChoiceBox(trackingResponseBox);
    configureChoiceBox(adaptiveFirTapsBox);
    configureChoiceBox(framesPerSecondBox);
    configureKnobSlider(analysisThresholdSlider, 96);
    configureKnobSlider(minimumConfidenceSlider, 84);
    configureKnobSlider(adaptiveFirMixSlider, 84);
    configureKnobSlider(adaptiveFirIntensitySlider, 84);
    styleTextButton(openUserGuideButton);
}

void AnalysisPanel::refreshStaticText()
{
    controlsHeaderLabel.setText(TRANS("Analysis"), juce::dontSendNotification);
    compensationToggle.setButtonText(TRANS("Enable compensation"));
    referenceChannelLabel.setText(TRANS("Reference channel"), juce::dontSendNotification);
    phaseAssistLabel.setText(TRANS("Phase assist"), juce::dontSendNotification);
    adaptiveFirModeLabel.setText(TRANS("Adaptive mode"), juce::dontSendNotification);
    analysisWindowLabel.setText(TRANS("Analysis window"), juce::dontSendNotification);
    lookaheadLabel.setText(TRANS("Lookahead"), juce::dontSendNotification);
    lookaheadBox.changeItemText(1, TRANS("Off"));
    trackingResponseLabel.setText(TRANS("Tracking response"), juce::dontSendNotification);
    for(size_t index = 0; index < processing::trackingResponseNames.size(); ++index)
        trackingResponseBox.changeItemText(static_cast<int>(index) + 1,
                                           juce::translate(processing::trackingResponseNames[index]));
    updateTrackingWarning();
    adaptiveFirTapsLabel.setText(TRANS("Adaptive taps"), juce::dontSendNotification);
    framesPerSecondLabel.setText(TRANS("Frame rate"), juce::dontSendNotification);
    analysisThresholdLabel.setText(TRANS("Signal threshold"), juce::dontSendNotification);
    minimumConfidenceLabel.setText(TRANS("Confidence floor"), juce::dontSendNotification);
    adaptiveFirMixLabel.setText(TRANS("Adaptive mix"), juce::dontSendNotification);
    adaptiveFirIntensityLabel.setText(TRANS("Adaptive strength"), juce::dontSendNotification);
    maxRangeLabel.setText(TRANS("Compensation range"), juce::dontSendNotification);
    helpHeaderLabel.setText(TRANS("Quick guide"), juce::dontSendNotification);
    openUserGuideButton.setButtonText(TRANS("Open user guide") + " "
                                      + juce::String(juce::CharPointer_UTF8(externalLinkSymbol)));

    for(size_t index = 0; index < processing::phaseAssistModeNames.size(); ++index)
        phaseAssistBox.changeItemText(static_cast<int>(index) + 1,
                                      juce::translate(processing::phaseAssistModeNames[index]));
    for(size_t index = 0; index < processing::adaptiveFirModeNames.size(); ++index)
        adaptiveFirModeBox.changeItemText(static_cast<int>(index) + 1,
                                          juce::translate(processing::adaptiveFirModeNames[index]));
    for(size_t index = 0; index < processing::analysisWindowOptions.size(); ++index)
        analysisWindowBox.changeItemText(static_cast<int>(index) + 1,
                                         optionLabel(processing::analysisWindowOptions[index], "samples"));
    for(size_t index = 0; index < processing::adaptiveFirTapOptions.size(); ++index)
        adaptiveFirTapsBox.changeItemText(static_cast<int>(index) + 1,
                                          optionLabel(processing::adaptiveFirTapOptions[index], "taps"));
    for(size_t index = 0; index < processing::framesPerSecondOptions.size(); ++index)
        framesPerSecondBox.changeItemText(static_cast<int>(index) + 1, framesPerSecondItemText(index));
}

void AnalysisPanel::setHelpText(const juce::String& text)
{
    helpValueLabel.setText(text, juce::dontSendNotification);
}

void AnalysisPanel::setMaxRangeText(const juce::String& text)
{
    maxRangeValueLabel.setText(text, juce::dontSendNotification);
}

void AnalysisPanel::setReferenceChannelName(int itemId, const juce::String& name)
{
    referenceChannelBox.changeItemText(itemId, name);
}

void AnalysisPanel::setReferenceChannelEnabled(int itemId, bool enabled)
{
    referenceChannelBox.setItemEnabled(itemId, enabled);
}

void AnalysisPanel::setMinimumConfidenceAccent(juce::Colour colour)
{
    minimumConfidenceSlider.setColour(juce::Slider::trackColourId, colour);
    minimumConfidenceSlider.setColour(juce::Slider::thumbColourId, colour.brighter(0.35f));
}

void AnalysisPanel::setOpenUserGuideHandler(std::function<void()> handler)
{
    openUserGuideButton.onClick = [callback = std::move(handler)]() {
        if(callback) {
            callback();
        }
    };
}

auto AnalysisPanel::selectedFramesPerSecondId() const noexcept -> int
{
    return framesPerSecondBox.getSelectedId();
}

void AnalysisPanel::registerHelpTargets(const HelpRegistrar& registerHelp)
{
    registerHelp(compensationToggle, "help.compensation");
    registerHelp(referenceChannelLabel, "help.referenceChannel");
    registerHelp(referenceChannelBox, "help.referenceChannel");
    registerHelp(phaseAssistLabel, "help.phaseAssist");
    registerHelp(phaseAssistBox, "help.phaseAssist");
    registerHelp(adaptiveFirModeLabel, "help.adaptiveFir.mode");
    registerHelp(adaptiveFirModeBox, "help.adaptiveFir.mode");
    registerHelp(analysisWindowLabel, "help.analysisWindow");
    registerHelp(analysisWindowBox, "help.analysisWindow");
    registerHelp(lookaheadLabel, "help.lookahead");
    registerHelp(lookaheadBox, "help.lookahead");
    registerHelp(trackingResponseLabel, "help.trackingResponse");
    registerHelp(trackingResponseBox, "help.trackingResponse");
    registerHelp(trackingWarningLabel, "help.trackingResponse");
    registerHelp(adaptiveFirTapsLabel, "help.adaptiveFir.taps");
    registerHelp(adaptiveFirTapsBox, "help.adaptiveFir.taps");
    registerHelp(framesPerSecondLabel, "help.frameRate");
    registerHelp(framesPerSecondBox, "help.frameRate");
    registerHelp(analysisThresholdLabel, "help.threshold");
    registerHelp(analysisThresholdSlider, "help.threshold");
    registerHelp(minimumConfidenceLabel, "help.confidenceFloor");
    registerHelp(minimumConfidenceSlider, "help.confidenceFloor");
    registerHelp(adaptiveFirMixLabel, "help.adaptiveFir.mix");
    registerHelp(adaptiveFirMixSlider, "help.adaptiveFir.mix");
    registerHelp(adaptiveFirIntensityLabel, "help.adaptiveFir.intensity");
    registerHelp(adaptiveFirIntensitySlider, "help.adaptiveFir.intensity");
    registerHelp(maxRangeLabel, "help.range");
    registerHelp(maxRangeValueLabel, "help.range");
    registerHelp(openUserGuideButton, "help.default");
}

auto AnalysisPanel::compensationToggleControl() noexcept -> juce::ToggleButton&
{
    return compensationToggle;
}
auto AnalysisPanel::referenceChannelControl() noexcept -> juce::ComboBox&
{
    return referenceChannelBox;
}
auto AnalysisPanel::phaseAssistControl() noexcept -> juce::ComboBox&
{
    return phaseAssistBox;
}
auto AnalysisPanel::adaptiveFirModeControl() noexcept -> juce::ComboBox&
{
    return adaptiveFirModeBox;
}
auto AnalysisPanel::analysisWindowControl() noexcept -> juce::ComboBox&
{
    return analysisWindowBox;
}
auto AnalysisPanel::lookaheadControl() noexcept -> juce::ComboBox&
{
    return lookaheadBox;
}
auto AnalysisPanel::trackingResponseControl() noexcept -> juce::ComboBox&
{
    return trackingResponseBox;
}
void AnalysisPanel::updateTrackingWarning()
{
    trackingWarningLabel.setText(trackingResponseBox.getSelectedId() == 1
                                     ? TRANS("Ultra Fast: may cause audible timing jumps.")
                                     : juce::String(),
                                 juce::dontSendNotification);
}
auto AnalysisPanel::adaptiveFirTapsControl() noexcept -> juce::ComboBox&
{
    return adaptiveFirTapsBox;
}
auto AnalysisPanel::framesPerSecondControl() noexcept -> juce::ComboBox&
{
    return framesPerSecondBox;
}
auto AnalysisPanel::analysisThresholdControl() noexcept -> juce::Slider&
{
    return analysisThresholdSlider;
}
auto AnalysisPanel::minimumConfidenceControl() noexcept -> juce::Slider&
{
    return minimumConfidenceSlider;
}
auto AnalysisPanel::adaptiveFirMixControl() noexcept -> juce::Slider&
{
    return adaptiveFirMixSlider;
}
auto AnalysisPanel::adaptiveFirIntensityControl() noexcept -> juce::Slider&
{
    return adaptiveFirIntensitySlider;
}

void AnalysisPanel::resized()
{
    auto controlsBounds = getLocalBounds().reduced(4, 2);
    const auto layoutStackedRow = [&controlsBounds](juce::Label& label, juce::Component& component, int controlHeight) {
        auto row = controlsBounds.removeFromTop(42);
        label.setBounds(row.removeFromTop(16));
        row.removeFromTop(4);
        component.setBounds(row.removeFromTop(controlHeight));
        controlsBounds.removeFromTop(4);
    };
    const auto layoutInlineRow =
        [&controlsBounds](juce::Label& label, juce::Component& component, int controlWidth, int rowHeight = 46) {
            auto row = controlsBounds.removeFromTop(rowHeight);
            auto controlBounds = row.removeFromRight(std::min(controlWidth, row.getWidth()));
            row.removeFromRight(8);
            label.setBounds(row);
            component.setBounds(controlBounds);
            controlsBounds.removeFromTop(4);
        };

    controlsHeaderLabel.setBounds(controlsBounds.removeFromTop(26));
    controlsBounds.removeFromTop(8);
    compensationToggle.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(8);
    layoutStackedRow(referenceChannelLabel, referenceChannelBox, 28);
    layoutStackedRow(analysisWindowLabel, analysisWindowBox, 28);
    layoutStackedRow(maxRangeLabel, maxRangeValueLabel, 26);
    layoutInlineRow(lookaheadLabel, lookaheadBox, 168, 28);
    layoutInlineRow(trackingResponseLabel, trackingResponseBox, 168, 28);
    trackingWarningLabel.setBounds(controlsBounds.removeFromTop(20));
    controlsBounds.removeFromTop(4);
    layoutInlineRow(analysisThresholdLabel, analysisThresholdSlider, 182, 46);
    layoutInlineRow(minimumConfidenceLabel, minimumConfidenceSlider, 182, 46);
    minimumConfidenceGuideLabel.setBounds({});
    layoutInlineRow(framesPerSecondLabel, framesPerSecondBox, 168, 28);
    layoutInlineRow(phaseAssistLabel, phaseAssistBox, 168, 28);
    layoutInlineRow(adaptiveFirModeLabel, adaptiveFirModeBox, 168, 28);
    layoutInlineRow(adaptiveFirTapsLabel, adaptiveFirTapsBox, 168, 28);
    layoutInlineRow(adaptiveFirMixLabel, adaptiveFirMixSlider, 182, 46);
    layoutInlineRow(adaptiveFirIntensityLabel, adaptiveFirIntensitySlider, 182, 46);
    controlsBounds.removeFromTop(4);
    helpHeaderLabel.setBounds(controlsBounds.removeFromTop(16));
    controlsBounds.removeFromTop(4);
    helpValueLabel.setBounds(controlsBounds.removeFromTop(94));
    controlsBounds.removeFromTop(6);
    openUserGuideButton.setBounds(controlsBounds.removeFromTop(30));
}

auto AnalysisPanel::getPreferredContentHeight() const noexcept -> int
{
    return std::max(minimumContentHeight, openUserGuideButton.getBottom() + 8);
}
} // namespace didi_compensator::editor::components
