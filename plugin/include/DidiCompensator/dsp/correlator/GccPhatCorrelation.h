#pragma once

// Internal to CrossCorrelator (dsp/CrossCorrelator.h); not part of the dsp API.

#include "Common.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <complex>
#include <memory>
#include <vector>

namespace didi_compensator::testing {
struct GccPhatCorrelationAccess;
}

namespace didi_compensator::dsp::correlator {

/** The strongest correlation-curve peak in a range, and its contrast. */
struct CorrelationPeak {
    float lagSamples {0.0f};
    float bestValue {0.0f};
    float confidence {0.0f};
    int curveIndex {0};
    bool valid {false};
};

/**
 * Coherence-weighted GCC-PHAT between the reference and one target window.
 *
 * Owns the FFT plans and work buffers, the analysis window, both spectra (the
 * reference one cached until invalidated), one coherence history per measured
 * path and the correlation curve. correlate() fills the curve; findPeak()
 * evaluates any index range of it; estimateFromDominantPhase() reads the
 * spectra of the last correlate(). Curve index i is lag maxDelaySamples - i,
 * where maxDelaySamples is the value passed to the call. Allocates only in
 * prepare().
 */
class GccPhatCorrelation
{
public:
    // Allocates plans, buffers and coherence histories for windows up to the maximum.
    void prepare(int maximumWindowSize, int channelCount);
    // Builds the analysis window and selects the plan for this window size;
    // sizes the curve for lags up to maxDelaySamples.
    void setWindowSize(int windowSize, int maxDelaySamples);
    [[nodiscard]] auto isConfigured() const noexcept -> bool
    {
        return fft != nullptr;
    }

    // New audio: the next correlate() transforms the reference again.
    void invalidateReferenceSpectrum() noexcept
    {
        cachedReferenceSpectrum = -1;
    }
    // Zeroes every path's coherence history.
    void resetCoherence();

    // Transforms both windows (the reference only when not cached for
    // referenceChannel), updates coherenceChannel's history (none when
    // negative) over an elapsed step of stepSeconds, and fills the curve.
    // Returns the magnitude-weighted average coherence (0 without history).
    auto correlate(int referenceChannel,
                   const float* referenceSamples,
                   const float* targetSamples,
                   int coherenceChannel,
                   double stepSeconds,
                   int maxDelaySamples) -> float;

    [[nodiscard]] auto curveSize() const noexcept -> int
    {
        return static_cast<int>(correlationCurve.size());
    }
    // Strongest peak in [startIndex, endIndex] (clamped to the curve), its
    // contrast over the rest of the curve as confidence, and its sub-sample
    // lag; valid when confidence reaches minimumConfidence.
    [[nodiscard]] auto findPeak(int startIndex, int endIndex, int maxDelaySamples, float minimumConfidence) const
        -> CorrelationPeak;
    // Lag from the phase of the strongest shared bin of the last spectra.
    [[nodiscard]] auto estimateFromDominantPhase(int maxDelaySamples, float minimumConfidence) const -> LagEstimate;

private:
    friend struct didi_compensator::testing::GccPhatCorrelationAccess;

    int windowSize {0};
    int fftSize {0};
    int fftOrder {0};
    std::vector<std::unique_ptr<juce::dsp::FFT>> fftPlans;
    juce::dsp::FFT* fft {nullptr};
    std::vector<float> correlationCurve, windowWeights;
    int cachedReferenceSpectrum {-1};
    juce::HeapBlock<float> referenceFftData, targetFftData, correlationFftData;
    juce::HeapBlock<juce::dsp::Complex<float>> referenceSpectrum, targetSpectrum;
    std::vector<std::vector<float>> smoothedReferenceAutoPowerByChannel;
    std::vector<std::vector<float>> smoothedTargetAutoPowerByChannel;
    std::vector<std::vector<std::complex<float>>> smoothedCrossPowerByChannel;
};
} // namespace didi_compensator::dsp::correlator
