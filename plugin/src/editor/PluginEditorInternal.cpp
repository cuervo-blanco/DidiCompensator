#include "PluginEditorInternal.h"

#include "DidiCompensate/PluginEditor.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>

namespace didi_compensate::plugin_editor {
namespace {
    AppearanceMode currentAppearanceMode = AppearanceMode::dark;

    const juce::Image& getLightHeaderLogoImage()
    {
        static const auto logoImage = juce::ImageCache::getFromMemory(BinaryData::DidiCompensate_Logo_002_png,
                                                                      BinaryData::DidiCompensate_Logo_002_pngSize);
        return logoImage;
    }

    const juce::Image& getDarkHeaderLogoImage()
    {
        static const auto logoImage = juce::ImageCache::getFromMemory(
            BinaryData::DidiCompensate_Logo_002_dark_mode_png, BinaryData::DidiCompensate_Logo_002_dark_mode_pngSize);
        return logoImage;
    }
} // namespace

void setCurrentAppearanceMode(AppearanceMode mode) noexcept
{
    currentAppearanceMode = mode;
}

AppearanceMode getCurrentAppearanceMode() noexcept
{
    return currentAppearanceMode;
}

ResolvedAppearance resolveAppearanceMode(AppearanceMode mode) noexcept
{
    switch(mode) {
        case AppearanceMode::system:
            return juce::Desktop::getInstance().isDarkModeActive() ? ResolvedAppearance::dark
                                                                   : ResolvedAppearance::light;
        case AppearanceMode::light:
            return ResolvedAppearance::light;
        case AppearanceMode::dark:
        default:
            return ResolvedAppearance::dark;
    }
}

bool useDarkAppearance() noexcept
{
    return resolveAppearanceMode(currentAppearanceMode) == ResolvedAppearance::dark;
}

juce::Colour appBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x12, 0x15, 0x17) : juce::Colour::fromRGB(0xF4, 0xF6, 0xF6);
}

juce::Colour panelBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B) : juce::Colour::fromRGB(0xEB, 0xEE, 0xEE);
}

juce::Colour surfaceBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x20, 0x26, 0x2A) : juce::Colour::fromRGB(0xE1, 0xE5, 0xE5);
}

juce::Colour raisedSectionColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2E, 0x36, 0x3A) : juce::Colour::fromRGB(0xCD, 0xD3, 0xD5);
}

juce::Colour controlOutlineColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x42, 0x4B, 0x50) : juce::Colour::fromRGB(0x97, 0xA0, 0xA5);
}

juce::Colour textPrimaryColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xE1, 0xE5, 0xE5) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

juce::Colour textSecondaryColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xAE, 0xB6, 0xB8) : juce::Colour::fromRGB(0x47, 0x50, 0x55);
}

juce::Colour disabledTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70) : juce::Colour::fromRGB(0x90, 0x97, 0x9B);
}

juce::Colour textMutedColour()
{
    return disabledTextColour();
}

juce::Colour accentPurpleColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x68, 0x2F, 0xB1) : juce::Colour::fromRGB(0x7C, 0x63, 0xFF);
}

juce::Colour accentTealColour()
{
    return accentPurpleColour();
}

juce::Colour accentGreenColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x39, 0xBC, 0x58) : juce::Colour::fromRGB(0x16, 0xB3, 0x46);
}

juce::Colour accentAmberColour()
{
    return juce::Colour::fromRGB(0xE9, 0xC1, 0x45);
}

juce::Colour accentRedColour()
{
    return juce::Colour::fromRGB(0xD8, 0x2F, 0x2F);
}

juce::Colour accentNeutralColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x62, 0x6B, 0x70) : juce::Colour::fromRGB(0x7C, 0x85, 0x8A);
}

juce::Colour buttonBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x25, 0x2C, 0x30) : juce::Colour::fromRGB(0xF5, 0xF7, 0xF7);
}

juce::Colour buttonBorderColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49) : juce::Colour::fromRGB(0xA0, 0xA9, 0xAE);
}

juce::Colour buttonHoverColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x30, 0x39, 0x3E) : juce::Colour::fromRGB(0xE8, 0xEC, 0xEC);
}

juce::Colour buttonPressedColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x14, 0x15) : juce::Colour::fromRGB(0xD7, 0xDD, 0xDE);
}

juce::Colour buttonActiveBackgroundColour()
{
    return useDarkAppearance() ? accentPurpleColour() : juce::Colour::fromRGB(0x6E, 0x58, 0xF4);
}

juce::Colour buttonActiveTextColour()
{
    return juce::Colour::fromRGB(0xF0, 0xF5, 0xF5);
}

juce::Colour fieldBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23) : juce::Colour::fromRGB(0xFA, 0xFA, 0xFA);
}

juce::Colour fieldBorderColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x35, 0x40, 0x45) : juce::Colour::fromRGB(0x94, 0x9D, 0xA2);
}

juce::Colour fieldFocusedBorderColour()
{
    return useDarkAppearance() ? accentPurpleColour() : juce::Colour::fromRGB(0x87, 0x73, 0xFF);
}

const juce::Image& getHeaderLogoImage()
{
    return useDarkAppearance() ? getDarkHeaderLogoImage() : getLightHeaderLogoImage();
}

juce::Colour placeholderTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x73, 0x7D, 0x82) : juce::Colour::fromRGB(0x7A, 0x84, 0x8A);
}

juce::Colour knobBodyColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x00, 0x00, 0x00) : juce::Colour::fromRGB(0xFF, 0xFF, 0xFF);
}

juce::Colour knobInnerFaceColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2B, 0x31, 0x35) : juce::Colour::fromRGB(0xF3, 0xF5, 0xF5);
}

juce::Colour knobHighlightColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x74, 0x7B, 0x80) : juce::Colour::fromRGB(0xC4, 0xCB, 0xCE);
}

juce::Colour knobPointerColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xC7, 0xD0, 0xD0) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

juce::Colour knobInactiveArcColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x3A, 0x44, 0x49) : juce::Colour::fromRGB(0xAE, 0xB6, 0xB8);
}

juce::Colour knobActiveArcColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xD9, 0xDD, 0xDF) : juce::Colour::fromRGB(0x12, 0x15, 0x17);
}

juce::Colour meterBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x15, 0x19, 0x1B) : juce::Colour::fromRGB(0xF0, 0xF3, 0xF3);
}

juce::Colour meterOutlineColour()
{
    return useDarkAppearance() ? appBackgroundColour() : juce::Colour::fromRGB(0xD4, 0xDA, 0xDB);
}

juce::Colour meterGridColour()
{
    return useDarkAppearance() ? appBackgroundColour() : juce::Colour::fromRGB(0xD5, 0xDC, 0xDD);
}

juce::Colour meterGreenColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x35, 0xB8, 0x55) : juce::Colour::fromRGB(0x18, 0xC0, 0x4C);
}

juce::Colour meterYellowColour()
{
    return juce::Colour::fromRGB(0xD8, 0xB7, 0x43);
}

juce::Colour meterRedColour()
{
    return juce::Colour::fromRGB(0xD6, 0x21, 0x28);
}

juce::Colour confidenceMeterColour()
{
    return juce::Colour::fromRGB(0xC6, 0x9C, 0x58);
}

juce::Colour peakMarkerColour()
{
    return juce::Colour::fromRGB(0xD6, 0xDC, 0xDC);
}

juce::Colour correlationMidColour()
{
    return juce::Colour::fromRGB(0x62, 0x6B, 0x70);
}

juce::Colour listeningBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1B, 0x20, 0x23) : juce::Colour::fromRGB(0xEC, 0xE8, 0xFF);
}

juce::Colour listeningTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xA9, 0xB6, 0xD7) : juce::Colour::fromRGB(0x2B, 0x49, 0xD7);
}

juce::Colour lockedBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x10, 0x24, 0x18) : juce::Colour::fromRGB(0xD9, 0xFA, 0xE2);
}

juce::Colour lockedBorderColour()
{
    return juce::Colour::fromRGB(0x4C, 0x83, 0x61);
}

juce::Colour lockedTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xC9, 0xF1, 0xCF) : juce::Colour::fromRGB(0x0D, 0x8F, 0x35);
}

juce::Colour warningBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2A, 0x25, 0x14) : juce::Colour::fromRGB(0xFF, 0xF1, 0xC8);
}

juce::Colour warningBorderColour()
{
    return juce::Colour::fromRGB(0x8A, 0x74, 0x40);
}

juce::Colour warningTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xF0, 0xE0, 0xA1) : juce::Colour::fromRGB(0xA7, 0x73, 0x00);
}

juce::Colour errorBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x2A, 0x15, 0x15) : juce::Colour::fromRGB(0xFF, 0xE0, 0xDF);
}

juce::Colour errorBorderColour()
{
    return juce::Colour::fromRGB(0x8B, 0x52, 0x52);
}

juce::Colour errorTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0xF0, 0xB9, 0xB9) : juce::Colour::fromRGB(0xBC, 0x1F, 0x28);
}

juce::Colour bypassedBackgroundColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x1A, 0x1E, 0x20) : juce::Colour::fromRGB(0xE8, 0xEC, 0xEE);
}

juce::Colour bypassedTextColour()
{
    return useDarkAppearance() ? juce::Colour::fromRGB(0x78, 0x82, 0x87) : juce::Colour::fromRGB(0x7A, 0x84, 0x89);
}

EditorDimensions getEditorDimensionsForChannelCount(int visibleChannelCount) noexcept
{
    juce::ignoreUnused(visibleChannelCount);
    return EditorDimensions {1100, 650};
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

    const auto clampedCorrelation = juce::jlimit(-1.0f, 1.0f, correlation);
    if(clampedCorrelation >= 0.0f) {
        return accentNeutralColour().interpolatedWith(meterGreenColour(), clampedCorrelation);
    }

    return accentNeutralColour().interpolatedWith(meterRedColour(), std::abs(clampedCorrelation));
}

juce::Colour getConfidenceFloorColour(double value) noexcept
{
    if(value < 0.25) {
        return confidenceMeterColour().darker(0.3f);
    }

    if(value < 0.60) {
        return confidenceMeterColour();
    }

    return accentAmberColour().brighter(0.08f);
}

double levelToMeterProgress(float rms) noexcept
{
    const auto decibels = juce::Decibels::gainToDecibels(std::max(rms, 1.0e-6f), static_cast<float>(meterFloorDb));
    return juce::jmap(static_cast<double>(decibels), meterFloorDb, 0.0, 0.0, 1.0);
}

double
    smoothVisualProgress(double currentValue, double targetValue, double riseSmoothing, double fallSmoothing) noexcept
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
    if(key == "help.appearance") {
        return TRANS("Switches between dark and light appearance for this plugin instance. The selected mode is "
                     "saved with the plugin state and presets.");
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
                     "if you care about monitoring delay or frame offset to picture. Click the readout to cycle "
                     "between samples, milliseconds, and frames.");
    }
    if(key == "help.outputSkew") {
        return TRANS("Residual mismatch after processing. Lower is better. If compensation is working well, this "
                     "should settle near zero. Click the readout to cycle between samples, milliseconds, and "
                     "frames.");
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
        available
            ? juce::jmap(juce::jlimit(-1.0f, 1.0f, afterValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
            : centerX;

    g.setColour(meterBackgroundColour());
    g.fillRect(trackBounds);
    g.setColour(controlOutlineColour().withAlpha(0.45f));
    g.drawRect(trackBounds, 1.0f);
    g.setColour(textSecondaryColour().withAlpha(0.35f));
    g.drawLine(centerX, trackBounds.getY(), centerX, trackBounds.getBottom(), 1.0f);

    if(available) {
        auto fillBounds = trackBounds.reduced(1.0f, 3.0f);
        fillBounds.setLeft(std::min(beforeX, afterX));
        fillBounds.setRight(std::max(beforeX, afterX));

        if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
            g.setColour(accentColour.withAlpha(0.24f));
            g.fillRect(fillBounds);
        }
    }

    constexpr auto beforeRadius = 4.2f;
    constexpr auto afterRadius = 5.3f;
    g.setColour(available ? textSecondaryColour() : textMutedColour());
    g.fillEllipse(
        beforeX - beforeRadius, trackBounds.getCentreY() - beforeRadius, beforeRadius * 2.0f, beforeRadius * 2.0f);
    g.setColour(available ? accentColour : accentNeutralColour());
    g.fillEllipse(afterX - afterRadius, trackBounds.getCentreY() - afterRadius, afterRadius * 2.0f, afterRadius * 2.0f);
}

void drawStageComparisonReadout(juce::Graphics& g,
                                juce::Rectangle<int> bounds,
                                float beforeValue,
                                float afterValue,
                                bool available,
                                juce::Colour afterColour)
{
    if(bounds.isEmpty()) {
        return;
    }

    auto labelRow = bounds.removeFromTop(16);
    auto valueRow = bounds.removeFromTop(30);
    constexpr int arrowWidth = 28;
    const auto columnWidth = std::max(1, (labelRow.getWidth() - arrowWidth) / 2);

    auto beforeLabelBounds = labelRow.removeFromLeft(columnWidth);
    labelRow.removeFromLeft(arrowWidth);
    auto afterLabelBounds = labelRow;

    auto beforeValueBounds = valueRow.removeFromLeft(columnWidth);
    auto arrowValueBounds = valueRow.removeFromLeft(arrowWidth);
    auto afterValueBounds = valueRow;

    g.setColour(textSecondaryColour());
    g.setFont(11.0f);
    g.drawText(juce::translate("Before"), beforeLabelBounds, juce::Justification::centred, false);
    g.drawText(juce::translate("After"), afterLabelBounds, juce::Justification::centred, false);

    g.setColour(textSecondaryColour().withAlpha(0.85f));
    g.setFont(18.0f);
    g.drawText(
        juce::String(juce::CharPointer_UTF8("\xE2\x86\x92")), arrowValueBounds, juce::Justification::centred, false);

    g.setFont(19.0f);
    g.setColour(available ? textPrimaryColour() : disabledTextColour());
    g.drawText(available ? juce::String(beforeValue, 4) : juce::String("--"),
               beforeValueBounds,
               juce::Justification::centred,
               false);
    g.setColour(available ? afterColour : disabledTextColour());
    g.drawText(available ? juce::String(afterValue, 4) : juce::String("--"),
               afterValueBounds,
               juce::Justification::centred,
               false);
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

    g.setColour(meterBackgroundColour());
    g.fillRect(floatBounds);
    g.setColour(controlOutlineColour().withAlpha(0.45f));
    g.drawRect(floatBounds, 1.0f);

    auto fillBounds = floatBounds.reduced(1.0f, 1.0f);
    fillBounds.setWidth(fillBounds.getWidth() * static_cast<float>(juce::jlimit(0.0, 1.0, progress)));
    if(fillBounds.getWidth() > 0.75f && fillBounds.getHeight() > 0.0f) {
        g.setColour(accentColour.withAlpha(0.28f));
        g.fillRect(fillBounds);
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

    g.setColour(appBackgroundColour());
    g.fillRect(bounds);
}

void drawCorrelationMeter(juce::Graphics& g,
                          juce::Rectangle<int> bounds,
                          float displayValue,
                          bool available,
                          juce::Colour markerColour)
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

    juce::ColourGradient gradient(meterRedColour(),
                                  trackBounds.getX(),
                                  trackBounds.getCentreY(),
                                  meterGreenColour(),
                                  trackBounds.getRight(),
                                  trackBounds.getCentreY(),
                                  false);
    gradient.addColour(0.5, correlationMidColour());
    g.setGradientFill(gradient);
    g.fillRect(trackBounds);
    if(! available) {
        g.setColour(appBackgroundColour().withAlpha(0.48f));
        g.fillRect(trackBounds);
    }

    g.setColour(textSecondaryColour().withAlpha(0.35f));
    g.drawLine(centerX, trackBounds.getY() - 1.0f, centerX, trackBounds.getBottom() + 1.0f, 1.2f);

    const auto markerHeight = std::max(trackBounds.getHeight() * 3.0f, trackBounds.getHeight() + 10.0f);
    auto markerBounds =
        juce::Rectangle<float>(indicatorX - 1.0f, trackBounds.getCentreY() - (markerHeight * 0.5f), 2.0f, markerHeight);
    g.setColour(available ? markerColour : disabledTextColour());
    g.fillRect(markerBounds);
}

ChannelViewportContent::ChannelViewportContent(AudioPluginAudioProcessorEditor& ownerIn) : owner(ownerIn)
{
    setOpaque(false);
}

void ChannelViewportContent::paint(juce::Graphics& g)
{
    owner.paintChannelArea(g);
}

ControlsViewportContent::ControlsViewportContent()
{
    setOpaque(false);
}

VerticalMeterComponent::VerticalMeterComponent(double& progressIn, Style styleIn, const bool* clipActiveIn)
    : progress(progressIn), style(styleIn), clipActive(clipActiveIn)
{
    setOpaque(false);
}

void VerticalMeterComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    if(bounds.isEmpty()) {
        return;
    }

    g.setColour(meterBackgroundColour());
    g.fillRect(bounds);
    g.setColour(meterOutlineColour());
    g.drawRect(bounds, 1.0f);

    auto meterBounds = bounds.reduced(2.0f);
    if(meterBounds.isEmpty()) {
        return;
    }

    const auto clampedProgress = static_cast<float>(juce::jlimit(0.0, 1.0, progress));
    auto fillBounds = meterBounds;
    const auto fillHeight = fillBounds.getHeight() * clampedProgress;
    fillBounds.removeFromTop(fillBounds.getHeight() - fillHeight);

    if(fillBounds.getHeight() > 0.0f) {
        if(style == Style::audioLevel) {
            juce::ColourGradient levelGradient(meterRedColour(),
                                               meterBounds.getCentreX(),
                                               meterBounds.getY(),
                                               meterGreenColour(),
                                               meterBounds.getCentreX(),
                                               meterBounds.getBottom(),
                                               false);
            levelGradient.addColour(0.28, meterYellowColour());
            g.setGradientFill(levelGradient);
        } else {
            g.setColour(confidenceMeterColour());
        }

        g.fillRect(fillBounds);
    }

    g.setColour(meterGridColour());
    for(int markerIndex = 1; markerIndex < 20; ++markerIndex) {
        const auto marker = static_cast<float>(markerIndex) / 20.0f;
        const auto y = bounds.getBottom() - (bounds.getHeight() * marker);
        g.drawLine(bounds.getX() + 1.0f, y, bounds.getRight() - 1.0f, y, 0.55f);
    }

    if(style == Style::audioLevel && clampedProgress > 0.0f) {
        const auto peakY = fillBounds.getY();
        g.setColour(peakMarkerColour());
        g.drawHorizontalLine(juce::roundToInt(peakY), bounds.getX() + 1.0f, bounds.getRight() - 1.0f);
    }

    if(style == Style::audioLevel && clipActive != nullptr && *clipActive) {
        auto clipBounds = bounds.toNearestInt().removeFromTop(5).reduced(2, 1).toFloat();
        if(! clipBounds.isEmpty()) {
            g.setColour(meterRedColour().brighter(0.2f));
            g.fillRect(clipBounds);
        }
    }
}

EditorLookAndFeel::EditorLookAndFeel()
{
    setColour(juce::PopupMenu::backgroundColourId, panelBackgroundColour());
    setColour(juce::PopupMenu::textColourId, textPrimaryColour());
    setColour(juce::PopupMenu::highlightedBackgroundColourId, buttonActiveBackgroundColour());
    setColour(juce::PopupMenu::highlightedTextColourId, buttonActiveTextColour());
    setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
    setColour(juce::ComboBox::textColourId, textPrimaryColour());
    setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
    setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
    setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
    setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
    setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
}

void EditorLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                         int x,
                                         int y,
                                         int width,
                                         int height,
                                         float sliderPosProportional,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle,
                                         juce::Slider& slider)
{
    const auto side = static_cast<float>(std::min(width, height));
    auto bounds = juce::Rectangle<float>(static_cast<float>(x) + ((static_cast<float>(width) - side) * 0.5f),
                                         static_cast<float>(y) + ((static_cast<float>(height) - side) * 0.5f),
                                         side,
                                         side)
                      .reduced(4.0f);
    const auto radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const auto innerBounds = bounds.reduced(radius * 0.24f);
    const auto activeArcColour = slider.findColour(juce::Slider::rotarySliderFillColourId);
    const auto inactiveArcColour = slider.findColour(juce::Slider::rotarySliderOutlineColourId);

    g.setColour(knobBodyColour());
    g.fillEllipse(bounds);
    g.setColour(knobInnerFaceColour());
    g.fillEllipse(innerBounds);

    juce::Path innerHighlightArc;
    innerHighlightArc.addCentredArc(innerBounds.getCentreX(),
                                    innerBounds.getCentreY(),
                                    std::max(0.0f, innerBounds.getWidth() * 0.5f - 0.8f),
                                    std::max(0.0f, innerBounds.getHeight() * 0.5f - 0.8f),
                                    0.0f,
                                    juce::MathConstants<float>::pi * 1.16f,
                                    juce::MathConstants<float>::pi * 1.84f,
                                    true);
    g.setColour(knobHighlightColour().brighter(0.18f));
    g.strokePath(innerHighlightArc,
                 juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path inactiveArc;
    inactiveArc.addCentredArc(
        centre.x, centre.y, radius * 0.88f, radius * 0.88f, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(inactiveArcColour);
    g.strokePath(inactiveArc, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path activeArc;
    activeArc.addCentredArc(centre.x, centre.y, radius * 0.88f, radius * 0.88f, 0.0f, rotaryStartAngle, angle, true);
    g.setColour(activeArcColour);
    g.strokePath(activeArc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    const auto pointerLength = innerBounds.getHeight() * 0.43f;
    const auto pointerThickness = 2.1f;
    pointer.addRoundedRectangle(
        -pointerThickness * 0.5f, -pointerLength, pointerThickness, pointerLength, pointerThickness * 0.5f);
    g.setColour(knobPointerColour());
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
}

void EditorLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                             juce::Button& button,
                                             const juce::Colour&,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    auto fill = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
    auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();

    if(! button.isEnabled()) {
        fill = bypassedBackgroundColour();
        border = buttonBorderColour();
    } else if(shouldDrawButtonAsDown) {
        fill = button.getToggleState() ? buttonActiveBackgroundColour().darker(0.16f) : buttonPressedColour();
    } else if(shouldDrawButtonAsHighlighted) {
        fill = button.getToggleState() ? buttonActiveBackgroundColour().brighter(0.08f) : buttonHoverColour();
    }

    g.setColour(fill);
    g.fillRect(bounds);
    g.setColour(border);
    g.drawRect(bounds, 1.0f);
}

void EditorLookAndFeel::drawToggleButton(juce::Graphics& g,
                                         juce::ToggleButton& button,
                                         bool shouldDrawButtonAsHighlighted,
                                         bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds();
    if(button.getComponentID() == "appearance-toggle") {
        auto switchBounds = bounds.toFloat().reduced(0.5f, 2.5f);
        auto fill = fieldBackgroundColour();
        auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();

        if(! button.isEnabled()) {
            fill = bypassedBackgroundColour();
            border = buttonBorderColour();
        } else if(shouldDrawButtonAsDown) {
            fill = fill.darker(0.08f);
        } else if(shouldDrawButtonAsHighlighted) {
            fill = fill.brighter(0.05f);
        }

        const auto radius = switchBounds.getHeight() * 0.5f;
        g.setColour(fill);
        g.fillRoundedRectangle(switchBounds, radius);
        g.setColour(border);
        g.drawRoundedRectangle(switchBounds, radius, 1.0f);

        auto iconBounds = switchBounds.reduced(4.0f, 0.0f);
        auto sunBounds = iconBounds.removeFromLeft(iconBounds.getWidth() * 0.5f);
        auto moonBounds = iconBounds;
        g.setFont(juce::FontOptions(12.0f));
        g.setColour(button.getToggleState() ? buttonActiveBackgroundColour() : textSecondaryColour());
        g.drawText(juce::String(juce::CharPointer_UTF8("\xE2\x98\x80")),
                   sunBounds.toNearestInt(),
                   juce::Justification::centred,
                   false);
        g.setColour(button.getToggleState() ? textSecondaryColour() : buttonActiveBackgroundColour());
        g.drawText(juce::String(juce::CharPointer_UTF8("\xE2\x98\xBE")),
                   moonBounds.toNearestInt(),
                   juce::Justification::centred,
                   false);

        auto knobBounds = switchBounds.reduced(1.5f);
        const auto knobSize = knobBounds.getHeight();
        const auto knobX = button.getToggleState() ? knobBounds.getX() : knobBounds.getRight() - knobSize;
        knobBounds.setX(knobX);
        knobBounds.setWidth(knobSize);
        g.setColour(buttonActiveTextColour());
        g.fillEllipse(knobBounds);
        g.setColour(controlOutlineColour().withAlpha(0.35f));
        g.drawEllipse(knobBounds, 1.0f);
        return;
    }

    const auto renderAsCompactButton = bounds.getWidth() < 108 && button.getComponentID() != "channel-align-switch";
    if(renderAsCompactButton) {
        auto fill = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
        auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();
        auto text = button.getToggleState() ? buttonActiveTextColour() : textPrimaryColour();

        if(! button.isEnabled()) {
            fill = bypassedBackgroundColour();
            border = buttonBorderColour();
            text = disabledTextColour();
        } else if(shouldDrawButtonAsDown) {
            fill = fill.darker(0.15f);
        } else if(shouldDrawButtonAsHighlighted) {
            fill = fill.brighter(0.08f);
        }

        auto compactBounds = bounds.toFloat().reduced(0.5f);
        g.setColour(fill);
        g.fillRoundedRectangle(compactBounds, 5.0f);
        g.setColour(border);
        g.drawRoundedRectangle(compactBounds, 5.0f, 1.0f);
        g.setColour(text);
        g.setFont(juce::FontOptions(12.0f));
        g.drawText(button.getButtonText(), bounds, juce::Justification::centred, false);
        return;
    }

    auto switchBounds = bounds.removeFromLeft(std::min(44, bounds.getWidth())).reduced(0, 2).toFloat();
    bounds.removeFromLeft(8);

    g.setColour(button.isEnabled() ? textPrimaryColour() : disabledTextColour());
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(button.getButtonText(), bounds, juce::Justification::centredLeft, false);

    auto fill = button.getToggleState() ? buttonActiveBackgroundColour() : buttonBackgroundColour();
    auto border = button.getToggleState() ? fieldFocusedBorderColour() : buttonBorderColour();
    auto knob = button.getToggleState() ? buttonActiveTextColour() : accentNeutralColour().brighter(0.24f);

    if(! button.isEnabled()) {
        fill = bypassedBackgroundColour();
        border = buttonBorderColour();
        knob = disabledTextColour();
    } else if(shouldDrawButtonAsDown) {
        fill = fill.darker(0.15f);
    } else if(shouldDrawButtonAsHighlighted) {
        fill = fill.brighter(0.08f);
    }

    const auto radius = switchBounds.getHeight() * 0.5f;
    g.setColour(fill);
    g.fillRoundedRectangle(switchBounds, radius);
    g.setColour(border);
    g.drawRoundedRectangle(switchBounds, radius, 1.0f);

    auto knobBounds = switchBounds.reduced(1.0f);
    const auto knobSize = knobBounds.getHeight();
    const auto knobX = button.getToggleState() ? knobBounds.getRight() - knobSize : knobBounds.getX();
    knobBounds.setX(knobX);
    knobBounds.setWidth(knobSize);
    g.setColour(knob);
    g.fillEllipse(knobBounds);
}

void EditorLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(panelBackgroundColour());
    g.setColour(controlOutlineColour());
    g.drawRect(0, 0, width, height, 1);
}

void EditorLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
                                          const juce::Rectangle<int>& area,
                                          bool isSeparator,
                                          bool isActive,
                                          bool isHighlighted,
                                          bool isTicked,
                                          bool hasSubMenu,
                                          const juce::String& text,
                                          const juce::String& shortcutKeyText,
                                          const juce::Drawable* icon,
                                          const juce::Colour* textColour)
{
    if(isSeparator) {
        g.setColour(controlOutlineColour().withAlpha(0.7f));
        g.drawLine(static_cast<float>(area.getX() + 6),
                   static_cast<float>(area.getCentreY()),
                   static_cast<float>(area.getRight() - 6),
                   static_cast<float>(area.getCentreY()),
                   1.0f);
        return;
    }

    auto itemBounds = area.reduced(3, 1);
    if(isHighlighted && isActive) {
        g.setColour(buttonActiveBackgroundColour());
        g.fillRect(itemBounds);
        g.setColour(fieldFocusedBorderColour());
        g.drawRect(itemBounds, 1);
    }

    auto colour = textColour != nullptr ? *textColour : (isActive ? textPrimaryColour() : disabledTextColour());
    if(isHighlighted && isActive) {
        colour = buttonActiveTextColour();
    }

    g.setColour(colour);
    g.setFont(juce::FontOptions(13.0f));
    auto textBounds = itemBounds.reduced(10, 0);
    if(isTicked) {
        g.drawText(
            juce::CharPointer_UTF8("\xE2\x9C\x93"), textBounds.removeFromLeft(18), juce::Justification::centred, false);
    }

    if(icon != nullptr) {
        icon->drawWithin(g, textBounds.removeFromLeft(18).toFloat(), juce::RectanglePlacement::centred, 1.0f);
        textBounds.removeFromLeft(6);
    }

    auto shortcutBounds = textBounds.removeFromRight(80);
    g.drawText(text, textBounds, juce::Justification::centredLeft, false);
    g.setColour(colour.withAlpha(0.7f));
    g.drawText(shortcutKeyText, shortcutBounds, juce::Justification::centredRight, false);

    if(hasSubMenu) {
        g.drawText(">", itemBounds.removeFromRight(18), juce::Justification::centred, false);
    }
}

void EditorLookAndFeel::drawComboBox(juce::Graphics& g,
                                     int width,
                                     int height,
                                     bool isButtonDown,
                                     int buttonX,
                                     int buttonY,
                                     int buttonW,
                                     int buttonH,
                                     juce::ComboBox& box)
{
    juce::ignoreUnused(buttonX, buttonY, buttonW, buttonH);
    auto bounds =
        juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    g.setColour(fieldBackgroundColour());
    g.fillRect(bounds);

    auto outline = box.hasKeyboardFocus(true) ? fieldFocusedBorderColour() : fieldBorderColour();
    if(! box.isEnabled()) {
        outline = buttonBorderColour();
    } else if(isButtonDown) {
        outline = fieldFocusedBorderColour().brighter(0.12f);
    }

    g.setColour(outline);
    g.drawRect(bounds, 1.0f);

    const auto arrowArea =
        juce::Rectangle<float>(static_cast<float>(width - 24), 0.0f, 24.0f, static_cast<float>(height));
    juce::Path arrow;
    arrow.startNewSubPath(arrowArea.getCentreX() - 4.0f, arrowArea.getCentreY() - 2.0f);
    arrow.lineTo(arrowArea.getCentreX(), arrowArea.getCentreY() + 3.0f);
    arrow.lineTo(arrowArea.getCentreX() + 4.0f, arrowArea.getCentreY() - 2.0f);
    g.setColour(textSecondaryColour());
    g.strokePath(arrow, juce::PathStrokeType(1.7f));
}

juce::Font EditorLookAndFeel::getComboBoxFont(juce::ComboBox&)
{
    return juce::FontOptions(13.0f);
}

void EditorLookAndFeel::drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&)
{
    g.setColour(placeholderTextColour());
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(box.getTextWhenNothingSelected(),
               juce::Rectangle<int>(8, 1, box.getWidth() - 32, box.getHeight() - 2),
               juce::Justification::centredLeft,
               true);
}

void EditorLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(8, 1, box.getWidth() - 32, box.getHeight() - 2);
    label.setFont(juce::FontOptions(13.0f));
}

juce::File createBundledUserGuideFile()
{
    auto guideDirectory = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DidiCompensateGuide");
    guideDirectory.createDirectory();

    auto guideFile = guideDirectory.getChildFile("UserGuide.html");
    guideFile.replaceWithData(BinaryData::UserGuide_html, static_cast<size_t>(BinaryData::UserGuide_htmlSize));
    return guideFile;
}
} // namespace didi_compensate::plugin_editor
