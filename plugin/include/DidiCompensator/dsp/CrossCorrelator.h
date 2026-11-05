#pragma once

#include "DidiCompensator/core/AnalysisBuffer.h"
#include "DidiCompensator/core/Utils.h"
#include "DidiCompensator/processing/Options.h"
#include "LagTracking.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <complex>
#include <vector>

namespace didi_compensator::testing {
struct CorrelatorAccess;
}

namespace didi_compensator::dsp {

/**
 * GCC-PHAT based lag tracker for the active input paths.
 *
 * CrossCorrelator owns the rolling analysis buffer, estimates relative lag,
 * stabilizes large jumps across repeated observations, and publishes relative
 * arrival estimates. Delay planning and audio delay application live elsewhere.
 */
class CrossCorrelator
{
public:
    /**
     * Latest published analysis result for one channel.
     */
    struct ChannelAnalysisState {
        float trackedLagSamples {0.0f};
        float confidence {0.0f};
        float coherence {0.0f};
        float rms {0.0f};
        float polarityCorrelation {1.0f};
        bool signalPresent {false};
        bool analysisEnabled {false};
        bool estimateAccepted {false};
        bool estimateHeld {false};
        bool potentialPolarityInversion {false};
    };

    CrossCorrelator() = default;
    ~CrossCorrelator() = default;

    void initialize(double sampleRate);
    // Allocate buffers and FFT plans before playback; subsequent size changes reuse them.
    void prepare(int maximumWindowSize, int channelCount);
    void setMaximumDelay(int samples) noexcept
    {
        maxDelayInSamples = std::max(0, samples);
    }
    void setAnalysisSize(int blockSize, int windowSize, int channelCount);
    void setConfiguration(int reference,
                          float thresholdDb,
                          float confidence,
                          TrackingResponse response = defaultTrackingResponse) noexcept;
    void clear();

    void enableAnalysisForChannel(int channel);
    void disableAnalysisForChannel(int channel);
    void pushBuffer(juce::AudioBuffer<float>* buffer);
    auto analyze() -> bool;
    void invalidateTracking();
    [[nodiscard]] auto estimateLagForChannel(int referenceChannel, int targetChannel, float* confidence = nullptr)
        -> float;
    [[nodiscard]] auto getChannelAnalysisState(int channel) const -> ChannelAnalysisState;
    [[nodiscard]] auto isAnalysisPrimed() const noexcept -> bool;

private:
    friend struct didi_compensator::testing::CorrelatorAccess;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossCorrelator)
    struct LagEstimate {
        float lagSamples {0.0f};
        float confidence {0.0f};
        float coherence {0.0f};
        bool valid {false};
        bool held {false};
    };

    // Rate at which the analysis cadence, the decay unit and the pending-lag
    // tolerance are stated; each is rescaled to the running rate.
    static constexpr double referenceSampleRate = 48000.0;
    // Nominal estimate cadence (samples at referenceSampleRate, 2.67 ms): a
    // single measured pair is estimated once per step; several measured pairs
    // share it, down to the minimum quantum in the .cpp.
    static constexpr double analysisCadenceSamples = 128.0;
    // Used before initialize() and whenever it receives a non-positive rate.
    static constexpr double fallbackSampleRate = 44100.0;

    [[nodiscard]] auto estimateLagGccPhat(int referenceChannel, int targetChannel) -> LagEstimate;
    [[nodiscard]] auto estimateLagFromDominantPhase() const -> LagEstimate;
    [[nodiscard]] auto clampReferenceChannel() const -> int;
    [[nodiscard]] auto getCurrentAnalysisThreshold() const -> float;
    [[nodiscard]] auto getCurrentMinimumConfidence() const -> float;
    [[nodiscard]] auto calculateRms(const float* samples, int numSamples) const -> float;
    [[nodiscard]] auto sampleFromLinearBuffer(const float* samples, int numSamples, double sampleIndex) const -> float;
    [[nodiscard]] auto calculateAlignedCorrelation(const float* referenceSamples,
                                                   const float* targetSamples,
                                                   int numSamples,
                                                   float lagSamples) const -> double;
    [[nodiscard]] auto refineMatchingDelay(const float* reference, const float* target, float lag) const -> float;
    [[nodiscard]] auto estimateSubSampleOffset(const std::vector<float>& curve, int peakIndex) const -> float;
    [[nodiscard]] auto stabilizeLagEstimate(int targetChannel, const LagEstimate& rawEstimate) -> LagEstimate;
    // Per-decay-unit factor base raised to the elapsed analysis step (.cpp).
    [[nodiscard]] auto decayOverAnalysisStep(float base) const -> float;
    // Confidence of a held estimate: previous decayed by holdConfidenceDecay
    // over the step, at least floor, at most maximumHeldConfidence (.cpp).
    [[nodiscard]] auto heldConfidence(float previous, float floor) const -> float;
    void resetCoherenceState();
    void resetTrackingState();
    auto getLinearSamples(int channel) noexcept -> const float*;

    float defaultAnalysisThresholdDb {processing::defaultAnalysisThresholdDb};
    float defaultMinimumConfidence {processing::defaultMinimumConfidence};
    int defaultReferenceChannel {processing::defaultReferenceChannel};
    TrackingResponse trackingResponse {defaultTrackingResponse};

    int blockSize {0};
    int analysisWindowSize {0};
    int inputChannelCount {0};
    int maxDelayInSamples {0};
    int fftSize {0};
    int fftOrder {0};
    double sampleRate {fallbackSampleRate};

    /**
     * Analysis state of one input path, owned by the audio thread.
     *
     * Every reset goes through one named operation, which states what it keeps:
     * clear() uses clearAll(); a reference change, a disabled measured path and
     * analysis with every path disabled use clearTrack(); the reference uses
     * becomeReference(); a silent pair uses withdrawLock(); invalidateTracking()
     * uses invalidateLock(). Coherence histories are not path state: they are
     * reset together by resetCoherenceState().
     */
    struct PathState {
        float committedLagSamples {0.0f};
        float confidence {0.0f};
        float coherence {0.0f};
        float rms {0.0f};
        float polarityCorrelation {0.0f};
        int samplesSinceEstimate {0};
        LagTrackingMemory trackingMemory;
        bool analysisEnabled {false};
        bool signalDetected {false};
        bool estimateAccepted {false};
        bool estimateHeld {false};
        bool potentialPolarityInversion {false};
        bool trackedLagInitialized {false};
        bool reacquiring {false};

        // Pending jump evidence only; keeps everything else.
        void clearPendingEvidence() noexcept
        {
            trackingMemory.reset();
        }

        // Forget the track (lag, lock, polarity, evidence); keeps the enable
        // flag, levels and the elapsed-time counter.
        void clearTrack() noexcept
        {
            committedLagSamples = 0.0f;
            confidence = 0.0f;
            coherence = 0.0f;
            estimateAccepted = false;
            estimateHeld = false;
            polarityCorrelation = 0.0f;
            potentialPolarityInversion = false;
            trackedLagInitialized = false;
            reacquiring = false;
            clearPendingEvidence();
        }

        // clearTrack() plus the enable flag, levels and elapsed time: keeps nothing.
        void clearAll() noexcept
        {
            clearTrack();
            rms = 0.0f;
            samplesSinceEstimate = 0;
            analysisEnabled = false;
            signalDetected = false;
        }

        // The reference measures itself: zero lag, full confidence and polarity,
        // accepted when it has signal; keeps the enable flag, levels and elapsed time.
        void becomeReference() noexcept
        {
            committedLagSamples = 0.0f;
            confidence = 1.0f;
            coherence = 1.0f;
            estimateAccepted = signalDetected;
            estimateHeld = false;
            polarityCorrelation = 1.0f;
            potentialPolarityInversion = false;
            trackedLagInitialized = false;
            reacquiring = false;
            clearPendingEvidence();
        }

        // Confidence no longer holds: withdraw the lock and reacquire; keeps
        // lag, track, polarity, the enable flag, levels and elapsed time.
        void invalidateLock() noexcept
        {
            clearPendingEvidence();
            confidence = 0.0f;
            coherence = 0.0f;
            estimateAccepted = false;
            estimateHeld = false;
            reacquiring = true;
        }

        // invalidateLock() plus polarity, for a silent pair; keeps lag and
        // track, the enable flag, levels and elapsed time.
        void withdrawLock() noexcept
        {
            invalidateLock();
            polarityCorrelation = 0.0f;
            potentialPolarityInversion = false;
        }
    };

    // Sized to the prepared channel count; loops stop at inputChannelCount.
    std::vector<PathState> pathStates;
    int nextAnalysisChannel {0};
    int estimatesLastAnalysis {0};
    int samplesSinceAnalysis {0};
    // Elapsed time since this pair's last estimate; one nominal cadence step
    // until analyze() measures one.
    double analysisStepSeconds {analysisCadenceSamples / referenceSampleRate};
    core::AnalysisBuffer analysisBuffer;
    juce::AudioBuffer<float> linearAnalysis;
    std::vector<std::unique_ptr<juce::dsp::FFT>> fftPlans;
    juce::dsp::FFT* fft {nullptr};
    std::vector<float> correlationCurve, windowWeights;
    int cachedReferenceSpectrum {-1};
    int preparedWindowSize {0};
    int preparedChannelCount {0};
    juce::HeapBlock<float> referenceFftData, targetFftData, correlationFftData;
    juce::HeapBlock<juce::dsp::Complex<float>> referenceSpectrum, targetSpectrum;
    std::vector<std::vector<float>> smoothedReferenceAutoPowerByChannel;
    std::vector<std::vector<float>> smoothedTargetAutoPowerByChannel;
    std::vector<std::vector<std::complex<float>>> smoothedCrossPowerByChannel;
    int lastReferenceChannel {-1};
};
} // namespace didi_compensator::dsp
