#pragma once

#include <juce_core/juce_core.h>

namespace audio_plugin::core {
class Interpolation
{
public:
    Interpolation() = default;
    ~Interpolation() = default;

    void initialise(int numCh);

    void interpolate(int FR, float y1, float y2, float y3, float y4, int pasos);

    float getNextValue(int FR, int idx);

    static bool isInterpolating(int FR);

    static int getDifferenceVectors(float y1, float y2, float y3, float y4);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Interpolation)

    Interpolation(Interpolation&&) noexcept = default;
    Interpolation& operator=(Interpolation&&) noexcept = default;

    juce::Array<float> BDDInterpolation;
};
} // namespace audio_plugin::core
