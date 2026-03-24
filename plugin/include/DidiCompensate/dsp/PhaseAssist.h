#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <vector>

namespace didi_compensate::dsp {

class PhaseAssist
{
public:
    enum class Mode : int {
        off = 0,
        broad = 1,
        cascade = 2,
    };

    void prepare(double sampleRate, int maximumBlockSize);
    void reset();
    void processBlock(juce::AudioBuffer<float>& buffer,
                      int referenceChannel,
                      int measuredChannel,
                      Mode mode,
                      bool allowUpdate);
    [[nodiscard]] bool isActive() const noexcept;

private:
    struct AllPassSection {
        void reset() noexcept;
        void setPhaseLag(float phaseLagRadians, float centerFrequencyHz, double sampleRateHz) noexcept;
        [[nodiscard]] float processSample(float input) noexcept;

        float coefficient {1.0f};
        float previousInput {0.0f};
        float previousOutput {0.0f};
        bool active {false};
    };

    struct ChannelState {
        std::array<AllPassSection, 2> sections;
    };

    struct SearchResult {
        int targetChannel {-1};
        std::array<float, 2> phaseLagsRad {0.0f, 0.0f};
        float score {-1.0f};
        bool valid {false};
    };

    [[nodiscard]] SearchResult findBestConfiguration(const float* referenceSamples,
                                                     const float* measuredSamples,
                                                     int numSamples,
                                                     int referenceChannel,
                                                     int measuredChannel,
                                                     Mode mode) const;
    [[nodiscard]] float evaluateCandidate(const float* referenceSamples,
                                          const float* measuredSamples,
                                          int numSamples,
                                          int targetChannel,
                                          const std::array<float, 2>& phaseLagsRad,
                                          Mode mode) const;
    [[nodiscard]] float calculateCorrelation(const float* referenceSamples,
                                             const float* measuredSamples,
                                             int numSamples) const noexcept;
    void updateTargetsFromSearch(const SearchResult& searchResult, Mode mode, bool allowUpdate) noexcept;

    double sampleRateHz {44100.0};
    int historyLimitSamples {512};

    std::array<ChannelState, 2> channelStates;
    std::array<std::vector<float>, 2> recentSamples;
    std::array<float, 2> smoothedTargetPhaseLagRad {0.0f, 0.0f};
    std::array<bool, 2> targetSectionActive {false, false};
    int activeChannel {-1};
};

} // namespace didi_compensate::dsp
