#include "DidiCompensator/editor/components/ChannelRow.h"

#include "DidiCompensator/editor/EditorDrawing.h"
#include "DidiCompensator/editor/EditorTheme.h"

#include <algorithm>
#include <array>

namespace didi_compensator::editor::components {
using namespace plugin_editor;

namespace {
    void configureLabel(juce::Label& label, float fontHeight, bool bold = false)
    {
        auto font = label.getFont().withHeight(fontHeight);
        label.setFont(bold ? font.boldened() : font);
        label.setJustificationType(juce::Justification::centredLeft);
    }

    void configureValueLabel(juce::Label& label, float fontHeight)
    {
        configureLabel(label, fontHeight, false);
        label.setColour(juce::Label::textColourId, textSecondaryColour());
    }
} // namespace

ChannelRow::ChannelRow(int channelIndexIn) : channelIndex(channelIndexIn)
{
    setOpaque(false);
    setComponentID("channel-row-" + juce::String(channelIndex + 1));

    channelNumberLabel.setText(juce::String(channelIndex + 1), juce::dontSendNotification);
    configureValueLabel(channelNumberLabel, channelNumberFontHeight);
    channelNumberLabel.setJustificationType(juce::Justification::centred);

    configureLabel(channelTitleLabel, channelTitleFontHeight, true);
    channelTitleLabel.setEditable(true, true, false);
    channelTitleLabel.onTextChange = [this] {
        if(titleChangeHandler) {
            titleChangeHandler(channelTitleLabel.getText());
        }
    };

    configureLabel(channelRoleLabel, channelRoleFontHeight);
    configureValueLabel(lagValueLabel, channelLagFontHeight);
    configureValueLabel(targetDelayValueLabel, channelValueFontHeight);
    configureValueLabel(appliedDelayValueLabel, channelValueFontHeight);
    configureValueLabel(inputLevelValueLabel, channelValueFontHeight);
    configureValueLabel(outputLevelValueLabel, channelValueFontHeight);
    configureValueLabel(confidenceValueLabel, channelValueFontHeight);
    configureValueLabel(polarityValueLabel, channelValueFontHeight);
    configureValueLabel(correlationValueLabel, channelValueFontHeight);

    targetDelayValueLabel.setJustificationType(juce::Justification::centred);
    appliedDelayValueLabel.setJustificationType(juce::Justification::centred);
    inputLevelValueLabel.setJustificationType(juce::Justification::centred);
    outputLevelValueLabel.setJustificationType(juce::Justification::centred);
    confidenceValueLabel.setJustificationType(juce::Justification::centred);
    polarityValueLabel.setJustificationType(juce::Justification::centred);
    correlationValueLabel.setJustificationType(juce::Justification::centred);

    lagValueLabel.setMinimumHorizontalScale(0.72f);
    targetDelayValueLabel.setMinimumHorizontalScale(0.75f);
    appliedDelayValueLabel.setMinimumHorizontalScale(0.75f);
    inputLevelValueLabel.setMinimumHorizontalScale(0.75f);
    outputLevelValueLabel.setMinimumHorizontalScale(0.75f);
    confidenceValueLabel.setMinimumHorizontalScale(0.75f);
    polarityValueLabel.setMinimumHorizontalScale(0.75f);
    correlationValueLabel.setMinimumHorizontalScale(0.75f);

    channelGainSlider.setComponentID("channel-gain-" + juce::String(channelIndex + 1));
    channelGainSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    channelGainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
    channelGainSlider.setTextValueSuffix(" dB");
    channelGainSlider.setDoubleClickReturnValue(true, 0.0);
    channelGainSlider.setMouseDragSensitivity(240);
    channelGainSlider.setTextBoxIsEditable(false);
    channelGainSlider.setScrollWheelEnabled(false);
    channelGainSlider.setRotaryParameters(
        juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
    channelGainSlider.textFromValueFunction = [](double value) {
        const auto prefix = value > 0.0 ? "+" : "";
        return prefix + juce::String(value, 1) + " dB";
    };
    channelGainSlider.valueFromTextFunction = [](const juce::String& text) {
        return text.upToFirstOccurrenceOf("dB", false, false).trim().getDoubleValue();
    };

    channelAlignmentButton.setComponentID("channel-align-switch");
    polarityInvertButton.setClickingTogglesState(true);
    polarityInvertButton.setButtonText(juce::String(juce::CharPointer_UTF8("\xcf\x86")));

    inputLevelBar = std::make_unique<VerticalMeterComponent>(
        inputLevelProgress, VerticalMeterComponent::Style::audioLevel, &inputClipIndicator);
    outputLevelBar = std::make_unique<VerticalMeterComponent>(
        outputLevelProgress, VerticalMeterComponent::Style::audioLevel, &outputClipIndicator);
    confidenceBar =
        std::make_unique<VerticalMeterComponent>(confidenceProgress, VerticalMeterComponent::Style::confidence);

    addAndMakeVisible(channelNumberLabel);
    addAndMakeVisible(channelTitleLabel);
    addAndMakeVisible(channelRoleLabel);
    addAndMakeVisible(lagValueLabel);
    addAndMakeVisible(targetDelayValueLabel);
    addAndMakeVisible(appliedDelayValueLabel);
    addAndMakeVisible(inputLevelValueLabel);
    addAndMakeVisible(outputLevelValueLabel);
    addAndMakeVisible(confidenceValueLabel);
    addAndMakeVisible(polarityValueLabel);
    addAndMakeVisible(correlationValueLabel);
    addAndMakeVisible(channelGainSlider);
    addAndMakeVisible(channelAlignmentButton);
    addAndMakeVisible(polarityInvertButton);
    addAndMakeVisible(*inputLevelBar);
    addAndMakeVisible(*outputLevelBar);
    addAndMakeVisible(*confidenceBar);

    refreshStaticText();
    applyTheme();
}

void ChannelRow::applyTheme()
{
    const ScopedTheme theme(*this);
    channelTitleLabel.setColour(juce::Label::textColourId, state.titleColour);
    channelNumberLabel.setColour(juce::Label::textColourId, state.numberColour);
    channelRoleLabel.setColour(juce::Label::textColourId, state.roleColour);
    lagValueLabel.setColour(juce::Label::textColourId, state.lagColour);
    targetDelayValueLabel.setColour(juce::Label::textColourId, state.targetDelayColour);
    appliedDelayValueLabel.setColour(juce::Label::textColourId, state.appliedDelayColour);
    inputLevelValueLabel.setColour(juce::Label::textColourId, state.inputLevelColour);
    outputLevelValueLabel.setColour(juce::Label::textColourId, state.outputLevelColour);
    confidenceValueLabel.setColour(juce::Label::textColourId, state.confidenceColour);
    polarityValueLabel.setColour(juce::Label::textColourId, state.polarityColour);
    correlationValueLabel.setColour(juce::Label::textColourId, state.correlationTextColour);

    channelAlignmentButton.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    channelAlignmentButton.setColour(juce::ToggleButton::tickDisabledColourId, accentTealColour());
    channelAlignmentButton.setColour(juce::ToggleButton::tickColourId, accentTealColour());

    channelGainSlider.setColour(juce::Slider::thumbColourId, knobPointerColour());
    channelGainSlider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
    channelGainSlider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
    channelGainSlider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    channelGainSlider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    channelGainSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

    polarityInvertButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    polarityInvertButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    polarityInvertButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    polarityInvertButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());

    repaint();
}

void ChannelRow::refreshStaticText()
{
    channelAlignmentButton.setButtonText(TRANS("Align"));
}

void ChannelRow::setState(const ChannelRowState& newState)
{
    const ScopedTheme theme(*this);
    state = newState;

    if(! channelTitleLabel.isBeingEdited()) {
        channelTitleLabel.setText(state.titleText, juce::dontSendNotification);
    }

    channelRoleLabel.setText(state.roleText, juce::dontSendNotification);
    lagValueLabel.setText(state.lagText, juce::dontSendNotification);
    targetDelayValueLabel.setText(state.targetDelayText, juce::dontSendNotification);
    appliedDelayValueLabel.setText(state.appliedDelayText, juce::dontSendNotification);
    inputLevelValueLabel.setText(state.inputLevelText, juce::dontSendNotification);
    outputLevelValueLabel.setText(state.outputLevelText, juce::dontSendNotification);
    confidenceValueLabel.setText(state.confidenceText, juce::dontSendNotification);
    polarityValueLabel.setText(state.polarityText, juce::dontSendNotification);
    correlationValueLabel.setText(state.correlationText, juce::dontSendNotification);

    channelAlignmentButton.setToggleState(state.alignmentEnabled, juce::dontSendNotification);
    channelAlignmentButton.setEnabled(state.alignmentButtonEnabled);
    channelGainSlider.setEnabled(state.gainEnabled);
    polarityInvertButton.setEnabled(state.polarityButtonEnabled);

    inputLevelProgress = state.inputLevelProgress;
    outputLevelProgress = state.outputLevelProgress;
    confidenceProgress = state.confidenceProgress;
    inputClipIndicator = state.inputClip;
    outputClipIndicator = state.outputClip;

    applyTheme();
}

void ChannelRow::setTitleChangeHandler(TitleChangeHandler handler)
{
    titleChangeHandler = std::move(handler);
}

void ChannelRow::registerHelpTargets(const HelpRegistrar& registerHelp)
{
    registerHelp(channelTitleLabel, "help.channel.card");
    registerHelp(channelNumberLabel, "help.channel.card");
    registerHelp(channelRoleLabel, "help.channel.role");
    registerHelp(channelAlignmentButton, "help.channel.align");
    registerHelp(lagValueLabel, "help.channel.lag");
    registerHelp(targetDelayValueLabel, "help.channel.targetDelay");
    registerHelp(appliedDelayValueLabel, "help.channel.appliedDelay");
    registerHelp(inputLevelValueLabel, "help.channel.input");
    registerHelp(outputLevelValueLabel, "help.channel.output");
    registerHelp(confidenceValueLabel, "help.channel.confidence");
    registerHelp(*inputLevelBar, "help.channel.input");
    registerHelp(*outputLevelBar, "help.channel.outputBar");
    registerHelp(*confidenceBar, "help.channel.confidence");
    registerHelp(channelGainSlider, "help.channel.gain");
    registerHelp(polarityValueLabel, "help.channel.polarity");
    registerHelp(correlationValueLabel, "help.channel.correlation");
    registerHelp(polarityInvertButton, "help.channel.invert");
}

auto ChannelRow::isTitleBeingEdited() const noexcept -> bool
{
    return channelTitleLabel.isBeingEdited();
}

auto ChannelRow::gainSlider() noexcept -> juce::Slider&
{
    return channelGainSlider;
}
auto ChannelRow::gainSlider() const noexcept -> const juce::Slider&
{
    return channelGainSlider;
}
auto ChannelRow::alignmentButton() noexcept -> juce::ToggleButton&
{
    return channelAlignmentButton;
}
auto ChannelRow::alignmentButton() const noexcept -> const juce::ToggleButton&
{
    return channelAlignmentButton;
}
auto ChannelRow::polarityButton() noexcept -> juce::TextButton&
{
    return polarityInvertButton;
}
auto ChannelRow::polarityButton() const noexcept -> const juce::TextButton&
{
    return polarityInvertButton;
}
auto ChannelRow::titleLabel() noexcept -> juce::Label&
{
    return channelTitleLabel;
}
auto ChannelRow::titleLabel() const noexcept -> const juce::Label&
{
    return channelTitleLabel;
}
auto ChannelRow::numberLabel() noexcept -> juce::Label&
{
    return channelNumberLabel;
}
auto ChannelRow::numberLabel() const noexcept -> const juce::Label&
{
    return channelNumberLabel;
}

void ChannelRow::resized()
{
    correlationMeterBounds = {};

    auto rowBounds = getLocalBounds().reduced(8, 8);
    auto columns = splitHorizontalByWeights(rowBounds, channelColumnWeights);

    channelNumberLabel.setBounds(columns[0].reduced(2, 4));

    auto channelBounds = columns[1].reduced(4, 6);
    auto channelHeaderRow = channelBounds.removeFromTop(22);
    channelTitleLabel.setBounds(channelHeaderRow);
    channelBounds.removeFromTop(3);
    channelRoleLabel.setBounds(channelBounds.removeFromTop(16));
    channelBounds.removeFromTop(4);
    auto alignBounds = channelBounds.removeFromTop(20);
    channelAlignmentButton.setBounds(alignBounds.removeFromLeft(std::min(114, alignBounds.getWidth())));

    auto gainBounds = columns[2].reduced(2, 6);
    const auto gainKnobSize = std::min({gainBounds.getWidth(), gainBounds.getHeight() - 16, 46});
    channelGainSlider.setBounds(juce::Rectangle<int>(
        gainBounds.getCentreX() - (gainKnobSize / 2), gainBounds.getY(), gainKnobSize, gainKnobSize + 16));

    lagValueLabel.setBounds(columns[3].reduced(6, 8));
    targetDelayValueLabel.setBounds(columns[4].reduced(6, 10));
    appliedDelayValueLabel.setBounds(columns[5].reduced(6, 10));

    auto inputBounds = columns[6].reduced(6, 6);
    inputLevelValueLabel.setBounds(inputBounds.removeFromTop(16));
    inputBounds.removeFromTop(6);
    const auto inputMeterWidth = std::min(channelMeterWidth, inputBounds.getWidth());
    inputLevelBar->setBounds(juce::Rectangle<int>(inputBounds.getRight() - inputMeterWidth,
                                                  inputBounds.getY(),
                                                  inputMeterWidth,
                                                  std::max(24, inputBounds.getHeight())));

    auto outputBounds = columns[7].reduced(6, 6);
    outputLevelValueLabel.setBounds(outputBounds.removeFromTop(16));
    outputBounds.removeFromTop(6);
    const auto outputMeterWidth = std::min(channelMeterWidth, outputBounds.getWidth());
    outputLevelBar->setBounds(juce::Rectangle<int>(outputBounds.getRight() - outputMeterWidth,
                                                   outputBounds.getY(),
                                                   outputMeterWidth,
                                                   std::max(24, outputBounds.getHeight())));

    auto confidenceBounds = columns[8].reduced(6, 6);
    confidenceValueLabel.setBounds(confidenceBounds.removeFromTop(16));
    confidenceBounds.removeFromTop(6);
    const auto confidenceMeterWidth = std::min(channelMeterWidth, confidenceBounds.getWidth());
    confidenceBar->setBounds(juce::Rectangle<int>(confidenceBounds.getRight() - confidenceMeterWidth,
                                                  confidenceBounds.getY(),
                                                  confidenceMeterWidth,
                                                  std::max(24, confidenceBounds.getHeight())));

    auto polarityBounds = columns[9].reduced(6, 6);
    polarityValueLabel.setBounds(polarityBounds.removeFromTop(16));
    polarityBounds.removeFromTop(8);
    const auto polarityButtonSize =
        std::min(channelPolarityButtonSize, std::min(polarityBounds.getWidth(), polarityBounds.getHeight()));
    polarityInvertButton.setBounds(juce::Rectangle<int>(polarityBounds.getCentreX() - (polarityButtonSize / 2),
                                                        polarityBounds.getY(),
                                                        polarityButtonSize,
                                                        polarityButtonSize));

    auto correlationBounds = columns[10].reduced(6, 6);
    correlationValueLabel.setBounds(correlationBounds.removeFromTop(16));
    correlationBounds.removeFromTop(8);
    correlationMeterBounds = correlationBounds.removeFromTop(5);
}

void ChannelRow::paint(juce::Graphics& g)
{
    const ScopedTheme theme(*this);
    static const std::array<juce::String, 4> levelScaleLabels {
        juce::String("0"), juce::String("-24"), juce::String("-48"), juce::String("-96")};
    static const std::array<float, 4> levelScalePositions {
        0.0f,
        juce::jmap(-24.0f, 0.0f, static_cast<float>(meterFloorDb), 0.0f, 1.0f),
        juce::jmap(-48.0f, 0.0f, static_cast<float>(meterFloorDb), 0.0f, 1.0f),
        1.0f};
    static const std::array<juce::String, 3> confidenceScaleLabels {
        juce::String("100"), juce::String("50"), juce::String("0")};

    g.setColour(appBackgroundColour());
    g.fillRect(getLocalBounds());

    auto separatorBounds = getLocalBounds().reduced(8, 10);
    auto separatorColumns = splitHorizontalByWeights(separatorBounds, channelColumnWeights);
    g.setColour(controlOutlineColour().withAlpha(0.20f));
    g.drawLine(static_cast<float>(separatorBounds.getX()),
               static_cast<float>(getHeight() - 1),
               static_cast<float>(separatorBounds.getRight()),
               static_cast<float>(getHeight() - 1),
               1.0f);

    for(size_t index = 1; index < separatorColumns.size(); ++index) {
        if(index == 1) {
            continue;
        }

        const auto x = static_cast<float>(separatorColumns[index].getX());
        g.drawLine(x,
                   static_cast<float>(separatorBounds.getY() + 6),
                   x,
                   static_cast<float>(separatorBounds.getBottom() - 6),
                   1.0f);
    }

    drawCorrelationMeter(g,
                         correlationMeterBounds,
                         state.correlationDisplayValue,
                         state.correlationAvailable,
                         state.correlationMeterColour);

    const auto getScaleBounds = [&](size_t columnIndex, juce::Component* meterComponent) {
        if(meterComponent == nullptr) {
            return juce::Rectangle<int> {};
        }

        auto scaleBounds = separatorColumns[columnIndex].reduced(4, 6);
        scaleBounds.removeFromTop(22);
        scaleBounds.setY(meterComponent->getY());
        scaleBounds.setHeight(meterComponent->getHeight());
        scaleBounds.setRight(meterComponent->getX() - 4);
        return scaleBounds;
    };

    drawVerticalScaleLabelsAtPositions(g,
                                       getScaleBounds(6, inputLevelBar.get()),
                                       levelScaleLabels,
                                       levelScalePositions,
                                       textSecondaryColour().withAlpha(0.86f));
    drawVerticalScaleLabelsAtPositions(g,
                                       getScaleBounds(7, outputLevelBar.get()),
                                       levelScaleLabels,
                                       levelScalePositions,
                                       textSecondaryColour().withAlpha(0.86f));
    drawVerticalScaleLabels(
        g, getScaleBounds(8, confidenceBar.get()), confidenceScaleLabels, textSecondaryColour().withAlpha(0.86f));
}
} // namespace didi_compensator::editor::components
