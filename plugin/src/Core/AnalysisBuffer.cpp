#include "DidiCompensate/core/AnalysisBuffer.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_plugin::core {

void AnalysisBuffer::initialize(int numChannels, int bufferSize, int numBlocks)
{
    const auto newNumSamples = bufferSize * numBlocks;
    dataBuffer.setSize(numChannels, newNumSamples);
    this->bufferSize = bufferSize;
    this->numBlocks = numBlocks;
}

/**
 * @brief Copies samples from source into destination channel and updates the write index
 **/
void AnalysisBuffer::pushBuffer(int destChannel, const float* source)
{
    const auto destStartSample = writeIdx * bufferSize;
    dataBuffer.copyFrom(destChannel, destStartSample, source, bufferSize);
    writeIdx = (writeIdx + 1) % numBlocks;
}

/**
 * @brief Copies samples from source into all channels and updates the write index
 **/
void AnalysisBuffer::pushBuffer(juce::AudioBuffer<float>* source)
{
    for(int destChannel = 0; destChannel < source->getNumChannels(); ++destChannel) {
        const auto* channelData = source->getReadPointer(destChannel);
        const auto destStartSample = writeIdx * bufferSize;

        dataBuffer.copyFrom(destChannel, destStartSample, channelData, bufferSize);
    }
    writeIdx = (writeIdx + 1) % numBlocks;
}

/**
 * @brief Returns audio from memory. Copies samples from channel of AnalysisBuffer's internal buffer into a linear buffer.
 * If write index is not 0 it implements a wraparound to fill the linear buffer.
* @returns Linear Buffer juce::AudioBuffer<float>
 **/
juce::AudioBuffer<float> AnalysisBuffer::getLinearBuffer(int sourceChannel)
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
 * @brief Copies samples from channel of AnalysisBuffer's internal buffer into AnalysisBuffer's temp buffer.
 * If write index is not 0 it implements a wraparound to fill the linear buffer.
 * @returns Pointer to temp buffer
 **/
const float* AnalysisBuffer::getLinearBufferPtr(int sourceChannel)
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
 * @brief Returns the previous audio data from memory. Copies the previous block from the AnalysisBuffer's internal buffer and returns it.
 * If writeIdx is 0 it implements wraparound to capture the last block from the buffer.
 * If writeIdx is not 0 it uses the previous index to capture the previous block.
* @returns
 **/
juce::AudioBuffer<float> AnalysisBuffer::getLastBuffer(int sourceChannel)
{
    const auto destChannel = 0;
    const auto destStartSample = 0;

    juce::AudioBuffer<float> lastBuffer;
    lastBuffer.setSize(1, bufferSize);
    if(writeIdx == 0) {
        const auto lastBlockStartSample = dataBuffer.getNumSamples() - bufferSize;
        lastBuffer.copyFrom(destChannel, destStartSample, dataBuffer, sourceChannel, lastBlockStartSample, bufferSize);
    } else {
        const auto lastBlockStartSample = (writeIdx - 1) * bufferSize;
        lastBuffer.copyFrom(destChannel, destStartSample, dataBuffer, sourceChannel, lastBlockStartSample, bufferSize);
    }
    return lastBuffer;
}

/**
* @brief Iterates and compares all samples in the buffer and returns the highest value
**/
float AnalysisBuffer::getMaxAmplitude(int channel)
{
    auto maxSample = 0.0f;
    for(int i = 0; i < dataBuffer.getNumSamples(); i++) {
        auto currentSample = dataBuffer.getSample(channel, i);
        maxSample = std::max(maxSample, currentSample);
    }
    return maxSample;
}

/**
* @brief Iterates and finds the last block's highest amplitude sample.
**/
float AnalysisBuffer::getLastBlockAmplitude(int channel)
{
    auto maxSample = 0.0f;
    auto readIdx = 0;

    if(writeIdx == 0) {
        readIdx = numBlocks - 1;
    } else {
        readIdx = writeIdx - 1;
    }

    const auto startSampleIdx = readIdx * bufferSize;
    const auto readSize = (readIdx + 1) * bufferSize;

    for(int i = startSampleIdx; i < readSize; i++) {
        float currentSample = dataBuffer.getSample(channel, i);
        maxSample = std::max(maxSample, currentSample);
    }
    return maxSample;
}

/**
* @brief Iterates and finds the highest amplitude in the middle block relative to the current block;
**/
float AnalysisBuffer::getReferenceBlockAmplitude(int channel)
{
    auto maxSample = 0.0f;
    int midBlockIdx = numBlocks / 2;
    auto readIdx = 0;
    const auto previousBlockIdx = writeIdx - 1;

    if(previousBlockIdx >= midBlockIdx) {
        readIdx = previousBlockIdx - midBlockIdx;
    } else {
        readIdx = numBlocks - (midBlockIdx - previousBlockIdx);
    }

    const auto startSampleIdx = readIdx * bufferSize;
    const auto readSize = (readIdx + 1) * bufferSize;

    for(int i = startSampleIdx; i < readSize; i++) {
        float currentSample = dataBuffer.getSample(channel, i);
        maxSample = std::max(maxSample, currentSample);
    }
    return maxSample;
}

/**
* @brief Sums the absolute value of all the samples in the buffer and divides by N to get the MAV
**/
double AnalysisBuffer::getMeanAbsoluteValue(int channel)
{
    auto absSum = 0.0;
    for(int i = 0; i < dataBuffer.getNumSamples(); i++) {
        absSum += abs(dataBuffer.getSample(channel, i));
    }
    auto meanAbsolute = absSum / static_cast<float>(dataBuffer.getNumSamples());
    return meanAbsolute;
}
} //namespace audio_plugin::core
