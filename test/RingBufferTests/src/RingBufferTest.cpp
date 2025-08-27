#define UNIT_TESTING
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include <doctest/doctest.h>
#include "DidiCompensate/core/RingBuffer.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

using namespace audio_plugin::core;

namespace {
constexpr auto EPS = 0.01;

void fillSequential(juce::AudioBuffer<float>& buffer, int base = 1000)
{
    for(int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        for(int i = 0; i < buffer.getNumSamples(); ++i) {
            buffer.setSample(ch, i, static_cast<float>(((ch + 1) * base) + i));
        }
    }
}

void checkRepresentativeSamples(const juce::AudioBuffer<float>& ref,
                                const juce::AudioBuffer<float>& test,
                                int numSamples)
{
    const int indices[] {0, numSamples / 2, numSamples - 1};
    const int channels = std::min(ref.getNumChannels(), test.getNumChannels());
    for(int ch = 0; ch < channels; ++ch) {
        for(int idx : indices) {
            CHECK(test.getSample(ch, idx) == doctest::Approx(ref.getSample(ch, idx)).epsilon(1e-6f));
        }
    }
}
void checkPair(const juce::AudioBuffer<float>& ref, const juce::AudioBuffer<float>& test, int idx1, int idx2)
{
    const int channels = std::min(ref.getNumChannels(), test.getNumChannels());
    for(int ch = 0; ch < channels; ++ch) {
        CHECK(test.getSample(ch, idx1) == doctest::Approx(ref.getSample(ch, idx1)).epsilon(1e-6f));
        CHECK(test.getSample(ch, idx2) == doctest::Approx(ref.getSample(ch, idx2)).epsilon(1e-6f));
    }
}

TEST_SUITE("RingBuffer")
{
    TEST_CASE("allocate rounds capacity up to next power of two")
    {
        RingBuffer rb;
        rb.allocate(2, 300); // 300 -> 512
        CHECK(rb.size == 512);
    }

    TEST_CASE("store followed by fetch (no wrap)")
    {
        const int channels = 2;
        const int size = 128;

        RingBuffer rb;
        rb.allocate(channels, 256);

        juce::AudioBuffer<float> src(channels, size);
        fillSequential(src);
        REQUIRE(rb.store(&src, 0) == RingBufferStatus::ok);

        juce::AudioBuffer<float> dst(channels, size);
        dst.clear();

        REQUIRE(rb.fetch(size, &dst) == RingBufferStatus::ok);
        checkRepresentativeSamples(src, dst, size);
    }

    TEST_CASE("written data matches input (wrap)")
    {
        const int channels = 2;
        const int size = 128;
        RingBuffer rb;
        rb.allocate(channels, 256);

        juce::AudioBuffer<float> src(channels, size);
        fillSequential(src);

        rb.store(&src, 200);
        for(int ch = 0; ch < channels; ++ch) {
            float ringSample = rb.internalBuffer.getSample(ch, 44);
            float inputSample = src.getSample(ch, 100);
            CHECK(ringSample == doctest::Approx(inputSample));
        }
    }

    TEST_CASE("store detects overrun when writing more than capacity")
    {
        RingBuffer rb;
        rb.allocate(2, 128);
        juce::AudioBuffer<float> tooBig(2, 256);
        fillSequential(tooBig);
        CHECK(rb.store(&tooBig, 0) == RingBufferStatus::overrun);
    }

    TEST_CASE("fetch returns last written block at zero delay")
    {
        const int size = 64;
        constexpr float EPS = 1e-6f;

        RingBuffer rb;
        rb.allocate(2, 256);

        juce::AudioBuffer<float> src(2, size);
        fillSequential(src);

        rb.store(&src, 0);

        juce::AudioBuffer<float> dest(2, size);
        dest.clear();

        REQUIRE(rb.fetch(size, &dest, 0) == RingBufferStatus::ok);

        for(int i = 0; i < size; ++i) {
            CHECK(dest.getSample(0, i) == doctest::Approx(src.getSample(0, i)).epsilon(EPS));
        }
    }

    TEST_CASE("fetch with 1-block delay returns previous block")
    {
        const int size = 64;

        RingBuffer rb;
        rb.allocate(2, 256);

        juce::AudioBuffer<float> older(2, size);
        juce::AudioBuffer<float> newer(2, size);
        fillSequential(older, 1000);
        fillSequential(newer, 2000);

        rb.store(&older, 0);
        rb.store(&newer, 0);

        juce::AudioBuffer<float> dest(2, size);
        dest.clear();

        REQUIRE(rb.fetch(size, &dest, size) == RingBufferStatus::ok);

        for(int i = 0; i < 10; ++i) {
            CHECK(dest.getSample(0, i + 10) == doctest::Approx(older.getSample(0, i + 10)).epsilon(EPS));
        }
    }

    TEST_CASE("fetchAdd mixes signal into destination")
    {
        const int size = 64;
        RingBuffer rb;
        rb.allocate(2, 256);

        juce::AudioBuffer<float> src(2, size);
        fillSequential(src);

        rb.store(&src, 0);
        juce::AudioBuffer<float> dest(2, size);
        dest.clear();
        dest.applyGain(0.5f);
        rb.fetchAdd(&dest, size, 0);
        const float expected = 0.5f + src.getSample(0, 10);
        CHECK(dest.getSample(0, 10) == doctest::Approx(expected).epsilon(EPS));
    }

    TEST_CASE("fetchInterpolated fills correct first sample")
    {
        const int size = 32, interp = 8;
        RingBuffer rb;
        rb.allocate(1, 256);

        juce::AudioBuffer<float> src(1, size);
        fillSequential(src);
        rb.store(&src, 0);

        juce::AudioBuffer<float> dst(1, size);
        dst.clear();

        rb.fetchInterpolated(&dst, size, 0, 4, 0, 0, interp);
        CHECK(dst.getSample(0, 0) == doctest::Approx(src.getSample(0, 0)));
    }

    TEST_CASE("zero‑length operations are no‑ops")
    {
        RingBuffer rb;
        rb.allocate(2, 128);
        juce::AudioBuffer<float> buf(2, 0);
        CHECK(rb.store(&buf, 0) == RingBufferStatus::ok);
        CHECK(rb.fetch(0, &buf) == RingBufferStatus::ok);
    }
}
} // namespace
