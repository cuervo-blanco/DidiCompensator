#pragma once

#include "DidiCompensator/core/RingBuffer.h"
#include <array>
#include <cmath>

namespace didi_compensator::processing {
inline constexpr std::array<int, 10> lookaheadMilliseconds {0, 5, 10, 20, 40, 80, 120, 160, 250, 500};
inline constexpr int maximumLookaheadIndex = static_cast<int>(lookaheadMilliseconds.size()) - 1;

inline auto lookaheadSamples(int index, double sampleRate) noexcept -> int
{
    return static_cast<int>(std::lround(
        sampleRate * lookaheadMilliseconds[static_cast<size_t>(juce::jlimit(0, maximumLookaheadIndex, index))]
        / 1000.0));
}

// Analysis reads live input; this buffer holds the audio back before correction.
// Fixed read taps are crossfaded, rather than swept, when latency is changed.
class LookaheadBuffer
{
public:
    void prepare(double sampleRate, int channels, int maximumBlockSize, int initialDelay)
    {
        maximumDelay = lookaheadSamples(maximumLookaheadIndex, sampleRate);
        history.allocate(channels, static_cast<uint32_t>(maximumDelay + 2 * maximumBlockSize + 2));
        previous.setSize(channels, maximumBlockSize);
        transitionLength = std::max(1, juce::roundToInt(sampleRate * 0.005));
        fromDelay = toDelay = juce::jlimit(0, maximumDelay, initialDelay);
        transitionPosition = transitionLength;
    }

    void process(juce::AudioBuffer<float>& audio, int requestedDelay) noexcept
    {
        history.store(&audio, 0);
        if(transitionPosition == transitionLength) {
            fromDelay = toDelay;
            toDelay = juce::jlimit(0, maximumDelay, requestedDelay);
            if(fromDelay != toDelay)
                transitionPosition = 0;
        }
        if(transitionPosition == transitionLength) {
            if(toDelay > 0)
                history.fetch(audio.getNumSamples(), &audio, static_cast<float>(toDelay));
            return;
        }

        history.fetch(audio.getNumSamples(), &previous, static_cast<float>(fromDelay));
        history.fetch(audio.getNumSamples(), &audio, static_cast<float>(toDelay));
        for(int channel = 0; channel < audio.getNumChannels(); ++channel) {
            auto* output = audio.getWritePointer(channel);
            const auto* old = previous.getReadPointer(channel);
            for(int sample = 0; sample < audio.getNumSamples(); ++sample) {
                const auto mix = std::min(
                    1.0f, static_cast<float>(transitionPosition + sample + 1) / static_cast<float>(transitionLength));
                output[sample] = old[sample] + mix * (output[sample] - old[sample]);
            }
        }
        transitionPosition = std::min(transitionLength, transitionPosition + audio.getNumSamples());
    }

private:
    core::RingBuffer history;
    juce::AudioBuffer<float> previous;
    int maximumDelay {0}, fromDelay {0}, toDelay {0}, transitionLength {1}, transitionPosition {1};
};
} // namespace didi_compensator::processing
