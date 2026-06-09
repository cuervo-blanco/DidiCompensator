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
        return visibleChannelCount <= 2 ? EditorDimensions {960, 700} : EditorDimensions {1280, 720};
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

    double smoothVisualProgress(double currentValue,
                                double targetValue,
                                double riseSmoothing,
                                double fallSmoothing) noexcept
    {
        const auto smoothing = targetValue >= currentValue ? riseSmoothing : fallSmoothing;
        const auto nextValue = currentValue + (smoothing * (targetValue - currentValue));

        if(std::abs(targetValue - nextValue) < 0.001) {
            return targetValue;
        }

        return juce::jlimit(0.0, 1.0, nextValue);
    }

    juce::String formatChannelName(int channel)
    {
        return juce::translate("Channel") + " " + juce::String(channel + 1);
    }

    juce::String getDefaultHelpText()
    {
        return juce::translate(
            "Hover any control or readout to see what it means. Lower output skew is better, while added delay "
            "shows the latency introduced to align the paths.");
    }

    juce::String translateHelpKey(const juce::String& key)
    {
        if(key == "help.default") {
            return getDefaultHelpText();
        }
        if(key == "help.channel.card") {
            return TRANS("This card shows one input path. The reference path is the timing anchor, and every other "
                         "path is delay-compensated against it.");
        }
        if(key == "help.channel.role") {
            return TRANS("Reference path means this lane is the timing anchor. Measured path means this lane is being "
                         "compensated against the reference.");
        }
        if(key == "help.channel.lag") {
            return TRANS("Measured lag before compensation. If the measured path is late, the plugin delays the "
                         "earlier path to meet it.");
        }
        if(key == "help.channel.targetDelay") {
            return TRANS("The compensation the analyzer currently wants for this path, based on the latest accepted "
                         "lag estimate.");
        }
        if(key == "help.channel.appliedDelay") {
            return TRANS("The delay that is actually being applied right now. This can briefly trail the target while "
                         "the plugin smooths the transition.");
        }
        if(key == "help.channel.input") {
            return TRANS("Input level for this path over the current input block. If the signal stays below the "
                         "threshold, the analyzer will not trust it.");
        }
        if(key == "help.channel.output") {
            return TRANS("Output level for this path after compensation, phase assist, adaptive FIR, and any manual "
                         "polarity inversion.");
        }
        if(key == "help.channel.confidence") {
            return TRANS("How sure the analyzer is that the detected lag is reliable. Higher is better.");
        }
        if(key == "help.channel.outputBar") {
            return TRANS("Output level for this path after all active processing.");
        }
        if(key == "help.channel.delayBar") {
            return TRANS("Applied compensation for this path, shown relative to the current compensation range.");
        }
        if(key == "help.channel.polarity") {
            return TRANS("Polarity status for this path relative to the reference after the analyzer has aligned the "
                         "lag. It warns when the path may be inverted.");
        }
        if(key == "help.channel.correlation") {
            return TRANS("Post-compensation similarity between this path and the reference at zero lag. Closer to +1 "
                         "means they are lining up well.");
        }
        if(key == "help.channel.invert") {
            return TRANS("Manually invert this path's polarity. This is applied after delay compensation so you can "
                         "correct an obviously inverted mic without disturbing the lag estimate.");
        }
        if(key == "help.compensation") {
            return TRANS("Turns delay compensation on or off. When bypassed, the plugin still analyzes but stops "
                         "adding alignment delay.");
        }
        if(key == "help.phaseAssist.status") {
            return TRANS("Phase Assist compares correlation before this stage and after this stage. The grey marker "
                         "is before the all-pass correction, and the colored marker is after it. If the colored "
                         "marker moves to the right, Phase Assist helped.");
        }
        if(key == "help.phaseAssist") {
            return TRANS("Phase Assist is the optional post-delay phase correction stage. Broad uses one gentle "
                         "all-pass section, while Cascade uses a two-band all-pass chain that can follow more complex "
                         "residual phase mismatch. Off leaves the signal untouched after delay alignment.");
        }
        if(key == "help.referenceChannel") {
            return TRANS("Selects which input path acts as the timing anchor. All other paths are delay-compensated "
                         "against this one.");
        }
        if(key == "help.adaptiveFir.mode") {
            return TRANS("Off bypasses the adaptive FIR stage. Auto learns only during stable, high-confidence "
                         "sections and keeps updating the match. Hold stops learning and keeps the current filter "
                         "shape.");
        }
        if(key == "help.analysisWindow") {
            return TRANS("How much audio the analyzer uses at once. Larger windows are more robust and allow larger "
                         "delay corrections, while smaller windows react faster but reduce the range.");
        }
        if(key == "help.adaptiveFir.taps") {
            return TRANS("How long the adaptive FIR is allowed to be. More taps can match more complex mic or room "
                         "coloration, but they also use more CPU and can be easier to overfit.");
        }
        if(key == "help.frameRate") {
            return TRANS("Used to convert added delay into film frames. It does not affect the DSP, only the "
                         "displayed frame readout.");
        }
        if(key == "help.threshold") {
            return TRANS("Minimum input level in dBFS needed before the analyzer trusts the material. Raise it to "
                         "ignore weak noise; lower it if the plugin is refusing soft dialogue.");
        }
        if(key == "help.confidenceFloor") {
            return TRANS("Minimum certainty required before a lag estimate is accepted. Move left to let the delay "
                         "update faster. Move right to hold steadier and reject shaky guesses more often.");
        }
        if(key == "help.adaptiveFir.mix") {
            return TRANS("Wet/dry balance for the adaptive FIR stage. Lower values keep the correction subtle, while "
                         "higher values make the learned match more audible.");
        }
        if(key == "help.adaptiveFir.intensity") {
            return TRANS("Controls how hard the adaptive FIR is allowed to learn. Softer settings learn more gently "
                         "and stay closer to the original mic, while more aggressive settings learn faster and allow "
                         "stronger correction.");
        }
        if(key == "help.range") {
            return TRANS("The largest delay the plugin can correct with the current analysis window. Smaller analysis "
                         "windows reduce this range.");
        }
        if(key == "help.addedDelay") {
            return TRANS("Extra latency currently being added to align the active paths. This is the number to watch "
                         "if you care about monitoring delay or frame offset to picture.");
        }
        if(key == "help.outputSkew") {
            return TRANS("Residual mismatch after processing. Lower is better. If compensation is working well, this "
                         "should settle near zero.");
        }
        if(key == "help.adaptiveFir.status") {
            return TRANS("Adaptive FIR compares correlation before the FIR stage and after it. Armed shows how close "
                         "Auto mode is to having enough stable material to learn, and Settled shows how close the "
                         "filter is to stopping its movement so Hold can safely keep it there.");
        }
        if(key == "help.correlationSummary") {
            return TRANS("Shows the weakest post-compensation correlation across all measured paths. Closer to +1 "
                         "means the worst remaining path is still lining up well with the reference.");
        }
        if(key == "help.overview") {
            return TRANS("This overview summarizes all measured paths together: analyzer state, total added delay, "
                         "residual skew, polarity warnings, and the weakest post-compensation correlation.");
        }

        return juce::translate(key);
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

    void drawComparisonLane(juce::Graphics& g,
                            juce::Rectangle<int> bounds,
                            float beforeValue,
                            float afterValue,
                            bool available,
                            juce::Colour accentColour)
    {
        if(bounds.isEmpty()) {
            return;
        }

        const auto trackBounds = bounds.toFloat();
        const auto centerX = trackBounds.getCentreX();
        const auto beforeX =
            available ? juce::jmap(
                juce::jlimit(-1.0f, 1.0f, beforeValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
                      : centerX;
        const auto afterX =
            available ? juce::jmap(
                juce::jlimit(-1.0f, 1.0f, afterValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
                      : centerX;

        g.setColour(juce::Colour::fromRGB(38, 58, 62));
        fillRoundedRectangleSafe(g, trackBounds, trackBounds.getHeight() * 0.5f);
        g.setColour(juce::Colour::fromRGBA(255, 255, 255, 24));
        drawRoundedRectangleSafe(g, trackBounds.reduced(0.5f), trackBounds.getHeight() * 0.5f, 1.0f);
        g.setColour(juce::Colour::fromRGBA(255, 255, 255, 40));
        g.drawLine(centerX, trackBounds.getY(), centerX, trackBounds.getBottom(), 1.0f);

        if(available) {
            auto fillBounds = trackBounds.reduced(1.0f, 3.0f);
            fillBounds.setLeft(std::min(beforeX, afterX));
            fillBounds.setRight(std::max(beforeX, afterX));

            if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
                g.setColour(accentColour.withAlpha(0.24f));
                fillRoundedRectangleSafe(g, fillBounds, fillBounds.getHeight() * 0.5f);
            }
        }

        constexpr auto beforeRadius = 4.2f;
        constexpr auto afterRadius = 5.3f;
        g.setColour(available ? juce::Colour::fromRGB(168, 181, 186) : juce::Colour::fromRGB(115, 128, 133));
        g.fillEllipse(
            beforeX - beforeRadius, trackBounds.getCentreY() - beforeRadius, beforeRadius * 2.0f, beforeRadius * 2.0f);
        g.setColour(available ? accentColour : juce::Colour::fromRGB(140, 155, 161));
        g.fillEllipse(
            afterX - afterRadius, trackBounds.getCentreY() - afterRadius, afterRadius * 2.0f, afterRadius * 2.0f);
    }

    void drawMetricChip(juce::Graphics& g,
                        juce::Rectangle<int> bounds,
                        const juce::String& label,
                        const juce::String& valueText,
                        double progress,
                        juce::Colour accentColour)
    {
        if(bounds.isEmpty()) {
            return;
        }

        const auto floatBounds = bounds.toFloat();
        if(floatBounds.isEmpty()) {
            return;
        }

        g.setColour(juce::Colour::fromRGB(38, 58, 62));
        fillRoundedRectangleSafe(g, floatBounds, floatBounds.getHeight() * 0.5f);
        g.setColour(juce::Colour::fromRGBA(255, 255, 255, 24));
        drawRoundedRectangleSafe(g, floatBounds.reduced(0.5f), floatBounds.getHeight() * 0.5f, 1.0f);

        auto fillBounds = floatBounds.reduced(1.0f, 1.0f);
        fillBounds.setWidth(fillBounds.getWidth() * static_cast<float>(juce::jlimit(0.0, 1.0, progress)));
        if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
            g.setColour(accentColour.withAlpha(0.28f));
            fillRoundedRectangleSafe(g, fillBounds, fillBounds.getHeight() * 0.5f);
        }

        auto textBounds = bounds.reduced(8, 0);
        auto valueBounds = textBounds.removeFromRight(44);
        g.setColour(juce::Colour::fromRGB(176, 197, 201));
        g.setFont(10.0f);
        g.drawText(label, textBounds, juce::Justification::centredLeft, false);
        g.setColour(juce::Colour::fromRGB(238, 244, 244));
        g.setFont(10.5f);
        g.drawText(valueText, valueBounds, juce::Justification::centredRight, false);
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
    adaptiveFirModeBox.addItem("Off", 1);
    adaptiveFirModeBox.addItem("Auto", 2);
    adaptiveFirModeBox.addItem("Hold", 3);
    addAndMakeVisible(adaptiveFirModeBox);

    analysisWindowLabel.setText("Analysis window", juce::dontSendNotification);
    configureLabel(analysisWindowLabel, 13.0f, true);
    analysisWindowBox.addItem("512 samples", 1);
    analysisWindowBox.addItem("1024 samples", 2);
    analysisWindowBox.addItem("2048 samples", 3);
    analysisWindowBox.addItem("4096 samples", 4);
    addAndMakeVisible(analysisWindowBox);

    adaptiveFirTapsLabel.setText("Adaptive taps", juce::dontSendNotification);
    configureLabel(adaptiveFirTapsLabel, 13.0f, true);
    adaptiveFirTapsBox.addItem("24 taps", 1);
    adaptiveFirTapsBox.addItem("48 taps", 2);
    adaptiveFirTapsBox.addItem("96 taps", 3);
    adaptiveFirTapsBox.addItem("192 taps", 4);
    addAndMakeVisible(adaptiveFirTapsBox);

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
    minimumConfidenceGuideLabel.setText(TRANS("Reacts sooner  <->  Waits longer"), juce::dontSendNotification);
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

    adaptiveFirIntensityLabel.setText("Adaptive strength", juce::dontSendNotification);
    configureLabel(adaptiveFirIntensityLabel, 13.0f, true);
    configureSlider(adaptiveFirIntensitySlider, " %");
    adaptiveFirIntensitySlider.textFromValueFunction = [](double value) {
        return juce::String(value * 100.0, 0) + " %";
    };
    adaptiveFirIntensitySlider.valueFromTextFunction = [](const juce::String& text) {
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

    analysisStateTitleLabel.setText("Phase Assist", juce::dontSendNotification);
    configureLabel(analysisStateTitleLabel, 13.0f, true);
    configureValueLabel(analysisStateValueLabel, 13.5f);

    sampleRateTitleLabel.setText("Adaptive FIR", juce::dontSendNotification);
    configureLabel(sampleRateTitleLabel, 13.0f, true);
    configureValueLabel(sampleRateValueLabel, 13.5f);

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
    addAndMakeVisible(adaptiveFirIntensityLabel);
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
    addAndMakeVisible(adaptiveFirTapsLabel);
    addAndMakeVisible(adaptiveFirTapsBox);
    addAndMakeVisible(framesPerSecondLabel);
    addAndMakeVisible(framesPerSecondBox);
    addAndMakeVisible(analysisThresholdSlider);
    addAndMakeVisible(minimumConfidenceSlider);
    addAndMakeVisible(minimumConfidenceGuideLabel);
    addAndMakeVisible(adaptiveFirMixSlider);
    addAndMakeVisible(adaptiveFirIntensitySlider);

    currentHelpText = getDefaultHelpText();
    helpValueLabel.setText(currentHelpText, juce::dontSendNotification);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelTitleLabels[static_cast<size_t>(channel)].setText(formatChannelName(channel),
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

        registerHelpText(channelTitleLabels[static_cast<size_t>(channel)], "help.channel.card");
        registerHelpText(channelRoleLabels[static_cast<size_t>(channel)], "help.channel.role");
        registerHelpText(lagValueLabels[static_cast<size_t>(channel)], "help.channel.lag");
        registerHelpText(targetDelayValueLabels[static_cast<size_t>(channel)], "help.channel.targetDelay");
        registerHelpText(appliedDelayValueLabels[static_cast<size_t>(channel)], "help.channel.appliedDelay");
        registerHelpText(inputLevelValueLabels[static_cast<size_t>(channel)], "help.channel.input");
        registerHelpText(outputLevelValueLabels[static_cast<size_t>(channel)], "help.channel.output");
        registerHelpText(confidenceValueLabels[static_cast<size_t>(channel)], "help.channel.confidence");
        registerHelpText(*inputLevelBars[static_cast<size_t>(channel)], "help.channel.input");
        registerHelpText(*outputLevelBars[static_cast<size_t>(channel)], "help.channel.outputBar");
        registerHelpText(*confidenceBars[static_cast<size_t>(channel)], "help.channel.confidence");
        registerHelpText(*delayBars[static_cast<size_t>(channel)], "help.channel.delayBar");
        registerHelpText(polarityValueLabels[static_cast<size_t>(channel)], "help.channel.polarity");
        registerHelpText(channelCorrelationValueLabels[static_cast<size_t>(channel)], "help.channel.correlation");
        registerHelpText(polarityInvertButtons[static_cast<size_t>(channel)], "help.channel.invert");
    }

    const auto addSharedHelp = [this](const juce::String& text, auto&... components) {
        (registerHelpText(components, text), ...);
    };

    addSharedHelp("help.compensation", compensationToggle, statusLabel);
    addSharedHelp("help.phaseAssist.status", analysisStateTitleLabel, analysisStateValueLabel);
    addSharedHelp("help.phaseAssist", phaseAssistLabel, phaseAssistBox);
    addSharedHelp("help.referenceChannel", referenceChannelLabel, referenceChannelBox);
    addSharedHelp("help.adaptiveFir.mode", adaptiveFirModeLabel, adaptiveFirModeBox);
    addSharedHelp("help.analysisWindow", analysisWindowLabel, analysisWindowBox);
    addSharedHelp("help.adaptiveFir.taps", adaptiveFirTapsLabel, adaptiveFirTapsBox);
    addSharedHelp("help.frameRate", framesPerSecondLabel, framesPerSecondBox);
    addSharedHelp("help.threshold", analysisThresholdLabel, analysisThresholdSlider);
    addSharedHelp("help.confidenceFloor", minimumConfidenceLabel, minimumConfidenceSlider, minimumConfidenceGuideLabel);
    addSharedHelp("help.adaptiveFir.mix", adaptiveFirMixLabel, adaptiveFirMixSlider);
    addSharedHelp("help.adaptiveFir.intensity", adaptiveFirIntensityLabel, adaptiveFirIntensitySlider);
    addSharedHelp("help.range", maxRangeLabel, maxRangeValueLabel);
    addSharedHelp("help.addedDelay", addedDelayTitleLabel, addedDelayValueLabel);
    addSharedHelp("help.outputSkew", outputSkewTitleLabel, outputSkewValueLabel);
    addSharedHelp("help.adaptiveFir.status", sampleRateTitleLabel, sampleRateValueLabel);
    addSharedHelp("help.correlationSummary", correlationTitleLabel, correlationValueLabel);
    addSharedHelp("help.overview", overviewHeaderLabel);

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

    applyTranslations();
    lastVisibleChannelCount = getVisibleChannelCount();
    const auto editorDimensions = getEditorDimensionsForChannelCount(lastVisibleChannelCount);
    setSize(editorDimensions.width, editorDimensions.height);
    refreshTelemetry();
    updateHelpText();
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() {}

void AudioPluginAudioProcessorEditor::refreshTranslatedStrings()
{
    applyTranslations();
    refreshTelemetry();
    updateHelpText();
    resized();
    repaint();
}

void AudioPluginAudioProcessorEditor::applyTranslations()
{
    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    subtitleLabel.setText(TRANS("GCC-PHAT stereo and quad alignment dashboard"), juce::dontSendNotification);
    controlsHeaderLabel.setText(TRANS("Controls"), juce::dontSendNotification);
    compensationToggle.setButtonText(TRANS("Enable compensation"));
    referenceChannelLabel.setText(TRANS("Reference channel"), juce::dontSendNotification);
    phaseAssistLabel.setText(TRANS("Phase assist"), juce::dontSendNotification);
    adaptiveFirModeLabel.setText(TRANS("Adaptive mode"), juce::dontSendNotification);
    analysisWindowLabel.setText(TRANS("Analysis window"), juce::dontSendNotification);
    adaptiveFirTapsLabel.setText(TRANS("Adaptive taps"), juce::dontSendNotification);
    framesPerSecondLabel.setText(TRANS("Frame rate"), juce::dontSendNotification);
    analysisThresholdLabel.setText(TRANS("Signal threshold"), juce::dontSendNotification);
    minimumConfidenceLabel.setText(TRANS("Confidence floor"), juce::dontSendNotification);
    minimumConfidenceGuideLabel.setText(TRANS("Reacts sooner  <->  Waits longer"), juce::dontSendNotification);
    adaptiveFirMixLabel.setText(TRANS("Adaptive mix"), juce::dontSendNotification);
    adaptiveFirIntensityLabel.setText(TRANS("Adaptive strength"), juce::dontSendNotification);
    maxRangeLabel.setText(TRANS("Compensation range"), juce::dontSendNotification);
    helpHeaderLabel.setText(TRANS("Quick guide"), juce::dontSendNotification);
    overviewHeaderLabel.setText(TRANS("Alignment Overview"), juce::dontSendNotification);
    addedDelayTitleLabel.setText(TRANS("Added delay"), juce::dontSendNotification);
    outputSkewTitleLabel.setText(TRANS("Output skew"), juce::dontSendNotification);
    analysisStateTitleLabel.setText(TRANS("Phase Assist"), juce::dontSendNotification);
    sampleRateTitleLabel.setText(TRANS("Adaptive FIR"), juce::dontSendNotification);
    polarityStateTitleLabel.setText(TRANS("Polarity summary"), juce::dontSendNotification);
    correlationTitleLabel.setText(TRANS("Worst correlation (post)"), juce::dontSendNotification);

    referenceChannelBox.changeItemText(1, formatChannelName(0));
    referenceChannelBox.changeItemText(2, formatChannelName(1));
    referenceChannelBox.changeItemText(3, formatChannelName(2));
    referenceChannelBox.changeItemText(4, formatChannelName(3));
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
        channelTitleLabels[static_cast<size_t>(channel)].setText(formatChannelName(channel),
                                                                 juce::dontSendNotification);
    }

    if(currentHelpText.isEmpty() || currentHelpText == getDefaultHelpText()) {
        currentHelpText = getDefaultHelpText();
        helpValueLabel.setText(currentHelpText, juce::dontSendNotification);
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

    drawComparisonLane(g,
                       phaseAssistComparisonBounds,
                       smoothedPhaseAssistBeforeCorrelation,
                       smoothedPhaseAssistAfterCorrelation,
                       phaseAssistComparisonAvailable,
                       juce::Colour::fromRGB(92, 198, 164));
    drawComparisonLane(g,
                       adaptiveFirComparisonBounds,
                       smoothedAdaptiveFirBeforeCorrelation,
                       smoothedAdaptiveFirAfterCorrelation,
                       adaptiveFirComparisonAvailable,
                       juce::Colour::fromRGB(90, 166, 242));

    if(! adaptiveFirTelemetryBounds.isEmpty()) {
        auto telemetryBounds = adaptiveFirTelemetryBounds;
        constexpr auto gap = 8;
        const auto sectionWidth = std::max(1, (telemetryBounds.getWidth() - gap) / 2);
        auto learningBounds = telemetryBounds.removeFromLeft(sectionWidth);
        telemetryBounds.removeFromLeft(gap);
        auto settledBounds = telemetryBounds;
        const auto adaptiveTelemetryActive = adaptiveFirComparisonAvailable;

        drawMetricChip(g,
                       learningBounds,
                       juce::translate("Armed"),
                       adaptiveTelemetryActive ? juce::String(smoothedAdaptiveFirLearningProgress * 100.0, 0) + "%"
                                               : juce::String("--"),
                       adaptiveTelemetryActive ? smoothedAdaptiveFirLearningProgress : 0.0,
                       adaptiveTelemetryActive ? juce::Colour::fromRGB(90, 166, 242)
                                               : juce::Colour::fromRGB(140, 155, 161));
        drawMetricChip(g,
                       settledBounds,
                       juce::translate("Settled"),
                       adaptiveTelemetryActive ? juce::String(smoothedAdaptiveFirSettledProgress * 100.0, 0) + "%"
                                               : juce::String("--"),
                       adaptiveTelemetryActive ? smoothedAdaptiveFirSettledProgress : 0.0,
                       adaptiveTelemetryActive ? juce::Colour::fromRGB(92, 198, 164)
                                               : juce::Colour::fromRGB(140, 155, 161));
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

    auto bounds = getLocalBounds().reduced(16);
    phaseAssistComparisonBounds = {};
    adaptiveFirComparisonBounds = {};
    adaptiveFirTelemetryBounds = {};

    auto headerArea = bounds.removeFromTop(62);
    headerBounds = headerArea;
    titleLabel.setBounds(headerArea.removeFromTop(30));
    subtitleLabel.setBounds(headerArea.removeFromTop(18));
    statusLabel.setBounds(getWidth() - 182, 20, 144, 28);

    const auto visibleChannelCount = getVisibleChannelCount();
    auto contentBounds = bounds;
    controlsCardBounds = contentBounds.removeFromLeft(286);
    contentBounds.removeFromLeft(12);

    overviewCardBounds = contentBounds.removeFromTop(264);
    contentBounds.removeFromTop(12);

    for(auto& channelBounds : channelCardBounds) {
        channelBounds = {};
    }

    constexpr int channelGap = 12;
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

    auto controlsBounds = controlsCardBounds.reduced(16);
    controlsHeaderLabel.setBounds(controlsBounds.removeFromTop(28));
    controlsBounds.removeFromTop(6);
    compensationToggle.setBounds(controlsBounds.removeFromTop(24));
    controlsBounds.removeFromTop(8);

    const auto splitRow = [](juce::Rectangle<int> row, int leftWidth) {
        leftWidth = juce::jlimit(0, row.getWidth(), leftWidth);
        auto left = row.removeFromLeft(leftWidth);
        row.removeFromLeft(10);
        return std::pair {left, row};
    };

    auto referenceHeaderRow = controlsBounds.removeFromTop(16);
    auto referenceValueRow = controlsBounds.removeFromTop(24);
    auto [referenceHeaderLeft, referenceHeaderRight] =
        splitRow(referenceHeaderRow, (referenceHeaderRow.getWidth() - 10) / 2);
    auto [referenceValueLeft, referenceValueRight] =
        splitRow(referenceValueRow, (referenceValueRow.getWidth() - 10) / 2);
    referenceChannelLabel.setBounds(referenceHeaderLeft);
    framesPerSecondLabel.setBounds(referenceHeaderRight);
    referenceChannelBox.setBounds(referenceValueLeft);
    framesPerSecondBox.setBounds(referenceValueRight);
    controlsBounds.removeFromTop(8);

    auto phaseHeaderRow = controlsBounds.removeFromTop(16);
    auto phaseValueRow = controlsBounds.removeFromTop(24);
    auto [phaseHeaderLeft, phaseHeaderRight] = splitRow(phaseHeaderRow, (phaseHeaderRow.getWidth() - 10) / 2);
    auto [phaseValueLeft, phaseValueRight] = splitRow(phaseValueRow, (phaseValueRow.getWidth() - 10) / 2);
    phaseAssistLabel.setBounds(phaseHeaderLeft);
    adaptiveFirModeLabel.setBounds(phaseHeaderRight);
    phaseAssistBox.setBounds(phaseValueLeft);
    adaptiveFirModeBox.setBounds(phaseValueRight);
    controlsBounds.removeFromTop(8);

    auto windowHeaderRow = controlsBounds.removeFromTop(16);
    auto windowValueRow = controlsBounds.removeFromTop(24);
    auto [windowHeaderLeft, windowHeaderRight] = splitRow(windowHeaderRow, (windowHeaderRow.getWidth() - 10) / 2);
    auto [windowValueLeft, windowValueRight] = splitRow(windowValueRow, (windowValueRow.getWidth() - 10) / 2);
    analysisWindowLabel.setBounds(windowHeaderLeft);
    adaptiveFirTapsLabel.setBounds(windowHeaderRight);
    analysisWindowBox.setBounds(windowValueLeft);
    adaptiveFirTapsBox.setBounds(windowValueRight);
    controlsBounds.removeFromTop(6);

    analysisThresholdLabel.setBounds(controlsBounds.removeFromTop(13));
    analysisThresholdSlider.setBounds(controlsBounds.removeFromTop(26));
    minimumConfidenceLabel.setBounds(controlsBounds.removeFromTop(13));
    minimumConfidenceSlider.setBounds(controlsBounds.removeFromTop(26));
    minimumConfidenceGuideLabel.setBounds(controlsBounds.removeFromTop(13));
    controlsBounds.removeFromTop(4);
    adaptiveFirMixLabel.setBounds(controlsBounds.removeFromTop(13));
    adaptiveFirMixSlider.setBounds(controlsBounds.removeFromTop(26));
    adaptiveFirIntensityLabel.setBounds(controlsBounds.removeFromTop(13));
    adaptiveFirIntensitySlider.setBounds(controlsBounds.removeFromTop(26));
    controlsBounds.removeFromTop(6);
    helpHeaderLabel.setBounds(controlsBounds.removeFromTop(16));
    controlsBounds.removeFromTop(4);
    helpValueLabel.setBounds(controlsBounds);

    auto overviewBounds = overviewCardBounds.reduced(16);
    overviewHeaderLabel.setBounds(overviewBounds.removeFromTop(28));
    overviewBounds.removeFromTop(4);

    auto summaryBounds = overviewBounds.removeFromTop(102);
    auto skewBounds =
        summaryBounds.removeFromLeft(juce::roundToInt(static_cast<float>(summaryBounds.getWidth()) * 0.42f));
    addedDelayTitleLabel.setBounds(skewBounds.removeFromTop(22));
    addedDelayValueLabel.setBounds(skewBounds.removeFromTop(48));
    skewBounds.removeFromTop(6);
    outputSkewTitleLabel.setBounds(skewBounds.removeFromTop(16));
    outputSkewValueLabel.setBounds(skewBounds.removeFromTop(18));

    auto metricsBounds = summaryBounds;
    auto analyzerTile = metricsBounds.removeFromTop(46);
    analysisStateTitleLabel.setBounds(analyzerTile.removeFromTop(18));
    analysisStateValueLabel.setBounds(analyzerTile.removeFromTop(14));
    analyzerTile.removeFromTop(2);
    phaseAssistComparisonBounds = analyzerTile.removeFromTop(10);

    metricsBounds.removeFromTop(6);
    auto adaptiveTile = metricsBounds.removeFromTop(50);
    sampleRateTitleLabel.setBounds(adaptiveTile.removeFromTop(18));
    sampleRateValueLabel.setBounds(adaptiveTile.removeFromTop(14));
    adaptiveTile.removeFromTop(2);
    adaptiveFirComparisonBounds = adaptiveTile.removeFromTop(10);
    adaptiveTile.removeFromTop(2);
    adaptiveFirTelemetryBounds = adaptiveTile;

    overviewBounds.removeFromTop(4);
    auto bottomMetrics = overviewBounds.removeFromTop(38);
    auto leftBottomMetric = bottomMetrics.removeFromLeft(bottomMetrics.getWidth() / 2);
    maxRangeLabel.setBounds(leftBottomMetric.removeFromTop(18));
    maxRangeValueLabel.setBounds(leftBottomMetric);
    polarityStateTitleLabel.setBounds(bottomMetrics.removeFromTop(18));
    polarityStateValueLabel.setBounds(bottomMetrics);

    auto correlationHeaderBounds = overviewBounds.removeFromTop(20);
    correlationValueLabel.setBounds(correlationHeaderBounds.removeFromRight(72));
    correlationHeaderBounds.removeFromRight(10);
    correlationTitleLabel.setBounds(correlationHeaderBounds);
    overviewBounds.removeFromTop(4);
    correlationMeterBounds = overviewBounds.removeFromTop(30);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = {};

        if(channel >= visibleChannelCount || channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto cardBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(14);

        auto headerRow = cardBounds.removeFromTop(20);
        auto invertBounds = headerRow.removeFromRight(24);
        channelTitleLabels[static_cast<size_t>(channel)].setBounds(headerRow.removeFromLeft(102));
        channelRoleLabels[static_cast<size_t>(channel)].setBounds(headerRow);
        polarityInvertButtons[static_cast<size_t>(channel)].setBounds(invertBounds);
        cardBounds.removeFromTop(4);

        lagValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(18));
        cardBounds.removeFromTop(3);

        inputLevelValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(13));
        inputLevelBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(8));
        cardBounds.removeFromTop(1);

        outputLevelValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(13));
        outputLevelBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(8));
        cardBounds.removeFromTop(1);

        confidenceValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(13));
        confidenceBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(8));
        cardBounds.removeFromTop(1);

        polarityValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(14));
        cardBounds.removeFromTop(2);

        channelCorrelationValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(14));
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = cardBounds.removeFromTop(12);
        cardBounds.removeFromTop(2);

        appliedDelayValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(14));
        delayBars[static_cast<size_t>(channel)]->setBounds(cardBounds.removeFromTop(10));
        cardBounds.removeFromTop(2);

        targetDelayValueLabels[static_cast<size_t>(channel)].setBounds(cardBounds.removeFromTop(14));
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
            return translateHelpKey(it->second);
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
        helpText = translateHelpKey("help.default");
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

juce::String AudioPluginAudioProcessorEditor::formatMeterLevel(double meterProgress) const
{
    if(meterProgress <= 0.001) {
        return "-inf dBFS";
    }

    const auto decibels = juce::jmap(juce::jlimit(0.0, 1.0, meterProgress), 0.0, 1.0, -60.0, 0.0);
    return juce::String(decibels, 1) + " dBFS";
}

void AudioPluginAudioProcessorEditor::refreshTelemetry()
{
    const auto& state = processorRef.getUiState();
    const auto tr = [](const char* text) { return juce::translate(text); };
    const auto formatSignedDelta = [](float value) {
        const auto normalizedValue = std::abs(value) < 0.005f ? 0.0f : value;
        return (normalizedValue >= 0.0f ? "+" : "") + juce::String(normalizedValue, 2);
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
    const auto adaptiveFirModeIndex = state.adaptiveFirModeIndex.load(std::memory_order_relaxed);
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
    const auto selectorChannelCount =
        inputChannelCount > 0 ? juce::jlimit(2, channelDisplayCount, inputChannelCount) : 2;

    const auto confidenceFloorColour = getConfidenceFloorColour(minimumConfidence);
    minimumConfidenceSlider.setColour(juce::Slider::trackColourId, confidenceFloorColour);
    minimumConfidenceSlider.setColour(juce::Slider::thumbColourId, confidenceFloorColour.brighter(0.35f));

    juce::String polarityStateText {tr("Waiting for estimate")};
    auto polarityStateColour = juce::Colour::fromRGB(205, 226, 229);
    auto correlationText = juce::String("--");
    juce::String adaptiveFirText {tr("Off")};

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
    auto inverseWarningCount = 0;
    auto inverseCorrectedCount = 0;
    auto manualInvertCount = 0;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelTitleLabels[static_cast<size_t>(channel)].setText(formatChannelName(channel),
                                                                 juce::dontSendNotification);

        if(channel >= inputChannelCount) {
            channelRoleLabels[static_cast<size_t>(channel)].setText(tr("Unavailable"), juce::dontSendNotification);
            lagValueLabels[static_cast<size_t>(channel)].setText(tr("Not active in current layout"),
                                                                 juce::dontSendNotification);
            targetDelayValueLabels[static_cast<size_t>(channel)].setText(tr("Target compensation") + ": --",
                                                                         juce::dontSendNotification);
            appliedDelayValueLabels[static_cast<size_t>(channel)].setText(tr("Applied compensation") + ": --",
                                                                          juce::dontSendNotification);
            inputLevelValueLabels[static_cast<size_t>(channel)].setText(tr("Input") + ": --",
                                                                        juce::dontSendNotification);
            outputLevelValueLabels[static_cast<size_t>(channel)].setText(tr("Output") + ": --",
                                                                         juce::dontSendNotification);
            confidenceValueLabels[static_cast<size_t>(channel)].setText(tr("Confidence") + ": --",
                                                                        juce::dontSendNotification);
            polarityValueLabels[static_cast<size_t>(channel)].setText(tr("Polarity") + ": --",
                                                                      juce::dontSendNotification);
            channelCorrelationValueLabels[static_cast<size_t>(channel)].setText(tr("Correlation") + ": --",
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

        if(channel != referenceChannel) {
            ++measuredChannelCount;
            anySignal = anySignal || signalPresent;
            anyAcceptedEstimate = anyAcceptedEstimate || estimateAccepted;
        }

        if(channel == referenceChannel) {
            channelRoleLabels[static_cast<size_t>(channel)].setText(tr("Reference path"), juce::dontSendNotification);
        } else {
            channelRoleLabels[static_cast<size_t>(channel)].setText(tr("Measured path"), juce::dontSendNotification);
        }

        if(channel == referenceChannel) {
            lagValueLabels[static_cast<size_t>(channel)].setText(tr("Reference lane"), juce::dontSendNotification);
        } else if(! analysisPrimed) {
            lagValueLabels[static_cast<size_t>(channel)].setText(tr("Filling analysis window"),
                                                                 juce::dontSendNotification);
        } else if(! signalPresent) {
            lagValueLabels[static_cast<size_t>(channel)].setText(tr("Signal below threshold"),
                                                                 juce::dontSendNotification);
        } else if(! estimateAccepted) {
            lagValueLabels[static_cast<size_t>(channel)].setText(tr("Lag estimate is ambiguous"),
                                                                 juce::dontSendNotification);
        } else if(lag >= 0.0f) {
            lagValueLabels[static_cast<size_t>(channel)].setText(
                tr("Late by") + " " + formatSamplesAndMilliseconds(lag, sampleRate), juce::dontSendNotification);
        } else {
            lagValueLabels[static_cast<size_t>(channel)].setText(
                tr("Early by") + " " + formatSamplesAndMilliseconds(std::abs(lag), sampleRate),
                juce::dontSendNotification);
        }

        inputLevelProgress[static_cast<size_t>(channel)] = smoothVisualProgress(
            inputLevelProgress[static_cast<size_t>(channel)], levelToMeterProgress(rms), 0.16, 0.045);
        outputLevelProgress[static_cast<size_t>(channel)] = smoothVisualProgress(
            outputLevelProgress[static_cast<size_t>(channel)], levelToMeterProgress(outputRms), 0.16, 0.045);
        confidenceProgress[static_cast<size_t>(channel)] =
            smoothVisualProgress(confidenceProgress[static_cast<size_t>(channel)],
                                 juce::jlimit(0.0, 1.0, static_cast<double>(confidence)),
                                 0.12,
                                 0.06);

        targetDelayValueLabels[static_cast<size_t>(channel)].setText(
            tr("Target compensation") + ": " + formatSamplesAndMilliseconds(targetDelay, sampleRate, 2),
            juce::dontSendNotification);
        appliedDelayValueLabels[static_cast<size_t>(channel)].setText(
            tr("Applied compensation") + ": " + formatSamplesAndMilliseconds(appliedDelay, sampleRate, 2),
            juce::dontSendNotification);
        inputLevelValueLabels[static_cast<size_t>(channel)].setText(
            tr("Input") + ": " + formatMeterLevel(inputLevelProgress[static_cast<size_t>(channel)]),
            juce::dontSendNotification);
        outputLevelValueLabels[static_cast<size_t>(channel)].setText(
            tr("Output") + ": " + formatMeterLevel(outputLevelProgress[static_cast<size_t>(channel)]),
            juce::dontSendNotification);
        confidenceValueLabels[static_cast<size_t>(channel)].setText(
            tr("Confidence") + ": "
                + juce::String(static_cast<float>(confidenceProgress[static_cast<size_t>(channel)] * 100.0), 1) + "%",
            juce::dontSendNotification);

        juce::String polarityText;
        juce::Colour polarityColour {juce::Colour::fromRGB(205, 226, 229)};
        if(channel == referenceChannel) {
            if(polarityInvertEnabled) {
                polarityText = tr("Polarity") + ": " + tr("reference inverted");
                polarityColour = juce::Colour::fromRGB(90, 166, 242);
                ++manualInvertCount;
            } else {
                polarityText = tr("Polarity") + ": " + tr("reference path");
                polarityColour = juce::Colour::fromRGB(140, 155, 161);
            }
        } else if(! analysisPrimed) {
            polarityText = tr("Polarity") + ": " + tr("waiting for history");
            polarityColour = juce::Colour::fromRGB(90, 166, 242);
        } else if(! signalPresent) {
            polarityText = tr("Polarity") + ": " + tr("need signal");
            polarityColour = juce::Colour::fromRGB(214, 132, 75);
        } else if(! estimateAccepted) {
            polarityText = tr("Polarity") + ": " + tr("need stable lag");
            polarityColour = juce::Colour::fromRGB(242, 189, 87);
        } else if(potentialPolarityInversion && polarityInvertEnabled) {
            polarityText = tr("Polarity") + ": " + tr("inverse corrected");
            polarityColour = juce::Colour::fromRGB(92, 198, 164);
            ++inverseCorrectedCount;
        } else if(potentialPolarityInversion) {
            polarityText = tr("Polarity") + ": " + tr("potential inverse");
            polarityColour = juce::Colour::fromRGB(242, 189, 87);
            ++inverseWarningCount;
        } else if(polarityInvertEnabled) {
            polarityText = tr("Polarity") + ": " + tr("manual invert");
            polarityColour = juce::Colour::fromRGB(90, 166, 242);
            ++manualInvertCount;
        } else {
            polarityText = tr("Polarity") + ": " + tr("normal");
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
            channel == referenceChannel ? tr("Correlation") + ": " + tr("anchor path")
                                        : (channelCorrelationAvailable[static_cast<size_t>(channel)]
                                               ? tr("Correlation") + ": " + juce::String(channelPostCorrelation, 2)
                                               : tr("Correlation") + ": --"),
            juce::dontSendNotification);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setColour(
            juce::Label::textColourId,
            channel == referenceChannel ? juce::Colour::fromRGB(140, 155, 161)
                                        : channelCorrelationColours[static_cast<size_t>(channel)]);
        polarityInvertButtons[static_cast<size_t>(channel)].setEnabled(true);

        delayProgress[static_cast<size_t>(channel)] =
            maxDelaySamples > 0
                ? juce::jlimit(0.0, 1.0, static_cast<double>(appliedDelay) / static_cast<double>(maxDelaySamples))
                : 0.0;
    }

    if(measuredChannelCount <= 0) {
        polarityStateText = tr("Need measured path");
        polarityStateColour = juce::Colour::fromRGB(214, 132, 75);
        correlationEstimateAvailable = false;
    } else if(! analysisPrimed) {
        polarityStateText = tr("Waiting for history");
        polarityStateColour = juce::Colour::fromRGB(90, 166, 242);
    } else if(inverseWarningCount > 0) {
        polarityStateText = tr("Potential inverse on") + " " + juce::String(inverseWarningCount) + " "
                            + (inverseWarningCount == 1 ? tr("path") : tr("paths"));
        polarityStateColour = juce::Colour::fromRGB(242, 189, 87);
    } else if(inverseCorrectedCount > 0) {
        polarityStateText = tr("Inverse corrected on") + " " + juce::String(inverseCorrectedCount) + " "
                            + (inverseCorrectedCount == 1 ? tr("path") : tr("paths"));
        polarityStateColour = juce::Colour::fromRGB(92, 198, 164);
    } else if(manualInvertCount > 0) {
        polarityStateText = tr("Manual invert on") + " " + juce::String(manualInvertCount) + " "
                            + (manualInvertCount == 1 ? tr("path") : tr("paths"));
        polarityStateColour = juce::Colour::fromRGB(90, 166, 242);
    } else if(! anySignal) {
        polarityStateText = tr("No measured signal");
        polarityStateColour = juce::Colour::fromRGB(214, 132, 75);
    } else if(! anyAcceptedEstimate) {
        polarityStateText = tr("Waiting for stable lag");
        polarityStateColour = juce::Colour::fromRGB(242, 189, 87);
    } else {
        polarityStateText = tr("No inverse warnings");
        polarityStateColour = juce::Colour::fromRGB(92, 198, 164);
    }

    correlationText = correlationEstimateAvailable ? juce::String(postCorrelation, 2) : "--";

    if(! compensationEnabled) {
        statusLabel.setText(tr("Bypassed"), juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(140, 155, 161);
    } else if(! analysisPrimed) {
        statusLabel.setText(tr("Listening"), juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(90, 166, 242);
    } else if(! anySignal) {
        statusLabel.setText(tr("Need signal"), juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(214, 132, 75);
    } else if(! anyAcceptedEstimate) {
        statusLabel.setText(tr("Ambiguous"), juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(242, 189, 87);
    } else if(alignmentError <= 0.5f) {
        statusLabel.setText(tr("Locked"), juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(92, 198, 164);
    } else {
        statusLabel.setText(tr("Adjusting"), juce::dontSendNotification);
        statusColour = juce::Colour::fromRGB(90, 166, 242);
    }

    const auto phaseAssistReadoutAvailable =
        compensationEnabled && phaseAssistModeIndex != 0 && anySignal && anyAcceptedEstimate;
    const auto adaptiveFirReadoutAvailable = compensationEnabled && adaptiveFirEnabled && anySignal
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

    const auto formatStageCorrelationReadout = [&formatSignedDelta](const juce::String& beforeLabel,
                                                                    const juce::String& afterLabel,
                                                                    float beforeValue,
                                                                    float afterValue) {
        return beforeLabel + " " + juce::String(beforeValue, 2) + " -> " + afterLabel + " "
               + juce::String(afterValue, 2) + " (" + formatSignedDelta(afterValue - beforeValue) + ")";
    };

    juce::String nextAdaptiveFirText;
    juce::String nextPhaseAssistSummary;

    if(! adaptiveFirEnabled) {
        nextAdaptiveFirText = tr("Off");
    } else if(! adaptiveFirReadoutAvailable) {
        nextAdaptiveFirText = tr("Idle");
    } else if(adaptiveFirModeIndex == 1) {
        nextAdaptiveFirText = tr("Auto") + " | "
                              + formatStageCorrelationReadout(tr("Before FIR"),
                                                              tr("After FIR"),
                                                              smoothedAdaptiveFirBeforeCorrelation,
                                                              smoothedAdaptiveFirAfterCorrelation);
    } else {
        nextAdaptiveFirText = tr("Hold") + " | "
                              + formatStageCorrelationReadout(tr("Before FIR"),
                                                              tr("After FIR"),
                                                              smoothedAdaptiveFirBeforeCorrelation,
                                                              smoothedAdaptiveFirAfterCorrelation);
    }

    if(phaseAssistModeIndex == 0) {
        nextPhaseAssistSummary = tr("Off");
    } else if(! analysisPrimed) {
        nextPhaseAssistSummary = tr("Gathering history");
    } else if(! phaseAssistReadoutAvailable) {
        nextPhaseAssistSummary = tr("Need stable signal");
    } else {
        const auto modeLabel = phaseAssistModeIndex == 1 ? tr("Broad") : tr("Cascade");
        nextPhaseAssistSummary = modeLabel + " | "
                                 + formatStageCorrelationReadout(tr("Before assist"),
                                                                 tr("After assist"),
                                                                 smoothedPhaseAssistBeforeCorrelation,
                                                                 smoothedPhaseAssistAfterCorrelation);
    }

    const auto shouldRefreshAnalysisText = displayedAdaptiveFirSummary.isEmpty()
                                           || displayedPhaseAssistSummary.isEmpty()
                                           || (++analysisTextThrottleCounter >= 6);
    if(shouldRefreshAnalysisText) {
        analysisTextThrottleCounter = 0;
        displayedAdaptiveFirSummary = nextAdaptiveFirText;
        displayedPhaseAssistSummary = nextPhaseAssistSummary;
    }

    adaptiveFirText = displayedAdaptiveFirSummary;

    statusLabel.setColour(juce::Label::textColourId, statusColour.brighter(0.8f));
    addedDelayValueLabel.setText(formatDelayWithFrames(maximumAppliedDelay, sampleRate, framesPerSecond, 2),
                                 juce::dontSendNotification);
    outputSkewValueLabel.setText(formatSamplesAndMilliseconds(alignmentError, sampleRate, 2),
                                 juce::dontSendNotification);
    analysisStateValueLabel.setText(displayedPhaseAssistSummary, juce::dontSendNotification);
    sampleRateValueLabel.setText(adaptiveFirText, juce::dontSendNotification);
    polarityStateValueLabel.setText(polarityStateText, juce::dontSendNotification);
    polarityStateValueLabel.setColour(juce::Label::textColourId, polarityStateColour);
    correlationTitleLabel.setText(tr("Worst correlation (post)"), juce::dontSendNotification);
    correlationValueLabel.setText(correlationText, juce::dontSendNotification);
    correlationValueLabel.setColour(juce::Label::textColourId,
                                    correlationEstimateAvailable ? correlationMeterColour
                                                                 : juce::Colour::fromRGB(140, 155, 161));
    maxRangeValueLabel.setText(formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0),
                               juce::dontSendNotification);

    repaint();
}
} // namespace didi_compensate
