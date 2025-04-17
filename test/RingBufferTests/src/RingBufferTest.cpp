#define UNIT_TESTING
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include <doctest/doctest.h>
#include "DidiCompensate/Core/RingBuffer.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace {
using namespace audio_plugin::core;
void fillBuffer(juce::AudioBuffer<float>& buffer) {
    for(int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        for(int i = 0; i < buffer.getNumSamples(); ++i) {
            buffer.setSample(ch, i, static_cast<float>((ch + 1) * 100 + i));
        }
    }
}

TEST_CASE("RingBuffer::store writes buffer data correctly with and without wrapping") {
    const int numChannels = 2;
    const int bufferSize = 128;
    const int offset = 0;

    RingBuffer ring;
    ring.allocate(numChannels, 256);

    juce::AudioBuffer<float> input(numChannels, bufferSize);
    input.clear();

    fillBuffer(input);

    SUBCASE("store returns OK when writing fits in buffer") {
        auto result = ring.store(&input, bufferSize, offset);
        CHECK(result == RingBufferStatus::Ok);
    }

    SUBCASE("written data matches input (no wrap)") {
        ring.store(&input, bufferSize, offset);

        for(int ch = 0; ch < numChannels; ++ch) {
            float ringSample = ring.internalBuffer.getSample(ch, 100);
            float inputSample = input.getSample(ch, 100);
            CHECK(ringSample == doctest::Approx(inputSample));
        }
    }

    SUBCASE("written data matches input (wrap)") {
        ring.store(&input, bufferSize, 200);

        for(int ch = 0; ch < numChannels; ++ch) {
            float ringSample = ring.internalBuffer.getSample(ch, 44);
            float inputSample = input.getSample(ch, 100);
            CHECK(ringSample == doctest::Approx(inputSample));
        }
    }
}
} // namespace
