#include "DidiCompensator/dsp/correlator/WaveformMatching.h"

#include "DidiCompensator/dsp/correlator/Common.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp::correlator {
namespace {
    // Private tuning. Each value and its literal type (float or double) is
    // part of the estimator's behaviour; change them only to retune.

    // Aligned correlation needs at least 1/minimumOverlapDivisor of the window.
    constexpr int minimumOverlapDivisor = 4;
    // Interpolation fraction (samples) below which the earlier sample is used as is.
    constexpr float interpolationSnapSamples = 1.0e-6f;
    // Two-tap fit: determinant <= ratio * aa * bb is singular (relative).
    constexpr double twoTapSingularityRatio = 1e-8;
    // Two-tap fit: summed tap gain below this (linear) is no match.
    constexpr double minimumTwoTapGain = 1e-9;
    // Two-tap fit: residual energy above this fraction of the target's is no match.
    constexpr double twoTapResidualRatio = 1e-8;

    auto sampleFromLinearBuffer(const float* samples, int numSamples, double sampleIndex) noexcept -> float
    {
        if(samples == nullptr || numSamples <= 0 || sampleIndex < 0.0
           || sampleIndex > static_cast<double>(numSamples - 1)) {
            return 0.0f;
        }

        const auto baseIndex = static_cast<int>(std::floor(sampleIndex));
        const auto nextIndex = std::min(baseIndex + 1, numSamples - 1);
        const auto fraction = static_cast<float>(sampleIndex - static_cast<double>(baseIndex));
        const auto firstSample = samples[baseIndex];

        if(fraction <= interpolationSnapSamples) {
            return firstSample;
        }

        return juce::jmap(fraction, firstSample, samples[nextIndex]);
    }

    auto
        refineMatchingDelay(const float* reference, const float* target, int numSamples, int maxDelaySamples, float lag)
            -> float
    {
        const auto* early = lag >= 0 ? reference : target;
        const auto* late = lag >= 0 ? target : reference;
        const auto whole = static_cast<int>(std::floor(std::abs(lag)));
        double aa = 0, ab = 0, bb = 0, ay = 0, by = 0, yy = 0;
        for(int n = whole + 1; n < numSamples; ++n) {
            const double a = early[n - whole], b = early[n - whole - 1], y = late[n];
            aa += a * a;
            ab += a * b;
            bb += b * b;
            ay += a * y;
            by += b * y;
            yy += y * y;
        }
        const auto determinant = aa * bb - ab * ab;
        if(yy <= spectrumEpsilon || determinant <= twoTapSingularityRatio * aa * bb)
            return lag;

        // Fit y = gain * ((1-f) * a + f * b). Only a near-exact two-tap
        // match may override PHAT; do not fit coloration or silence as new timing.
        const auto aWeight = (ay * bb - by * ab) / determinant;
        const auto bWeight = (by * aa - ay * ab) / determinant;
        const auto gain = aWeight + bWeight;
        if(std::abs(gain) < minimumTwoTapGain)
            return lag;
        const auto fraction = bWeight / gain;
        const auto residual = yy - aWeight * ay - bWeight * by;
        if(! std::isfinite(fraction) || fraction < 0 || fraction > 1 || residual > yy * twoTapResidualRatio)
            return lag;
        return std::copysign(std::min(static_cast<float>(maxDelaySamples), static_cast<float>(whole + fraction)), lag);
    }
} // namespace

auto alignedCorrelation(const float* referenceSamples,
                        const float* targetSamples,
                        int numSamples,
                        float lagSamples) noexcept -> double
{
    if(referenceSamples == nullptr || targetSamples == nullptr || numSamples <= 1) {
        return 0.0f;
    }

    double crossSum = 0.0;
    double referencePower = 0.0;
    double targetPower = 0.0;
    int overlapCount = 0;

    // Match the output stage: delay the earlier waveform, rather than advance
    // (and interpolate a second time) the already delayed waveform.
    const auto delay = std::abs(static_cast<double>(lagSamples));
    for(int sample = static_cast<int>(std::ceil(delay)); sample < numSamples; ++sample) {
        const auto referenceValue = lagSamples >= 0
                                        ? sampleFromLinearBuffer(referenceSamples, numSamples, sample - delay)
                                        : referenceSamples[sample];
        const auto targetValue =
            lagSamples < 0 ? sampleFromLinearBuffer(targetSamples, numSamples, sample - delay) : targetSamples[sample];
        crossSum += static_cast<double>(referenceValue) * static_cast<double>(targetValue);
        referencePower += static_cast<double>(referenceValue) * static_cast<double>(referenceValue);
        targetPower += static_cast<double>(targetValue) * static_cast<double>(targetValue);
        ++overlapCount;
    }

    const auto denominator = std::sqrt(referencePower * targetPower);
    if(overlapCount < numSamples / minimumOverlapDivisor || denominator <= spectrumEpsilon) {
        return 0.0f;
    }

    return juce::jlimit(-1.0, 1.0, crossSum / denominator);
}

auto matchWaveformDelay(const float* referenceSamples,
                        const float* targetSamples,
                        int numSamples,
                        int maxDelaySamples,
                        float integerLag,
                        float lagSamples) noexcept -> float
{
    // Do not modulate an exact integer match with a biased fractional PHAT peak.
    // A genuinely fractional or coloured path keeps its fractional estimate.
    const auto integerMatch = std::abs(alignedCorrelation(referenceSamples, targetSamples, numSamples, integerLag));
    if(integerMatch >= 1.0 - correlationRoundingTolerance)
        return integerLag;
    return refineMatchingDelay(referenceSamples, targetSamples, numSamples, maxDelaySamples, lagSamples);
}
} // namespace didi_compensator::dsp::correlator
