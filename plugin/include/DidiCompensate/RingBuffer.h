#pragma once

#include "DelayProcessor.h"
#include "Utilities/Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>

enum {
  RMJuceBufferError_OK = 0,
  RMJuceBufferError_FAIL = 1,
  RMJuceBufferError_TooMuch = 3, // Fetch range exceeds buffer limits
  RMJuceBufferError_CPUOverload = 4 // Insufficient CPU resources to process buffer
};
using RMJuceBufferError = int32_t;

class RingBuffer : public juce::Component {
  public:
  inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE = 32;
  inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_MASK = GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE - 1;
  inline static constexpr uint32_t RING_BUFFER_SIZE = 65536;

  using SampleTime = uint64_t;

  RingBuffer();
  ~RingBuffer() override;

  void allocateBuffer(int numChannels, uint32_t capacityFrames);
  void deallocateBuffer();

  RMJuceBufferError storeAudioData(const juce::AudioBuffer<float>* audioBuffer, SampleTime durationInSamples, int writeOffset);
  // Copy numberOfFrames of data into the ring buffer at the specified sample time.
  // The sample time should normally increase sequentially, though gaps
  // are filled with zeroes. A sufficiently large gap effectively empties
  // the buffer before storing the new data.

  // If frameNumber is less than the previous frame number, the behavior is undefined.
  // Return false for failure (buffer not large enough).

  RMJuceBufferError fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples);
  RMJuceBufferError fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel);

  RMJuceBufferError fetchLargerBuffer(juce::AudioBuffer<float>* audioBuffer, uint32_t bufferSize, uint32_t numSamplesToCopy, int delaySamples, int sourceChannel, int destinationChannel);
  RMJuceBufferError fetchWithGain(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel);

  RMJuceBufferError fetchCrossFade(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesCrossFade);
  RMJuceBufferError fetchCrossFadeAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, float amp1, float amp2, int sourceChannel, int destinationChannel, int numSamplesCrossFade);

  RMJuceBufferError fetchInterpolated(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp);

  RMJuceBufferError fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples);
  RMJuceBufferError fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel);
  RMJuceBufferError fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel);

  RMJuceBufferError fetchInterpolatedAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp);

  float getMaxAmplitude(int channel, int delaySamples, int numSamples, int bufferSize);
  float getAverageAmplitude(int channel, int delaySamples, int numSamples, int bufferSize);
  int32_t computeBufferOffset(int delaySamples, int frameCount);

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)

  struct TimeBounds {
    volatile SampleTime startTime;
    volatile SampleTime endTime;
    volatile SampleTime writeCounter;
  };

  struct WriteBounds {
    volatile SampleTime startWrite;
    volatile SampleTime writeOffset;
    volatile SampleTime durationInFrames;

    WriteBounds(SampleTime start, SampleTime offset, SampleTime duration)
        : startWrite(start), writeOffset(offset), durationInFrames(duration) {}
  };

  SampleTime computeStartWrite(SampleTime durationInFrames, int writeOffset);
  SampleTime adjustWriteBounds(SampleTime& startWrite, SampleTime durationInFrames);
  SampleTime computeWriteOffset(SampleTime startWrite);

  void writeAudioData(WriteBounds writeBounds, const juce::AudioBuffer<float>* audioBuffer);

  SampleTime getStartTime() const;
  SampleTime getEndTime() const;
  void updateTimeBounds(SampleTime startTime, SampleTime endTime);

  int channelCount;
  uint32_t sampleCount; // Must be a power of 2

  juce::AudioBuffer<float> internalBuffer;
  int writeStartFrame;


  TimeBounds timeBoundsQueue[GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE];
  std::atomic<uint32_t> timeBoundsQueuePtr;


  inline bool atomicCompareAndSwap(uint32_t oldValue, uint32_t newValue, std::atomic<uint32_t>* targetValue);

  inline uint32_t nextPowerOfTwo(uint32_t x);
  inline uint32_t log2Ceil(uint32_t x);
  inline uint32_t countLeadingZeroBits(uint32_t value);

  Interpolation interpolationProcessor;
};
