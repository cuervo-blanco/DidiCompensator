#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace didi_compensate::dsp {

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

    static constexpr int defaultTapCount = 24;
    static constexpr int maximumTapCount = 192;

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
    void setTapCount(int requestedTapCount);
    void processBlock(juce::AudioBuffer<float>& buffer,
                      int referenceChannel,
                      int targetChannel,
                      bool enabled,
                      Mode mode,
                      float wetDry,
                      float aggression,
                      const GateState& gateState);

    [[nodiscard]] bool isActive() const noexcept;
    [[nodiscard]] bool isLearning() const noexcept;
    [[nodiscard]] bool isGateOpen() const noexcept;
    [[nodiscard]] int getTapCount() const noexcept;
    [[nodiscard]] float getLearningProgress() const noexcept;
    [[nodiscard]] float getSettledProgress() const noexcept;
    [[nodiscard]] float getStrength() const noexcept;
    [[nodiscard]] float getMovement() const noexcept;
    [[nodiscard]] float getBeforeCorrelation() const noexcept;
    [[nodiscard]] float getAfterCorrelation() const noexcept;

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    void ensureCapacity(int maximumBlockSize);
    void resetRuntimeState();
    void updateLearnedCoefficients(const float* referenceSamples,
                                   const std::vector<float>& extendedInput,
                                   int numSamples);
    void smoothAppliedCoefficients();
    void constrainCoefficientDeviation(std::vector<float>& coefficients) const;
    [[nodiscard]] float calculateDeviationNorm(const std::vector<float>& coefficients) const noexcept;
    [[nodiscard]] float calculateCoefficientGapNorm() const noexcept;
    [[nodiscard]] float calculateCorrelation(const float* referenceSamples,
                                             const float* measuredSamples,
                                             int numSamples) const noexcept;
    void copyHistoryFromBlock(const std::vector<float>& extendedInput, int numSamples);

    double sampleRate {44100.0};
    int maximumBlockSize {0};
    int activeTapCount {defaultTapCount};
    int lastReferenceChannel {-1};
    int lastTargetChannel {-1};
    int stableBlockCount {0};
    int currentRequiredStableBlocks {10};
    float currentAggression {0.35f};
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

} // namespace didi_compensate::dsp
