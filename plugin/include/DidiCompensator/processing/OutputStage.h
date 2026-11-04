#pragma once

#include "Settings.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace didi_compensator::processing {

// Post-processing gain/polarity and 5 ms linear wet/dry transitions. Raw input
// is retained after common lookahead but before correction, keeping latency
// equal on the wet and dry paths.
class OutputStage
{
public:
    void prepare(double sampleRate, int channels, int maximumBlockSize)
    {
        dry.setSize(channels, maximumBlockSize);
        for(auto& value : gains)
            value.reset(sampleRate, 0.005);
        for(auto& value : wet)
            value.reset(sampleRate, 0.005);
        initialised = false;
    }

    void capture(const juce::AudioBuffer<float>& input, const Settings& settings) noexcept
    {
        const auto count = std::min(input.getNumChannels(), dry.getNumChannels());
        for(int channel = 0; channel < count; ++channel) {
            const auto index = static_cast<size_t>(channel);
            dry.copyFrom(channel, 0, input, channel, 0, input.getNumSamples());
            const auto gain =
                juce::Decibels::decibelsToGain(settings.gainDb[index]) * (settings.inverted[index] ? -1.0f : 1.0f);
            const auto mix = settings.compensationEnabled && settings.enabled[index] ? 1.0f : 0.0f;
            if(! initialised) {
                gains[index].setCurrentAndTargetValue(gain);
                wet[index].setCurrentAndTargetValue(mix);
            } else {
                gains[index].setTargetValue(gain);
                wet[index].setTargetValue(mix);
            }
        }
        initialised = true;
    }

    [[nodiscard]] auto wetActive(int channel) const noexcept -> bool
    {
        const auto& value = wet[static_cast<size_t>(channel)];
        return value.getCurrentValue() > 0.0f || value.getTargetValue() > 0.0f;
    }

    void apply(juce::AudioBuffer<float>& buffer) noexcept
    {
        const auto count = std::min(buffer.getNumChannels(), dry.getNumChannels());
        for(int channel = 0; channel < count; ++channel) {
            auto* samples = buffer.getWritePointer(channel);
            const auto* original = dry.getReadPointer(channel);
            auto& gain = gains[static_cast<size_t>(channel)];
            auto& mix = wet[static_cast<size_t>(channel)];
            for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
                const auto amount = mix.getNextValue();
                samples[sample] =
                    (original[sample] + amount * (samples[sample] - original[sample])) * gain.getNextValue();
            }
        }
    }

private:
    juce::AudioBuffer<float> dry;
    std::array<juce::SmoothedValue<float>, maximumSupportedChannelCount> gains, wet;
    bool initialised {false};
};
} // namespace didi_compensator::processing
