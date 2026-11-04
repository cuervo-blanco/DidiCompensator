#pragma once
#include "Settings.h"
#include "OutputStage.h"
#include "LookaheadBuffer.h"
#include "TelemetryCollector.h"
#include "DidiCompensator/core/RingBuffer.h"
namespace didi_compensator::testing {
struct EngineAccess;
}
namespace didi_compensator::processing {
struct CalibrationTransfer {
    uint64_t generation {0};
    dsp::AdaptiveFirFilter::Calibration calibration;
};
// Single processing-thread owner. prepare/release require processing to be stopped.
// process accepts borrowed audio only for the call; settings and calibration are copied.
// No host, editor, persistence, activation, or cross-thread publication dependencies.
class AlignmentEngine
{
public:
    void prepare(double sampleRate, int maximumBlockSize, int channels, const Settings& settings = {});
    void process(juce::AudioBuffer<float>&, const Settings&, const CalibrationTransfer& = {});
    void releaseResources();
    auto telemetry() const noexcept -> const UiState&
    {
        return telemetryCollector.snapshot();
    }
    auto calibration() const noexcept -> CalibrationTransfer
    {
        const auto live = adaptiveFirFilter.calibration();
        return {appliedCalibration.generation, live.valid ? live : retainedCalibration};
    }

private:
    friend struct didi_compensator::testing::EngineAccess;
    void applySettings(const Settings&) noexcept;
    void processAudioBlock(juce::AudioBuffer<float>&);
    void configureAnalysisPipeline(double, int, int, bool);
    void updateTelemetry() noexcept;
    auto getSelectedAnalysisWindowSamples() const noexcept -> int;
    auto getSelectedReferenceChannel() const noexcept -> int;
    auto getSelectedFocusChannel(int) const noexcept -> int;
    auto isChannelAvailableForAlignment(int) const noexcept -> bool;
    auto stepAppliedDelayTowardTarget(float, float, int) const noexcept -> float;
    core::DelayHistory delayHistory;
    core::RingBuffer delayLine;
    dsp::CrossCorrelator delayEstimator;
    std::array<dsp::PhaseAssist, maximumSupportedChannelCount> phaseAssistStages;
    dsp::AdaptiveFirFilter adaptiveFirFilter;
    OutputStage outputStage;
    LookaheadBuffer lookahead;
    TelemetryCollector telemetryCollector;
    Settings blockSettings;
    CalibrationTransfer appliedCalibration, blockCalibrationRequest;
    dsp::AdaptiveFirFilter::Calibration retainedCalibration;
    uint64_t processedSamples {0};
    double runtimeSampleRate {44100};
    int expectedBlockSize {512}, analysisWindowSize {analysisWindowOptions.back()},
        maxDelaySamples {analysisWindowOptions.back() / 2}, interpolationSamples {96}, inputChannelCount {0};
    bool prepared {false}, analysisPipelineDirty {true}, trackingRefreshRequested {false}, resetRequested {false};
};
} // namespace didi_compensator::processing
