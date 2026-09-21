#include "DidiCompensator/core/AnalysisBuffer.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace didi_compensator::core {

void AnalysisBuffer::prepare(int numChannels, int maximumWindowSamples)
{
    dataBuffer.setSize(numChannels, maximumWindowSamples);
    setWindowSize(maximumWindowSamples);
}

void AnalysisBuffer::setWindowSize(int windowSamples) noexcept
{
    jassert(windowSamples > 0 && windowSamples <= dataBuffer.getNumSamples());
    windowSize = juce::jlimit(0, dataBuffer.getNumSamples(), windowSamples);
    clear();
}

void AnalysisBuffer::clear()
{
    dataBuffer.clear();
    writeIdx = 0;
    samplesWritten = 0;
}

void AnalysisBuffer::pushBuffer(juce::AudioBuffer<float>* source)
{
    jassert(source != nullptr);

    if(source == nullptr || windowSize <= 0) {
        return;
    }

    // Store samples, not host blocks: short callbacks must not introduce silence.
    auto sourceOffset = std::max(0, source->getNumSamples() - windowSize);
    while(sourceOffset < source->getNumSamples()) {
        const auto count = std::min(windowSize - writeIdx, source->getNumSamples() - sourceOffset);
        for(int channel = 0; channel < dataBuffer.getNumChannels(); ++channel) {
            if(channel < source->getNumChannels()) {
                dataBuffer.copyFrom(channel, writeIdx, *source, channel, sourceOffset, count);
            } else {
                dataBuffer.clear(channel, writeIdx, count);
            }
        }
        writeIdx = (writeIdx + count) % windowSize;
        samplesWritten = std::min(windowSize, samplesWritten + count);
        sourceOffset += count;
    }
}

void AnalysisBuffer::copyLinearBuffer(int sourceChannel, float* destination) const noexcept
{
    if(destination == nullptr || windowSize <= 0) {
        return;
    }
    if(sourceChannel < 0 || sourceChannel >= dataBuffer.getNumChannels()) {
        std::fill_n(destination, windowSize, 0.0f);
        return;
    }
    const auto* samples = dataBuffer.getReadPointer(sourceChannel);
    const auto tailSize = windowSize - writeIdx;
    std::copy_n(samples + writeIdx, tailSize, destination);
    std::copy_n(samples, writeIdx, destination + tailSize);
}
} // namespace didi_compensator::core
