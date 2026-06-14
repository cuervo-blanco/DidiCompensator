#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

#include <BinaryData.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace didi_compensate {
namespace {
    enum class ResolvedAppearance { dark, light };

    AppearanceMode currentAppearanceMode = AppearanceMode::dark;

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

    constexpr int presetDefaultItemId = 1;
    constexpr int presetRecentItemBaseId = 100;
    constexpr int presetLoadItemId = 10001;
    constexpr int presetSaveItemId = 10002;
    constexpr int presetResetItemId = 10003;
    constexpr auto externalLinkSymbol = "\xE2\x86\x97";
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
    constexpr int channelPolarityButtonSize = 30;
    constexpr int channelMeterWidth = 14;
    constexpr std::array<int, 11> channelColumnWeights {4, 23, 10, 17, 10, 10, 8, 8, 9, 7, 14};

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

    struct EditorDimensions {
        int width;
        int height;
    };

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

    constexpr double meterFloorDb = -96.0;

    double levelToMeterProgress(float rms) noexcept
    {
        const auto decibels = juce::Decibels::gainToDecibels(std::max(rms, 1.0e-6f), static_cast<float>(meterFloorDb));
        return juce::jmap(static_cast<double>(decibels), meterFloorDb, 0.0, 0.0, 1.0);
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
            available ? juce::jmap(
                juce::jlimit(-1.0f, 1.0f, afterValue), -1.0f, 1.0f, trackBounds.getX(), trackBounds.getRight())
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
        g.fillEllipse(
            afterX - afterRadius, trackBounds.getCentreY() - afterRadius, afterRadius * 2.0f, afterRadius * 2.0f);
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
        g.drawText(juce::String(juce::CharPointer_UTF8("\xE2\x86\x92")),
                   arrowValueBounds,
                   juce::Justification::centred,
                   false);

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

    template <size_t Count>
    void drawVerticalScaleLabels(juce::Graphics& g,
                                 juce::Rectangle<int> bounds,
                                 const std::array<juce::String, Count>& labels,
                                 juce::Colour colour)
    {
        if(bounds.isEmpty()) {
            return;
        }

        g.setColour(colour);
        g.setFont(9.0f);

        for(size_t index = 0; index < Count; ++index) {
            const auto ratio = Count == 1 ? 0.0f : static_cast<float>(index) / static_cast<float>(Count - 1);
            const auto y = juce::roundToInt(bounds.getY() + (bounds.getHeight() * ratio));
            auto rowBounds = juce::Rectangle<int>(bounds.getX(), y - 6, bounds.getWidth(), 12);
            if(index == 0) {
                rowBounds.setY(bounds.getY() - 1);
            } else if(index == Count - 1) {
                rowBounds.setY(bounds.getBottom() - rowBounds.getHeight() + 1);
            }

            g.drawText(labels[index], rowBounds, juce::Justification::centredRight, false);
        }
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
        auto markerBounds = juce::Rectangle<float>(
            indicatorX - 1.0f, trackBounds.getCentreY() - (markerHeight * 0.5f), 2.0f, markerHeight);
        g.setColour(available ? markerColour : disabledTextColour());
        g.fillRect(markerBounds);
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

    class ControlsViewportContent final : public juce::Component
    {
    public:
        ControlsViewportContent()
        {
            setOpaque(false);
        }
    };

    class VerticalMeterComponent final : public juce::Component
    {
    public:
        enum class Style { audioLevel, confidence };

        VerticalMeterComponent(double& progressIn, Style styleIn, const bool* clipActiveIn = nullptr)
            : progress(progressIn), style(styleIn), clipActive(clipActiveIn)
        {
            setOpaque(false);
        }

        void paint(juce::Graphics& g) override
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

    private:
        double& progress;
        Style style;
        const bool* clipActive;
    };

    class EditorLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        EditorLookAndFeel()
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

        void drawRotarySlider(juce::Graphics& g,
                              int x,
                              int y,
                              int width,
                              int height,
                              float sliderPosProportional,
                              float rotaryStartAngle,
                              float rotaryEndAngle,
                              juce::Slider& slider) override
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
            g.strokePath(inactiveArc,
                         juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            juce::Path activeArc;
            activeArc.addCentredArc(
                centre.x, centre.y, radius * 0.88f, radius * 0.88f, 0.0f, rotaryStartAngle, angle, true);
            g.setColour(activeArcColour);
            g.strokePath(activeArc,
                         juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            juce::Path pointer;
            const auto pointerLength = innerBounds.getHeight() * 0.43f;
            const auto pointerThickness = 2.1f;
            pointer.addRoundedRectangle(
                -pointerThickness * 0.5f, -pointerLength, pointerThickness, pointerLength, pointerThickness * 0.5f);
            g.setColour(knobPointerColour());
            g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        }

        void drawButtonBackground(juce::Graphics& g,
                                  juce::Button& button,
                                  const juce::Colour&,
                                  bool shouldDrawButtonAsHighlighted,
                                  bool shouldDrawButtonAsDown) override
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

        void drawToggleButton(juce::Graphics& g,
                              juce::ToggleButton& button,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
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

            const auto renderAsCompactButton =
                bounds.getWidth() < 108 && button.getComponentID() != "channel-align-switch";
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

        void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override
        {
            g.fillAll(panelBackgroundColour());
            g.setColour(controlOutlineColour());
            g.drawRect(0, 0, width, height, 1);
        }

        void drawPopupMenuItem(juce::Graphics& g,
                               const juce::Rectangle<int>& area,
                               bool isSeparator,
                               bool isActive,
                               bool isHighlighted,
                               bool isTicked,
                               bool hasSubMenu,
                               const juce::String& text,
                               const juce::String& shortcutKeyText,
                               const juce::Drawable* icon,
                               const juce::Colour* textColour) override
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
                g.drawText(juce::CharPointer_UTF8("\xE2\x9C\x93"),
                           textBounds.removeFromLeft(18),
                           juce::Justification::centred,
                           false);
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

        void drawComboBox(juce::Graphics& g,
                          int width,
                          int height,
                          bool isButtonDown,
                          int buttonX,
                          int buttonY,
                          int buttonW,
                          int buttonH,
                          juce::ComboBox& box) override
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

        juce::Font getComboBoxFont(juce::ComboBox&) override
        {
            return juce::FontOptions(13.0f);
        }

        void drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label&) override
        {
            g.setColour(placeholderTextColour());
            g.setFont(juce::FontOptions(13.0f));
            g.drawText(box.getTextWhenNothingSelected(),
                       juce::Rectangle<int>(8, 1, box.getWidth() - 32, box.getHeight() - 2),
                       juce::Justification::centredLeft,
                       true);
        }

        void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds(8, 1, box.getWidth() - 32, box.getHeight() - 2);
            label.setFont(juce::FontOptions(13.0f));
        }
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

    juce::File createBundledUserGuideFile()
    {
        auto guideDirectory =
            juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DidiCompensateGuide");
        guideDirectory.createDirectory();

        auto guideFile = guideDirectory.getChildFile("UserGuide.html");
        guideFile.replaceWithData(BinaryData::UserGuide_html, static_cast<size_t>(BinaryData::UserGuide_htmlSize));
        return guideFile;
    }
} // namespace

void AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(AppearanceMode mode) noexcept
{
    currentAppearanceMode = mode;
}

AppearanceMode AudioPluginAudioProcessorEditor::getGlobalAppearanceMode() noexcept
{
    return currentAppearanceMode;
}

void AudioPluginAudioProcessorEditor::openUserGuide()
{
    const auto guideFile = createBundledUserGuideFile();
    if(guideFile.existsAsFile()) {
        juce::URL(guideFile).launchInDefaultBrowser();
    }
}

AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    lastAppliedAppearanceMode = processorRef.getAppearanceMode();
    setGlobalAppearanceMode(lastAppliedAppearanceMode);
    lastResolvedDarkAppearance = useDarkAppearance();

    auto& parameters = processorRef.getValueTreeState();
    const auto configureChoiceBox = [](juce::ComboBox& box) {
        box.setColour(juce::ComboBox::backgroundColourId, fieldBackgroundColour());
        box.setColour(juce::ComboBox::outlineColourId, fieldBorderColour());
        box.setColour(juce::ComboBox::focusedOutlineColourId, fieldFocusedBorderColour());
        box.setColour(juce::ComboBox::textColourId, textPrimaryColour());
        box.setColour(juce::ComboBox::arrowColourId, textSecondaryColour());
    };

    setOpaque(true);
    editorLookAndFeel = std::make_unique<EditorLookAndFeel>();
    setLookAndFeel(editorLookAndFeel.get());
    setResizable(true, true);
    setResizeLimits(825, 488, 2200, 1300);
    statusBackgroundColour = surfaceBackgroundColour();
    statusBorderColour = buttonBorderColour();

    const auto configureViewport = [](juce::Viewport& viewport) {
        viewport.setOpaque(false);
        viewport.setScrollBarsShown(true, false, true, false);
        viewport.setScrollBarThickness(10);
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
    };

    controlsViewportContent = std::make_unique<ControlsViewportContent>();
    controlsViewport.setViewedComponent(controlsViewportContent.get(), false);
    configureViewport(controlsViewport);
    addAndMakeVisible(controlsViewport);
    controlsViewportContent->addMouseListener(this, true);

    channelViewportContent = std::make_unique<ChannelViewportContent>(*this);
    channelViewport.setViewedComponent(channelViewportContent.get(), false);
    configureViewport(channelViewport);
    addAndMakeVisible(channelViewport);
    channelViewportContent->addMouseListener(this, true);

    titleLabel.setText("DidiCompensate", juce::dontSendNotification);
    configureLabel(titleLabel, titleFontHeight, true);

    subtitleLabel.setText("GCC-PHAT multichannel alignment dashboard", juce::dontSendNotification);
    configureLabel(subtitleLabel, subtitleFontHeight);
    subtitleLabel.setColour(juce::Label::textColourId, textSecondaryColour());

    configureLabel(statusLabel, fieldLabelFontHeight, true);
    statusLabel.setJustificationType(juce::Justification::centredLeft);

    presetHeaderLabel.setText({}, juce::dontSendNotification);
    configureLabel(presetHeaderLabel, 12.0f, true);
    presetHeaderLabel.setJustificationType(juce::Justification::centredLeft);
    presetHeaderLabel.setVisible(false);

    presetBox.onChange = [this] { handlePresetSelection(presetBox.getSelectedId()); };
    presetBox.setTextWhenNothingSelected(TRANS("Default"));
    configureChoiceBox(presetBox);

    presetPreviousButton.setButtonText("<");
    presetPreviousButton.onClick = [this] { selectPreviousPreset(); };
    presetPreviousButton.setEnabled(false);
    presetPreviousButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    presetPreviousButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    presetPreviousButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    presetPreviousButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());

    presetNextButton.setButtonText(">");
    presetNextButton.onClick = [this] { selectNextPreset(); };
    presetNextButton.setEnabled(false);
    presetNextButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    presetNextButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    presetNextButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    presetNextButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());

    appearanceToggleButton.setComponentID("appearance-toggle");
    appearanceToggleButton.setToggleState(resolveAppearanceMode(lastAppliedAppearanceMode) == ResolvedAppearance::light,
                                          juce::dontSendNotification);
    appearanceToggleButton.onClick = [this] { toggleAppearanceMode(); };

    controlsHeaderLabel.setText("Analysis", juce::dontSendNotification);
    configureLabel(controlsHeaderLabel, sectionHeaderFontHeight, true);

    compensationToggle.setButtonText("Enable compensation");
    compensationToggle.setColour(juce::ToggleButton::textColourId, textPrimaryColour());

    referenceChannelLabel.setText("Reference channel", juce::dontSendNotification);
    configureLabel(referenceChannelLabel, fieldLabelFontHeight, true);
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        referenceChannelBox.addItem(processorRef.getChannelDisplayName(channel), channel + 1);
    }
    configureChoiceBox(referenceChannelBox);

    phaseAssistLabel.setText("Phase assist", juce::dontSendNotification);
    configureLabel(phaseAssistLabel, fieldLabelFontHeight, true);
    phaseAssistBox.addItem("Off", 1);
    phaseAssistBox.addItem("Broad", 2);
    phaseAssistBox.addItem("Cascade", 3);
    configureChoiceBox(phaseAssistBox);

    adaptiveFirModeLabel.setText("Adaptive mode", juce::dontSendNotification);
    configureLabel(adaptiveFirModeLabel, fieldLabelFontHeight, true);
    adaptiveFirModeBox.addItem("Off", 1);
    adaptiveFirModeBox.addItem("Auto", 2);
    adaptiveFirModeBox.addItem("Hold", 3);
    configureChoiceBox(adaptiveFirModeBox);

    analysisWindowLabel.setText("Analysis window", juce::dontSendNotification);
    configureLabel(analysisWindowLabel, fieldLabelFontHeight, true);
    analysisWindowBox.addItem("512 samples", 1);
    analysisWindowBox.addItem("1024 samples", 2);
    analysisWindowBox.addItem("2048 samples", 3);
    analysisWindowBox.addItem("4096 samples", 4);
    configureChoiceBox(analysisWindowBox);

    adaptiveFirTapsLabel.setText("Adaptive taps", juce::dontSendNotification);
    configureLabel(adaptiveFirTapsLabel, fieldLabelFontHeight, true);
    adaptiveFirTapsBox.addItem("24 taps", 1);
    adaptiveFirTapsBox.addItem("48 taps", 2);
    adaptiveFirTapsBox.addItem("96 taps", 3);
    adaptiveFirTapsBox.addItem("192 taps", 4);
    configureChoiceBox(adaptiveFirTapsBox);

    framesPerSecondLabel.setText("Frame rate", juce::dontSendNotification);
    configureLabel(framesPerSecondLabel, fieldLabelFontHeight, true);
    framesPerSecondBox.addItem("23.976 fps", 1);
    framesPerSecondBox.addItem("24 fps", 2);
    framesPerSecondBox.addItem("25 fps", 3);
    framesPerSecondBox.addItem("29.97 fps", 4);
    framesPerSecondBox.addItem("30 fps", 5);
    configureChoiceBox(framesPerSecondBox);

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
    minimumConfidenceGuideLabel.setText({}, juce::dontSendNotification);
    configureValueLabel(minimumConfidenceGuideLabel, 11.5f);
    minimumConfidenceGuideLabel.setJustificationType(juce::Justification::centred);
    minimumConfidenceGuideLabel.setColour(juce::Label::textColourId, textSecondaryColour());
    minimumConfidenceGuideLabel.setVisible(false);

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
    openUserGuideButton.setButtonText("Open user guide " + juce::String(juce::CharPointer_UTF8(externalLinkSymbol)));
    openUserGuideButton.setColour(juce::TextButton::buttonColourId, buttonBackgroundColour());
    openUserGuideButton.setColour(juce::TextButton::buttonOnColourId, buttonActiveBackgroundColour());
    openUserGuideButton.setColour(juce::TextButton::textColourOffId, textPrimaryColour());
    openUserGuideButton.setColour(juce::TextButton::textColourOnId, buttonActiveTextColour());
    openUserGuideButton.onClick = [] { openUserGuide(); };

    overviewHeaderLabel.setText({}, juce::dontSendNotification);
    configureLabel(overviewHeaderLabel, sectionHeaderFontHeight, true);
    overviewHeaderLabel.setVisible(false);

    statusTitleLabel.setText("Status", juce::dontSendNotification);
    configureLabel(statusTitleLabel, fieldLabelFontHeight, true);
    statusLabel.setJustificationType(juce::Justification::topLeft);

    addedDelayTitleLabel.setText("Added delay", juce::dontSendNotification);
    configureLabel(addedDelayTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(addedDelayValueLabel, 19.0f);
    addedDelayValueLabel.setJustificationType(juce::Justification::topLeft);
    addedDelayValueLabel.setMinimumHorizontalScale(0.8f);
    addedDelayTitleLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    addedDelayValueLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    addedDelayTitleLabel.setInterceptsMouseClicks(true, false);
    addedDelayValueLabel.setInterceptsMouseClicks(true, false);
    addedDelayTitleLabel.addMouseListener(this, false);
    addedDelayValueLabel.addMouseListener(this, false);

    outputSkewTitleLabel.setText("Output skew", juce::dontSendNotification);
    configureLabel(outputSkewTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(outputSkewValueLabel, 14.0f);
    outputSkewValueLabel.setJustificationType(juce::Justification::topLeft);
    outputSkewValueLabel.setMinimumHorizontalScale(0.8f);
    outputSkewTitleLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    outputSkewValueLabel.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    outputSkewTitleLabel.setInterceptsMouseClicks(true, false);
    outputSkewValueLabel.setInterceptsMouseClicks(true, false);
    outputSkewTitleLabel.addMouseListener(this, false);
    outputSkewValueLabel.addMouseListener(this, false);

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
    polarityStateValueLabel.setJustificationType(juce::Justification::topLeft);
    polarityStateValueLabel.setMinimumHorizontalScale(0.72f);

    weakestPathTitleLabel.setText("Weakest path", juce::dontSendNotification);
    configureLabel(weakestPathTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(weakestPathValueLabel, 15.0f);
    weakestPathValueLabel.setJustificationType(juce::Justification::topLeft);
    weakestPathValueLabel.setMinimumHorizontalScale(0.72f);
    configureValueLabel(weakestPathDetailLabel, 12.5f);
    weakestPathDetailLabel.setJustificationType(juce::Justification::topLeft);
    weakestPathDetailLabel.setMinimumHorizontalScale(0.72f);

    correlationTitleLabel.setText("Overall correlation (post)", juce::dontSendNotification);
    configureLabel(correlationTitleLabel, fieldLabelFontHeight, true);
    configureValueLabel(correlationValueLabel, 15.0f);
    correlationValueLabel.setJustificationType(juce::Justification::centredRight);

    auto& controlsContainer = *controlsViewportContent;
    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(presetPreviousButton);
    addAndMakeVisible(presetNextButton);
    addAndMakeVisible(appearanceToggleButton);
    controlsContainer.addAndMakeVisible(controlsHeaderLabel);
    controlsContainer.addAndMakeVisible(compensationToggle);
    controlsContainer.addAndMakeVisible(referenceChannelLabel);
    controlsContainer.addAndMakeVisible(referenceChannelBox);
    controlsContainer.addAndMakeVisible(phaseAssistLabel);
    controlsContainer.addAndMakeVisible(phaseAssistBox);
    controlsContainer.addAndMakeVisible(adaptiveFirModeLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirModeBox);
    controlsContainer.addAndMakeVisible(analysisWindowLabel);
    controlsContainer.addAndMakeVisible(analysisWindowBox);
    controlsContainer.addAndMakeVisible(adaptiveFirTapsLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirTapsBox);
    controlsContainer.addAndMakeVisible(framesPerSecondLabel);
    controlsContainer.addAndMakeVisible(framesPerSecondBox);
    controlsContainer.addAndMakeVisible(analysisThresholdLabel);
    controlsContainer.addAndMakeVisible(analysisThresholdSlider);
    controlsContainer.addAndMakeVisible(minimumConfidenceLabel);
    controlsContainer.addAndMakeVisible(minimumConfidenceSlider);
    controlsContainer.addAndMakeVisible(adaptiveFirMixLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirMixSlider);
    controlsContainer.addAndMakeVisible(adaptiveFirIntensityLabel);
    controlsContainer.addAndMakeVisible(adaptiveFirIntensitySlider);
    controlsContainer.addAndMakeVisible(maxRangeLabel);
    controlsContainer.addAndMakeVisible(maxRangeValueLabel);
    controlsContainer.addAndMakeVisible(helpHeaderLabel);
    controlsContainer.addAndMakeVisible(helpValueLabel);
    controlsContainer.addAndMakeVisible(openUserGuideButton);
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
    addAndMakeVisible(weakestPathDetailLabel);
    addAndMakeVisible(correlationTitleLabel);
    addAndMakeVisible(correlationValueLabel);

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
        channelGainLabels[static_cast<size_t>(channel)].setText({}, juce::dontSendNotification);
        configureLabel(channelGainLabels[static_cast<size_t>(channel)], channelGainLabelFontHeight, true);
        channelGainLabels[static_cast<size_t>(channel)].setJustificationType(juce::Justification::centred);
        channelGainLabels[static_cast<size_t>(channel)].setVisible(false);
        auto& channelGainSlider = channelGainSliders[static_cast<size_t>(channel)];
        channelGainSlider.setComponentID("channel-gain-" + juce::String(channel + 1));
        channelGainSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        channelGainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
        channelGainSlider.setTextValueSuffix(" dB");
        channelGainSlider.setDoubleClickReturnValue(true, 0.0);
        channelGainSlider.setMouseDragSensitivity(240);
        channelGainSlider.setTextBoxIsEditable(false);
        channelGainSlider.setScrollWheelEnabled(false);
        channelGainSlider.setRotaryParameters(
            juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
        channelGainSlider.setColour(juce::Slider::thumbColourId, knobPointerColour());
        channelGainSlider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
        channelGainSlider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
        channelGainSlider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
        channelGainSlider.setColour(juce::Slider::textBoxBackgroundColourId, fieldBackgroundColour());
        channelGainSlider.setColour(juce::Slider::textBoxOutlineColourId, fieldBorderColour());
        channelGainSlider.textFromValueFunction = [](double value) {
            const auto prefix = value > 0.0 ? "+" : "";
            return prefix + juce::String(value, 1) + " dB";
        };
        channelGainSlider.valueFromTextFunction = [](const juce::String& text) {
            return text.upToFirstOccurrenceOf("dB", false, false).trim().getDoubleValue();
        };
        channelCorrelationColours[static_cast<size_t>(channel)] = accentNeutralColour();
        channelAlignmentButtons[static_cast<size_t>(channel)].setButtonText("Align");
        channelAlignmentButtons[static_cast<size_t>(channel)].setComponentID("channel-align-switch");
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::textColourId,
                                                                        textPrimaryColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickDisabledColourId,
                                                                        accentTealColour());
        channelAlignmentButtons[static_cast<size_t>(channel)].setColour(juce::ToggleButton::tickColourId,
                                                                        accentTealColour());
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
                                                                      buttonBackgroundColour());
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::buttonOnColourId,
                                                                      buttonActiveBackgroundColour());
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::textColourOffId,
                                                                      textPrimaryColour());
        polarityInvertButtons[static_cast<size_t>(channel)].setColour(juce::TextButton::textColourOnId,
                                                                      buttonActiveTextColour());

        inputLevelBars[static_cast<size_t>(channel)] =
            std::make_unique<VerticalMeterComponent>(inputLevelProgress[static_cast<size_t>(channel)],
                                                     VerticalMeterComponent::Style::audioLevel,
                                                     &inputClipIndicators[static_cast<size_t>(channel)]);
        outputLevelBars[static_cast<size_t>(channel)] =
            std::make_unique<VerticalMeterComponent>(outputLevelProgress[static_cast<size_t>(channel)],
                                                     VerticalMeterComponent::Style::audioLevel,
                                                     &outputClipIndicators[static_cast<size_t>(channel)]);
        confidenceBars[static_cast<size_t>(channel)] = std::make_unique<VerticalMeterComponent>(
            confidenceProgress[static_cast<size_t>(channel)], VerticalMeterComponent::Style::confidence);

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
        registerHelpText(channelGainSliders[static_cast<size_t>(channel)], "help.channel.gain");
        registerHelpText(polarityValueLabels[static_cast<size_t>(channel)], "help.channel.polarity");
        registerHelpText(channelCorrelationValueLabels[static_cast<size_t>(channel)], "help.channel.correlation");
        registerHelpText(polarityInvertButtons[static_cast<size_t>(channel)], "help.channel.invert");
    }

    const auto addSharedHelp = [this](const juce::String& text, auto&... components) {
        (registerHelpText(components, text), ...);
    };

    addSharedHelp("help.compensation", compensationToggle, statusLabel);
    addSharedHelp("help.default", presetBox, presetPreviousButton, presetNextButton);
    addSharedHelp("help.appearance", appearanceToggleButton);
    addSharedHelp("help.phaseAssist.status", analysisStateTitleLabel, analysisStateValueLabel);
    addSharedHelp("help.phaseAssist", phaseAssistLabel, phaseAssistBox);
    addSharedHelp("help.referenceChannel", referenceChannelLabel, referenceChannelBox);
    addSharedHelp("help.adaptiveFir.mode", adaptiveFirModeLabel, adaptiveFirModeBox);
    addSharedHelp("help.analysisWindow", analysisWindowLabel, analysisWindowBox);
    addSharedHelp("help.adaptiveFir.taps", adaptiveFirTapsLabel, adaptiveFirTapsBox);
    addSharedHelp("help.frameRate", framesPerSecondLabel, framesPerSecondBox);
    addSharedHelp("help.threshold", analysisThresholdLabel, analysisThresholdSlider);
    addSharedHelp("help.confidenceFloor", minimumConfidenceLabel, minimumConfidenceSlider);
    addSharedHelp("help.adaptiveFir.mix", adaptiveFirMixLabel, adaptiveFirMixSlider);
    addSharedHelp("help.adaptiveFir.intensity", adaptiveFirIntensityLabel, adaptiveFirIntensitySlider);
    addSharedHelp("help.range", maxRangeLabel, maxRangeValueLabel);
    addSharedHelp("help.default", openUserGuideButton);
    addSharedHelp("help.compensation", statusTitleLabel);
    addSharedHelp("help.addedDelay", addedDelayTitleLabel, addedDelayValueLabel);
    addSharedHelp("help.outputSkew", outputSkewTitleLabel, outputSkewValueLabel);
    addSharedHelp("help.adaptiveFir.status", sampleRateTitleLabel, sampleRateValueLabel);
    addSharedHelp("help.correlationSummary", weakestPathTitleLabel, weakestPathValueLabel);
    addSharedHelp("help.correlationSummary", weakestPathDetailLabel);
    addSharedHelp("help.correlationSummary", correlationTitleLabel, correlationValueLabel);
    addSharedHelp("help.overview",
                  statusTitleLabel,
                  addedDelayTitleLabel,
                  outputSkewTitleLabel,
                  polarityStateTitleLabel,
                  weakestPathTitleLabel,
                  correlationTitleLabel);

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
    applyAppearance();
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
    if(controlsViewportContent != nullptr) {
        controlsViewportContent->removeMouseListener(this);
    }
    if(channelViewportContent != nullptr) {
        channelViewportContent->removeMouseListener(this);
    }

    setLookAndFeel(nullptr);
}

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

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(appBackgroundColour());

    drawDashboardCard(g, headerBounds);
    drawDashboardCard(g, controlsCardBounds);
    drawDashboardCard(g, overviewCardBounds);
    drawDashboardCard(g, channelSectionBounds);
    drawDashboardCard(g, channelTableHeaderBounds);

    g.setColour(controlOutlineColour().withAlpha(0.30f));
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

    const auto headerLogoImage = getHeaderLogoImage();
    const auto darkModeLogoBackground = logoBounds.toFloat();

    if(useDarkAppearance()) {
        g.setColour(buttonActiveBackgroundColour());
        g.fillRoundedRectangle(darkModeLogoBackground, 8.0f);
    }

    if(headerLogoImage.isValid()) {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImageWithin(headerLogoImage,
                          logoBounds.getX(),
                          logoBounds.getY(),
                          logoBounds.getWidth(),
                          logoBounds.getHeight(),
                          juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize,
                          false);
    } else {
        g.setColour(useDarkAppearance() ? raisedSectionColour() : textPrimaryColour());
        g.setFont(24.0f);
        g.drawText("DC", logoBounds, juce::Justification::centred, false);
    }

    g.setColour(controlOutlineColour().withAlpha(0.22f));
    for(size_t index = 1; index < overviewTopMetricBounds.size(); ++index) {
        const auto x = static_cast<float>(overviewTopMetricBounds[index].getX());
        g.drawLine(x,
                   static_cast<float>(overviewTopMetricBounds[index].getY()),
                   x,
                   static_cast<float>(overviewTopMetricBounds[index].getBottom()),
                   1.0f);
    }
    for(size_t index = 1; index < overviewStageBounds.size(); ++index) {
        const auto x = static_cast<float>(overviewStageBounds[index].getX());
        g.drawLine(x,
                   static_cast<float>(overviewStageBounds[index].getY()),
                   x,
                   static_cast<float>(overviewStageBounds[index].getBottom()),
                   1.0f);
    }
    const auto statusBounds = statusLabel.getBounds().toFloat();
    if(statusBounds.getWidth() > 0.0f && statusBounds.getHeight() > 0.0f) {
        const auto circleDiameter = std::min(10.0f, statusBounds.getHeight() - 4.0f);
        const auto circleY = statusBounds.getCentreY() - (circleDiameter * 0.5f);
        const auto circleX = statusBounds.getX() - circleDiameter - 6.0f;
        g.setColour(statusColour);
        g.fillEllipse(circleX, circleY, circleDiameter, circleDiameter);
    }

    drawStageComparisonReadout(g,
                               analysisStateValueLabel.getBounds(),
                               displayedPhaseAssistBeforeCorrelation,
                               displayedPhaseAssistAfterCorrelation,
                               phaseAssistComparisonAvailable,
                               accentGreenColour());
    drawComparisonLane(g,
                       phaseAssistComparisonBounds,
                       smoothedPhaseAssistBeforeCorrelation,
                       smoothedPhaseAssistAfterCorrelation,
                       phaseAssistComparisonAvailable,
                       accentGreenColour());
    drawStageComparisonReadout(g,
                               sampleRateValueLabel.getBounds(),
                               displayedAdaptiveFirBeforeCorrelation,
                               displayedAdaptiveFirAfterCorrelation,
                               adaptiveFirComparisonAvailable,
                               accentTealColour());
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
        const auto trackBounds = meterBounds.removeFromTop(24);
        const auto labelBounds = meterBounds;
        drawCorrelationMeter(
            g, trackBounds, smoothedCorrelationDisplay, correlationEstimateAvailable, textPrimaryColour());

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
                                                                 "Gain (post)",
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

        const auto justification = index == 1 ? juce::Justification::centredLeft : juce::Justification::centred;
        g.drawText(juce::translate(channelHeaders[index]), headerCell, justification, false);
    }
}

void AudioPluginAudioProcessorEditor::paintChannelArea(juce::Graphics& g)
{
    static const std::array<juce::String, 4> levelScaleLabels {
        juce::String("0"), juce::String("-24"), juce::String("-48"), juce::String("-96")};
    static const std::array<juce::String, 3> confidenceScaleLabels {
        juce::String("100"), juce::String("50"), juce::String("0")};

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        if(channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto rowBounds = channelCardBounds[static_cast<size_t>(channel)];
        g.setColour(appBackgroundColour());
        g.fillRect(rowBounds);
        auto separatorBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(8, 10);
        auto separatorColumns = splitHorizontalByWeights(separatorBounds, channelColumnWeights);
        g.setColour(controlOutlineColour().withAlpha(0.20f));
        g.drawLine(static_cast<float>(separatorBounds.getX()),
                   static_cast<float>(rowBounds.getBottom() - 1),
                   static_cast<float>(separatorBounds.getRight()),
                   static_cast<float>(rowBounds.getBottom() - 1),
                   1.0f);
        g.setColour(controlOutlineColour().withAlpha(0.20f));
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
                             channelCorrelationMeterBounds[static_cast<size_t>(channel)],
                             smoothedChannelCorrelations[static_cast<size_t>(channel)],
                             channelCorrelationAvailable[static_cast<size_t>(channel)],
                             channelCorrelationColours[static_cast<size_t>(channel)]);

        const auto drawMeterScale =
            [&](size_t columnIndex, juce::Component* meterComponent, const auto& labels, juce::Colour colour) {
                if(meterComponent == nullptr) {
                    return;
                }

                auto scaleBounds = separatorColumns[columnIndex].reduced(4, 6);
                scaleBounds.removeFromTop(22);
                scaleBounds.setY(meterComponent->getY());
                scaleBounds.setHeight(meterComponent->getHeight());
                scaleBounds.setRight(meterComponent->getX() - 4);
                drawVerticalScaleLabels(g, scaleBounds, labels, colour.withAlpha(0.86f));
            };

        drawMeterScale(6, inputLevelBars[static_cast<size_t>(channel)].get(), levelScaleLabels, textSecondaryColour());
        drawMeterScale(7, outputLevelBars[static_cast<size_t>(channel)].get(), levelScaleLabels, textSecondaryColour());
        drawMeterScale(
            8, confidenceBars[static_cast<size_t>(channel)].get(), confidenceScaleLabels, textSecondaryColour());
    }
}

void AudioPluginAudioProcessorEditor::resized()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        if(inputLevelBars[static_cast<size_t>(channel)] == nullptr
           || outputLevelBars[static_cast<size_t>(channel)] == nullptr
           || confidenceBars[static_cast<size_t>(channel)] == nullptr) {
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
    controlsViewport.setBounds(controlsCardBounds.reduced(14, 12));
    channelViewport.setBounds(channelSectionBounds);

    auto headerArea = headerBounds.reduced(16, 12);
    auto logoLane = headerArea.removeFromLeft(64);
    logoBounds = juce::Rectangle<int>(logoLane.getCentreX() - 26, logoLane.getCentreY() - 26, 52, 52);
    headerArea.removeFromLeft(12);
    auto titleArea = headerArea.removeFromLeft(std::min(424, headerArea.getWidth()));
    titleLabel.setBounds(titleArea.removeFromTop(30));
    subtitleLabel.setBounds(titleArea.removeFromTop(18));

    presetAreaBounds = headerArea;
    auto presetInner = presetAreaBounds.reduced(0, 4);
    presetHeaderLabel.setBounds({});
    auto presetRow = juce::Rectangle<int>(presetInner.getRight() - 368, presetInner.getCentreY() - 14, 368, 28)
                         .withTrimmedLeft(std::max(0, 368 - presetInner.getWidth()));
    appearanceToggleButton.setBounds(presetRow.removeFromRight(64));
    presetRow.removeFromRight(8);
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

    const auto controlsViewportWidth =
        std::max(1, controlsViewport.getWidth() - controlsViewport.getScrollBarThickness() - 2);
    auto controlsBounds = juce::Rectangle<int>(0, 0, controlsViewportWidth, 700).reduced(4, 2);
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
    compensationToggle.setBounds(controlsBounds.removeFromTop(24));
    controlsBounds.removeFromTop(8);
    layoutStackedRow(referenceChannelLabel, referenceChannelBox, 28);
    layoutStackedRow(analysisWindowLabel, analysisWindowBox, 28);
    layoutStackedRow(maxRangeLabel, maxRangeValueLabel, 26);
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

    const auto controlsContentHeight = std::max(controlsViewport.getHeight(), openUserGuideButton.getBottom() + 8);
    if(controlsViewportContent != nullptr) {
        controlsViewportContent->setBounds(0, 0, controlsViewportWidth, controlsContentHeight);
    }

    auto overviewBounds = overviewCardBounds.reduced(16, 14);
    overviewHeaderLabel.setBounds({});

    auto metricsRowBounds = overviewBounds.removeFromTop(96);
    overviewTopMetricBounds = splitHorizontalByWeights(metricsRowBounds, std::array<int, 6> {14, 16, 14, 20, 15, 21});
    overviewBounds.removeFromTop(10);
    overviewStageBounds = splitHorizontalByWeights(overviewBounds, std::array<int, 2> {1, 1});

    const auto layoutMetricCell = [](juce::Rectangle<int> cell,
                                     juce::Label& metricTitleLabel,
                                     juce::Component& primaryValue,
                                     juce::Component* secondaryValue = nullptr,
                                     int primaryHeight = 24,
                                     int secondaryHeight = 18,
                                     int leftInset = 0) {
        auto content = cell.reduced(10, 8);
        metricTitleLabel.setBounds(content.removeFromTop(18));
        content.removeFromTop(6);
        auto valueBounds = content.removeFromTop(primaryHeight);
        primaryValue.setBounds(valueBounds.withTrimmedLeft(leftInset));

        if(secondaryValue != nullptr) {
            content.removeFromTop(2);
            secondaryValue->setBounds(content.removeFromTop(secondaryHeight).withTrimmedLeft(leftInset));
        }
    };

    {
        layoutMetricCell(overviewTopMetricBounds[0], statusTitleLabel, statusLabel, nullptr, 24, 0, 18);
    }
    {
        layoutMetricCell(overviewTopMetricBounds[1], addedDelayTitleLabel, addedDelayValueLabel, nullptr, 44, 0, 18);
    }
    {
        layoutMetricCell(overviewTopMetricBounds[2], outputSkewTitleLabel, outputSkewValueLabel, nullptr, 38, 0, 18);
    }
    {
        layoutMetricCell(
            overviewTopMetricBounds[3], polarityStateTitleLabel, polarityStateValueLabel, nullptr, 38, 0, 18);
    }
    {
        layoutMetricCell(overviewTopMetricBounds[4],
                         weakestPathTitleLabel,
                         weakestPathValueLabel,
                         &weakestPathDetailLabel,
                         20,
                         18,
                         18);
    }
    {
        auto cell = overviewTopMetricBounds[5].reduced(10, 8);
        auto headerRow = cell.removeFromTop(18);
        correlationValueLabel.setBounds(headerRow.removeFromRight(56));
        headerRow.removeFromRight(8);
        correlationTitleLabel.setBounds(headerRow);
        cell.removeFromTop(12);
        correlationMeterBounds = cell.removeFromTop(6);
    }

    {
        auto stage = overviewStageBounds[0].reduced(10, 8);
        analysisStateTitleLabel.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        analysisStateValueLabel.setBounds(stage.removeFromTop(48));
        stage.removeFromTop(6);
        phaseAssistComparisonBounds = stage.removeFromTop(18);
    }
    {
        auto stage = overviewStageBounds[1].reduced(10, 8);
        sampleRateTitleLabel.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        sampleRateValueLabel.setBounds(stage.removeFromTop(48));
        stage.removeFromTop(6);
        adaptiveFirComparisonBounds = stage.removeFromTop(18);
        stage.removeFromTop(8);
        adaptiveFirTelemetryBounds = stage.removeFromTop(24);
    }

    const auto channelHeaderInner = channelTableHeaderBounds.reduced(10, 6);
    channelHeaderColumnBounds = splitHorizontalByWeights(channelHeaderInner, channelColumnWeights);

    constexpr int channelGap = 0;
    constexpr int channelCardHeight = 120;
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
        channelAlignmentButtons[static_cast<size_t>(channel)].setBounds(
            alignBounds.removeFromLeft(std::min(114, alignBounds.getWidth())));

        auto gainBounds = columns[2].reduced(2, 6);
        channelGainLabels[static_cast<size_t>(channel)].setBounds({});
        const auto gainKnobSize = std::min({gainBounds.getWidth(), gainBounds.getHeight() - 16, 46});
        channelGainSliders[static_cast<size_t>(channel)].setBounds(juce::Rectangle<int>(
            gainBounds.getCentreX() - (gainKnobSize / 2), gainBounds.getY(), gainKnobSize, gainKnobSize + 16));

        lagValueLabels[static_cast<size_t>(channel)].setBounds(columns[3].reduced(6, 8));
        targetDelayValueLabels[static_cast<size_t>(channel)].setBounds(columns[4].reduced(6, 10));

        auto appliedBounds = columns[5].reduced(6, 10);
        appliedDelayValueLabels[static_cast<size_t>(channel)].setBounds(appliedBounds);

        auto inputBounds = columns[6].reduced(6, 6);
        inputLevelValueLabels[static_cast<size_t>(channel)].setBounds(inputBounds.removeFromTop(16));
        inputBounds.removeFromTop(6);
        const auto inputMeterWidth = std::min(channelMeterWidth, inputBounds.getWidth());
        inputLevelBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(inputBounds.getRight() - inputMeterWidth,
                                 inputBounds.getY(),
                                 inputMeterWidth,
                                 std::max(24, inputBounds.getHeight())));

        auto outputBounds = columns[7].reduced(6, 6);
        outputLevelValueLabels[static_cast<size_t>(channel)].setBounds(outputBounds.removeFromTop(16));
        outputBounds.removeFromTop(6);
        const auto outputMeterWidth = std::min(channelMeterWidth, outputBounds.getWidth());
        outputLevelBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(outputBounds.getRight() - outputMeterWidth,
                                 outputBounds.getY(),
                                 outputMeterWidth,
                                 std::max(24, outputBounds.getHeight())));

        auto confidenceBounds = columns[8].reduced(6, 6);
        confidenceValueLabels[static_cast<size_t>(channel)].setBounds(confidenceBounds.removeFromTop(16));
        confidenceBounds.removeFromTop(6);
        const auto confidenceMeterWidth = std::min(channelMeterWidth, confidenceBounds.getWidth());
        confidenceBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(confidenceBounds.getRight() - confidenceMeterWidth,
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
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = correlationBounds.removeFromTop(5);
    }

    if(channelViewportContent != nullptr) {
        channelViewportContent->repaint();
    }
}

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
    if(controlsViewportContent == nullptr || channelViewportContent == nullptr) {
        return;
    }

    auto* eventComponent = event.eventComponent;
    if(eventComponent == nullptr) {
        return;
    }

    if(eventComponent == controlsViewportContent.get() || controlsViewportContent->isParentOf(eventComponent)) {
        controlsViewport.useMouseWheelMoveIfNeeded(event, wheel);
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
    slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
    slider.setColour(juce::Slider::trackColourId, knobActiveArcColour());
    slider.setColour(juce::Slider::backgroundColourId, knobInactiveArcColour());
    slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void AudioPluginAudioProcessorEditor::configureKnobSlider(juce::Slider& slider,
                                                          const juce::String& suffix,
                                                          int textBoxWidth)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, textBoxWidth, 22);
    slider.setTextValueSuffix(suffix);
    slider.setTextBoxIsEditable(false);
    slider.setScrollWheelEnabled(false);
    slider.setMouseDragSensitivity(220);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.15f, juce::MathConstants<float>::pi * 2.85f, true);
    slider.setColour(juce::Slider::thumbColourId, knobPointerColour());
    slider.setColour(juce::Slider::rotarySliderFillColourId, knobActiveArcColour());
    slider.setColour(juce::Slider::rotarySliderOutlineColourId, knobInactiveArcColour());
    slider.setColour(juce::Slider::textBoxTextColourId, textPrimaryColour());
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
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
    minimumConfidenceSlider.setColour(juce::Slider::trackColourId, confidenceFloorColour);
    minimumConfidenceSlider.setColour(juce::Slider::thumbColourId, confidenceFloorColour.brighter(0.35f));

    juce::String polarityStateText {tr("Waiting for estimate")};
    auto polarityStateColour = textSecondaryColour();
    auto correlationText = juce::String("--");
    auto weakestPathText = juce::String("--");
    auto weakestPathDetailText = juce::String("--");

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
            inputClipIndicators[static_cast<size_t>(channel)] = false;
            outputClipIndicators[static_cast<size_t>(channel)] = false;
            inputClipHoldFrames[static_cast<size_t>(channel)] = 0;
            outputClipHoldFrames[static_cast<size_t>(channel)] = 0;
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
    maxRangeValueLabel.setText(formatSamplesAndMilliseconds(static_cast<float>(maxDelaySamples), sampleRate, 0),
                               juce::dontSendNotification);

    repaint();
}
} // namespace didi_compensate
