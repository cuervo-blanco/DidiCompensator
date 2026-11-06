#pragma once

#include <juce_core/juce_core.h>

#include <cmath>

namespace didi_compensator::dsp {

/**
 * Zero-lag normalised correlation of two equally long signals:
 * sum(r * m) / sqrt(sum(r * r) * sum(m * m)). It is not mean-removed, so a
 * shared DC offset counts as agreement.
 *
 * Contract
 * - Sums are double and accumulated in sample order, each product formed as
 *   double(r) * double(m) inside its `+=`. Keep that shape: with the default
 *   -ffp-contract=on, moving a product into its own statement disables FMA
 *   contraction and changes how the sums round.
 * - `result(silenceThreshold)` is not measured when the denominator is
 *   <= silenceThreshold: silence, near silence or no samples (and, for the
 *   pointer form, a null pointer). `value` is then 0 and carries no meaning.
 * - Otherwise it is measured and `value` is the ratio converted to float and
 *   clamped to [-1, 1]. Non-finite input is not filtered: NaN or Inf samples
 *   give a measured NaN, because NaN <= threshold is false and the clamp
 *   passes NaN through.
 * - The threshold has no default: each caller passes the exact value it
 *   compares against (a float constant keeps its promoted value).
 *
 * What an unmeasured window reports belongs to the caller:
 * - AdaptiveFirFilter (threshold 1e-5f): 0 in its before/after readouts.
 * - TelemetryCollector (1e-9): 0 and "unavailable", so the display and the FIR
 *   gate can tell a silent path from an uncorrelated one.
 * - PhaseAssist (1e-9f): -1, the worst search score, so a silent window never
 *   wins the candidate search or counts as an improvement.
 *
 * Allocation-free, lock-free, one pass; add() lets a caller feed samples it
 * produces on the fly without buffering them. The correlator's aligned
 * correlation (correlator::alignedCorrelation) stays separate: it interpolates
 * a fractional lag, gates on overlap and callers need its double result.
 */
class NormalizedCorrelation
{
public:
    struct Result {
        float value {0.0f};
        bool measured {false};

        [[nodiscard]] constexpr auto valueOr(float unmeasuredValue) const noexcept -> float
        {
            return measured ? value : unmeasuredValue;
        }
    };

    void add(float referenceSample, float measuredSample) noexcept
    {
        crossSum += static_cast<double>(referenceSample) * static_cast<double>(measuredSample);
        referencePower += static_cast<double>(referenceSample) * static_cast<double>(referenceSample);
        measuredPower += static_cast<double>(measuredSample) * static_cast<double>(measuredSample);
    }

    [[nodiscard]] auto result(double silenceThreshold) const noexcept -> Result
    {
        const auto denominator = std::sqrt(referencePower * measuredPower);
        if(denominator <= silenceThreshold) {
            return {};
        }

        return {juce::jlimit(-1.0f, 1.0f, static_cast<float>(crossSum / denominator)), true};
    }

private:
    double crossSum {0.0};
    double referencePower {0.0};
    double measuredPower {0.0};
};

[[nodiscard]] inline auto normalizedCorrelation(const float* referenceSamples,
                                                const float* measuredSamples,
                                                int numSamples,
                                                double silenceThreshold) noexcept -> NormalizedCorrelation::Result
{
    if(referenceSamples == nullptr || measuredSamples == nullptr || numSamples <= 0) {
        return {};
    }

    NormalizedCorrelation correlation;
    for(int sample = 0; sample < numSamples; ++sample) {
        correlation.add(referenceSamples[sample], measuredSamples[sample]);
    }

    return correlation.result(silenceThreshold);
}

} // namespace didi_compensator::dsp
