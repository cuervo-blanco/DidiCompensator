#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class LevelMeter : public juce::Component, private juce::Timer {
public:
    LevelMeter();
    ~LevelMeter() override;

    void setLevels(float channel1Linear, float channel2Linear);
    void paint(juce::Graphics& g) override;
    void resized() override {}

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    float currentDbChannel1 = -100.0f;
    float currentDbChannel2 = -100.0f;
    float smoothedDbChannel1 = -100.0f;
    float smoothedDbChannel2 = -100.0f;

    void timerCallback() override;
    float linearToDbSPL(float linear);

    juce::Colour getColorForDb(float db) const;
    void drawBar(juce::Graphics& g, juce::Rectangle<float> area, float dbLevel);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LevelMeter)
};

