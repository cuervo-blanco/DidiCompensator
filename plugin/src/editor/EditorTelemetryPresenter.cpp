#include "DidiCompensate/editor/EditorTelemetryPresenter.h"

#include "DidiCompensate/editor/EditorTheme.h"

#include <algorithm>
#include <cmath>

namespace didi_compensate::editor {
using namespace plugin_editor;

juce::String EditorTelemetryPresenter::formatSamplesAndMilliseconds(float samples, float sampleRate, int decimals) const
{
    const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
    return juce::String(samples, decimals) + " smp | " + juce::String(milliseconds, 2) + " ms";
}

juce::String EditorTelemetryPresenter::formatTimeReadout(float samples,
                                                         float sampleRate,
                                                         double framesPerSecond,
                                                         int timeDisplayModeIndex,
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

juce::String EditorTelemetryPresenter::formatMeterLevel(double meterProgress) const
{
    if(meterProgress <= 0.001) {
        return "-inf dBFS";
    }

    const auto decibels = juce::jmap(juce::jlimit(0.0, 1.0, meterProgress), 0.0, 1.0, meterFloorDb, 0.0);
    return juce::String(decibels, 1) + " dBFS";
}

double EditorTelemetryPresenter::levelToMeterProgress(float rms) const noexcept
{
    const auto safeRms = std::max(rms, 1.0e-6f);
    const auto decibels =
        juce::jmax(static_cast<double>(meterFloorDb), 20.0 * std::log10(static_cast<double>(safeRms)));
    return juce::jmap(decibels, meterFloorDb, 0.0, 0.0, 1.0);
}

double EditorTelemetryPresenter::smoothVisualProgress(double currentValue,
                                                      double targetValue,
                                                      double riseSmoothing,
                                                      double fallSmoothing) const noexcept
{
    const auto smoothing = targetValue >= currentValue ? riseSmoothing : fallSmoothing;
    const auto nextValue = currentValue + (smoothing * (targetValue - currentValue));

    if(std::abs(targetValue - nextValue) < 0.001) {
        return targetValue;
    }

    return juce::jlimit(0.0, 1.0, nextValue);
}

TelemetryPresentation EditorTelemetryPresenter::build(const AudioPluginAudioProcessor& processor,
                                                      double framesPerSecond,
                                                      int timeDisplayModeIndex)
{
    TelemetryPresentation result;
    const auto& state = processor.getUiState();
    const auto tr = [](const char* text) { return juce::translate(text); };
    const auto formatCompactMilliseconds = [](float samples, float sampleRate, int decimals = 2) {
        const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
        return juce::String(milliseconds, decimals) + " ms";
    };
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
    const auto adaptiveFirLearningProgressTarget = state.adaptiveFirLearningProgress.load(std::memory_order_relaxed);
    const auto adaptiveFirSettledProgressTarget = state.adaptiveFirSettledProgress.load(std::memory_order_relaxed);
    const auto adaptiveFirBeforeCorrelation = state.adaptiveFirBeforeCorrelation.load(std::memory_order_relaxed);
    const auto adaptiveFirAfterCorrelation = state.adaptiveFirAfterCorrelation.load(std::memory_order_relaxed);
    const auto titleColour = textPrimaryColour();
    const auto valueColour = textSecondaryColour();
    const auto mutedColour = accentNeutralColour();
    const auto dimmedColour = textMutedColour();
    const auto goodColour = accentGreenColour();
    const auto focusColour = listeningTextColour();
    const auto warningColour = accentAmberColour();
    const auto errorColour = accentRedColour();

    result.confidenceFloorColour = getConfidenceFloorColour(minimumConfidence);

    juce::String polarityStateText {tr("Waiting for estimate")};
    auto polarityStateColour = textSecondaryColour();
    auto correlationText = juce::String("--");
    auto weakestPathText = juce::String("--");
    auto weakestPathDetailText = juce::String("--");
    auto statusText = juce::String(tr("Waiting"));
    auto statusColour = textSecondaryColour();

    for(int channel = 0; channel < AudioPluginAudioProcessor::maximumSupportedChannelCount; ++channel) {
        const auto activeInLayout = channel < inputChannelCount;
        const auto storedAlignmentEnabled = processor.isChannelAlignmentEnabled(channel);
        result.referenceChannelSelectable[static_cast<size_t>(channel)] =
            activeInLayout && (storedAlignmentEnabled || channel == referenceChannel);
    }

    auto correlationEstimateAvailable = postCorrelationAvailable;
    const auto correlationMeterColour = getCorrelationColour(postCorrelation, correlationEstimateAvailable);
    const auto targetCorrelationDisplay = correlationEstimateAvailable ? postCorrelation : 0.0f;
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

    for(int channel = 0; channel < AudioPluginAudioProcessor::maximumSupportedChannelCount; ++channel) {
        const auto index = static_cast<size_t>(channel);
        const auto activeInLayout = channel < inputChannelCount;
        const auto storedAlignmentEnabled = processor.isChannelAlignmentEnabled(channel);
        const auto effectiveAlignmentEnabled = activeInLayout && storedAlignmentEnabled;
        const auto isReferenceChannel = channel == referenceChannel;
        auto& rowState = result.channelRows[index];

        rowState.titleText = processor.getChannelDisplayName(channel);
        rowState.titleColour = activeInLayout ? titleColour : mutedColour;
        rowState.numberColour = activeInLayout ? titleColour : dimmedColour;
        rowState.roleColour = activeInLayout ? mutedColour : dimmedColour;
        rowState.lagColour = activeInLayout ? valueColour : dimmedColour;
        rowState.targetDelayColour = activeInLayout ? valueColour : dimmedColour;
        rowState.appliedDelayColour = activeInLayout ? valueColour : dimmedColour;
        rowState.inputLevelColour = activeInLayout ? valueColour : dimmedColour;
        rowState.outputLevelColour = activeInLayout ? valueColour : dimmedColour;
        rowState.confidenceColour = activeInLayout ? valueColour : dimmedColour;
        rowState.polarityColour = activeInLayout ? valueColour : dimmedColour;
        rowState.correlationTextColour = dimmedColour;
        rowState.correlationMeterColour = mutedColour;
        rowState.alignmentEnabled = storedAlignmentEnabled;
        rowState.alignmentButtonEnabled = activeInLayout;
        rowState.gainEnabled = activeInLayout;
        rowState.polarityButtonEnabled = false;

        if(! activeInLayout) {
            rowState.roleText = tr("Unavailable");
            rowState.lagText = tr("Not in current layout");
            rowState.targetDelayText = tr("--");
            rowState.appliedDelayText = tr("--");
            rowState.inputLevelText = tr("--");
            rowState.outputLevelText = tr("--");
            rowState.confidenceText = tr("--");
            rowState.polarityText = tr("--");
            rowState.correlationText = "--";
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
            rowState.roleText = tr("Reference path");
            rowState.roleColour = focusColour;
        } else if(effectiveAlignmentEnabled) {
            rowState.roleText = tr("Measured path");
            rowState.roleColour = mutedColour;
        } else {
            rowState.roleText = tr("Excluded path");
            rowState.roleColour = warningColour;
        }

        if(isReferenceChannel) {
            rowState.lagText = tr("Anchor lane");
            rowState.lagColour = focusColour;
        } else if(! effectiveAlignmentEnabled) {
            rowState.lagText = tr("Alignment excluded");
            rowState.lagColour = warningColour;
        } else if(! analysisPrimed) {
            rowState.lagText = tr("Filling analysis window");
            rowState.lagColour = focusColour;
        } else if(! signalPresent) {
            rowState.lagText = tr("Signal below threshold");
            rowState.lagColour = errorColour;
        } else if(! estimateAccepted) {
            rowState.lagText = tr("Lag estimate is ambiguous");
            rowState.lagColour = warningColour;
        } else if(lag >= 0.0f) {
            rowState.lagText = tr("Late") + " " + formatCompactMilliseconds(lag, sampleRate);
            rowState.lagColour = warningColour;
        } else {
            rowState.lagText = tr("Early") + " " + formatCompactMilliseconds(std::abs(lag), sampleRate);
            rowState.lagColour = focusColour;
        }

        inputLevelProgress[index] = smoothVisualProgress(inputLevelProgress[index], meterInputTarget, 0.55, 0.045);
        outputLevelProgress[index] = smoothVisualProgress(outputLevelProgress[index], meterOutputTarget, 0.55, 0.045);
        confidenceProgress[index] =
            effectiveAlignmentEnabled
                ? smoothVisualProgress(confidenceProgress[index], meterConfidenceTarget, 0.12, 0.06)
                : 0.0;

        rowState.targetDelayText =
            effectiveAlignmentEnabled ? formatCompactMilliseconds(targetDelay, sampleRate) : tr("--");
        rowState.appliedDelayText =
            effectiveAlignmentEnabled ? formatCompactMilliseconds(appliedDelay, sampleRate) : tr("--");
        rowState.inputLevelText = formatMeterLevel(inputLevelProgress[index]);
        rowState.outputLevelText = formatMeterLevel(outputLevelProgress[index]);
        rowState.confidenceText = effectiveAlignmentEnabled
                                      ? juce::String(static_cast<float>(confidenceProgress[index] * 100.0), 0) + "%"
                                      : tr("--");
        rowState.inputLevelColour =
            inputClipIndicators[index] ? meterRedColour() : (activeInLayout ? valueColour : dimmedColour);
        rowState.outputLevelColour =
            outputClipIndicators[index] ? meterRedColour() : (activeInLayout ? valueColour : dimmedColour);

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

        rowState.polarityText = polarityText;
        rowState.polarityColour = polarityColour;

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
        rowState.correlationText =
            isReferenceChannel ? tr("Ref")
                               : (channelCorrelationAvailable[index] ? juce::String(channelPostCorrelation, 2) : "--");
        rowState.correlationTextColour = isReferenceChannel ? mutedColour : channelCorrelationColours[index];
        rowState.correlationMeterColour = channelCorrelationColours[index];
        rowState.correlationAvailable = channelCorrelationAvailable[index];
        rowState.correlationDisplayValue = smoothedChannelCorrelations[index];
        rowState.inputLevelProgress = inputLevelProgress[index];
        rowState.outputLevelProgress = outputLevelProgress[index];
        rowState.confidenceProgress = confidenceProgress[index];
        rowState.inputClip = inputClipIndicators[index];
        rowState.outputClip = outputClipIndicators[index];
        rowState.polarityButtonEnabled = true;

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
        auto weakestLabel = processor.getChannelDisplayName(weakestMeasuredChannel).trim();
        if(weakestLabel.isEmpty()) {
            weakestLabel = tr("Channel") + " " + juce::String(weakestMeasuredChannel + 1);
        }

        weakestPathText = juce::String(weakestMeasuredCorrelation, 2);
        weakestPathDetailText = weakestLabel;
    }

    if(! compensationEnabled) {
        statusColour = bypassedTextColour();
        statusText = tr("Bypassed");
    } else if(measuredChannelCount <= 0) {
        statusColour = errorTextColour();
        statusText = tr("Need path");
    } else if(! analysisPrimed) {
        statusColour = listeningTextColour();
        statusText = tr("Listening");
    } else if(! anySignal) {
        statusColour = errorTextColour();
        statusText = tr("Need signal");
    } else if(! anyAcceptedEstimate) {
        statusColour = warningTextColour();
        statusText = tr("Ambiguous");
    } else if(alignmentError <= 0.5f) {
        statusColour = lockedTextColour();
        statusText = tr("Locked");
    } else {
        statusColour = listeningTextColour();
        statusText = tr("Adjusting");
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
        smoothedAdaptiveFirLearningProgress = adaptiveFirReadoutAvailable ? adaptiveFirLearningProgressTarget : 0.0;
        smoothedAdaptiveFirSettledProgress = adaptiveFirReadoutAvailable ? adaptiveFirSettledProgressTarget : 0.0;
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
                telemetrySmoothing * (adaptiveFirLearningProgressTarget - smoothedAdaptiveFirLearningProgress);
            smoothedAdaptiveFirSettledProgress +=
                telemetrySmoothing * (adaptiveFirSettledProgressTarget - smoothedAdaptiveFirSettledProgress);
        }
    }

    result.maxRangeText = formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0);
    result.overview.statusText = statusText;
    result.overview.statusColour = statusColour;
    result.overview.addedDelayText =
        formatTimeReadout(maximumAppliedDelay, sampleRate, framesPerSecond, timeDisplayModeIndex, 2);
    result.overview.outputSkewText =
        formatTimeReadout(alignmentError, sampleRate, framesPerSecond, timeDisplayModeIndex, 2);
    result.overview.polaritySummaryText = polarityStateText;
    result.overview.polaritySummaryColour = polarityStateColour;
    result.overview.weakestPathValueText = weakestPathText;
    result.overview.weakestPathDetailText = weakestPathDetailText;
    result.overview.correlationValueText = correlationText;
    result.overview.correlationValueColour =
        correlationEstimateAvailable ? correlationMeterColour : accentNeutralColour();
    result.overview.correlationAvailable = correlationEstimateAvailable;
    result.overview.smoothedCorrelationDisplay = smoothedCorrelationDisplay;
    result.overview.phaseAssist.available = phaseAssistReadoutAvailable;
    result.overview.phaseAssist.smoothedBefore = smoothedPhaseAssistBeforeCorrelation;
    result.overview.phaseAssist.smoothedAfter = smoothedPhaseAssistAfterCorrelation;
    result.overview.phaseAssist.displayedBefore =
        phaseAssistReadoutAvailable ? phaseAssistAverageBeforeCorrelation : 0.0f;
    result.overview.phaseAssist.displayedAfter =
        phaseAssistReadoutAvailable ? phaseAssistAverageAfterCorrelation : 0.0f;
    result.overview.phaseAssist.accentColour = accentGreenColour();
    result.overview.adaptiveFir.available = adaptiveFirReadoutAvailable;
    result.overview.adaptiveFir.smoothedBefore = smoothedAdaptiveFirBeforeCorrelation;
    result.overview.adaptiveFir.smoothedAfter = smoothedAdaptiveFirAfterCorrelation;
    result.overview.adaptiveFir.displayedBefore = adaptiveFirReadoutAvailable ? adaptiveFirBeforeCorrelation : 0.0f;
    result.overview.adaptiveFir.displayedAfter = adaptiveFirReadoutAvailable ? adaptiveFirAfterCorrelation : 0.0f;
    result.overview.adaptiveFir.accentColour = accentTealColour();
    result.overview.adaptiveLearning.label = tr("Armed");
    result.overview.adaptiveLearning.valueText =
        adaptiveFirReadoutAvailable ? juce::String(smoothedAdaptiveFirLearningProgress * 100.0, 0) + "%"
                                    : juce::String("--");
    result.overview.adaptiveLearning.progress = adaptiveFirReadoutAvailable ? smoothedAdaptiveFirLearningProgress : 0.0;
    result.overview.adaptiveLearning.accentColour =
        adaptiveFirReadoutAvailable ? accentTealColour() : accentNeutralColour();
    result.overview.adaptiveSettled.label = tr("Settled");
    result.overview.adaptiveSettled.valueText = adaptiveFirReadoutAvailable
                                                    ? juce::String(smoothedAdaptiveFirSettledProgress * 100.0, 0) + "%"
                                                    : juce::String("--");
    result.overview.adaptiveSettled.progress = adaptiveFirReadoutAvailable ? smoothedAdaptiveFirSettledProgress : 0.0;
    result.overview.adaptiveSettled.accentColour =
        adaptiveFirReadoutAvailable ? accentGreenColour() : accentNeutralColour();

    return result;
}
} // namespace didi_compensate::editor
