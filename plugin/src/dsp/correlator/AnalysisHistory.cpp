#include "DidiCompensator/dsp/correlator/AnalysisHistory.h"

#include <cmath>

namespace didi_compensator::dsp::correlator {

void AnalysisHistory::prepare(int channelCount, int maximumWindowSize)
{
    window.prepare(channelCount, maximumWindowSize);
    linearRows.setSize(channelCount, maximumWindowSize);
}

void AnalysisHistory::setWindowSize(int windowSize) noexcept
{
    window.setWindowSize(windowSize);
}

void AnalysisHistory::clear()
{
    window.clear();
}

void AnalysisHistory::push(juce::AudioBuffer<float>* buffer)
{
    window.pushBuffer(buffer);
}

auto AnalysisHistory::linearSamples(int channel) noexcept -> const float*
{
    auto* samples = linearRows.getWritePointer(channel);
    window.copyLinearBuffer(channel, samples);
    return samples;
}

auto AnalysisHistory::rms(const float* samples, int numSamples) noexcept -> float
{
    if(samples == nullptr || numSamples <= 0) {
        return 0.0f;
    }

    double sumSquares = 0.0;
    for(int sample = 0; sample < numSamples; ++sample) {
        const auto value = samples[sample];
        sumSquares += static_cast<double>(value) * static_cast<double>(value);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(numSamples)));
}
} // namespace didi_compensator::dsp::correlator
