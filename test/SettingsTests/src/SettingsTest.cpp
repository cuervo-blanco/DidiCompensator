#include <doctest/doctest.h>
#include "DidiCompensate/Settings.h"

using namespace audio_settings;

class MockAudioDeviceHandler : public audio_plugin::AudioDeviceHandler {
public:
    MockAudioDeviceHandler()
        : audio_plugin::AudioDeviceHandler(nullptr) {}

    juce::StringArray getDeviceList() override {
        return { "Device A", "Device B" };
    }

    juce::Array<int> getAvailableSampleRates() override {
        return { 44100, 48000 };
    }

    juce::Array<int> getAvailableBufferSizes() override {
        return { 256, 512, 1024 };
    }

    int getInputDeviceIndex() override {
        return 0;
    }
    int getOutputDeviceIndex() override {
        return 1;
    }

    int getMaxInputChannelCount() override {
        return 2;
    }
    int getMaxOutputChannelCount() override {
        return 2;
    }
};

TEST_CASE("Settings Initialization") {
    audio_plugin::RingBuffer ringBuffer;
    MockAudioDeviceHandler handler;

    Settings settings(&ringBuffer, &handler, audio_settings::RuntimeMode::Plugin);

    CHECK(settings.inputChannels() == 2);
    CHECK(settings.outputChannels() == 2);
    CHECK(settings.channelsToAnalyze() == 2);

    CHECK(settings.compensationSettings().detectionThreshold == doctest::Approx(0.05f));
    CHECK(settings.bufferSettings().bufferSize == 512);
    CHECK(settings.bufferSettings().sampleRate == 44100);
}

TEST_CASE("Settings::setDefaultBufferSettings updates buffer size and sample rate") {
    audio_plugin::RingBuffer ringBuffer;
    MockAudioDeviceHandler handler;
    Settings settings(&ringBuffer, &handler, audio_settings::RuntimeMode::Plugin);

    settings.setDefaultBufferSettings(48000.0, 256);

    CHECK(settings.bufferSettings().sampleRate == 48000);
    CHECK(settings.bufferSettings().bufferSize == 256);
}

TEST_CASE("Settings::setDefaultResults initializes result arrays") {
    audio_plugin::RingBuffer ringBuffer;
    MockAudioDeviceHandler handler;
    Settings settings(&ringBuffer, &handler, audio_settings::RuntimeMode::Plugin);

    settings.setDefaultResults();

    auto& amp = settings.amplitudeResults();
    auto& track = settings.trackingResults();
    auto& corr = settings.correlationResults();

    CHECK(amp.instantaneousMaxAmplitude.size() >= 2);
    CHECK(track.activeDelaySamples.size() >= 2);
    CHECK(corr.correlationSums.size() >= 2);

    for(int i = 0; i < 2; ++i) {
        CHECK(amp.instantaneousMaxAmplitude[i] == doctest::Approx(settings.compensationSettings().detectionThreshold));
        CHECK(track.activeDelaySamples[i] == doctest::Approx(0));
        CHECK(corr.correlationSums[i] == doctest::Approx(0.0f));
    }
}

TEST_CASE("Settings::setDeviceConfig correctly populates device info") {
    audio_plugin::RingBuffer ringBuffer;
    MockAudioDeviceHandler handler;
    Settings settings(&ringBuffer, &handler, audio_settings::RuntimeMode::Standalone);

    std::shared_ptr<juce::AudioDeviceManager> dummyDeviceManager = nullptr;

    settings.setDeviceConfig(dummyDeviceManager);

    auto& config = settings.deviceConfig();
    CHECK(config.deviceManager == dummyDeviceManager);
    CHECK(config.availableAudioDevices.contains("Device A"));
    CHECK(config.inputDeviceIndex == 0);
    CHECK(config.outputDeviceIndex == 1);
}
