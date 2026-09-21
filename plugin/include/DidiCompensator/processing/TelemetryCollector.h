#pragma once
#include "Settings.h"
#include "Telemetry.h"
#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/dsp/CrossCorrelator.h"
#include "DidiCompensator/dsp/PhaseAssist.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
namespace didi_compensator::processing {
// Audio-thread owned. Publication to other threads belongs to the host adapter.
class TelemetryCollector
{
public:
    void reset() noexcept
    {
        uiState = {};
        inputClipHoldBlocks.fill(0);
        outputClipHoldBlocks.fill(0);
    }
    void setContext(uint64_t generation, uint64_t samples) noexcept
    {
        uiState.settingsGeneration = generation;
        uiState.processedSamples = samples;
    }
    auto snapshot() const noexcept -> const UiState&
    {
        return uiState;
    }
    static auto correlation(const juce::AudioBuffer<float>& buffer,
                            int firstChannel,
                            int secondChannel,
                            bool* valid = nullptr) noexcept -> float;
    void captureInput(const juce::AudioBuffer<float>& buffer, int inputChannelCount, double runtimeSampleRate) noexcept;
    void captureOutput(const juce::AudioBuffer<float>& buffer,
                       int inputChannelCount,
                       double runtimeSampleRate,
                       int referenceChannel,
                       const Settings& blockSettings,
                       const dsp::CrossCorrelator& delayEstimator) noexcept;
    void finish(const Settings&,
                double sampleRate,
                int inputChannelCount,
                int analysisWindowSize,
                int maxDelaySamples,
                int referenceChannel,
                const core::DelayHistory&,
                const dsp::CrossCorrelator&,
                const std::array<dsp::PhaseAssist, maximumSupportedChannelCount>&,
                const dsp::AdaptiveFirFilter&) noexcept;

private:
    UiState uiState;
    std::array<int, maximumSupportedChannelCount> inputClipHoldBlocks {}, outputClipHoldBlocks {};
};
} // namespace didi_compensator::processing
