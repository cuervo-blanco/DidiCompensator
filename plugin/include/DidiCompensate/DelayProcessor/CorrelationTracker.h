// CorrelationTracker.h
#pragma once

#include <juce_core/juce_core.h>

namespace audio_settings {
    class Settings;
    struct DelayCorrelationResults;
}

namespace audio_plugin {

class CorrelationTracker {
public:
    CorrelationTracker() = default;
    ~CorrelationTracker() = default;

    void initialize(audio_settings::Settings* settings, int ringBufferSize);

    void insertCorrelationObservation(int channel, float correlationValue, float phase, float delayEstimate, float matchThreshold = 20.0f);

private:
    bool tryUpdateExistingStatisticalEntry(int channel, float correlation, float delayEstimate, float matchThreshold = 20.0f);
    void insertNewStatisticalEntry(int channel, float correlation, float phase, float delayEstimate);
    void updateTrackingResultsIfBetter(int channel);
    void updateTrackingDelaysFromSamples(int currentChannel);

    void insertIntoTwoDimensionalTable(juce::Array<float>* table, int channel, int delayStep, float value);
    float getValueFromTwoDimensionalTable(const juce::Array<float>* table, int channel, int cycle);

    audio_settings::Settings* delaySettings { nullptr };
    int relativeRingBufferSize { 0 };
};

} // namespace audio_plugin

