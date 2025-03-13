
inline void copyBufferMultiChannel(juce::AudioBuffer<float>* audioBuffer, 
                      int destOffset, 
                      int srcOffset, 
                      int nbytes, 
                      juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(destOffset > JBuffer->getNumSamples())
      continue;
    audioBuffer->copyFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void copyBufferSingleChannelWithGain(juce::AudioBuffer<float>* audioBuffer, 
                      int destOffset, 
                      int srcOffset, 
                      int nbytes, 
                      juce::AudioBuffer<float>* JBuffer, 
                      int sourceChannel, 
                      int destinationChannel, 
                      float gainLevel) {
  if(destOffset < JBuffer->getNumSamples()) {
    sumarBuffer(audioBuffer, destinationChannel, destOffset, JBuffer, sourceChannel, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()), gainLevel);
  }
}

inline void addBufferMultiChannel(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(destOffset > JBuffer->getNumSamples()) {
      continue;
    }
    audioBuffer->addFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void addBufferMultiChannel(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(destOffset > JBuffer->getNumSamples()) {
      continue;
    }
    audioBuffer->addFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void addBufferSingleChannel(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel) {
  if(destOffset < JBuffer->getNumSamples()) {
    audioBuffer->addFrom(destinationChannel, destOffset, *JBuffer, sourceChannel, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}


inline void sumarBuffer(juce::AudioBuffer<float>* dest,
                        int destChannel,
                        int destStartSample,
                        const juce::AudioBuffer<float>* source,
                        int sourceChannel,
                        int sourceStartSample,
                        int numSamples,
                        float gainLevel) {
  jassert(juce::isPositiveAndBelow(destChannel, dest->getNumChannels()));
  jassert(destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
  jassert(juce::isPositiveAndBelow(sourceChannel, source->getNumChannels()));
  jassert(sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

  if(std::fabs(gainLevel - 0.0f) < PeakFinder::EPS && numSamples > 0) {
    auto* d = dest->getWritePointer(destChannel, destStartSample);
    auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
    if(std::fabs(gainLevel - 1.0f) < PeakFinder::EPS) {
      juce::FloatVectorOperations::addWithMultiply(d, s, gainLevel, numSamples);
    } else {
      juce::FloatVectorOperations::add(d, s, numSamples);
    }
  }
}


RingBufferError RingBuffer::fetchMultichannelAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples) {
  if(ringBufferSize == 0) {
    DBG("Error: ringBufferSize is 0! Preventing modulo crash.");
    return RingBufferError::BUFFER_UNDERFLOW;
  }

  int64_t timeBounds = timeBoundsQueuePtr.load();
  int64_t computedOffset = (timeBounds - 1) * static_cast<int64_t>(frameCount) - delaySamples;
  int startRead = (computedOffset % static_cast<int>(ringBufferSize) + static_cast<int>(ringBufferSize)) % static_cast<int>(ringBufferSize);

  if(frameCount == 0) {
    return RingBufferError::OK;
  }

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + startRead) % static_cast<int32_t>(ringBufferSize);
  if(sourceOffset < 0 || sourceOffset >= static_cast<int>(ringBufferSize)) {
    DBG("Error: Computed sourceOffset is out of range: " << sourceOffset);
    return RingBufferError::CHANNEL_OUT_OF_RANGE;
  }

  if((static_cast<uint32_t>(sourceOffset) + frameCount) <= static_cast<uint32_t>(ringBufferSize)) {
    copyBufferMultiChannel(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(frameCount), 
        &internalBuffer);
  } else {
    int firstChunk = static_cast<int>(ringBufferSize) - sourceOffset;
    uint32_t secondChunk = frameCount > static_cast<uint32_t>(firstChunk) ? frameCount - static_cast<uint32_t>(firstChunk) : 0;

    copyBufferMultiChannel(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        firstChunk, 
        &internalBuffer);
    copyBufferMultiChannel(
        audioBuffer, 
        firstChunk, 
        0, 
        static_cast<int>(secondChunk), 
        &internalBuffer);
  }
  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchLargerBuffer(juce::AudioBuffer<float>* audioBuffer, uint32_t bufferSize, uint32_t numSamplesToCopy, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(bufferSize)) - delaySamples) % static_cast<int>(ringBufferSize);

  if(bufferSize == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(numSamplesToCopy)) <= static_cast<int32_t>(ringBufferSize)) {
    copyChannelBuffer(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(numSamplesToCopy), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  } else {
    copyChannelBuffer(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
    copyChannelBuffer(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        0, 
        static_cast<int>(numSamplesToCopy) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchWithGain(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(frameCount)) - delaySamples) % static_cast<int>(ringBufferSize);
  if(frameCount == 0)
    return RingBufferError::OK;
  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);
  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(frameCount), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        gainLevel);
  } else {
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        gainLevel);
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        0, 
        static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        gainLevel);
  }
  return RingBufferError::OK;
}
RingBufferError RingBuffer::fetchCrossFadeAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, float amp1, float amp2, int sourceChannel, int destinationChannel, int numSamplesCrossFade) {
  if(numSamplesCrossFade > static_cast<int>(frameCount)) {
    frameCount = static_cast<uint32_t>(numSamplesCrossFade);
  }
  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int>(frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesCrossFade, static_cast<int>(frameCount));

  float fact = 1.0f / float(numSamplesCrossFade);

  for(int i = 0; i < numSamplesCrossFade; i++) {
    int off1 = (sourceOffset1 + i) % internalBuffer.getNumSamples();
    float sample1 = internalBuffer.getSample(sourceChannel, off1) * amp1;
    int off = sourceOffset2 - (numSamplesCrossFade - i);
    if(off < 0) {
      off = static_cast<int>(ringBufferSize) + off;
    }
    float sample2 = internalBuffer.getSample(sourceChannel, off) * amp2;
    float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
    audioBuffer->setSample(destinationChannel, i, sample + audioBuffer->getSample(destinationChannel, i));
  }

  if((sourceOffset2 + (static_cast<int>(frameCount) - numSamplesCrossFade)) <= static_cast<int>(ringBufferSize)) {
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        numSamplesCrossFade, 
        static_cast<int>(sourceOffset2), 
        static_cast<int>(frameCount) - static_cast<int>(numSamplesCrossFade), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        amp2);
  } else {
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        numSamplesCrossFade, 
        static_cast<int>(sourceOffset2), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        amp2);
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2) + numSamplesCrossFade, 
        0, 
        (static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2))) - numSamplesCrossFade, 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        amp2);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp) {
  assert(static_cast<uint32_t>(numSamplesInterp) <= frameCount);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int>(frameCount));
  int32_t sourceOffset11 = computeBufferOffset(delaySamples1 + 1, static_cast<int>(frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesInterp, static_cast<int>(frameCount));
  int32_t sourceOffset21 = computeBufferOffset(delaySamples2 - numSamplesInterp + 1, static_cast<int>(frameCount));

  //Interpolation Samples
  auto y1 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset1));
  auto y2 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset11));
  auto y3 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset2)); //
  auto y4 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset21)); //
  interpolationProcessor.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesInterp - 2);

  audioBuffer->setSample(destinationChannel, 0, y1);
  audioBuffer->setSample(destinationChannel, 1, y2);

  for(int i = 0; i < numSamplesInterp - 2; i++) {
    auto yi = interpolationProcessor.computeNextValue(sourceChannel, i);
    audioBuffer->setSample(destinationChannel, i + 2, yi);
  }

  if((sourceOffset2 + (static_cast<int32_t>(frameCount) - static_cast<int32_t>(numSamplesInterp))) <= static_cast<int>(ringBufferSize)) {
    copyBufferSingleChannel(
        audioBuffer, 
        numSamplesInterp, 
        static_cast<int>(sourceOffset2), 
        static_cast<int>(frameCount) - numSamplesInterp, 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  } else {
    copyBufferSingleChannel(
        audioBuffer, 
        numSamplesInterp, 
        static_cast<int>(sourceOffset2), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
    copyBufferSingleChannel(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2) + numSamplesInterp, 
        0, 
        (static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2))) - numSamplesInterp, 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::addBufferFromRingMultiChannel(
    juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples) {
  int startRead = ((static_cast<int32_t>(timeBoundsQueuePtr.load() - 1) * static_cast<int32_t>(frameCount)) - delaySamples) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    addBufferMultiChannel(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(frameCount), 
        &internalBuffer);
  } else {
    addBufferMultiChannel(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        &internalBuffer);
    addBufferMultiChannel(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        0, 
        static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), 
        &internalBuffer);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::addBufferFromRingSingleChannel(
    juce::AudioBuffer<float>* audioBuffer, 
    uint32_t frameCount, 
    int delaySamples, 
    int sourceChannel, 
    int destinationChannel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(frameCount)) - delaySamples) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + startRead) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    addBufferSingleChannel(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(frameCount), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  } else {
    addBufferSingleChannel(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
    addBufferSingleChannel(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset),
        0, 
        static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::addBufferFromRingSingleChannelWithGain(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(frameCount)) - static_cast<int>(delaySamples)) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);
  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(frameCount), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        gainLevel);
  } else {
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        0, 
        static_cast<int>(sourceOffset), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        gainLevel);
    copyBufferSingleChannelWithGain(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 
        0, 
        static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel, 
        gainLevel);
  }
  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchInterpolatedAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp) {
  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int>(frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesInterp, static_cast<int>(frameCount));
  //Interpolation Samples
  auto y1 = internalBuffer.getSample(sourceChannel, sourceOffset1);
  auto y2 = internalBuffer.getSample(sourceChannel, sourceOffset1 + 1);
  auto y3 = internalBuffer.getSample(sourceChannel, sourceOffset2); //
  auto y4 = internalBuffer.getSample(sourceChannel, sourceOffset2 + 1); //
  interpolationProcessor.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesInterp - 2);

  audioBuffer->setSample(sourceChannel, 0, y1);
  audioBuffer->setSample(sourceChannel, 1, y2);

  for(int i = 0; i < numSamplesInterp - 2; i++) {
    auto yi = interpolationProcessor.computeNextValue(sourceChannel, i);
    audioBuffer->setSample(sourceChannel, i + 2, yi);
  }
  if((sourceOffset2 + (static_cast<int32_t>(frameCount) - static_cast<int32_t>(numSamplesInterp))) <= static_cast<int32_t>(ringBufferSize)) {
    addBufferSingleChannel(
        audioBuffer, 
        numSamplesInterp, 
        static_cast<int>(sourceOffset2), 
        static_cast<int>(frameCount) - static_cast<int>(numSamplesInterp), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  } else {
    addBufferSingleChannel(
        audioBuffer, 
        numSamplesInterp, 
        static_cast<int>(sourceOffset2), 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2), 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
    addBufferSingleChannel(
        audioBuffer, 
        static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2) + static_cast<int>(numSamplesInterp), 
        0, 
        (static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2))) - numSamplesInterp, 
        &internalBuffer, 
        sourceChannel, 
        destinationChannel);
  }
  return RingBufferError::OK;
}
