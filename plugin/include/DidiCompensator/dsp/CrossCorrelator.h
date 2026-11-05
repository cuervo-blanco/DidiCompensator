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
    auto getActiveChannelsForAnalysis() const -> const juce::Array<bool>&;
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
    void clearPendingLagState(int channel);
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
    double sampleRate {44100.0};

    juce::Array<bool> activeChannelsForAnalysis;
    juce::Array<float> committedLagSamples;
    juce::Array<float> lastConfidenceByChannel;
    juce::Array<float> lastCoherenceByChannel;
    juce::Array<float> lastRmsByChannel;
    juce::Array<float> lastPolarityCorrelationByChannel;
    std::vector<LagTrackingMemory> trackingMemoryByChannel;
    juce::Array<int> samplesSinceEstimateByChannel;
    int nextAnalysisChannel {0};
    int estimatesLastAnalysis {0};
    int samplesSinceAnalysis {0};
    double analysisStepSeconds {128.0 / 48000.0};
    juce::Array<bool> signalDetectedByChannel;
    juce::Array<bool> acceptedEstimateByChannel;
    juce::Array<bool> heldEstimateByChannel;
    juce::Array<bool> potentialPolarityInversionByChannel;
    juce::Array<bool> trackedLagInitializedByChannel;
    juce::Array<bool> reacquiringByChannel;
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
