#pragma once

// Internal to CrossCorrelator (dsp/CrossCorrelator.h); not part of the dsp API.
// The result type and the tuning shared by more than one correlator component.
// Each value and its literal type is part of the estimator's behaviour.

#include <cmath>

namespace didi_compensator::dsp::correlator {

/** One pair's lag estimate, as produced by the GCC stage and the stabilizer. */
struct LagEstimate {
    float lagSamples {0.0f};
    float confidence {0.0f};
    float coherence {0.0f};
    bool valid {false};
    bool held {false};
};

// Rate at which the analysis cadence, the decay unit and the pending-lag
// tolerance are stated; each is rescaled to the running rate.
inline constexpr double referenceSampleRate = 48000.0;

// Per-step factors (coherence smoothing, held-confidence decay) are stated
// per decay unit: this many samples at referenceSampleRate (2.67 ms), and are
// raised to the elapsed step measured in that unit. Shares its value with the
// analysis cadence but is a separate policy.
inline constexpr double decayReferenceSamples = 128.0;

// Float magnitude/energy/peak below which a value counts as silence (linear).
inline constexpr float spectrumEpsilon = 1.0e-9f;

// Per-decay-unit factor base raised to an elapsed step of stepSeconds.
[[nodiscard]] inline auto decayOverStep(float base, double stepSeconds) noexcept -> float
{
    return static_cast<float>(std::pow(base, stepSeconds * referenceSampleRate / decayReferenceSamples));
}
} // namespace didi_compensator::dsp::correlator
