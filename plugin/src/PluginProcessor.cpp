#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/Utilities/FrameConfig.h"
#include "DidiCompensate/Settings.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace audio_plugin {
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioProcessor(
        BusesProperties()
#if ! JucePlugin_IsMidiEffect
    #if ! JucePlugin_IsSynth
            .withInput("Input", juce::AudioChannelSet::stereo(), true)
    #endif
            .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
            ),
        #if JucePlugin_Build_Standalone
            deviceManager(std::make_shared<juce::AudioDeviceManager>()),
        #else
            deviceManager(nullptr),
        #endif
            ringBuffer(),
            audioDeviceHandler(deviceManager),
        #if JucePlugin_Build_Standalone
            didiSettings(&ringBuffer, &audioDeviceHandler, audio_settings::RuntimeMode::Standalone)
        #else
            didiSettings(&ringBuffer, &audioDeviceHandler, audio_settings::RuntimeMode::Plugin)
        #endif
{

    #if JucePlugin_Build_Standalone
        IOSetup initialSetup = {
            didiSettings.inputChannels(),
            didiSettings.outputChannels()
        };
        audioDeviceHandler.initialize(initialSetup);
        didiSettings.setDeviceConfig(deviceManager);
    #endif
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor() {
    ringBuffer.deallocateBuffer();
}

const juce::String AudioPluginAudioProcessor::getName() const {
    return JucePlugin_Name;
}

bool AudioPluginAudioProcessor::acceptsMidi() const {
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool AudioPluginAudioProcessor::producesMidi() const {
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool AudioPluginAudioProcessor::isMidiEffect() const {
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double AudioPluginAudioProcessor::getTailLengthSeconds() const {
    return 0.0;
}

int AudioPluginAudioProcessor::getNumPrograms() {
    return 1;
}

int AudioPluginAudioProcessor::getCurrentProgram() {
    return 0;
}

void AudioPluginAudioProcessor::setCurrentProgram(int index) {
    juce::ignoreUnused(index);
}

const juce::String AudioPluginAudioProcessor::getProgramName(int index) {
    juce::ignoreUnused(index);
    return {};
}

void AudioPluginAudioProcessor::changeProgramName(int index,
                                                  const juce::String& newName) {
    juce::ignoreUnused(index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay(double sampleRate,
                                              int samplesPerBlock) {
  #if !JucePlugin_Build_Standalone
    didiSettings.setPluginAudioConfig(sampleRate,
                                      samplesPerBlock,
                                      getTotalNumInputChannels(),
                                      getTotalNumOutputChannels());
  #endif
    didiSettings.setDefaultResults();
    didiSettings.setDefaultBufferSettings(sampleRate, samplesPerBlock);

    delayProcessor.initialize(&didiSettings);
    DBG("Allocating Ring Buffer: Channels=" + juce::String(didiSettings.inputChannels()) + " Frames=65536");

    const auto numChannels = didiSettings.inputChannels();
    const auto ringBufferLength = static_cast<BlockSize>(juce::nextPowerOfTwo(samplesPerBlock * 16));

    ringBuffer.allocateBuffer(numChannels, ringBufferLength);
    lmsFilter.prepare(&didiSettings);
}

void AudioPluginAudioProcessor::releaseResources() {}

bool AudioPluginAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if(layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    #if ! JucePlugin_IsSynth
    if(layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    #endif

    return true;
#endif
}

void AudioPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midiMessages) {
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    DBG("Processing Block: Channels=" + juce::String(didiSettings.inputChannels()));

    // This is here to avoid people getting screaming feedback
    for(auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch) {
        buffer.clear(ch, 0, buffer.getNumSamples());
    }
    auto sizeOfBufferInFrames = static_cast<uint32_t>(buffer.getNumSamples());
    ringBuffer.writeAudioData(&buffer, sizeOfBufferInFrames);

    for (int ch = 0; ch < totalNumInputChannels; ++ch){
        auto rms = buffer.getRMSLevel(ch, 0, buffer.getNumSamples());
        inputLevels[static_cast<size_t>(ch)].store(rms);
    }

    processDelayCompensation(buffer);

    if(buffer.getNumChannels() > 1) {
        lmsFilter.processBlock(buffer);
    }

    for (int ch = 0; ch < totalNumOutputChannels; ++ch){
        auto rms = buffer.getRMSLevel(ch, 0, buffer.getNumSamples());
        outputLevels[static_cast<size_t>(ch)].store(rms);
    }

}

void AudioPluginAudioProcessor::processDelayCompensation(juce::AudioBuffer<float>& buffer) {
    if(! didiSettings.compensationSettings().compensationActive) {
        return;
    }
    for(int ch = 0; ch < didiSettings.inputChannels(); ++ch) {
        processChannelCompensation(buffer, ch);
    }
    delayProcessor.analyzeAudioChannels();
}

void AudioPluginAudioProcessor::processChannelCompensation(juce::AudioBuffer<float>& buffer, int channel) {
    auto [newDelayOffset, oldDelayOffset] = getChannelDelays(channel);
    auto frameSample1 = createSampleFrame(channel, oldDelayOffset);
    auto frameSample2 = createSampleFrame(channel, newDelayOffset);

    if(shouldApplyCrossFade(oldDelayOffset, newDelayOffset)) {
        buffer.clear(channel, START_OFFSET, buffer.getNumSamples());
        applyCrossFade(frameSample1, frameSample2, buffer);
        didiSettings.trackingResults().previousDelaySamples.set(channel, static_cast<int>(newDelayOffset));
    } else {
        auto frameSample3 = createSampleFrame(channel);
        applyStandardRead(frameSample1, frameSample3, buffer);
    }
}

std::pair<int64_t, int64_t> AudioPluginAudioProcessor::getChannelDelays(int ch) {
    auto newDelayOffset = didiSettings.trackingResults().activeDelaySamples.getUnchecked(ch);
    auto oldDelayOffset = didiSettings.trackingResults().previousDelaySamples.getUnchecked(ch);
    return std::make_pair(static_cast<int64_t>(newDelayOffset), static_cast<int64_t>(oldDelayOffset));
}

bool AudioPluginAudioProcessor::shouldApplyCrossFade(int64_t oldDelayOffset, int64_t newDelayOffset) {
    return std::abs(newDelayOffset - oldDelayOffset) > DELAY_ADJUSTMENT_THRESHOLD;
}

void AudioPluginAudioProcessor::applyCrossFade(SampleFrame frameSample1,
                                               SampleFrame frameSample2,
                                               juce::AudioBuffer<float>& buffer) {
    auto blendFactor = didiSettings.compensationSettings().interpolationSamples;
    auto duration = static_cast<uint32_t>(buffer.getNumSamples());

    auto frameMap = createReadMap(frameSample1, frameSample2, duration, blendFactor);
    auto readFrame = createReadFrame(frameMap, std::nullopt, nullptr, &buffer);

    ringBuffer.readCrossFade(readFrame);
}

void AudioPluginAudioProcessor::applyStandardRead(SampleFrame frameSample1,
                                                  SampleFrame frameSample2,
                                                  juce::AudioBuffer<float>& buffer) {
    auto duration = static_cast<uint32_t>(buffer.getNumSamples());
    auto frameMap = createReadMap(frameSample1, frameSample2, duration);
    auto readFrame = createReadFrame(frameMap, std::nullopt, nullptr, &buffer);
    ringBuffer.readSingleChannelAudioData(readFrame);
}
bool AudioPluginAudioProcessor::hasEditor() const {
    return true;
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor() {
    return new audio_plugin::AudioPluginAudioProcessorEditor(*this);
}

void AudioPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::MemoryOutputStream stream(destData, true);

    stream.writeBool(didiSettings.compensationSettings().compensationActive);
    stream.writeInt(didiSettings.trackingResults().activeDelaySamples.size());

    for(int i = 0; i < didiSettings.trackingResults().activeDelaySamples.size(); ++i) {
        stream.writeInt(didiSettings.trackingResults().activeDelaySamples.getUnchecked(i));
        stream.writeInt(didiSettings.trackingResults().previousDelaySamples.getUnchecked(i));
    }
}

void AudioPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    juce::MemoryInputStream stream(data, static_cast<size_t>(sizeInBytes), false);

    didiSettings.compensationSettings().compensationActive = stream.readBool();

    int numChannels = stream.readInt();
    didiSettings.trackingResults().activeDelaySamples.resize(numChannels);
    didiSettings.trackingResults().previousDelaySamples.resize(numChannels);

    for(int i = 0; i < numChannels; ++i) {
        didiSettings.trackingResults().activeDelaySamples.set(i, stream.readInt());
        didiSettings.trackingResults().previousDelaySamples.set(i, stream.readInt());
    }
}

audio_settings::Settings& AudioPluginAudioProcessor::getSettings() {
    return didiSettings;
}

RingBuffer& AudioPluginAudioProcessor::getRingBuffer() {
    return ringBuffer;
}

std::shared_ptr<juce::AudioDeviceManager> AudioPluginAudioProcessor::getDeviceManager() {
    return deviceManager;
}

AudioDeviceHandler& AudioPluginAudioProcessor::getAudioDeviceHandler() {
    return audioDeviceHandler;
}

DelayProcessor& AudioPluginAudioProcessor::getDelayProcessor() {
    return delayProcessor;
}
} // namespace audio_plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new audio_plugin::AudioPluginAudioProcessor();
}
