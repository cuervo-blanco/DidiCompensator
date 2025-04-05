// CorrelationTracker.cpp
#include "CorrelationTracker.h"
#include "Settings.h"

namespace audio_plugin {

void CorrelationTracker::initialize(audio_settings::Settings* settings, 
                                    int ringBufferSize)
{
    delaySettings = settings;
    relativeRingBufferSize = ringBufferSize;
}

void CorrelationTracker::insertCorrelationObservation(int channel, 
                                                      float correlationValue, 
                                                      float phase, 
                                                      float delayEstimate)
{
    if (! tryUpdateExistingStatisticalEntry(channel, correlationValue, delayEstimate))
    {
        insertNewStatisticalEntry(channel, correlationValue, phase, delayEstimate);
    }
    updateTrackingResultsIfBetter(channel);
}

// the rest is your existing logic from DelayProcessor
bool CorrelationTracker::tryUpdateExistingStatisticalEntry(int channel, 
                                                           float correlation, 
                                                           float delayEstimate)
{
    // ...
    return false;
}

void CorrelationTracker::insertNewStatisticalEntry(int channel, 
                                                   float correlation, 
                                                   float phase, 
                                                   float delayEstimate)
{
    // ...
}

void CorrelationTracker::updateTrackingResultsIfBetter(int channel)
{
    // ...
    updateTrackingDelaysFromSamples(channel);
}

void CorrelationTracker::updateTrackingDelaysFromSamples(int currentChannel)
{
    // ...
}

void CorrelationTracker::insertIntoTwoDimensionalTable(juce::Array<float>* table, 
                                                       int channel, 
                                                       int delayStep, 
                                                       float value)
{
    table->set((channel * relativeRingBufferSize) + delayStep, value);
}

float CorrelationTracker::getValueFromTwoDimensionalTable(const juce::Array<float>* table, 
                                                          int channel, 
                                                          int cycle)
{
    return table->getUnchecked((channel * relativeRingBufferSize) + cycle);
}

} // namespace audio_plugin

