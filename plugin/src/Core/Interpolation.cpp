#include <juce_core/juce_core.h>
#include "DidiCompensate/core/Interpolation.h"

namespace audio_plugin::core {
void Interpolation::initialise(int numCh) {
    int cantParms = 6;
    for(int i = 0; i < numCh; i++) {
        BDDInterpolation.set((i * cantParms) + 0, 0.0f);
        BDDInterpolation.set((i * cantParms) + 1, 0.0f);
        BDDInterpolation.set((i * cantParms) + 2, 0.0f);
        BDDInterpolation.set((i * cantParms) + 3, 0.0f);
        BDDInterpolation.set((i * cantParms) + 4, 0);
        BDDInterpolation.set((i * cantParms) + 5, 0.0f);
    }
}

void Interpolation::interpolate(int FR, float y1, float y2, float y3, float y4, int pasos) {
    int cantParms = 6;
    BDDInterpolation.set((FR * cantParms) + 0, y1);
    BDDInterpolation.set((FR * cantParms) + 1, y2);
    BDDInterpolation.set((FR * cantParms) + 2, y3);
    BDDInterpolation.set((FR * cantParms) + 3, y4);
    BDDInterpolation.set((FR * cantParms) + 4, pasos);
    BDDInterpolation.set((FR * cantParms) + 5, 3.0f);
}

float Interpolation::getNextValue(int FR, int idx) {
    int n = 4;
    int cantParms = 6;
    juce::Array<float> x;
    x.add(1,
          2,
          BDDInterpolation.getUnchecked((FR * cantParms) + 4) + 3,
          BDDInterpolation.getUnchecked((FR * cantParms) + 4) + 4);

    /* Implementing Lagrange Interpolation */

    float yp = 0;

    for(int i = 0; i < n; i++) {
        float p = 1;
        for(int j = 0; j < n; j++) {
            if(i != j) {
                p = p * ((idx + 3) - x.getUnchecked(j)) / (x.getUnchecked(i) - x.getUnchecked(j));
            }
        }
        yp = yp + p * BDDInterpolation.getUnchecked((FR * cantParms) + i);
    }

    return yp;
}

bool Interpolation::isInterpolating(int FR) {
    juce::ignoreUnused(FR);
    return false;
}

int Interpolation::getDifferenceVectors(float y1, float y2, float y3, float y4) {
    juce::ignoreUnused(y1, y2, y3, y4);
    return 0;
}
} // namespace audio_plugin::core
