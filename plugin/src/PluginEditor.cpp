#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace didi_compensate {
namespace {
    constexpr int presetDefaultItemId = 1;
    constexpr int presetRecentItemBaseId = 100;
    constexpr int presetLoadItemId = 10001;
    constexpr int presetSaveItemId = 10002;
    constexpr int presetResetItemId = 10003;
    constexpr float titleFontHeight = 28.0f;
    constexpr float subtitleFontHeight = 15.0f;
    constexpr float sectionHeaderFontHeight = 18.0f;
    constexpr float fieldLabelFontHeight = 13.0f;
    constexpr float channelNumberFontHeight = 15.0f;
    constexpr float channelTitleFontHeight = 16.0f;
    constexpr float channelRoleFontHeight = 12.0f;
    constexpr float channelValueFontHeight = 12.5f;
    constexpr float channelLagFontHeight = 14.0f;
    constexpr float channelGainLabelFontHeight = 11.5f;
    constexpr int channelPolarityButtonSize = 24;
    constexpr int channelMeterWidth = 18;

    juce::Colour appBackgroundColour()
    {
        return juce::Colour::fromRGB(20, 23, 26);
    }
    juce::Colour panelBackgroundColour()
    {
        return juce::Colour::fromRGB(30, 34, 38);
    }
    juce::Colour rowBackgroundColour()
    {
        return juce::Colour::fromRGB(37, 42, 46);
    }
    juce::Colour rowAlternateBackgroundColour()
    {
        return juce::Colour::fromRGB(33, 38, 42);
    }
    juce::Colour controlBackgroundColour()
    {
        return juce::Colour::fromRGB(60, 66, 72);
    }
    juce::Colour controlOutlineColour()
    {
        return juce::Colour::fromRGB(83, 89, 95);
    }
    juce::Colour textPrimaryColour()
    {
        return juce::Colour::fromRGB(228, 231, 233);
    }
    juce::Colour textSecondaryColour()
    {
        return juce::Colour::fromRGB(181, 186, 190);
    }
    juce::Colour textMutedColour()
    {
        return juce::Colour::fromRGB(138, 145, 151);
    }
    juce::Colour accentTealColour()
    {
        return juce::Colour::fromRGB(0, 142, 143);
    }
    juce::Colour accentGreenColour()
    {
        return juce::Colour::fromRGB(22, 225, 86);
    }
    juce::Colour accentAmberColour()
    {
        return juce::Colour::fromRGB(214, 170, 72);
    }
    juce::Colour accentRedColour()
    {
        return juce::Colour::fromRGB(208, 92, 73);
    }
    juce::Colour accentNeutralColour()
    {
        return juce::Colour::fromRGB(115, 123, 129);
    }

    struct EditorDimensions {
        int width;
        int height;
    };

    EditorDimensions getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept
    {
        juce::ignoreUnused(visibleChannelCount);
        return EditorDimensions {1280, 824};
    }

    juce::String getInvertChannelPolarityParameterId(int channel)
    {
        return "invertChannel" + juce::String(channel + 1) + "Polarity";
    }

    juce::String getChannelPostGainParameterId(int channel)
    {
        return "channel" + juce::String(channel + 1) + "PostGainDb";
    }

    juce::Colour getCorrelationColour(float correlation, bool available) noexcept
    {
        if(! available) {
            return accentNeutralColour();
        }

        if(correlation >= 0.25f) {
            return accentGreenColour();
        }

        if(correlation <= -0.25f) {
            return accentAmberColour();
        }

        return accentTealColour();
    }

    juce::Colour getConfidenceFloorColour(double value) noexcept
    {
        if(value < 0.25) {
            return accentGreenColour();
        }

        if(value < 0.60) {
            return accentTealColour();
        }

        return accentAmberColour();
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
                         "compensated against the reference. Excluded paths stay audible but are left out of the "
                         "alignment analysis.");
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
        if(key == "help.channel.gain") {
            return TRANS("Post gain for this path. This happens after alignment, phase assist, adaptive FIR, and "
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
        if(key == "help.channel.align") {
            return TRANS("Includes or excludes this path from the alignment set. Excluded paths still pass audio, but "
                         "the analyzer stops trying to match their arrival time.");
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
            return TRANS("Shows the confidence-weighted post-compensation correlation across the active measured "
                         "paths. Closer to +1 means the group is lining up well with the reference. The weakest-path "
                         "text calls out the least-correlated active path.");
        }
        if(key == "help.overview") {
            return TRANS("This overview summarizes all measured paths together: analyzer state, total added delay, "
                         "residual skew, polarity warnings, the overall post-compensation correlation, and the "
                         "weakest remaining path.");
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

        g.setColour(controlBackgroundColour());
        fillRoundedRectangleSafe(g, trackBounds, trackBounds.getHeight() * 0.5f);
        g.setColour(controlOutlineColour().withAlpha(0.45f));
        drawRoundedRectangleSafe(g, trackBounds.reduced(0.5f), trackBounds.getHeight() * 0.5f, 1.0f);
        g.setColour(textSecondaryColour().withAlpha(0.35f));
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
        g.setColour(available ? textSecondaryColour() : textMutedColour());
        g.fillEllipse(
            beforeX - beforeRadius, trackBounds.getCentreY() - beforeRadius, beforeRadius * 2.0f, beforeRadius * 2.0f);
        g.setColour(available ? accentColour : accentNeutralColour());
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

        g.setColour(controlBackgroundColour());
        fillRoundedRectangleSafe(g, floatBounds, floatBounds.getHeight() * 0.5f);
        g.setColour(controlOutlineColour().withAlpha(0.45f));
        drawRoundedRectangleSafe(g, floatBounds.reduced(0.5f), floatBounds.getHeight() * 0.5f, 1.0f);

        auto fillBounds = floatBounds.reduced(1.0f, 1.0f);
        fillBounds.setWidth(fillBounds.getWidth() * static_cast<float>(juce::jlimit(0.0, 1.0, progress)));
        if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
            g.setColour(accentColour.withAlpha(0.28f));
            fillRoundedRectangleSafe(g, fillBounds, fillBounds.getHeight() * 0.5f);
        }

        auto textBounds = bounds.reduced(8, 0);
        auto valueBounds = textBounds.removeFromRight(44);
        g.setColour(textSecondaryColour());
        g.setFont(10.0f);
        g.drawText(label, textBounds, juce::Justification::centredLeft, false);
        g.setColour(textPrimaryColour());
        g.setFont(10.5f);
        g.drawText(valueText, valueBounds, juce::Justification::centredRight, false);
    }

    void drawDashboardCard(juce::Graphics& g, juce::Rectangle<int> bounds)
    {
        if(bounds.isEmpty()) {
            return;
        }

        const auto floatBounds = bounds.toFloat();
        g.setColour(panelBackgroundColour());
        g.fillRect(floatBounds);
        g.setColour(controlOutlineColour().withAlpha(0.55f));
        g.drawRect(floatBounds, 1.0f);
    }

    void drawCorrelationMeter(juce::Graphics& g,
                              juce::Rectangle<int> bounds,
                              float displayValue,
                              bool available,
                              juce::Colour colour)
    {
        if(bounds.isEmpty()) {
            return;
        }

        const auto trackBounds = bounds.toFloat();
        const auto centerX = trackBounds.getCentreX();
        const auto indicatorX =
            available ? juce::jmap(
                juce::jlimit(-1.0f, 1.0f, displayValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
                      : centerX;

        g.setColour(controlBackgroundColour());
        fillRoundedRectangleSafe(g, trackBounds, trackBounds.getHeight() * 0.5f);
        g.setColour(controlOutlineColour().withAlpha(0.45f));
        drawRoundedRectangleSafe(g, trackBounds.reduced(0.5f), trackBounds.getHeight() * 0.5f, 1.0f);
        g.setColour(textSecondaryColour().withAlpha(0.42f));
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
        g.setColour(available ? colour : accentNeutralColour());
        g.fillEllipse(indicatorX - indicatorRadius,
                      trackBounds.getCentreY() - indicatorRadius,
                      indicatorRadius * 2.0f,
                      indicatorRadius * 2.0f);
        g.setColour(textPrimaryColour().withAlpha(0.82f));
        g.drawEllipse(indicatorX - indicatorRadius,
                      trackBounds.getCentreY() - indicatorRadius,
                      indicatorRadius * 2.0f,
                      indicatorRadius * 2.0f,
                      1.0f);
    }

    class ChannelViewportContent final : public juce::Component
    {
    public:
        explicit ChannelViewportContent(AudioPluginAudioProcessorEditor& ownerIn) : owner(ownerIn)
        {
            setOpaque(false);
        }

        void paint(juce::Graphics& g) override
        {
            owner.paintChannelArea(g);
        }

    private:
        AudioPluginAudioProcessorEditor& owner;
    };

    class VerticalMeterComponent final : public juce::Component
    {
    public:
        VerticalMeterComponent(double& progressIn, juce::Colour fillColourIn)
            : progress(progressIn), fillColour(fillColourIn)
        {
            setOpaque(false);
        }

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat();
            if(bounds.isEmpty()) {
                return;
            }

            g.setColour(controlBackgroundColour());
            g.fillRect(bounds);
            g.setColour(controlOutlineColour().withAlpha(0.45f));
            g.drawRect(bounds, 1.0f);

            auto fillBounds = bounds.reduced(2.0f);
            if(fillBounds.isEmpty()) {
                return;
            }

            const auto clampedProgress = static_cast<float>(juce::jlimit(0.0, 1.0, progress));
            const auto fillHeight = fillBounds.getHeight() * clampedProgress;
            fillBounds.removeFromTop(fillBounds.getHeight() - fillHeight);

            if(fillBounds.getHeight() > 0.0f) {
                g.setColour(fillColour);
                g.fillRect(fillBounds);
            }

            g.setColour(textSecondaryColour().withAlpha(0.12f));
            constexpr std::array<float, 3> markerPositions {0.25f, 0.5f, 0.75f};
            for(const auto marker : markerPositions) {
                const auto y = bounds.getBottom() - (bounds.getHeight() * marker);
                g.drawHorizontalLine(juce::roundToInt(y), bounds.getX() + 1.0f, bounds.getRight() - 1.0f);
            }
        }

    private:
        double& progress;
        juce::Colour fillColour;
    };

    template <size_t Count>
    std::array<juce::Rectangle<int>, Count> splitHorizontalByWeights(juce::Rectangle<int> bounds,
                                                                     const std::array<int, Count>& weights)
    {
        std::array<juce::Rectangle<int>, Count> result {};

        const auto totalWeight = std::accumulate(weights.begin(), weights.end(), 0);
        auto remaining = bounds;

        for(size_t index = 0; index < Count; ++index) {
            if(index == Count - 1 || totalWeight <= 0) {
                result[index] = remaining;
                break;
            }

            const auto width = juce::roundToInt(static_cast<float>(bounds.getWidth())
                                                * static_cast<float>(weights[index]) / static_cast<float>(totalWeight));
            result[index] = remaining.removeFromLeft(std::min(width, remaining.getWidth()));
        }

        return result;
    }
} // namespace

AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    auto& parameters = processorRef.getValueTreeState();
    const auto configureChoiceBox = [](juce::ComboBox& box) {
        box.setColour(juce::ComboBox::backgroundColourId, controlBackgroundColour());
        box.setColour(juce::ComboBox::outlineColourId, controlOutlineColour());
        box.setColour(juce::ComboBox::textColourId, textPrimaryColour());
        box.setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    };

    setOpaque(true);

    channelViewportContent = std::make_unique<ChannelViewportContent>(*this);
    channelViewport.setOpaque(false);
    channelViewport.setViewedComponent(channelViewportContent.get(), false);
    channelViewport.setScrollBarsShown(true, false, true, false);
    channelViewport.setScrollBarThickness(10);
    addAndMakeVisible(channelViewport);
    channelViewportContent->addMouseListener(this, true);

    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    configureLabel(titleLabel, titleFontHeight, true);

    subtitleLabel.setText("GCC-PHAT multichannel alignment dashboard", juce::dontSendNotification);
    configureLabel(subtitleLabel, subtitleFontHeight);
    subtitleLabel.setColour(juce::Label::textColourId, textSecondaryColour());

    configureLabel(statusLabel, fieldLabelFontHeight, true);
    statusLabel.setJustificationType(juce::Justification::centred);

    presetHeaderLabel.setText("Presets", juce::dontSendNotification);
    configureLabel(presetHeaderLabel, 12.0f, true);
    presetHeaderLabel.setJustificationType(juce::Justification::centredLeft);

    presetBox.onChange = [this] { handlePresetSelection(presetBox.getSelectedId()); };
    presetBox.setTextWhenNothingSelected(TRANS("Default"));
    configureChoiceBox(presetBox);

    presetPreviousButton.setButtonText("<");
    presetPreviousButton.onClick = [this] { selectPreviousPreset(); };
    presetPreviousButton.setEnabled(false);
    presetPreviousButton.setColour(juce::TextButton::buttonColourId, controlBackgroundColour());
    presetPreviousButton.setColour(juce::TextButton::buttonOnColourId, panelBackgroundColour());
    presetPreviousButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    presetPreviousButton.setColour(juce::TextButton::textColourOnId, textPrimaryColour());

    presetNextButton.setButtonText(">");
    presetNextButton.onClick = [this] { selectNextPreset(); };
    presetNextButton.setEnabled(false);
    presetNextButton.setColour(juce::TextButton::buttonColourId, controlBackgroundColour());
    presetNextButton.setColour(juce::TextButton::buttonOnColourId, panelBackgroundColour());
    presetNextButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    presetNextButton.setColour(juce::TextButton::textColourOnId, textPrimaryColour());

    controlsHeaderLabel.setText("Analysis Settings", juce::dontSendNotification);
    configureLabel(controlsHeaderLabel, sectionHeaderFontHeight, true);

    compensationToggle.setButtonText("Enable compensation");
    compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());
    addAndMakeVisible(compensationToggle);

    referenceChannelLabel.setText("Reference channel", juce::dontSendNotification);
    configureLabel(referenceChannelLabel, fieldLabelFontHeight, true);
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        referenceChannelBox.addItem(processorRef.getChannelDisplayName(channel), channel + 1);
    }
    configureChoiceBox(referenceChannelBox);
    addAndMakeVisible(referenceChannelBox);

    phaseAssistLabel.setText("Phase assist", juce::dontSendNotification);
    configureLabel(phaseAssistLabel, fieldLabelFontHeight, true);
    phaseAssistBox.addItem("Off", 1);
    phaseAssistBox.addItem("Broad", 2);
    phaseAssistBox.addItem("Cascade", 3);
    configureChoiceBox(phaseAssistBox);
    addAndMakeVisible(phaseAssistBox);

    adaptiveFirModeLabel.setText("Adaptive mode", juce::dontSendNotification);
    configureLabel(adaptiveFirModeLabel, fieldLabelFontHeight, true);
    adaptiveFirModeBox.addItem("Off", 1);
    adaptiveFirModeBox.addItem("Auto", 2);
    adaptiveFirModeBox.addItem("Hold", 3);
    configureChoiceBox(adaptiveFirModeBox);
    addAndMakeVisible(adaptiveFirModeBox);

    analysisWindowLabel.setText("Analysis window", juce::dontSendNotification);
    configureLabel(analysisWindowLabel, fieldLabelFontHeight, true);
    analysisWindowBox.addItem("512 samples", 1);
    analysisWindowBox.addItem("1024 samples", 2);
    analysisWindowBox.addItem("2048 samples", 3);
    analysisWindowBox.addItem("4096 samples", 4);
    configureChoiceBox(analysisWindowBox);
    addAndMakeVisible(analysisWindowBox);

    adaptiveFirTapsLabel.setText("Adaptive taps", juce::dontSendNotification);
    configureLabel(adaptiveFirTapsLabel, fieldLabelFontHeight, true);
    adaptiveFirTapsBox.addItem("24 taps", 1);
    adaptiveFirTapsBox.addItem("48 taps", 2);
    adaptiveFirTapsBox.addItem("96 taps", 3);
    adaptiveFirTapsBox.addItem("192 taps", 4);
    configureChoiceBox(adaptiveFirTapsBox);
    addAndMakeVisible(adaptiveFirTapsBox);

    framesPerSecondLabel.setText("Frame rate", juce::dontSendNotification);
    configureLabel(framesPerSecondLabel, fieldLabelFontHeight, true);
    framesPerSecondBox.addItem("23.976 fps", 1);
    framesPerSecondBox.addItem("24 fps", 2);
    framesPerSecondBox.addItem("25 fps", 3);
    framesPerSecondBox.addItem("29.97 fps", 4);
    framesPerSecondBox.addItem("30 fps", 5);
    configureChoiceBox(framesPerSecondBox);
    addAndMakeVisible(framesPerSecondBox);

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
    minimumConfidenceGuideLabel.setText(TRANS("Reacts sooner  <->  Waits longer"), juce::dontSendNotification);
    configureValueLabel(minimumConfidenceGuideLabel, 11.5f);
    minimumConfidenceGuideLabel.setJustificationType(juce::Justification::centred);
    minimumConfidenceGuideLabel.setColour(juce::Label::textColourId, textSecondaryColour());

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
    openUserGuideButton.setButtonText("Open user guide");
    openUserGuideButton.setColour(juce::TextButton::buttonColourId, controlBackgroundColour());
    openUserGuideButton.setColour(juce::TextButton::buttonOnColourId, panelBackgroundColour());
    openUserGuideButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    openUserGuideButton.setColour(juce::TextButton::textColourOnId, textPrimaryColour());
    openUserGuideButton.onClick = [] {
        juce::URL("https://github.com/cuervo-blanco/DidiCompensate#readme").launchInDefaultBrowser();
    };

    overviewHeaderLabel.setText("Overall Analysis", juce::dontSendNotification);
    configureLabel(overviewHeaderLabel, sectionHeaderFontHeight, true);

    statusTitleLabel.setText("Status", juce::dontSendNotification);
    configureLabel(statusTitleLabel, fieldLabelFontHeight, true);

    addedDelayTitleLabel.setText("Added delay", juce::dontSendNotification);
    configureLabel(addedDelayTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(addedDelayValueLabel, 19.0f);
    addedDelayValueLabel.setJustificationType(juce::Justification::topLeft);
    addedDelayValueLabel.setMinimumHorizontalScale(0.8f);

    outputSkewTitleLabel.setText("Output skew", juce::dontSendNotification);
    configureLabel(outputSkewTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(outputSkewValueLabel, 14.0f);
    outputSkewValueLabel.setMinimumHorizontalScale(0.8f);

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
    polarityStateValueLabel.setMinimumHorizontalScale(0.72f);

    weakestPathTitleLabel.setText("Weakest path", juce::dontSendNotification);
    configureLabel(weakestPathTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(weakestPathValueLabel, 15.0f);
    weakestPathValueLabel.setMinimumHorizontalScale(0.72f);

    correlationTitleLabel.setText("Overall correlation (post)", juce::dontSendNotification);
    configureLabel(correlationTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(correlationValueLabel, 15.0f);
    correlationValueLabel.setJustificationType(juce::Justification::centredRight);

    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(presetHeaderLabel);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(presetPreviousButton);
    addAndMakeVisible(presetNextButton);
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
    addAndMakeVisible(openUserGuideButton);
    addAndMakeVisible(overviewHeaderLabel);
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

    auto& channelContainer = *channelViewportContent;
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelNumberLabels[static_cast<size_t>(channel)].setText(juce::String(channel + 1),
                                                                  juce::dontSendNotification);
        configureValueLabel(channelNumberLabels[static_cast<size_t>(channel)], channelNumberFontHeight);
        channelNumberLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        channelTitleLabels[static_cast<size_t>(channel)].setText(processorRef.getChannelDisplayName(channel),
                                                                 juce::dontSendNotification);
        configureLabel(channelTitleLabels[static_cast<size_t>(channel)], channelTitleFontHeight, true);
        channelTitleLabels[static_cast<size_t>(channel)].setEditable(true, true, false);
        channelTitleLabels[static_cast<size_t>(channel)].onTextChange = [this, channel] {
            processorRef.setChannelDisplayName(channel, channelTitleLabels[static_cast<size_t>(channel)].getText());
            refreshChannelSelectorChoices();
            refreshTelemetry();
        };

        configureLabel(channelRoleLabels[static_cast<size_t>(channel)], channelRoleFontHeight);
        configureValueLabel(lagValueLabels[static_cast<size_t>(channel)], channelLagFontHeight);
        configureValueLabel(targetDelayValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        configureValueLabel(appliedDelayValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        configureValueLabel(inputLevelValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        configureValueLabel(outputLevelValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        configureValueLabel(confidenceValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        configureValueLabel(polarityValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        configureValueLabel(channelCorrelationValueLabels[static_cast<size_t>(channel)], channelValueFontHeight);
        targetDelayValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        appliedDelayValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        inputLevelValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        outputLevelValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        confidenceValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        polarityValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        lagValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.72f);
        targetDelayValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        appliedDelayValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        inputLevelValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        outputLevelValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        confidenceValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        polarityValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setMinimumHorizontalScale(0.75f);
        channelGainLabels[static_cast<size_t>(channel)].setText("Gain", juce::dontSendNotification);
        configureLabel(channelGainLabels[static_cast<size_t>(channel)], channelGainLabelFontHeight, true);
        channelGainLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        auto& channelGainSlider = channelGainSliders[static_cast<size_t>(channel)];
        channelGainSlider.setComponentID("channel-gain-" + juce::String(channel + 1));
        channelGainSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        channelGainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        channelGainSlider.setTextValueSuffix(" dB");
        channelGainSlider.setDoubleClickReturnValue(true, 0.0);
        channelGainSlider.setMouseDragSensitivity(240);
        channelGainSlider.setTextBoxIsEditable(false);
        channelGainSlider.setScrollWheelEnabled(false);
        channelGainSlider.setRotaryParameters(
            juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
        channelGainSlider.setColour(juce::Slider::thumbColourId, textPrimaryColour());
        channelGainSlider.setColour(juce::Slider::rotarySliderFillColourId, accentTealColour());
        channelGainSlider.setColour(juce::Slider::rotarySliderOutlineColourId, controlOutlineColour());
        channelGainSlider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
        channelGainSlider.setColour(juce::Slider::textBoxBackgroundColourId, panelBackgroundColour());
        channelGainSlider.setColour(juce::Slider::textBoxOutlineColourId, controlOutlineColour());
        channelGainSlider.textFromValueFunction = [](double value) {
            const auto prefix = value > 0.0 ? "+" : "";
            return prefix + juce::String(value, 1) + " dB";
        };
        channelGainSlider.valueFromTextFunction = [](const juce::String& text) {
            return text.upToFirstOccurrenceOf("dB", false, false).trim().getDoubleValue();
        };
        channelCorrelationColours[static_cast<size_t>(channel)] = accentNeutralColour();
        channelAlignmentButtons[static_cast<size_t>(channel)].setButtonText("Align");
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::textColourId,
                                                                        textPrimaryColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickDisabledColourId,
                                                                        accentTealColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickColourId,
                                                                        accentGreenColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].onClick = [this, channel] {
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
        polarityInvertButtons[static_cast<size_t>(channel)].setButtonText(
            juce::String(juce::CharPointer_UTF8("\xcf\x86")));
        polarityInvertButtons[static_cast<size_t>(channel)].setClickingTogglesState(true);
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::buttonColourId,
                                                                      controlBackgroundColour());
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::buttonOnColourId,
                                                                      accentTealColour());
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::textColourOffId,
                                                                      textPrimaryColour());
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::textColourOnId,
                                                                      appBackgroundColour());

        inputLevelBars[static_cast<size_t>(channel)] = std::make_unique<VerticalMeterComponent>(
            inputLevelProgress[static_cast<size_t>(channel)], accentGreenColour());
        outputLevelBars[static_cast<size_t>(channel)] = std::make_unique<VerticalMeterComponent>(
            outputLevelProgress[static_cast<size_t>(channel)], accentTealColour());
        confidenceBars[static_cast<size_t>(channel)] = std::make_unique<VerticalMeterComponent>(
            confidenceProgress[static_cast<size_t>(channel)], accentGreenColour());
        delayBars[static_cast<size_t>(channel)] =
            std::make_unique<juce::ProgressBar>(delayProgress[static_cast<size_t>(channel)]);

        delayBars[static_cast<size_t>(channel)]->setPercentageDisplay(false);

        delayBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::foregroundColourId, accentTealColour());

        delayBars[static_cast<size_t>(channel)]->setColour(juce::ProgressBar::backgroundColourId,
                                                           controlBackgroundColour());

        channelContainer.addAndMakeVisible(*inputLevelBars[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(*outputLevelBars[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(*confidenceBars[static_cast<size_t>(channel)]);

        channelContainer.addAndMakeVisible(channelNumberLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(channelTitleLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(channelRoleLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(lagValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(targetDelayValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(appliedDelayValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(inputLevelValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(outputLevelValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(confidenceValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(polarityValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(channelCorrelationValueLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(channelGainLabels[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(channelGainSliders[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(channelAlignmentButtons[static_cast<size_t>(channel)]);
        channelContainer.addAndMakeVisible(polarityInvertButtons[static_cast<size_t>(channel)]);

        channelGainAttachments[static_cast<size_t>(channel)] = std::make_unique<SliderAttachment>(
            parameters, getChannelPostGainParameterId(channel), channelGainSliders[static_cast<size_t>(channel)]);

        polarityInvertAttachments[static_cast<size_t>(channel)] =
            std::make_unique<ButtonAttachment>(parameters,
                                               getInvertChannelPolarityParameterId(channel),
                                               polarityInvertButtons[static_cast<size_t>(channel)]);

        registerHelpText(channelTitleLabels[static_cast<size_t>(channel)], "help.channel.card");
        registerHelpText(channelNumberLabels[static_cast<size_t>(channel)], "help.channel.card");
        registerHelpText(channelRoleLabels[static_cast<size_t>(channel)], "help.channel.role");
        registerHelpText(channelAlignmentButtons[static_cast<size_t>(channel)], "help.channel.align");
        registerHelpText(lagValueLabels[static_cast<size_t>(channel)], "help.channel.lag");
        registerHelpText(targetDelayValueLabels[static_cast<size_t>(channel)], "help.channel.targetDelay");
        registerHelpText(appliedDelayValueLabels[static_cast<size_t>(channel)], "help.channel.appliedDelay");
        registerHelpText(inputLevelValueLabels[static_cast<size_t>(channel)], "help.channel.input");
        registerHelpText(outputLevelValueLabels[static_cast<size_t>(channel)], "help.channel.output");
        registerHelpText(confidenceValueLabels[static_cast<size_t>(channel)], "help.channel.confidence");
        registerHelpText(*inputLevelBars[static_cast<size_t>(channel)], "help.channel.input");
        registerHelpText(*outputLevelBars[static_cast<size_t>(channel)], "help.channel.outputBar");
        registerHelpText(*confidenceBars[static_cast<size_t>(channel)], "help.channel.confidence");
        registerHelpText(channelGainLabels[static_cast<size_t>(channel)], "help.channel.gain");
        registerHelpText(channelGainSliders[static_cast<size_t>(channel)], "help.channel.gain");
        registerHelpText(polarityValueLabels[static_cast<size_t>(channel)], "help.channel.polarity");
        registerHelpText(channelCorrelationValueLabels[static_cast<size_t>(channel)], "help.channel.correlation");
        registerHelpText(polarityInvertButtons[static_cast<size_t>(channel)], "help.channel.invert");
    }

    const auto addSharedHelp = [this](const juce::String& text, auto&... components) {
        (registerHelpText(components, text), ...);
    };

    addSharedHelp("help.compensation", compensationToggle, statusLabel);
    addSharedHelp("help.default", presetHeaderLabel, presetBox, presetPreviousButton, presetNextButton);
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
    addSharedHelp("help.default", openUserGuideButton);
    addSharedHelp("help.compensation", statusTitleLabel);
    addSharedHelp("help.addedDelay", addedDelayTitleLabel, addedDelayValueLabel);
    addSharedHelp("help.outputSkew", outputSkewTitleLabel, outputSkewValueLabel);
    addSharedHelp("help.adaptiveFir.status", sampleRateTitleLabel, sampleRateValueLabel);
    addSharedHelp("help.correlationSummary", weakestPathTitleLabel, weakestPathValueLabel);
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

    refreshPresetChoices();
    applyTranslations();
    refreshChannelSelectorChoices();
    lastVisibleChannelCount = getVisibleChannelCount();
    const auto editorDimensions = getEditorDimensionsForChannelCount(lastVisibleChannelCount);
    setSize(editorDimensions.width, editorDimensions.height);
    refreshTelemetry();
    updateHelpText();
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor()
{
    if(channelViewportContent != nullptr) {
        channelViewportContent->removeMouseListener(this);
    }
}

void AudioPluginAudioProcessorEditor::refreshPresetChoices()
{
    suppressPresetSelectionCallback = true;
    presetBox.clear(juce::dontSendNotification);
    presetBox.addItem(TRANS("Default"), presetDefaultItemId);

    for(size_t index = 0; index < recentPresetFiles.size(); ++index) {
        auto presetName = recentPresetFiles[index].getFileNameWithoutExtension();
        if(presetName.isEmpty()) {
            presetName = TRANS("Untitled");
        }

        presetBox.addItem(presetName, presetRecentItemBaseId + static_cast<int>(index));
    }

    presetBox.addSeparator();
    presetBox.addItem(TRANS("Load preset..."), presetLoadItemId);
    presetBox.addItem(TRANS("Save preset..."), presetSaveItemId);
    presetBox.addItem(TRANS("Reset to default state"), presetResetItemId);

    const auto recentPresetLimit = presetRecentItemBaseId + static_cast<int>(recentPresetFiles.size());
    if(currentPresetSelectionId != presetDefaultItemId
       && (currentPresetSelectionId < presetRecentItemBaseId || currentPresetSelectionId >= recentPresetLimit)) {
        currentPresetSelectionId = presetDefaultItemId;
    }

    presetBox.setSelectedId(currentPresetSelectionId, juce::dontSendNotification);
    suppressPresetSelectionCallback = false;

    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    presetPreviousButton.setEnabled(presetEntryCount > 1);
    presetNextButton.setEnabled(presetEntryCount > 1);
}

void AudioPluginAudioProcessorEditor::handlePresetSelection(int selectedId)
{
    if(suppressPresetSelectionCallback) {
        return;
    }

    if(selectedId == presetLoadItemId) {
        presetBox.setSelectedId(currentPresetSelectionId, juce::dontSendNotification);
        loadStateFromFile();
        return;
    }

    if(selectedId == presetSaveItemId) {
        presetBox.setSelectedId(currentPresetSelectionId, juce::dontSendNotification);
        saveCurrentStateToFile();
        return;
    }

    if(selectedId == presetResetItemId || selectedId == presetDefaultItemId) {
        resetToDefaultState();
        return;
    }

    if(selectedId >= presetRecentItemBaseId) {
        const auto presetIndex = selectedId - presetRecentItemBaseId;
        if(presetIndex >= 0 && presetIndex < static_cast<int>(recentPresetFiles.size())) {
            loadPresetFromFile(recentPresetFiles[static_cast<size_t>(presetIndex)]);
        }
    }
}

void AudioPluginAudioProcessorEditor::selectPreviousPreset()
{
    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    if(presetEntryCount <= 1) {
        return;
    }

    auto currentPresetIndex = 0;
    if(currentPresetSelectionId >= presetRecentItemBaseId) {
        currentPresetIndex = currentPresetSelectionId - presetRecentItemBaseId + 1;
    }

    const auto previousPresetIndex = (currentPresetIndex + presetEntryCount - 1) % presetEntryCount;
    if(previousPresetIndex == 0) {
        resetToDefaultState();
        return;
    }

    loadPresetFromFile(recentPresetFiles[static_cast<size_t>(previousPresetIndex - 1)]);
}

void AudioPluginAudioProcessorEditor::selectNextPreset()
{
    const auto presetEntryCount = 1 + static_cast<int>(recentPresetFiles.size());
    if(presetEntryCount <= 1) {
        return;
    }

    auto currentPresetIndex = 0;
    if(currentPresetSelectionId >= presetRecentItemBaseId) {
        currentPresetIndex = currentPresetSelectionId - presetRecentItemBaseId + 1;
    }

    const auto nextPresetIndex = (currentPresetIndex + 1) % presetEntryCount;
    if(nextPresetIndex == 0) {
        resetToDefaultState();
        return;
    }

    loadPresetFromFile(recentPresetFiles[static_cast<size_t>(nextPresetIndex - 1)]);
}

void AudioPluginAudioProcessorEditor::saveCurrentStateToFile()
{
    auto suggestedFile = currentPresetFile != juce::File {}
                             ? currentPresetFile
                             : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                   .getChildFile(currentPresetDisplayName.isNotEmpty() ? currentPresetDisplayName
                                                                                       : juce::String("DidiCompensate"))
                                   .withFileExtension("json");
    presetFileChooser = std::make_unique<juce::FileChooser>(TRANS("Save preset"), suggestedFile, "*.json");
    const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                       | juce::FileBrowserComponent::warnAboutOverwriting;
    presetFileChooser->launchAsync(
        flags,
        [safeThis =
             juce::Component::SafePointer<AudioPluginAudioProcessorEditor>(this)](const juce::FileChooser& chooser) {
            if(safeThis == nullptr) {
                return;
            }

            auto destination = chooser.getResult();
            safeThis->presetFileChooser.reset();

            if(destination == juce::File {}) {
                return;
            }

            if(! destination.hasFileExtension("json")) {
                destination = destination.withFileExtension("json");
            }

            juce::MemoryBlock stateData;
            safeThis->processorRef.getStateInformation(stateData);
            if(destination.replaceWithData(stateData.getData(), stateData.getSize())) {
                safeThis->setPresetDisplayName(destination.getFileNameWithoutExtension());
                const auto existingPreset =
                    std::find(safeThis->recentPresetFiles.begin(), safeThis->recentPresetFiles.end(), destination);
                if(existingPreset == safeThis->recentPresetFiles.end()) {
                    safeThis->recentPresetFiles.push_back(destination);
                }

                const auto selectedPreset =
                    std::find(safeThis->recentPresetFiles.begin(), safeThis->recentPresetFiles.end(), destination);
                safeThis->currentPresetFile = destination;
                safeThis->currentPresetSelectionId =
                    presetRecentItemBaseId
                    + static_cast<int>(std::distance(safeThis->recentPresetFiles.begin(), selectedPreset));
                safeThis->refreshPresetChoices();
                return;
            }

            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                   TRANS("Error whilst saving"),
                                                   TRANS("Couldn't write to the specified file!"));
        });
}

void AudioPluginAudioProcessorEditor::loadStateFromFile()
{
    auto initialDirectory = currentPresetFile.getParentDirectory();
    if(! initialDirectory.isDirectory()) {
        initialDirectory = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    }

    presetFileChooser = std::make_unique<juce::FileChooser>(TRANS("Load a preset"), initialDirectory, "*.json");
    const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    presetFileChooser->launchAsync(flags,
                                   [safeThis = juce::Component::SafePointer<AudioPluginAudioProcessorEditor>(this)](
                                       const juce::FileChooser& chooser) {
                                       if(safeThis == nullptr) {
                                           return;
                                       }

                                       const auto source = chooser.getResult();
                                       safeThis->presetFileChooser.reset();

                                       if(source == juce::File {}) {
                                           return;
                                       }

                                       safeThis->loadPresetFromFile(source);
                                   });
}

void AudioPluginAudioProcessorEditor::loadPresetFromFile(const juce::File& sourceFile)
{
    if(sourceFile == juce::File {}) {
        return;
    }

    juce::MemoryBlock stateData;
    if(! sourceFile.loadFileAsData(stateData)) {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                               TRANS("Error whilst loading"),
                                               TRANS("Couldn't read from the specified file!"));
        return;
    }

    processorRef.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
    refreshChannelSelectorChoices();
    refreshTelemetry();
    resized();
    repaint();
    setPresetDisplayName(sourceFile.getFileNameWithoutExtension());

    const auto existingPreset = std::find(recentPresetFiles.begin(), recentPresetFiles.end(), sourceFile);
    if(existingPreset == recentPresetFiles.end()) {
        recentPresetFiles.push_back(sourceFile);
    }

    const auto selectedPreset = std::find(recentPresetFiles.begin(), recentPresetFiles.end(), sourceFile);
    currentPresetFile = sourceFile;
    currentPresetSelectionId =
        presetRecentItemBaseId + static_cast<int>(std::distance(recentPresetFiles.begin(), selectedPreset));
    refreshPresetChoices();
}

void AudioPluginAudioProcessorEditor::resetToDefaultState()
{
    processorRef.resetToDefaultState();
    refreshChannelSelectorChoices();
    refreshTelemetry();
    resized();
    repaint();
    currentPresetFile = juce::File {};
    currentPresetSelectionId = presetDefaultItemId;
    setPresetDisplayName(TRANS("Default"));
    refreshPresetChoices();
}

void AudioPluginAudioProcessorEditor::setPresetDisplayName(const juce::String& displayName)
{
    currentPresetDisplayName = displayName.isNotEmpty() ? displayName : "Default";
}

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
    subtitleLabel.setText(TRANS("GCC-PHAT multichannel alignment dashboard"), juce::dontSendNotification);
    presetHeaderLabel.setText(TRANS("Presets"), juce::dontSendNotification);
    presetBox.setTextWhenNothingSelected(TRANS("Default"));
    refreshPresetChoices();
    controlsHeaderLabel.setText(TRANS("Analysis Settings"), juce::dontSendNotification);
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
    openUserGuideButton.setButtonText(TRANS("Open user guide"));
    overviewHeaderLabel.setText(TRANS("Overall Analysis"), juce::dontSendNotification);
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
        channelGainLabels[static_cast<size_t>(channel)].setText(TRANS("Gain"), juce::dontSendNotification);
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

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(appBackgroundColour());

    drawDashboardCard(g, headerBounds);
    drawDashboardCard(g, controlsCardBounds);
    drawDashboardCard(g, overviewCardBounds);
    drawDashboardCard(g, channelSectionBounds);
    drawDashboardCard(g, channelTableHeaderBounds);

    g.setColour(controlOutlineColour().withAlpha(0.36f));
    g.drawLine(static_cast<float>(controlsCardBounds.getRight()),
               static_cast<float>(headerBounds.getBottom()),
               static_cast<float>(controlsCardBounds.getRight()),
               static_cast<float>(getHeight()),
               1.0f);
    g.drawLine(static_cast<float>(controlsCardBounds.getRight()),
               static_cast<float>(overviewCardBounds.getBottom()),
               static_cast<float>(getWidth()),
               static_cast<float>(overviewCardBounds.getBottom()),
               1.0f);
    g.drawLine(static_cast<float>(0),
               static_cast<float>(headerBounds.getBottom()),
               static_cast<float>(getWidth()),
               static_cast<float>(headerBounds.getBottom()),
               1.0f);

    g.setColour(accentTealColour().darker(0.45f));
    g.fillRect(logoBounds);
    g.setColour(controlOutlineColour().withAlpha(0.55f));
    g.drawRect(logoBounds, 1);
    g.setColour(textPrimaryColour());
    g.setFont(24.0f);
    g.drawText("DC", logoBounds, juce::Justification::centred, false);

    g.setColour(controlOutlineColour().withAlpha(0.32f));
    g.drawRect(presetAreaBounds, 1);

    g.setColour(controlOutlineColour().withAlpha(0.32f));
    for(const auto& bounds : overviewTopMetricBounds) {
        if(! bounds.isEmpty()) {
            g.drawRect(bounds, 1);
        }
    }
    for(const auto& bounds : overviewStageBounds) {
        if(! bounds.isEmpty()) {
            g.drawRect(bounds, 1);
        }
    }

    const auto statusBounds = statusLabel.getBounds().toFloat();
    if(statusBounds.getWidth() > 0.0f && statusBounds.getHeight() > 0.0f) {
        g.setColour(statusColour.withAlpha(0.22f));
        g.fillRect(statusBounds);
        g.setColour(statusColour.withAlpha(0.9f));
        g.drawRect(statusBounds, 1.0f);
    }

    drawComparisonLane(g,
                       phaseAssistComparisonBounds,
                       smoothedPhaseAssistBeforeCorrelation,
                       smoothedPhaseAssistAfterCorrelation,
                       phaseAssistComparisonAvailable,
                       accentGreenColour());
    drawComparisonLane(g,
                       adaptiveFirComparisonBounds,
                       smoothedAdaptiveFirBeforeCorrelation,
                       smoothedAdaptiveFirAfterCorrelation,
                       adaptiveFirComparisonAvailable,
                       accentTealColour());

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
                       adaptiveTelemetryActive ? accentTealColour() : accentNeutralColour());
        drawMetricChip(g,
                       settledBounds,
                       juce::translate("Settled"),
                       adaptiveTelemetryActive ? juce::String(smoothedAdaptiveFirSettledProgress * 100.0, 0) + "%"
                                               : juce::String("--"),
                       adaptiveTelemetryActive ? smoothedAdaptiveFirSettledProgress : 0.0,
                       adaptiveTelemetryActive ? accentGreenColour() : accentNeutralColour());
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
            g.setColour(controlBackgroundColour());
            fillRoundedRectangleSafe(g, trackBounds, trackBounds.getHeight() * 0.5f);

            g.setColour(controlOutlineColour().withAlpha(0.42f));
            drawRoundedRectangleSafe(g, trackBounds.reduced(0.5f), trackBounds.getHeight() * 0.5f, 1.0f);
        }

        g.setColour(textSecondaryColour().withAlpha(0.4f));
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
        const auto indicatorColour = correlationEstimateAvailable ? correlationMeterColour : accentNeutralColour();
        g.setColour(indicatorColour);
        g.fillEllipse(
            indicatorX - indicatorRadius, indicatorY - indicatorRadius, indicatorRadius * 2.0f, indicatorRadius * 2.0f);
        g.setColour(textPrimaryColour().withAlpha(0.82f));
        g.drawEllipse(indicatorX - indicatorRadius,
                      indicatorY - indicatorRadius,
                      indicatorRadius * 2.0f,
                      indicatorRadius * 2.0f,
                      1.2f);

        g.setColour(textSecondaryColour());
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

    static constexpr std::array<const char*, 11> channelHeaders {"",
                                                                 "Channel",
                                                                 "",
                                                                 "Lag / Status",
                                                                 "Target Comp.",
                                                                 "Applied Comp.",
                                                                 "Input",
                                                                 "Output",
                                                                 "Confidence",
                                                                 "Polarity",
                                                                 "Correlation"};

    g.setColour(textSecondaryColour());
    g.setFont(12.0f);
    for(size_t index = 0; index < channelHeaderColumnBounds.size(); ++index) {
        const auto headerCell = channelHeaderColumnBounds[index];
        if(headerCell.isEmpty()) {
            continue;
        }

        g.drawText(juce::translate(channelHeaders[index]),
                   headerCell,
                   index >= 3 ? juce::Justification::centred : juce::Justification::centredLeft,
                   false);
    }
}

void AudioPluginAudioProcessorEditor::paintChannelArea(juce::Graphics& g)
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        if(channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto rowBounds = channelCardBounds[static_cast<size_t>(channel)];
        g.setColour(channel % 2 == 0 ? rowBackgroundColour() : rowAlternateBackgroundColour());
        g.fillRect(rowBounds);
        g.setColour(controlOutlineColour().withAlpha(0.32f));
        g.drawRect(rowBounds, 1);

        drawCorrelationMeter(g,
                             channelCorrelationMeterBounds[static_cast<size_t>(channel)],
                             smoothedChannelCorrelations[static_cast<size_t>(channel)],
                             channelCorrelationAvailable[static_cast<size_t>(channel)],
                             channelCorrelationColours[static_cast<size_t>(channel)]);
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

    auto bounds = getLocalBounds();
    phaseAssistComparisonBounds = {};
    adaptiveFirComparisonBounds = {};
    adaptiveFirTelemetryBounds = {};
    correlationMeterBounds = {};
    channelSectionBounds = {};
    channelTableHeaderBounds = {};
    overviewTopMetricBounds.fill({});
    overviewStageBounds.fill({});
    channelHeaderColumnBounds.fill({});

    headerBounds = bounds.removeFromTop(82);
    controlsCardBounds = bounds.removeFromLeft(324);
    overviewCardBounds = bounds.removeFromTop(236);
    channelSectionBounds = bounds;
    channelTableHeaderBounds = channelSectionBounds.removeFromTop(34);
    channelViewport.setBounds(channelSectionBounds);

    auto headerArea = headerBounds.reduced(16, 12);
    auto logoLane = headerArea.removeFromLeft(52);
    logoBounds = juce::Rectangle<int>(logoLane.getX(), logoLane.getCentreY() - 20, 40, 40);
    headerArea.removeFromLeft(12);
    auto titleArea = headerArea.removeFromLeft(std::min(424, headerArea.getWidth()));
    titleLabel.setBounds(titleArea.removeFromTop(30));
    subtitleLabel.setBounds(titleArea.removeFromTop(18));

    presetAreaBounds = headerArea;
    auto presetInner = presetAreaBounds.reduced(0, 4);
    presetHeaderLabel.setBounds(presetInner.removeFromTop(14));
    presetInner.removeFromTop(8);
    auto presetRow = presetInner.removeFromTop(28).removeFromRight(298);
    presetNextButton.setBounds(presetRow.removeFromRight(28));
    presetRow.removeFromRight(6);
    presetPreviousButton.setBounds(presetRow.removeFromRight(28));
    presetRow.removeFromRight(6);
    presetBox.setBounds(presetRow);

    const auto visibleChannelCount = getVisibleChannelCount();

    for(auto& channelBounds : channelCardBounds) {
        channelBounds = {};
    }
    for(auto& meterBounds : channelCorrelationMeterBounds) {
        meterBounds = {};
    }

    auto controlsBounds = controlsCardBounds.reduced(16, 14);
    const auto layoutStackedRow = [&controlsBounds](juce::Label& label, juce::Component& component, int controlHeight) {
        auto row = controlsBounds.removeFromTop(44);
        label.setBounds(row.removeFromTop(16));
        row.removeFromTop(4);
        component.setBounds(row.removeFromTop(controlHeight));
        controlsBounds.removeFromTop(6);
    };
    const auto layoutInlineRow =
        [&controlsBounds](juce::Label& label, juce::Component& component, int controlWidth, int rowHeight = 48) {
            auto row = controlsBounds.removeFromTop(rowHeight);
            auto controlBounds = row.removeFromRight(std::min(controlWidth, row.getWidth()));
            row.removeFromRight(10);
            label.setBounds(row);
            component.setBounds(controlBounds);
            controlsBounds.removeFromTop(4);
        };

    controlsHeaderLabel.setBounds(controlsBounds.removeFromTop(26));
    controlsBounds.removeFromTop(10);
    compensationToggle.setBounds(controlsBounds.removeFromTop(24));
    controlsBounds.removeFromTop(10);
    layoutStackedRow(referenceChannelLabel, referenceChannelBox, 28);
    layoutStackedRow(analysisWindowLabel, analysisWindowBox, 28);
    layoutStackedRow(maxRangeLabel, maxRangeValueLabel, 26);
    layoutInlineRow(analysisThresholdLabel, analysisThresholdSlider, 182, 50);
    layoutInlineRow(minimumConfidenceLabel, minimumConfidenceSlider, 182, 50);
    minimumConfidenceGuideLabel.setBounds(controlsBounds.removeFromTop(14));
    controlsBounds.removeFromTop(6);
    layoutInlineRow(framesPerSecondLabel, framesPerSecondBox, 168, 28);
    layoutInlineRow(phaseAssistLabel, phaseAssistBox, 168, 28);
    layoutInlineRow(adaptiveFirModeLabel, adaptiveFirModeBox, 168, 28);
    layoutInlineRow(adaptiveFirTapsLabel, adaptiveFirTapsBox, 168, 28);
    layoutInlineRow(adaptiveFirMixLabel, adaptiveFirMixSlider, 182, 50);
    layoutInlineRow(adaptiveFirIntensityLabel, adaptiveFirIntensitySlider, 182, 50);
    controlsBounds.removeFromTop(4);
    helpHeaderLabel.setBounds(controlsBounds.removeFromTop(18));
    controlsBounds.removeFromTop(6);
    auto guideButtonBounds = controlsBounds.removeFromBottom(30);
    helpValueLabel.setBounds(controlsBounds);
    openUserGuideButton.setBounds(guideButtonBounds);

    auto overviewBounds = overviewCardBounds.reduced(16, 14);
    overviewHeaderLabel.setBounds(overviewBounds.removeFromTop(22));
    overviewBounds.removeFromTop(10);

    auto metricsRowBounds = overviewBounds.removeFromTop(96);
    overviewTopMetricBounds = splitHorizontalByWeights(metricsRowBounds, std::array<int, 6> {14, 16, 14, 20, 15, 21});
    overviewBounds.removeFromTop(10);
    overviewStageBounds = splitHorizontalByWeights(overviewBounds, std::array<int, 2> {1, 1});

    {
        auto cell = overviewTopMetricBounds[0].reduced(10, 8);
        statusTitleLabel.setBounds(cell.removeFromTop(18));
        cell.removeFromTop(10);
        statusLabel.setBounds(cell.removeFromTop(30));
    }
    {
        auto cell = overviewTopMetricBounds[1].reduced(10, 8);
        addedDelayTitleLabel.setBounds(cell.removeFromTop(18));
        cell.removeFromTop(6);
        addedDelayValueLabel.setBounds(cell);
    }
    {
        auto cell = overviewTopMetricBounds[2].reduced(10, 8);
        outputSkewTitleLabel.setBounds(cell.removeFromTop(18));
        cell.removeFromTop(6);
        outputSkewValueLabel.setBounds(cell);
    }
    {
        auto cell = overviewTopMetricBounds[3].reduced(10, 8);
        polarityStateTitleLabel.setBounds(cell.removeFromTop(18));
        cell.removeFromTop(6);
        polarityStateValueLabel.setBounds(cell);
    }
    {
        auto cell = overviewTopMetricBounds[4].reduced(10, 8);
        weakestPathTitleLabel.setBounds(cell.removeFromTop(18));
        cell.removeFromTop(6);
        weakestPathValueLabel.setBounds(cell);
    }
    {
        auto cell = overviewTopMetricBounds[5].reduced(10, 8);
        auto headerRow = cell.removeFromTop(18);
        correlationValueLabel.setBounds(headerRow.removeFromRight(56));
        headerRow.removeFromRight(8);
        correlationTitleLabel.setBounds(headerRow);
        cell.removeFromTop(12);
        correlationMeterBounds = cell.removeFromTop(24);
    }

    {
        auto stage = overviewStageBounds[0].reduced(10, 8);
        analysisStateTitleLabel.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        analysisStateValueLabel.setBounds(stage.removeFromTop(36));
        stage.removeFromTop(10);
        phaseAssistComparisonBounds = stage.removeFromTop(20);
    }
    {
        auto stage = overviewStageBounds[1].reduced(10, 8);
        sampleRateTitleLabel.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        sampleRateValueLabel.setBounds(stage.removeFromTop(36));
        stage.removeFromTop(10);
        adaptiveFirComparisonBounds = stage.removeFromTop(20);
        stage.removeFromTop(8);
        adaptiveFirTelemetryBounds = stage.removeFromTop(24);
    }

    constexpr std::array<int, 11> channelColumnWeights {4, 22, 10, 18, 10, 10, 8, 8, 9, 7, 14};
    const auto channelHeaderInner = channelTableHeaderBounds.reduced(10, 6);
    channelHeaderColumnBounds = splitHorizontalByWeights(channelHeaderInner, channelColumnWeights);

    constexpr int channelGap = 6;
    constexpr int channelCardHeight = 114;
    const auto channelViewportWidth =
        std::max(1, channelViewport.getWidth() - channelViewport.getScrollBarThickness() - 2);
    auto nextChannelY = 0;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto isVisible = channel < visibleChannelCount;
        setChannelCardVisible(channel, isVisible);

        if(! isVisible) {
            continue;
        }

        channelCardBounds[static_cast<size_t>(channel)] =
            juce::Rectangle<int>(0, nextChannelY, channelViewportWidth, channelCardHeight);
        nextChannelY += channelCardHeight + channelGap;
    }

    const auto channelContentHeight = std::max(channelViewport.getHeight(), std::max(0, nextChannelY - channelGap));
    if(channelViewportContent != nullptr) {
        channelViewportContent->setBounds(0, 0, channelViewportWidth, channelContentHeight);
    }

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = {};

        if(channel >= visibleChannelCount || channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto rowBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(8, 8);
        auto columns = splitHorizontalByWeights(rowBounds, channelColumnWeights);

        channelNumberLabels[static_cast<size_t>(channel)].setBounds(columns[0].reduced(2, 4));

        auto channelBounds = columns[1].reduced(4, 6);
        auto channelHeaderRow = channelBounds.removeFromTop(22);
        channelTitleLabels[static_cast<size_t>(channel)].setBounds(channelHeaderRow);
        channelBounds.removeFromTop(3);
        channelRoleLabels[static_cast<size_t>(channel)].setBounds(channelBounds.removeFromTop(16));
        channelBounds.removeFromTop(4);
        auto alignBounds = channelBounds.removeFromTop(20);
        channelAlignmentButtons[static_cast<size_t>(channel)].setBounds(alignBounds.removeFromLeft(64));

        auto gainBounds = columns[2].reduced(2, 6);
        channelGainLabels[static_cast<size_t>(channel)].setBounds(gainBounds.removeFromTop(14));
        gainBounds.removeFromTop(4);
        const auto gainKnobSize = std::min(gainBounds.getWidth(), gainBounds.getHeight());
        channelGainSliders[static_cast<size_t>(channel)].setBounds(juce::Rectangle<int>(
            gainBounds.getCentreX() - (gainKnobSize / 2), gainBounds.getY(), gainKnobSize, gainKnobSize));

        lagValueLabels[static_cast<size_t>(channel)].setBounds(columns[3].reduced(6, 8));
        targetDelayValueLabels[static_cast<size_t>(channel)].setBounds(columns[4].reduced(6, 10));

        auto appliedBounds = columns[5].reduced(6, 10);
        appliedDelayValueLabels[static_cast<size_t>(channel)].setBounds(appliedBounds);

        auto inputBounds = columns[6].reduced(6, 6);
        inputLevelValueLabels[static_cast<size_t>(channel)].setBounds(inputBounds.removeFromTop(16));
        inputBounds.removeFromTop(6);
        const auto inputMeterWidth = std::min(channelMeterWidth, inputBounds.getWidth());
        inputLevelBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(inputBounds.getCentreX() - (inputMeterWidth / 2),
                                 inputBounds.getY(),
                                 inputMeterWidth,
                                 std::max(24, inputBounds.getHeight())));

        auto outputBounds = columns[7].reduced(6, 6);
        outputLevelValueLabels[static_cast<size_t>(channel)].setBounds(outputBounds.removeFromTop(16));
        outputBounds.removeFromTop(6);
        const auto outputMeterWidth = std::min(channelMeterWidth, outputBounds.getWidth());
        outputLevelBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(outputBounds.getCentreX() - (outputMeterWidth / 2),
                                 outputBounds.getY(),
                                 outputMeterWidth,
                                 std::max(24, outputBounds.getHeight())));

        auto confidenceBounds = columns[8].reduced(6, 6);
        confidenceValueLabels[static_cast<size_t>(channel)].setBounds(confidenceBounds.removeFromTop(16));
        confidenceBounds.removeFromTop(6);
        const auto confidenceMeterWidth = std::min(channelMeterWidth, confidenceBounds.getWidth());
        confidenceBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(confidenceBounds.getCentreX() - (confidenceMeterWidth / 2),
                                 confidenceBounds.getY(),
                                 confidenceMeterWidth,
                                 std::max(24, confidenceBounds.getHeight())));

        auto polarityBounds = columns[9].reduced(6, 6);
        polarityValueLabels[static_cast<size_t>(channel)].setBounds(polarityBounds.removeFromTop(16));
        polarityBounds.removeFromTop(8);
        const auto polarityButtonSize =
            std::min(channelPolarityButtonSize, std::min(polarityBounds.getWidth(), polarityBounds.getHeight()));
        polarityInvertButtons[static_cast<size_t>(channel)].setBounds(
            juce::Rectangle<int>(polarityBounds.getCentreX() - (polarityButtonSize / 2),
                                 polarityBounds.getY(),
                                 polarityButtonSize,
                                 polarityButtonSize));

        auto correlationBounds = columns[10].reduced(6, 6);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setBounds(correlationBounds.removeFromTop(16));
        correlationBounds.removeFromTop(8);
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = correlationBounds.removeFromTop(18);
    }

    if(channelViewportContent != nullptr) {
        channelViewportContent->repaint();
    }
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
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

void AudioPluginAudioProcessorEditor::mouseWheelMove(const juce::MouseEvent& event,
                                                     const juce::MouseWheelDetails& wheel)
{
    if(channelViewportContent == nullptr) {
        return;
    }

    auto* eventComponent = event.eventComponent;
    if(eventComponent == nullptr || eventComponent == &channelViewport) {
        return;
    }

    if(eventComponent == channelViewportContent.get() || channelViewportContent->isParentOf(eventComponent)) {
        channelViewport.useMouseWheelMoveIfNeeded(event, wheel);
    }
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
    slider.setColour(juce::Slider::thumbColourId, textPrimaryColour());
    slider.setColour(juce::Slider::trackColourId, accentTealColour());
    slider.setColour(juce::Slider::backgroundColourId, controlBackgroundColour());
    slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panelBackgroundColour());
    slider.setColour(juce::Slider::textBoxOutlineColourId, controlOutlineColour());
}

void AudioPluginAudioProcessorEditor::configureKnobSlider(juce::Slider& slider,
                                                          const juce::String& suffix,
                                                          int textBoxWidth)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, textBoxWidth, 22);
    slider.setTextValueSuffix(suffix);
    slider.setTextBoxIsEditable(false);
    slider.setScrollWheelEnabled(false);
    slider.setMouseDragSensitivity(220);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
    slider.setColour(juce::Slider::thumbColourId, textPrimaryColour());
    slider.setColour(juce::Slider::rotarySliderFillColourId, accentTealColour());
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, controlBackgroundColour());
    slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panelBackgroundColour());
    slider.setColour(juce::Slider::textBoxOutlineColourId, controlOutlineColour());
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
    channelGainLabels[index].setVisible(shouldBeVisible);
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
    const auto formatCompactMilliseconds = [](float samples, float sampleRate, int decimals = 2) {
        const auto milliseconds = sampleRate > 0.0f ? (1000.0f * samples / sampleRate) : 0.0f;
        return juce::String(milliseconds, decimals) + " ms";
    };
    const auto formatCompactMeterValue = [this](double meterProgress) {
        const auto fullText = formatMeterLevel(meterProgress);
        return fullText.replace(" dBFS", " dB");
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
    const auto titleColour = textPrimaryColour();
    const auto valueColour = textSecondaryColour();
    const auto mutedColour = accentNeutralColour();
    const auto dimmedColour = textMutedColour();
    const auto goodColour = accentGreenColour();
    const auto focusColour = accentTealColour();
    const auto warningColour = accentAmberColour();
    const auto errorColour = accentRedColour();

    const auto confidenceFloorColour = getConfidenceFloorColour(minimumConfidence);
    minimumConfidenceSlider.setColour(juce::Slider::trackColourId, confidenceFloorColour);
    minimumConfidenceSlider.setColour(juce::Slider::thumbColourId, confidenceFloorColour.brighter(0.35f));

    juce::String polarityStateText {tr("Waiting for estimate")};
    auto polarityStateColour = textSecondaryColour();
    auto correlationText = juce::String("--");
    auto weakestPathText = juce::String("--");
    juce::String adaptiveFirText {tr("Off")};

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto activeInLayout = channel < inputChannelCount;
        const auto storedAlignmentEnabled = processorRef.isChannelAlignmentEnabled(channel);
        const auto allowSelection = activeInLayout && (storedAlignmentEnabled || channel == referenceChannel);
        referenceChannelBox.setItemEnabled(channel + 1, allowSelection);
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
            inputLevelProgress[static_cast<size_t>(channel)] = 0.0;
            outputLevelProgress[static_cast<size_t>(channel)] = 0.0;
            confidenceProgress[static_cast<size_t>(channel)] = 0.0;
            delayProgress[static_cast<size_t>(channel)] = 0.0;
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

        inputLevelProgress[index] = smoothVisualProgress(inputLevelProgress[index], meterInputTarget, 0.16, 0.045);
        outputLevelProgress[index] = smoothVisualProgress(outputLevelProgress[index], meterOutputTarget, 0.16, 0.045);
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

        delayProgress[index] =
            effectiveAlignmentEnabled && maxDelaySamples > 0
                ? juce::jlimit(0.0, 1.0, static_cast<double>(appliedDelay) / static_cast<double>(maxDelaySamples))
                : 0.0;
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
        } else if(weakestLabel.length() > 14) {
            weakestLabel = weakestLabel.substring(0, 14).trimEnd() + "...";
        }

        weakestPathText = weakestLabel + " | " + juce::String(weakestMeasuredCorrelation, 2);
    }

    if(! compensationEnabled) {
        statusLabel.setText(tr("Bypassed"), juce::dontSendNotification);
        statusColour = mutedColour;
    } else if(measuredChannelCount <= 0) {
        statusLabel.setText(tr("Need path"), juce::dontSendNotification);
        statusColour = errorColour;
    } else if(! analysisPrimed) {
        statusLabel.setText(tr("Listening"), juce::dontSendNotification);
        statusColour = focusColour;
    } else if(! anySignal) {
        statusLabel.setText(tr("Need signal"), juce::dontSendNotification);
        statusColour = errorColour;
    } else if(! anyAcceptedEstimate) {
        statusLabel.setText(tr("Ambiguous"), juce::dontSendNotification);
        statusColour = warningColour;
    } else if(alignmentError <= 0.5f) {
        statusLabel.setText(tr("Locked"), juce::dontSendNotification);
        statusColour = goodColour;
    } else {
        statusLabel.setText(tr("Adjusting"), juce::dontSendNotification);
        statusColour = focusColour;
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
    weakestPathValueLabel.setText(weakestPathText, juce::dontSendNotification);
    correlationValueLabel.setText(correlationText, juce::dontSendNotification);
    correlationValueLabel.setColour(juce::Label::textColourId,
                                    correlationEstimateAvailable ? correlationMeterColour : accentNeutralColour());
    maxRangeValueLabel.setText(formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0),
                               juce::dontSendNotification);

    repaint();
}
} // namespace didi_compensate
