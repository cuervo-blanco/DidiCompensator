#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace audio_plugin {

class JsonSerializer
{
public:
    static void serialize(const juce::AudioProcessorValueTreeState& parameters, juce::OutputStream& output);
    static juce::Result deserialize(juce::InputStream& input, juce::AudioProcessorValueTreeState& parameters);
};

} // namespace audio_plugin
