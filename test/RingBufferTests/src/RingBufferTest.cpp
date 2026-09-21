#include "../../support/DspAccess.h"
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include <doctest/doctest.h>
#include "DidiCompensator/core/RingBuffer.h"
#include <juce_audio_basics/juce_audio_basics.h>

using namespace didi_compensator::core;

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

TEST_SUITE("RingBuffer")
{
    TEST_CASE("allocate rounds capacity up to next power of two")
    {
        didi_compensator::testing::RingAccess rb;
        rb.allocate(2, 300); // 300 -> 512
        CHECK(rb.size == 512);
    }

    TEST_CASE("store followed by fetch returns the most recent block")
    {
        const int channels = 2;
        const int blockSize = 128;

        didi_compensator::testing::RingAccess rb;
        rb.allocate(channels, 256);

        juce::AudioBuffer<float> src(channels, blockSize);
        fillSequential(src);
        REQUIRE(rb.store(&src, 0) == RingBufferStatus::ok);

        juce::AudioBuffer<float> dst(channels, blockSize);
        dst.clear();

        REQUIRE(rb.fetch(blockSize, &dst) == RingBufferStatus::ok);
        for(int ch = 0; ch < channels; ++ch) {
            for(int sample = 0; sample < blockSize; ++sample) {
                CHECK(dst.getSample(ch, sample) == doctest::Approx(src.getSample(ch, sample)).epsilon(1e-6f));
            }
        }
    }

    TEST_CASE("store detects overrun when writing more than capacity")
    {
        didi_compensator::testing::RingAccess rb;
        rb.allocate(2, 128);
        juce::AudioBuffer<float> tooBig(2, 256);
        fillSequential(tooBig);
        CHECK(rb.store(&tooBig, 0) == RingBufferStatus::overrun);
    }

    TEST_CASE("fetch with one block of delay returns the older block")
    {
        const int blockSize = 64;

        didi_compensator::testing::RingAccess rb;
        rb.allocate(2, 256);

        juce::AudioBuffer<float> older(2, blockSize);
        juce::AudioBuffer<float> newer(2, blockSize);
        fillSequential(older, 1000);
        fillSequential(newer, 2000);
        rb.store(&older, 0);
        rb.store(&newer, 0);

        juce::AudioBuffer<float> dest(2, blockSize);
        dest.clear();

        REQUIRE(rb.fetch(blockSize, &dest, blockSize) == RingBufferStatus::ok);
        for(int sample = 0; sample < blockSize; ++sample) {
            CHECK(dest.getSample(0, sample) == doctest::Approx(older.getSample(0, sample)).epsilon(1e-6f));
        }
    }

    TEST_CASE("fetchAdd mixes signal into destination")
    {
        const int size = 64;
        didi_compensator::testing::RingAccess rb;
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

    TEST_CASE("fetchInterpolated crossfades from old delay to new delay")
    {
        const int blockSize = 16;
        const int transitionSamples = 4;
        didi_compensator::testing::RingAccess rb;
        rb.allocate(1, 64);

        juce::AudioBuffer<float> older(1, blockSize);
        juce::AudioBuffer<float> newer(1, blockSize);
        older.clear();
        newer.clear();

        older.setSample(0, 0, 1.0f);
        newer.setSample(0, 4, 1.0f);
        rb.store(&older, 0);
        rb.store(&newer, 0);

        juce::AudioBuffer<float> dst(1, blockSize);
        dst.clear();

        rb.fetchInterpolated(&dst, 0, 0, blockSize, blockSize, 0, transitionSamples);
        CHECK(dst.getSample(0, 0) == doctest::Approx(1.0f).epsilon(1e-6f));
        CHECK(dst.getSample(0, 4) == doctest::Approx(1.0f).epsilon(1e-6f));
    }

    TEST_CASE("fetch reads fractional delays with linear interpolation")
    {
        const int blockSize = 8;
        didi_compensator::testing::RingAccess rb;
        rb.allocate(1, 32);

        juce::AudioBuffer<float> src(1, blockSize);
        for(int sample = 0; sample < blockSize; ++sample) {
            src.setSample(0, sample, static_cast<float>(sample));
        }

        REQUIRE(rb.store(&src, 0) == RingBufferStatus::ok);

        juce::AudioBuffer<float> dst(1, 4);
        dst.clear();

        REQUIRE(rb.fetch(&dst, 0, 0, 4, 0.5f) == RingBufferStatus::ok);
        CHECK(dst.getSample(0, 0) == doctest::Approx(3.5f).epsilon(1e-6f));
        CHECK(dst.getSample(0, 1) == doctest::Approx(4.5f).epsilon(1e-6f));
        CHECK(dst.getSample(0, 2) == doctest::Approx(5.5f).epsilon(1e-6f));
        CHECK(dst.getSample(0, 3) == doctest::Approx(6.5f).epsilon(1e-6f));
    }

    TEST_CASE("zero‑length operations are no‑ops")
    {
        didi_compensator::testing::RingAccess rb;
        rb.allocate(2, 128);
        juce::AudioBuffer<float> buf(2, 0);
        CHECK(rb.store(&buf, 0) == RingBufferStatus::ok);
        CHECK(rb.fetch(0, &buf) == RingBufferStatus::ok);
    }

    TEST_CASE("fetch retrieves a single channel without touching the others")
    {
        const int blockSize = 32;
        didi_compensator::testing::RingAccess rb;
        rb.allocate(2, 128);

        juce::AudioBuffer<float> src(2, blockSize);
        fillSequential(src, 1000);
        REQUIRE(rb.store(&src, 0) == RingBufferStatus::ok);

        for(int ch = 0; ch < 2; ++ch) {
            juce::AudioBuffer<float> dst(2, blockSize);
            dst.clear();

            REQUIRE(rb.fetch(&dst, ch, ch, blockSize, 0) == RingBufferStatus::ok);

            const std::array<int, 3> indices {0, blockSize / 2, blockSize - 1};
            for(int idx : indices) {
                CHECK(dst.getSample(ch, idx) == doctest::Approx(src.getSample(ch, idx)).epsilon(1e-6f));
            }

            const int other = 1 - ch;
            for(int idx : indices) {
                CHECK(dst.getSample(other, idx) == doctest::Approx(0.0f).epsilon(1e-6f));
            }
        }
    }

    TEST_CASE("fetch with zero samples is a no-op")
    {
        didi_compensator::testing::RingAccess rb;
        rb.allocate(2, 128);

        juce::AudioBuffer<float> dst(2, 64);
        dst.clear();
        CHECK(rb.fetch(&dst, 0, 0, 0, 0) == RingBufferStatus::ok);
    }
}
} // namespace
