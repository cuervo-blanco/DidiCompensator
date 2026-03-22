#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <cstdint>

namespace audio_plugin::core {
enum class RingBufferStatus : int8_t { ok = 0, bufferUnderrun = 1, invalidArguments = 2, overrun = 3, cpuOverload = 4 };

class RingBuffer
{
public:
    RingBuffer() = default;
    ~RingBuffer();

    void allocate(int channels, uint32_t bufferSize);
    void deallocate();

    RingBufferStatus store(const juce::AudioBuffer<float>* sourceBuffer, int writeOffset);

    RingBufferStatus fetch(int numSamples, juce::AudioBuffer<float>* destination, int delaySamples = 0);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destination,
                           int destChannel,
                           int sourceChannel,
                           int numSamples,
                           int delaySamples);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destination,
                           int destChannel,
                           int sourceChannel,
                           int numSamples,
                           int delaySamples,
                           float gain);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destination, int numSamples, int delaySamples);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destination,
                              int destChannel,
                              int sourceChannel,
                              int numSamples,
                              int delaySamples);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destination,
                              int destChannel,
                              int sourceChannel,
                              int numSamples,
                              int delaySamples,
                              float gain);

    RingBufferStatus fetchInterpolated(juce::AudioBuffer<float>* destination,
                                       int destChannel,
                                       int sourceChannel,
                                       int numSamples,
                                       int delaySamples1,
                                       int delaySamples2,
                                       int numSamplesToInterp);

    RingBufferStatus fetchInterpolatedAdd(juce::AudioBuffer<float>* destination,
                                          int destChannel,
                                          int sourceChannel,
                                          int numSamples,
                                          int delaySamples1,
                                          int delaySamples2,
                                          int numSamplesToInterp);

    int32_t getOffset(int numSamples, int delaySamples);

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)
    int writeHead {0};
    int numChannels {0};
    uint32_t size {0};
    int64_t writePosition {0};
    juce::AudioBuffer<float> internalBuffer;

    [[nodiscard]] float readSample(int sourceChannel, int64_t absoluteSampleIndex) const;
    RingBufferStatus validateRequest(int destChannel, int sourceChannel, int numSamples) const;
};
} // namespace audio_plugin::core
