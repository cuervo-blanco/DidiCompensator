#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class LevelMeter : public juce::Component, private juce::Timer {
public:
    LevelMeter();
    ~LevelMeter() override;

    void setLevel(float newLinearLevel);
    void paint(juce::Graphics& g) override;
    void resized() override {}

private:
    float currentLevelDb = -100.0f;
    float smoothedLevelDb = -100.0f;

    void timerCallback() override;
    float linearToDbSPL(float linear);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LevelMeter)
};

