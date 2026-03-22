#include "DidiCompensate/core/RingBuffer.h"
#include "DidiCompensate/core/Utils.h"

#include <algorithm>

namespace audio_plugin::core {
RingBuffer::~RingBuffer()
{
    deallocate();
}

void RingBuffer::allocate(int channels, uint32_t bufferSize)
{
    deallocate();

    size = nextPowerOfTwo(bufferSize);
    numChannels = channels;
    writeHead = 0;
    writePosition = 0;

    internalBuffer.setSize(channels, static_cast<int>(size));
    internalBuffer.clear();
}

void RingBuffer::deallocate()
{
    internalBuffer.setSize(0, 0);
    internalBuffer = {};

    writeHead = 0;
    numChannels = 0;
    size = 0;
    writePosition = 0;
}

RingBufferStatus RingBuffer::store(const juce::AudioBuffer<float>* sourceBuffer, int writeOffset)
{
    if(sourceBuffer == nullptr || size == 0) {
        return RingBufferStatus::invalidArguments;
    }

    const auto numSamples = sourceBuffer->getNumSamples();
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    if(static_cast<uint32_t>(numSamples) > size) {
        return RingBufferStatus::overrun;
    }

    const auto mask = static_cast<int64_t>(size - 1u);
    const auto writeStart = writePosition + static_cast<int64_t>(writeOffset);

    for(int channel = 0; channel < std::min(numChannels, sourceBuffer->getNumChannels()); ++channel) {
        for(int sample = 0; sample < numSamples; ++sample) {
            const auto destinationIndex = static_cast<int>((writeStart + sample) & mask);
            internalBuffer.setSample(channel, destinationIndex, sourceBuffer->getSample(channel, sample));
        }
    }

    writePosition = writeStart + numSamples;
    writeHead = static_cast<int>(writePosition & mask);
    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetch(int numSamples, juce::AudioBuffer<float>* destination, int delaySamples)
{
    if(destination == nullptr) {
        return RingBufferStatus::invalidArguments;
    }

    const auto channelCount = std::min(numChannels, destination->getNumChannels());
    for(int channel = 0; channel < channelCount; ++channel) {
        auto status = fetch(destination, channel, channel, numSamples, delaySamples);
        if(status != RingBufferStatus::ok) {
            return status;
        }
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destination,
                                   int destChannel,
                                   int sourceChannel,
                                   int numSamples,
                                   int delaySamples)
{
    return fetch(destination, destChannel, sourceChannel, numSamples, delaySamples, 1.0f);
}

RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destination,
                                   int destChannel,
                                   int sourceChannel,
                                   int numSamples,
                                   int delaySamples,
                                   float gain)
{
    auto status = validateRequest(destChannel, sourceChannel, numSamples);
    if(status != RingBufferStatus::ok) {
        return status;
    }

    const auto readStart = writePosition - numSamples - static_cast<int64_t>(delaySamples);
    for(int sample = 0; sample < numSamples; ++sample) {
        destination->setSample(destChannel, sample, gain * readSample(sourceChannel, readStart + sample));
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination, int numSamples, int delaySamples)
{
    if(destination == nullptr) {
        return RingBufferStatus::invalidArguments;
    }

    const auto channelCount = std::min(numChannels, destination->getNumChannels());
    for(int channel = 0; channel < channelCount; ++channel) {
        auto status = fetchAdd(destination, channel, channel, numSamples, delaySamples);
        if(status != RingBufferStatus::ok) {
            return status;
        }
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination,
                                      int destChannel,
                                      int sourceChannel,
                                      int numSamples,
                                      int delaySamples)
{
    return fetchAdd(destination, destChannel, sourceChannel, numSamples, delaySamples, 1.0f);
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination,
                                      int destChannel,
                                      int sourceChannel,
                                      int numSamples,
                                      int delaySamples,
                                      float gain)
{
    auto status = validateRequest(destChannel, sourceChannel, numSamples);
    if(status != RingBufferStatus::ok) {
        return status;
    }

    const auto readStart = writePosition - numSamples - static_cast<int64_t>(delaySamples);
    for(int sample = 0; sample < numSamples; ++sample) {
        const auto value =
            destination->getSample(destChannel, sample) + (gain * readSample(sourceChannel, readStart + sample));
        destination->setSample(destChannel, sample, value);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* destination,
                                               int destChannel,
                                               int sourceChannel,
                                               int numSamples,
                                               int delaySamples1,
                                               int delaySamples2,
                                               int numSamplesToInterp)
{
    auto status = validateRequest(destChannel, sourceChannel, numSamples);
    if(status != RingBufferStatus::ok) {
        return status;
    }

    const auto transitionSamples = std::max(1, std::min(numSamplesToInterp, numSamples));
    const auto oldReadStart = writePosition - numSamples - static_cast<int64_t>(delaySamples1);
    const auto newReadStart = writePosition - numSamples - static_cast<int64_t>(delaySamples2);

    for(int sample = 0; sample < transitionSamples; ++sample) {
        const auto alpha = static_cast<float>(sample) / static_cast<float>(transitionSamples);
        const auto oldValue = readSample(sourceChannel, oldReadStart + sample);
        const auto newValue = readSample(sourceChannel, newReadStart + sample);
        destination->setSample(destChannel, sample, juce::jmap(alpha, oldValue, newValue));
    }

    for(int sample = transitionSamples; sample < numSamples; ++sample) {
        destination->setSample(destChannel, sample, readSample(sourceChannel, newReadStart + sample));
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchInterpolatedAdd(juce::AudioBuffer<float>* destination,
                                                  int destChannel,
                                                  int sourceChannel,
                                                  int numSamples,
                                                  int delaySamples1,
                                                  int delaySamples2,
                                                  int numSamplesToInterp)
{
    auto status = validateRequest(destChannel, sourceChannel, numSamples);
    if(status != RingBufferStatus::ok) {
        return status;
    }

    const auto transitionSamples = std::max(1, std::min(numSamplesToInterp, numSamples));
    const auto oldReadStart = writePosition - numSamples - static_cast<int64_t>(delaySamples1);
    const auto newReadStart = writePosition - numSamples - static_cast<int64_t>(delaySamples2);

    for(int sample = 0; sample < transitionSamples; ++sample) {
        const auto alpha = static_cast<float>(sample) / static_cast<float>(transitionSamples);
        const auto oldValue = readSample(sourceChannel, oldReadStart + sample);
        const auto newValue = readSample(sourceChannel, newReadStart + sample);
        const auto value = destination->getSample(destChannel, sample) + juce::jmap(alpha, oldValue, newValue);
        destination->setSample(destChannel, sample, value);
    }

    for(int sample = transitionSamples; sample < numSamples; ++sample) {
        const auto value =
            destination->getSample(destChannel, sample) + readSample(sourceChannel, newReadStart + sample);
        destination->setSample(destChannel, sample, value);
    }

    return RingBufferStatus::ok;
}

int32_t RingBuffer::getOffset(int numSamples, int delaySamples)
{
    if(size == 0) {
        return 0;
    }

    const auto mask = static_cast<int64_t>(size - 1u);
    const auto readStart = writePosition - numSamples - static_cast<int64_t>(delaySamples);
    return static_cast<int32_t>(readStart & mask);
}

float RingBuffer::readSample(int sourceChannel, int64_t absoluteSampleIndex) const
{
    if(size == 0 || sourceChannel < 0 || sourceChannel >= numChannels) {
        return 0.0f;
    }

    const auto oldestValidSample = std::max<int64_t>(0, writePosition - static_cast<int64_t>(size));
    if(absoluteSampleIndex < oldestValidSample || absoluteSampleIndex >= writePosition) {
        return 0.0f;
    }

    const auto mask = static_cast<int64_t>(size - 1u);
    const auto sourceIndex = static_cast<int>(absoluteSampleIndex & mask);
    return internalBuffer.getSample(sourceChannel, sourceIndex);
}

RingBufferStatus RingBuffer::validateRequest(int destChannel, int sourceChannel, int numSamples) const
{
    if(size == 0 || numSamples < 0) {
        return RingBufferStatus::invalidArguments;
    }

    if(destChannel < 0 || destChannel >= internalBuffer.getNumChannels()) {
        return RingBufferStatus::invalidArguments;
    }

    if(sourceChannel < 0 || sourceChannel >= numChannels) {
        return RingBufferStatus::invalidArguments;
    }

    return RingBufferStatus::ok;
}
} // namespace audio_plugin::core
