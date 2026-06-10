#pragma once

#include "DidiCompensate/core/AnalysisBuffer.h"
#include "DidiCompensate/core/DelayHistory.h"
#include "DidiCompensate/core/Utils.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <complex>
#include <vector>

namespace didi_compensate::dsp {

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
    void setDelayHistory(core::DelayHistory* history, int maxDelayInSamples);
    void setAnalysisSize(int blockSize, int windowSize, int channelCount);
    void setParameters(const std::atomic<float>* referenceChannelParameter,
                       const std::atomic<float>* analysisThresholdParameter,
                       const std::atomic<float>* minimumConfidenceParameter);
    void clear();

    void enableAnalysisForChannel(int channel);
    void disableAnalysisForChannel(int channel);
    void pushBuffer(juce::AudioBuffer<float>* buffer);
    void updateDelayHistory();
    void invalidateTracking();
    juce::Array<bool>* getActiveChannelsForAnalysis();
    [[nodiscard]] float estimateLagForChannel(int referenceChannel, int targetChannel, float* confidence = nullptr);
    [[nodiscard]] ChannelAnalysisState getChannelAnalysisState(int channel) const;
    [[nodiscard]] bool isAnalysisPrimed() const noexcept;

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

    [[nodiscard]] LagEstimate estimateLagGccPhat(int referenceChannel, int targetChannel);
    [[nodiscard]] LagEstimate estimateLagFromDominantPhase() const;
    [[nodiscard]] int clampReferenceChannel() const;
    [[nodiscard]] float getCurrentAnalysisThreshold() const;
    [[nodiscard]] float getCurrentMinimumConfidence() const;
    [[nodiscard]] float calculateRms(const float* samples, int numSamples) const;
    [[nodiscard]] float sampleFromLinearBuffer(const float* samples, int numSamples, double sampleIndex) const;
    [[nodiscard]] float calculateAlignedCorrelation(const float* referenceSamples,
                                                    const float* targetSamples,
                                                    int numSamples,
                                                    float lagSamples) const;
    [[nodiscard]] float estimateSubSampleOffset(const std::vector<float>& correlationCurve, int peakIndex) const;
    [[nodiscard]] LagEstimate stabilizeLagEstimate(int targetChannel, const LagEstimate& rawEstimate);
    void clearPendingLagState(int channel);
    void resetCoherenceState();
    void resetTrackingState();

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
    juce::dsp::FFT fft {1};
    juce::HeapBlock<juce::dsp::Complex<float>> referenceTimeData, targetTimeData, referenceSpectrum, targetSpectrum,
        crossSpectrum, correlationSpectrum;
    std::vector<std::vector<float>> smoothedReferenceAutoPowerByChannel;
    std::vector<std::vector<float>> smoothedTargetAutoPowerByChannel;
    std::vector<std::vector<std::complex<float>>> smoothedCrossPowerByChannel;
    int lastReferenceChannel {-1};
};
} // namespace didi_compensate::dsp
