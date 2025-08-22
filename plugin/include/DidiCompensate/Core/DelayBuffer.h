#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin::core {
class DelayBuffer
{
public:
    DelayBuffer();
    ~DelayBuffer();

    void initialize(int numCh, int buffSize, int numVueltas);
    void pushBuffer(int destChannel, const float* source);
    void pushBuffer(juce::AudioBuffer<float>* source);
    juce::AudioBuffer<float> getLinearBuffer(int Ch);
    const float* getLinearBufferPtr(int Ch);
    juce::AudioBuffer<float> getLastBuffer(int Ch);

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
    int relBuff;
    juce::AudioBuffer<float> tmpBuffer;
};
} // namespace audio_plugin::core
