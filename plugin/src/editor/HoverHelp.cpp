#include "DidiCompensator/editor/HoverHelp.h"

#include <array>

namespace didi_compensator::editor {
namespace {
    constexpr std::array helpTextTable {
        HelpText {"help.default",
                  NEEDS_TRANS("Hover any control or readout to see what it means. Lower output skew is better, while "
                              "added delay shows the latency introduced to align the paths.")},
        HelpText {"help.channel.card",
                  NEEDS_TRANS("This card shows one input path. The reference path is the timing anchor, and every "
                              "other path is delay-compensated against it.")},
        HelpText {"help.channel.role",
                  NEEDS_TRANS("Reference path means this lane is the timing anchor. Measured path means this lane is "
                              "being compensated against the reference. Excluded paths still pass audio but are left "
                              "out of the alignment analysis.")},
        HelpText {"help.channel.lag",
                  NEEDS_TRANS("Measured lag before compensation. If the measured path is late, the plugin delays the "
                              "earlier path to meet it.")},
        HelpText {"help.channel.targetDelay",
                  NEEDS_TRANS("The compensation the analyzer currently wants for this path, based on the latest "
                              "accepted lag estimate.")},
        HelpText {"help.channel.appliedDelay",
                  NEEDS_TRANS("The delay that is actually being applied right now. This can briefly trail the target "
                              "while the plugin smooths the transition.")},
        HelpText {"help.channel.input",
                  NEEDS_TRANS("Input level for this path over the current input block. If the signal stays below the "
                              "threshold, the analyzer will not trust it.")},
        HelpText {"help.channel.output",
                  NEEDS_TRANS("Output level for this path after compensation, phase assist, adaptive FIR, and any "
                              "manual polarity inversion.")},
        HelpText {"help.channel.gain",
                  NEEDS_TRANS("Post gain for this path. This happens after alignment, phase assist, adaptive FIR, and "
                              "polarity inversion.")},
        HelpText {"help.channel.confidence",
                  NEEDS_TRANS("How sure the analyzer is that the detected lag is reliable. Higher is better.")},
        HelpText {"help.channel.outputBar", NEEDS_TRANS("Output level for this path after all active processing.")},
        HelpText {"help.channel.delayBar",
                  NEEDS_TRANS("Applied compensation for this path, shown relative to the current compensation range.")},
        HelpText {"help.channel.polarity",
                  NEEDS_TRANS("Polarity status for this path relative to the reference after the analyzer has aligned "
                              "the lag. It warns when the path may be inverted.")},
        HelpText {"help.channel.correlation",
                  NEEDS_TRANS("Post-compensation similarity between this path and the reference at zero lag. Closer "
                              "to +1 means they are lining up well.")},
        HelpText {"help.channel.invert",
                  NEEDS_TRANS("Manually invert this path's polarity. This is applied after delay compensation so you "
                              "can correct an obviously inverted mic without disturbing the lag estimate.")},
        HelpText {"help.channel.align",
                  NEEDS_TRANS("Includes or excludes this path from the alignment set. Excluded paths still pass audio, "
                              "but the analyzer stops trying to match their arrival time.")},
        HelpText {"help.compensation",
                  NEEDS_TRANS("Turns delay compensation on or off. When bypassed, the plugin still analyzes but stops "
                              "adding alignment delay.")},
        HelpText {"help.appearance",
                  NEEDS_TRANS("Switches between dark and light appearance for this plugin instance. The selected mode "
                              "is saved with the plugin state and presets.")},
        HelpText {"help.phaseAssist.status",
                  NEEDS_TRANS("Phase Assist compares correlation before this stage and after this stage. The grey "
                              "marker is before the all-pass correction, and the colored marker is after it. If the "
                              "colored marker moves to the right, Phase Assist helped.")},
        HelpText {"help.phaseAssist",
                  NEEDS_TRANS("Phase Assist is the optional post-delay phase correction stage. Broad uses one gentle "
                              "all-pass section, while Cascade uses a two-band all-pass chain that can follow more "
                              "complex residual phase mismatch. Off leaves the signal untouched after delay "
                              "alignment.")},
        HelpText {"help.referenceChannel",
                  NEEDS_TRANS("Selects which input path acts as the timing anchor. All other paths are "
                              "delay-compensated against this one.")},
        HelpText {"help.adaptiveFir.mode",
                  NEEDS_TRANS("Off bypasses the adaptive FIR stage. Auto learns only during stable, high-confidence "
                              "sections and keeps updating the match. Hold stops learning and keeps the current "
                              "filter shape.")},
        HelpText {"help.analysisWindow",
                  NEEDS_TRANS("How much audio the analyzer uses at once. Larger windows are more robust and allow "
                              "larger delay corrections, while smaller windows react faster but reduce the range.")},
        HelpText {"help.lookahead",
                  NEEDS_TRANS("Delays every output so analysis can react before a transient is heard. Adds latency "
                              "even when compensation is off. Change between takes; the DAW must update delay "
                              "compensation. This does not remove plosives or limit peaks.")},
        HelpText {"help.trackingResponse",
                  NEEDS_TRANS("How long a new delay must remain convincing before replacing known timing. Fast keeps "
                              "the previous response speed. Medium, Slow and Ultra Slow reject brief changes but "
                              "follow real movement later. Ultra Fast reacts sooner and may cause audible timing "
                              "jumps. This does not add audio latency or increase the search range.")},
        HelpText {"help.adaptiveFir.taps",
                  NEEDS_TRANS("How long the adaptive FIR is allowed to be. More taps can match more complex mic or "
                              "room coloration, but they also use more CPU and can be easier to overfit.")},
        HelpText {"help.frameRate",
                  NEEDS_TRANS("Used to convert added delay into film frames. It does not affect the DSP, only the "
                              "displayed frame readout.")},
        HelpText {"help.threshold",
                  NEEDS_TRANS("Minimum input level in dBFS needed before the analyzer trusts the material. Raise it to "
                              "ignore weak noise; lower it if the plugin is refusing soft dialogue.")},
        HelpText {"help.confidenceFloor",
                  NEEDS_TRANS("Minimum certainty required before a lag estimate is accepted. Move left to let the "
                              "delay update faster. Move right to hold steadier and reject shaky guesses more "
                              "often.")},
        HelpText {"help.adaptiveFir.mix",
                  NEEDS_TRANS("Wet/dry balance for the adaptive FIR stage. Lower values keep the correction subtle, "
                              "while higher values make the learned match more audible.")},
        HelpText {"help.adaptiveFir.intensity",
                  NEEDS_TRANS("Controls how hard the adaptive FIR is allowed to learn. Softer settings learn more "
                              "gently and stay closer to the original mic, while more aggressive settings learn faster "
                              "and allow stronger correction.")},
        HelpText {"help.range",
                  NEEDS_TRANS("The largest delay the plugin can correct with the current analysis window. Smaller "
                              "analysis windows reduce this range.")},
        HelpText {"help.addedDelay",
                  NEEDS_TRANS("Lookahead plus the largest alignment delay. This is not total device or DAW latency. "
                              "Only the common lookahead is reported to the host for delay compensation. Click to "
                              "cycle between samples, milliseconds, and frames.")},
        HelpText {"help.outputSkew",
                  NEEDS_TRANS("Residual mismatch after processing. Lower is better. If compensation is working well, "
                              "this should settle near zero. Click the readout to cycle between samples, "
                              "milliseconds, and frames.")},
        HelpText {"help.adaptiveFir.status",
                  NEEDS_TRANS("Adaptive FIR compares correlation before the FIR stage and after it. Armed shows how "
                              "close Auto mode is to having enough stable material to learn, and Settled shows how "
                              "close the filter is to stopping its movement so Hold can safely keep it there.")},
        HelpText {"help.correlationSummary",
                  NEEDS_TRANS("Shows the confidence-weighted post-compensation correlation across the active measured "
                              "paths. Closer to +1 means the group is lining up well with the reference. The "
                              "weakest-path text calls out the least-correlated active path.")},
        HelpText {"help.overview",
                  NEEDS_TRANS("This overview summarizes all measured paths together: analyzer state, total added "
                              "delay, residual skew, polarity warnings, the overall post-compensation correlation, "
                              "and the weakest remaining path.")},
    };

    auto defaultHelpText() -> juce::String
    {
        return juce::translate(helpTextTable.front().english);
    }
} // namespace

auto helpTexts() noexcept -> std::span<const HelpText>
{
    return helpTextTable;
}

auto translateHelpKey(const juce::String& key) -> juce::String
{
    for(const auto& helpText : helpTextTable) {
        if(key == helpText.key) {
            return juce::translate(helpText.english);
        }
    }

    return juce::translate(key);
}

void HoverHelp::registerTarget(juce::Component& component, juce::String key)
{
    entries.emplace_back(&component, std::move(key));
}

void HoverHelp::resetToDefault()
{
    currentText = defaultHelpText();
}

auto HoverHelp::refreshDisplayedText() -> bool
{
    const auto nextText = resolveCurrentText();
    if(nextText == currentText) {
        return false;
    }

    currentText = nextText;
    return true;
}

auto HoverHelp::displayedText() const noexcept -> const juce::String&
{
    return currentText;
}

auto HoverHelp::resolveCurrentText() const -> juce::String
{
    for(auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if(it->first != nullptr && it->first->isShowing() && it->first->isMouseOver(true)) {
            return translateHelpKey(it->second);
        }
    }

    return defaultHelpText();
}
} // namespace didi_compensator::editor
