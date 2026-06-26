#pragma once

#include "DidiCompensate/AppearanceMode.h"
#include "DidiCompensate/licensing/LicenseService.h"
#include "core/DelayHistory.h"
#include "core/RingBuffer.h"
#include "dsp/AdaptiveFirFilter.h"
#include "dsp/CrossCorrelator.h"
#include "dsp/PhaseAssist.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <memory>
#include <mutex>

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
        std::atomic<bool> licenseEnforcementEnabled {false};
        std::atomic<bool> licenseAllowsProcessing {true};
        std::atomic<int> licenseState {static_cast<int>(licensing::LicenseState::unavailable)};
    };

    AudioPluginAudioProcessor();
    explicit AudioPluginAudioProcessor(std::unique_ptr<licensing::LicenseService> injectedLicenseService);
    ~AudioPluginAudioProcessor() override;

    auto getName() const -> const juce::String override;
    auto acceptsMidi() const -> bool override;
    auto producesMidi() const -> bool override;
    auto isMidiEffect() const -> bool override;
    auto getTailLengthSeconds() const -> double override;

    auto getNumPrograms() -> int override;
    auto getCurrentProgram() -> int override;
    void setCurrentProgram(int index) override;
    auto getProgramName(int index) -> const juce::String override;
    void changeProgramName(int index, const juce::String& newName) override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    auto isBusesLayoutSupported(const BusesLayout& layouts) const -> bool override;

    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    auto hasEditor() const -> bool override;
    auto createEditor() -> juce::AudioProcessorEditor* override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    auto getValueTreeState() noexcept -> juce::AudioProcessorValueTreeState&;
    auto getUiState() const noexcept -> const UiState&;
    [[nodiscard]] auto getLicenseSnapshot() const -> licensing::LicenseSnapshot;
    [[nodiscard]] auto isLicenseProcessingAllowed() const noexcept -> bool;
    [[nodiscard]] auto isLicenseEnforced() const noexcept -> bool;
    auto refreshLicenseState() -> licensing::LicenseOperationResult;
    auto activateLicenseOnline(const juce::String& licenseKey) -> licensing::LicenseOperationResult;
    auto deactivateLicense() -> licensing::LicenseOperationResult;
    auto generateOfflineActivationRequest(const juce::String& licenseKey, const juce::File& outputFile)
        -> licensing::LicenseOperationResult;
    auto applyOfflineActivationResponse(const juce::File& responseFile) -> licensing::LicenseOperationResult;
    [[nodiscard]] static auto getDefaultChannelName(int channel) -> juce::String;
    [[nodiscard]] auto getChannelDisplayName(int channel) const -> juce::String;
    [[nodiscard]] auto getAppearanceMode() const noexcept -> AppearanceMode;
    void setAppearanceMode(AppearanceMode mode) noexcept;
    void setChannelDisplayName(int channel, const juce::String& name);
    [[nodiscard]] auto isChannelAlignmentEnabled(int channel) const noexcept -> bool;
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
    [[nodiscard]] auto calculateZeroLagCorrelation(const juce::AudioBuffer<float>& buffer,
                                                   int firstChannel,
                                                   int secondChannel,
                                                   bool* valid = nullptr) const noexcept -> float;
    [[nodiscard]] auto
        stepAppliedDelayTowardTarget(float currentDelay, float targetDelay, int blockLength) const noexcept -> float;
    void configureAnalysisPipeline(double sampleRate, int samplesPerBlock, int channelCount, bool forceRebuild);
    [[nodiscard]] auto getSelectedAnalysisWindowSamples() const noexcept -> int;
    [[nodiscard]] auto getSelectedReferenceChannel() const noexcept -> int;
    [[nodiscard]] auto getSelectedFocusChannel(int referenceChannel) const noexcept -> int;
    [[nodiscard]] auto isChannelPolarityInverted(int channel) const noexcept -> bool;
    [[nodiscard]] auto getChannelPostGainLinear(int channel) const noexcept -> float;
    [[nodiscard]] auto isChannelAvailableForAlignment(int channel) const noexcept -> bool;
    void initializeLicensing();
    void storeLicenseSnapshot(const licensing::LicenseSnapshot& snapshot);
    void publishUiState(bool compensationEnabled) noexcept;
    void resetUiState() noexcept;
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    juce::AudioProcessorValueTreeState parameterState;
    static auto createParameterLayout() -> juce::AudioProcessorValueTreeState::ParameterLayout;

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
    std::unique_ptr<licensing::LicenseService> licenseService;
    mutable std::mutex licenseSnapshotMutex;
    licensing::LicenseSnapshot licenseSnapshot;
    std::atomic<bool> licenseProcessingAllowed {true};
    std::atomic<bool> licenseEnforcementActive {false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPluginAudioProcessor)
};

} // namespace didi_compensate
