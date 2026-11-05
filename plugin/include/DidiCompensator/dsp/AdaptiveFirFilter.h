#pragma once

#include "DidiCompensator/processing/Options.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>
#include <array>

namespace didi_compensator::testing {
struct FirAccess;
}

namespace didi_compensator::dsp {

/**
 * Optional post-alignment FIR matcher for one measured channel at a time.
 *
 * This stage does not try to solve delay. It assumes the delay stage has
 * already lined the signals up closely enough, then learns a conservative FIR
 * correction that can reduce remaining tonal mismatch between the reference
 * path and the current focus path.
 */
class AdaptiveFirFilter
{
public:
    enum class Mode : int {
        off = 0,
        automatic = 1,
        hold = 2,
    };

    static constexpr int defaultTapCount = processing::adaptiveFirTapOptions.front();
    static constexpr int maximumTapCount = processing::adaptiveFirTapOptions.back();

    struct Calibration {
        std::array<float, maximumTapCount> learned {};
        std::array<float, maximumTapCount> applied {};
        double sampleRate {0.0};
        int reference {-1};
        int target {-1};
        int taps {defaultTapCount};
        bool valid {false};
    };

    [[nodiscard]] auto calibration() const noexcept -> Calibration;
    auto restoreCalibration(const Calibration& state) noexcept -> bool;
    [[nodiscard]] static auto isValidCalibration(const Calibration& state) noexcept -> bool;

    /**
     * Conditions that must stay stable before the filter is allowed to learn.
     */
    struct GateState {
        bool analysisPrimed {false};
        bool signalPresent {false};
        bool levelStable {false};
        bool lagLocked {false};
        bool confidenceStable {false};
        bool correlationStable {false};
        bool coherenceStable {false};
        bool reverbHeavy {false};
    };

    void prepare(double sampleRate, int maximumBlockSize);
    void reset();
    void suspend();
    void setTapCount(int requestedTapCount);
    void processBlock(juce::AudioBuffer<float>& buffer,
                      int referenceChannel,
                      int targetChannel,
                      bool enabled,
                      Mode mode,
                      float wetDry,
                      float aggression,
                      const GateState& gateState);

    [[nodiscard]] auto isActive() const noexcept -> bool;
    [[nodiscard]] auto isLearning() const noexcept -> bool;
    [[nodiscard]] auto isGateOpen() const noexcept -> bool;
    [[nodiscard]] auto getTapCount() const noexcept -> int;
    [[nodiscard]] auto getLearningProgress() const noexcept -> float;
    [[nodiscard]] auto getSettledProgress() const noexcept -> float;
    [[nodiscard]] auto getStrength() const noexcept -> float;
    [[nodiscard]] auto getMovement() const noexcept -> float;
    [[nodiscard]] auto getBeforeCorrelation() const noexcept -> float;
    [[nodiscard]] auto getAfterCorrelation() const noexcept -> float;

private:
    friend struct didi_compensator::testing::FirAccess;
    void ensureCapacity(int maximumBlockSize);
    void resetRuntimeState();
    void updateLearnedCoefficients(const float* referenceSamples,
                                   const std::vector<float>& extendedInput,
                                   int numSamples);
    void smoothAppliedCoefficients();
    void constrainCoefficientDeviation(std::vector<float>& coefficients) const;
    [[nodiscard]] auto calculateDeviationNorm(const std::vector<float>& coefficients) const noexcept -> float;
    [[nodiscard]] auto calculateCoefficientGapNorm() const noexcept -> float;
    [[nodiscard]] auto calculateCorrelation(const float* referenceSamples,
                                            const float* measuredSamples,
                                            int numSamples) const noexcept -> float;
    void copyHistoryFromBlock(const std::vector<float>& extendedInput, int numSamples);

    double sampleRate {44100.0};
    int maximumBlockSize {0};
    int activeTapCount {defaultTapCount};
    int lastReferenceChannel {-1};
    int lastTargetChannel {-1};
    int stableSamples {0};
    int requiredStableSamples {10};
    int currentBlockSamples {128};
    float currentAggression {processing::defaultAdaptiveFirIntensity};
    float currentMaxDeviationNorm {1.10f};
    float smoothedWetDry {0.0f};
    bool gateOpen {false};
    bool learning {false};
    float smoothedBeforeCorrelation {0.0f};
    float smoothedAfterCorrelation {0.0f};

    std::vector<float> inputHistory;
    std::vector<float> dryInput;
    std::vector<float> filteredOutput;
    std::vector<float> extendedInput;
    std::vector<float> learnedCoefficients;
    std::vector<float> appliedCoefficients;
};
static_assert(static_cast<int>(AdaptiveFirFilter::Mode::hold) == processing::maximumAdaptiveFirModeIndex,
              "AdaptiveFirFilter::Mode must follow processing::adaptiveFirModeNames");

} // namespace didi_compensator::dsp
