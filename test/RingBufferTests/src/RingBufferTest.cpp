#include <doctest/doctest.h>

#include "DidiCompensate/RingBuffer.h"
#include "DidiCompensate/Utilities/PeakFinder.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

static void fillTestBuffer(juce::AudioBuffer<float>& buffer, float startvalue = 0.0f) {
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel) {
        float value = startvalue;
        for(int n = 0; n < buffer.getNumSamples(); ++n) {
            buffer.setSample(channel, n, value);
            value += 1.0f;
        }
    }
}

static void fillWithValue(juce::AudioBuffer<float>& buffer, float value) {
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel) {
        for(int n = 0; n < buffer.getNumSamples(); ++n) {
            buffer.setSample(channel, n, value);
        }
    }
}

TEST_CASE("RingBuffer::allocateBuffer - Basic Allocation") {
    audio_plugin::RingBuffer ringBuffer;
    auto bufferSize = ringBuffer.getBufferSize();
    auto channelCount = static_cast<uint64_t>(ringBuffer.getNumChannels());
    auto internalBuffer = ringBuffer.getInternalBuffer();

    CHECK(ringBuffer.getBufferSize() == 0);
    CHECK(ringBuffer.getNumChannels() == 0);

    // when
    ringBuffer.allocateBuffer(2, 1024);

    // then
    CHECK(ringBuffer.getBufferSize() == 1024);
    CHECK(ringBuffer.getNumChannels() == 2);
    CHECK(internalBuffer.getNumChannels() == channelCount);
    CHECK(internalBuffer.getNumSamples() == bufferSize * channelCount);
}

TEST_CASE("RingBuffer::allocateBuffer - Handles buffer size not power of two") {
    audio_plugin::RingBuffer ringBuffer;
    CHECK(ringBuffer.getBufferSize() == 0);

    // when
    ringBuffer.allocateBuffer(2, 1000);
    // then
    CHECK(ringBuffer.getBufferSize() == 1024);
}

TEST_CASE("RingBuffer::writeAudioData - Simple Write and Boundary Check") {
    audio_plugin::RingBuffer ringBuffer;
    ringBuffer.allocateBuffer(2, 1024);

    juce::AudioBuffer<float> testBuffer(2, 128);
    fillTestBuffer(testBuffer, 1.0f);

    auto result = ringBuffer.writeAudioData(&testBuffer, 128);
    CHECK(result == audio_plugin::RingBufferResult::OK);

    CHECK(ringBuffer.getEndTime() == 128);

    juce::AudioBuffer<float> bigData(2, 2048);
    fillTestBuffer(bigData, 2.0f);
    result = ringBuffer.writeAudioData(&bigData, 2048);
    CHECK(result == audio_plugin::RingBufferResult::BUFFER_OVERFLOW);
}

TEST_CASE("RingBuffer::readSingleChannelAudioData - Basic Readback Test") {
    audio_plugin::RingBuffer ringBuffer;
    ringBuffer.allocateBuffer(1, 512);

    juce::AudioBuffer<float> testData(1, 64);
    fillTestBuffer(testData, 1.0f);

    auto result = ringBuffer.writeAudioData(&testData, 64);
    CHECK(result == audio_plugin::RingBufferResult::OK);

    juce::AudioBuffer<float> readBuffer(1, 64);
    readBuffer.clear();

    audio_plugin::ReadFrame readFrame;
    readFrame.destinationBuffer = &readBuffer;
    readFrame.firstFrameMap.sourceFrame.channel = 0; // source channel
    readFrame.firstFrameMap.destinationFrame.channel = 0; // destination channel
    readFrame.firstFrameMap.readDuration = 64; // how many frames to read

    result = ringBuffer.readSingleChannelAudioData(readFrame);
    CHECK(result == audio_plugin::RingBufferResult::OK);

    for(int i = 0; i < readBuffer.getNumSamples(); ++i) {
        float expected = 1.0f + static_cast<float>(i);
        float actual = readBuffer.getSample(0, i);
        CHECK_EQ(actual, doctest::Approx(expected).epsilon(PeakFinder::EPS));
    }
}

TEST_CASE("RingBuffer::getMaxAmplitude and getAverageAmplitude") {
    audio_plugin::RingBuffer ringBuffer;
    ringBuffer.allocateBuffer(1, 256);

    juce::AudioBuffer<float> testData(1, 64);
    fillTestBuffer(testData, 0.5f);
    auto result = ringBuffer.writeAudioData(&testData, 64);
    CHECK(result == audio_plugin::RingBufferResult::OK);

    float maxAmp = ringBuffer.getMaxAmplitude(0, 0, 64, 64);
    CHECK_EQ(maxAmp, doctest::Approx(63.5f).epsilon(PeakFinder::EPS));

    float avgAmp = ringBuffer.getAverageAmplitude(0, 0, 64, 64);
    CHECK_EQ(avgAmp, doctest::Approx(32.0f).epsilon(PeakFinder::EPS));
}

TEST_CASE("RingBuffer::applyCrossFade - Smooth Transition") {
    audio_plugin::RingBuffer ringBuffer;
    ringBuffer.allocateBuffer(2, 512);

    juce::AudioBuffer<float> testBuffer1(2, 128);
    fillWithValue(testBuffer1, 1.0f);

    juce::AudioBuffer<float> testBuffer2(2, 128);
    fillWithValue(testBuffer2, 128.0f);

    auto result1 = ringBuffer.writeAudioData(&testBuffer1, 128);
    CHECK(result1 == audio_plugin::RingBufferResult::OK);

    auto result2 = ringBuffer.writeAudioData(&testBuffer2, 128);
    CHECK(result2 == audio_plugin::RingBufferResult::OK);

    juce::AudioBuffer<float> readBuffer(2, 128);
    readBuffer.clear();

    audio_plugin::ReadFrame readFrame;
    readFrame.destinationBuffer = &readBuffer;
    readFrame.firstFrameMap.sourceFrame.channel = 0;
    readFrame.firstFrameMap.destinationFrame.channel = 0;
    readFrame.firstFrameMap.readDuration = 128;
    readFrame.firstFrameMap.blendFactor = 16;

    auto result3 = ringBuffer.readCrossFade(readFrame);
    CHECK(result3 == audio_plugin::RingBufferResult::OK);

    auto lastValueOut = readBuffer.getSample(0, 16);
    auto lastValue = ringBuffer.getSample(0, 128);
    CHECK_EQ(lastValue, doctest::Approx(lastValueOut).epsilon(PeakFinder::EPS));

    auto firstValueOut = readBuffer.getSample(0, 0);
    auto firstValue = ringBuffer.getSample(0, 0);
    CHECK_EQ(firstValue, doctest::Approx(firstValueOut).epsilon(PeakFinder::EPS));
}
