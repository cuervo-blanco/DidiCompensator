#pragma once

#include <juce_core/juce_core.h>

// Hosts key automation on these strings and saved sessions store them, so changing
// one breaks existing projects. Add new IDs instead of renaming existing ones.
namespace didi_compensator::parameter_ids {
inline constexpr auto compensationEnabled = "compensationEnabled";
inline constexpr auto referenceChannel = "referenceChannel";
inline constexpr auto analysisThreshold = "analysisThreshold";
inline constexpr auto minimumConfidence = "minimumConfidence";
inline constexpr auto analysisWindowSize = "analysisWindowSize";
inline constexpr auto framesPerSecond = "framesPerSecond";
inline constexpr auto phaseAssistMode = "phaseAssistMode";
inline constexpr auto adaptiveFirEnabled = "adaptiveFirEnabled";
inline constexpr auto adaptiveFirMode = "adaptiveFirMode";
inline constexpr auto adaptiveFirTapCount = "adaptiveFirTapCount";
inline constexpr auto adaptiveFirMix = "adaptiveFirMix";
inline constexpr auto adaptiveFirIntensity = "adaptiveFirIntensity";
inline constexpr auto lookahead = "lookahead";
inline constexpr auto trackingResponse = "trackingResponse";

// Channels are zero-based here and one-based in the ID. These allocate, so call
// them from setup or the message thread. An out-of-range channel produces an ID
// that no parameter uses, so a lookup with it finds nothing.
[[nodiscard]] inline auto invertChannelPolarity(int channel) -> juce::String
{
    return "invertChannel" + juce::String(channel + 1) + "Polarity";
}

[[nodiscard]] inline auto channelPostGain(int channel) -> juce::String
{
    return "channel" + juce::String(channel + 1) + "PostGainDb";
}
} // namespace didi_compensator::parameter_ids
