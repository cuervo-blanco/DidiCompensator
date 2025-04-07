#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "DidiCompensate/Utilities/PeakFinder.h"

TEST_CASE("PeakFinder::findPeaks detects maxima correctly") {
    std::vector<float> signal = { 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 2.0f, 0.0f };
    std::vector<int> peaks;

    PeakFinder::findPeaks(signal, peaks, true, 1.0f); // Looking for maxima

    std::vector<int> expected = { 1, 5 };
    CHECK(peaks == expected);
}

TEST_CASE("PeakFinder::findPeaks detects minima correctly") {
    std::vector<float> signal = { 0.0f, -1.0f, 0.0f, 1.0f, 0.0f, -2.0f, 0.0f };
    std::vector<int> peaks;

    PeakFinder::findPeaks(signal, peaks, true, -1.0f); // Looking for minima

    std::vector<int> expected = { 1, 5 };
    CHECK(peaks == expected);
}

TEST_CASE("PeakFinder::findPeaks respects includeEndpoints = false") {
    std::vector<float> signal = { 2.0f, 0.0f, 2.0f, 0.0f, 2.0f };
    std::vector<int> peaks;

    PeakFinder::findPeaks(signal, peaks, false, 1.0f); // Maxima, no endpoints

    std::vector<int> expected = { 2 };
    CHECK(peaks == expected);
}
