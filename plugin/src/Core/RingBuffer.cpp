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

    for(auto& tb : boundsRing) {
        tb.start = 0;
        tb.end = 0;
        tb.sequenceNumber = 0;
    }
    boundsHead = 0;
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

    for(auto& tb : boundsRing) {
        tb = {};
    }
    boundsHead = 0;
}

/**
* @brief Writes a block of audio data to the internal buffer.
* It makes sure new data lands safely—using free space when available,
* otherwise protecting what’s unread and wrapping to the start to keep writing.
**/
RingBufferStatus RingBuffer::store(const juce::AudioBuffer<float>* sourceBuffer, int writeOffset)
{
    const auto numFrames = static_cast<uint32_t>(sourceBuffer->getNumSamples());

    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    if(numFrames > size) {
        return RingBufferStatus::overrun;
    }

    auto writeStart = (boundsHead * numFrames) + static_cast<uint32_t>(writeOffset);
    int64_t writeEnd = writeStart + numFrames;

    if(writeStart < end()) {
        updateBounds(writeStart, writeStart);
    } else if(writeEnd - start() <= size) {
        // do nothing
    } else {
        writeStart = writeStart % size;
        writeEnd = writeStart + numFrames;
    }

    auto const sizeCast = static_cast<int>(size);
    auto const startCast = static_cast<int>(writeStart);
    auto const numFramesCast = static_cast<int>(numFrames);

    int32_t destStartSample = (sizeCast - startCast) % sizeCast;

    if(writeEnd <= size) {
        copyFromBuffer(startCast, sourceBuffer, 0, numFramesCast, &internalBuffer);
        writeHead = startCast;
    } else {
        copyFromBuffer(sizeCast - destStartSample, sourceBuffer, 0, destStartSample, &internalBuffer);
        copyFromBuffer(0, sourceBuffer, destStartSample, numFramesCast - destStartSample, &internalBuffer);
        writeHead = sizeCast - destStartSample;
    }

    updateBounds(start(), writeEnd);

    return RingBufferStatus::ok;
}
/**
* @brief Copies samples from RingBuffer's internalBuffer to destinationBuffer.
* @param delaySamples Sets the copy delay of a buffer's earlier samples.
**/
RingBufferStatus RingBuffer::fetch(int numSamples, juce::AudioBuffer<float>* destinationBuffer, int delaySamples)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    const auto smask = size - 1u;
    const auto previousBlock = boundsHead - 1u;

    const auto blockStart = (previousBlock * uint32_t(numSamples)) & smask;
    const auto startRead = (blockStart - uint32_t(delaySamples)) & smask;

    const auto sourceOffset = int(startRead);
    const auto firstChunk = int(size) - sourceOffset;

    if((sourceOffset + numSamples) <= int(size)) {
        copyFromBufferRegion(0, destinationBuffer, sourceOffset, &internalBuffer, numSamples);
    } else {
        copyFromBufferRegion(0, destinationBuffer, sourceOffset, &internalBuffer, firstChunk);
        copyFromBufferRegion(firstChunk, destinationBuffer, 0, &internalBuffer, numSamples - (firstChunk));
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destinationBuffer,
                                   uint32_t numFrames,
                                   int delaySamples,
                                   int sourceChannel,
                                   int destinationChannel)
{
    int startRead = (((boundsHead - 1) * numFrames) - delaySamples) % size;

    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numFrames) <= size) {
        copyFromBufferRegion(
            0, destinationBuffer, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel);
    } else {
        copyFromBufferRegion(0,
                             destinationBuffer,
                             sourceOffset,
                             size - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
        copyFromBufferRegion(size - sourceOffset,
                             destinationBuffer,
                             0,
                             numFrames - (size - sourceOffset),
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destinationBuffer,
                                   uint32_t numFrames,
                                   int delaySamples,
                                   int sourceChannel,
                                   int destinationChannel,
                                   float gain)
{
    int startRead = (((boundsHead - 1) * numFrames) - delaySamples) % size;

    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numFrames) <= size) {
        copyFromBufferRegion(
            0, destinationBuffer, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel, gain);
    } else {
        copyFromBufferRegion(0,
                             destinationBuffer,
                             sourceOffset,
                             size - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
        copyFromBufferRegion(size - sourceOffset,
                             destinationBuffer,
                             0,
                             numFrames - (size - sourceOffset),
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
    }

    return RingBufferStatus::ok;
}

int32_t RingBuffer::getOffset(int dlyInSamples, int numFrames)
{
    int startRead = (((boundsHead - 1) * numFrames) - dlyInSamples) % size;
    int32_t offset = (size + startRead) % size;

    return offset;
}

RingBufferStatus RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* destinationBuffer,
                                               uint32_t numFrames,
                                               int delaySamples1,
                                               int delaySamples2,
                                               int sourceChannel,
                                               int destinationChannel,
                                               int numSamplesToInterp)
{
    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset1 = getOffset(delaySamples1, numFrames);
    int32_t sourceOffset2 = getOffset(delaySamples2 - numSamplesToInterp, numFrames);

    float fact = 1.0f / float(numSamplesToInterp);

    for(int i = 0; i < numSamplesToInterp; i++) {
        float sample1 = internalBuffer.getSample(sourceChannel, sourceOffset1 + i);
        int off = sourceOffset2 - (numSamplesToInterp - i);
        if(off < 0) {
            off = size + off;
        }
        float sample2 = internalBuffer.getSample(sourceChannel, off);
        float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
        destinationBuffer->setSample(destinationChannel, i, sample);
    }
    if((sourceOffset2 + (numFrames - numSamplesToInterp)) <= size) {
        copyFromBufferRegion(numSamplesToInterp,
                             destinationBuffer,
                             sourceOffset2,
                             numFrames - numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);

    } else {
        copyFromBufferRegion(numSamplesToInterp,
                             destinationBuffer,
                             sourceOffset2,
                             size - sourceOffset2,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
        copyFromBufferRegion(size - sourceOffset2 + numSamplesToInterp,
                             destinationBuffer,
                             0,
                             (numFrames - (size - sourceOffset2)) - numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples)
{
    int startRead = (((boundsHead - 1) * numFrames) - delaySamples) % size;

    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numFrames) <= size) {
        copyFromBufferRegionAdd(0, destinationBuffer, sourceOffset, numFrames, &internalBuffer);

    } else {
        copyFromBufferRegionAdd(0, destinationBuffer, sourceOffset, size - sourceOffset, &internalBuffer);
        copyFromBufferRegionAdd(
            size - sourceOffset, destinationBuffer, 0, numFrames - (size - sourceOffset), &internalBuffer);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                                      uint32_t numFrames,
                                      int delaySamples,
                                      int sourceChannel,
                                      int destinationChannel)
{
    int startRead = (((boundsHead - 1) * numFrames) - delaySamples) % size;

    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numFrames) <= size) {
        copyFromBufferRegionAdd(
            0, destinationBuffer, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel);
    } else {
        copyFromBufferRegionAdd(0,
                                destinationBuffer,
                                sourceOffset,
                                size - sourceOffset,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
        copyFromBufferRegionAdd(size - sourceOffset,
                                destinationBuffer,
                                0,
                                numFrames - (size - sourceOffset),
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                                      uint32_t numFrames,
                                      int delaySamples,
                                      int sourceChannel,
                                      int destinationChannel,
                                      float gain)
{
    int startRead = (((boundsHead - 1) * numFrames) - delaySamples) % size;

    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset = (size + startRead) % size;

    if((sourceOffset + numFrames) <= size) {
        copyFromBufferRegion(
            0, destinationBuffer, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel, gain);
    } else {
        copyFromBufferRegion(0,
                             destinationBuffer,
                             sourceOffset,
                             size - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
        copyFromBufferRegion(size - sourceOffset,
                             destinationBuffer,
                             0,
                             numFrames - (size - sourceOffset),
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
    }

    return RingBufferStatus::ok;
}

RingBufferStatus RingBuffer::fetchInterpolatedAdd(juce::AudioBuffer<float>* destinationBuffer,
                                                  uint32_t numFrames,
                                                  int delaySamples1,
                                                  int delaySamples2,
                                                  int sourceChannel,
                                                  int destinationChannel,
                                                  int numSamplesToInterp)
{
    if(numFrames == 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset1 = getOffset(delaySamples1, numFrames);
    int32_t sourceOffset2 = getOffset(delaySamples2 - numSamplesToInterp, numFrames);
    if(sourceOffset2 == 65044) {
    }
    auto y1 = internalBuffer.getSample(sourceChannel, sourceOffset1);
    auto y2 = internalBuffer.getSample(sourceChannel, sourceOffset1 + 1);
    auto y3 = internalBuffer.getSample(sourceChannel, sourceOffset2); //
    auto y4 = internalBuffer.getSample(sourceChannel, sourceOffset2 + 1); //
    interpolator.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesToInterp - 2);

    destinationBuffer->setSample(sourceChannel, 0, y1);
    destinationBuffer->setSample(sourceChannel, 1, y2);

    for(int i = 0; i < numSamplesToInterp - 2; i++) {
        auto yi = interpolator.getNextValue(sourceChannel, i);
        destinationBuffer->setSample(sourceChannel, i + 2, yi);
    }
    if((sourceOffset2 + (numFrames - numSamplesToInterp)) <= size) {
        copyFromBufferRegionAdd(numSamplesToInterp,
                                destinationBuffer,
                                sourceOffset2,
                                numFrames - numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);

    } else {
        copyFromBufferRegionAdd(numSamplesToInterp,
                                destinationBuffer,
                                sourceOffset2,
                                size - sourceOffset2,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
        copyFromBufferRegionAdd(size - sourceOffset2 + numSamplesToInterp,
                                destinationBuffer,
                                0,
                                (numFrames - (size - sourceOffset2)) - numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
    }

    return RingBufferStatus::ok;
}
inline void RingBuffer::copyFromBuffer(int destStartSample,
                                       const juce::AudioBuffer<float>* sourceBuffer,
                                       int sourceStartSample,
                                       int numSamples,
                                       juce::AudioBuffer<float>* destinationBuffer)
{
    int minChannels = std::min(sourceBuffer->getNumChannels(), destinationBuffer->getNumChannels());
    while(--minChannels >= 0) {
        if(sourceStartSample > sourceBuffer->getNumSamples()) {
            continue;
        }
        auto destChannel = minChannels;
        auto sourceChannel = minChannels;
        auto totalSamples = std::min(numSamples, sourceBuffer->getNumSamples() - sourceStartSample);

        destinationBuffer->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(int destStartSample,
                                             juce::AudioBuffer<float>* destinationBuffer,
                                             int sourceStartSample,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int numSamples)
{
    int minChannels = std::min(destinationBuffer->getNumChannels(), sourceBuffer->getNumChannels());
    while(--minChannels >= 0) {
        if(destStartSample > sourceBuffer->getNumSamples()) { // potential bug
            continue;
        }
        auto destChannel = minChannels;
        auto sourceChannel = minChannels;
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples()); // potential bug
        destinationBuffer->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(int destStartSample,
                                             juce::AudioBuffer<float>* destinationBuffer,
                                             int sourceStartSample,
                                             int numSamples,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceChannel,
                                             int destinationChannel)
{
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        destinationBuffer->copyFrom(
            destinationChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(int destStartSample,
                                             juce::AudioBuffer<float>* destinationBuffer,
                                             int sourceStartSample,
                                             int numSamples,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceChannel,
                                             int destinationChannel,
                                             float gain)
{
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        addBuffer(destinationChannel,
                  destinationBuffer,
                  destStartSample,
                  sourceBuffer,
                  sourceChannel,
                  sourceStartSample,
                  totalSamples,
                  gain);
    }
}

inline void RingBuffer::copyFromBufferRegionAdd(int destStartSample,
                                                juce::AudioBuffer<float>* destinationBuffer,
                                                int sourceStartSample,
                                                int numSamples,
                                                juce::AudioBuffer<float>* sourceBuffer)
{
    int minChannels = std::min(destinationBuffer->getNumChannels(), sourceBuffer->getNumChannels());

    while(--minChannels >= 0) {
        if(destStartSample > sourceBuffer->getNumSamples()) {
            continue;
        }
        auto destChannel = minChannels;
        auto sourceChannel = minChannels;
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        destinationBuffer->addFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegionAdd(int destStartSample,
                                                juce::AudioBuffer<float>* destinationBuffer,
                                                int sourceStartSample,
                                                int numSamples,
                                                juce::AudioBuffer<float>* sourceBuffer,
                                                int sourceChannel,
                                                int destinationChannel)
{
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        destinationBuffer->addFrom(
            destinationChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::addBuffer(int destChannel,
                                  juce::AudioBuffer<float>* dest,
                                  int destStartSample,
                                  const juce::AudioBuffer<float>* source,
                                  int sourceChannel,
                                  int sourceStartSample,
                                  int numSamples,
                                  float gain)
{
    jassert(juce::isPositiveAndBelow(destChannel, dest->getNumChannels()));
    jassert(destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
    jassert(juce::isPositiveAndBelow(sourceChannel, source->getNumChannels()));
    jassert(sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

    if(gain != 0.0f && numSamples > 0) {
        auto* d = dest->getWritePointer(destChannel, destStartSample);
        auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
        if(gain != 1.0f)
            juce::FloatVectorOperations::addWithMultiply(d, s, gain, numSamples);
        else
            juce::FloatVectorOperations::add(d, s, numSamples);
    }
}

void RingBuffer::updateBounds(int64_t newStart, int64_t newEnd)
{
    auto const currentValue = static_cast<int32_t>(boundsHead);
    auto const nextPtr = boundsHead + 1;
    uint32_t index = nextPtr & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK;

    boundsRing[index].start = newStart;
    boundsRing[index].end = newEnd;
    boundsRing[index].sequenceNumber = nextPtr;

    auto const newValue = static_cast<int32_t>(nextPtr);
    core::atomicCompareAndSwap(currentValue, newValue, (int32_t*) &boundsHead);
}

} // namespace audio_plugin::core
