#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin::core {
class DelayBuffer
{
public:
    DelayBuffer() = default;
    ~DelayBuffer() = default;

    void initialize(int numChannels, int bufferSize, int numBlocks);

    void pushBuffer(int destChannel, const float* source);
    void pushBuffer(juce::AudioBuffer<float>* source);

    juce::AudioBuffer<float> getLinearBuffer(int sourceChannel);
    const float* getLinearBufferPtr(int sourceChannel);
    juce::AudioBuffer<float> getLastBuffer(int sourceChannel);

    float getMaxAmplitude(int Ch);
    float getMiddleBlockAmplitude(int Ch);
    float getLastBlockAmplitude(int Ch);
    float getAverageAmplitude(int Ch);

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayBuffer)
    juce::AudioBuffer<float> dataBuffer;
    int writeIdx {0};
    int bufferSize;
    int blockSize;
    juce::AudioBuffer<float> tmpBuffer;
};
} // namespace audio_plugin::core
