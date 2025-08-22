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

/**
 * @brief Copies samples from channel of DelayBuffer's internal buffer into a linear buffer.
 * If write index is not 0 it implements a wraparound to fill the linear buffer.
 **/
juce::AudioBuffer<float> DelayBuffer::getLinearBuffer(int sourceChannel)
{
    const auto destChannel = 0;
    const auto destStartSample = 0;
    const auto sourceStartSample = 0;

    juce::AudioBuffer<float> linearBuffer;
    const auto numChannels = 1;
    linearBuffer.setSize(numChannels, dataBuffer.getNumSamples());

    if(writeIdx == 0) {
        linearBuffer.copyFrom(
            destChannel, destStartSample, dataBuffer, sourceChannel, sourceStartSample, dataBuffer.getNumSamples());
    } else {
        const auto blockStartSample = writeIdx * bufferSize;
        const auto initialNumSamples = dataBuffer.getNumSamples() - blockStartSample;
        const auto nextDestStartSample = dataBuffer.getNumSamples() - blockStartSample;
        const auto remainingNumSamples = writeIdx * bufferSize;

        linearBuffer.copyFrom(
            destChannel, destStartSample, dataBuffer, sourceChannel, blockStartSample, initialNumSamples);
        linearBuffer.copyFrom(
            destChannel, nextDestStartSample, dataBuffer, sourceChannel, sourceStartSample, remainingNumSamples);
    }
    return linearBuffer;
}

/**
 * @brief Copies samples from channel of DelayBuffer's internal buffer into DelayBuffer's temp buffer.
 * If write index is not 0 it implements a wraparound to fill the linear buffer.
 * @returns Pointer to temp buffer
 **/
const float* DelayBuffer::getLinearBufferPtr(int sourceChannel)
{
    const auto destChannel = 0;
    const auto destStartSample = 0;
    const auto sourceStartSample = 0;

    tmpBuffer.clear();
    const auto numChannels = 1;
    tmpBuffer.setSize(numChannels, dataBuffer.getNumSamples());

    if(writeIdx == 0) {
        tmpBuffer.copyFrom(
            destChannel, destStartSample, dataBuffer, sourceChannel, sourceStartSample, dataBuffer.getNumSamples());
    } else {
        const auto blockStartSample = writeIdx * bufferSize;
        const auto initialNumSamples = dataBuffer.getNumSamples() - blockStartSample;
        const auto nextDestStartSample = dataBuffer.getNumSamples() - blockStartSample;
        const auto remainingNumSamples = writeIdx * bufferSize;

        tmpBuffer.copyFrom(
            destChannel, destStartSample, dataBuffer, sourceChannel, blockStartSample, initialNumSamples);
        tmpBuffer.copyFrom(
            destChannel, nextDestStartSample, dataBuffer, sourceChannel, sourceStartSample, remainingNumSamples);
    }

    const float* linearBufferPointer = tmpBuffer.getReadPointer(0);

    return linearBufferPointer;
}

/**
 * @brief Copies the previous block from the DelayBuffer's internal buffer and returns it.
 * If writeIdx is 0 it implements wraparound to capture the last block from the buffer.
 * If writeIdx is not 0 it uses the previous index to capture the previous block.
 **/
juce::AudioBuffer<float> DelayBuffer::getLastBuffer(int sourceChannel)
{
    const auto destChannel = 0;
    const auto destStartSample = 0;

    juce::AudioBuffer<float> lastBuffer;
    lastBuffer.setSize(1, bufferSize);
    if(writeIdx == 0) {
        const auto lastBlockStartSample = dataBuffer.getNumSamples() - bufferSize - 1;
        lastBuffer.copyFrom(destChannel, destStartSample, dataBuffer, sourceChannel, lastBlockStartSample, bufferSize);
    } else {
        const auto lastBlockStartSample = (writeIdx - 1) * bufferSize;
        lastBuffer.copyFrom(destChannel, destStartSample, dataBuffer, sourceChannel, lastBlockStartSample, bufferSize);
    }
    return lastBuffer;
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
