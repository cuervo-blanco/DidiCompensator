#include "DidiCompensate/Components/LevelMeter.h"
#include <cmath>

LevelMeter::LevelMeter() {
  #ifndef UNIT_TESTING
  startTimerHz(30);
  #endif
}

LevelMeter::~LevelMeter() {
  #ifndef UNIT_TESTING
  stopTimer();
  #endif
}

void LevelMeter::setLevels(float channel1Linear, float channel2Linear) {
    currentDbChannel1 = linearToDbSPL(channel1Linear);
    currentDbChannel2 = linearToDbSPL(channel2Linear);
}

void LevelMeter::timerCallback() {
  const float smoothing = 0.2f;
  smoothedDbChannel1 += smoothing * (currentDbChannel1 - smoothedDbChannel1);
  smoothedDbChannel2 += smoothing * (currentDbChannel2 - smoothedDbChannel2);
  repaint();
}

float LevelMeter::linearToDbSPL(float linear) {
    // Clamp to avoid log(0)
    if (linear <= 0.00001f){
        return -100.0f;
    }

    return juce::jlimit(-100.0f, 12.0f, 20.0f * std::log10(linear));
}

void LevelMeter::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();
    g.fillAll(juce::Colours::black);

    auto halfWidth = bounds.getWidth() / 2.0f;
    auto channel1Area = bounds.removeFromLeft(halfWidth).reduced(2);
    auto channel2Area = bounds.reduced(2);

    drawBar(g, channel1Area, smoothedDbChannel1);
    drawBar(g, channel2Area, smoothedDbChannel2);
}

void LevelMeter::drawBar(juce::Graphics& g, juce::Rectangle<float> area, float dbLevel) {
    const int numSteps = 20;
    float stepHeight = area.getHeight() / numSteps;

    for (int i = 0; i < numSteps; ++i) {
        float dbForStep = juce::jmap((float)i, 0.0f, (float)numSteps, -100.0f, 6.0f);
        juce::Rectangle<float> stepArea = area.withTop(area.getBottom() - (i + 1) * stepHeight)
                                              .withHeight(stepHeight - 1.0f);

        if (dbLevel >= dbForStep) {
            g.setColour(getColorForDb(dbForStep));
            g.fillRect(stepArea);
        }
    }

    g.setColour(juce::Colours::grey);
    g.drawRect(area, 1.0f);
}

juce::Colour LevelMeter::getColorForDb(float db) const {
    if (db >= 1.0f)
        return juce::Colours::red;
    if (db >= -6.0f)
        return juce::Colours::orange;
    if (db >= -20.0f)
        return juce::Colours::yellow;

    return juce::Colours::limegreen;
}



