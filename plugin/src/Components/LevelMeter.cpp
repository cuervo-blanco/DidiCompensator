#include "DidiCompensate/Components/LevelMeter.h"
#include <cmath>

LevelMeter::LevelMeter() {
    startTimerHz(30); 
}

LevelMeter::~LevelMeter() {
    stopTimer();
}

void LevelMeter::setLevel(float newLinearLevel) {
    currentLevelDb = linearToDbSPL(newLinearLevel);
}

float LevelMeter::linearToDbSPL(float linear) {
    // Clamp to avoid log(0)
    if (linear <= 0.00001f){
        return -100.0f;
    }

    return juce::jlimit(-100.0f, 0.0f, 20.0f * std::log10(linear));
}

void LevelMeter::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();
    g.fillAll(juce::Colours::black);

    g.setColour(juce::Colours::grey);
    g.drawRect(bounds, 1.0f);

    float meterHeight = juce::jmap(smoothedLevelDb, -100.0f, 0.0f, 0.0f, bounds.getHeight());

    g.setColour(juce::Colours::limegreen);
    g.fillRect(bounds.removeFromBottom(meterHeight));
}

void LevelMeter::timerCallback() {
    const float smoothingCoeff = 0.2f;
    smoothedLevelDb = smoothedLevelDb + smoothingCoeff * (currentLevelDb - smoothedLevelDb);

    repaint();
}

