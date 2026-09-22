#include "EditorSupport.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>

namespace didi_compensator::plugin_editor {
auto getInvertChannelPolarityParameterId(int channel) -> juce::String
{
    return "invertChannel" + juce::String(channel + 1) + "Polarity";
}

auto getChannelPostGainParameterId(int channel) -> juce::String
{
    return "channel" + juce::String(channel + 1) + "PostGainDb";
}

auto getDefaultHelpText() -> juce::String
{
    return juce::translate(
        "Hover any control or readout to see what it means. Lower output skew is better, while added delay "
        "shows the latency introduced to align the paths.");
}

auto translateHelpKey(const juce::String& key) -> juce::String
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
                     "compensated against the reference. Excluded paths still pass audio but are left out of the "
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
    if(key == "help.lookahead") {
        return TRANS("Delays every output so analysis can react before a transient is heard. Adds latency even when "
                     "compensation is off. Change between takes; the DAW must update delay compensation. This does "
                     "not remove plosives or limit peaks.");
    }
    if(key == "help.trackingResponse") {
        return TRANS("How long a new delay must remain convincing before replacing known timing. Fast keeps the "
                     "previous response speed. Medium, Slow and Ultra Slow reject brief changes but follow real "
                     "movement later. Ultra Fast reacts sooner and may cause audible timing jumps. This does not "
                     "add audio latency or increase the search range.");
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
        return TRANS("Lookahead plus the largest alignment delay. This is not total device or DAW latency. Only "
                     "the common lookahead is reported to the host for delay compensation. Click to cycle between "
                     "samples, milliseconds, and frames.");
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

auto createBundledUserGuideFile() -> juce::File
{
    auto destination =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DidiCompensatorUserGuide.html");

    if(destination.existsAsFile()) {
        const auto existingHash = destination.loadFileAsString().hashCode64();
        const auto bundledHash =
            juce::String::fromUTF8(BinaryData::UserGuide_html, BinaryData::UserGuide_htmlSize).hashCode64();
        if(existingHash == bundledHash) {
            return destination;
        }
    }

    destination.replaceWithText(juce::String::fromUTF8(BinaryData::UserGuide_html, BinaryData::UserGuide_htmlSize));
    return destination;
}
} // namespace didi_compensator::plugin_editor
