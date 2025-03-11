#include "DidiCompensate/Settings.h"

Settings::Settings(RingBuffer* ringBufferSystem, AudioDeviceHandler* audioDeviceHandler)
  : didiCompensationSettings({ 0.05f, true, 0, 500, 0, 800, 4096 }),
    didiBufferSettings({ 512, 44100,{ 44100, 48000 }, { 256, 512, 1024 } }),
    didiInputChannels(2),
    didiOutputChannels(2),
    didiChannelsToAnalyze(2),
    didiDeviceHandler(audioDeviceHandler),
    didiRingBuffer(ringBufferSystem) {}

Settings::~Settings() {}

void Settings::setDefaultResults() {
  for(int ch = 0; ch < didiInputChannels; ch++) {
    trackingResults().activeDelaySamples.set(ch, 0);
    trackingResults().previousDelaySamples.set(ch, 0);

    amplitudeResults().instantaneousMaxAmplitude.set(ch, compensationSettings().detectionThreshold);
    amplitudeResults().globalMaxAmplitude.set(ch, compensationSettings().detectionThreshold);
    amplitudeResults().averageAmplitude.set(ch, 0.0f);

    correlationResults().correlationSums.set(ch, 0.0f);
  }
}

void Settings::setDefaultBufferSettings(double sampleRate, int samplesPerBlock) {
  bufferSettings().bufferSize = samplesPerBlock;
  bufferSettings().sampleRate = static_cast<int>(sampleRate);
}

void Settings::setDeviceConfig(juce::AudioDeviceManager& deviceManager) {
    initializeDeviceConfig(&deviceManager);
    initializeBufferSettings();
    updateDeviceIndices();
    validateChannelCounts();
}

void Settings::initializeDeviceConfig(juce::AudioDeviceManager* deviceManager) {
    deviceConfig().deviceManager = deviceManager;
    deviceConfig().availableAudioDevices = didiDeviceHandler->getDeviceList();

    if (deviceConfig().availableAudioDevices.isEmpty()) {
        DBG("No audio devices found!");
        deviceConfig().availableAudioDevices.add("No Device");
    }
}

void Settings::initializeBufferSettings() {
    bufferSettings().availableSampleRates = didiDeviceHandler->getAvailableSampleRates();
    bufferSettings().availableBufferSizes = didiDeviceHandler->getAvailableBufferSizes();
}

void Settings::updateDeviceIndices() {
    deviceConfig().inputDeviceIndex = didiDeviceHandler->getInputDeviceIndex();
    deviceConfig().outputDeviceIndex = didiDeviceHandler->getOutputDeviceIndex();
}

void Settings::validateChannelCounts() {
    auto maxInputs = didiDeviceHandler->getMaxInputChannelCount();
    if (maxInputs < didiInputChannels) {
        didiInputChannels = maxInputs;
        std::cout << "Number of inputs changed to: " << maxInputs << "\n";
    }

    auto maxOutputs = didiDeviceHandler->getMaxOutputChannelCount();
    if (maxOutputs < didiOutputChannels) {
        didiOutputChannels = maxOutputs;
        std::cout << "Number of outputs changed to: " << maxOutputs << "\n";
    }
}

DidiCompensate::DelayCompensationSettings& Settings::compensationSettings() {
  return didiCompensationSettings;
}

DidiCompensate::AudioBufferSettings& Settings::bufferSettings() {
  return didiBufferSettings;
}

DidiCompensate::AudioDeviceConfig& Settings::deviceConfig() {
  return didiDeviceConfig;
}

DidiCompensate::DelayAnalysisResults& Settings::analysisResults() {
  return didiAnalysisResults;
}

DidiCompensate::DelayAmplitudeResults& Settings::amplitudeResults() {
  return didiAnalysisResults.amplitudeResults;
}

DidiCompensate::DelayTrackingResults& Settings::trackingResults() {
  return didiAnalysisResults.trackingResults;
}

DidiCompensate::DelayCorrelationResults& Settings::correlationResults() {
  return didiAnalysisResults.correlationResults;
}

juce::Array<bool>& Settings::activeChannelsForAnalysis() {
  return didiAnalysisResults.activeChannelsForAnalysis;
}

int& Settings::inputChannels() {
  return didiInputChannels;
}

int& Settings::outputChannels() {
  return didiOutputChannels;
}

int& Settings::channelsToAnalyze() {
  return didiChannelsToAnalyze;
}

RingBuffer*& Settings::ringBuffer() {
  return didiRingBuffer;
}
