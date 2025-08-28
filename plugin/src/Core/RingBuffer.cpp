#include "DidiCompensate/core/RingBuffer.h"
#include "DidiCompensate/core/Interpolation.h"
#include "DidiCompensate/core/Utils.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>

namespace audio_plugin::core {
RingBuffer::~RingBuffer()
{
    deallocate();
}

/**
* @brief Initializes the Ring Buffer's internal buffer to specified number of channels and buffer size.
* Initializes the interpolator and sets all time bounds members to 0.
**/
void RingBuffer::allocate(int channels, uint32_t bufferSize)
{
    deallocate();

    bufferSize = nextPowerOfTwo(bufferSize);

    internalBuffer.setSize(channels, static_cast<int>(bufferSize));
    internalBuffer.clear();
    numChannels = channels;
    size = bufferSize;
    interpolator.initialise(channels);

    for(auto& b : boundsLog) {
        b.start = 0;
        b.end = 0;
        b.sequenceNumber = 0;
    }
    boundsLogHead = 0;
}

/**
* @brief Empties internal buffer and Bounds, resets number of channels and ring buffer capacity.
**/
void RingBuffer::deallocate()
{
    internalBuffer.setSize(0, 0);
    internalBuffer = {};

    numChannels = 0;
    size = 0;

    for(auto& b : boundsLog) {
        b = {};
    }
    boundsLogHead = 0;
}

/**
* @brief Writes a block of audio data to the internal buffer.
* It makes sure new data lands safely—using free space when available,
* otherwise protecting what’s unread and wrapping to the start to keep writing.
**/
RingBufferStatus RingBuffer::store(const juce::AudioBuffer<float>* sourceBuffer, int writeOffset)
{
    const auto numSamples = static_cast<uint32_t>(sourceBuffer->getNumSamples());

    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    if(numSamples > size) {
        return RingBufferStatus::overrun;
    }

    auto writeStart = (boundsLogHead * numSamples) + static_cast<uint32_t>(writeOffset);
    int64_t writeEnd = writeStart + numSamples;

    if(writeStart < end()) {
        updateBounds(writeStart, writeStart);
    } else if(writeEnd - start() <= size) {
        // do nothing
    } else {
        writeStart = writeStart % size;
        writeEnd = writeStart + numSamples;
    }

    auto const sizeCast = static_cast<int>(size);
    auto const startCast = static_cast<int>(writeStart);
    auto const numSamplesCast = static_cast<int>(numSamples);

    int32_t destStartSample = (sizeCast - startCast) % sizeCast;

    if(writeEnd <= size) {
        copyFromBuffer(&internalBuffer, startCast, sourceBuffer, 0, numSamplesCast);
        writeHead = startCast;
    } else {
        copyFromBuffer(&internalBuffer, sizeCast - destStartSample, sourceBuffer, 0, destStartSample);
        copyFromBuffer(&internalBuffer, 0, sourceBuffer, destStartSample, numSamplesCast - destStartSample);
        writeHead = sizeCast - destStartSample;
    }

    updateBounds(start(), writeEnd);

    return RingBufferStatus::ok;
}
/**
* @brief Copies samples from RingBuffer's internalBuffer to destination.
* @param delaySamples Sets how many samples ago fetch.
**/
RingBufferStatus RingBuffer::fetch(int numSamples, juce::AudioBuffer<float>* destination, int delaySamples)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    const auto startRead = getOffset(numSamples, delaySamples);
    const auto sourceOffset = int(startRead);
    const auto firstChunk = int(size) - sourceOffset;

    if((sourceOffset + numSamples) <= int(size)) {
        copyFromBufferRegion(destination, 0, &internalBuffer, sourceOffset, numSamples);
    } else {
        copyFromBufferRegion(destination, 0, &internalBuffer, sourceOffset, firstChunk);
        copyFromBufferRegion(destination, firstChunk, &internalBuffer, 0, numSamples - (firstChunk));
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destination,
                                   int destChannel,
                                   int sourceChannel,
                                   int numSamples,
                                   int delaySamples)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    const auto startRead = getOffset(numSamples, delaySamples);
    const auto sourceOffset = int(startRead);
    const auto firstChunk = int(size) - sourceOffset;

    if((sourceOffset + numSamples) <= int(size)) {
        copyFromBufferRegion(destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples);
    } else {
        copyFromBufferRegion(destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, firstChunk);
        copyFromBufferRegion(
            destination, destChannel, firstChunk, &internalBuffer, sourceChannel, 0, numSamples - firstChunk);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destination,
                                   int destChannel,
                                   int sourceChannel,
                                   int numSamples,
                                   int delaySamples,
                                   float gain)
{
    int startRead = (((boundsLogHead - 1) * numSamples) - delaySamples) % size;

    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numSamples) <= size) {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples, gain);
    } else {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceOffset, sourceChannel, size - sourceOffset, gain);
        copyFromBufferRegion(destination,
                             destChannel,
                             size - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             0,
                             numSamples - (size - sourceOffset),
                             gain);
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
    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset1 = getOffset(numSamples, delaySamples1);
    int32_t sourceOffset2 = getOffset(numSamples, delaySamples2 - numSamplesToInterp);

    float fact = 1.0f / float(numSamplesToInterp);

    for(int i = 0; i < numSamplesToInterp; i++) {
        float sample1 = internalBuffer.getSample(sourceChannel, sourceOffset1 + i);
        int off = sourceOffset2 - (numSamplesToInterp - i);
        if(off < 0) {
            off = size + off;
        }
        float sample2 = internalBuffer.getSample(sourceChannel, off);
        float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
        destination->setSample(destChannel, i, sample);
    }
    if((sourceOffset2 + (numSamples - numSamplesToInterp)) <= size) {
        copyFromBufferRegion(destination,
                             destChannel,
                             numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             sourceOffset2,
                             numSamples - numSamplesToInterp);

    } else {
        copyFromBufferRegion(destination,
                             destChannel,
                             numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             sourceOffset2,
                             size - sourceOffset2);
        copyFromBufferRegion(destination,
                             destChannel,
                             size - sourceOffset2 + numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             0,
                             (numSamples - (size - sourceOffset2)) - numSamplesToInterp);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination, int numSamples, int delaySamples)
{
    int startRead = (((boundsLogHead - 1) * numSamples) - delaySamples) % size;

    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numSamples) <= size) {
        copyFromBufferRegionAdd(destination, 0, &internalBuffer, sourceOffset, numSamples);
    } else {
        copyFromBufferRegionAdd(destination, 0, &internalBuffer, sourceOffset, size - sourceOffset);
        copyFromBufferRegionAdd(
            destination, size - sourceOffset, &internalBuffer, 0, numSamples - (size - sourceOffset));
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination,
                                      int destChannel,
                                      int sourceChannel,
                                      int numSamples,
                                      int delaySamples)
{
    int startRead = (((boundsLogHead - 1) * numSamples) - delaySamples) % size;

    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numSamples) <= size) {
        copyFromBufferRegionAdd(destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples);
    } else {
        copyFromBufferRegionAdd(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, size - sourceOffset);
        copyFromBufferRegionAdd(destination,
                                destChannel,
                                size - sourceOffset,
                                &internalBuffer,
                                sourceChannel,
                                0,
                                numSamples - (size - sourceOffset));
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination,
                                      int destChannel,
                                      int sourceChannel,
                                      int numSamples,
                                      int delaySamples,
                                      float gain)
{
    int startRead = (((boundsLogHead - 1) * numSamples) - delaySamples) % size;

    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numSamples) <= size) {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples, gain);
    } else {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, size - sourceOffset, gain);
        copyFromBufferRegion(destination,
                             destChannel,
                             size - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             0,
                             numSamples - (size - sourceOffset),
                             gain);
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
    if(numSamples == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset1 = getOffset(numSamples, delaySamples1);
    int32_t sourceOffset2 = getOffset(numSamples, delaySamples2 - numSamplesToInterp);
    if(sourceOffset2 == 65044) {
    }
    auto y1 = internalBuffer.getSample(sourceChannel, sourceOffset1);
    auto y2 = internalBuffer.getSample(sourceChannel, sourceOffset1 + 1);
    auto y3 = internalBuffer.getSample(sourceChannel, sourceOffset2); //
    auto y4 = internalBuffer.getSample(sourceChannel, sourceOffset2 + 1); //
    interpolator.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesToInterp - 2);

    destination->setSample(sourceChannel, 0, y1);
    destination->setSample(sourceChannel, 1, y2);

    for(int i = 0; i < numSamplesToInterp - 2; i++) {
        auto yi = interpolator.getNextValue(sourceChannel, i);
        destination->setSample(sourceChannel, i + 2, yi);
    }
    if((sourceOffset2 + (numSamples - numSamplesToInterp)) <= size) {
        copyFromBufferRegionAdd(destination,
                                destChannel,
                                numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                sourceOffset2,
                                numSamples - numSamplesToInterp);
    } else {
        copyFromBufferRegionAdd(destination,
                                destChannel,
                                numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                size - sourceOffset2,
                                sourceOffset2);
        copyFromBufferRegionAdd(destination,
                                size - sourceOffset2 + numSamplesToInterp,
                                destChannel,
                                &internalBuffer,
                                sourceChannel,
                                0,
                                (numSamples - (size - sourceOffset2)) - numSamplesToInterp);
    }

    return RingBufferStatus::ok;
}

int32_t RingBuffer::getOffset(int numSamples, int delaySamples)
{
    const auto smask = size - 1u;
    const auto previousBlock = boundsLogHead - 1u;

    const auto blockStart = (previousBlock * uint32_t(numSamples)) & smask;
    const auto offset = (blockStart - uint32_t(delaySamples)) & smask;

    return static_cast<int32_t>(offset);
}

inline void RingBuffer::copyFromBuffer(juce::AudioBuffer<float>* destination,
                                       int destStartSample,
                                       const juce::AudioBuffer<float>* sourceBuffer,
                                       int sourceStartSample,
                                       int numSamples)
{
    int minChannels = std::min(sourceBuffer->getNumChannels(), destination->getNumChannels());
    while(--minChannels >= 0) {
        if(sourceStartSample > sourceBuffer->getNumSamples()) {
            continue;
        }
        auto destChannel = minChannels;
        auto sourceChannel = minChannels;
        auto totalSamples = std::min(numSamples, sourceBuffer->getNumSamples() - sourceStartSample);

        destination->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(juce::AudioBuffer<float>* destination,
                                             int destStartSample,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceStartSample,
                                             int numSamples)
{
    int minChannels = std::min(destination->getNumChannels(), sourceBuffer->getNumChannels());
    while(--minChannels >= 0) {
        if(destStartSample > sourceBuffer->getNumSamples()) { // potential bug
            continue;
        }
        auto destChannel = minChannels;
        auto sourceChannel = minChannels;
        auto totalSamples = std::min(numSamples, destination->getNumSamples()); // potential bug
        destination->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(juce::AudioBuffer<float>* destination,
                                             int destChannel,
                                             int destStartSample,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceChannel,
                                             int sourceStartSample,
                                             int numSamples)
{
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destination->getNumSamples());
        destination->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(juce::AudioBuffer<float>* destination,
                                             int destChannel,
                                             int destStartSample,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceChannel,
                                             int sourceStartSample,
                                             int numSamples,
                                             float gain)
{
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destination->getNumSamples());
        addBuffer(destination,
                  destChannel,
                  destStartSample,
                  sourceBuffer,
                  sourceChannel,
                  sourceStartSample,
                  totalSamples,
                  gain);
    }
}

inline void RingBuffer::copyFromBufferRegionAdd(juce::AudioBuffer<float>* destination,
                                                int destStartSample,
                                                juce::AudioBuffer<float>* sourceBuffer,
                                                int sourceStartSample,
                                                int numSamples)
{
    int minChannels = std::min(destination->getNumChannels(), sourceBuffer->getNumChannels());

    while(--minChannels >= 0) {
        if(destStartSample > sourceBuffer->getNumSamples()) {
            continue;
        }
        auto destChannel = minChannels;
        auto sourceChannel = minChannels;
        auto totalSamples = std::min(numSamples, destination->getNumSamples());
        destination->addFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegionAdd(juce::AudioBuffer<float>* destination,
                                                int destChannel,
                                                int destStartSample,
                                                juce::AudioBuffer<float>* sourceBuffer,
                                                int sourceChannel,
                                                int sourceStartSample,
                                                int numSamples)
{
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destination->getNumSamples());
        destination->addFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::addBuffer(juce::AudioBuffer<float>* destination,
                                  int destChannel,
                                  int destStartSample,
                                  const juce::AudioBuffer<float>* source,
                                  int sourceChannel,
                                  int sourceStartSample,
                                  int numSamples,
                                  float gain)
{
    jassert(juce::isPositiveAndBelow(destChannel, destination->getNumChannels()));
    jassert(destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= destination->getNumSamples());
    jassert(juce::isPositiveAndBelow(sourceChannel, source->getNumChannels()));
    jassert(sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

    if(gain != 0.0f && numSamples > 0) {
        auto* d = destination->getWritePointer(destChannel, destStartSample);
        auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
        if(gain != 1.0f)
            juce::FloatVectorOperations::addWithMultiply(d, s, gain, numSamples);
        else
            juce::FloatVectorOperations::add(d, s, numSamples);
    }
}

void RingBuffer::updateBounds(int64_t newStart, int64_t newEnd)
{
    auto const currentValue = static_cast<int32_t>(boundsLogHead);
    auto const nextPtr = boundsLogHead + 1;
    uint32_t index = nextPtr & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK;

    boundsLog[index].start = newStart;
    boundsLog[index].end = newEnd;
    boundsLog[index].sequenceNumber = nextPtr;

    auto const newValue = static_cast<int32_t>(nextPtr);
    core::atomicCompareAndSwap(currentValue, newValue, (int32_t*) &boundsLogHead);
}

} // namespace audio_plugin::core
