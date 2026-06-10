#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace didi_compensate {

/**
 * JSON persistence layer for the processor parameter state.
 *
 * The serializer keeps session state readable, supports compatibility
 * migrations, and is used by the plugin and standalone builds for save/load.
 */
class JsonSerializer
{
public:
    static void serialize(const juce::AudioProcessorValueTreeState& parameters, juce::OutputStream& output);
    static juce::Result deserialize(juce::InputStream& input, juce::AudioProcessorValueTreeState& parameters);
};

} // namespace didi_compensate
