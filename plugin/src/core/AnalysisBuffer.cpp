#include "DidiCompensator/core/AnalysisBuffer.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace didi_compensator::core {

void AnalysisBuffer::initialize(int numChannels, int newBufferSize, int newNumBlocks)
{
    const auto newNumSamples = newBufferSize * newNumBlocks;
    dataBuffer.setSize(numChannels, newNumSamples);
    dataBuffer.clear();
    bufferSize = newBufferSize;
    numBlocks = newNumBlocks;
    writeIdx = 0;
    blocksWritten = 0;
}

void AnalysisBuffer::clear()
{
    dataBuffer.clear();
    writeIdx = 0;
    blocksWritten = 0;
}

void AnalysisBuffer::pushBuffer(juce::AudioBuffer<float>* source)
{
    jassert(source != nullptr);

    if(source == nullptr || bufferSize <= 0 || numBlocks <= 0) {
        return;
    }

    const auto samplesToCopy = std::min(bufferSize, source->getNumSamples());
    const auto destinationStartSample = writeIdx * bufferSize;

    for(int destChannel = 0; destChannel < source->getNumChannels(); ++destChannel) {
        const auto* channelData = source->getReadPointer(destChannel);

        dataBuffer.copyFrom(destChannel, destinationStartSample, channelData, samplesToCopy);
        if(samplesToCopy < bufferSize) {
            dataBuffer.clear(destChannel, destinationStartSample + samplesToCopy, bufferSize - samplesToCopy);
        }
    }

    for(int destChannel = source->getNumChannels(); destChannel < dataBuffer.getNumChannels(); ++destChannel) {
        dataBuffer.clear(destChannel, destinationStartSample, bufferSize);
    }

    writeIdx = (writeIdx + 1) % numBlocks;
    blocksWritten = std::min(blocksWritten + 1, numBlocks);
}

auto AnalysisBuffer::copyLinearBuffer(int sourceChannel) const -> juce::AudioBuffer<float>
{
    juce::AudioBuffer<float> linearBuffer;
    linearBuffer.setSize(1, dataBuffer.getNumSamples());
    linearBuffer.clear();

    if(bufferSize <= 0 || numBlocks <= 0) {
        return linearBuffer;
    }

    for(int block = 0; block < numBlocks; ++block) {
        const auto sourceBlock = (writeIdx + block) % numBlocks;
        const auto sourceStartSample = sourceBlock * bufferSize;
        const auto destinationStartSample = block * bufferSize;

        linearBuffer.copyFrom(0, destinationStartSample, dataBuffer, sourceChannel, sourceStartSample, bufferSize);
    }

    return linearBuffer;
}
} // namespace didi_compensator::core
