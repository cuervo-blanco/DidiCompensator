#include "DidiCompensate/RingBuffer.h"
#include "DidiCompensate/PeakFinder.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#if defined(_MSC_VER)
  #include <intrin.h>
#elif defined(__GNUC__) || defined(__clang__)
  #include <x86intrin.h>
#endif

#include <atomic>
#include <algorithm>
#include <vector>
#include <cassert>
#include <atomic>

RingBuffer::RingBuffer() {
  channelCount = 0;
  sampleCount = 0;
}

RingBuffer::~RingBuffer() {
  deallocateBuffer();
}

void RingBuffer::allocateBuffer(int numChannels, uint32_t capacityFrames) {
  DBG("Allocating buffer with numChannels=" << numChannels << " and capacityFrames=" << juce::String(capacityFrames));
  deallocateBuffer();
  capacityFrames = nextPowerOfTwo(capacityFrames);

  internalBuffer.setSize (numChannels, static_cast<int> (capacityFrames));
  DBG("internalBuffer after setSize: channels=" << internalBuffer.getNumChannels() 
      << ", samples=" <<  internalBuffer.getNumSamples());

  if (internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer allocation failed!");
  }

  internalBuffer.clear();
  channelCount = numChannels;
  sampleCount = capacityFrames;
  interpolationProcessor.initialize(numChannels);

  for (uint32_t i = 0; i < kGeneralRingTimeBoundsQueueSize; ++i) {
    timeBoundsQueue[i].startTime = 0;
    timeBoundsQueue[i].endTime = 0;
    timeBoundsQueue[i].updateCounter = 0;
  }
  timeBoundsQueuePtr.store (0);

  DBG("After allocation: internalBuffer samples=" << internalBuffer.getNumSamples()<< ", sampleCount=" << juce::String(sampleCount));
}

void RingBuffer::deallocateBuffer() {
  channelCount = 0;
  sampleCount = 0;
  internalBuffer.setSize (0, 0);
}

inline void StoreABL (int destinationOffset, const juce::AudioBuffer<float>* audioBuffer, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min (audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while (--nchannels >= 0) {
    if (srcOffset > audioBuffer->getNumSamples())
      continue;

    JBuffer->copyFrom(nchannels, destinationOffset, *audioBuffer, nchannels, srcOffset, std::min (nbytes, audioBuffer->getNumSamples() - srcOffset));
  }
}

RMJuceBufferError RingBuffer::storeAudioData(const juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int writeOffset) {
  uint32_t startWrite = (timeBoundsQueuePtr.load() * frameCount) + static_cast<uint32_t> (writeOffset);

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  if (frameCount > sampleCount)
    return RMJuceBufferError_TooMuch; // too big!

  SampleTime endWrite = startWrite + frameCount;

  if (startWrite < getEndTime()) {
    // going backwards, throw everything out
    updateTimeBounds (startWrite, startWrite);
  } else if (endWrite - getStartTime() <= sampleCount) {
    // the buffer has not yet wrapped and will not need to
  } else {
    // advance the start time past the region we are about to overwrite
    startWrite = startWrite % sampleCount; // one buffer of time behind where we're writing
    endWrite = startWrite + frameCount;
  }

  uint32_t destOffset = (sampleCount - startWrite) % sampleCount;

  if ((startWrite + frameCount) <= sampleCount) {
    StoreABL (static_cast<int> (startWrite), audioBuffer, 0, static_cast<int>(frameCount), &internalBuffer);
    writeStartFrame = static_cast<int> (startWrite);
  } else {
    StoreABL ((static_cast<int> (sampleCount) - static_cast<int> (destOffset)), audioBuffer, 0, static_cast<int> (destOffset), &internalBuffer);
    StoreABL (0, audioBuffer, static_cast<int> (destOffset), static_cast<int> (frameCount) - static_cast<int> (destOffset), &internalBuffer);
    writeStartFrame = static_cast<int> (sampleCount) - static_cast<int> (destOffset);
  }

  updateTimeBounds (getStartTime(), endWrite);

  return RMJuceBufferError_OK; // success
}

inline void FetchABL (juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min (audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while (--nchannels >= 0) {
    if (destOffset > JBuffer->getNumSamples())
      continue;
    audioBuffer->copyFrom (nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min (nbytes, audioBuffer->getNumSamples()));
  }
}

inline void FetchABLAdd (juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min (audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while (--nchannels >= 0) {
    if (destOffset > JBuffer->getNumSamples()){
      continue;
    }
    audioBuffer->addFrom (nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min (nbytes, audioBuffer->getNumSamples()));
  }
}

inline void FetchABL (juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel) {
  if (destOffset < JBuffer->getNumSamples()) {
    audioBuffer->copyFrom (destinationChannel, destOffset, *JBuffer, sourceChannel, srcOffset, std::min (nbytes, audioBuffer->getNumSamples()));
  }
}

inline void FetchABLAdd (juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel) {
  if (destOffset < JBuffer->getNumSamples()) {
    audioBuffer->addFrom (destinationChannel, destOffset, *JBuffer, sourceChannel, srcOffset, std::min (nbytes, audioBuffer->getNumSamples()));
  }
}

inline void sumarBuffer (juce::AudioBuffer<float>* dest,
                         int destChannel,
                         int destStartSample,
                         const juce::AudioBuffer<float>* source,
                         int sourceChannel,
                         int sourceStartSample,
                         int numSamples,
                         float gainLevel) {
  jassert (juce::isPositiveAndBelow (destChannel, dest->getNumChannels()));
  jassert (destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
  jassert (juce::isPositiveAndBelow (sourceChannel, source->getNumChannels()));
  jassert (sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

  if (std::fabs (gainLevel - 0.0f) < PeakFinder::EPS && numSamples > 0) {
    auto* d = dest->getWritePointer (destChannel, destStartSample);
    auto* s = source->getReadPointer (sourceChannel, sourceStartSample);
    if (std::fabs (gainLevel - 1.0f) < PeakFinder::EPS) {
      juce::FloatVectorOperations::addWithMultiply (d, s, gainLevel, numSamples);
    } else {
      juce::FloatVectorOperations::add (d, s, numSamples);
    }
  }
}

inline void FetchABL (juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel, float gainLevel) {
  if (destOffset < JBuffer->getNumSamples()) {
    sumarBuffer (audioBuffer, destinationChannel, destOffset, JBuffer, sourceChannel, srcOffset, std::min (nbytes, audioBuffer->getNumSamples()), gainLevel);
  }
}

RMJuceBufferError RingBuffer::fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples) {
  if (sampleCount == 0) {
      DBG("Error: sampleCount is 0! Preventing modulo crash.");
      return RMJuceBufferError_FAIL;
  }

  int64_t timeBounds = timeBoundsQueuePtr.load();
  int64_t computedOffset = (timeBounds - 1) * static_cast<int64_t>(frameCount) - delaySamples;
  int startRead = (computedOffset % static_cast<int>(sampleCount) + static_cast<int>(sampleCount)) % static_cast<int>(sampleCount);

  if (frameCount == 0){
    return RMJuceBufferError_OK;
  }

  int32_t sourceOffset = (static_cast<int32_t>(sampleCount) + startRead) % static_cast<int32_t>(sampleCount);
  if (sourceOffset < 0 || sourceOffset >= static_cast<int>(sampleCount)) {
      DBG("Error: Computed sourceOffset is out of range: " << sourceOffset);
      return RMJuceBufferError_FAIL;
  }

  if ((static_cast<uint32_t>(sourceOffset) + frameCount) <= static_cast<uint32_t>(sampleCount)) {
      FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer);
  } else {
      int firstChunk = static_cast<int>(sampleCount) - sourceOffset;
      uint32_t secondChunk = frameCount > static_cast<uint32_t>(firstChunk) ? frameCount - static_cast<uint32_t>(firstChunk) : 0;

      FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), firstChunk, &internalBuffer);
      FetchABL(audioBuffer, firstChunk, 0, static_cast<int>(secondChunk), &internalBuffer);
  }
    return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = (static_cast<int> (((timeBoundsQueuePtr.load() - 1)) * frameCount) - delaySamples) % static_cast<int> (sampleCount);

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset = (static_cast<int32_t> (sampleCount) + static_cast<int32_t> (startRead)) % static_cast<int32_t> (sampleCount);

  if ((sourceOffset + static_cast<int32_t> (frameCount)) <= static_cast<int32_t> (sampleCount)) {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (frameCount), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), 0, static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset)), &internalBuffer, sourceChannel, destinationChannel);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchLargerBuffer(juce::AudioBuffer<float>* audioBuffer, uint32_t bufferSize, uint32_t numSamplesToCopy, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = ((static_cast<int> (timeBoundsQueuePtr.load() - 1) * static_cast<int> (bufferSize)) - delaySamples) % static_cast<int> (sampleCount);

  if (bufferSize == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset = (static_cast<int32_t> (sampleCount) + static_cast<int32_t> (startRead)) % static_cast<int32_t> (sampleCount);

  if ((sourceOffset + static_cast<int32_t> (numSamplesToCopy)) <= static_cast<int32_t> (sampleCount)) {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (numSamplesToCopy), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), 0, static_cast<int> (numSamplesToCopy) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset)), &internalBuffer, sourceChannel, destinationChannel);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchWithGain(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel) {
  int startRead = ((static_cast<int> (timeBoundsQueuePtr.load() - 1) * static_cast<int> (frameCount)) - delaySamples) % static_cast<int> (sampleCount);
  if (frameCount == 0)
    return RMJuceBufferError_OK;
  int32_t sourceOffset = (static_cast<int32_t> (sampleCount) + static_cast<int32_t> (startRead)) % static_cast<int32_t> (sampleCount);
  if ((sourceOffset + static_cast<int32_t> (frameCount)) <= static_cast<int32_t> (sampleCount)) {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (frameCount), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  } else {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), 0, static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset)), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  }
  return RMJuceBufferError_OK;
}

int32_t RingBuffer::computeBufferOffset(int delaySamples, int frameCount) {
  if (sampleCount == 0) {
    DBG("Error: sampleCount is 0! Preventing modulo crash.");
    return 0; 
  }

  int64_t computedOffset = (timeBoundsQueuePtr.load() - 1) * static_cast<int64_t>(frameCount) - delaySamples;
  if (sampleCount > 0) {
      int startRead = (computedOffset % static_cast<int>(sampleCount) + static_cast<int>(sampleCount)) % static_cast<int>(sampleCount);
      int32_t offset = (static_cast<int32_t> (sampleCount) + static_cast<int32_t> (startRead)) % static_cast<int32_t> (sampleCount);
      return offset;
  } else {
      DBG("Error: sampleCount is zero, cannot compute startRead.");
      return 0;
  }
}

RMJuceBufferError RingBuffer::fetchCrossFade(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesCrossFade) {
  if (numSamplesCrossFade > static_cast<int> (frameCount)) {
    frameCount = static_cast<uint32_t> (numSamplesCrossFade);
  }

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int> (frameCount));
  int32_t sourceOffset2 = computeBufferOffset (delaySamples2 - numSamplesCrossFade, static_cast<int> (frameCount));

  float fact = 1.0f / float (numSamplesCrossFade);

  for (int i = 0; i < numSamplesCrossFade; i++) {
    int off1 = (sourceOffset1 + i) % internalBuffer.getNumSamples();
    float sample1 = internalBuffer.getSample (sourceChannel, off1);
    int off = sourceOffset2 - (numSamplesCrossFade - i);
    if (off < 0) {
      off = static_cast<int> (sampleCount) + off;
    }
    float sample2 = internalBuffer.getSample (sourceChannel, off);
    float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
    audioBuffer->setSample (destinationChannel, i, sample);
  }

  if ((sourceOffset2 + (static_cast<int32_t> (frameCount) - static_cast<int32_t> (numSamplesCrossFade))) <= static_cast<int32_t> (sampleCount)) {
    FetchABL (audioBuffer, static_cast<int> (numSamplesCrossFade), static_cast<int> (sourceOffset2), static_cast<int> (frameCount) - static_cast<int> (numSamplesCrossFade), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL (audioBuffer, static_cast<int> (numSamplesCrossFade), static_cast<int> (sourceOffset2), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2) + static_cast<int> (numSamplesCrossFade), 0, (static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2))) - numSamplesCrossFade, &internalBuffer, sourceChannel, destinationChannel);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchCrossFadeAdditive (juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, float amp1, float amp2, int sourceChannel, int destinationChannel, int numSamplesCrossFade) {
  if (numSamplesCrossFade > static_cast<int> (frameCount)) {
    frameCount = static_cast<uint32_t> (numSamplesCrossFade);
  }
  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int> (frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesCrossFade, static_cast<int> (frameCount));

  float fact = 1.0f / float (numSamplesCrossFade);

  for (int i = 0; i < numSamplesCrossFade; i++) {
    int off1 = (sourceOffset1 + i) % internalBuffer.getNumSamples();
    float sample1 = internalBuffer.getSample (sourceChannel, off1) * amp1;
    int off = sourceOffset2 - (numSamplesCrossFade - i);
    if (off < 0) {
      off = static_cast<int> (sampleCount) + off;
    }
    float sample2 = internalBuffer.getSample (sourceChannel, off) * amp2;
    float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
    audioBuffer->setSample (destinationChannel, i, sample + audioBuffer->getSample (destinationChannel, i));
  }

  if ((sourceOffset2 + (static_cast<int> (frameCount) - numSamplesCrossFade)) <= static_cast<int> (sampleCount)) {
    FetchABL (audioBuffer, numSamplesCrossFade, static_cast<int> (sourceOffset2), static_cast<int> (frameCount) - static_cast<int> (numSamplesCrossFade), &internalBuffer, sourceChannel, destinationChannel, amp2);
  } else {
    FetchABL (audioBuffer, numSamplesCrossFade, static_cast<int> (sourceOffset2), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2), &internalBuffer, sourceChannel, destinationChannel, amp2);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2) + numSamplesCrossFade, 0, (static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2))) - numSamplesCrossFade, &internalBuffer, sourceChannel, destinationChannel, amp2);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp) {
  assert (static_cast<uint32_t> (numSamplesInterp) <= frameCount);

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int> (frameCount));
  int32_t sourceOffset11 = computeBufferOffset (delaySamples1 + 1, static_cast<int> (frameCount));
  int32_t sourceOffset2 = computeBufferOffset (delaySamples2 - numSamplesInterp, static_cast<int> (frameCount));
  int32_t sourceOffset21 = computeBufferOffset (delaySamples2 - numSamplesInterp + 1, static_cast<int> (frameCount));

  //Interpolation Samples
  auto y1 = internalBuffer.getSample (sourceChannel, static_cast<int> (sourceOffset1));
  auto y2 = internalBuffer.getSample (sourceChannel, static_cast<int> (sourceOffset11));
  auto y3 = internalBuffer.getSample (sourceChannel, static_cast<int> (sourceOffset2)); //
  auto y4 = internalBuffer.getSample (sourceChannel, static_cast<int> (sourceOffset21)); //
  interpolationProcessor.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesInterp - 2);

  audioBuffer->setSample (destinationChannel, 0, y1);
  audioBuffer->setSample (destinationChannel, 1, y2);

  for (int i = 0; i < numSamplesInterp - 2; i++) {
    auto yi = interpolationProcessor.computeNextValue(sourceChannel, i);
    audioBuffer->setSample (destinationChannel, i + 2, yi);
  }

  if ((sourceOffset2 + (static_cast<int32_t> (frameCount) - static_cast<int32_t> (numSamplesInterp))) <= static_cast<int> (sampleCount)) {
    FetchABL (audioBuffer, numSamplesInterp, static_cast<int> (sourceOffset2), static_cast<int> (frameCount) - numSamplesInterp, &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL (audioBuffer, numSamplesInterp, static_cast<int> (sourceOffset2), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2) + numSamplesInterp, 0, (static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2))) - numSamplesInterp, &internalBuffer, sourceChannel, destinationChannel);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples) {
  int startRead = ((static_cast<int32_t> (timeBoundsQueuePtr.load() - 1) * static_cast<int32_t> (frameCount)) - delaySamples) % static_cast<int> (sampleCount);

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset = (static_cast<int32_t> (sampleCount) + static_cast<int32_t> (startRead)) % static_cast<int32_t> (sampleCount);

  if ((sourceOffset + static_cast<int32_t> (frameCount)) <= static_cast<int32_t> (sampleCount)) {
    FetchABLAdd (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (frameCount), &internalBuffer);
  } else {
    FetchABLAdd (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), &internalBuffer);
    FetchABLAdd (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), 0, static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset)), &internalBuffer);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = ((static_cast<int> (timeBoundsQueuePtr.load() - 1) * static_cast<int> (frameCount)) - delaySamples) % static_cast<int> (sampleCount);

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset = (static_cast<int32_t> (sampleCount) + startRead) % static_cast<int32_t> (sampleCount);

  if ((sourceOffset + static_cast<int32_t> (frameCount)) <= static_cast<int32_t> (sampleCount)) {
    FetchABLAdd (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (frameCount), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABLAdd (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), &internalBuffer, sourceChannel, destinationChannel);
    FetchABLAdd (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), 0, static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset)), &internalBuffer, sourceChannel, destinationChannel);
  }

  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel) {
  int startRead = ((static_cast<int> (timeBoundsQueuePtr.load() - 1) * static_cast<int> (frameCount)) - static_cast<int> (delaySamples)) % static_cast<int> (sampleCount);

  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset = (static_cast<int32_t> (sampleCount) + static_cast<int32_t> (startRead)) % static_cast<int32_t> (sampleCount);
  if ((sourceOffset + static_cast<int32_t> (frameCount)) <= static_cast<int32_t> (sampleCount)) {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (frameCount), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  } else {
    FetchABL (audioBuffer, 0, static_cast<int> (sourceOffset), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
    FetchABL (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset), 0, static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset)), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  }
  return RMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchInterpolatedAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp) {
  if (frameCount == 0)
    return RMJuceBufferError_OK;

  int32_t sourceOffset1 = computeBufferOffset (delaySamples1, static_cast<int> (frameCount));
  int32_t sourceOffset2 = computeBufferOffset (delaySamples2 - numSamplesInterp, static_cast<int> (frameCount));
  //Interpolation Samples
  auto y1 = internalBuffer.getSample (sourceChannel, sourceOffset1);
  auto y2 = internalBuffer.getSample (sourceChannel, sourceOffset1 + 1);
  auto y3 = internalBuffer.getSample (sourceChannel, sourceOffset2); //
  auto y4 = internalBuffer.getSample (sourceChannel, sourceOffset2 + 1); //
  interpolationProcessor.interpolate (sourceChannel, y1, y2, y3, y4, numSamplesInterp - 2);

  audioBuffer->setSample (sourceChannel, 0, y1);
  audioBuffer->setSample (sourceChannel, 1, y2);

  for (int i = 0; i < numSamplesInterp - 2; i++) {
    auto yi = interpolationProcessor.computeNextValue(sourceChannel, i);
    audioBuffer->setSample (sourceChannel, i + 2, yi);
  }
  if ((sourceOffset2 + (static_cast<int32_t> (frameCount) - static_cast<int32_t> (numSamplesInterp))) <= static_cast<int32_t> (sampleCount)) {
    FetchABLAdd (audioBuffer, numSamplesInterp, static_cast<int> (sourceOffset2), static_cast<int> (frameCount) - static_cast<int> (numSamplesInterp), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABLAdd (audioBuffer, numSamplesInterp, static_cast<int> (sourceOffset2), static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2), &internalBuffer, sourceChannel, destinationChannel);
    FetchABLAdd (audioBuffer, static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2) + static_cast<int> (numSamplesInterp), 0, (static_cast<int> (frameCount) - (static_cast<int> (sampleCount) - static_cast<int> (sourceOffset2))) - numSamplesInterp, &internalBuffer, sourceChannel, destinationChannel);
  }
  return RMJuceBufferError_OK;
}

void RingBuffer::updateTimeBounds (SampleTime startTime, SampleTime endTime) {
  uint32_t nextPtr = timeBoundsQueuePtr.load() + 1;
  uint32_t index = nextPtr & kGeneralRingTimeBoundsQueueMask;

  timeBoundsQueue[index].startTime = startTime;
  timeBoundsQueue[index].endTime = endTime;
  timeBoundsQueue[index].updateCounter = nextPtr;
  atomicCompareAndSwap (timeBoundsQueuePtr.load(), timeBoundsQueuePtr.load() + 1, &timeBoundsQueuePtr);
}

RingBuffer::SampleTime RingBuffer::getStartTime() const {
  return timeBoundsQueue[timeBoundsQueuePtr.load() & kGeneralRingTimeBoundsQueueMask].startTime;
}
RingBuffer::SampleTime RingBuffer::getEndTime() const {
  return timeBoundsQueue[timeBoundsQueuePtr.load() & kGeneralRingTimeBoundsQueueMask].endTime;
}

inline bool RingBuffer::atomicCompareAndSwap(uint32_t oldValue, uint32_t newValue, std::atomic<uint32_t>* targetValue) {
#if TARGET_OS_WIN32
  long lRetVal = InterlockedCompareExchange ((volatile long*) targetValue, newValue, oldValue);
  return (oldValue == lRetVal);
#else
  return std::atomic_compare_exchange_strong (targetValue, &oldValue, newValue);
#endif
}

inline uint32_t RingBuffer::nextPowerOfTwo(uint32_t x) {
  return 1 << log2Ceil (x);
}

inline uint32_t RingBuffer::log2Ceil (uint32_t x) {
  return 32 - countLeadingZeroBits (x - 1);
}

inline uint32_t RingBuffer::countLeadingZeroBits (uint32_t value) {
  if (value <= 0)
    return 32;

#if defined(__GNUC__) || defined(__llvm__)
  return static_cast<uint32_t>(__builtin_clz (static_cast<uint32_t> (value)));

#elif defined(_MSC_VER) // MSVC (Windows)
  unsigned long index;
  _BitScanReverse (&index, value);
  return 31 - index; // Convert to leading zero count

#else
  #error "Unsupported architecture"
#endif
}

float RingBuffer::getMaxAmplitude(int channel, int delay, int numSamples, int bufferSize) {
  float maxSample = 0;
  int32_t sourceOffset = computeBufferOffset (delay, bufferSize);

  if (internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
    return 0.0f;
  }

  for (int i = 0; i < numSamples; i++) {
    int off = (sourceOffset + i) % internalBuffer.getNumSamples();
    float sample = internalBuffer.getSample (channel, off);

    if (sample > maxSample) {
      maxSample = sample;
    }
  }

  return maxSample;
}

float RingBuffer::getAverageAmplitude(int channel, int delay, int numSamples, int bufferSize) {
  float promSample = 0;
  int32_t sourceOffset = computeBufferOffset (delay, bufferSize);
  if (internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
    return 0.0f;
  }

  for (int i = 0; i < numSamples; i++) {
    int off = (sourceOffset + i) % internalBuffer.getNumSamples();
    float sample = internalBuffer.getSample (channel, off);
    promSample = promSample + sample;
  }
  promSample = promSample / numSamples;
  return promSample;
}

Interpolation::Interpolation() {
}
Interpolation::~Interpolation() {
}

void Interpolation::initialize(int numChannels) {
  int cantParms = 6;
  for (int i = 0; i < numChannels; i++) {
    interpolationBuffer.set ((i * cantParms) + 0, 0.0f);
    interpolationBuffer.set ((i * cantParms) + 1, 0.0f);
    interpolationBuffer.set ((i * cantParms) + 2, 0.0f);
    interpolationBuffer.set ((i * cantParms) + 3, 0.0f);
    interpolationBuffer.set ((i * cantParms) + 4, 0);
    interpolationBuffer.set ((i * cantParms) + 5, 0.0f);
  }
}

void Interpolation::interpolate (int frameRate, float y1, float y2, float y3, float y4, int steps) {
  auto cantParms = 6.0f;
  interpolationBuffer.set(static_cast<int>(frameRate * cantParms + 0.0f), y1);
  interpolationBuffer.set(static_cast<int>(frameRate * cantParms + 1.0f), y2);
  interpolationBuffer.set(static_cast<int>(frameRate * cantParms + 2.0f), y3);
  interpolationBuffer.set(static_cast<int>(frameRate * cantParms + 3.0f), y4);
  interpolationBuffer.set(static_cast<int>(frameRate * cantParms + 4.0f), static_cast<float>(steps));
  interpolationBuffer.set(static_cast<int>(frameRate * cantParms + 5.0f), 3.0f);
}

float Interpolation::computeNextValue(int frameRate, int index) {
  int n = 4;
  int cantParms = 6;
  juce::Array<float> x;
  x.add (1, 2, interpolationBuffer.getUnchecked ((frameRate * cantParms) + 4) + 3, interpolationBuffer.getUnchecked ((frameRate * cantParms) + 4) + 4);

  /* Implementing Lagrange Interpolation */

  float yp = 0;

  for (int i = 0; i < n; i++) {
    float p = 1;
    for (int j = 0; j < n; j++) {
      if (i != j) {
        p = p * ((index + 3) - x.getUnchecked (j)) / (x.getUnchecked (i) - x.getUnchecked (j));
      }
    }
    yp = yp + p * interpolationBuffer.getUnchecked ((frameRate * cantParms) + i);
  }

  return yp;
}

bool Interpolation::isInterpolationActive(int frameRate) {
  juce::ignoreUnused (frameRate);
  return false;
}

int Interpolation::computeDifferenceVectors(float y1, float y2, float y3, float y4) {
  juce::ignoreUnused (y1);
  juce::ignoreUnused (y2);
  juce::ignoreUnused (y3);
  juce::ignoreUnused (y4);
  int diff = 0;

  return diff;
}
