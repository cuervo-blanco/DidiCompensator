#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "DidiCompensate/Components/LevelMeter.h"

constexpr float DB_EPS = 0.05f;

TEST_CASE("LevelMeter::linearToDbSPL converts linear to dB SPL correctly") {
    LevelMeter meter;

    CHECK(meter.linearToDbSPL(1.0f) == doctest::Approx(0.0f).epsilon(DB_EPS));
    CHECK(meter.linearToDbSPL(0.5f) == doctest::Approx(-6.0f).epsilon(DB_EPS));
    CHECK(meter.linearToDbSPL(0.0f) == doctest::Approx(-100.0f).epsilon(DB_EPS));
    CHECK(meter.linearToDbSPL(0.00001f) == doctest::Approx(-100.0f).epsilon(DB_EPS));
    CHECK(meter.linearToDbSPL(2.0f) == doctest::Approx(6.0f).epsilon(DB_EPS));
}

TEST_CASE("LevelMeter::getColorForDb returns appropriate color by dB level") {
    LevelMeter meter;

    CHECK(meter.getColorForDb(-30.0f) == juce::Colours::limegreen);
    CHECK(meter.getColorForDb(-15.0f) == juce::Colours::yellow);
    CHECK(meter.getColorForDb(-3.0f) == juce::Colours::orange);
    CHECK(meter.getColorForDb(2.0f) == juce::Colours::red);
}
