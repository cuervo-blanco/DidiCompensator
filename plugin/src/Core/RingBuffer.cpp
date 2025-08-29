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
 * @brief Copy a past window from the ring into @p destination.
 * Copies @p numSamples per channel starting @p delaySamples in the past (per getOffset),
 * writing at index 0 of @p destination.
 * @return RingBufferStatus::ok on success.
 */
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

/**
 * @brief Copy a past window from internalBuffer[channel] into destination[channel].
 * Copies @p numSamples from @p sourceChannel to @p destChannel, starting
 * @p delaySamples in the past (per getOffset). Writes at index 0 of @p destination.
 * @return RingBufferStatus::ok on success.
 */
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

/**
 * @brief Copy a past window with gain from internalBuffer to @p destination.
 * Copies @p numSamples from @p sourceChannel to @p destChannel starting
 * @p delaySamples in the past (per getOffset), writing at index 0 and applying
 * multiplicative @p gain.
 * @return RingBufferStatus::ok on success.
 */
RingBufferStatus RingBuffer::fetch(juce::AudioBuffer<float>* destination,
                                   int destChannel,
                                   int sourceChannel,
                                   int numSamples,
                                   int delaySamples,
                                   float gain)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    const auto startRead = getOffset(numSamples, delaySamples);
    const auto sourceOffset = int(startRead);
    const auto firstChunk = int(size) - sourceOffset;

    if((sourceOffset + numSamples) <= int(size)) {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples, gain);
    } else {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, firstChunk, gain);
        copyFromBufferRegion(
            destination, destChannel, firstChunk, &internalBuffer, sourceChannel, 0, numSamples - firstChunk, gain);
    }

    return RingBufferStatus::ok;
}

/**
 * @brief Fetch with a linear crossfade between two delays.
 * Writes @p numSamples to @p destination[@p destChannel] from @p sourceChannel,
 * interpolating from @p delaySamples1 to @p delaySamples2 over the first
 * @p numSamplesToInterp samples, then reading from @p delaySamples2 for the rest.
 * @return RingBufferStatus::ok on success.
 */
RingBufferStatus RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* destination,
                                               int destChannel,
                                               int sourceChannel,
                                               int numSamples,
                                               int delaySamples1,
                                               int delaySamples2,
                                               int numSamplesToInterp)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    auto sourceOffset1 = getOffset(numSamples, delaySamples1);
    auto sourceOffset2 = getOffset(numSamples, delaySamples2 - numSamplesToInterp);

    float fact = 1.0f / float(numSamplesToInterp);

    for(int i = 0; i < numSamplesToInterp; i++) {
        float sample1 = internalBuffer.getSample(sourceChannel, sourceOffset1 + i);
        int off = sourceOffset2 - (numSamplesToInterp - i);
        if(off < 0) {
            off = (int) size + off;
        }
        float sample2 = internalBuffer.getSample(sourceChannel, off);
        float sample = (sample1 * (1 - (fact * (float) i))) + (sample2 * (fact * (float) i));
        destination->setSample(destChannel, i, sample);
    }

    const auto firstChunk = int(size) - sourceOffset2;
    const auto samplesToCopy = numSamples - numSamplesToInterp;

    if((sourceOffset2 + samplesToCopy) <= (int) size) {
        copyFromBufferRegion(
            destination, destChannel, numSamplesToInterp, &internalBuffer, sourceChannel, sourceOffset2, samplesToCopy);
    } else {
        copyFromBufferRegion(
            destination, destChannel, numSamplesToInterp, &internalBuffer, sourceChannel, sourceOffset2, firstChunk);
        copyFromBufferRegion(destination,
                             destChannel,
                             firstChunk + numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             0,
                             (numSamples - firstChunk) - numSamplesToInterp);
    }

    return RingBufferStatus::ok;
}

/**
 * @brief Add a past window into @p destination.
 * Adds @p numSamples per channel starting @p delaySamples in the past (per getOffset) at index 0.
 * @return RingBufferStatus::ok on success.
 */
RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination, int numSamples, int delaySamples)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    const auto startRead = getOffset(numSamples, delaySamples);
    const auto sourceOffset = int(startRead);
    const auto firstChunk = int(size) - sourceOffset;

    if((sourceOffset + numSamples) <= (int) size) {
        copyFromBufferRegionAdd(destination, 0, &internalBuffer, sourceOffset, numSamples);
    } else {
        copyFromBufferRegionAdd(destination, 0, &internalBuffer, sourceOffset, firstChunk);
        copyFromBufferRegionAdd(destination, firstChunk, &internalBuffer, 0, numSamples - firstChunk);
    }

    return RingBufferStatus::ok;
}

/**
 * @brief Add a past window from @p sourceChannel into @p destination[@p destChannel].
 * Adds @p numSamples starting @p delaySamples in the past, writing at index 0.
 * @return RingBufferStatus::ok on success.
 */
RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination,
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

    if((sourceOffset + numSamples) <= (int) size) {
        copyFromBufferRegionAdd(destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples);
    } else {
        copyFromBufferRegionAdd(destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, firstChunk);
        copyFromBufferRegionAdd(
            destination, destChannel, firstChunk, &internalBuffer, sourceChannel, 0, numSamples - firstChunk);
    }

    return RingBufferStatus::ok;
}

/**
 * @brief Add a past window with gain from @p sourceChannel to @p destination[@p destChannel].
 * Adds @p numSamples starting @p delaySamples in the past, writing at index 0 and applying @p gain.
 * @return RingBufferStatus::ok on success.
 */
RingBufferStatus RingBuffer::fetchAdd(juce::AudioBuffer<float>* destination,
                                      int destChannel,
                                      int sourceChannel,
                                      int numSamples,
                                      int delaySamples,
                                      float gain)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    const auto startRead = getOffset(numSamples, delaySamples);
    const auto sourceOffset = int(startRead);
    const auto firstChunk = int(size) - sourceOffset;

    if((sourceOffset + numSamples) <= (int) size) {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, numSamples, gain);
    } else {
        copyFromBufferRegion(
            destination, destChannel, 0, &internalBuffer, sourceChannel, sourceOffset, firstChunk, gain);
        copyFromBufferRegion(
            destination, destChannel, firstChunk, &internalBuffer, sourceChannel, 0, numSamples - firstChunk, gain);
    }

    return RingBufferStatus::ok;
}

/**
 * @brief Interpolated add between two delays.
 * Fills the first @p numSamplesToInterp samples by linearly interpolating from @p delaySamples1
 * to @p delaySamples2, then adds the remaining samples from @p delaySamples2.
 * @return RingBufferStatus::ok on success.
 */
RingBufferStatus RingBuffer::fetchInterpolatedAdd(juce::AudioBuffer<float>* destination,
                                                  int destChannel,
                                                  int sourceChannel,
                                                  int numSamples,
                                                  int delaySamples1,
                                                  int delaySamples2,
                                                  int numSamplesToInterp)
{
    if(numSamples <= 0) {
        return RingBufferStatus::ok;
    }

    int32_t sourceOffset1 = getOffset(numSamples, delaySamples1);
    int32_t sourceOffset2 = getOffset(numSamples, delaySamples2 - numSamplesToInterp);

    auto y1 = internalBuffer.getSample(sourceChannel, sourceOffset1);
    auto y2 = internalBuffer.getSample(sourceChannel, sourceOffset1 + 1);
    auto y3 = internalBuffer.getSample(sourceChannel, sourceOffset2);
    auto y4 = internalBuffer.getSample(sourceChannel, sourceOffset2 + 1);

    interpolator.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesToInterp - 2);
    destination->setSample(sourceChannel, 0, y1);
    destination->setSample(sourceChannel, 1, y2);

    for(int i = 0; i < numSamplesToInterp - 2; i++) {
        auto yi = interpolator.getNextValue(sourceChannel, i);
        destination->setSample(sourceChannel, i + 2, yi);
    }

    const auto firstChunk = int(size) - sourceOffset2;

    if((sourceOffset2 + (numSamples - numSamplesToInterp)) <= (int) size) {
        copyFromBufferRegionAdd(destination,
                                destChannel,
                                numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                sourceOffset2,
                                numSamples - numSamplesToInterp);
    } else {
        copyFromBufferRegionAdd(
            destination, destChannel, numSamplesToInterp, &internalBuffer, sourceChannel, sourceOffset2, firstChunk);
        copyFromBufferRegionAdd(destination,
                                firstChunk + numSamplesToInterp,
                                destChannel,
                                &internalBuffer,
                                sourceChannel,
                                0,
                                (numSamples - firstChunk) - numSamplesToInterp);
    }

    return RingBufferStatus::ok;
}

/**
 * @brief Compute a block-aligned read offset in the ring.
 * @return Offset in [0, size).
 */
int32_t RingBuffer::getOffset(int numSamples, int delaySamples)
{
    const auto smask = size - 1u;
    const auto previousBlock = boundsLogHead - 1u;

    const auto blockStart = (previousBlock * uint32_t(numSamples)) & smask;
    const auto offset = (blockStart - uint32_t(delaySamples)) & smask;

    return static_cast<int32_t>(offset);
}

/** @brief Copy per-channel from @p sourceBuffer[start..] into @p destination[start..], clamped to available samples. */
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

/** @brief Copy all channels from @p sourceBuffer region into @p destination at @p destStartSample (clamped). */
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

/** @brief Copy selected channel region from @p sourceBuffer to @p destination at @p destStartSample (clamped). */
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

/** @brief Copy with gain: selected channel region from @p sourceBuffer to @p destination (clamped). */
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

/** @brief Add (accumulate) all-channel region from @p sourceBuffer into @p destination at @p destStartSample. */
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

/** @brief Add (accumulate) selected channel region from @p sourceBuffer into @p destination (clamped). */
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

/** @brief Internal: add @p numSamples from source[channel,start] into destination[channel,start] with @p gain. */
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

/** @brief Advance bounds log with (start,end) and sequence; lock-free via CAS. */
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
