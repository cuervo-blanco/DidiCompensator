#pragma once

#include "DidiCompensator/processing/Options.h"
#include "LagTracking.h"
#include "correlator/AnalysisHistory.h"
#include "correlator/Common.h"
#include "correlator/GccPhatCorrelation.h"
#include "correlator/PathState.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <vector>

namespace didi_compensator::testing {
struct CorrelatorAccess;
}

namespace didi_compensator::dsp::correlator {
struct TrackingStep;
}

namespace didi_compensator::dsp {

/**
 * GCC-PHAT based lag tracker for the active input paths.
 *
 * CrossCorrelator owns the configuration, one PathState per prepared path,
 * the analysis schedule and publication. Per estimate it runs its internal
 * components in order: AnalysisHistory (rolling windows and levels),
 * GccPhatCorrelation (coherence-weighted spectra and the correlation curve),
 * the lag tracker's track-aware peak selection (followTrack), waveform
 * matching (integer snap or two-tap refinement), the tonal fallback, then the
 * lag tracker's stabilization (holds, jump confirmation). Delay planning and
 * audio delay application live elsewhere.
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
    using LagEstimate = correlator::LagEstimate;
    using PathState = correlator::PathState;

    // Nominal estimate cadence (samples at correlator::referenceSampleRate,
    // 2.67 ms): a single measured pair is estimated once per step; several
    // measured pairs share it, down to the minimum quantum in the .cpp.
    static constexpr double analysisCadenceSamples = 128.0;
    // Used before initialize() and whenever it receives a non-positive rate.
    static constexpr double fallbackSampleRate = 44100.0;

    // One pair through the GCC stage: level gate, correlation, track-aware
    // peak selection, waveform snap/refinement and the tonal fallback.
    [[nodiscard]] auto estimateLagGccPhat(int referenceChannel, int targetChannel) -> LagEstimate;
    // The lag tracker's stabilization of targetChannel against its committed track.
    [[nodiscard]] auto stabilizeLagEstimate(int targetChannel, const LagEstimate& rawEstimate) -> LagEstimate;
    [[nodiscard]] auto trackingStep() const noexcept -> correlator::TrackingStep;
    [[nodiscard]] auto clampReferenceChannel() const -> int;
    [[nodiscard]] auto getCurrentAnalysisThreshold() const -> float;
    [[nodiscard]] auto getCurrentMinimumConfidence() const -> float;
    void resetTrackingState();

    float defaultAnalysisThresholdDb {processing::defaultAnalysisThresholdDb};
    float defaultMinimumConfidence {processing::defaultMinimumConfidence};
    int defaultReferenceChannel {processing::defaultReferenceChannel};
    TrackingResponse trackingResponse {defaultTrackingResponse};

    int blockSize {0};
    int analysisWindowSize {0};
    int inputChannelCount {0};
    int maxDelayInSamples {0};
    double sampleRate {fallbackSampleRate};
    int preparedWindowSize {0};
    int preparedChannelCount {0};

    // Sized to the prepared channel count; loops stop at inputChannelCount.
    std::vector<PathState> pathStates;
    int nextAnalysisChannel {0};
    int estimatesLastAnalysis {0};
    int samplesSinceAnalysis {0};
    // Elapsed time since this pair's last estimate; one nominal cadence step
    // until analyze() measures one.
    double analysisStepSeconds {analysisCadenceSamples / correlator::referenceSampleRate};
    int lastReferenceChannel {-1};

    correlator::AnalysisHistory history;
    correlator::GccPhatCorrelation correlation;
};
} // namespace didi_compensator::dsp
