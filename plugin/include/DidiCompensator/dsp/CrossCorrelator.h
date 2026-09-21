#pragma once

#include "DidiCompensator/core/AnalysisBuffer.h"
#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/core/Utils.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <complex>
#include <vector>

namespace didi_compensator::dsp {

/**
 * GCC-PHAT based lag tracker for the active input paths.
 *
 * CrossCorrelator owns the rolling analysis buffer, estimates relative lag,
 * stabilizes large jumps across repeated observations, and updates
 * DelayHistory with the delays needed to line up all active channels against
 * the latest detected arrival.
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
        bool potentialPolarityInversion {false};
    };

    CrossCorrelator() = default;
    ~CrossCorrelator() = default;

    void initialize(double sampleRate);
    // Allocate buffers and FFT plans before playback; subsequent size changes reuse them.
    void prepare(int maximumWindowSize, int channelCount);
    void setDelayHistory(core::DelayHistory* history, int maxDelayInSamples);
    void setAnalysisSize(int blockSize, int windowSize, int channelCount);
    void setParameters(const std::atomic<float>* referenceChannelParameter,
                       const std::atomic<float>* analysisThresholdParameter,
                       const std::atomic<float>* minimumConfidenceParameter);
    void clear(bool resetDelays = true);

    void enableAnalysisForChannel(int channel);
    void disableAnalysisForChannel(int channel);
    void pushBuffer(juce::AudioBuffer<float>* buffer);
    void updateDelayHistory();
    void invalidateTracking();
    auto getActiveChannelsForAnalysis() -> juce::Array<bool>*;
    [[nodiscard]] auto estimateLagForChannel(int referenceChannel, int targetChannel, float* confidence = nullptr)
        -> float;
    [[nodiscard]] auto getChannelAnalysisState(int channel) const -> ChannelAnalysisState;
    [[nodiscard]] auto isAnalysisPrimed() const noexcept -> bool;

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossCorrelator)
    struct LagEstimate {
        float lagSamples {0.0f};
        float confidence {0.0f};
        float coherence {0.0f};
        bool valid {false};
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
                                                   float lagSamples) const -> float;
    [[nodiscard]] auto estimateSubSampleOffset(const std::vector<float>& curve, int peakIndex) const -> float;
    [[nodiscard]] auto stabilizeLagEstimate(int targetChannel, const LagEstimate& rawEstimate) -> LagEstimate;
    void clearPendingLagState(int channel);
    void resetCoherenceState();
    void resetTrackingState();
    auto getLinearSamples(int channel) noexcept -> const float*;

    core::DelayHistory* delayHistory {nullptr};
    const std::atomic<float>* referenceChannelParameter {nullptr};
    const std::atomic<float>* analysisThresholdParameter {nullptr};
    const std::atomic<float>* minimumConfidenceParameter {nullptr};
    float defaultAnalysisThresholdDb {-34.0f};
    float defaultMinimumConfidence {0.1f};
    int defaultReferenceChannel {0};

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
    juce::Array<float> pendingLagSamplesByChannel;
    juce::Array<float> pendingConfidenceByChannel;
    juce::Array<float> pendingCoherenceByChannel;
    juce::Array<int> pendingRepeatCountByChannel;
    juce::Array<int> belowThresholdHoldBlocksByChannel;
    juce::Array<bool> signalDetectedByChannel;
    juce::Array<bool> acceptedEstimateByChannel;
    juce::Array<bool> potentialPolarityInversionByChannel;
    juce::Array<bool> trackedLagInitializedByChannel;
    core::AnalysisBuffer analysisBuffer;
    juce::AudioBuffer<float> linearAnalysis;
    std::vector<std::unique_ptr<juce::dsp::FFT>> fftPlans;
    juce::dsp::FFT* fft {nullptr};
    std::vector<float> correlationCurve;
    int preparedWindowSize {0};
    int preparedChannelCount {0};
    juce::HeapBlock<juce::dsp::Complex<float>> referenceTimeData, targetTimeData, referenceSpectrum, targetSpectrum,
        crossSpectrum, correlationSpectrum;
    std::vector<std::vector<float>> smoothedReferenceAutoPowerByChannel;
    std::vector<std::vector<float>> smoothedTargetAutoPowerByChannel;
    std::vector<std::vector<std::complex<float>>> smoothedCrossPowerByChannel;
    int lastReferenceChannel {-1};
};
} // namespace didi_compensator::dsp
