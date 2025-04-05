// CrossCorrelationAnalyzer.cpp
#include "CrossCorrelationAnalyzer.h"
#include "Settings.h"
// #include "PeakFinder.h" // if needed

namespace audio_plugin {

void CrossCorrelationAnalyzer::initialize(audio_settings::Settings* settings)
{
    delaySettings = settings;
    // Possibly allocate sampleBuffer here or later 
}

void CrossCorrelationAnalyzer::prepareSampleFrames(int channel)
{
    // Move logic from old DelayProcessor::prepareSampleFrames(...)
    // which reads from ring buffers into sampleBuffer, etc.
}

void CrossCorrelationAnalyzer::runCrossCorrelationAnalysis()
{
    // Possibly call normalizeAudioBuffer(...)
    // compute crossCorrelationResults
    // e.g., the old computeCrossCorrelationVectorized(...) logic
}

std::vector<int> CrossCorrelationAnalyzer::findPeaks()
{
    // Move logic that calls your PeakFinder
    // or manual scanning of crossCorrelationResults
    return std::vector<int>{};
}

PeakInfo CrossCorrelationAnalyzer::extractPeakInformation(const std::vector<int>& peaks)
{
    PeakInfo info;
    // Move your “extractPeakInformation(...)” logic here
    // fill info.peakAmplitudeDiff, info.primaryPeakOffset, etc.
    return info;
}

void CrossCorrelationAnalyzer::normalizeAudioBuffer(juce::AudioBuffer<float>* buffer)
{
    // Move old normalizeAudioBuffer logic
}

float CrossCorrelationAnalyzer::computeNormalizationGain(const juce::AudioBuffer<float>* buffer, int channel)
{
    // Move old computeNormalizationGain logic
    return 1.0f;
}

float CrossCorrelationAnalyzer::computeCorrelationAtDelay(const float* ref, 
                                                          const float* tgt,
                                                          int length, 
                                                          int delay){
    // Move old computeCorrelationAtDelay logic
    return 0.0f;
}

} // namespace audio_plugin

