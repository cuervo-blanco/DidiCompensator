// AmplitudeAnalyzer.h
#pragma once

#include <juce_core/juce_core.h>

namespace audio_settings { 
    struct Settings; 
}

namespace audio_plugin {

class AmplitudeAnalyzer {
public:
    static constexpr float CROSS_CORRELATION_SENSITIVITY = 0.8f;
    static constexpr float GLOBAL_AMPLITUDE_DECAY = 0.0005f;
    AmplitudeAnalyzer() = default;
    ~AmplitudeAnalyzer() = default;

    void initialize(audio_settings::Settings* settings);

    void updateGlobalMaxAmplitude(int channel);
    void updateAverageAmplitude(int channel);
    void updateInstantaneousPeak(int channel);

    // Combine your old logic that picks the channel with the highest amplitude 
    // threshold into something that returns that channel index
    int findChannelWithMaxPeak(const juce::Array<bool>& activeChannels);

    bool validateAmplitudeResults(int channel);
    void updateReferenceAmplitudes();
    bool shouldPerformCrossCorrelation();

    float getDeltaPeak(std::vector<float> inputVector, std::vector<int> outputVector);
    float getMaximumPeak(std::vector<float> inputVector, std::vector<int> outputVector);

private:
    void updateReferenceMaxAmplitude();
    void updateReferenceAverageAmplitude();
    void selectMaxPeakForCrossCorrelation();

    audio_settings::Settings* delaySettings { nullptr };
    int delayInSamples;
};

} // namespace audio_plugin

