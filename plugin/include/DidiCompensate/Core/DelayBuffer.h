#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin::core {
class DelayBuffer {
public:
    DelayBuffer();
    ~DelayBuffer();

    void initialize(int numCh, int buffSize, int numVueltas);
    void pushBuffer(int numCh, const float* inData);
    void pushBuffer(juce::AudioBuffer<float>* inData);
    juce::AudioBuffer<float> getBufferCompleto(int Ch);
    const float* getBufferCompletoPtr(int Ch);
    juce::AudioBuffer<float> getLastBuffer(int Ch);

    float getMax(int Ch);
    float getMaxMiddle(int Ch);
    float getMaxLast(int Ch);
    float getProm(int Ch);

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
