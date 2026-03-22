#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace audio_plugin {
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    auto& parameters = processorRef.getValueTreeState();

    setOpaque(true);

    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    configureLabel(titleLabel, 28.0f, true);

    subtitleLabel.setText("GCC-PHAT stereo alignment dashboard", juce::dontSendNotification);
    configureLabel(subtitleLabel, 15.0f);
    subtitleLabel.setColour(juce::Label::textColourId, juce::Colour::fromRGB(176, 197, 201));

    configureLabel(statusLabel, 13.0f, true);
    statusLabel.setJustificationType(juce::Justification::centred);

    controlsHeaderLabel.setText("Controls", juce::dontSendNotification);
    configureLabel(controlsHeaderLabel, 18.0f, true);

    compensationToggle.setButtonText("Enable compensation");
    compensationToggle.setColour(juce::ToggleButton::textColourId, juce::Colour::fromRGB(238, 244, 244));
    addAndMakeVisible(compensationToggle);

    reverbRobustToggle.setButtonText("Reverb robust mode");
    reverbRobustToggle.setColour(juce::ToggleButton::textColourId, juce::Colour::fromRGB(238, 244, 244));
    addAndMakeVisible(reverbRobustToggle);

    invertMeasuredPolarityToggle.setButtonText("Invert measured path polarity");
    invertMeasuredPolarityToggle.setColour(juce::ToggleButton::textColourId, juce::Colour::fromRGB(238, 244, 244));
    addAndMakeVisible(invertMeasuredPolarityToggle);

    referenceChannelLabel.setText("Reference channel", juce::dontSendNotification);
    configureLabel(referenceChannelLabel, 13.0f, true);
    referenceChannelBox.addItem("Channel 1", 1);
    referenceChannelBox.addItem("Channel 2", 2);
    addAndMakeVisible(referenceChannelBox);

    analysisThresholdLabel.setText("Signal threshold", juce::dontSendNotification);
    configureLabel(analysisThresholdLabel, 13.0f, true);
    configureSlider(analysisThresholdSlider, " RMS");

    minimumConfidenceLabel.setText("Confidence floor", juce::dontSendNotification);
    configureLabel(minimumConfidenceLabel, 13.0f, true);
    configureSlider(minimumConfidenceSlider, "");

    maxRangeLabel.setText("Compensation range", juce::dontSendNotification);
    configureLabel(maxRangeLabel, 13.0f, true);
    configureValueLabel(maxRangeValueLabel, 14.0f);

    overviewHeaderLabel.setText("Alignment Overview", juce::dontSendNotification);
    configureLabel(overviewHeaderLabel, 18.0f, true);

    outputSkewTitleLabel.setText("Output skew", juce::dontSendNotification);
    configureLabel(outputSkewTitleLabel, 13.0f, true);
    configureValueLabel(outputSkewValueLabel, 22.0f);

    analysisStateTitleLabel.setText("Analyzer", juce::dontSendNotification);
    configureLabel(analysisStateTitleLabel, 13.0f, true);
    configureValueLabel(analysisStateValueLabel, 15.0f);

    sampleRateTitleLabel.setText("Sample rate", juce::dontSendNotification);
    configureLabel(sampleRateTitleLabel, 13.0f, true);
    configureValueLabel(sampleRateValueLabel, 15.0f);

    analysisWindowTitleLabel.setText("Analysis window", juce::dontSendNotification);
    configureLabel(analysisWindowTitleLabel, 13.0f, true);
    configureValueLabel(analysisWindowValueLabel, 15.0f);

    polarityStateTitleLabel.setText("Polarity", juce::dontSendNotification);
    configureLabel(polarityStateTitleLabel, 13.0f, true);
    configureValueLabel(polarityStateValueLabel, 15.0f);

    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(controlsHeaderLabel);
    addAndMakeVisible(referenceChannelLabel);
    addAndMakeVisible(analysisThresholdLabel);
    addAndMakeVisible(minimumConfidenceLabel);
    addAndMakeVisible(maxRangeLabel);
    addAndMakeVisible(maxRangeValueLabel);
    addAndMakeVisible(overviewHeaderLabel);
    addAndMakeVisible(outputSkewTitleLabel);
    addAndMakeVisible(outputSkewValueLabel);
    addAndMakeVisible(analysisStateTitleLabel);
    addAndMakeVisible(analysisStateValueLabel);
    addAndMakeVisible(sampleRateTitleLabel);
    addAndMakeVisible(sampleRateValueLabel);
    addAndMakeVisible(analysisWindowTitleLabel);
    addAndMakeVisible(analysisWindowValueLabel);
    addAndMakeVisible(polarityStateTitleLabel);
    addAndMakeVisible(polarityStateValueLabel);
    addAndMakeVisible(analysisThresholdSlider);
    addAndMakeVisible(minimumConfidenceSlider);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelTitleLabels[static_cast<size_t>(channel)].setText("Channel " + juce::String(channel + 1),
                                                                 juce::dontSendNotification);
        configureLabel(channelTitleLabels[static_cast<size_t>(channel)], 18.0f, true);

        configureLabel(channelRoleLabels[static_cast<size_t>(channel)], 13.0f, true);
        configureValueLabel(lagValueLabels[static_cast<size_t>(channel)], 22.0f);
        configureValueLabel(targetDelayValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(appliedDelayValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(inputLevelValueLabels[static_cast<size_t>(channel)], 14.0f);
        configureValueLabel(confidenceValueLabels[static_cast<size_t>(channel)], 14.0f);

        inputLevelBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(inputLevelProgress[static_cast<size_t>(channel)]);
        confidenceBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(confidenceProgress[static_cast<size_t>(channel)]);
        delayBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(delayProgress[static_cast<size_t>(channel)]);

        inputLevelBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);
        confidenceBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);
        delayBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);

        inputLevelBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                                juce::Colour::fromRGB(92, 198, 164));
        confidenceBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                                juce::Colour::fromRGB(242, 189, 87));
        delayBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId,
                                                           juce::Colour::fromRGB(90, 166, 242));

        for(auto* bar : {inputLevelBars[static_cast<size_t>(channel)].get(),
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
        addAndMakeVisible(confidenceValueLabels[static_cast<size_t>(channel)]);
    }

    compensationAttachment = std::make_unique<ButtonAttachment>(parameters, "compensationEnabled", compensationToggle);
    reverbRobustAttachment = std::make_unique<ButtonAttachment>(parameters, "reverbRobust", reverbRobustToggle);
    invertMeasuredPolarityAttachment =
        std::make_unique<ButtonAttachment>(parameters, "invertMeasuredPolarity", invertMeasuredPolarityToggle);
    referenceChannelAttachment =
        std::make_unique<ComboBoxAttachment>(parameters, "referenceChannel", referenceChannelBox);
    analysisThresholdAttachment =
        std::make_unique<SliderAttachment>(parameters, "analysisThreshold", analysisThresholdSlider);
    minimumConfidenceAttachment =
        std::make_unique<SliderAttachment>(parameters, "minimumConfidence", minimumConfidenceSlider);

    setSize(980, 640);
    refreshTelemetry();
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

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
        g.setColour(juce::Colour::fromRGBA(7, 14, 18, 210));
        g.fillRoundedRectangle(bounds.toFloat(), 18.0f);
        g.setColour(juce::Colour::fromRGBA(125, 162, 167, 48));
        g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 18.0f, 1.0f);
    };

    drawCard(controlsCardBounds);
    drawCard(overviewCardBounds);
    drawCard(channelCardBounds[0]);
    drawCard(channelCardBounds[1]);

    g.setColour(juce::Colour::fromRGBA(255, 255, 255, 16));
    g.fillRect(headerBounds.withTrimmedTop(headerBounds.getHeight() - 1));

    const auto statusBounds = statusLabel.getBounds().toFloat();
    g.setColour(statusColour.withAlpha(0.22f));
    g.fillRoundedRectangle(statusBounds, statusBounds.getHeight() * 0.5f);
    g.setColour(statusColour.withAlpha(0.9f));
    g.drawRoundedRectangle(statusBounds, statusBounds.getHeight() * 0.5f, 1.0f);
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

    auto contentBounds = bounds;
    controlsCardBounds = contentBounds.removeFromLeft(280);
    contentBounds.removeFromLeft(14);

    overviewCardBounds = contentBounds.removeFromTop(176);
    contentBounds.removeFromTop(14);
    auto channelArea = contentBounds;
    channelCardBounds[0] = channelArea.removeFromLeft(channelArea.getWidth() / 2);
    channelArea.removeFromLeft(14);
    channelCardBounds[1] = channelArea;

    auto controlsBounds = controlsCardBounds.reduced(20);
    controlsHeaderLabel.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(12);
    compensationToggle.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(12);
    reverbRobustToggle.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(12);
    invertMeasuredPolarityToggle.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(12);
    referenceChannelLabel.setBounds(controlsBounds.removeFromTop(20));
    referenceChannelBox.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(16);
    analysisThresholdLabel.setBounds(controlsBounds.removeFromTop(20));
    analysisThresholdSlider.setBounds(controlsBounds.removeFromTop(44));
    controlsBounds.removeFromTop(12);
    minimumConfidenceLabel.setBounds(controlsBounds.removeFromTop(20));
    minimumConfidenceSlider.setBounds(controlsBounds.removeFromTop(44));
    controlsBounds.removeFromTop(18);
    maxRangeLabel.setBounds(controlsBounds.removeFromTop(20));
    maxRangeValueLabel.setBounds(controlsBounds.removeFromTop(22));

    auto overviewBounds = overviewCardBounds.reduced(20);
    overviewHeaderLabel.setBounds(overviewBounds.removeFromTop(28));
    overviewBounds.removeFromTop(10);

    auto skewBounds = overviewBounds.removeFromLeft(overviewBounds.getWidth() / 2);
    outputSkewTitleLabel.setBounds(skewBounds.removeFromTop(22));
    outputSkewValueLabel.setBounds(skewBounds.removeFromTop(42));

    auto metricsBounds = overviewBounds;
    auto topMetrics = metricsBounds.removeFromTop(56);
    auto leftMetric = topMetrics.removeFromLeft(topMetrics.getWidth() / 2);
    analysisStateTitleLabel.setBounds(leftMetric.removeFromTop(20));
    analysisStateValueLabel.setBounds(leftMetric);
    sampleRateTitleLabel.setBounds(topMetrics.removeFromTop(20));
    sampleRateValueLabel.setBounds(topMetrics);

    metricsBounds.removeFromTop(10);
    auto bottomMetrics = metricsBounds.removeFromTop(56);
    auto leftBottomMetric = bottomMetrics.removeFromLeft(bottomMetrics.getWidth() / 2);
    analysisWindowTitleLabel.setBounds(leftBottomMetric.removeFromTop(20));
    analysisWindowValueLabel.setBounds(leftBottomMetric);
    polarityStateTitleLabel.setBounds(bottomMetrics.removeFromTop(20));
    polarityStateValueLabel.setBounds(bottomMetrics);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        auto cardBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(20);

        auto headerRow = cardBounds.removeFromTop(28);
        channelTitleLabels[static_cast<size_t>(channel)].setBounds(headerRow.removeFromLeft(120));
        channelRoleLabels[static_cast<size_t>(channel)].setBounds(headerRow.removeFromLeft(180));
        cardBounds.removeFromTop(12);

        lagValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(34));
        cardBounds.removeFromTop(10);

        inputLevelValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(20));
        inputLevelBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(18));
        cardBounds.removeFromTop(10);

        confidenceValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(20));
        confidenceBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(18));
        cardBounds.removeFromTop(10);

        appliedDelayValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(20));
        delayBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(18));
        cardBounds.removeFromTop(10);

        targetDelayValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(20));
    }
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
    refreshTelemetry();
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

void AudioPluginAudioProcessorEditor::configureSlider(juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 72, 24);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::thumbColourId, juce::Colour::fromRGB(238, 244, 244));
    slider.setColour(juce::Slider::trackColourId, juce::Colour::fromRGB(70, 179, 143));
    slider.setColour(juce::Slider::backgroundColourId, juce::Colour::fromRGB(38, 58, 62));
}

juce::String
    AudioPluginAudioProcessorEditor::formatSamplesAndMilliseconds(float samples, float sampleRate, int decimals) const
{
    const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
    return juce::String(samples, decimals) + " smp | " + juce::String(milliseconds, 2) + " ms";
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
    const auto referenceChannel = state.referenceChannel.load(std::memory_order_relaxed);
    const auto analysisPrimed = state.analysisPrimed.load(std::memory_order_relaxed);
    const auto compensationEnabled = state.compensationEnabled.load(std::memory_order_relaxed);
    const auto invertMeasuredPolarityEnabled = state.invertMeasuredPolarityEnabled.load(std::memory_order_relaxed);
    const auto alignmentError = state.alignmentErrorSamples.load(std::memory_order_relaxed);
    const auto minimumConfidence = state.minimumConfidence.load(std::memory_order_relaxed);
    const auto analysisWindow = state.analysisWindowSamples.load(std::memory_order_relaxed);
    const auto maxDelaySamples = state.maxDelaySamples.load(std::memory_order_relaxed);
    const auto reverbRobustEnabled = state.reverbRobustEnabled.load(std::memory_order_relaxed);
    const auto measuredChannel = referenceChannel == 0 ? 1 : 0;

    juce::String polarityStateText {"Waiting for estimate"};
    auto polarityStateColour = juce::Colour::fromRGB(205, 226, 229);

    auto anySignal = false;
    auto anyAcceptedEstimate = false;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto& channelState = state.channels[static_cast<size_t>(channel)];
        const auto lag = channelState.trackedLagSamples.load(std::memory_order_relaxed);
        const auto confidence = channelState.confidence.load(std::memory_order_relaxed);
        const auto rms = channelState.inputRms.load(std::memory_order_relaxed);
        const auto targetDelay = channelState.targetDelaySamples.load(std::memory_order_relaxed);
        const auto appliedDelay = channelState.appliedDelaySamples.load(std::memory_order_relaxed);
        const auto polarityCorrelation = channelState.polarityCorrelation.load(std::memory_order_relaxed);
        const auto signalPresent = channelState.signalPresent.load(std::memory_order_relaxed);
        const auto estimateAccepted = channelState.estimateAccepted.load(std::memory_order_relaxed);
        const auto potentialPolarityInversion = channelState.potentialPolarityInversion.load(std::memory_order_relaxed);

        anySignal = anySignal || (channel != referenceChannel && signalPresent);
        anyAcceptedEstimate = anyAcceptedEstimate || (channel != referenceChannel && estimateAccepted);

        channelRoleLabels[static_cast<size_t>(channel)].setText(
            channel == referenceChannel ? "Reference path" : "Measured path", juce::dontSendNotification);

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
        inputLevelValueLabels[static_cast<size_t>(channel)].setText("Input level: " + formatRms(rms),
                                                                    juce::dontSendNotification);
        confidenceValueLabels[static_cast<size_t>(channel)].setText(
            "Confidence: " + juce::String(confidence * 100.0f, 1) + "%", juce::dontSendNotification);

        inputLevelProgress[static_cast<size_t>(channel)] = juce::jlimit(0.0, 1.0, static_cast<double>(rms) / 0.25);
        confidenceProgress[static_cast<size_t>(channel)] = juce::jlimit(0.0, 1.0, static_cast<double>(confidence));
        delayProgress[static_cast<size_t>(channel)] =
            maxDelaySamples > 0
                ? juce::jlimit(0.0, 1.0, static_cast<double>(appliedDelay) / static_cast<double>(maxDelaySamples))
                : 0.0;

        if(channel == measuredChannel) {
            if(! analysisPrimed) {
                polarityStateText = "Waiting for history";
                polarityStateColour = juce::Colour::fromRGB(90, 166, 242);
            } else if(! signalPresent) {
                polarityStateText = "Need measured signal";
                polarityStateColour = juce::Colour::fromRGB(214, 132, 75);
            } else if(! estimateAccepted) {
                polarityStateText = "Need stable lag";
                polarityStateColour = juce::Colour::fromRGB(242, 189, 87);
            } else if(potentialPolarityInversion && invertMeasuredPolarityEnabled) {
                polarityStateText = "Potential inverse, corrected | corr " + juce::String(polarityCorrelation, 2);
                polarityStateColour = juce::Colour::fromRGB(92, 198, 164);
            } else if(potentialPolarityInversion) {
                polarityStateText = "Potential inverse | corr " + juce::String(polarityCorrelation, 2);
                polarityStateColour = juce::Colour::fromRGB(242, 189, 87);
            } else if(invertMeasuredPolarityEnabled) {
                polarityStateText = "Manual invert active | corr " + juce::String(polarityCorrelation, 2);
                polarityStateColour = juce::Colour::fromRGB(90, 166, 242);
            } else {
                polarityStateText = "Normal | corr " + juce::String(polarityCorrelation, 2);
                polarityStateColour = juce::Colour::fromRGB(92, 198, 164);
            }
        }
    }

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

    statusLabel.setColour(juce::Label::textColourId, statusColour.brighter(0.8f));
    outputSkewValueLabel.setText(formatSamplesAndMilliseconds(alignmentError, sampleRate), juce::dontSendNotification);
    analysisStateValueLabel.setText(
        analysisPrimed ? (reverbRobustEnabled ? "Primed | robust mode | floor " : "Primed | standard mode | floor ")
                             + juce::String(minimumConfidence * 100.0f, 0) + "%"
                       : "Gathering history",
        juce::dontSendNotification);
    sampleRateValueLabel.setText(juce::String(sampleRate, 0) + " Hz", juce::dontSendNotification);
    analysisWindowValueLabel.setText(juce::String(analysisWindow) + " samples", juce::dontSendNotification);
    polarityStateValueLabel.setText(polarityStateText, juce::dontSendNotification);
    polarityStateValueLabel.setColour(juce::Label::textColourId, polarityStateColour);
    maxRangeValueLabel.setText(formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0),
                               juce::dontSendNotification);

    repaint();
}
} // namespace audio_plugin
