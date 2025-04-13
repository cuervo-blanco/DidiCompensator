#pragma once

#include <juce_core/juce_core.h>

class Interpolation {
public:
    Interpolation();
    ~Interpolation();

    void interpolate(int FR, float y1, float y2, float y3, float y4, int pasos);

    void initialise(int numCh);

    float getNextValue(int FR, int idx);

    bool isInterpolating(int FR);

    int getDifferenceVectors(float y1, float y2, float y3, float y4);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Interpolation)

    Interpolation(Interpolation&&) noexcept = default;
    Interpolation& operator=(Interpolation&&) noexcept = default;

    juce::Array<float> BDDInterpolation;
};
