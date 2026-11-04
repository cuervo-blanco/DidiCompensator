#pragma once

#include "DidiCompensator/AppearanceMode.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/processing/Options.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace didi_compensator {

/**
 * JSON persistence layer for the processor parameter state.
 *
 * The serializer keeps session state readable, supports compatibility
 * migrations, and is used by the plugin and standalone builds for save/load.
 */
class JsonSerializer
{
public:
    static constexpr int maximumSerializedChannels = processing::maximumSupportedChannelCount;

    struct AdditionalState {
        std::array<juce::String, maximumSerializedChannels> channelNames;
        std::array<bool, maximumSerializedChannels> channelAlignmentEnabled;
        AppearanceMode appearanceMode {AppearanceMode::dark};
        bool hasAppearanceMode {false};
        dsp::AdaptiveFirFilter::Calibration calibration;
    };

    static void serialize(const juce::AudioProcessorValueTreeState& parameters,
                          const AdditionalState& additionalState,
                          juce::OutputStream& output);
    static auto deserialize(juce::InputStream& input,
                            juce::AudioProcessorValueTreeState& parameters,
                            AdditionalState& additionalState) -> juce::Result;
};

} // namespace didi_compensator
