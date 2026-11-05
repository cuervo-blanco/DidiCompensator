#pragma once
#include "DidiCompensator/PluginProcessor.h"
#include <doctest/doctest.h>
namespace didi_compensator::testing {
// Writes a plain value the way a host or editor does, so the parameter snaps and
// notifies its listeners.
inline void set(AudioPluginAudioProcessor& processor, juce::StringRef id, float plainValue)
{
    auto* parameter = processor.getValueTreeState().getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
}
// The plain value the audio thread reads.
inline auto raw(AudioPluginAudioProcessor& processor, juce::StringRef id) -> float
{
    auto* value = processor.getValueTreeState().getRawParameterValue(id);
    REQUIRE(value != nullptr);
    return value->load();
}
} // namespace didi_compensator::testing
