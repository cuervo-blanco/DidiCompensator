#include "DidiCompensate/core/DelayBuffer.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_plugin::core {

void DelayBuffer::initialize(int numChannels, int bufferSize, int numBlocks)
{
    const auto newNumSamples = bufferSize * numBlocks;
    dataBuffer.setSize(numChannels, newNumSamples);
    this->bufferSize = bufferSize;
    blockSize = numBlocks;
}

/**
 * @brief Copies samples from source into destination channel and updates the write index
 **/
void DelayBuffer::pushBuffer(int destChannel, const float* source)
{
    const auto destStartSample = writeIdx * bufferSize;
    dataBuffer.copyFrom(destChannel, destStartSample, source, bufferSize);
    writeIdx = (writeIdx + 1) % blockSize;
}

/**
 * @brief Copies samples from source into all channels and updates the write index
 **/
void DelayBuffer::pushBuffer(juce::AudioBuffer<float>* source)
{
    for(int destChannel = 0; destChannel < source->getNumChannels(); ++destChannel) {
        const auto* channelData = source->getReadPointer(destChannel);
        const auto destStartSample = writeIdx * bufferSize;

        dataBuffer.copyFrom(destChannel, destStartSample, channelData, bufferSize);
    }
    writeIdx = (writeIdx + 1) % blockSize;
}

juce::AudioBuffer<float> DelayBuffer::getLinearBuffer(int Ch)
{
    juce::AudioBuffer<float> res;
    res.setSize(1, dataBuffer.getNumSamples());
    if(writeIdx == 0) {
        res.copyFrom(0, 0, dataBuffer, Ch, 0, dataBuffer.getNumSamples());
    } else {
        res.copyFrom(0, 0, dataBuffer, Ch, writeIdx * bufferSize, dataBuffer.getNumSamples() - (writeIdx * bufferSize));
        res.copyFrom(0, dataBuffer.getNumSamples() - (writeIdx * bufferSize), dataBuffer, Ch, 0, writeIdx * bufferSize);
    }
    return res;
}

const float* DelayBuffer::getLinearBufferPtr(int Ch)
{
    tmpBuffer.clear();
    tmpBuffer.setSize(1, dataBuffer.getNumSamples());
    if(writeIdx == 0) {
        tmpBuffer.copyFrom(0, 0, dataBuffer, Ch, 0, dataBuffer.getNumSamples());
    } else {
        tmpBuffer.copyFrom(
            0, 0, dataBuffer, Ch, writeIdx * bufferSize, dataBuffer.getNumSamples() - (writeIdx * bufferSize));
        tmpBuffer.copyFrom(
            0, dataBuffer.getNumSamples() - (writeIdx * bufferSize), dataBuffer, Ch, 0, writeIdx * bufferSize);
    }

    const float* res = tmpBuffer.getReadPointer(0);

    return res;
}

juce::AudioBuffer<float> DelayBuffer::getLastBuffer(int Ch)
{
    juce::AudioBuffer<float> res;
    res.setSize(1, bufferSize);
    if(writeIdx == 0) {
        int idx = dataBuffer.getNumSamples() - bufferSize - 1;
        res.copyFrom(0, 0, dataBuffer, Ch, idx, bufferSize);
    } else {
        res.copyFrom(0, 0, dataBuffer, Ch, (writeIdx - 1) * bufferSize, bufferSize);
    }
    return res;
}

float DelayBuffer::getMaxAmplitude(int Ch)
{
    float maxSample = 0;
    for(int i = 0; i < dataBuffer.getNumSamples(); i++) {
        float actSample = dataBuffer.getSample(Ch, i);
        if(actSample > maxSample) {
            maxSample = actSample;
        }
    }
    return maxSample;
}

float DelayBuffer::getLastBlockAmplitude(int Ch)
{
    float maxSample = 0;
    int idx = 0;

    if(writeIdx == 0) {
        idx = blockSize - 1;
    } else {
        idx = writeIdx - 1;
    }

    for(int i = idx * bufferSize; i < (idx + 1) * bufferSize; i++) {
        float actSample = dataBuffer.getSample(Ch, i);
        if(actSample > maxSample) {
            maxSample = actSample;
        }
    }
    return maxSample;
}

float DelayBuffer::getMiddleBlockAmplitude(int Ch)
{
    float maxSample = 0;
    int difPosAnalisis = blockSize / 2;
    int in = 0;
    if(writeIdx - 1 >= difPosAnalisis) {
        in = (writeIdx - 1) - difPosAnalisis;
    } else {
        in = blockSize - (difPosAnalisis - (writeIdx - 1));
    }

    for(int i = in * bufferSize; i < (in + 1) * bufferSize; i++) {
        float actSample = dataBuffer.getSample(Ch, i);
        if(actSample > maxSample) {
            maxSample = actSample;
        }
    }
    return maxSample;
}

float DelayBuffer::getAverageAmplitude(int Ch)
{
    float promSample = 0;
    for(int i = 0; i < dataBuffer.getNumSamples(); i++) {
        promSample += abs(dataBuffer.getSample(Ch, i));
    }
    promSample = promSample / dataBuffer.getNumSamples();
    return promSample;
}
} //namespace audio_plugin::core
