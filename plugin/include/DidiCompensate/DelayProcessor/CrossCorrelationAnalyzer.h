// CrossCorrelationAnalyzer.h
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace audio_settings {
    struct Settings;
}

namespace audio_plugin {

struct PeakInfo
{
    float peakAmplitudeDiff = 0.0f;
    int   primaryPeakOffset = 0;
    int   secondaryPeakOffset = 0;
};

class CrossCorrelationAnalyzer
{
public:
    static constexpr float PEAK_DETECTION_THRESHOLD = 7.0f;

    CrossCorrelationAnalyzer() = default;
    ~CrossCorrelationAnalyzer() = default;

    void initialize(audio_settings::Settings* settings);

    // This includes reading from ring buffers, preparing your sampleBuffer, etc.
    void prepareSampleFrames(int channel);

    // Actually computes cross-correlation
    void runCrossCorrelationAnalysis();

    // If you keep a PeakFinder or your own logic
    std::vector<int> findPeaks();

    // Returns amplitude-difference, offset, etc.
    PeakInfo extractPeakInformation(const std::vector<int>& peaks);

private:
    // Maybe replace
    void computeCrossCorrelation(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples, bool normalize = false);
    void computeCrossCorrelationVectorized(juce::AudioBuffer<float>* sampleBuffer, int maxDelayInSamples, bool normalize = false);

    audio_settings::Settings* delaySettings { nullptr };

    juce::AudioBuffer<float> sampleBuffer;
    std::vector<float> crossCorrelationResults;
    std::vector<float> crossCorrelationResultsVector;

    // Normalization, cross-correlation, etc.
    void normalizeAudioBuffer(juce::AudioBuffer<float>* buffer);
    float computeNormalizationGain(const juce::AudioBuffer<float>* buffer, int channel);

    float computeCorrelationAtDelay(const float* ref, const float* tgt,
                                    int length, int delay);
};

} // namespace audio_plugin

