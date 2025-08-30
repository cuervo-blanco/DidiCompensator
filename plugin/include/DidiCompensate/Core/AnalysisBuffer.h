#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin::core {
class AnalysisBuffer
{
public:
    AnalysisBuffer() = default;
    ~AnalysisBuffer() = default;

    void initialize(int numChannels, int bufferSize, int numBlocks);

    void pushBuffer(int destChannel, const float* source);
    void pushBuffer(juce::AudioBuffer<float>* source);

    juce::AudioBuffer<float> getLinearBuffer(int sourceChannel);
    const float* getLinearBufferPtr(int sourceChannel);
    juce::AudioBuffer<float> getLastBuffer(int sourceChannel);

    float getMaxAmplitude(int channel);
    float getReferenceBlockAmplitude(int channel);
    float getLastBlockAmplitude(int channel);
    double getMeanAbsoluteValue(int channel);

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnalysisBuffer)
    juce::AudioBuffer<float> dataBuffer;
    juce::AudioBuffer<float> tmpBuffer;
    int writeIdx {0};
    int bufferSize;
    int numBlocks;
};
} // namespace audio_plugin::core
