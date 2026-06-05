#define UNIT_TESTING
#include <doctest/doctest.h>
#include <DidiCompensate/PluginEditor.h>
#include <DidiCompensate/PluginProcessor.h>

#include <cmath>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace {
const auto EPS = 0.01f;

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

int findPeakIndex(const juce::AudioBuffer<float>& buffer, int channel)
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

float computeRms(const juce::AudioBuffer<float>& buffer, int channel)
{
    double sumSquares = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto value = buffer.getSample(channel, sample);
        sumSquares += static_cast<double>(value) * static_cast<double>(value);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(buffer.getNumSamples())));
}

float computeRmsDifference(const juce::AudioBuffer<float>& buffer, int firstChannel, int secondChannel)
{
    double sumSquares = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto diff = buffer.getSample(firstChannel, sample) - buffer.getSample(secondChannel, sample);
        sumSquares += static_cast<double>(diff) * static_cast<double>(diff);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(buffer.getNumSamples())));
}

std::vector<float> createDeterministicNoise(int totalSamples)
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

std::vector<float> createDelayedSignal(const std::vector<float>& sourceSignal, int delaySamples)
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

std::vector<float> applyFir(const std::vector<float>& sourceSignal, std::initializer_list<float> coefficients)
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

float makeAllPassCoefficient(float phaseLagRadians, float centerFrequencyHz, double sampleRate)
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

std::vector<float> applyAllPassSections(const std::vector<float>& sourceSignal,
                                        std::initializer_list<std::pair<float, float>> sections,
                                        double sampleRate)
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

std::vector<float> createPhaseSkewedDelayedSignal(const std::vector<float>& referenceSignal,
                                                  int delaySamples,
                                                  double sampleRate,
                                                  std::initializer_list<std::pair<float, float>> sections)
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
    didi_compensate::AudioPluginAudioProcessor plugin;
    CHECK(plugin.compensationEnabledParameter->load(std::memory_order_relaxed) == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(plugin.referenceChannelParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.analysisThresholdParameter->load(std::memory_order_relaxed) == doctest::Approx(0.02f).epsilon(EPS));
    CHECK(plugin.minimumConfidenceParameter->load(std::memory_order_relaxed) == doctest::Approx(0.10f).epsilon(EPS));
    CHECK(plugin.analysisWindowParameter->load(std::memory_order_relaxed) == doctest::Approx(3.0f).epsilon(EPS));
    CHECK(plugin.framesPerSecondParameter->load(std::memory_order_relaxed) == doctest::Approx(1.0f).epsilon(EPS));
    for(int channel = 0; channel < didi_compensate::AudioPluginAudioProcessor::maximumSupportedChannelCount;
        ++channel) {
        REQUIRE(plugin.invertChannelPolarityParameters[static_cast<size_t>(channel)] != nullptr);
        CHECK(plugin.invertChannelPolarityParameters[static_cast<size_t>(channel)]->load(std::memory_order_relaxed)
              == doctest::Approx(0.0f).epsilon(EPS));
    }
    CHECK(plugin.phaseAssistModeParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirEnabledParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirModeParameter->load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(plugin.adaptiveFirMixParameter->load(std::memory_order_relaxed) == doctest::Approx(0.35f).epsilon(EPS));
}

TEST_CASE("processor supports stereo and quad layouts but rejects three-channel layouts")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

    juce::AudioProcessor::BusesLayout stereoLayout;
    stereoLayout.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoLayout.outputBuses.add(juce::AudioChannelSet::stereo());

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    juce::AudioProcessor::BusesLayout threeChannelLayout;
    threeChannelLayout.inputBuses.add(juce::AudioChannelSet::discreteChannels(3));
    threeChannelLayout.outputBuses.add(juce::AudioChannelSet::discreteChannels(3));

    CHECK(plugin.isBusesLayoutSupported(stereoLayout));
    CHECK(plugin.isBusesLayoutSupported(quadLayout));
    CHECK_FALSE(plugin.isBusesLayoutSupported(threeChannelLayout));
}

TEST_CASE("prepareToPlay initializes GCC-PHAT analysis and delay line state")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;
    auto samplesPerBlock = 512;
    plugin.prepareToPlay(48000.0, samplesPerBlock);

    auto* activeChannels = plugin.delayEstimator.getActiveChannelsForAnalysis();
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
    CHECK(plugin.delayLine.internalBuffer.getNumSamples() == expectedDelay);
    CHECK(plugin.delayLine.internalBuffer.getNumChannels() == totalNumInputChannels);
}

TEST_CASE("prepareToPlay initializes all four channels for quad layouts")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;
    const auto samplesPerBlock = 256;
    const auto sampleRate = 48000.0;

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    auto* activeChannels = plugin.delayEstimator.getActiveChannelsForAnalysis();
    CHECK(plugin.inputChannelCount == 4);
    CHECK(plugin.delayHistory.targetDelaySamples.size() == 4);
    CHECK(plugin.delayHistory.appliedDelaySamples.size() == 4);
    CHECK(plugin.getUiState().inputChannelCount.load(std::memory_order_relaxed) == 4);

    for(int channel = 0; channel < 4; ++channel) {
        CHECK(activeChannels->getReference(channel));
        CHECK(plugin.delayHistory.targetDelaySamples[channel] == doctest::Approx(0.0f).epsilon(EPS));
        CHECK(plugin.delayHistory.appliedDelaySamples[channel] == doctest::Approx(0.0f).epsilon(EPS));
    }
}

TEST_CASE("prepareToPlay maps the selected analysis window to compensation range")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;
    const auto sampleRate = 48000.0;
    const auto samplesPerBlock = 128;

    plugin.analysisWindowParameter->store(1.0f, std::memory_order_relaxed);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    CHECK(plugin.analysisWindowSize == 1024);
    CHECK(plugin.maxDelaySamples == 512);

    plugin.analysisWindowParameter->store(0.0f, std::memory_order_relaxed);
    juce::AudioBuffer<float> buffer(2, samplesPerBlock);
    fillRamp(buffer);
    juce::MidiBuffer midi;
    plugin.processBlock(buffer, midi);

    CHECK(plugin.analysisWindowSize == 512);
    CHECK(plugin.maxDelaySamples == 256);
    CHECK(plugin.getUiState().analysisWindowSamples.load(std::memory_order_relaxed) == 512);
    CHECK(plugin.getUiState().maxDelaySamples.load(std::memory_order_relaxed) == 256);
}

TEST_CASE("plugin state round-trips through JSON serialization")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor sourcePlugin;
    sourcePlugin.compensationEnabledParameter->store(0.0f, std::memory_order_relaxed);
    sourcePlugin.referenceChannelParameter->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.analysisThresholdParameter->store(0.083f, std::memory_order_relaxed);
    sourcePlugin.minimumConfidenceParameter->store(0.64f, std::memory_order_relaxed);
    sourcePlugin.analysisWindowParameter->store(2.0f, std::memory_order_relaxed);
    sourcePlugin.framesPerSecondParameter->store(3.0f, std::memory_order_relaxed);
    sourcePlugin.invertChannelPolarityParameters[1]->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.invertChannelPolarityParameters[3]->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.phaseAssistModeParameter->store(2.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirEnabledParameter->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirModeParameter->store(1.0f, std::memory_order_relaxed);
    sourcePlugin.adaptiveFirMixParameter->store(0.62f, std::memory_order_relaxed);

    juce::MemoryBlock stateData;
    sourcePlugin.getStateInformation(stateData);

    juce::var parsedState;
    const auto parseResult = juce::JSON::parse(
        juce::String::fromUTF8(static_cast<const char*>(stateData.getData()), (int) stateData.getSize()), parsedState);
    CHECK(parseResult.wasOk());
    CHECK(parsedState.isObject());
    CHECK(parsedState.getDynamicObject()->hasProperty("pluginName"));
    CHECK(parsedState.getDynamicObject()->hasProperty("analysisWindowIndex"));
    CHECK_FALSE(parsedState.getDynamicObject()->hasProperty("focusChannel"));
    CHECK(parsedState.getDynamicObject()->hasProperty("invertChannel2Polarity"));
    CHECK(parsedState.getDynamicObject()->hasProperty("invertChannel4Polarity"));
    CHECK_FALSE(parsedState.getDynamicObject()->hasProperty("invertMeasuredPolarity"));
    CHECK_FALSE(parsedState.getDynamicObject()->hasProperty("reverbRobust"));
    CHECK(parsedState.getDynamicObject()->hasProperty("phaseAssistModeIndex"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirEnabled"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirModeIndex"));
    CHECK(parsedState.getDynamicObject()->hasProperty("adaptiveFirMix"));

    didi_compensate::AudioPluginAudioProcessor restoredPlugin;
    restoredPlugin.setStateInformation(stateData.getData(), (int) stateData.getSize());

    CHECK(restoredPlugin.compensationEnabledParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.0f).epsilon(EPS));
    CHECK(restoredPlugin.referenceChannelParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.analysisThresholdParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.083f).epsilon(EPS));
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
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirMixParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.62f).epsilon(EPS));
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

    juce::MemoryBlock stateData;
    juce::MemoryOutputStream output(stateData, true);
    juce::JSON::writeToStream(output, juce::var(legacyState.get()));

    didi_compensate::AudioPluginAudioProcessor restoredPlugin;
    restoredPlugin.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));

    CHECK(restoredPlugin.analysisThresholdParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.04f).epsilon(EPS));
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
}

TEST_CASE("plugin state still restores from legacy XML")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor sourcePlugin;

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

    juce::MemoryBlock legacyStateData;
    if(auto xmlState = legacyState.createXml()) {
        juce::AudioProcessor::copyXmlToBinary(*xmlState, legacyStateData);
    }

    REQUIRE(legacyStateData.getSize() > 0);

    didi_compensate::AudioPluginAudioProcessor restoredPlugin;
    restoredPlugin.setStateInformation(legacyStateData.getData(), (int) legacyStateData.getSize());

    CHECK(restoredPlugin.compensationEnabledParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.referenceChannelParameter->load(std::memory_order_relaxed)
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.analysisThresholdParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.051f).epsilon(EPS));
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
          == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(restoredPlugin.adaptiveFirMixParameter->load(std::memory_order_relaxed)
          == doctest::Approx(0.57f).epsilon(EPS));
}

TEST_CASE("processBlock preserves the dry input when compensation is disabled")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
}

TEST_CASE("ui state keeps output skew separate from added delay")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    CHECK(uiState.alignmentErrorSamples.load(std::memory_order_relaxed) > 11.5f);
    CHECK(uiState.maximumAppliedDelaySamples.load(std::memory_order_relaxed) == doctest::Approx(0.0f).epsilon(EPS));

    plugin.compensationEnabledParameter->store(1.0f, std::memory_order_relaxed);
    for(int pass = 0; pass < 4; ++pass) {
        writeImpulsePair(buffer, 32, 44);
        plugin.processBlock(buffer, midi);
    }

    CHECK(uiState.maximumAppliedDelaySamples.load(std::memory_order_relaxed) > 11.5f);
    CHECK(uiState.alignmentErrorSamples.load(std::memory_order_relaxed) < 0.5f);
}

TEST_CASE("processBlock learns delay and aligns the reference channel when target is late")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    didi_compensate::AudioPluginAudioProcessor plugin;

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

TEST_CASE("processBlock compensates a long delayed impulse train")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    CHECK(uiState.postCorrelationAvailable.load(std::memory_order_relaxed));
    CHECK(uiState.postCorrelation.load(std::memory_order_relaxed) > 0.9f);
}

TEST_CASE("processor flags likely inverse polarity and can flip the measured path")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    CHECK(uiState.channels[1].potentialPolarityInversion.load(std::memory_order_relaxed));
    CHECK(uiState.channels[1].polarityCorrelation.load(std::memory_order_relaxed) < -0.8f);

    plugin.invertChannelPolarityParameters[1]->store(1.0f, std::memory_order_relaxed);
    writeImpulsePair(buffer, 32, 44, -1.0f);
    plugin.processBlock(buffer, midi);

    CHECK(buffer.getSample(0, 44) == doctest::Approx(1.0f).epsilon(EPS));
    CHECK(buffer.getSample(1, 44) == doctest::Approx(1.0f).epsilon(EPS));
}

TEST_CASE("processor can invert the reference channel in stereo")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    CHECK(plugin.getUiState().channels[0].polarityInvertEnabled.load(std::memory_order_relaxed));
}

TEST_CASE("processor can invert the measured channel in stereo with the per-channel toggle")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    CHECK(plugin.getUiState().channels[1].polarityInvertEnabled.load(std::memory_order_relaxed));
}

TEST_CASE("stereo editor exposes enabled polarity toggles for both active channels")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

    const int channels = 2;
    const int samplesPerBlock = 64;
    const auto sampleRate = 48000.0;

    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    auto editor = std::unique_ptr<didi_compensate::AudioPluginAudioProcessorEditor>(
        dynamic_cast<didi_compensate::AudioPluginAudioProcessorEditor*>(plugin.createEditor()));
    REQUIRE(editor != nullptr);
    CHECK(editor->isPolarityToggleVisibleForChannel(0));
    CHECK(editor->isPolarityToggleVisibleForChannel(1));
    CHECK(editor->isPolarityToggleEnabledForChannel(0));
    CHECK(editor->isPolarityToggleEnabledForChannel(1));
    CHECK_FALSE(editor->isPolarityToggleVisibleForChannel(2));
    CHECK_FALSE(editor->isPolarityToggleVisibleForChannel(3));
}

TEST_CASE("robust delay tracking holds the direct-path delay when wet reflections get stronger")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    didi_compensate::AudioPluginAudioProcessor pluginWithoutAssist;
    didi_compensate::AudioPluginAudioProcessor pluginWithAssist;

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
            accumulatedCorrelationWithoutAssist +=
                pluginWithoutAssist.getUiState().postCorrelation.load(std::memory_order_relaxed);
            accumulatedCorrelationWithAssist +=
                pluginWithAssist.getUiState().postCorrelation.load(std::memory_order_relaxed);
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

    CHECK(pluginWithAssist.getUiState().phaseAssistModeIndex.load(std::memory_order_relaxed) == 1);
    CHECK(pluginWithAssist.delayHistory.targetDelaySamples[0] > 90.0f);
    CHECK(averageDifferenceWithAssist <= averageDifferenceWithoutAssist + 0.005f);
    CHECK(averageCorrelationWithAssist >= averageCorrelationWithoutAssist - 0.01f);
}

TEST_CASE("cascade phase assist stays neutral when it cannot prove a better correction")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor pluginWithoutAssist;
    didi_compensate::AudioPluginAudioProcessor pluginWithAssist;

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
            accumulatedCorrelationWithoutAssist +=
                pluginWithoutAssist.getUiState().postCorrelation.load(std::memory_order_relaxed);
            accumulatedCorrelationWithAssist +=
                pluginWithAssist.getUiState().postCorrelation.load(std::memory_order_relaxed);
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

    CHECK(pluginWithAssist.getUiState().phaseAssistModeIndex.load(std::memory_order_relaxed) == 2);
    CHECK(pluginWithAssist.delayHistory.targetDelaySamples[0] > 75.0f);
    CHECK(averageDifferenceWithAssist <= averageDifferenceWithoutAssist + 0.005f);
    CHECK(averageCorrelationWithAssist >= averageCorrelationWithoutAssist - 0.01f);
}

TEST_CASE("adaptive FIR learn mode improves a mild reference tone mismatch")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor pluginWithoutAdaptive;
    didi_compensate::AudioPluginAudioProcessor pluginWithAdaptive;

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
    pluginWithAdaptive.adaptiveFirModeParameter->store(0.0f, std::memory_order_relaxed);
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
            accumulatedCorrelationWithoutAdaptive +=
                pluginWithoutAdaptive.getUiState().postCorrelation.load(std::memory_order_relaxed);
            accumulatedCorrelationWithAdaptive +=
                pluginWithAdaptive.getUiState().postCorrelation.load(std::memory_order_relaxed);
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

    CHECK(pluginWithAdaptive.getUiState().adaptiveFirEnabled.load(std::memory_order_relaxed));
    CHECK(pluginWithAdaptive.getUiState().adaptiveFirActive.load(std::memory_order_relaxed));
    CHECK(pluginWithAdaptive.getUiState().adaptiveFirLearning.load(std::memory_order_relaxed));
    CHECK(averageDifferenceWithAdaptive < averageDifferenceWithoutAdaptive - 0.01f);
    CHECK(averageCorrelationWithAdaptive > averageCorrelationWithoutAdaptive + 0.01f);
}

TEST_CASE("adaptive FIR learn mode freezes immediately on low-level sections")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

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
    plugin.adaptiveFirModeParameter->store(0.0f, std::memory_order_relaxed);
    plugin.adaptiveFirMixParameter->store(0.8f, std::memory_order_relaxed);
    plugin.setPlayConfigDetails(channels, channels, sampleRate, samplesPerBlock);
    plugin.prepareToPlay(sampleRate, samplesPerBlock);

    juce::AudioBuffer<float> buffer(channels, samplesPerBlock);
    juce::MidiBuffer midi;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * samplesPerBlock);
        plugin.processBlock(buffer, midi);
    }

    CHECK(plugin.getUiState().adaptiveFirLearning.load(std::memory_order_relaxed));
    CHECK(plugin.getUiState().adaptiveFirGateOpen.load(std::memory_order_relaxed));

    for(int block = 0; block < 12; ++block) {
        buffer.clear();
        plugin.processBlock(buffer, midi);
    }

    CHECK(! plugin.getUiState().adaptiveFirLearning.load(std::memory_order_relaxed));
    CHECK(! plugin.getUiState().adaptiveFirGateOpen.load(std::memory_order_relaxed));
    CHECK(plugin.getUiState().adaptiveFirActive.load(std::memory_order_relaxed));
}

TEST_CASE("createEditor constructs the dashboard safely")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

    plugin.setPlayConfigDetails(2, 2, 48000.0, 512);
    plugin.prepareToPlay(48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor(plugin.createEditor());
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == 980);
    CHECK(editor->getHeight() == 780);
}

TEST_CASE("createEditor expands for quad layouts")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensate::AudioPluginAudioProcessor plugin;

    juce::AudioProcessor::BusesLayout quadLayout;
    quadLayout.inputBuses.add(juce::AudioChannelSet::quadraphonic());
    quadLayout.outputBuses.add(juce::AudioChannelSet::quadraphonic());

    REQUIRE(plugin.setBusesLayout(quadLayout));
    plugin.setPlayConfigDetails(4, 4, 48000.0, 512);
    plugin.prepareToPlay(48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor(plugin.createEditor());
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == 1160);
    CHECK(editor->getHeight() == 900);
}
} //namespace
