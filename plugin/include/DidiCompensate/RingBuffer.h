#pragma once

#include "DelayProcessor/DelayProcessor.h"
#include "Utilities/Interpolation.h"
#include "Utilities/FrameConfig.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <vector>

namespace audio_plugin {

enum class RingBufferResult {
    OK = 0,
    INVALID_FRAME_COUNT,
    CROSSFADE_TOO_LARGE,
    BUFFER_UNDERFLOW,
    BUFFER_OVERFLOW,
    CHANNEL_OUT_OF_RANGE,
    UNINITIALIZED_BUFFER
};

class RingBuffer : public juce::Component {
public:
    RingBuffer();
    ~RingBuffer() override;

    inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE = 32;
    inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_MASK = GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE - 1;
    inline static constexpr uint32_t RING_BUFFER_SIZE = 65536;

    static constexpr SampleRange DEFAULT_OFFSET = 0;
    static constexpr SampleTime DEFAULT_ZERO = 0;
    static constexpr SampleTime DEFAULT_BLEND = 16;

    void allocateBuffer(int numChannels, BlockSize blockSize);
    void deallocateBuffer();

    RingBufferResult writeAudioData(juce::AudioBuffer<float>* audioBuffer, SampleTime sizeOfBufferInFrames, int writeOffset = 0);
    RingBufferResult readSingleChannelAudioData(ReadFrame& readFrame);
    RingBufferResult readCrossFade(ReadFrame& readFrame);
    virtual RingBufferResult readLargerBuffer(ReadFrame& readFrame, SampleTime readSize);

    SampleRange computeBufferOffset(SampleRange delaySamples, SampleTime frameCount);
    virtual float getMaxAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize);
    virtual float getAverageAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize);

    SampleTime getStartTime() const;
    SampleTime getEndTime() const;
    SampleTime getBufferSize() const;
    int getNumChannels() const;
    float getSample(int channel, int sampleNumber) const;
    juce::AudioBuffer<float> getInternalBuffer() const;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)

    juce::AudioBuffer<float>& getSourceBuffer(const ReadFrame& readFrame);

    SampleTime computeStartWrite(SampleTime durationInFrames, int writeOffset);
    SampleTime adjustWriteBounds(SampleTime& writeStart, SampleTime durationInFrames);

    void handleSingleWrite(WriteFrame writeFrame);
    void handleSplitWrite(WriteFrame& writeFrame);
    void writeAudioBlock(WriteBounds writeBounds, juce::AudioBuffer<float>* audioBuffer);
    SampleRange wrappedOffset(SampleRange framePosition);
    SampleRange computeWrappedIndex(SampleRange index, SampleRange bufferSize);
    RingBufferResult validateCrossFadeParameters(SampleTime& durationInFrames, int numSamplesCrossFade);
    std::pair<int32_t, int32_t> computeSourceOffsets(ReadFrame readFrame);

    void applyCrossFadeMixing(const ReadFrame readFrame);
    void readRemainingSamples(ReadFrame& readFrame);

    void updateTimeBounds(SampleTime startTime, SampleTime endTime);

    void writeBufferMultiChannel(const WriteFrame& writeFrame);
    void copyBufferSingleChannel(const ReadFrame& readFrame);

    int channelCount;
    juce::AudioBuffer<float> internalBuffer;
    SampleTime ringBufferSize; // Must be a power of 2
    SampleTime writeStartFrame;

    TimeBounds timeBoundsQueue[GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE];
    std::atomic<uint32_t> timeBoundsQueuePtr;

    inline bool atomicCompareAndSwap(uint32_t oldValue, uint32_t newValue, std::atomic<uint32_t>* targetValue);
    inline uint32_t nextPowerOfTwo(uint32_t x);
    inline uint32_t log2Ceil(uint32_t x);
    inline uint32_t countLeadingZeroBits(uint32_t value);

    Interpolation interpolationProcessor;
};
} // namespace audio_plugin
