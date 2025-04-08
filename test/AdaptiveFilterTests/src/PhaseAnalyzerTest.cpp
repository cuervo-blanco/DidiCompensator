#include <doctest/doctest.h>

#include "DidiCompensate/AdaptiveFilter/PhaseAnalyzer.h"
#include <cmath>
#include <vector>

static void generateSine(std::vector<float>& buf, double fs, double freq, double phase) {
    const int N = static_cast<int> (buf.size());
    const double w = 2.0 * juce::MathConstants<double>::pi * freq / fs;
    for (int n = 0; n < N; ++n)
        buf[static_cast<size_t>(n)] = static_cast<float> (std::sin (w * n + phase));
}

TEST_CASE("PhaseAnalyzer detects known phase shift") {
    constexpr double fs   = 48000.0;
    constexpr int N = 1024; 
    constexpr double freq = 1000.0;
    constexpr float  phi  = juce::MathConstants<float>::pi / 4.0f; // 45°

    std::vector<float> ref (N), tgt (N);
    generateSine (ref, fs, freq, 0.0);
    generateSine (tgt, fs, freq, phi);

    PhaseAnalyzer pa;
    pa.prepare (fs, 10);                   // 1024‑point FFT

    float measured = pa.analyze (ref.data(), tgt.data(), N);

    // wrap expected to (-pi, pi]
    float expected = std::atan2 (std::sin (phi), std::cos (phi));
    CHECK( measured == doctest::Approx(expected).epsilon(1e-3) );
}

