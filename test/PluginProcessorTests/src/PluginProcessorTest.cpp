#include "../../support/ProcessorAccess.h"
#include <doctest/doctest.h>
#include <DidiCompensator/PluginEditor.h>
#include <DidiCompensator/PluginProcessor.h>
#include <DidiCompensator/ParameterIds.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace {
const auto EPS = 0.01f;

auto legacyThresholdGainToDb(float gain) -> float
{
    constexpr auto minimumAnalysisThresholdDb = -96.0f;
    const auto minimumGain = juce::Decibels::decibelsToGain(minimumAnalysisThresholdDb);
    return juce::Decibels::gainToDecibels(std::max(gain, minimumGain), minimumAnalysisThresholdDb);
}

void writeSignalBlock(juce::AudioBuffer<float>& buffer,
                      const std::vector<float>& referenceSignal,
                      const std::vector<float>& measuredSignal,
                      int blockStartSample);

void fillRamp(juce::AudioBuffer<float>& buffer)
{
    for(int ch = 0; ch < buffer.getNumChannels(); ++ch) {
        for(int i = 0; i < buffer.getNumSamples(); ++i) {
            buffer.setSample(ch, i, static_cast<float>(i));
        }
    }
}

void writeImpulsePair(juce::AudioBuffer<float>& buffer,
                      int referenceSample,
                      int delayedSample,
                      float delayedGain = 1.0f)
{
    buffer.clear();
    buffer.setSample(0, referenceSample, 1.0f);
    buffer.setSample(1, delayedSample, delayedGain);
}

void writeImpulseQuartet(juce::AudioBuffer<float>& buffer,
                         int referenceSample,
                         std::initializer_list<int> delayedSamples)
{
    buffer.clear();
    buffer.setSample(0, referenceSample, 1.0f);

    auto channel = 1;
    for(const auto delayedSample : delayedSamples) {
        if(channel >= buffer.getNumChannels()) {
            break;
        }

        if(delayedSample >= 0 && delayedSample < buffer.getNumSamples()) {
            buffer.setSample(channel, delayedSample, 1.0f);
        }

        ++channel;
    }
}

void writeImpulseTrainPair(juce::AudioBuffer<float>& buffer,
                           int globalOffset,
                           int firstImpulseSample,
                           int impulsePeriod,
                           int delaySamples)
{
    buffer.clear();

    for(int localSample = 0; localSample < buffer.getNumSamples(); ++localSample) {
        const auto globalSample = globalOffset + localSample;

        if(globalSample >= firstImpulseSample && ((globalSample - firstImpulseSample) % impulsePeriod) == 0) {
            buffer.setSample(0, localSample, 1.0f);
        }

        const auto delayedImpulseSample = firstImpulseSample + delaySamples;
        if(globalSample >= delayedImpulseSample && ((globalSample - delayedImpulseSample) % impulsePeriod) == 0) {
            buffer.setSample(1, localSample, 1.0f);
        }
    }
}

struct ReflectionTap {
    int delaySamples {0};
    float gain {0.0f};
};

void writeReverberantImpulseTrainPair(juce::AudioBuffer<float>& buffer,
                                      int globalOffset,
                                      int firstImpulseSample,
                                      int impulsePeriod,
                                      int directDelaySamples,
                                      float directGain,
                                      std::initializer_list<ReflectionTap> reflectionTaps)
{
    buffer.clear();

    for(int localSample = 0; localSample < buffer.getNumSamples(); ++localSample) {
        const auto globalSample = globalOffset + localSample;

        if(globalSample >= firstImpulseSample && ((globalSample - firstImpulseSample) % impulsePeriod) == 0) {
            buffer.setSample(0, localSample, 1.0f);
        }

        const auto writeDelayedImpulse = [&](int sampleOffset, float gain) {
            const auto delayedImpulseSample = firstImpulseSample + directDelaySamples + sampleOffset;
            if(globalSample >= delayedImpulseSample && ((globalSample - delayedImpulseSample) % impulsePeriod) == 0) {
                buffer.addSample(1, localSample, gain);
            }
        };

        writeDelayedImpulse(0, directGain);
        for(const auto& tap : reflectionTaps) {
            writeDelayedImpulse(tap.delaySamples, tap.gain);
        }
    }
}

void writeSinePair(juce::AudioBuffer<float>& buffer,
                   int64_t globalOffset,
                   double sampleRate,
                   double frequencyHz,
                   double delaySamples,
                   float amplitude = 0.6f)
{
    constexpr auto twoPi = juce::MathConstants<double>::twoPi;

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto referenceIndex = static_cast<double>(globalOffset + sample);
        const auto delayedIndex = static_cast<double>(globalOffset + sample - delaySamples);
        const auto referenceValue =
            amplitude * static_cast<float>(std::sin(twoPi * frequencyHz * referenceIndex / sampleRate));
        const auto delayedValue =
            amplitude * static_cast<float>(std::sin(twoPi * frequencyHz * delayedIndex / sampleRate));

        buffer.setSample(0, sample, referenceValue);
        buffer.setSample(1, sample, delayedValue);
    }
}

auto findPeakIndex(const juce::AudioBuffer<float>& buffer, int channel) -> int
{
    auto peakIndex = 0;
    auto peakMagnitude = 0.0f;

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto magnitude = std::abs(buffer.getSample(channel, sample));
        if(magnitude > peakMagnitude) {
            peakMagnitude = magnitude;
            peakIndex = sample;
        }
    }

    return peakIndex;
}

auto computeRms(const juce::AudioBuffer<float>& buffer, int channel) -> float
{
    double sumSquares = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto value = buffer.getSample(channel, sample);
        sumSquares += static_cast<double>(value) * static_cast<double>(value);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(buffer.getNumSamples())));
}

auto computeRmsDifference(const juce::AudioBuffer<float>& buffer, int firstChannel, int secondChannel) -> float
{
    double sumSquares = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto diff = buffer.getSample(firstChannel, sample) - buffer.getSample(secondChannel, sample);
        sumSquares += static_cast<double>(diff) * static_cast<double>(diff);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(buffer.getNumSamples())));
}

auto createDeterministicNoise(int totalSamples) -> std::vector<float>
{
    std::vector<float> signal(static_cast<size_t>(totalSamples), 0.0f);
    uint32_t state = 0x13579bdfu;

    for(auto& sample : signal) {
        state = (state * 1664525u) + 1013904223u;
        const auto normalized = (static_cast<float>((state >> 8) & 0x00ffffffu) / 8388607.5f) - 1.0f;
        sample = 0.32f * normalized;
    }

    return signal;
}

auto createDeterministicNoiseFromSeed(int totalSamples, uint32_t seed, float amplitude = 0.32f) -> std::vector<float>
{
    std::vector<float> signal(static_cast<size_t>(totalSamples), 0.0f);
    auto state = seed;

    for(auto& sample : signal) {
        state = (state * 1664525u) + 1013904223u;
        const auto normalized = (static_cast<float>((state >> 8) & 0x00ffffffu) / 8388607.5f) - 1.0f;
        sample = amplitude * normalized;
    }

    return signal;
}

auto findDescendantById(juce::Component& root, const juce::String& componentId) -> juce::Component*
{
    if(root.getComponentID() == componentId) {
        return &root;
    }

    for(auto* child : root.getChildren()) {
        if(child == nullptr) {
            continue;
        }

        if(auto* match = findDescendantById(*child, componentId)) {
            return match;
        }
    }

    return nullptr;
}

auto createDelayedSignal(const std::vector<float>& sourceSignal, int delaySamples) -> std::vector<float>
{
    std::vector<float> delayedSignal(sourceSignal.size(), 0.0f);

    for(size_t index = 0; index < sourceSignal.size(); ++index) {
        const auto delayedIndex = static_cast<int>(index) - delaySamples;
        if(delayedIndex < 0) {
            continue;
        }

        delayedSignal[index] = sourceSignal[static_cast<size_t>(delayedIndex)];
    }

    return delayedSignal;
}

auto applyFir(const std::vector<float>& sourceSignal, std::initializer_list<float> coefficients) -> std::vector<float>
{
    const std::vector<float> coefficientVector(coefficients);
    std::vector<float> filteredSignal(sourceSignal.size(), 0.0f);

    for(size_t sample = 0; sample < sourceSignal.size(); ++sample) {
        auto outputSample = 0.0f;
        for(size_t tap = 0; tap < coefficientVector.size(); ++tap) {
            if(sample < tap) {
                continue;
            }

            outputSample += coefficientVector[tap] * sourceSignal[sample - tap];
        }

        filteredSignal[sample] = outputSample;
    }

    return filteredSignal;
}

auto makeAllPassCoefficient(float phaseLagRadians, float centerFrequencyHz, double sampleRate) -> float
{
    if(phaseLagRadians < 0.01f || centerFrequencyHz <= 10.0f || sampleRate <= 0.0) {
        return 1.0f;
    }

    const auto omega = juce::MathConstants<float>::twoPi * centerFrequencyHz / static_cast<float>(sampleRate);
    const auto tanHalfOmega = std::tan(omega * 0.5f);
    if(std::abs(tanHalfOmega) <= 1.0e-6f) {
        return 1.0f;
    }

    const auto k = std::tan(phaseLagRadians * 0.5f) / tanHalfOmega;
    return juce::jlimit(-0.995f, 0.995f, (1.0f - k) / (1.0f + k));
}

auto applyAllPassSections(const std::vector<float>& sourceSignal,
                          std::initializer_list<std::pair<float, float>> sections,
                          double sampleRate) -> std::vector<float>
{
    auto outputSignal = sourceSignal;

    for(const auto& [phaseLagRadians, centerFrequencyHz] : sections) {
        const auto coefficient = makeAllPassCoefficient(phaseLagRadians, centerFrequencyHz, sampleRate);
        auto previousInput = 0.0f;
        auto previousOutput = 0.0f;

        for(auto& sample : outputSignal) {
            const auto output = (coefficient * sample) + previousInput - (coefficient * previousOutput);
            previousInput = sample;
            previousOutput = output;
            sample = output;
        }
    }

    return outputSignal;
}

auto sampleSignalAt(const std::vector<float>& signal, double sampleIndex) -> float
{
    if(signal.empty() || sampleIndex < 0.0 || sampleIndex > static_cast<double>(signal.size() - 1)) {
        return 0.0f;
    }

    const auto baseIndex = static_cast<int>(std::floor(sampleIndex));
    const auto nextIndex = std::min(baseIndex + 1, static_cast<int>(signal.size() - 1));
    const auto fraction = static_cast<float>(sampleIndex - static_cast<double>(baseIndex));
    return juce::jmap(fraction, signal[static_cast<size_t>(baseIndex)], signal[static_cast<size_t>(nextIndex)]);
}

auto normalizePeak(const std::vector<float>& signal, float targetPeak = 0.72f) -> std::vector<float>
{
    auto peak = 0.0f;
    for(const auto sample : signal) {
        peak = std::max(peak, std::abs(sample));
    }

    if(peak <= 1.0e-6f) {
        return signal;
    }

    const auto gain = targetPeak / peak;
    auto normalizedSignal = signal;
    for(auto& sample : normalizedSignal) {
        sample *= gain;
    }

    return normalizedSignal;
}

auto createSpeechLikeSignal(int totalSamples, double sampleRate) -> std::vector<float>
{
    auto noise = createDeterministicNoise(totalSamples);
    std::vector<float> signal(static_cast<size_t>(totalSamples), 0.0f);

    constexpr auto twoPi = juce::MathConstants<double>::twoPi;
    for(int sample = 0; sample < totalSamples; ++sample) {
        const auto timeSeconds = static_cast<double>(sample) / sampleRate;
        const auto phraseEnvelope = 0.52 + (0.48 * std::sin(twoPi * 0.43 * timeSeconds - 0.25));
        const auto syllableCarrier = 0.5 + (0.5 * std::sin(twoPi * 3.1 * timeSeconds));
        const auto syllableEnvelope = 0.18 + (0.82 * syllableCarrier * syllableCarrier);
        const auto articulation = 0.65 + (0.35 * std::sin(twoPi * 6.2 * timeSeconds + 0.4));
        const auto envelope = static_cast<float>(0.16 + (0.68 * phraseEnvelope * syllableEnvelope * articulation));

        const auto voicedFundamental = std::sin(twoPi * 118.0 * timeSeconds);
        const auto voicedSecond = std::sin(twoPi * 236.0 * timeSeconds + 0.17 * std::sin(twoPi * 0.7 * timeSeconds));
        const auto voicedThird = std::sin(twoPi * 472.0 * timeSeconds + 0.09 * std::sin(twoPi * 1.1 * timeSeconds));
        const auto fricative = noise[static_cast<size_t>(sample)] * (0.32 + (0.68 * syllableCarrier));

        signal[static_cast<size_t>(sample)] = envelope
                                              * static_cast<float>((0.42 * voicedFundamental) + (0.18 * voicedSecond)
                                                                   + (0.08 * voicedThird) + (0.16 * fricative));
    }

    return normalizePeak(applyFir(signal, {0.74f, 0.20f, 0.06f}));
}

auto createSpeechLikeSignalVariant(int totalSamples, double sampleRate, int variantIndex) -> std::vector<float>
{
    const auto clampedVariant = std::max(0, variantIndex);
    auto noise = createDeterministicNoiseFromSeed(
        totalSamples, 0x13579bdfu + (0x00102030u * static_cast<uint32_t>(clampedVariant + 1)), 0.34f);
    std::vector<float> signal(static_cast<size_t>(totalSamples), 0.0f);

    constexpr auto twoPi = juce::MathConstants<double>::twoPi;
    const auto phraseRate = 0.43 + (0.09 * static_cast<double>(clampedVariant));
    const auto syllableRate = 3.1 + (0.55 * static_cast<double>(clampedVariant));
    const auto articulationRate = 6.2 + (0.75 * static_cast<double>(clampedVariant));
    const auto fundamentalHz = 118.0 + (27.0 * static_cast<double>(clampedVariant));
    const auto secondHz = (2.06 * fundamentalHz) + (7.0 * static_cast<double>(clampedVariant));
    const auto thirdHz = (3.93 * fundamentalHz) + (13.0 * static_cast<double>(clampedVariant));

    for(int sample = 0; sample < totalSamples; ++sample) {
        const auto timeSeconds = static_cast<double>(sample) / sampleRate;
        const auto phraseEnvelope =
            0.48 + (0.52 * std::sin(twoPi * phraseRate * timeSeconds - (0.25 + (0.12 * clampedVariant))));
        const auto syllableCarrier =
            0.5 + (0.5 * std::sin(twoPi * syllableRate * timeSeconds + (0.17 * clampedVariant)));
        const auto syllableEnvelope = 0.18 + (0.82 * syllableCarrier * syllableCarrier);
        const auto articulation =
            0.60 + (0.40 * std::sin(twoPi * articulationRate * timeSeconds + (0.4 + (0.25 * clampedVariant))));
        const auto envelope = static_cast<float>(0.15 + (0.70 * phraseEnvelope * syllableEnvelope * articulation));

        const auto voicedFundamental = std::sin(twoPi * fundamentalHz * timeSeconds);
        const auto voicedSecond = std::sin(twoPi * secondHz * timeSeconds
                                           + 0.14 * std::sin(twoPi * (0.65 + (0.08 * clampedVariant)) * timeSeconds));
        const auto voicedThird = std::sin(twoPi * thirdHz * timeSeconds
                                          + 0.11 * std::sin(twoPi * (0.95 + (0.11 * clampedVariant)) * timeSeconds));
        const auto fricative = noise[static_cast<size_t>(sample)] * (0.28 + (0.72 * syllableCarrier));

        signal[static_cast<size_t>(sample)] =
            envelope
            * static_cast<float>((0.39 * voicedFundamental) + (0.21 * voicedSecond) + (0.10 * voicedThird)
                                 + ((0.15f + (0.02f * clampedVariant)) * fricative));
    }

    if((clampedVariant % 2) == 0) {
        return normalizePeak(applyFir(signal, {0.74f, 0.20f, 0.06f}));
    }

    return normalizePeak(applyFir(signal, {0.67f, 0.22f, 0.08f, 0.03f}));
}

auto applyRepeatingBlockPattern(const std::vector<float>& sourceSignal,
                                int samplesPerBlock,
                                std::initializer_list<float> blockGains) -> std::vector<float>
{
    auto patternedSignal = sourceSignal;
    const std::vector<float> gains(blockGains);

    if(samplesPerBlock <= 0 || gains.empty()) {
        return patternedSignal;
    }

    for(size_t sample = 0; sample < patternedSignal.size(); ++sample) {
        const auto blockIndex = static_cast<int>(sample / static_cast<size_t>(samplesPerBlock));
        patternedSignal[sample] *= gains[static_cast<size_t>(blockIndex % static_cast<int>(gains.size()))];
    }

    return patternedSignal;
}

auto mixWeightedSignals(std::initializer_list<std::pair<const std::vector<float>*, float>> sources)
    -> std::vector<float>
{
    auto totalSamples = size_t {0};
    for(const auto& [signal, gain] : sources) {
        juce::ignoreUnused(gain);
        if(signal == nullptr) {
            continue;
        }

        totalSamples = std::max(totalSamples, signal->size());
    }

    std::vector<float> mixedSignal(totalSamples, 0.0f);
    for(const auto& [signal, gain] : sources) {
        if(signal == nullptr) {
            continue;
        }

        for(size_t sample = 0; sample < signal->size(); ++sample) {
            mixedSignal[sample] += gain * (*signal)[sample];
        }
    }

    return mixedSignal;
}

auto createDelayCurve(int totalSamples,
                      double sampleRate,
                      float startDelaySamples,
                      float endDelaySamples,
                      float modulationDepthSamples,
                      double modulationFrequencyHz,
                      float stepSamples = 0.0f) -> std::vector<float>
{
    std::vector<float> delayCurve(static_cast<size_t>(totalSamples), startDelaySamples);
    constexpr auto twoPi = juce::MathConstants<double>::twoPi;

    for(int sample = 0; sample < totalSamples; ++sample) {
        const auto progress =
            totalSamples > 1 ? static_cast<float>(sample) / static_cast<float>(totalSamples - 1) : 0.0f;
        const auto timeSeconds = static_cast<double>(sample) / sampleRate;
        const auto drift = juce::jmap(progress, startDelaySamples, endDelaySamples);
        const auto sway =
            modulationDepthSamples * static_cast<float>(std::sin(twoPi * modulationFrequencyHz * timeSeconds));
        const auto step = progress >= 0.6f ? stepSamples : 0.0f;
        delayCurve[static_cast<size_t>(sample)] = std::max(0.0f, drift + sway + step);
    }

    return delayCurve;
}

auto applyVariableDelay(const std::vector<float>& sourceSignal, const std::vector<float>& delayCurve)
    -> std::vector<float>
{
    std::vector<float> delayedSignal(sourceSignal.size(), 0.0f);

    for(size_t sample = 0; sample < sourceSignal.size() && sample < delayCurve.size(); ++sample) {
        delayedSignal[sample] =
            sampleSignalAt(sourceSignal, static_cast<double>(sample) - static_cast<double>(delayCurve[sample]));
    }

    return delayedSignal;
}

auto applyGainEnvelope(const std::vector<float>& sourceSignal,
                       double sampleRate,
                       float baseGain,
                       float modulationDepth,
                       double modulationFrequencyHz) -> std::vector<float>
{
    std::vector<float> gainShapedSignal(sourceSignal.size(), 0.0f);
    constexpr auto twoPi = juce::MathConstants<double>::twoPi;

    for(size_t sample = 0; sample < sourceSignal.size(); ++sample) {
        const auto timeSeconds = static_cast<double>(sample) / sampleRate;
        const auto modulation = 0.5 + (0.5 * std::sin(twoPi * modulationFrequencyHz * timeSeconds + 0.3));
        gainShapedSignal[sample] =
            sourceSignal[sample] * (baseGain + (modulationDepth * static_cast<float>(modulation)));
    }

    return gainShapedSignal;
}

auto addReflections(const std::vector<float>& sourceSignal, std::initializer_list<ReflectionTap> taps)
    -> std::vector<float>
{
    auto reflectedSignal = sourceSignal;

    for(size_t sample = 0; sample < sourceSignal.size(); ++sample) {
        auto value = reflectedSignal[sample];
        for(const auto& tap : taps) {
            const auto delayedIndex = static_cast<int>(sample) - tap.delaySamples;
            if(delayedIndex < 0) {
                continue;
            }

            value += tap.gain * sourceSignal[static_cast<size_t>(delayedIndex)];
        }

        reflectedSignal[sample] = value;
    }

    return reflectedSignal;
}

auto mixDeterministicNoise(const std::vector<float>& sourceSignal, float noiseGain) -> std::vector<float>
{
    auto noise = createDeterministicNoise(static_cast<int>(sourceSignal.size()));
    auto mixedSignal = sourceSignal;

    for(size_t sample = 0; sample < sourceSignal.size(); ++sample) {
        mixedSignal[sample] += noiseGain * noise[sample];
    }

    return mixedSignal;
}

void silenceBlockRange(std::vector<float>& signal, int samplesPerBlock, int startBlock, int blockCount)
{
    const auto startSample = std::max(0, startBlock * samplesPerBlock);
    const auto endSample =
        std::min(static_cast<int>(signal.size()), std::max(startSample, (startBlock + blockCount) * samplesPerBlock));

    for(int sample = startSample; sample < endSample; ++sample) {
        signal[static_cast<size_t>(sample)] = 0.0f;
    }
}

auto computeGainMatchedDifference(const juce::AudioBuffer<float>& buffer, int firstChannel, int secondChannel) -> float
{
    double dotProduct = 0.0;
    double referencePower = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto first = buffer.getSample(firstChannel, sample);
        const auto second = buffer.getSample(secondChannel, sample);
        dotProduct += static_cast<double>(first) * static_cast<double>(second);
        referencePower += static_cast<double>(second) * static_cast<double>(second);
    }

    const auto gainMatch = referencePower > 1.0e-9 ? dotProduct / referencePower : 1.0;
    double sumSquares = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto first = buffer.getSample(firstChannel, sample);
        const auto second = buffer.getSample(secondChannel, sample);
        const auto diff = static_cast<double>(first) - (gainMatch * static_cast<double>(second));
        sumSquares += diff * diff;
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(buffer.getNumSamples())));
}

struct ProductionScenarioMetrics {
    float averagePostCorrelation {0.0f};
    float averageResidualSkewSamples {0.0f};
    float averageGainMatchedDifference {0.0f};
    float averageAddedDelaySamples {0.0f};
    float averageDelayTrackingErrorSamples {0.0f};
    float maxAppliedDelayStepSamples {0.0f};
    float lockedBlockRatio {0.0f};
    int evaluatedBlocks {0};
};

auto runStereoProductionScenario(didi_compensator::testing::ProcessorAccess& plugin,
                                 const std::vector<float>& referenceSignal,
                                 const std::vector<float>& measuredSignal,
                                 double sampleRate,
                                 int samplesPerBlock,
                                 int evaluationStartBlock,
                                 const std::vector<float>* expectedDelayCurve = nullptr) -> ProductionScenarioMetrics
{
    constexpr int channelCount = 2;
    plugin.setPlayConfigDetails(channelCount, channelCount, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channelCount, samplesPerBlock);
    juce::MidiBuffer midi;
    ProductionScenarioMetrics metrics;
    auto previousAppliedDelaySamples = 0.0f;
    auto previousDelayValid = false;
    auto availableCorrelationBlocks = 0;
    auto lockedBlocks = 0;

    const auto totalBlocks =
        static_cast<int>(std::min(referenceSignal.size(), measuredSignal.size())) / samplesPerBlock;
    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * samplesPerBlock);
        plugin.processBlock(buffer, midi);

        if(block < evaluationStartBlock) {
            continue;
        }

        const auto& uiState = plugin.getUiState();
        ++metrics.evaluatedBlocks;
        if(uiState.postCorrelationAvailable) {
            metrics.averagePostCorrelation += uiState.postCorrelation;
            ++availableCorrelationBlocks;
        }

        metrics.averageResidualSkewSamples += uiState.alignmentErrorSamples;
        metrics.averageAddedDelaySamples += uiState.maximumAppliedDelaySamples;
        metrics.averageGainMatchedDifference += computeGainMatchedDifference(buffer, 0, 1);

        const auto appliedDelay = uiState.channels[0].appliedDelaySamples;
        if(previousDelayValid) {
            metrics.maxAppliedDelayStepSamples =
                std::max(metrics.maxAppliedDelayStepSamples, std::abs(appliedDelay - previousAppliedDelaySamples));
        }
        previousAppliedDelaySamples = appliedDelay;
        previousDelayValid = true;

        if(uiState.channels[1].estimateAccepted) {
            ++lockedBlocks;
        }

        if(expectedDelayCurve != nullptr && ! expectedDelayCurve->empty()) {
            const auto centerSample = std::min((block * samplesPerBlock) + (samplesPerBlock / 2),
                                               static_cast<int>(expectedDelayCurve->size() - 1));
            const auto expectedDelay = (*expectedDelayCurve)[static_cast<size_t>(centerSample)];
            metrics.averageDelayTrackingErrorSamples += std::abs(appliedDelay - expectedDelay);
        }
    }

    if(availableCorrelationBlocks > 0) {
        metrics.averagePostCorrelation /= static_cast<float>(availableCorrelationBlocks);
    }

    if(metrics.evaluatedBlocks > 0) {
        const auto normalizer = static_cast<float>(metrics.evaluatedBlocks);
        metrics.averageResidualSkewSamples /= normalizer;
        metrics.averageAddedDelaySamples /= normalizer;
        metrics.averageGainMatchedDifference /= normalizer;
        metrics.averageDelayTrackingErrorSamples /= normalizer;
        metrics.lockedBlockRatio = static_cast<float>(lockedBlocks) / normalizer;
    }

    return metrics;
}

void writeQuadSignalBlock(
    juce::AudioBuffer<float>& buffer,
    const std::array<std::vector<float>, didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount>&
        signals,
    int blockStartSample)
{
    buffer.clear();

    for(int channel = 0; channel < buffer.getNumChannels()
                         && channel < didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount;
        ++channel) {
        for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
            const auto globalSample = blockStartSample + sample;
            if(globalSample < 0 || globalSample >= static_cast<int>(signals[static_cast<size_t>(channel)].size())) {
                continue;
            }

            buffer.setSample(channel, sample, signals[static_cast<size_t>(channel)][static_cast<size_t>(globalSample)]);
        }
    }
}

struct QuadScenarioMetrics {
    float averageWorstPostCorrelation {0.0f};
    float averageResidualSkewSamples {0.0f};
    float averageAddedDelaySamples {0.0f};
    float maxAppliedDelayStepSamples {0.0f};
    float allChannelsLockedRatio {0.0f};
    int evaluatedBlocks {0};
};

auto runQuadProductionScenario(
    didi_compensator::testing::ProcessorAccess& plugin,
    const std::array<std::vector<float>, didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount>&
        signals,
    double sampleRate,
    int samplesPerBlock,
    int evaluationStartBlock) -> QuadScenarioMetrics
{
    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.setPlayConfigDetails(4, 4, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(4, samplesPerBlock);
    juce::MidiBuffer midi;
    QuadScenarioMetrics metrics;
    std::array<float, didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount> previousApplied {};
    auto previousDelayValid = false;
    auto availableCorrelationBlocks = 0;
    auto fullyLockedBlocks = 0;

    const auto totalBlocks = static_cast<int>(signals[0].size()) / samplesPerBlock;
    for(int block = 0; block < totalBlocks; ++block) {
        writeQuadSignalBlock(buffer, signals, block * samplesPerBlock);
        plugin.processBlock(buffer, midi);

        if(block < evaluationStartBlock) {
            continue;
        }

        const auto& uiState = plugin.getUiState();
        ++metrics.evaluatedBlocks;

        if(uiState.postCorrelationAvailable) {
            metrics.averageWorstPostCorrelation += uiState.postCorrelation;
            ++availableCorrelationBlocks;
        }

        metrics.averageResidualSkewSamples += uiState.alignmentErrorSamples;
        metrics.averageAddedDelaySamples += uiState.maximumAppliedDelaySamples;

        auto allMeasuredChannelsLocked = true;
        for(int channel = 0; channel < 4; ++channel) {
            const auto appliedDelay = uiState.channels[static_cast<size_t>(channel)].appliedDelaySamples;
            if(previousDelayValid) {
                metrics.maxAppliedDelayStepSamples =
                    std::max(metrics.maxAppliedDelayStepSamples,
                             std::abs(appliedDelay - previousApplied[static_cast<size_t>(channel)]));
            }
            previousApplied[static_cast<size_t>(channel)] = appliedDelay;

            if(channel == 0) {
                continue;
            }

            allMeasuredChannelsLocked =
                allMeasuredChannelsLocked && uiState.channels[static_cast<size_t>(channel)].estimateAccepted;
        }

        previousDelayValid = true;
        if(allMeasuredChannelsLocked) {
            ++fullyLockedBlocks;
        }
    }

    if(availableCorrelationBlocks > 0) {
        metrics.averageWorstPostCorrelation /= static_cast<float>(availableCorrelationBlocks);
    }

    if(metrics.evaluatedBlocks > 0) {
        const auto normalizer = static_cast<float>(metrics.evaluatedBlocks);
        metrics.averageResidualSkewSamples /= normalizer;
        metrics.averageAddedDelaySamples /= normalizer;
        metrics.allChannelsLockedRatio = static_cast<float>(fullyLockedBlocks) / normalizer;
    }

    return metrics;
}

auto createPhaseSkewedDelayedSignal(const std::vector<float>& referenceSignal,
                                    int delaySamples,
                                    double sampleRate,
                                    std::initializer_list<std::pair<float, float>> sections) -> std::vector<float>
{
    std::vector<float> delayedSignal(referenceSignal.size(), 0.0f);

    for(size_t index = 0; index < referenceSignal.size(); ++index) {
        const auto delayedIndex = static_cast<int>(index) - delaySamples;
        if(delayedIndex < 0) {
            continue;
        }

        delayedSignal[index] = referenceSignal[static_cast<size_t>(delayedIndex)];
    }

    return applyAllPassSections(delayedSignal, sections, sampleRate);
}

void writeSignalBlock(juce::AudioBuffer<float>& buffer,
                      const std::vector<float>& referenceSignal,
                      const std::vector<float>& measuredSignal,
                      int blockStartSample)
{
    buffer.clear();

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto globalSample = blockStartSample + sample;
        if(globalSample < 0 || globalSample >= static_cast<int>(referenceSignal.size())
           || globalSample >= static_cast<int>(measuredSignal.size())) {
            continue;
        }

        buffer.setSample(0, sample, referenceSignal[static_cast<size_t>(globalSample)]);
        buffer.setSample(1, sample, measuredSignal[static_cast<size_t>(globalSample)]);
    }
}

TEST_CASE("constructor sets up cleaned parameter defaults")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;
    CHECK(plugin.compensationEnabledParameter->load(std::memory_order_relaxed) == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(plugin.referenceChannelParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.analysisThresholdParameter->load(std::memory_order_relaxed) == doctest::Approx(-34.0f).epsilon(EPS));
    CHECK(plugin.minimumConfidenceParameter->load(std::memory_order_relaxed) == doctest::Approx(0.10f).epsilon(EPS));
    CHECK(plugin.analysisWindowParameter->load(std::memory_order_relaxed) == doctest::Approx(3.0f).epsilon(EPS));
    CHECK(plugin.framesPerSecondParameter->load(std::memory_order_relaxed) == doctest::Approx(1.0f).epsilon(EPS));
    for(int channel = 0; channel < didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount;
        ++channel) {
        REQUIRE(plugin.invertChannelPolarityParameters[static_cast<size_t>(channel)] != nullptr);
        CHECK(plugin.invertChannelPolarityParameters[static_cast<size_t>(channel)]->load(std::memory_order_relaxed)
              == doctest::Approx(0.0f).epsilon(EPS));
        REQUIRE(plugin.channelPostGainParameters[static_cast<size_t>(channel)] != nullptr);
        CHECK(plugin.channelPostGainParameters[static_cast<size_t>(channel)]->load(std::memory_order_relaxed)
              == doctest::Approx(0.0f).epsilon(EPS));
    }
    CHECK(plugin.phaseAssistModeParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirEnabledParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirModeParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirTapCountParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirMixParameter->load(std::memory_order_relaxed) == doctest::Approx(0.35f).epsilon(EPS));
    CHECK(plugin.adaptiveFirIntensityParameter->load(std::memory_order_relaxed) == doctest::Approx(0.35f).epsilon(EPS));
}

TEST_CASE("processor supports matched layouts from two to eight channels")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    juce::AudioProcessor::BusesLayout monoLayout;
    monoLayout.inputBuses.add(juce::AudioChannelSet::mono());
    monoLayout.outputBuses.add(juce::AudioChannelSet::mono());

    juce::AudioProcessor::BusesLayout stereoLayout;
    stereoLayout.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoLayout.outputBuses.add(juce::AudioChannelSet::stereo());

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    juce::AudioProcessor::BusesLayout threeChannelLayout;
    threeChannelLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(3));
    threeChannelLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(3));

    juce::AudioProcessor::BusesLayout eightChannelLayout;
    eightChannelLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(8));
    eightChannelLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(8));

    juce::AudioProcessor::BusesLayout nineChannelLayout;
    nineChannelLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(9));
    nineChannelLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(9));

    juce::AudioProcessor::BusesLayout mismatchedLayout;
    mismatchedLayout.inputBuses.add(juce::AudioChannelSet::stereo());
    mismatchedLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(3));

    CHECK_FALSE(plugin.isBusesLayoutSupported(monoLayout));
    CHECK(plugin.isBusesLayoutSupported(stereoLayout));
    CHECK(plugin.isBusesLayoutSupported(threeChannelLayout));
    CHECK(plugin.isBusesLayoutSupported(quadLayout));
    CHECK(plugin.isBusesLayoutSupported(eightChannelLayout));
    CHECK_FALSE(plugin.isBusesLayoutSupported(nineChannelLayout));
    CHECK_FALSE(plugin.isBusesLayoutSupported(mismatchedLayout));
}

TEST_CASE("standalone processor supports extra analysis inputs over stereo monitoring")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    didi_compensator::testing::ProcessorAccess plugin;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);

    juce::AudioProcessor::BusesLayout fourInStereoOutLayout;
    fourInStereoOutLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(4));
    fourInStereoOutLayout.outputBuses.add(juce::AudioChannelSet::stereo());

    juce::AudioProcessor::BusesLayout eightInStereoOutLayout;
    eightInStereoOutLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(8));
    eightInStereoOutLayout.outputBuses.add(juce::AudioChannelSet::stereo());

    juce::AudioProcessor::BusesLayout stereoInQuadOutLayout;
    stereoInQuadOutLayout.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoInQuadOutLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    juce::AudioProcessor::BusesLayout monoInStereoOutLayout;
    monoInStereoOutLayout.inputBuses.add(juce::AudioChannelSet::mono());
    monoInStereoOutLayout.outputBuses.add(juce::AudioChannelSet::stereo());

    CHECK(plugin.isBusesLayoutSupported(fourInStereoOutLayout));
    CHECK(plugin.isBusesLayoutSupported(eightInStereoOutLayout));
    CHECK_FALSE(plugin.isBusesLayoutSupported(stereoInQuadOutLayout));
    CHECK_FALSE(plugin.isBusesLayoutSupported(monoInStereoOutLayout));
}

TEST_CASE("prepareToPlay initializes GCC-PHAT analysis and delay line state")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;
    auto samplesPerBlock = 512;
    plugin.prepareToPlay(48000.0, samplesPerBlock);

    const auto* activeChannels = &plugin.delayEstimator.getActiveChannelsForAnalysis();
    auto totalNumInputChannels = plugin.getTotalNumInputChannels();

    CHECK(plugin.expectedBlockSize == samplesPerBlock);
    CHECK(plugin.analysisWindowSize >= (2 * plugin.maxDelaySamples));
    CHECK(plugin.maxDelaySamples == 2048);
    CHECK(plugin.interpolationSamples == 96);
    CHECK(plugin.inputChannelCount == totalNumInputChannels);
    CHECK(plugin.delayHistory.targetDelaySamples.size() == totalNumInputChannels);
    CHECK(plugin.delayHistory.appliedDelaySamples.size() == totalNumInputChannels);

    for(int ch = 0; ch < 2; ch++) {
        bool isActive = activeChannels->getReference(ch);
        CHECK(isActive);
        CHECK(plugin.delayHistory.targetDelaySamples[ch] == doctest::Approx(0.0f).epsilon(EPS));
        CHECK(plugin.delayHistory.appliedDelaySamples[ch] == doctest::Approx(0.0f).epsilon(EPS));
    }

    auto expectedDelay =
        juce::nextPowerOfTwo(plugin.maxDelaySamples + (2 * samplesPerBlock) + plugin.interpolationSamples);
    CHECK(didi_compensator::testing::RingAccess::bufferSize(plugin.delayLine) == expectedDelay);
    CHECK(didi_compensator::testing::RingAccess::channels(plugin.delayLine) == totalNumInputChannels);
}

TEST_CASE("prepareToPlay initializes all four channels for quad layouts")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;
    const auto samplesPerBlock = 256;
    const auto sampleRate = 48000.0;

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    const auto* activeChannels = &plugin.delayEstimator.getActiveChannelsForAnalysis();
    CHECK(plugin.inputChannelCount == 4);
    CHECK(plugin.delayHistory.targetDelaySamples.size() == 4);
    CHECK(plugin.delayHistory.appliedDelaySamples.size() == 4);
    CHECK(plugin.getUiState().inputChannelCount == 4);

    for(int channel = 0; channel < 4; ++channel) {
        CHECK(activeChannels->getReference(channel));
        CHECK(plugin.delayHistory.targetDelaySamples[channel] == doctest::Approx(0.0f).epsilon(EPS));
        CHECK(plugin.delayHistory.appliedDelaySamples[channel] == doctest::Approx(0.0f).epsilon(EPS));
    }
}

TEST_CASE("prepareToPlay maps the selected analysis window to compensation range")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;
    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;

    plugin.analysisWindowParameter->store(1.0f, std::memory_order_relaxed);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    CHECK(plugin.analysisWindowSize == 1024);
    CHECK(plugin.maxDelaySamples == 512);

    auto* windowParameter = plugin.getValueTreeState().getParameter("analysisWindowSize");
    REQUIRE(windowParameter != nullptr);
    windowParameter->setValueNotifyingHost(0.0f);
    juce::AudioBuffer<float> buffer(2, samplesPerBlock);
    fillRamp(buffer);
    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    CHECK(plugin.analysisWindowSize == 512);
    CHECK(plugin.maxDelaySamples == 256);
    CHECK(plugin.getUiState().analysisWindowSamples == 512);
    CHECK(plugin.getUiState().maxDelaySamples == 256);
}

TEST_CASE("raising the signal threshold withdraws confidence without erasing established timing")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 48; ++pass) {
        writeImpulsePair(buffer, 28, 44);
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.delayHistory.targetDelaySamples[0] > 10.0f);
    CHECK(plugin.getUiState().channels[1].estimateAccepted);
    const auto establishedDelay = plugin.delayHistory.targetDelaySamples[0];

    auto* thresholdParameter = plugin.getValueTreeState().getParameter("analysisThreshold");
    REQUIRE(thresholdParameter != nullptr);
    thresholdParameter->setValueNotifyingHost(1.0f);
    for(int pass = 0; pass < 24; ++pass) {
        writeImpulsePair(buffer, 28, 44);
        plugin.processBlock(buffer, midi);
    }

    CHECK_FALSE(plugin.getUiState().channels[1].signalPresent);
    CHECK_FALSE(plugin.getUiState().channels[1].estimateAccepted);
    CHECK(plugin.delayHistory.targetDelaySamples[0] == doctest::Approx(establishedDelay).epsilon(EPS));
    CHECK(plugin.getUiState().channels[1].confidence == doctest::Approx(0));
    CHECK(plugin.delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(EPS));
}

TEST_CASE("plugin state round-trips through JSON serialization")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess sourcePlugin;
    sourcePlugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    sourcePlugin.referenceChannelParameter->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.analysisThresholdParameter->store(-18.0f, std::memory_order_relaxed);
    sourcePlugin.minimumConfidenceParameter->store(0.64f, std::memory_order_relaxed);
    sourcePlugin.analysisWindowParameter->store(2.0f, std::memory_order_relaxed);
    sourcePlugin.framesPerSecondParameter->store(3.0f, std::memory_order_relaxed);
    sourcePlugin.invertChannelPolarityParameters[1]->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.invertChannelPolarityParameters[3]->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.phaseAssistModeParameter->store(2.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirEnabledParameter->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirModeParameter->store(2.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirTapCountParameter->store(2.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirMixParameter->store(0.62f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirIntensityParameter->store(0.81f, std::memory_order_relaxed);
    sourcePlugin.setAppearanceMode(didi_compensator::AppearanceMode::light);
    sourcePlugin.channelPostGainParameters[0]->store(3.5f, std::memory_order_relaxed);
    sourcePlugin.channelPostGainParameters[1]->store(-4.0f, std::memory_order_relaxed);
    sourcePlugin.channelPostGainParameters[5]->store(1.5f, std::memory_order_relaxed);
    sourcePlugin.setChannelDisplayName(0, "Lav");
    sourcePlugin.setChannelDisplayName(1, "Boom");
    sourcePlugin.setChannelDisplayName(5, "Plant 6");
    sourcePlugin.setChannelAlignmentEnabled(2, false);
    sourcePlugin.setChannelAlignmentEnabled(5, false);

    juce::MemoryBlock stateData;
    sourcePlugin.getStateInformation(stateData);

    juce::var parsedState;
    const auto parseResult = juce::JSON::parse(
        juce::String::fromUTF8(static_cast<const char*>(stateData.getData()), (int) stateData.getSize()), parsedState);
    CHECK(parseResult.wasOk());
    CHECK(parsedState.isObject());
    CHECK(parsedState.getDynamicObject()->hasProperty("pluginName"));
    CHECK(parsedState.getDynamicObject()->hasProperty("stateVersion"));
    CHECK(parsedState.getDynamicObject()->hasProperty("analysisWindowIndex"));
    CHECK_FALSE(parsedState.getDynamicObject()->hasProperty("focusChannel"));
    CHECK(parsedState.getDynamicObject()->hasProperty("invertChannel2Polarity"));
    CHECK(parsedState.getDynamicObject()->hasProperty("invertChannel4Polarity"));
    CHECK_FALSE(parsedState.getDynamicObject()->hasProperty("invertMeasuredPolarity"));
    CHECK_FALSE(parsedState.getDynamicObject()->hasProperty("reverbRobust"));
    CHECK(parsedState.getDynamicObject()->hasProperty("phaseAssistModeIndex"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirEnabled"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirModeIndex"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirTapCountIndex"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirMix"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirIntensity"));
    CHECK(parsedState.getDynamicObject()->hasProperty("appearanceMode"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channel1PostGainDb"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channel2PostGainDb"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channel6PostGainDb"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channelName1"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channelName2"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channelName6"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channelAlignmentEnabled3"));
    CHECK(parsedState.getDynamicObject()->hasProperty("channelAlignmentEnabled6"));

    didi_compensator::testing::ProcessorAccess restoredPlugin;
    restoredPlugin.setStateInformation(stateData.getData(), (int) stateData.getSize());

    CHECK(restoredPlugin.compensationEnabledParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(restoredPlugin.referenceChannelParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.analysisThresholdParameter->load(std::memory_order_relaxed)
          == doctest::Approx(-18.0f).epsilon(EPS));
    CHECK(restoredPlugin.minimumConfidenceParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.64f).epsilon(EPS));
    CHECK(restoredPlugin.analysisWindowParameter->load(std::memory_order_relaxed)
          == doctest::Approx(2.0f).epsilon(EPS));
    CHECK(restoredPlugin.framesPerSecondParameter->load(std::memory_order_relaxed)
          == doctest::Approx(3.0f).epsilon(EPS));
    CHECK(restoredPlugin.invertChannelPolarityParameters[1]->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.invertChannelPolarityParameters[3]->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.phaseAssistModeParameter->load(std::memory_order_relaxed)
          == doctest::Approx(2.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirEnabledParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirModeParameter->load(std::memory_order_relaxed)
          == doctest::Approx(2.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirTapCountParameter->load(std::memory_order_relaxed)
          == doctest::Approx(2.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirMixParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.62f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirIntensityParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.81f).epsilon(EPS));
    CHECK(restoredPlugin.getAppearanceMode() == didi_compensator::AppearanceMode::light);
    CHECK(restoredPlugin.channelPostGainParameters[0]->load(std::memory_order_relaxed)
          == doctest::Approx(3.5f).epsilon(EPS));
    CHECK(restoredPlugin.channelPostGainParameters[1]->load(std::memory_order_relaxed)
          == doctest::Approx(-4.0f).epsilon(EPS));
    CHECK(restoredPlugin.channelPostGainParameters[5]->load(std::memory_order_relaxed)
          == doctest::Approx(1.5f).epsilon(EPS));
    CHECK(restoredPlugin.getChannelDisplayName(0) == "Lav");
    CHECK(restoredPlugin.getChannelDisplayName(1) == "Boom");
    CHECK(restoredPlugin.getChannelDisplayName(5) == "Plant 6");
    CHECK_FALSE(restoredPlugin.isChannelAlignmentEnabled(2));
    CHECK_FALSE(restoredPlugin.isChannelAlignmentEnabled(5));
    CHECK(restoredPlugin.isChannelAlignmentEnabled(0));
}

TEST_CASE("legacy JSON maps measured polarity fallback onto the remembered focus channel")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;

    auto legacyState = juce::DynamicObject::Ptr(new juce::DynamicObject());
    legacyState->setProperty("pluginName", juce::String(JucePlugin_Name));
    legacyState->setProperty("compensationEnabled", true);
    legacyState->setProperty("referenceChannel", 0);
    legacyState->setProperty("focusChannel", 3);
    legacyState->setProperty("invertMeasuredPolarity", true);
    legacyState->setProperty("analysisThreshold", 0.04f);
    legacyState->setProperty("minimumConfidence", 0.25f);
    legacyState->setProperty("adaptiveFirEnabled", true);
    legacyState->setProperty("adaptiveFirModeIndex", 0);

    juce::MemoryBlock stateData;
    juce::MemoryOutputStream output(stateData, true);
    juce::JSON::writeToStream(output, juce::var(legacyState.get()));

    didi_compensator::testing::ProcessorAccess restoredPlugin;
    restoredPlugin.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));

    CHECK(restoredPlugin.analysisThresholdParameter->load(std::memory_order_relaxed)
          == doctest::Approx(legacyThresholdGainToDb(0.04f)).epsilon(EPS));
    CHECK(restoredPlugin.minimumConfidenceParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.25f).epsilon(EPS));
    CHECK(restoredPlugin.invertChannelPolarityParameters[0]->load(std::memory_order_relaxed)
          == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(restoredPlugin.invertChannelPolarityParameters[1]->load(std::memory_order_relaxed)
          == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(restoredPlugin.invertChannelPolarityParameters[2]->load(std::memory_order_relaxed)
          == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(restoredPlugin.invertChannelPolarityParameters[3]->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirModeParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
}

TEST_CASE("plugin state still restores from legacy XML")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess sourcePlugin;

    auto legacyState = sourcePlugin.getValueTreeState().copyState();
    const auto setLegacyValue = [&](juce::StringRef parameterId, const juce::var& value) {
        for(auto child : legacyState) {
            if(child["id"].toString() == parameterId) {
                child.setProperty("value", value, nullptr);
                return;
            }
        }

        FAIL_CHECK("Missing legacy parameter entry");
    };

    setLegacyValue("compensationEnabled", 1.0f);
    setLegacyValue("referenceChannel", 1.0f);
    setLegacyValue("analysisThreshold", 0.051f);
    setLegacyValue("minimumConfidence", 0.42f);
    setLegacyValue("analysisWindowSize", 1.0f);
    setLegacyValue("framesPerSecond", 4.0f);
    setLegacyValue("phaseAssistMode", 1.0f);
    setLegacyValue("adaptiveFirEnabled", 1.0f);
    setLegacyValue("adaptiveFirMode", 1.0f);
    setLegacyValue("adaptiveFirMix", 0.57f);
    setLegacyValue("adaptiveFirIntensity", 0.73f);

    juce::MemoryBlock legacyStateData;
    if(auto xmlState = legacyState.createXml()) {
        juce::AudioProcessor::copyXmlToBinary(*xmlState, legacyStateData);
    }

    REQUIRE(legacyStateData.getSize() > 0);

    didi_compensator::testing::ProcessorAccess restoredPlugin;
    restoredPlugin.setStateInformation(legacyStateData.getData(), (int) legacyStateData.getSize());

    CHECK(restoredPlugin.compensationEnabledParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.referenceChannelParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.analysisThresholdParameter->load(std::memory_order_relaxed)
          == doctest::Approx(legacyThresholdGainToDb(0.051f)).epsilon(EPS));
    CHECK(restoredPlugin.minimumConfidenceParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.42f).epsilon(EPS));
    CHECK(restoredPlugin.analysisWindowParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.framesPerSecondParameter->load(std::memory_order_relaxed)
          == doctest::Approx(4.0f).epsilon(EPS));
    CHECK(restoredPlugin.phaseAssistModeParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirEnabledParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirModeParameter->load(std::memory_order_relaxed)
          == doctest::Approx(2.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirTapCountParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirMixParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.57f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirIntensityParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.73f).epsilon(EPS));
}

TEST_CASE("legacy XML restore keeps the pre-JSON host parameter values")
{
    namespace ids = didi_compensator::parameter_ids;
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;
    const auto restore = [&plugin](std::initializer_list<std::pair<const char*, const char*>> children) {
        juce::XmlElement root {"Parameters"};
        for(const auto& [id, value] : children) {
            auto* child = root.createNewChildElement("PARAM");
            child->setAttribute("id", id);
            if(value != nullptr)
                child->setAttribute("value", value);
        }
        juce::MemoryBlock data;
        juce::AudioProcessor::copyXmlToBinary(root, data);
        plugin.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
    };
    const auto raw = [&plugin](const char* id) {
        return plugin.getValueTreeState().getRawParameterValue(id)->load(std::memory_order_relaxed);
    };
    const auto rangeEnd = [&plugin](const char* id, float normalised) {
        const auto* parameter = plugin.getValueTreeState().getParameter(id);
        REQUIRE(parameter != nullptr);
        return parameter->convertFrom0to1(normalised);
    };

    SUBCASE("adaptiveFirEnabled without a mode child")
    {
        restore({{ids::adaptiveFirEnabled, "1"}});
        CHECK(raw(ids::adaptiveFirEnabled) == doctest::Approx(1.0f));
        CHECK(raw(ids::adaptiveFirMode) == doctest::Approx(0.0f));
    }
    SUBCASE("a value-less child repeating an earlier ID")
    {
        restore({{ids::minimumConfidence, "0.42"}, {ids::minimumConfidence, nullptr}});
        CHECK(raw(ids::minimumConfidence) == doctest::Approx(0.10f));
    }
    SUBCASE("huge choice values clamp to the choice range")
    {
        restore({{ids::referenceChannel, "4294967297"},
                 {ids::analysisWindowSize, "3000000000"},
                 {ids::framesPerSecond, "1e300"},
                 {ids::phaseAssistMode, "2147483648"},
                 {ids::lookahead, "1e12"},
                 {ids::trackingResponse, "-4294967297"},
                 {ids::adaptiveFirTapCount, "-1e300"}});
        for(const auto* id : {ids::referenceChannel,
                              ids::analysisWindowSize,
                              ids::framesPerSecond,
                              ids::phaseAssistMode,
                              ids::lookahead}) {
            CAPTURE(id);
            CHECK(raw(id) == doctest::Approx(rangeEnd(id, 1.0f)));
        }
        CHECK(raw(ids::trackingResponse) == doctest::Approx(rangeEnd(ids::trackingResponse, 0.0f)));
        CHECK(raw(ids::adaptiveFirTapCount) == doctest::Approx(rangeEnd(ids::adaptiveFirTapCount, 0.0f)));
        CHECK(raw(ids::referenceChannel) == doctest::Approx(7.0f));
    }
}

TEST_CASE("processBlock preserves the dry input when compensation is disabled")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer;
    buffer.setSize(channels, samplesPerBlock);
    fillRamp(buffer);
    auto original = buffer;

    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(0, 20) == doctest::Approx(original.getSample(0, 20)).epsilon(EPS));
    CHECK(buffer.getSample(1, 20) == doctest::Approx(original.getSample(1, 20)).epsilon(EPS));
    CHECK(plugin.getUiState().channels[0].inputRms
          == doctest::Approx(plugin.getUiState().channels[0].outputRms).epsilon(EPS));
    CHECK(plugin.getUiState().channels[1].inputRms
          == doctest::Approx(plugin.getUiState().channels[1].outputRms).epsilon(EPS));
}

TEST_CASE("ui state keeps output skew separate from added delay")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 40; ++pass) {
        writeImpulsePair(buffer, 32, 44);
        plugin.processBlock(buffer, midi);
    }

    const auto& uiState = plugin.getUiState();
    CHECK(uiState.alignmentErrorSamples > 11.5f);
    CHECK(uiState.maximumAppliedDelaySamples == doctest::Approx(0.0f).epsilon(EPS));

    plugin.compensationEnabledParameter->store(1.0f, std::memory_order_relaxed);
    for(int pass = 0; pass < 4; ++pass) {
        writeImpulsePair(buffer, 32, 44);
        plugin.processBlock(buffer, midi);
    }

    const auto refreshed = plugin.getUiState();
    CHECK(refreshed.maximumAppliedDelaySamples > 11.5f);
    CHECK(refreshed.alignmentErrorSamples < 0.5f);
}

TEST_CASE("processBlock applies per-channel post gain after alignment stages")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    plugin.channelPostGainParameters[0]->store(6.0f, std::memory_order_relaxed);
    plugin.channelPostGainParameters[1]->store(-6.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    fillRamp(buffer);
    auto original = buffer;

    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    const auto boostedGain = juce::Decibels::decibelsToGain(6.0f);
    const auto cutGain = juce::Decibels::decibelsToGain(-6.0f);

    CHECK(buffer.getSample(0, 20) == doctest::Approx(original.getSample(0, 20) * boostedGain).epsilon(EPS));
    CHECK(buffer.getSample(1, 20) == doctest::Approx(original.getSample(1, 20) * cutGain).epsilon(EPS));
    CHECK(plugin.getUiState().channels[0].outputRms
          == doctest::Approx(buffer.getRMSLevel(0, 0, samplesPerBlock)).epsilon(EPS));
    CHECK(plugin.getUiState().channels[1].outputRms
          == doctest::Approx(buffer.getRMSLevel(1, 0, samplesPerBlock)).epsilon(EPS));
}

TEST_CASE("processBlock learns delay and aligns the reference channel when target is late")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer;
    buffer.setSize(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 40; ++pass) {
        writeImpulsePair(buffer, 32, 44);
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.delayHistory.targetDelaySamples[0] == doctest::Approx(12.0f).epsilon(0.05f));
    CHECK(plugin.delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));

    writeImpulsePair(buffer, 32, 44);
    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(0, 44) == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(buffer.getSample(1, 44) == doctest::Approx(1.0f).epsilon(EPS));
}

TEST_CASE("processBlock tracks delay targets for all non-reference channels in quad")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 4;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 48; ++pass) {
        writeImpulseQuartet(buffer, 24, {36, 48, 60});
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.delayHistory.targetDelaySamples[0] == doctest::Approx(36.0f).epsilon(0.1f));
    CHECK(plugin.delayHistory.targetDelaySamples[1] == doctest::Approx(24.0f).epsilon(0.1f));
    CHECK(plugin.delayHistory.targetDelaySamples[2] == doctest::Approx(12.0f).epsilon(0.1f));
    CHECK(plugin.delayHistory.targetDelaySamples[3] == doctest::Approx(0.0f).epsilon(0.1f));
}

TEST_CASE("processBlock can exclude a measured channel from multichannel alignment")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 4;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.setChannelAlignmentEnabled(1, false);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 48; ++pass) {
        writeImpulseQuartet(buffer, 24, {36, 48, 60});
        plugin.processBlock(buffer, midi);
    }

    const auto* activeChannels = &plugin.delayEstimator.getActiveChannelsForAnalysis();
    REQUIRE(activeChannels != nullptr);
    CHECK(activeChannels->getReference(0));
    CHECK_FALSE(activeChannels->getReference(1));
    CHECK(activeChannels->getReference(2));
    CHECK(activeChannels->getReference(3));
    CHECK(plugin.delayHistory.targetDelaySamples[0] == doctest::Approx(36.0f).epsilon(0.1f));
    CHECK(plugin.delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.1f));
    CHECK(plugin.delayHistory.targetDelaySamples[2] == doctest::Approx(12.0f).epsilon(0.1f));
    CHECK(plugin.delayHistory.targetDelaySamples[3] == doctest::Approx(0.0f).epsilon(0.1f));
    CHECK_FALSE(plugin.getUiState().channels[1].channelAlignmentEnabled);
    CHECK_FALSE(plugin.getUiState().channels[1].postCorrelationAvailable);
}

TEST_CASE("processBlock compensates a long delayed impulse train")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr int delaySamples = 700;
    constexpr int impulsePeriod = 1024;
    constexpr int firstImpulseSample = 256;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 96; ++pass) {
        writeImpulseTrainPair(buffer, pass * samplesPerBlock, firstImpulseSample, impulsePeriod, delaySamples);
        plugin.processBlock(buffer, midi);
    }

    CHECK((plugin.delayHistory.targetDelaySamples[0] + plugin.delayHistory.targetDelaySamples[1]) > 0);

    auto foundAlignedImpulse = false;
    for(int pass = 96; pass < 128; ++pass) {
        writeImpulseTrainPair(buffer, pass * samplesPerBlock, firstImpulseSample, impulsePeriod, delaySamples);
        plugin.processBlock(buffer, midi);

        const auto peak0 = findPeakIndex(buffer, 0);
        const auto peak1 = findPeakIndex(buffer, 1);
        const auto peak0Value = std::abs(buffer.getSample(0, peak0));
        const auto peak1Value = std::abs(buffer.getSample(1, peak1));

        if(peak0Value > 0.9f && peak1Value > 0.9f) {
            CHECK(peak0 == peak1);
            foundAlignedImpulse = true;
            break;
        }
    }

    CHECK(foundAlignedImpulse);
}

TEST_CASE("processBlock applies fractional delay without rounding to a full sample")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 32;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    plugin.delayHistory.targetDelaySamples.set(0, 4.5f);
    plugin.delayHistory.appliedDelaySamples.set(0, 4.5f);
    plugin.delayHistory.targetDelaySamples.set(1, 0.0f);
    plugin.delayHistory.appliedDelaySamples.set(1, 0.0f);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    fillRamp(buffer);
    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(0, 10) == doctest::Approx(5.5f).epsilon(EPS));
    CHECK(buffer.getSample(1, 10) == doctest::Approx(10.0f).epsilon(EPS));
}

TEST_CASE("processor slews large delay changes across multiple blocks instead of snapping")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    fillRamp(buffer);
    juce::MidiBuffer midi;

    plugin.delayHistory.targetDelaySamples.set(0, 0.0f);
    plugin.delayHistory.appliedDelaySamples.set(0, 700.0f);
    plugin.delayHistory.targetDelaySamples.set(1, 0.0f);
    plugin.delayHistory.appliedDelaySamples.set(1, 0.0f);

    plugin.processBlock(buffer, midi);
    const auto firstStep = plugin.delayHistory.appliedDelaySamples.getUnchecked(0);

    fillRamp(buffer);
    plugin.processBlock(buffer, midi);
    const auto secondStep = plugin.delayHistory.appliedDelaySamples.getUnchecked(0);

    CHECK(firstStep == doctest::Approx(657.76f).epsilon(0.001f));
    CHECK(secondStep == doctest::Approx(615.52f).epsilon(0.001f));
    CHECK(firstStep > 0.0f);
    CHECK(secondStep < firstStep);
}

TEST_CASE("processBlock phase-aligns a steady delayed sine")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr double frequencyHz = 1000.0;
    constexpr int delaySamples = 744;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 96; ++pass) {
        writeSinePair(buffer, static_cast<int64_t>(pass) * samplesPerBlock, sampleRate, frequencyHz, delaySamples);
        plugin.processBlock(buffer, midi);
    }

    const auto channelDifference = computeRmsDifference(buffer, 0, 1);
    const auto& uiState = plugin.getUiState();

    juce::AudioBuffer<float> monoSum(1, samplesPerBlock);
    for(int sample = 0; sample < samplesPerBlock; ++sample) {
        monoSum.setSample(0, sample, buffer.getSample(0, sample) + buffer.getSample(1, sample));
    }

    CHECK(channelDifference < 0.05f);
    CHECK(computeRms(monoSum, 0) > 0.7f);
    CHECK(plugin.delayHistory.targetDelaySamples[0] > 0);
    CHECK(uiState.postCorrelationAvailable);
    CHECK(uiState.postCorrelation > 0.9f);
}

TEST_CASE("processor flags likely inverse polarity and can flip the measured path")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 40; ++pass) {
        writeImpulsePair(buffer, 32, 44, -1.0f);
        plugin.processBlock(buffer, midi);
    }

    const auto& uiState = plugin.getUiState();
    CHECK(uiState.channels[1].potentialPolarityInversion);
    CHECK(uiState.channels[1].polarityCorrelation < -0.8f);

    plugin.invertChannelPolarityParameters[1]->store(1.0f, std::memory_order_relaxed);
    // Polarity changes cross zero over 5 ms rather than discontinuously flipping a sample.
    for(int pass = 0; pass < 3; ++pass) {
        writeImpulsePair(buffer, 32, 44, -1.0f);
        plugin.processBlock(buffer, midi);
    }

    CHECK(buffer.getSample(0, 44) == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(buffer.getSample(1, 44) == doctest::Approx(1.0f).epsilon(EPS));
}

TEST_CASE("processor can invert the reference channel in stereo")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 64;
    const auto sampleRate = 48000.0;

    plugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    plugin.referenceChannelParameter->store(0.0f, std::memory_order_relaxed);
    plugin.invertChannelPolarityParameters[0]->store(1.0f, std::memory_order_relaxed);
    plugin.invertChannelPolarityParameters[1]->store(0.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    fillRamp(buffer);
    juce::MidiBuffer midi;

    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(0, 10) == doctest::Approx(-10.0f).epsilon(EPS));
    CHECK(buffer.getSample(1, 10) == doctest::Approx(10.0f).epsilon(EPS));
    CHECK(plugin.getUiState().channels[0].polarityInvertEnabled);
}

TEST_CASE("processor can invert the measured channel in stereo with the per-channel toggle")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 64;
    const auto sampleRate = 48000.0;

    plugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    plugin.referenceChannelParameter->store(0.0f, std::memory_order_relaxed);
    plugin.invertChannelPolarityParameters[0]->store(0.0f, std::memory_order_relaxed);
    plugin.invertChannelPolarityParameters[1]->store(1.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    fillRamp(buffer);
    juce::MidiBuffer midi;

    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(0, 10) == doctest::Approx(10.0f).epsilon(EPS));
    CHECK(buffer.getSample(1, 10) == doctest::Approx(-10.0f).epsilon(EPS));
    CHECK(plugin.getUiState().channels[1].polarityInvertEnabled);
}

TEST_CASE("stereo editor only shows the active host channels")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 64;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    auto editor = std::unique_ptr<didi_compensator::AudioPluginAudioProcessorEditor>(
        dynamic_cast<didi_compensator::AudioPluginAudioProcessorEditor*>(plugin.createEditor()));
    REQUIRE(editor != nullptr);
    CHECK(editor->isPolarityToggleVisibleForChannel(0));
    CHECK(editor->isPolarityToggleVisibleForChannel(1));
    CHECK(editor->isPolarityToggleEnabledForChannel(0));
    CHECK(editor->isPolarityToggleEnabledForChannel(1));
    CHECK_FALSE(editor->isPolarityToggleVisibleForChannel(2));
    CHECK_FALSE(editor->isPolarityToggleVisibleForChannel(7));
}

TEST_CASE("channel gain knob reaches maximum gain and drives the processor")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;

    plugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    std::unique_ptr<juce::AudioProcessorEditor> editor(plugin.createEditor());
    REQUIRE(editor != nullptr);

    const std::function<juce::Component*(juce::Component&, const juce::String&)> findDescendantWithId =
        [&findDescendantWithId](juce::Component& component, const juce::String& componentId) -> juce::Component* {
        if(component.getComponentID() == componentId) {
            return &component;
        }

        for(int childIndex = 0; childIndex < component.getNumChildComponents(); ++childIndex) {
            auto* child = component.getChildComponent(childIndex);
            if(child == nullptr) {
                continue;
            }

            if(auto* match = findDescendantWithId(*child, componentId)) {
                return match;
            }
        }

        return nullptr;
    };

    auto* gainSlider = dynamic_cast<juce::Slider*>(findDescendantWithId(*editor, "channel-gain-1"));
    REQUIRE(gainSlider != nullptr);

    gainSlider->setValue(24.0, juce::sendNotificationSync);
    CHECK(plugin.channelPostGainParameters[0]->load(std::memory_order_relaxed) == doctest::Approx(24.0f).epsilon(EPS));

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    fillRamp(buffer);
    auto original = buffer;

    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    const auto maximumBoostGain = juce::Decibels::decibelsToGain(24.0f);
    CHECK(buffer.getSample(0, 20) == doctest::Approx(original.getSample(0, 20) * maximumBoostGain).epsilon(EPS));
}

TEST_CASE("robust delay tracking holds the direct-path delay when wet reflections get stronger")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr int directDelaySamples = 180;
    constexpr int impulsePeriod = 768;
    constexpr int firstImpulseSample = 256;

    plugin.minimumConfidenceParameter->store(0.12f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int pass = 0; pass < 80; ++pass) {
        writeImpulseTrainPair(buffer, pass * samplesPerBlock, firstImpulseSample, impulsePeriod, directDelaySamples);
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.delayHistory.targetDelaySamples[0]
          == doctest::Approx(static_cast<float>(directDelaySamples)).epsilon(0.05f));

    for(int pass = 80; pass < 160; ++pass) {
        writeReverberantImpulseTrainPair(buffer,
                                         pass * samplesPerBlock,
                                         firstImpulseSample,
                                         impulsePeriod,
                                         directDelaySamples,
                                         0.30f,
                                         {{48, 0.92f}, {96, 0.58f}, {144, 0.34f}});
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.delayHistory.targetDelaySamples[0]
          == doctest::Approx(static_cast<float>(directDelaySamples)).epsilon(0.15f));
    CHECK(plugin.delayHistory.targetDelaySamples[1] == doctest::Approx(0.0f).epsilon(0.05f));
}

TEST_CASE("broad phase assist stays neutral when it cannot prove a better correction")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess pluginWithoutAssist;
    didi_compensator::testing::ProcessorAccess pluginWithAssist;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr int totalBlocks = 220;
    constexpr int delaySamples = 96;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto referenceSignal = createDeterministicNoise(totalSamples);
    const auto measuredSignal =
        createPhaseSkewedDelayedSignal(referenceSignal, delaySamples, sampleRate, {{0.35f, 1500.0f}});

    pluginWithAssist.phaseAssistModeParameter->store(1.0f, std::memory_order_relaxed);

    for(auto* plugin : {&pluginWithoutAssist, &pluginWithAssist}) {
        plugin->setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
        plugin->prepareToPlay(sampleRate, samplesPerBlock);
    }

    juce::AudioBuffer<float> bufferWithoutAssist(channels, samplesPerBlock);
    juce::AudioBuffer<float> bufferWithAssist(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    auto accumulatedDifferenceWithoutAssist = 0.0f;
    auto accumulatedDifferenceWithAssist = 0.0f;
    auto accumulatedCorrelationWithoutAssist = 0.0f;
    auto accumulatedCorrelationWithAssist = 0.0f;
    auto evaluationBlocks = 0;

    for(int block = 0; block < totalBlocks; ++block) {
        const auto blockStartSample = block * samplesPerBlock;

        writeSignalBlock(bufferWithoutAssist, referenceSignal, measuredSignal, blockStartSample);
        bufferWithAssist.makeCopyOf(bufferWithoutAssist);

        pluginWithoutAssist.processBlock(bufferWithoutAssist, midi);
        pluginWithAssist.processBlock(bufferWithAssist, midi);

        if(block >= (totalBlocks - 40)) {
            accumulatedDifferenceWithoutAssist += computeRmsDifference(bufferWithoutAssist, 0, 1);
            accumulatedDifferenceWithAssist += computeRmsDifference(bufferWithAssist, 0, 1);
            accumulatedCorrelationWithoutAssist += pluginWithoutAssist.getUiState().postCorrelation;
            accumulatedCorrelationWithAssist += pluginWithAssist.getUiState().postCorrelation;
            ++evaluationBlocks;
        }
    }

    REQUIRE(evaluationBlocks > 0);
    const auto averageDifferenceWithoutAssist =
        accumulatedDifferenceWithoutAssist / static_cast<float>(evaluationBlocks);
    const auto averageDifferenceWithAssist = accumulatedDifferenceWithAssist / static_cast<float>(evaluationBlocks);
    const auto averageCorrelationWithoutAssist =
        accumulatedCorrelationWithoutAssist / static_cast<float>(evaluationBlocks);
    const auto averageCorrelationWithAssist = accumulatedCorrelationWithAssist / static_cast<float>(evaluationBlocks);

    CHECK(pluginWithAssist.getUiState().phaseAssistModeIndex == 1);
    CHECK(pluginWithAssist.delayHistory.targetDelaySamples[0] > 90.0f);
    CHECK(averageDifferenceWithAssist <= averageDifferenceWithoutAssist + 0.005f);
    CHECK(averageCorrelationWithAssist >= averageCorrelationWithoutAssist - 0.01f);
}

TEST_CASE("cascade phase assist stays neutral when it cannot prove a better correction")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess pluginWithoutAssist;
    didi_compensator::testing::ProcessorAccess pluginWithAssist;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr int totalBlocks = 220;
    constexpr int delaySamples = 80;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto referenceSignal = createDeterministicNoise(totalSamples);
    const auto measuredSignal =
        createPhaseSkewedDelayedSignal(referenceSignal, delaySamples, sampleRate, {{0.28f, 700.0f}, {0.24f, 2600.0f}});

    pluginWithAssist.phaseAssistModeParameter->store(2.0f, std::memory_order_relaxed);

    for(auto* plugin : {&pluginWithoutAssist, &pluginWithAssist}) {
        plugin->setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
        plugin->prepareToPlay(sampleRate, samplesPerBlock);
    }

    juce::AudioBuffer<float> bufferWithoutAssist(channels, samplesPerBlock);
    juce::AudioBuffer<float> bufferWithAssist(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    auto accumulatedDifferenceWithoutAssist = 0.0f;
    auto accumulatedDifferenceWithAssist = 0.0f;
    auto accumulatedCorrelationWithoutAssist = 0.0f;
    auto accumulatedCorrelationWithAssist = 0.0f;
    auto evaluationBlocks = 0;

    for(int block = 0; block < totalBlocks; ++block) {
        const auto blockStartSample = block * samplesPerBlock;

        writeSignalBlock(bufferWithoutAssist, referenceSignal, measuredSignal, blockStartSample);
        bufferWithAssist.makeCopyOf(bufferWithoutAssist);

        pluginWithoutAssist.processBlock(bufferWithoutAssist, midi);
        pluginWithAssist.processBlock(bufferWithAssist, midi);

        if(block >= (totalBlocks - 40)) {
            accumulatedDifferenceWithoutAssist += computeRmsDifference(bufferWithoutAssist, 0, 1);
            accumulatedDifferenceWithAssist += computeRmsDifference(bufferWithAssist, 0, 1);
            accumulatedCorrelationWithoutAssist += pluginWithoutAssist.getUiState().postCorrelation;
            accumulatedCorrelationWithAssist += pluginWithAssist.getUiState().postCorrelation;
            ++evaluationBlocks;
        }
    }

    REQUIRE(evaluationBlocks > 0);
    const auto averageDifferenceWithoutAssist =
        accumulatedDifferenceWithoutAssist / static_cast<float>(evaluationBlocks);
    const auto averageDifferenceWithAssist = accumulatedDifferenceWithAssist / static_cast<float>(evaluationBlocks);
    const auto averageCorrelationWithoutAssist =
        accumulatedCorrelationWithoutAssist / static_cast<float>(evaluationBlocks);
    const auto averageCorrelationWithAssist = accumulatedCorrelationWithAssist / static_cast<float>(evaluationBlocks);

    CHECK(pluginWithAssist.getUiState().phaseAssistModeIndex == 2);
    CHECK(pluginWithAssist.delayHistory.targetDelaySamples[0] > 75.0f);
    CHECK(averageDifferenceWithAssist <= averageDifferenceWithoutAssist + 0.005f);
    CHECK(averageCorrelationWithAssist >= averageCorrelationWithoutAssist - 0.01f);
}

TEST_CASE("adaptive FIR learn mode improves a mild reference tone mismatch")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess pluginWithoutAdaptive;
    didi_compensator::testing::ProcessorAccess pluginWithAdaptive;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr int totalBlocks = 280;
    constexpr int delaySamples = 72;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySignal = createDeterministicNoise(totalSamples);
    const auto referenceSignal = applyFir(drySignal, {0.78f, 0.18f, -0.05f});
    const auto measuredSignal = createDelayedSignal(drySignal, delaySamples);

    pluginWithAdaptive.adaptiveFirEnabledParameter->store(1.0f, std::memory_order_relaxed);
    pluginWithAdaptive.adaptiveFirModeParameter->store(1.0f, std::memory_order_relaxed);
    pluginWithAdaptive.adaptiveFirMixParameter->store(1.0f, std::memory_order_relaxed);

    for(auto* plugin : {&pluginWithoutAdaptive, &pluginWithAdaptive}) {
        plugin->setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
        plugin->prepareToPlay(sampleRate, samplesPerBlock);
    }

    juce::AudioBuffer<float> bufferWithoutAdaptive(channels, samplesPerBlock);
    juce::AudioBuffer<float> bufferWithAdaptive(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    auto accumulatedDifferenceWithoutAdaptive = 0.0f;
    auto accumulatedDifferenceWithAdaptive = 0.0f;
    auto accumulatedCorrelationWithoutAdaptive = 0.0f;
    auto accumulatedCorrelationWithAdaptive = 0.0f;
    auto evaluationBlocks = 0;

    for(int block = 0; block < totalBlocks; ++block) {
        const auto blockStartSample = block * samplesPerBlock;

        writeSignalBlock(bufferWithoutAdaptive, referenceSignal, measuredSignal, blockStartSample);
        bufferWithAdaptive.makeCopyOf(bufferWithoutAdaptive);

        pluginWithoutAdaptive.processBlock(bufferWithoutAdaptive, midi);
        pluginWithAdaptive.processBlock(bufferWithAdaptive, midi);

        if(block >= (totalBlocks - 50)) {
            accumulatedDifferenceWithoutAdaptive += computeRmsDifference(bufferWithoutAdaptive, 0, 1);
            accumulatedDifferenceWithAdaptive += computeRmsDifference(bufferWithAdaptive, 0, 1);
            accumulatedCorrelationWithoutAdaptive += pluginWithoutAdaptive.getUiState().postCorrelation;
            accumulatedCorrelationWithAdaptive += pluginWithAdaptive.getUiState().postCorrelation;
            ++evaluationBlocks;
        }
    }

    REQUIRE(evaluationBlocks > 0);
    const auto averageDifferenceWithoutAdaptive =
        accumulatedDifferenceWithoutAdaptive / static_cast<float>(evaluationBlocks);
    const auto averageDifferenceWithAdaptive = accumulatedDifferenceWithAdaptive / static_cast<float>(evaluationBlocks);
    const auto averageCorrelationWithoutAdaptive =
        accumulatedCorrelationWithoutAdaptive / static_cast<float>(evaluationBlocks);
    const auto averageCorrelationWithAdaptive =
        accumulatedCorrelationWithAdaptive / static_cast<float>(evaluationBlocks);

    CHECK(pluginWithAdaptive.getUiState().adaptiveFirEnabled);
    CHECK(pluginWithAdaptive.getUiState().adaptiveFirActive);
    CHECK(pluginWithAdaptive.getUiState().adaptiveFirLearning);
    CHECK(pluginWithAdaptive.getUiState().adaptiveFirSettledProgress >= 0.0f);
    CHECK(averageDifferenceWithAdaptive < averageDifferenceWithoutAdaptive - 0.01f);
    CHECK(averageCorrelationWithAdaptive > averageCorrelationWithoutAdaptive + 0.01f);
}

TEST_CASE("adaptive FIR learn mode freezes immediately on low-level sections")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const int channels = 2;
    const int samplesPerBlock = 128;
    const auto sampleRate = 48000.0;
    constexpr int totalBlocks = 160;
    constexpr int delaySamples = 56;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySignal = createDeterministicNoise(totalSamples);
    const auto referenceSignal = applyFir(drySignal, {0.84f, 0.16f});
    const auto measuredSignal = createDelayedSignal(drySignal, delaySamples);

    plugin.adaptiveFirEnabledParameter->store(1.0f, std::memory_order_relaxed);
    plugin.adaptiveFirModeParameter->store(1.0f, std::memory_order_relaxed);
    plugin.adaptiveFirMixParameter->store(0.8f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * samplesPerBlock);
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.getUiState().adaptiveFirLearning);
    CHECK(plugin.getUiState().adaptiveFirGateOpen);

    for(int block = 0; block < 32; ++block) {
        buffer.clear();
        plugin.processBlock(buffer, midi);
    }

    CHECK(! plugin.getUiState().adaptiveFirLearning);
    CHECK(! plugin.getUiState().adaptiveFirGateOpen);
    CHECK(plugin.getUiState().adaptiveFirActive);
}

TEST_CASE("production-style lav and boom mismatch improves once compensation is enabled")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess bypassPlugin;
    didi_compensator::testing::ProcessorAccess compensatedPlugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 320;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySpeech = createSpeechLikeSignal(totalSamples, sampleRate);
    const auto referenceSignal =
        normalizePeak(applyGainEnvelope(applyFir(drySpeech, {0.88f, 0.14f, -0.04f}), sampleRate, 0.92f, 0.04f, 0.27));

    const auto directDelayCurve = createDelayCurve(totalSamples, sampleRate, 58.0f, 58.0f, 1.2f, 0.18);
    auto measuredSignal = applyVariableDelay(drySpeech, directDelayCurve);
    measuredSignal = applyFir(measuredSignal, {0.54f, 0.26f, 0.13f, 0.05f});
    measuredSignal = addReflections(measuredSignal, {{18, 0.15f}, {43, 0.08f}});
    measuredSignal = applyGainEnvelope(measuredSignal, sampleRate, 0.66f, 0.06f, 0.22);
    measuredSignal = mixDeterministicNoise(measuredSignal, 0.006f);
    measuredSignal = normalizePeak(measuredSignal, 0.66f);

    bypassPlugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    bypassPlugin.analysisThresholdParameter->store(-65.0f, std::memory_order_relaxed);
    compensatedPlugin.compensationEnabledParameter->store(1.0f, std::memory_order_relaxed);
    compensatedPlugin.analysisThresholdParameter->store(-65.0f, std::memory_order_relaxed);

    const auto bypassMetrics = runStereoProductionScenario(
        bypassPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180, &directDelayCurve);
    const auto compensatedMetrics = runStereoProductionScenario(
        compensatedPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180, &directDelayCurve);

    CHECK(compensatedMetrics.averagePostCorrelation > bypassMetrics.averagePostCorrelation + 0.22f);
    CHECK(compensatedMetrics.averageResidualSkewSamples < bypassMetrics.averageResidualSkewSamples * 0.40f);
    CHECK(compensatedMetrics.averageGainMatchedDifference < bypassMetrics.averageGainMatchedDifference * 0.82f);
    CHECK(compensatedMetrics.lockedBlockRatio > 0.80f);
}

TEST_CASE("production-style moving boom tracks changing arrival time without abrupt delay jumps")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess bypassPlugin;
    didi_compensator::testing::ProcessorAccess compensatedPlugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 360;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySpeech = createSpeechLikeSignal(totalSamples, sampleRate);
    const auto referenceSignal =
        normalizePeak(applyGainEnvelope(applyFir(drySpeech, {0.86f, 0.15f, -0.03f}), sampleRate, 0.94f, 0.03f, 0.19));

    const auto directDelayCurve = createDelayCurve(totalSamples, sampleRate, 34.0f, 78.0f, 5.0f, 0.41, 6.0f);
    auto measuredSignal = applyVariableDelay(drySpeech, directDelayCurve);
    measuredSignal = applyFir(measuredSignal, {0.50f, 0.25f, 0.15f, 0.07f});
    measuredSignal = addReflections(measuredSignal, {{24, 0.10f}, {51, 0.05f}});
    measuredSignal = applyGainEnvelope(measuredSignal, sampleRate, 0.71f, 0.07f, 0.36);
    measuredSignal = mixDeterministicNoise(measuredSignal, 0.005f);
    measuredSignal = normalizePeak(measuredSignal, 0.68f);

    bypassPlugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    bypassPlugin.analysisThresholdParameter->store(-62.0f, std::memory_order_relaxed);
    compensatedPlugin.compensationEnabledParameter->store(1.0f, std::memory_order_relaxed);
    compensatedPlugin.analysisThresholdParameter->store(-62.0f, std::memory_order_relaxed);

    const auto bypassMetrics = runStereoProductionScenario(
        bypassPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 200, &directDelayCurve);
    const auto compensatedMetrics = runStereoProductionScenario(
        compensatedPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 200, &directDelayCurve);

    CHECK(compensatedMetrics.averagePostCorrelation > bypassMetrics.averagePostCorrelation + 0.18f);
    CHECK(compensatedMetrics.averageResidualSkewSamples < bypassMetrics.averageResidualSkewSamples * 0.45f);
    CHECK(compensatedMetrics.averageDelayTrackingErrorSamples < 14.0f);
    CHECK(compensatedMetrics.maxAppliedDelayStepSamples <= 43.0f);
    CHECK(compensatedMetrics.lockedBlockRatio > 0.75f);
}

TEST_CASE("phase assist and adaptive FIR remain conservative in a production-style phase and tone mismatch")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess alignedOnlyPlugin;
    didi_compensator::testing::ProcessorAccess assistedPlugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 360;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySpeech = createSpeechLikeSignal(totalSamples, sampleRate);
    const auto referenceSignal =
        normalizePeak(applyGainEnvelope(applyFir(drySpeech, {0.84f, 0.16f, -0.04f}), sampleRate, 0.93f, 0.03f, 0.24));

    const auto directDelayCurve = createDelayCurve(totalSamples, sampleRate, 54.0f, 54.0f, 0.8f, 0.12);
    auto measuredSignal = applyVariableDelay(referenceSignal, directDelayCurve);
    measuredSignal = applyFir(measuredSignal, {0.62f, 0.22f, 0.11f, 0.05f});
    measuredSignal = applyAllPassSections(measuredSignal, {{0.22f, 980.0f}, {0.12f, 2200.0f}}, sampleRate);
    measuredSignal = applyGainEnvelope(measuredSignal, sampleRate, 0.80f, 0.02f, 0.11);
    measuredSignal = mixDeterministicNoise(measuredSignal, 0.001f);
    measuredSignal = normalizePeak(measuredSignal, 0.69f);

    alignedOnlyPlugin.analysisThresholdParameter->store(-62.0f, std::memory_order_relaxed);
    assistedPlugin.analysisThresholdParameter->store(-62.0f, std::memory_order_relaxed);
    assistedPlugin.minimumConfidenceParameter->store(0.05f, std::memory_order_relaxed);
    assistedPlugin.phaseAssistModeParameter->store(2.0f, std::memory_order_relaxed);
    assistedPlugin.adaptiveFirEnabledParameter->store(1.0f, std::memory_order_relaxed);
    assistedPlugin.adaptiveFirModeParameter->store(1.0f, std::memory_order_relaxed);
    assistedPlugin.adaptiveFirMixParameter->store(0.70f, std::memory_order_relaxed);

    const auto alignedOnlyMetrics = runStereoProductionScenario(
        alignedOnlyPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180, &directDelayCurve);
    const auto assistedMetrics = runStereoProductionScenario(
        assistedPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180, &directDelayCurve);

    CHECK(assistedMetrics.averagePostCorrelation > 0.98f);
    CHECK(assistedMetrics.averagePostCorrelation >= alignedOnlyMetrics.averagePostCorrelation - 0.01f);
    CHECK(assistedMetrics.averageGainMatchedDifference <= alignedOnlyMetrics.averageGainMatchedDifference * 1.05f);
    CHECK(assistedMetrics.averageResidualSkewSamples <= alignedOnlyMetrics.averageResidualSkewSamples * 1.10f);

    const auto adaptiveSettled = assistedPlugin.getUiState().adaptiveFirSettledProgress;
    const auto learningProgress = assistedPlugin.getUiState().adaptiveFirLearningProgress;
    const auto phaseStrength = assistedPlugin.getUiState().phaseAssistAverageStrength;
    const auto phaseBefore = assistedPlugin.getUiState().phaseAssistAverageBeforeCorrelation;
    const auto phaseAfter = assistedPlugin.getUiState().phaseAssistAverageAfterCorrelation;
    const auto adaptiveBefore = assistedPlugin.getUiState().adaptiveFirBeforeCorrelation;
    const auto adaptiveAfter = assistedPlugin.getUiState().adaptiveFirAfterCorrelation;

    CHECK(adaptiveSettled >= 0.0f);
    CHECK(adaptiveSettled <= 1.0f);
    CHECK(learningProgress >= 0.0f);
    CHECK(learningProgress <= 1.0f);
    CHECK(phaseStrength >= 0.0f);
    CHECK(phaseStrength <= 1.0f);
    CHECK(phaseAfter >= phaseBefore - 0.01f);
    CHECK(adaptiveAfter >= adaptiveBefore - 0.01f);
}

TEST_CASE("production-style level mismatch still locks and aligns a much quieter measured path")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess bypassPlugin;
    didi_compensator::testing::ProcessorAccess compensatedPlugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 320;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySpeech = createSpeechLikeSignal(totalSamples, sampleRate);
    const auto referenceSignal = normalizePeak(
        applyGainEnvelope(applyFir(drySpeech, {0.87f, 0.13f, -0.03f}), sampleRate, 0.97f, 0.02f, 0.18), 0.72f);

    const auto directDelayCurve = createDelayCurve(totalSamples, sampleRate, 46.0f, 46.0f, 0.6f, 0.10);
    auto measuredSignal = applyVariableDelay(drySpeech, directDelayCurve);
    measuredSignal = applyFir(measuredSignal, {0.48f, 0.27f, 0.16f, 0.09f});
    measuredSignal = addReflections(measuredSignal, {{16, 0.10f}, {39, 0.05f}});
    measuredSignal = applyGainEnvelope(measuredSignal, sampleRate, 0.33f, 0.04f, 0.23);
    measuredSignal = mixDeterministicNoise(measuredSignal, 0.0045f);
    measuredSignal = normalizePeak(measuredSignal, 0.24f);

    bypassPlugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    bypassPlugin.analysisThresholdParameter->store(-76.0f, std::memory_order_relaxed);
    compensatedPlugin.compensationEnabledParameter->store(1.0f, std::memory_order_relaxed);
    compensatedPlugin.analysisThresholdParameter->store(-76.0f, std::memory_order_relaxed);

    const auto bypassMetrics = runStereoProductionScenario(
        bypassPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180, &directDelayCurve);
    const auto compensatedMetrics = runStereoProductionScenario(
        compensatedPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180, &directDelayCurve);

    CHECK(compensatedMetrics.averagePostCorrelation > bypassMetrics.averagePostCorrelation + 0.18f);
    CHECK(compensatedMetrics.averageResidualSkewSamples < bypassMetrics.averageResidualSkewSamples * 0.50f);
    CHECK(compensatedMetrics.averageDelayTrackingErrorSamples < 8.0f);
    CHECK(compensatedMetrics.lockedBlockRatio > 0.75f);
}

TEST_CASE("short speech gaps keep the last good delay and reacquire when dialogue returns")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 240;
    const auto totalSamples = totalBlocks * samplesPerBlock;
    constexpr int gapStartBlock = 120;
    constexpr int gapBlockCount = 8;

    auto referenceSignal = normalizePeak(
        applyGainEnvelope(createSpeechLikeSignal(totalSamples, sampleRate), sampleRate, 0.92f, 0.03f, 0.19), 0.70f);
    const auto directDelayCurve = createDelayCurve(totalSamples, sampleRate, 52.0f, 52.0f, 0.5f, 0.08);
    auto measuredSignal = applyVariableDelay(referenceSignal, directDelayCurve);
    measuredSignal = applyGainEnvelope(measuredSignal, sampleRate, 0.81f, 0.02f, 0.11);
    measuredSignal = normalizePeak(measuredSignal, 0.63f);

    silenceBlockRange(referenceSignal, samplesPerBlock, gapStartBlock, gapBlockCount);
    silenceBlockRange(measuredSignal, samplesPerBlock, gapStartBlock, gapBlockCount);

    plugin.analysisThresholdParameter->store(-60.0f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(2, 2, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(2, samplesPerBlock);
    juce::MidiBuffer midi;

    auto delayBeforeGap = 0.0f;
    auto minimumDelayDuringGap = std::numeric_limits<float>::max();
    auto delayAfterGap = 0.0f;
    auto sawEstimateReturn = false;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * samplesPerBlock);
        plugin.processBlock(buffer, midi);

        const auto& uiState = plugin.getUiState();
        const auto appliedDelay = uiState.channels[0].appliedDelaySamples;

        if(block == gapStartBlock - 1) {
            delayBeforeGap = appliedDelay;
        }

        if(block >= gapStartBlock && block < (gapStartBlock + gapBlockCount)) {
            minimumDelayDuringGap = std::min(minimumDelayDuringGap, appliedDelay);
        }

        if(block >= (gapStartBlock + gapBlockCount + 12)) {
            delayAfterGap = appliedDelay;
            sawEstimateReturn = sawEstimateReturn || uiState.channels[1].estimateAccepted;
        }
    }

    CHECK(delayBeforeGap > 45.0f);
    CHECK(minimumDelayDuringGap > delayBeforeGap * 0.85f);
    CHECK(sawEstimateReturn);
    CHECK(delayAfterGap == doctest::Approx(52.0f).epsilon(0.15f));
}

TEST_CASE("different dominant speakers retain stable bleed timing without becoming a strong match")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess bypassPlugin;
    didi_compensator::testing::ProcessorAccess compensatedPlugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 320;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto speakerA =
        applyRepeatingBlockPattern(createSpeechLikeSignalVariant(totalSamples, sampleRate, 0),
                                   samplesPerBlock,
                                   {1.0f, 1.0f, 1.0f, 1.0f, 0.05f, 0.05f, 0.05f, 0.05f, 0.60f, 0.60f, 0.02f, 0.02f});
    const auto speakerB =
        applyRepeatingBlockPattern(createSpeechLikeSignalVariant(totalSamples, sampleRate, 1),
                                   samplesPerBlock,
                                   {0.05f, 0.05f, 0.05f, 0.05f, 1.0f, 1.0f, 1.0f, 1.0f, 0.60f, 0.60f, 0.02f, 0.02f});

    const auto referenceOwn =
        applyVariableDelay(speakerA, createDelayCurve(totalSamples, sampleRate, 18.0f, 18.0f, 0.6f, 0.07));
    const auto referenceLeak =
        applyVariableDelay(speakerB, createDelayCurve(totalSamples, sampleRate, 66.0f, 66.0f, 1.1f, 0.09));
    auto referenceSignal = mixWeightedSignals({{&referenceOwn, 1.0f}, {&referenceLeak, 0.18f}});
    referenceSignal = applyFir(referenceSignal, {0.82f, 0.12f, 0.06f});
    referenceSignal = addReflections(referenceSignal, {{15, 0.05f}, {37, 0.03f}});
    referenceSignal = applyGainEnvelope(referenceSignal, sampleRate, 0.89f, 0.03f, 0.17);
    referenceSignal = mixDeterministicNoise(referenceSignal, 0.002f);
    referenceSignal = normalizePeak(referenceSignal, 0.71f);

    const auto measuredOwn =
        applyVariableDelay(speakerB, createDelayCurve(totalSamples, sampleRate, 24.0f, 24.0f, 0.8f, 0.08));
    const auto measuredLeak =
        applyVariableDelay(speakerA, createDelayCurve(totalSamples, sampleRate, 74.0f, 74.0f, 1.0f, 0.10));
    auto measuredSignal = mixWeightedSignals({{&measuredOwn, 1.0f}, {&measuredLeak, 0.16f}});
    measuredSignal = applyFir(measuredSignal, {0.58f, 0.23f, 0.12f, 0.07f});
    measuredSignal = addReflections(measuredSignal, {{18, 0.06f}, {41, 0.04f}});
    measuredSignal = applyGainEnvelope(measuredSignal, sampleRate, 0.78f, 0.04f, 0.21);
    measuredSignal = mixDeterministicNoise(measuredSignal, 0.003f);
    measuredSignal = normalizePeak(measuredSignal, 0.63f);

    bypassPlugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    bypassPlugin.analysisThresholdParameter->store(-72.0f, std::memory_order_relaxed);
    bypassPlugin.minimumConfidenceParameter->store(0.35f, std::memory_order_relaxed);

    compensatedPlugin.compensationEnabledParameter->store(1.0f, std::memory_order_relaxed);
    compensatedPlugin.analysisThresholdParameter->store(-72.0f, std::memory_order_relaxed);
    compensatedPlugin.minimumConfidenceParameter->store(0.35f, std::memory_order_relaxed);

    const auto bypassMetrics =
        runStereoProductionScenario(bypassPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180);
    const auto compensatedMetrics = runStereoProductionScenario(
        compensatedPlugin, referenceSignal, measuredSignal, sampleRate, samplesPerBlock, 180);

    CAPTURE(bypassMetrics.averagePostCorrelation);
    CAPTURE(compensatedMetrics.averagePostCorrelation);
    CAPTURE(bypassMetrics.averageResidualSkewSamples);
    CAPTURE(compensatedMetrics.averageResidualSkewSamples);
    CAPTURE(bypassMetrics.averageGainMatchedDifference);
    CAPTURE(compensatedMetrics.averageGainMatchedDifference);
    CAPTURE(compensatedMetrics.lockedBlockRatio);
    CAPTURE(compensatedMetrics.averageAddedDelaySamples);
    CAPTURE(compensatedMetrics.maxAppliedDelayStepSamples);

    CHECK(compensatedMetrics.averagePostCorrelation < 0.30f);
    // Do not require the old limitation to remain equally bad. Improvement is
    // welcome, but the different speakers must not trigger unrelated retiming.
    CHECK(compensatedMetrics.averagePostCorrelation >= bypassMetrics.averagePostCorrelation - 0.02f);
    CHECK(compensatedMetrics.averageGainMatchedDifference <= bypassMetrics.averageGainMatchedDifference * 1.05f);
    CHECK(compensatedMetrics.averageAddedDelaySamples == doctest::Approx(56.0f).epsilon(0.1f));
    CHECK(compensatedMetrics.averageResidualSkewSamples < 1.0f);
    CHECK(compensatedMetrics.maxAppliedDelayStepSamples < 1.0f);
}

TEST_CASE("shared boom with alternating speakers still supports separate lav alignment")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 360;
    const auto totalSamples = totalBlocks * samplesPerBlock;
    constexpr int evaluationStartBlock = 180;
    constexpr float expectedLavADelaySamples = 74.0f;
    constexpr float expectedLavBDelaySamples = 80.0f;

    const auto speakerA =
        applyRepeatingBlockPattern(createSpeechLikeSignalVariant(totalSamples, sampleRate, 0),
                                   samplesPerBlock,
                                   {1.0f, 1.0f, 1.0f, 1.0f, 0.03f, 0.03f, 0.03f, 0.03f, 0.58f, 0.58f, 0.05f, 0.05f});
    const auto speakerB =
        applyRepeatingBlockPattern(createSpeechLikeSignalVariant(totalSamples, sampleRate, 1),
                                   samplesPerBlock,
                                   {0.03f, 0.03f, 0.03f, 0.03f, 1.0f, 1.0f, 1.0f, 1.0f, 0.58f, 0.58f, 0.05f, 0.05f});

    const auto boomA =
        applyVariableDelay(speakerA, createDelayCurve(totalSamples, sampleRate, 88.0f, 88.0f, 0.0f, 0.1));
    const auto boomB =
        applyVariableDelay(speakerB, createDelayCurve(totalSamples, sampleRate, 98.0f, 98.0f, 0.0f, 0.1));
    const auto lavAOwn =
        applyVariableDelay(speakerA, createDelayCurve(totalSamples, sampleRate, 14.0f, 14.0f, 0.0f, 0.1));
    const auto lavABleed =
        applyVariableDelay(speakerB, createDelayCurve(totalSamples, sampleRate, 90.0f, 90.0f, 0.0f, 0.1));
    const auto lavBOwn =
        applyVariableDelay(speakerB, createDelayCurve(totalSamples, sampleRate, 18.0f, 18.0f, 0.0f, 0.1));
    const auto lavBBleed =
        applyVariableDelay(speakerA, createDelayCurve(totalSamples, sampleRate, 84.0f, 84.0f, 0.0f, 0.1));
    const auto plantA =
        applyVariableDelay(speakerA, createDelayCurve(totalSamples, sampleRate, 46.0f, 46.0f, 0.0f, 0.1));
    const auto plantB =
        applyVariableDelay(speakerB, createDelayCurve(totalSamples, sampleRate, 58.0f, 58.0f, 0.0f, 0.1));

    std::array<std::vector<float>, didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount> signals;
    signals[0] = mixWeightedSignals({{&boomA, 0.98f}, {&boomB, 0.93f}});
    signals[0] = applyFir(signals[0], {0.60f, 0.23f, 0.11f, 0.06f});
    signals[0] = addReflections(signals[0], {{22, 0.08f}, {49, 0.05f}});
    signals[0] = applyGainEnvelope(signals[0], sampleRate, 0.86f, 0.03f, 0.14);
    signals[0] = mixDeterministicNoise(signals[0], 0.002f);
    signals[0] = normalizePeak(signals[0], 0.72f);

    signals[1] = mixWeightedSignals({{&lavAOwn, 1.0f}, {&lavABleed, 0.11f}});
    signals[1] = applyFir(signals[1], {0.83f, 0.13f, 0.04f});
    signals[1] = applyGainEnvelope(signals[1], sampleRate, 0.89f, 0.03f, 0.19);
    signals[1] = mixDeterministicNoise(signals[1], 0.0015f);
    signals[1] = normalizePeak(signals[1], 0.67f);

    signals[2] = mixWeightedSignals({{&lavBOwn, 1.0f}, {&lavBBleed, 0.12f}});
    signals[2] = applyFir(signals[2], {0.80f, 0.15f, 0.05f});
    signals[2] = applyGainEnvelope(signals[2], sampleRate, 0.88f, 0.03f, 0.23);
    signals[2] = mixDeterministicNoise(signals[2], 0.0015f);
    signals[2] = normalizePeak(signals[2], 0.66f);

    signals[3] = mixWeightedSignals({{&plantA, 0.74f}, {&plantB, 0.70f}});
    signals[3] = applyFir(signals[3], {0.66f, 0.21f, 0.09f, 0.04f});
    signals[3] = addReflections(signals[3], {{18, 0.06f}, {43, 0.04f}});
    signals[3] = applyGainEnvelope(signals[3], sampleRate, 0.72f, 0.04f, 0.17);
    signals[3] = mixDeterministicNoise(signals[3], 0.002f);
    signals[3] = normalizePeak(signals[3], 0.58f);

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.analysisThresholdParameter->store(-72.0f, std::memory_order_relaxed);
    plugin.minimumConfidenceParameter->store(0.10f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(4, 4, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(4, samplesPerBlock);
    juce::MidiBuffer midi;

    auto lavASoloBlocks = 0;
    auto lavALockedBlocks = 0;
    auto lavADelaySamplesSum = 0.0f;
    auto lavADelayCount = 0;

    auto lavBSoloBlocks = 0;
    auto lavBLockedBlocks = 0;
    auto lavBDelaySamplesSum = 0.0f;
    auto lavBDelayCount = 0;

    auto postCorrelationBlocks = 0;
    auto averageWorstPostCorrelation = 0.0f;
    auto lavAPostCorrelationBlocks = 0;
    auto lavAPostCorrelationSum = 0.0f;
    auto lavBPostCorrelationBlocks = 0;
    auto lavBPostCorrelationSum = 0.0f;
    auto maxAppliedDelayStepSamples = 0.0f;
    std::array<float, didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount> previousApplied {};
    auto previousAppliedValid = false;

    for(int block = 0; block < totalBlocks; ++block) {
        writeQuadSignalBlock(buffer, signals, block * samplesPerBlock);
        plugin.processBlock(buffer, midi);

        if(block < evaluationStartBlock) {
            continue;
        }

        const auto& uiState = plugin.getUiState();
        if(uiState.postCorrelationAvailable) {
            averageWorstPostCorrelation += uiState.postCorrelation;
            ++postCorrelationBlocks;
        }

        for(int channel = 0; channel < 4; ++channel) {
            const auto appliedDelay = uiState.channels[static_cast<size_t>(channel)].appliedDelaySamples;
            if(previousAppliedValid) {
                maxAppliedDelayStepSamples = std::max(
                    maxAppliedDelayStepSamples, std::abs(appliedDelay - previousApplied[static_cast<size_t>(channel)]));
            }
            previousApplied[static_cast<size_t>(channel)] = appliedDelay;
        }
        previousAppliedValid = true;

        const auto cycleBlock = block % 12;
        if(cycleBlock >= 0 && cycleBlock <= 3) {
            ++lavASoloBlocks;
            if(uiState.channels[1].estimateAccepted) {
                ++lavALockedBlocks;
            }
            lavADelaySamplesSum += uiState.channels[1].appliedDelaySamples;
            ++lavADelayCount;
            if(uiState.channels[1].postCorrelationAvailable) {
                lavAPostCorrelationSum += uiState.channels[1].postCorrelation;
                ++lavAPostCorrelationBlocks;
            }
        } else if(cycleBlock >= 4 && cycleBlock <= 7) {
            ++lavBSoloBlocks;
            if(uiState.channels[2].estimateAccepted) {
                ++lavBLockedBlocks;
            }
            lavBDelaySamplesSum += uiState.channels[2].appliedDelaySamples;
            ++lavBDelayCount;
            if(uiState.channels[2].postCorrelationAvailable) {
                lavBPostCorrelationSum += uiState.channels[2].postCorrelation;
                ++lavBPostCorrelationBlocks;
            }
        }
    }

    REQUIRE(lavASoloBlocks > 0);
    REQUIRE(lavBSoloBlocks > 0);
    REQUIRE(lavADelayCount > 0);
    REQUIRE(lavBDelayCount > 0);
    REQUIRE(lavAPostCorrelationBlocks > 0);
    REQUIRE(lavBPostCorrelationBlocks > 0);

    const auto lavALockedRatio = static_cast<float>(lavALockedBlocks) / static_cast<float>(lavASoloBlocks);
    const auto lavBLockedRatio = static_cast<float>(lavBLockedBlocks) / static_cast<float>(lavBSoloBlocks);
    const auto averageLavADelaySamples = lavADelaySamplesSum / static_cast<float>(lavADelayCount);
    const auto averageLavBDelaySamples = lavBDelaySamplesSum / static_cast<float>(lavBDelayCount);
    const auto averageLavAPostCorrelation = lavAPostCorrelationSum / static_cast<float>(lavAPostCorrelationBlocks);
    const auto averageLavBPostCorrelation = lavBPostCorrelationSum / static_cast<float>(lavBPostCorrelationBlocks);
    if(postCorrelationBlocks > 0) {
        averageWorstPostCorrelation /= static_cast<float>(postCorrelationBlocks);
    }

    CAPTURE(lavALockedRatio);
    CAPTURE(lavBLockedRatio);
    CAPTURE(averageLavADelaySamples);
    CAPTURE(averageLavBDelaySamples);
    CAPTURE(averageLavAPostCorrelation);
    CAPTURE(averageLavBPostCorrelation);
    CAPTURE(averageWorstPostCorrelation);
    CAPTURE(maxAppliedDelayStepSamples);

    CHECK(lavALockedRatio > 0.55f);
    CHECK(lavBLockedRatio > 0.55f);
    CHECK(averageLavADelaySamples == doctest::Approx(expectedLavADelaySamples).epsilon(0.18f));
    CHECK(averageLavBDelaySamples == doctest::Approx(expectedLavBDelaySamples).epsilon(0.18f));
    CHECK(averageLavAPostCorrelation > 0.45f);
    CHECK(averageLavBPostCorrelation > 0.45f);
    CHECK(maxAppliedDelayStepSamples <= 43.0f);
}

TEST_CASE("production-style quad session aligns three measured paths against the reference")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;
    constexpr int totalBlocks = 320;
    const auto totalSamples = totalBlocks * samplesPerBlock;

    const auto drySpeech = createSpeechLikeSignal(totalSamples, sampleRate);

    std::array<std::vector<float>, didi_compensator::testing::ProcessorAccess::maximumSupportedChannelCount> signals;
    signals[0] = normalizePeak(
        applyGainEnvelope(applyFir(drySpeech, {0.86f, 0.14f, -0.03f}), sampleRate, 0.95f, 0.02f, 0.16), 0.72f);

    const auto delayCurve1 = createDelayCurve(totalSamples, sampleRate, 24.0f, 24.0f, 0.4f, 0.07);
    signals[1] = applyVariableDelay(drySpeech, delayCurve1);
    signals[1] = applyFir(signals[1], {0.57f, 0.24f, 0.12f, 0.07f});
    signals[1] = addReflections(signals[1], {{18, 0.08f}});
    signals[1] = applyGainEnvelope(signals[1], sampleRate, 0.74f, 0.03f, 0.19);
    signals[1] = mixDeterministicNoise(signals[1], 0.0025f);
    signals[1] = normalizePeak(signals[1], 0.66f);

    const auto delayCurve2 = createDelayCurve(totalSamples, sampleRate, 48.0f, 48.0f, 0.7f, 0.09);
    signals[2] = applyVariableDelay(drySpeech, delayCurve2);
    signals[2] = applyFir(signals[2], {0.51f, 0.26f, 0.15f, 0.08f});
    signals[2] = addReflections(signals[2], {{24, 0.10f}, {52, 0.04f}});
    signals[2] = applyGainEnvelope(signals[2], sampleRate, 0.63f, 0.04f, 0.23);
    signals[2] = mixDeterministicNoise(signals[2], 0.0035f);
    signals[2] = normalizePeak(signals[2], 0.60f);

    const auto delayCurve3 = createDelayCurve(totalSamples, sampleRate, 72.0f, 72.0f, 0.9f, 0.11);
    signals[3] = applyVariableDelay(drySpeech, delayCurve3);
    signals[3] = applyFir(signals[3], {0.46f, 0.28f, 0.16f, 0.10f});
    signals[3] = addReflections(signals[3], {{20, 0.12f}, {47, 0.07f}});
    signals[3] = applyGainEnvelope(signals[3], sampleRate, 0.56f, 0.05f, 0.29);
    signals[3] = mixDeterministicNoise(signals[3], 0.004f);
    signals[3] = normalizePeak(signals[3], 0.56f);

    plugin.analysisThresholdParameter->store(-72.0f, std::memory_order_relaxed);
    const auto metrics = runQuadProductionScenario(plugin, signals, sampleRate, samplesPerBlock, 180);

    CHECK(metrics.averageWorstPostCorrelation > 0.78f);
    CHECK(metrics.averageResidualSkewSamples < 6.0f);
    CHECK(metrics.allChannelsLockedRatio > 0.75f);
    CHECK(metrics.maxAppliedDelayStepSamples <= 43.0f);
    CHECK(plugin.delayHistory.targetDelaySamples[0] == doctest::Approx(72.0f).epsilon(0.20f));
    CHECK(plugin.delayHistory.targetDelaySamples[1] == doctest::Approx(48.0f).epsilon(0.20f));
    CHECK(plugin.delayHistory.targetDelaySamples[2] == doctest::Approx(24.0f).epsilon(0.20f));
    CHECK(plugin.delayHistory.targetDelaySamples[3] == doctest::Approx(0.0f).epsilon(0.20f));
}

TEST_CASE("createEditor constructs the dashboard safely")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    plugin.setPlayConfigDetails(2, 2, 48000.0, 512);
    plugin.prepareToPlay(48000.0, 512);

    auto editor = std::unique_ptr<didi_compensator::AudioPluginAudioProcessorEditor>(
        dynamic_cast<didi_compensator::AudioPluginAudioProcessorEditor*>(plugin.createEditor()));
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == 1100);
    CHECK(editor->getHeight() == 650);
    CHECK(findDescendantById(*editor, "editor-header") != nullptr);
    CHECK(findDescendantById(*editor, "controls-viewport") != nullptr);
    CHECK(findDescendantById(*editor, "analysis-panel") != nullptr);
    CHECK(findDescendantById(*editor, "overview-panel") != nullptr);
    CHECK(findDescendantById(*editor, "appearance-toggle") != nullptr);
    CHECK_FALSE(editor->isChannelAreaVerticallyScrollable());
}

TEST_CASE("createEditor keeps the fixed multichannel dashboard for quad layouts")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.setPlayConfigDetails(4, 4, 48000.0, 512);
    plugin.prepareToPlay(48000.0, 512);

    auto editor = std::unique_ptr<didi_compensator::AudioPluginAudioProcessorEditor>(
        dynamic_cast<didi_compensator::AudioPluginAudioProcessorEditor*>(plugin.createEditor()));
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == 1100);
    CHECK(editor->getHeight() == 650);
    CHECK(findDescendantById(*editor, "editor-header") != nullptr);
    CHECK(findDescendantById(*editor, "appearance-toggle") != nullptr);
    CHECK(editor->isChannelAreaVerticallyScrollable());
}

TEST_CASE("createEditor keeps the channel area scrollable for eight-channel layouts")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess plugin;

    juce::AudioProcessor::BusesLayout eightChannelLayout;
    eightChannelLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(8));
    eightChannelLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(8));

    REQUIRE(plugin.setBusesLayout(eightChannelLayout));
    plugin.setPlayConfigDetails(8, 8, 48000.0, 512);
    plugin.prepareToPlay(48000.0, 512);

    auto editor = std::unique_ptr<didi_compensator::AudioPluginAudioProcessorEditor>(
        dynamic_cast<didi_compensator::AudioPluginAudioProcessorEditor*>(plugin.createEditor()));
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == 1100);
    CHECK(editor->getHeight() == 650);
    CHECK(findDescendantById(*editor, "editor-header") != nullptr);
    CHECK(findDescendantById(*editor, "appearance-toggle") != nullptr);
    CHECK(editor->isChannelAreaVerticallyScrollable());
}
} //namespace
