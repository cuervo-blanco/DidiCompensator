#include <juce_core/juce_core.h>
#include <cmath>
#include "DidiCompensate/DSP/PhaseAnalyzer.h"

namespace audio_plugin::dsp {
void PhaseAnalyzer::prepare(double sampleRate, int fftOrder) {
    fs = sampleRate;
    order = fftOrder;
    fft = juce::dsp::FFT(order);

    const int N = fftSize();
    window.reset(new juce::dsp::WindowingFunction<float>(
        static_cast<size_t>(N), juce::dsp::WindowingFunction<float>::hann, true));

    windowBuffer.allocate(2 * N, true);
    refSpectrum.allocate(N, true);
    tgtSpectrum.allocate(N, true);

    bands.clear();
}

void PhaseAnalyzer::setBands(std::vector<Band> b) {
    bands = std::move(b);
}

void PhaseAnalyzer::windowAndFFT(const float* input, juce::HeapBlock<juce::dsp::Complex<float>>& out) {
    const int N = fftSize();

    juce::FloatVectorOperations::copy(windowBuffer, input, N);
    window->multiplyWithWindowingTable(windowBuffer, static_cast<size_t>(N));
    fft.performRealOnlyForwardTransform(windowBuffer);

    auto* cplx = reinterpret_cast<juce::dsp::Complex<float>*>(windowBuffer.get());
    for(int i = 0; i < N; ++i)
        out[i] = cplx[i];
}

float PhaseAnalyzer::analyze(const float* ref, const float* target, int numSamples) {
    jassert(numSamples >= fftSize());
    juce::ignoreUnused(numSamples);

    windowAndFFT(ref, refSpectrum);
    windowAndFFT(target, tgtSpectrum);

    const int N = fftSize();
    const int halfN = N / 2;

    double sum = 0.0, weightSum = 0.0;
    float lastDelta = 0.0f;
    bool firstBin = true;

    auto bandIter = bands.begin();
    float currentWeight = 1.0f;

    for(int bin = 1; bin < halfN; ++bin) {
        const float freq = static_cast<float>(bin) * static_cast<float>(fs) / static_cast<float>(N);
        if(! bands.empty()) {
            while(bandIter != bands.end() && freq >= bandIter->fHigh)
                ++bandIter;
            if(bandIter != bands.end())
                currentWeight = bandIter->weight;
        }

        const auto R = refSpectrum[bin];
        const auto T = tgtSpectrum[bin];
        const float magW = juce::jmin(std::abs(R), std::abs(T));
        if(magW < 1.0e-6f)
            continue;

        const float phaseRef = std::atan2(R.imag(), R.real());
        const float phaseTgt = std::atan2(T.imag(), T.real());
        float delta = phaseTgt - phaseRef;

        // unwrap delta phase between bins
        if(! firstBin) {
            while(delta - lastDelta > juce::MathConstants<float>::pi)
                delta -= 2.0f * juce::MathConstants<float>::pi;
            while(delta - lastDelta < -juce::MathConstants<float>::pi)
                delta += 2.0f * juce::MathConstants<float>::pi;
        } else {
            firstBin = false;
        }

        lastDelta = delta;

        const double w = static_cast<double>(magW) * currentWeight;
        sum += delta * w;
        weightSum += w;
    }

    lastPhaseDiff = (weightSum > 0.0) ? wrapToMinusPiToPi(static_cast<float>(sum / weightSum)) : 0.0f;
    return lastPhaseDiff;
}

float PhaseAnalyzer::wrapToMinusPiToPi(float phase) {
    while(phase <= -juce::MathConstants<float>::pi)
        phase += 2.0f * juce::MathConstants<float>::pi;
    while(phase > juce::MathConstants<float>::pi)
        phase -= 2.0f * juce::MathConstants<float>::pi;
    return phase;
}
} // namespace audio_plugin::dsp
