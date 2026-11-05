#pragma once

#include "DidiCompensator/processing/Options.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <vector>

namespace didi_compensator::testing {
struct PhaseAssistAccess;
}

namespace didi_compensator::dsp {

/**
 * Conservative post-delay phase correction based on all-pass sections.
 *
 * PhaseAssist only runs after coarse delay alignment. It searches for a small
 * all-pass correction that improves zero-lag correlation, and leaves the
 * channel effectively untouched when it cannot prove a better configuration.
 */
class PhaseAssist
{
public:
    enum class Mode : int {
        off = 0,
        broad = 1,
        cascade = 2,
    };

    void prepare(double sampleRate, int maximumBlockSize, double searchOffsetSeconds = 0.0);
    void reset();
    void processBlock(juce::AudioBuffer<float>& buffer,
                      int referenceChannel,
                      int measuredChannel,
                      Mode mode,
                      bool allowUpdate);
    [[nodiscard]] auto isActive() const noexcept -> bool;
    [[nodiscard]] auto getStrength() const noexcept -> float;
    [[nodiscard]] auto getImprovement() const noexcept -> float;
    [[nodiscard]] auto getBeforeCorrelation() const noexcept -> float;
    [[nodiscard]] auto getAfterCorrelation() const noexcept -> float;

private:
    friend struct didi_compensator::testing::PhaseAssistAccess;
    struct AllPassSection {
        void reset() noexcept;
        void setPhaseLag(float phaseLagRadians, float centerFrequencyHz, double sampleRateHz) noexcept;
        [[nodiscard]] auto processSample(float input) noexcept -> float;

        float coefficient {1.0f};
        float previousInput {0.0f};
        float previousOutput {0.0f};
        bool active {false};
    };

    struct SearchResult {
        std::array<float, 2> phaseLagsRad {0.0f, 0.0f};
        float score {-1.0f};
        float improvement {0.0f};
        bool valid {false};
    };

    void advanceSearch(Mode mode, int candidateBudget);
    [[nodiscard]] auto evaluateCandidate(const float* referenceSamples,
                                         const float* measuredSamples,
                                         int numSamples,
                                         const std::array<float, 2>& phaseLagsRad,
                                         Mode mode) const -> float;
    [[nodiscard]] auto calculateCorrelation(const float* referenceSamples,
                                            const float* measuredSamples,
                                            int numSamples) const noexcept -> float;
    void updateTargetsFromSearch(const SearchResult& searchResult, Mode mode, bool allowUpdate) noexcept;

    double sampleRateHz {44100.0};
    int historyLimitSamples {512};
    double searchClockSeconds {0.0}, searchOffsetSeconds {0.0};
    int lastReference {-1};
    Mode lastMode {Mode::off};
    SearchResult cachedSearch;
    SearchResult pendingSearch;
    int nextCandidate {0}, searchSampleCount {0}, candidateEvaluationsLastBlock {0};
    float searchBaseScore {-1.0f};
    std::vector<float> searchReferenceSamples, searchMeasuredSamples;
    float timeSmoothing {0.14f};
    float timeIdleDecay {0.85f};

    std::array<AllPassSection, 2> sections;
    std::vector<float> recentReferenceSamples;
    std::vector<float> recentMeasuredSamples;
    std::array<float, 2> smoothedTargetPhaseLagRad {0.0f, 0.0f};
    std::array<bool, 2> targetSectionActive {false, false};
    float smoothedImprovement {0.0f};
    float smoothedBeforeCorrelation {0.0f};
    float smoothedAfterCorrelation {0.0f};
};
static_assert(static_cast<int>(PhaseAssist::Mode::cascade) == processing::maximumPhaseAssistModeIndex,
              "PhaseAssist::Mode must follow processing::phaseAssistModeNames");

} // namespace didi_compensator::dsp
