#pragma once

#include <juce_core/juce_core.h>

namespace audio_settings {
    class Settings;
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

    int findChannelWithMaxPeak(const juce::Array<bool>& activeChannels);

    bool validateAmplitudeResults(int channel);
    void updateReferenceAmplitudes();
    bool shouldPerformCrossCorrelation();

    float getDeltaPeak(std::vector<float> inputVector, std::vector<int> outputVector);
    float getMaximumPeak(std::vector<float> inputVector, std::vector<int> outputVector);

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    void updateReferenceMaxAmplitude();
    void updateReferenceAverageAmplitude();
    void selectMaxPeakForCrossCorrelation();

    audio_settings::Settings* delaySettings { nullptr };
    int delayInSamples;
};

} // namespace audio_plugin

