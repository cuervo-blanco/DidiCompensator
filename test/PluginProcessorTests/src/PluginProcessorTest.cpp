#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <DidiCompensate/PluginProcessor.h>
#include <DidiCompensate/Settings.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

TEST_CASE("AudioPluginAudioProcessor initializes correctly") {
    audio_plugin::AudioPluginAudioProcessor processor;

    CHECK(processor.getName() == JucePlugin_Name);
    CHECK(processor.getNumPrograms() == 1);
    CHECK(processor.getCurrentProgram() == 0);
    CHECK(processor.getTailLengthSeconds() == doctest::Approx(0.0));
}

TEST_CASE("AudioPluginAudioProcessor initializes audio devices correctly") {
    audio_plugin::AudioPluginAudioProcessor processor;
    auto& settings = processor.getSettings();

    CHECK(settings.deviceConfig().availableAudioDevices.size() > 0);
    CHECK(settings.bufferSettings().availableSampleRates.size() > 0);
    CHECK(settings.bufferSettings().availableBufferSizes.size() > 0);
}

TEST_CASE("prepareToPlay initializes buffers") {
    audio_plugin::AudioPluginAudioProcessor processor;
    auto& settings = processor.getSettings();

    processor.prepareToPlay(44100.0, 512);

    CHECK(settings.bufferSettings().bufferSize == 512);
    CHECK(settings.bufferSettings().sampleRate == 44100);
}

TEST_CASE("processBlock processes audio") {
    audio_plugin::AudioPluginAudioProcessor processor;
    processor.prepareToPlay(44100.0, 512);

    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();

    juce::MidiBuffer midiMessages;
    processor.processBlock(buffer, midiMessages);

    CHECK(buffer.getNumChannels() == 2);
    CHECK(buffer.getNumSamples() == 512);
}

TEST_CASE("Bus layout validation") {
    audio_plugin::AudioPluginAudioProcessor processor;

    juce::AudioProcessor::BusesLayout stereoLayout;
    stereoLayout.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoLayout.outputBuses.add(juce::AudioChannelSet::stereo());

    CHECK(processor.isBusesLayoutSupported(stereoLayout) == true);
}

TEST_CASE("processBlock applies delay compensation") {
    audio_plugin::AudioPluginAudioProcessor processor;
    auto& settings = processor.getSettings();
    processor.prepareToPlay(44100.0, 512);

    settings.compensationSettings().compensationActive = true;
    settings.trackingResults().activeDelaySamples.set(0, 30);
    settings.trackingResults().previousDelaySamples.set(0, 10);

    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();

    juce::MidiBuffer midiMessages;
    processor.processBlock(buffer, midiMessages);

    CHECK(settings.trackingResults().previousDelaySamples.getUnchecked(0) == 30);
}

TEST_CASE("State saving and loading") {
    audio_plugin::AudioPluginAudioProcessor processor;

    processor.getSettings().compensationSettings().compensationActive = true;
    processor.getSettings().trackingResults().activeDelaySamples.set(0, 30);
    processor.getSettings().trackingResults().previousDelaySamples.set(0, 20);

    juce::MemoryBlock stateData;
    processor.getStateInformation(stateData);

    CHECK(stateData.getSize() > 0);

    audio_plugin::AudioPluginAudioProcessor newProcessor;
    newProcessor.setStateInformation(stateData.getData(), (int) stateData.getSize());

    CHECK(newProcessor.getSettings().compensationSettings().compensationActive == true);
    CHECK(newProcessor.getSettings().trackingResults().activeDelaySamples.getUnchecked(0) == 30);
    CHECK(newProcessor.getSettings().trackingResults().previousDelaySamples.getUnchecked(0) == 20);
}
