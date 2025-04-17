#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace audio_plugin::dsp {
class PhaseAnalyzer {
public:
    struct Band {
        float fLow;
        float fHigh;
        float weight; // user weight (1.0 = neutral)
    };

    void prepare(double sampleRate, int fftOrder = 10);

    void setBands(std::vector<Band> bands);

    float analyze(const float* ref, const float* target, int numSamples);

    [[nodiscard]] float getPhaseDifference() const {
        return lastPhaseDiff;
    }
    [[nodiscard]] int fftSize() const {
        return 1 << order;
    }
    static float wrapToMinusPiToPi(float phase);

private:
    void windowAndFFT(const float* input, juce::HeapBlock<juce::dsp::Complex<float>>& out);

    double fs {44100.0};
    int order {10};

    juce::dsp::FFT fft {order};
    std::unique_ptr<juce::dsp::WindowingFunction<float>> window;

    juce::HeapBlock<float> windowBuffer;
    juce::HeapBlock<juce::dsp::Complex<float>> refSpectrum, tgtSpectrum;

    std::vector<Band> bands;
    float lastPhaseDiff {0.0f};
};
} // namespace audio_plugin::dsp
