#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"
#include "editor/PluginEditorInternal.h"

#include <algorithm>
#include <cmath>

namespace didi_compensate {
using namespace plugin_editor;

void AudioPluginAudioProcessorEditor::timerCallback()
{
    syncAppearanceFromProcessor();

    const auto visibleChannelCount = getVisibleChannelCount();
    if(visibleChannelCount != lastVisibleChannelCount) {
        lastVisibleChannelCount = visibleChannelCount;
        resized();
    }

    refreshTelemetry();
    updateHelpText();
    repaint();
    if(channelViewportContent != nullptr) {
        channelViewportContent->repaint();
    }
}

void AudioPluginAudioProcessorEditor::mouseUp(const juce::MouseEvent& event)
{
    auto* eventComponent = event.eventComponent;
    if(eventComponent == nullptr) {
        return;
    }

    if(eventComponent == &addedDelayTitleLabel || eventComponent == &addedDelayValueLabel
       || eventComponent == &outputSkewTitleLabel || eventComponent == &outputSkewValueLabel) {
        cycleTimeDisplayMode();
    }
}

void AudioPluginAudioProcessorEditor::mouseWheelMove(const juce::MouseEvent& event,
                                                     const juce::MouseWheelDetails& wheel)
{
    if(channelViewportContent == nullptr) {
        return;
    }

    auto* eventComponent = event.eventComponent;
    if(eventComponent == nullptr) {
        return;
    }

    if(eventComponent == &analysisSection || analysisSection.isParentOf(eventComponent)) {
        controlsViewport.useMouseWheelMoveIfNeeded(event, wheel);
        return;
    }

    if(eventComponent == channelViewportContent.get() || channelViewportContent->isParentOf(eventComponent)) {
        channelViewport.useMouseWheelMoveIfNeeded(event, wheel);
    }
}

void AudioPluginAudioProcessorEditor::cycleTimeDisplayMode()
{
    timeDisplayModeIndex = (timeDisplayModeIndex + 1) % 3;
    refreshTelemetry();
}

void AudioPluginAudioProcessorEditor::registerHelpText(juce::Component& component, juce::String text)
{
    helpEntries.emplace_back(&component, std::move(text));
}

juce::String AudioPluginAudioProcessorEditor::getHoveredHelpText() const
{
    for(auto it = helpEntries.rbegin(); it != helpEntries.rend(); ++it) {
        if(it->first != nullptr && it->first->isShowing() && it->first->isMouseOver(true)) {
            return translateHelpKey(it->second);
        }
    }

    return {};
}

int AudioPluginAudioProcessorEditor::getVisibleChannelCount() const
{
    const auto activeChannelCount = processorRef.getUiState().inputChannelCount.load(std::memory_order_relaxed);
    if(activeChannelCount <= 0) {
        return 2;
    }

    return juce::jlimit(2, channelDisplayCount, activeChannelCount);
}

void AudioPluginAudioProcessorEditor::setChannelCardVisible(int channel, bool shouldBeVisible)
{
    const auto index = static_cast<size_t>(channel);
    channelNumberLabels[index].setVisible(shouldBeVisible);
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
    channelGainLabels[index].setVisible(false);
    channelGainSliders[index].setVisible(shouldBeVisible);
    channelAlignmentButtons[index].setVisible(shouldBeVisible);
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
}

void AudioPluginAudioProcessorEditor::updateHelpText()
{
    auto helpText = getHoveredHelpText();
    if(helpText.isEmpty()) {
        helpText = translateHelpKey("help.default");
    }

    if(helpText != currentHelpText) {
        currentHelpText = helpText;
        analysisSection.helpValueLabel.setText(currentHelpText, juce::dontSendNotification);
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

juce::String AudioPluginAudioProcessorEditor::formatTimeReadout(float samples,
                                                                float sampleRate,
                                                                double framesPerSecond,
                                                                int sampleDecimals) const
{
    switch(timeDisplayModeIndex) {
        case 0:
            return juce::String(samples, sampleDecimals) + " smp";
        case 2: {
            const auto frameCount =
                sampleRate > 0.0f && framesPerSecond > 0.0
                    ? (static_cast<double>(samples) / static_cast<double>(sampleRate)) * framesPerSecond
                    : 0.0;
            return juce::String(frameCount, 2) + " fr";
        }
        case 1:
        default: {
            const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
            return juce::String(milliseconds, 2) + " ms";
        }
    }
}

double AudioPluginAudioProcessorEditor::getSelectedFramesPerSecond() const
{
    switch(analysisSection.framesPerSecondBox.getSelectedId()) {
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

juce::String AudioPluginAudioProcessorEditor::formatMeterLevel(double meterProgress) const
{
    if(meterProgress <= 0.001) {
        return "-inf dBFS";
    }

    const auto decibels = juce::jmap(juce::jlimit(0.0, 1.0, meterProgress), 0.0, 1.0, meterFloorDb, 0.0);
    return juce::String(decibels, 1) + " dBFS";
}

void AudioPluginAudioProcessorEditor::refreshTelemetry()
{
    const auto& state = processorRef.getUiState();
    const auto tr = [](const char* text) { return juce::translate(text); };
    const auto formatCompactMilliseconds = [](float samples, float sampleRate, int decimals = 2) {
        const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
        return juce::String(milliseconds, decimals) + " ms";
    };
    const auto formatCompactMeterValue = [this](double meterProgress) { return formatMeterLevel(meterProgress); };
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
    const auto adaptiveFirLearning = state.adaptiveFirLearning.load(std::memory_order_relaxed);
    const auto adaptiveFirGateOpen = state.adaptiveFirGateOpen.load(std::memory_order_relaxed);
    const auto adaptiveFirActive = state.adaptiveFirActive.load(std::memory_order_relaxed);
    const auto phaseAssistAverageBeforeCorrelation =
        state.phaseAssistAverageBeforeCorrelation.load(std::memory_order_relaxed);
    const auto phaseAssistAverageAfterCorrelation =
        state.phaseAssistAverageAfterCorrelation.load(std::memory_order_relaxed);
    const auto adaptiveFirLearningProgress = state.adaptiveFirLearningProgress.load(std::memory_order_relaxed);
    const auto adaptiveFirSettledProgress = state.adaptiveFirSettledProgress.load(std::memory_order_relaxed);
    const auto adaptiveFirBeforeCorrelation = state.adaptiveFirBeforeCorrelation.load(std::memory_order_relaxed);
    const auto adaptiveFirAfterCorrelation = state.adaptiveFirAfterCorrelation.load(std::memory_order_relaxed);
    const auto framesPerSecond = getSelectedFramesPerSecond();
    const auto titleColour = textPrimaryColour();
    const auto valueColour = textSecondaryColour();
    const auto mutedColour = accentNeutralColour();
    const auto dimmedColour = textMutedColour();
    const auto goodColour = accentGreenColour();
    const auto focusColour = listeningTextColour();
    const auto warningColour = accentAmberColour();
    const auto errorColour = accentRedColour();

    const auto confidenceFloorColour = getConfidenceFloorColour(minimumConfidence);
    analysisSection.minimumConfidenceSlider.setColour(juce::Slider::trackColourId, confidenceFloorColour);
    analysisSection.minimumConfidenceSlider.setColour(juce::Slider::thumbColourId,
                                                      confidenceFloorColour.brighter(0.35f));

    juce::String polarityStateText {tr("Waiting for estimate")};
    auto polarityStateColour = textSecondaryColour();
    auto correlationText = juce::String("--");
    auto weakestPathText = juce::String("--");
    auto weakestPathDetailText = juce::String("--");

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto activeInLayout = channel < inputChannelCount;
        const auto storedAlignmentEnabled = processorRef.isChannelAlignmentEnabled(channel);
        const auto allowSelection = activeInLayout && (storedAlignmentEnabled || channel == referenceChannel);
        analysisSection.referenceChannelBox.setItemEnabled(channel + 1, allowSelection);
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
    auto inverseWarningCount = 0;
    auto inverseCorrectedCount = 0;
    auto manualInvertCount = 0;
    auto weakestMeasuredCorrelation = 0.0f;
    auto weakestMeasuredCorrelationAvailable = false;
    auto weakestMeasuredChannel = -1;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto index = static_cast<size_t>(channel);
        const auto activeInLayout = channel < inputChannelCount;
        const auto storedAlignmentEnabled = processorRef.isChannelAlignmentEnabled(channel);
        const auto effectiveAlignmentEnabled = activeInLayout && storedAlignmentEnabled;
        const auto isReferenceChannel = channel == referenceChannel;

        if(! channelTitleLabels[index].isBeingEdited()) {
            channelTitleLabels[index].setText(processorRef.getChannelDisplayName(channel), juce::dontSendNotification);
        }

        channelTitleLabels[index].setColour(juce::Label::textColourId, activeInLayout ? titleColour : mutedColour);
        channelNumberLabels[index].setColour(juce::Label::textColourId, activeInLayout ? titleColour : dimmedColour);
        channelRoleLabels[index].setColour(juce::Label::textColourId, activeInLayout ? mutedColour : dimmedColour);
        lagValueLabels[index].setColour(juce::Label::textColourId, activeInLayout ? valueColour : dimmedColour);
        targetDelayValueLabels[index].setColour(juce::Label::textColourId, activeInLayout ? valueColour : dimmedColour);
        appliedDelayValueLabels[index].setColour(juce::Label::textColourId,
                                                 activeInLayout ? valueColour : dimmedColour);
        inputLevelValueLabels[index].setColour(juce::Label::textColourId, activeInLayout ? valueColour : dimmedColour);
        outputLevelValueLabels[index].setColour(juce::Label::textColourId, activeInLayout ? valueColour : dimmedColour);
        confidenceValueLabels[index].setColour(juce::Label::textColourId, activeInLayout ? valueColour : dimmedColour);
        channelGainLabels[index].setColour(juce::Label::textColourId, activeInLayout ? mutedColour : dimmedColour);

        channelAlignmentButtons[index].setToggleState(storedAlignmentEnabled, juce::dontSendNotification);
        channelAlignmentButtons[index].setEnabled(activeInLayout);
        channelGainSliders[index].setEnabled(activeInLayout);

        if(! activeInLayout) {
            channelRoleLabels[index].setText(tr("Unavailable"), juce::dontSendNotification);
            lagValueLabels[index].setText(tr("Not in current layout"), juce::dontSendNotification);
            targetDelayValueLabels[index].setText(tr("--"), juce::dontSendNotification);
            appliedDelayValueLabels[index].setText(tr("--"), juce::dontSendNotification);
            inputLevelValueLabels[index].setText(tr("--"), juce::dontSendNotification);
            outputLevelValueLabels[index].setText(tr("--"), juce::dontSendNotification);
            confidenceValueLabels[index].setText(tr("--"), juce::dontSendNotification);
            polarityValueLabels[index].setText(tr("--"), juce::dontSendNotification);
            polarityValueLabels[index].setColour(juce::Label::textColourId, dimmedColour);
            channelCorrelationValueLabels[index].setText("--", juce::dontSendNotification);
            channelCorrelationValueLabels[index].setColour(juce::Label::textColourId, dimmedColour);
            polarityInvertButtons[index].setEnabled(false);
            inputLevelProgress[index] = 0.0;
            outputLevelProgress[index] = 0.0;
            confidenceProgress[index] = 0.0;
            inputClipIndicators[index] = false;
            outputClipIndicators[index] = false;
            inputClipHoldFrames[index] = 0;
            outputClipHoldFrames[index] = 0;
            channelCorrelationAvailable[index] = false;
            targetChannelCorrelations[index] = 0.0f;
            smoothedChannelCorrelations[index] = 0.0f;
            channelCorrelationColours[index] = mutedColour;
            continue;
        }

        const auto& channelState = state.channels[index];
        const auto lag = channelState.trackedLagSamples.load(std::memory_order_relaxed);
        const auto confidence = channelState.confidence.load(std::memory_order_relaxed);
        const auto rms = channelState.inputRms.load(std::memory_order_relaxed);
        const auto outputRms = channelState.outputRms.load(std::memory_order_relaxed);
        const auto inputClipped = channelState.inputClipped.load(std::memory_order_relaxed);
        const auto outputClipped = channelState.outputClipped.load(std::memory_order_relaxed);
        const auto targetDelay = channelState.targetDelaySamples.load(std::memory_order_relaxed);
        const auto appliedDelay = channelState.appliedDelaySamples.load(std::memory_order_relaxed);
        const auto channelPostCorrelation = channelState.postCorrelation.load(std::memory_order_relaxed);
        const auto signalPresent = channelState.signalPresent.load(std::memory_order_relaxed);
        const auto estimateAccepted = channelState.estimateAccepted.load(std::memory_order_relaxed);
        const auto channelPostCorrelationAvailable =
            channelState.postCorrelationAvailable.load(std::memory_order_relaxed);
        const auto polarityInvertEnabled = channelState.polarityInvertEnabled.load(std::memory_order_relaxed);
        const auto potentialPolarityInversion = channelState.potentialPolarityInversion.load(std::memory_order_relaxed);
        const auto meterInputTarget = levelToMeterProgress(rms);
        const auto meterOutputTarget = levelToMeterProgress(outputRms);
        const auto meterConfidenceTarget = juce::jlimit(0.0, 1.0, static_cast<double>(confidence));
        if(inputClipped) {
            inputClipHoldFrames[index] = 18;
        } else {
            inputClipHoldFrames[index] = std::max(0, inputClipHoldFrames[index] - 1);
        }
        if(outputClipped) {
            outputClipHoldFrames[index] = 18;
        } else {
            outputClipHoldFrames[index] = std::max(0, outputClipHoldFrames[index] - 1);
        }
        inputClipIndicators[index] = inputClipHoldFrames[index] > 0;
        outputClipIndicators[index] = outputClipHoldFrames[index] > 0;

        if(! isReferenceChannel && effectiveAlignmentEnabled) {
            ++measuredChannelCount;
            anySignal = anySignal || signalPresent;
            anyAcceptedEstimate = anyAcceptedEstimate || estimateAccepted;
        }

        if(isReferenceChannel) {
            channelRoleLabels[index].setText(tr("Reference path"), juce::dontSendNotification);
            channelRoleLabels[index].setColour(juce::Label::textColourId, focusColour);
        } else if(effectiveAlignmentEnabled) {
            channelRoleLabels[index].setText(tr("Measured path"), juce::dontSendNotification);
            channelRoleLabels[index].setColour(juce::Label::textColourId, mutedColour);
        } else {
            channelRoleLabels[index].setText(tr("Excluded path"), juce::dontSendNotification);
            channelRoleLabels[index].setColour(juce::Label::textColourId, warningColour);
        }

        if(isReferenceChannel) {
            lagValueLabels[index].setText(tr("Anchor lane"), juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, focusColour);
        } else if(! effectiveAlignmentEnabled) {
            lagValueLabels[index].setText(tr("Alignment excluded"), juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, warningColour);
        } else if(! analysisPrimed) {
            lagValueLabels[index].setText(tr("Filling analysis window"), juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, focusColour);
        } else if(! signalPresent) {
            lagValueLabels[index].setText(tr("Signal below threshold"), juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, errorColour);
        } else if(! estimateAccepted) {
            lagValueLabels[index].setText(tr("Lag estimate is ambiguous"), juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, warningColour);
        } else if(lag >= 0.0f) {
            lagValueLabels[index].setText(tr("Late") + " " + formatCompactMilliseconds(lag, sampleRate),
                                          juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, warningColour);
        } else {
            lagValueLabels[index].setText(tr("Early") + " " + formatCompactMilliseconds(std::abs(lag), sampleRate),
                                          juce::dontSendNotification);
            lagValueLabels[index].setColour(juce::Label::textColourId, focusColour);
        }

        inputLevelProgress[index] = smoothVisualProgress(inputLevelProgress[index], meterInputTarget, 0.55, 0.045);
        outputLevelProgress[index] = smoothVisualProgress(outputLevelProgress[index], meterOutputTarget, 0.55, 0.045);
        confidenceProgress[index] =
            effectiveAlignmentEnabled
                ? smoothVisualProgress(confidenceProgress[index], meterConfidenceTarget, 0.12, 0.06)
                : 0.0;

        targetDelayValueLabels[index].setText(
            effectiveAlignmentEnabled ? formatCompactMilliseconds(targetDelay, sampleRate) : tr("--"),
            juce::dontSendNotification);
        appliedDelayValueLabels[index].setText(
            effectiveAlignmentEnabled ? formatCompactMilliseconds(appliedDelay, sampleRate) : tr("--"),
            juce::dontSendNotification);
        inputLevelValueLabels[index].setText(formatCompactMeterValue(inputLevelProgress[index]),
                                             juce::dontSendNotification);
        outputLevelValueLabels[index].setText(formatCompactMeterValue(outputLevelProgress[index]),
                                              juce::dontSendNotification);
        inputLevelValueLabels[index].setColour(
            juce::Label::textColourId,
            inputClipIndicators[index] ? meterRedColour() : (activeInLayout ? valueColour : dimmedColour));
        outputLevelValueLabels[index].setColour(
            juce::Label::textColourId,
            outputClipIndicators[index] ? meterRedColour() : (activeInLayout ? valueColour : dimmedColour));
        confidenceValueLabels[index].setText(
            effectiveAlignmentEnabled ? juce::String(static_cast<float>(confidenceProgress[index] * 100.0), 0) + "%"
                                      : tr("--"),
            juce::dontSendNotification);

        juce::String polarityText;
        auto polarityColour = valueColour;
        if(isReferenceChannel) {
            if(polarityInvertEnabled) {
                polarityText = tr("Reference φ");
                polarityColour = focusColour;
                ++manualInvertCount;
            } else {
                polarityText = tr("Reference");
                polarityColour = mutedColour;
            }
        } else if(! effectiveAlignmentEnabled) {
            if(polarityInvertEnabled) {
                polarityText = tr("Manual φ");
                polarityColour = focusColour;
                ++manualInvertCount;
            } else {
                polarityText = tr("Excluded");
                polarityColour = mutedColour;
            }
        } else if(! analysisPrimed) {
            polarityText = tr("Waiting");
            polarityColour = focusColour;
        } else if(! signalPresent) {
            polarityText = tr("Need level");
            polarityColour = errorColour;
        } else if(! estimateAccepted) {
            polarityText = tr("Need lock");
            polarityColour = warningColour;
        } else if(potentialPolarityInversion && polarityInvertEnabled) {
            polarityText = tr("Inverse fixed");
            polarityColour = goodColour;
            ++inverseCorrectedCount;
        } else if(potentialPolarityInversion) {
            polarityText = tr("Inverse?");
            polarityColour = warningColour;
            ++inverseWarningCount;
        } else if(polarityInvertEnabled) {
            polarityText = tr("Manual φ");
            polarityColour = focusColour;
            ++manualInvertCount;
        } else {
            polarityText = tr("Normal");
            polarityColour = goodColour;
        }

        polarityValueLabels[index].setText(polarityText, juce::dontSendNotification);
        polarityValueLabels[index].setColour(juce::Label::textColourId, polarityColour);

        channelCorrelationAvailable[index] =
            ! isReferenceChannel && effectiveAlignmentEnabled && channelPostCorrelationAvailable;
        targetChannelCorrelations[index] =
            ! isReferenceChannel && effectiveAlignmentEnabled ? channelPostCorrelation : 0.0f;
        if(! channelCorrelationSmoothingInitialized[index]) {
            smoothedChannelCorrelations[index] = targetChannelCorrelations[index];
            channelCorrelationSmoothingInitialized[index] = true;
        } else {
            constexpr auto smoothingAmount = 0.24f;
            smoothedChannelCorrelations[index] +=
                smoothingAmount * (targetChannelCorrelations[index] - smoothedChannelCorrelations[index]);
        }
        channelCorrelationColours[index] =
            getCorrelationColour(targetChannelCorrelations[index], channelCorrelationAvailable[index]);
        channelCorrelationValueLabels[index].setText(
            isReferenceChannel ? tr("Ref")
                               : (channelCorrelationAvailable[index] ? juce::String(channelPostCorrelation, 2) : "--"),
            juce::dontSendNotification);
        channelCorrelationValueLabels[index].setColour(
            juce::Label::textColourId, isReferenceChannel ? mutedColour : channelCorrelationColours[index]);
        polarityInvertButtons[index].setEnabled(true);

        if(channelCorrelationAvailable[index]
           && (! weakestMeasuredCorrelationAvailable || channelPostCorrelation < weakestMeasuredCorrelation)) {
            weakestMeasuredCorrelation = channelPostCorrelation;
            weakestMeasuredCorrelationAvailable = true;
            weakestMeasuredChannel = channel;
        }
    }

    if(measuredChannelCount <= 0) {
        polarityStateText = inputChannelCount > 1 ? tr("No measured paths armed") : tr("Need measured path");
        polarityStateColour = errorColour;
        correlationEstimateAvailable = false;
    } else if(! analysisPrimed) {
        polarityStateText = tr("Waiting for history");
        polarityStateColour = focusColour;
    } else if(inverseWarningCount > 0) {
        polarityStateText = tr("Potential inverse on") + " " + juce::String(inverseWarningCount) + " "
                            + (inverseWarningCount == 1 ? tr("path") : tr("paths"));
        polarityStateColour = warningColour;
    } else if(inverseCorrectedCount > 0) {
        polarityStateText = tr("Inverse corrected on") + " " + juce::String(inverseCorrectedCount) + " "
                            + (inverseCorrectedCount == 1 ? tr("path") : tr("paths"));
        polarityStateColour = goodColour;
    } else if(manualInvertCount > 0) {
        polarityStateText = tr("Manual invert on") + " " + juce::String(manualInvertCount) + " "
                            + (manualInvertCount == 1 ? tr("path") : tr("paths"));
        polarityStateColour = focusColour;
    } else if(! anySignal) {
        polarityStateText = tr("No measured signal");
        polarityStateColour = errorColour;
    } else if(! anyAcceptedEstimate) {
        polarityStateText = tr("Waiting for stable lag");
        polarityStateColour = warningColour;
    } else {
        polarityStateText = tr("No inverse warnings");
        polarityStateColour = goodColour;
    }

    correlationText = correlationEstimateAvailable ? juce::String(postCorrelation, 2) : "--";
    if(weakestMeasuredCorrelationAvailable && weakestMeasuredChannel >= 0) {
        auto weakestLabel = processorRef.getChannelDisplayName(weakestMeasuredChannel).trim();
        if(weakestLabel.isEmpty()) {
            weakestLabel = tr("Channel") + " " + juce::String(weakestMeasuredChannel + 1);
        }

        weakestPathText = juce::String(weakestMeasuredCorrelation, 2);
        weakestPathDetailText = weakestLabel;
    }

    if(! compensationEnabled) {
        statusLabel.setText(tr("Bypassed"), juce::dontSendNotification);
        statusColour = bypassedTextColour();
        statusBackgroundColour = bypassedBackgroundColour();
        statusBorderColour = buttonBorderColour();
    } else if(measuredChannelCount <= 0) {
        statusLabel.setText(tr("Need path"), juce::dontSendNotification);
        statusColour = errorTextColour();
        statusBackgroundColour = errorBackgroundColour();
        statusBorderColour = errorBorderColour();
    } else if(! analysisPrimed) {
        statusLabel.setText(tr("Listening"), juce::dontSendNotification);
        statusColour = listeningTextColour();
        statusBackgroundColour = listeningBackgroundColour();
        statusBorderColour = accentTealColour();
    } else if(! anySignal) {
        statusLabel.setText(tr("Need signal"), juce::dontSendNotification);
        statusColour = errorTextColour();
        statusBackgroundColour = errorBackgroundColour();
        statusBorderColour = errorBorderColour();
    } else if(! anyAcceptedEstimate) {
        statusLabel.setText(tr("Ambiguous"), juce::dontSendNotification);
        statusColour = warningTextColour();
        statusBackgroundColour = warningBackgroundColour();
        statusBorderColour = warningBorderColour();
    } else if(alignmentError <= 0.5f) {
        statusLabel.setText(tr("Locked"), juce::dontSendNotification);
        statusColour = lockedTextColour();
        statusBackgroundColour = lockedBackgroundColour();
        statusBorderColour = lockedBorderColour();
    } else {
        statusLabel.setText(tr("Adjusting"), juce::dontSendNotification);
        statusColour = listeningTextColour();
        statusBackgroundColour = listeningBackgroundColour();
        statusBorderColour = accentTealColour();
    }

    const auto phaseAssistReadoutAvailable = compensationEnabled && measuredChannelCount > 0
                                             && phaseAssistModeIndex != 0 && anySignal && anyAcceptedEstimate;
    const auto adaptiveFirReadoutAvailable = compensationEnabled && measuredChannelCount > 0 && adaptiveFirEnabled
                                             && anySignal
                                             && (adaptiveFirGateOpen || adaptiveFirActive || adaptiveFirLearning);
    if(! analysisVisualsInitialized) {
        smoothedPhaseAssistBeforeCorrelation = phaseAssistReadoutAvailable ? phaseAssistAverageBeforeCorrelation : 0.0f;
        smoothedPhaseAssistAfterCorrelation = phaseAssistReadoutAvailable ? phaseAssistAverageAfterCorrelation : 0.0f;
        smoothedAdaptiveFirBeforeCorrelation = adaptiveFirReadoutAvailable ? adaptiveFirBeforeCorrelation : 0.0f;
        smoothedAdaptiveFirAfterCorrelation = adaptiveFirReadoutAvailable ? adaptiveFirAfterCorrelation : 0.0f;
        smoothedAdaptiveFirLearningProgress = adaptiveFirReadoutAvailable ? adaptiveFirLearningProgress : 0.0;
        smoothedAdaptiveFirSettledProgress = adaptiveFirReadoutAvailable ? adaptiveFirSettledProgress : 0.0;
        analysisVisualsInitialized = true;
    } else {
        constexpr auto comparisonSmoothing = 0.18f;
        constexpr auto telemetrySmoothing = 0.10;
        if(phaseAssistReadoutAvailable) {
            smoothedPhaseAssistBeforeCorrelation +=
                comparisonSmoothing * (phaseAssistAverageBeforeCorrelation - smoothedPhaseAssistBeforeCorrelation);
            smoothedPhaseAssistAfterCorrelation +=
                comparisonSmoothing * (phaseAssistAverageAfterCorrelation - smoothedPhaseAssistAfterCorrelation);
        }
        if(adaptiveFirReadoutAvailable) {
            smoothedAdaptiveFirBeforeCorrelation +=
                comparisonSmoothing * (adaptiveFirBeforeCorrelation - smoothedAdaptiveFirBeforeCorrelation);
            smoothedAdaptiveFirAfterCorrelation +=
                comparisonSmoothing * (adaptiveFirAfterCorrelation - smoothedAdaptiveFirAfterCorrelation);
            smoothedAdaptiveFirLearningProgress +=
                telemetrySmoothing * (adaptiveFirLearningProgress - smoothedAdaptiveFirLearningProgress);
            smoothedAdaptiveFirSettledProgress +=
                telemetrySmoothing * (adaptiveFirSettledProgress - smoothedAdaptiveFirSettledProgress);
        }
    }
    phaseAssistComparisonAvailable = phaseAssistReadoutAvailable;
    adaptiveFirComparisonAvailable = adaptiveFirReadoutAvailable;
    displayedPhaseAssistBeforeCorrelation = phaseAssistReadoutAvailable ? phaseAssistAverageBeforeCorrelation : 0.0f;
    displayedPhaseAssistAfterCorrelation = phaseAssistReadoutAvailable ? phaseAssistAverageAfterCorrelation : 0.0f;
    displayedAdaptiveFirBeforeCorrelation = adaptiveFirReadoutAvailable ? adaptiveFirBeforeCorrelation : 0.0f;
    displayedAdaptiveFirAfterCorrelation = adaptiveFirReadoutAvailable ? adaptiveFirAfterCorrelation : 0.0f;
    displayedAdaptiveFirSummary = {};
    displayedPhaseAssistSummary = {};
    analysisTextThrottleCounter = 0;

    statusLabel.setColour(juce::Label::textColourId, statusColour);
    addedDelayValueLabel.setText(formatTimeReadout(maximumAppliedDelay, sampleRate, framesPerSecond, 2),
                                 juce::dontSendNotification);
    outputSkewValueLabel.setText(formatTimeReadout(alignmentError, sampleRate, framesPerSecond, 2),
                                 juce::dontSendNotification);
    analysisStateValueLabel.setText({}, juce::dontSendNotification);
    sampleRateValueLabel.setText({}, juce::dontSendNotification);
    polarityStateValueLabel.setText(polarityStateText, juce::dontSendNotification);
    polarityStateValueLabel.setColour(juce::Label::textColourId, polarityStateColour);
    weakestPathValueLabel.setText(weakestPathText, juce::dontSendNotification);
    weakestPathDetailLabel.setText(weakestPathDetailText, juce::dontSendNotification);
    correlationValueLabel.setText(correlationText, juce::dontSendNotification);
    correlationValueLabel.setColour(juce::Label::textColourId,
                                    correlationEstimateAvailable ? correlationMeterColour : accentNeutralColour());
    analysisSection.maxRangeValueLabel.setText(
        formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0), juce::dontSendNotification);

    repaint();
}

} // namespace didi_compensate
