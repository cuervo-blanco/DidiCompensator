#pragma once

#include "DidiCompensator/AppearanceMode.h"
#include "DidiCompensator/JsonSerializer.h"
#include "processing/AlignmentEngine.h"
#include "core/AtomicSnapshot.h"
#include "processing/Telemetry.h"
#include "processing/Options.h"
#include "processing/Settings.h"
#include "dsp/AdaptiveFirFilter.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <mutex>

namespace didi_compensator::testing {
struct ProcessorAccess;
}

namespace didi_compensator {

/**
 * Host-facing processor that owns the alignment pipeline.
 *
 * Owns host parameters and session persistence, passes coherent settings to
 * AlignmentEngine, and publishes completed telemetry. Live DSP is engine-owned.
 */
class AudioPluginAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    static constexpr int maximumSupportedChannelCount = processing::maximumSupportedChannelCount;

    /**
     * Per-channel values published to the editor.
     *
     * Returned by value from a coherent, bounded audio-thread publication.
     */
    using ChannelUiState = processing::ChannelUiState;
    using UiState = processing::UiState;

    AudioPluginAudioProcessor();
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
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    auto hasEditor() const -> bool override;
    auto createEditor() -> juce::AudioProcessorEditor* override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    auto getValueTreeState() noexcept -> juce::AudioProcessorValueTreeState&;
    auto getUiState() const -> UiState;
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

private:
    friend struct didi_compensator::testing::ProcessorAccess;
    void captureSettings() noexcept;
    void publishRuntime() noexcept;
    [[nodiscard]] auto captureSession() const -> JsonSerializer::SessionState;
    void applySession(const JsonSerializer::SessionState& session);
    void timerCallback() override;
    std::atomic<int> latencyToReport {0};
    juce::AudioProcessorValueTreeState parameterState;
    static auto createParameterLayout() -> juce::AudioProcessorValueTreeState::ParameterLayout;

    processing::AlignmentEngine engine;
    using CalibrationTransfer = processing::CalibrationTransfer;
    core::AtomicSnapshot<CalibrationTransfer> calibrationRequests, calibrationResults;
    CalibrationTransfer requestedCalibration, cachedCalibration, blockCalibrationRequest;
    core::AtomicSnapshot<UiState> publishedTelemetry;
    mutable std::mutex telemetryReaderMutex;
    mutable UiState lastReadTelemetry;

    // Host state and editor metadata only. The audio callback never takes this lock.
    mutable std::recursive_mutex sessionMutex;
    std::atomic<uint64_t> sessionSequence {0}, resetGeneration {0};
    int sessionTransactionDepth {0};
    processing::Settings blockSettings;
    std::array<std::atomic<bool>, maximumSupportedChannelCount> channelAlignmentEnabledStates {};
    std::array<juce::String, maximumSupportedChannelCount> channelDisplayNames;
    std::atomic<int> appearanceModeState {static_cast<int>(AppearanceMode::dark)};

    std::atomic<float>* compensationEnabledParameter {nullptr};
    std::atomic<float>* referenceChannelParameter {nullptr};
    std::atomic<float>* analysisThresholdParameter {nullptr};
    std::atomic<float>* minimumConfidenceParameter {nullptr};
    std::atomic<float>* analysisWindowParameter {nullptr};
    std::atomic<float>* lookaheadParameter {nullptr};
    std::atomic<float>* trackingResponseParameter {nullptr};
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

} // namespace didi_compensator
