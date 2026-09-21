#pragma once

#include <array>
#include <cstdint>

namespace didi_compensator::processing {
inline constexpr int maximumChannelCount = 8;
inline constexpr int maximumSupportedChannelCount = maximumChannelCount;
struct ChannelUiState {
    float trackedLagSamples {0.0f};
    float confidence {0.0f};
    float inputRms {0.0f};
    float outputRms {0.0f};
    float targetDelaySamples {0.0f};
    float appliedDelaySamples {0.0f};
    float postCorrelation {0.0f};
    float coherence {0.0f};
    float polarityCorrelation {0.0f};
    bool signalPresent {false};
    bool analysisEnabled {false};
    bool estimateAccepted {false};
    bool estimateHeld {false};
    bool postCorrelationAvailable {false};
    bool inputClipped {false};
    bool outputClipped {false};
    bool polarityInvertEnabled {false};
    bool channelAlignmentEnabled {true};
    bool potentialPolarityInversion {false};
    bool phaseAssistActive {false};
};

struct UiState {
    uint64_t settingsGeneration {0};
    uint64_t processedSamples {0};
    std::array<ChannelUiState, maximumSupportedChannelCount> channels;
    float sampleRateHz {44100.0f};
    float analysisThreshold {-34.0f};
    float minimumConfidence {0.10f};
    float alignmentErrorSamples {0.0f};
    float maximumAppliedDelaySamples {0.0f};
    float postCorrelation {0.0f};
    int inputChannelCount {0};
    int referenceChannel {0};
    int analysisWindowSamples {0};
    int maxDelaySamples {0};
    int lookaheadSamples {0};
    bool compensationEnabled {true};
    int phaseAssistModeIndex {0};
    bool phaseAssistActive {false};
    int phaseAssistActiveCount {0};
    float phaseAssistAverageStrength {0.0f};
    float phaseAssistAverageImprovement {0.0f};
    float phaseAssistAverageBeforeCorrelation {0.0f};
    float phaseAssistAverageAfterCorrelation {0.0f};
    bool adaptiveFirEnabled {false};
    int adaptiveFirModeIndex {0};
    float adaptiveFirMix {0.35f};
    bool adaptiveFirLearning {false};
    bool adaptiveFirGateOpen {false};
    bool adaptiveFirActive {false};
    float adaptiveFirLearningProgress {0.0f};
    float adaptiveFirSettledProgress {0.0f};
    float adaptiveFirBeforeCorrelation {0.0f};
    float adaptiveFirAfterCorrelation {0.0f};
    bool analysisPrimed {false};
    bool postCorrelationAvailable {false};
};

} // namespace didi_compensator::processing
