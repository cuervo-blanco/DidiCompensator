// Pins how option indices reach the engine and DSP. The expected values are written
// out rather than read from the option tables, because saved sessions store indices.
#include "DidiCompensator/processing/AlignmentEngine.h"
#include <doctest/doctest.h>

#include <algorithm>
#include <array>

namespace didi_compensator::testing {
struct EngineAccess {
    static auto firTaps(const processing::AlignmentEngine& engine) -> int
    {
        return engine.adaptiveFirFilter.getTapCount();
    }
    static auto channels(const processing::AlignmentEngine& engine) -> int
    {
        return engine.inputChannelCount;
    }
    static auto maxDelay(const processing::AlignmentEngine& engine) -> int
    {
        return engine.maxDelaySamples;
    }
};
} // namespace didi_compensator::testing

using namespace didi_compensator;
using didi_compensator::testing::EngineAccess;

namespace {
struct IndexCase {
    int index;
    int expected;
};
constexpr std::array windowCases {IndexCase {0, 512},
                                  IndexCase {1, 1024},
                                  IndexCase {2, 2048},
                                  IndexCase {3, 4096},
                                  IndexCase {-1, 512},
                                  IndexCase {-100, 512},
                                  IndexCase {4, 4096},
                                  IndexCase {99, 4096}};
constexpr std::array tapCases {IndexCase {0, 24},
                               IndexCase {1, 48},
                               IndexCase {2, 96},
                               IndexCase {3, 192},
                               IndexCase {-1, 24},
                               IndexCase {-100, 24},
                               IndexCase {4, 192},
                               IndexCase {99, 192}};
auto validCalibration(int reference, int target) -> dsp::AdaptiveFirFilter::Calibration
{
    dsp::AdaptiveFirFilter::Calibration calibration;
    calibration.learned[0] = calibration.applied[0] = 1.0f;
    calibration.sampleRate = 48000.0;
    calibration.reference = reference;
    calibration.target = target;
    calibration.taps = 24;
    calibration.valid = true;
    return calibration;
}
} // namespace

TEST_CASE("option tables keep the order and values stored in saved sessions")
{
    using namespace processing;
    static_assert(analysisWindowOptions == std::array {512, 1024, 2048, 4096});
    static_assert(adaptiveFirTapOptions == std::array {24, 48, 96, 192});
    static_assert(maximumAnalysisWindowIndex == 3);
    static_assert(maximumAdaptiveFirTapIndex == 3);
    static_assert(defaultAnalysisWindowIndex == 3);
    static_assert(defaultAdaptiveFirTapIndex == 0);
    static_assert(maximumSupportedChannelCount == 8);
    static_assert(noexcept(analysisWindowSamplesForIndex(0))&& noexcept(adaptiveFirTapsForIndex(0)));
    static_assert(analysisWindowSamplesForIndex(defaultAnalysisWindowIndex) == 4096);
    static_assert(adaptiveFirTapsForIndex(defaultAdaptiveFirTapIndex) == 24);
    static_assert(dsp::AdaptiveFirFilter::defaultTapCount == adaptiveFirTapOptions.front());
    static_assert(dsp::AdaptiveFirFilter::maximumTapCount == adaptiveFirTapOptions.back());

    for(const auto& testCase : windowCases) {
        CAPTURE(testCase.index);
        CHECK(analysisWindowSamplesForIndex(testCase.index) == testCase.expected);
    }
    for(const auto& testCase : tapCases) {
        CAPTURE(testCase.index);
        CHECK(adaptiveFirTapsForIndex(testCase.index) == testCase.expected);
    }
    // The serializer used this formula before the table became authoritative.
    for(int index = -5; index < 10; ++index) {
        CAPTURE(index);
        CHECK(adaptiveFirTapsForIndex(index) == (24 << std::clamp(index, 0, 3)));
    }
}

TEST_CASE("engine maps analysis window indices in order and clamps invalid ones")
{
    for(const auto& testCase : windowCases) {
        CAPTURE(testCase.index);
        processing::Settings settings;
        settings.analysisWindowIndex = testCase.index;
        processing::AlignmentEngine engine;
        engine.prepare(48000.0, 256, 2, settings);
        CHECK(engine.telemetry().analysisWindowSamples == testCase.expected);
        CHECK(EngineAccess::maxDelay(engine) == testCase.expected / 2);
    }
}

TEST_CASE("engine applies a changed analysis window index while processing")
{
    processing::Settings settings;
    settings.analysisWindowIndex = 0;
    processing::AlignmentEngine engine;
    engine.prepare(48000.0, 256, 2, settings);
    juce::AudioBuffer<float> block(2, 256);
    block.clear();
    for(const auto& testCase : windowCases) {
        CAPTURE(testCase.index);
        settings.analysisWindowIndex = testCase.index;
        engine.process(block, settings);
        CHECK(engine.telemetry().analysisWindowSamples == testCase.expected);
    }
}

TEST_CASE("engine maps FIR tap indices in order and clamps invalid ones")
{
    for(const auto& testCase : tapCases) {
        CAPTURE(testCase.index);
        processing::Settings settings;
        settings.adaptiveFirTapIndex = testCase.index;
        processing::AlignmentEngine engine;
        engine.prepare(48000.0, 256, 2, settings);
        CHECK(EngineAccess::firTaps(engine) == testCase.expected);

        settings.adaptiveFirTapIndex = 1;
        engine.prepare(48000.0, 256, 2, settings);
        REQUIRE(EngineAccess::firTaps(engine) == 48);
        settings.adaptiveFirTapIndex = testCase.index;
        juce::AudioBuffer<float> block(2, 256);
        block.clear();
        engine.process(block, settings);
        CHECK(EngineAccess::firTaps(engine) == testCase.expected);
    }
}

TEST_CASE("default settings select the 4096-sample window and 24 taps with eight enabled channels")
{
    const processing::Settings settings;
    CHECK(settings.analysisWindowIndex == 3);
    CHECK(settings.adaptiveFirTapIndex == 0);
    CHECK(settings.enabled.size() == 8);
    CHECK(settings.inverted.size() == 8);
    CHECK(settings.gainDb.size() == 8);
    for(size_t channel = 0; channel < 8; ++channel) {
        CAPTURE(channel);
        CHECK(settings.enabled[channel]);
        CHECK_FALSE(settings.inverted[channel]);
        CHECK(settings.gainDb[channel] == 0.0f);
    }

    processing::AlignmentEngine engine;
    engine.prepare(48000.0, 256, 2);
    CHECK(engine.telemetry().analysisWindowSamples == 4096);
    CHECK(EngineAccess::firTaps(engine) == 24);
}

TEST_CASE("engine limits prepared channels to between two and eight")
{
    for(const auto& testCase :
        std::array {IndexCase {-1, 2}, IndexCase {1, 2}, IndexCase {2, 2}, IndexCase {8, 8}, IndexCase {9, 8}}) {
        CAPTURE(testCase.index);
        processing::AlignmentEngine engine;
        engine.prepare(48000.0, 256, testCase.index);
        CHECK(EngineAccess::channels(engine) == testCase.expected);
    }
}

TEST_CASE("FIR calibration paths are limited to eight channels")
{
    using Filter = dsp::AdaptiveFirFilter;
    CHECK(Filter::isValidCalibration(validCalibration(0, 7)));
    CHECK(Filter::isValidCalibration(validCalibration(7, 0)));
    CHECK_FALSE(Filter::isValidCalibration(validCalibration(0, 8)));
    CHECK_FALSE(Filter::isValidCalibration(validCalibration(8, 0)));
    CHECK_FALSE(Filter::isValidCalibration(validCalibration(-1, 0)));
    CHECK_FALSE(Filter::isValidCalibration(validCalibration(0, -1)));
}

TEST_CASE("the FIR filter bounds any tap count by the option range without snapping to options")
{
    CHECK(dsp::AdaptiveFirFilter::defaultTapCount == 24);
    CHECK(dsp::AdaptiveFirFilter::maximumTapCount == 192);
    for(const auto& testCase : std::array {IndexCase {0, 24},
                                           IndexCase {23, 24},
                                           IndexCase {24, 24},
                                           IndexCase {100, 100},
                                           IndexCase {192, 192},
                                           IndexCase {193, 192}}) {
        CAPTURE(testCase.index);
        dsp::AdaptiveFirFilter filter;
        filter.prepare(48000.0, 256);
        filter.setTapCount(testCase.index);
        CHECK(filter.getTapCount() == testCase.expected);
    }

    auto calibration = validCalibration(0, 1);
    for(const auto& testCase :
        std::array {IndexCase {23, 0}, IndexCase {24, 1}, IndexCase {100, 1}, IndexCase {192, 1}, IndexCase {193, 0}}) {
        CAPTURE(testCase.index);
        calibration.taps = testCase.index;
        CHECK(dsp::AdaptiveFirFilter::isValidCalibration(calibration) == (testCase.expected == 1));
    }
}
