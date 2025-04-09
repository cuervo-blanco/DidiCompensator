// CrossCorrelationAnalyzer.h
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace audio_settings {
    class Settings;
}

namespace audio_plugin {

struct PeakInfo
{
    float peakAmplitudeDiff = 0.0f;
    int primaryPeakOffset = 0;
    int secondaryPeakOffset = 0;
};

class CrossCorrelationAnalyzer
{
public:
    static constexpr float PEAK_DETECTION_THRESHOLD = 7.0f;

    CrossCorrelationAnalyzer() = default;
    ~CrossCorrelationAnalyzer() = default;

    void initialize(audio_settings::Settings* settings, int sampleBufferSize);
    void prepareSampleFrames(int channel);
    void runCrossCorrelationAnalysis();

    std::vector<int> findPeaks() const;
    PeakInfo extractPeakInformation(const std::vector<int>& peaks) const;

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    audio_settings::Settings* delaySettings { nullptr };

    juce::AudioBuffer<float> sampleBuffer;
    std::vector<float> crossCorrelationResults;
    std::vector<float> crossCorrelationResultsVector;

    void normalizeAudioBuffer(juce::AudioBuffer<float>* buffer);
    float computeNormalizationGain(const juce::AudioBuffer<float>* buffer, int channel);
    float computeCorrelationAtDelay(const float* ref, const float* tgt,
                                    int length, int delay);
    // Maybe replace
    void computeCrossCorrelation(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples, bool normalize = false);
    void computeCrossCorrelationVectorized(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples, bool normalize = false);
};

} // namespace audio_plugin

