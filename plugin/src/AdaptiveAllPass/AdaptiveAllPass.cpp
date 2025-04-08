#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include "DidiCompensate/AdaptiveAllPass/AdaptiveAllPass.h"
#include "DidiCompensate/AdaptiveAllPass/PhaseAnalyzer.h"
#include "DidiCompensate/Settings.h"

void AdaptiveAllPass::prepare(audio_settings::Settings* settingsConfig){
    filterSettings = settingsConfig;
    fs = filterSettings->bufferSettings().sampleRate;

    // maybe check that it is power of two 
    const auto crossCorrelationWindowSize= filterSettings->compensationSettings().crossCorrelationWindowSize;
    const int fftOrder = static_cast<int>(std::log2(crossCorrelationWindowSize));

    phaseAnalyzer.prepare(fs, fftOrder);

    //optional may remove:
    phaseAnalyzer.setBands({
        {   0.0f, 2000.0f, 1.5f },
        {2000.0f, 8000.0f, 1.0f },
        {8000.0f, static_cast<float>(fs/2), 0.8f }
    });

    constexpr float dummyFreq = 1000.0f;
    filter.coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass(fs, dummyFreq);

    reset();
}

void AdaptiveAllPass::reset() {
    filter.reset();
}

juce::dsp::IIR::Coefficients<float>::Ptr AdaptiveAllPass::makeAdaptiveSecondOrderAllPass(float phaseError, float f0) const {
    if (std::abs(phaseError) < 1e-3f || !std::isfinite(phaseError)) {
        return nullptr;
    }

    const float omega = 2.0f * juce::MathConstants<float>::pi * f0 / fs;

    const float phi = std::abs(phaseError);
    const float Q = juce::jlimit(0.1f, 10.0f, juce::MathConstants<float>::pi / phi);

    const float alpha = std::sin(omega) / (2.0f * Q);
    const float cosw0 = std::cos(omega);

    float b0 =  1.0f - alpha;
    float b1 = -2.0f * cosw0;
    float b2 =  1.0f + alpha;
    float a0 =  1.0f + alpha;
    float a1 = -2.0f * cosw0;
    float a2 =  1.0f - alpha;

    return new juce::dsp::IIR::Coefficients<float>(
        b0 / a0, b1 / a0, b2 / a0,
        1.0f, a1 / a0, a2 / a0
    );
}
//Use multiple adaptive filters in cascade (like a parametric EQ) to correct across many bands

//Build a phase model of the entire signal and solve a least-squares fit of phase-shift filters

//Use LMS-based IIR adaptive filters (e.g., Gradient Adaptive IIR), but they’re more complex

void AdaptiveAllPass::updateCoefficients(float phaseDiffRad, float referenceFrequency) {
    const float omega = 2.0f * juce::MathConstants<float>::pi * referenceFrequency / fs;
    const float desiredShift = -wrapPhase(phaseDiffRad);
    
    if (auto coeff = makeAdaptiveSecondOrderAllPass(desiredShift, omega)) {
        filter.coefficients = coeff;
    }
}

void AdaptiveAllPass::processBlock(juce::AudioBuffer<float>& buffer) {
    auto* ref = buffer.getReadPointer(0);
    auto* tgt = buffer.getReadPointer(1);
    int numSamples = buffer.getNumSamples();

    float phaseError = phaseAnalyzer.analyze(ref, tgt, numSamples);

    updateCoefficients(phaseError, 1000.0f);

    juce::dsp::AudioBlock<float> block(buffer);
    auto singleChannelBlock = block.getSingleChannelBlock(1);
    juce::dsp::ProcessContextReplacing<float> context(singleChannelBlock);
    filter.process(context);

}


float AdaptiveAllPass::wrapPhase(float phase) {
    while (phase <= -juce::MathConstants<float>::pi) phase += 2.0f * juce::MathConstants<float>::pi;
    while (phase >  juce::MathConstants<float>::pi)  phase -= 2.0f * juce::MathConstants<float>::pi;
    return phase;
}

