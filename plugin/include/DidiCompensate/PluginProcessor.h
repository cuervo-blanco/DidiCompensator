#pragma once

#include "DidiCompensate/AppearanceMode.h"
#include "core/DelayHistory.h"
#include "core/RingBuffer.h"
#include "dsp/AdaptiveFirFilter.h"
#include "dsp/CrossCorrelator.h"
#include "dsp/PhaseAssist.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>

namespace didi_compensate {

/**
 * Host-facing processor that owns the alignment pipeline.
 *
 * The processor wires together lag estimation, delay application, optional
 * phase correction, optional adaptive FIR matching, state persistence, and the
 * published telemetry used by the editor.
 */
class AudioPluginAudioProcessor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    static constexpr int maximumSupportedChannelCount = 8;

    /**
     * Per-channel values published to the editor.
     *
     * These atomics are a read-only snapshot from the editor's point of view.
     * They are updated by the processor after each block.
     */
    struct ChannelUiState {
        std::atomic<float> trackedLagSamples {0.0f};
        std::atomic<float> confidence {0.0f};
        std::atomic<float> inputRms {0.0f};
        std::atomic<float> outputRms {0.0f};
        std::atomic<float> targetDelaySamples {0.0f};
        std::atomic<float> appliedDelaySamples {0.0f};
        std::atomic<float> postCorrelation {0.0f};
        std::atomic<float> coherence {0.0f};
        std::atomic<float> polarityCorrelation {0.0f};
        std::atomic<bool> signalPresent {false};
        std::atomic<bool> analysisEnabled {false};
        std::atomic<bool> estimateAccepted {false};
        std::atomic<bool> postCorrelationAvailable {false};
        std::atomic<bool> inputClipped {false};
        std::atomic<bool> outputClipped {false};
        std::atomic<bool> polarityInvertEnabled {false};
        std::atomic<bool> channelAlignmentEnabled {true};
        std::atomic<bool> potentialPolarityInversion {false};
        std::atomic<bool> phaseAssistActive {false};
    };

    /**
     * Block-to-block telemetry snapshot for the dashboard.
     *
     * This keeps the editor decoupled from the DSP objects. The editor only
     * consumes this structure and applies visual smoothing for presentation.
     */
    struct UiState {
        std::array<ChannelUiState, maximumSupportedChannelCount> channels;
        std::atomic<float> sampleRateHz {44100.0f};
        std::atomic<float> analysisThreshold {-34.0f};
        std::atomic<float> minimumConfidence {0.10f};
        std::atomic<float> alignmentErrorSamples {0.0f};
        std::atomic<float> maximumAppliedDelaySamples {0.0f};
        std::atomic<float> postCorrelation {0.0f};
        std::atomic<int> inputChannelCount {0};
        std::atomic<int> referenceChannel {0};
        std::atomic<int> analysisWindowSamples {0};
        std::atomic<int> maxDelaySamples {0};
        std::atomic<bool> compensationEnabled {true};
        std::atomic<int> phaseAssistModeIndex {0};
        std::atomic<bool> phaseAssistActive {false};
        std::atomic<int> phaseAssistActiveCount {0};
        std::atomic<float> phaseAssistAverageStrength {0.0f};
        std::atomic<float> phaseAssistAverageImprovement {0.0f};
        std::atomic<float> phaseAssistAverageBeforeCorrelation {0.0f};
        std::atomic<float> phaseAssistAverageAfterCorrelation {0.0f};
        std::atomic<bool> adaptiveFirEnabled {false};
        std::atomic<int> adaptiveFirModeIndex {0};
        std::atomic<float> adaptiveFirMix {0.35f};
        std::atomic<bool> adaptiveFirLearning {false};
        std::atomic<bool> adaptiveFirGateOpen {false};
        std::atomic<bool> adaptiveFirActive {false};
        std::atomic<float> adaptiveFirLearningProgress {0.0f};
        std::atomic<float> adaptiveFirSettledProgress {0.0f};
        std::atomic<float> adaptiveFirBeforeCorrelation {0.0f};
        std::atomic<float> adaptiveFirAfterCorrelation {0.0f};
        std::atomic<bool> analysisPrimed {false};
        std::atomic<bool> postCorrelationAvailable {false};
    };

    AudioPluginAudioProcessor();
    ~AudioPluginAudioProcessor() override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool hasEditor() const override;
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept;
    const UiState& getUiState() const noexcept;
    [[nodiscard]] static juce::String getDefaultChannelName(int channel);
    [[nodiscard]] juce::String getChannelDisplayName(int channel) const;
    [[nodiscard]] AppearanceMode getAppearanceMode() const noexcept;
    void setAppearanceMode(AppearanceMode mode) noexcept;
    void setChannelDisplayName(int channel, const juce::String& name);
    [[nodiscard]] bool isChannelAlignmentEnabled(int channel) const noexcept;
    void setChannelAlignmentEnabled(int channel, bool enabled) noexcept;
    void getPersistentChannelState(std::array<juce::String, maximumSupportedChannelCount>& channelNamesOut,
                                   std::array<bool, maximumSupportedChannelCount>& channelAlignmentEnabledOut) const;
    void applyPersistentChannelState(
        const std::array<juce::String, maximumSupportedChannelCount>& channelNamesIn,
        const std::array<bool, maximumSupportedChannelCount>& channelAlignmentEnabledIn) noexcept;
    void resetToDefaultState();

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    [[nodiscard]] float calculateZeroLagCorrelation(const juce::AudioBuffer<float>& buffer,
                                                    int firstChannel,
                                                    int secondChannel,
                                                    bool* valid = nullptr) const noexcept;
    [[nodiscard]] float
        stepAppliedDelayTowardTarget(float currentDelay, float targetDelay, int blockLength) const noexcept;
    void configureAnalysisPipeline(double sampleRate, int samplesPerBlock, int channelCount, bool forceRebuild);
    [[nodiscard]] int getSelectedAnalysisWindowSamples() const noexcept;
    [[nodiscard]] int getSelectedReferenceChannel() const noexcept;
    [[nodiscard]] int getSelectedFocusChannel(int referenceChannel) const noexcept;
    [[nodiscard]] bool isChannelPolarityInverted(int channel) const noexcept;
    [[nodiscard]] float getChannelPostGainLinear(int channel) const noexcept;
    [[nodiscard]] bool isChannelAvailableForAlignment(int channel) const noexcept;
    void publishUiState(bool compensationEnabled) noexcept;
    void resetUiState() noexcept;
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    juce::AudioProcessorValueTreeState parameterState;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    core::DelayHistory delayHistory;
    core::RingBuffer delayLine;
    dsp::CrossCorrelator delayEstimator;
    std::array<dsp::PhaseAssist, maximumSupportedChannelCount> phaseAssistStages;
    dsp::AdaptiveFirFilter adaptiveFirFilter;
    UiState uiState;

    int expectedBlockSize {512};
    int analysisWindowSize {4096};
    int maxDelaySamples {2048};
    int interpolationSamples {96};
    int inputChannelCount {0};
    std::atomic<bool> analysisPipelineDirty {true};
    std::atomic<bool> trackingRefreshRequested {false};
    std::array<int, maximumSupportedChannelCount> inputClipHoldBlocks {};
    std::array<int, maximumSupportedChannelCount> outputClipHoldBlocks {};
    std::array<std::atomic<bool>, maximumSupportedChannelCount> channelAlignmentEnabledStates {};
    std::array<juce::String, maximumSupportedChannelCount> channelDisplayNames;
    std::atomic<int> appearanceModeState {static_cast<int>(AppearanceMode::dark)};

    std::atomic<float>* compensationEnabledParameter {nullptr};
    std::atomic<float>* referenceChannelParameter {nullptr};
    std::atomic<float>* analysisThresholdParameter {nullptr};
    std::atomic<float>* minimumConfidenceParameter {nullptr};
    std::atomic<float>* analysisWindowParameter {nullptr};
    std::atomic<float>* framesPerSecondParameter {nullptr};
    std::array<std::atomic<float>*, maximumSupportedChannelCount> invertChannelPolarityParameters {};
    std::array<std::atomic<float>*, maximumSupportedChannelCount> channelPostGainParameters {};
    std::atomic<float>* phaseAssistModeParameter {nullptr};
    std::atomic<float>* adaptiveFirEnabledParameter {nullptr};
    std::atomic<float>* adaptiveFirModeParameter {nullptr};
    std::atomic<float>* adaptiveFirTapCountParameter {nullptr};
    std::atomic<float>* adaptiveFirMixParameter {nullptr};
    std::atomic<float>* adaptiveFirIntensityParameter {nullptr};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessor)
};

} // namespace didi_compensate
