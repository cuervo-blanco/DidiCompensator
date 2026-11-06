#pragma once

// Internal to CrossCorrelator (dsp/CrossCorrelator.h); not part of the dsp API.

namespace didi_compensator::dsp::correlator {

// Correlation rounding tolerance: ties and "exact" integer matches.
inline constexpr double correlationRoundingTolerance = 1.0e-12;

// Time-domain checks of a lag on two linear windows of numSamples samples.
// A positive lag means the target arrives later than the reference.

// Normalized correlation (-1..1) of the two windows aligned at lagSamples: the
// earlier waveform is delayed (fractional lags interpolated linearly), as the
// output stage does. 0 when fewer than a quarter of the samples overlap or
// either side is silent.
[[nodiscard]] auto alignedCorrelation(const float* referenceSamples,
                                      const float* targetSamples,
                                      int numSamples,
                                      float lagSamples) noexcept -> double;

// Final lag for a selected GCC peak: integerLag when it aligns the windows
// exactly; otherwise a two-tap waveform fit near lagSamples (capped at
// maxDelaySamples) when that fit is near-exact; otherwise lagSamples.
[[nodiscard]] auto matchWaveformDelay(const float* referenceSamples,
                                      const float* targetSamples,
                                      int numSamples,
                                      int maxDelaySamples,
                                      float integerLag,
                                      float lagSamples) noexcept -> float;
} // namespace didi_compensator::dsp::correlator
