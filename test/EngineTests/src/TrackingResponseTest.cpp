#include "DidiCompensator/dsp/LagTracking.h"
#include "DidiCompensator/processing/AlignmentEngine.h"
#include <doctest/doctest.h>
#include <iostream>

using namespace didi_compensator;

TEST_CASE("tracking confirmation uses audio time at every response speed")
{
    for(int mode = 0; mode < 5; ++mode)
        for(const auto rate : {44100.0, 48000.0, 96000.0, 192000.0})
            for(const auto block : {16, 64, 128, 512}) {
                dsp::LagTrackingMemory memory;
                const auto required = dsp::trackingProfile(dsp::trackingResponseFromIndex(mode)).confirmationSeconds;
                const auto step = block / rate;
                double elapsed = 0;
                bool accepted = false;
                do {
                    elapsed += step;
                    accepted = memory.confirm(120.0f, step, required, 10.0f);
                } while(! accepted && elapsed < 1);
                CAPTURE(mode);
                CAPTURE(rate);
                CAPTURE(block);
                REQUIRE(accepted);
                CHECK(elapsed + 1e-9 >= required);
                CHECK(elapsed <= std::max(2 * step, required + step) + 1e-9);
            }
}

TEST_CASE("pending lag evidence is anchored and follows a consistent moving path")
{
    dsp::LagTrackingMemory memory;
    for(int step = 0; step < 50; ++step) {
        const auto accepted = memory.confirm(120.0f + static_cast<float>(step) * 1.2f, 0.01, 0.5, 10.0f);
        CHECK(accepted == (step == 49));
    }
    memory.reset();
    for(int step = 0; step < 20; ++step)
        CHECK_FALSE(memory.confirm(120, 0.01, 0.5, 10));
    // A different delay abandons the accumulated evidence, not just its label.
    CHECK_FALSE(memory.confirm(300, 0.01, 0.5, 10));
    CHECK(memory.observations() == 1);
    memory.reset();
    for(int step = 0; step < 49; ++step)
        CHECK_FALSE(memory.confirm(120, 0.01, 0.5, 10));
    CHECK(memory.confirm(120, 0.01, 0.5, 10));
}

TEST_CASE("slower local tracking rejects isolated outliers while following movement")
{
    for(int mode = 2; mode < 5; ++mode) {
        dsp::LagTrackingMemory memory;
        const auto width = dsp::trackingProfile(dsp::trackingResponseFromIndex(mode)).medianWidth;
        CHECK(memory.filterSmallChange(44, 42, width) == doctest::Approx(42));
        CHECK(memory.filterSmallChange(42, 42, width) == doctest::Approx(42));
        memory.reset();
        float previous = 42;
        for(int step = 1; step < 100; ++step) {
            const auto proposal = 42 + static_cast<float>(step) * 0.25f;
            const auto filtered = memory.filterSmallChange(proposal, previous, width);
            CHECK(filtered >= previous);
            CHECK(proposal - filtered <= 0.25f * static_cast<float>(width / 2));
            previous = filtered;
        }
    }
}

TEST_CASE("all response modes accept real sustained changes including zero delay")
{
    constexpr double rate = 48000;
    constexpr int size = 128;
    juce::AudioBuffer<float> source(1, static_cast<int>(rate * 4));
    juce::Random random(914);
    for(int n = 0; n < source.getNumSamples(); ++n)
        source.setSample(0, n, random.nextFloat() * 0.4f - 0.2f);
    std::array<double, 5> zeroAcquisitionTimes {};
    for(int mode = 0; mode < 5; ++mode) {
        processing::Settings settings;
        settings.analysisWindowIndex = 0;
        settings.analysisThreshold = -80;
        settings.trackingResponseIndex = mode;
        processing::AlignmentEngine engine;
        engine.prepare(rate, size, 2, settings);
        juce::AudioBuffer<float> block(2, size);
        for(int offset = 0; offset < source.getNumSamples(); offset += size) {
            const int delay = offset < rate ? 200 : offset < rate * 2 ? 0 : 140;
            for(int n = 0; n < size; ++n) {
                const auto position = offset + n;
                block.setSample(0, n, source.getSample(0, position));
                block.setSample(1, n, position >= delay ? source.getSample(0, position - delay) : 0);
            }
            engine.process(block, settings);
            const auto t = offset / rate;
            if(t >= 1 && t < 2 && zeroAcquisitionTimes[static_cast<size_t>(mode)] == 0.0
               && std::abs(engine.telemetry().channels[1].trackedLagSamples) < 0.01f)
                zeroAcquisitionTimes[static_cast<size_t>(mode)] = t - 1 + size / rate;
            if((t > 0.8 && t < 1) || (t > 1.8 && t < 2) || t > 2.8) {
                CAPTURE(mode);
                CAPTURE(t);
                CHECK(std::abs(engine.telemetry().channels[1].trackedLagSamples - static_cast<float>(delay)) < 0.01f);
            }
        }
    }
    for(size_t mode = 0; mode < zeroAcquisitionTimes.size(); ++mode) {
        std::cout << "response=" << mode << " zero-delay reacquisition=" << zeroAcquisitionTimes[mode] << "s\n";
        CHECK(zeroAcquisitionTimes[mode] > 0);
        CHECK(zeroAcquisitionTimes[mode] < 0.8);
        if(mode > 0)
            CHECK(zeroAcquisitionTimes[mode] > zeroAcquisitionTimes[mode - 1]);
    }
}
