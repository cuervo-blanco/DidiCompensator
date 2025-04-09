#include "DidiCompensate/Settings.h"

namespace audio_settings {

Settings::Settings(audio_plugin::RingBuffer* ringBufferSystem, audio_plugin::AudioDeviceHandler* audioDeviceHandler, RuntimeMode mode)
    : didiCompensationSettings({ 0.05f, true, 0, 0, 0, 0, 0 }),
      didiBufferSettings({ 512, 44100, {}, {} }),
      didiInputChannels(2),
      didiOutputChannels(2),
      didiChannelsToAnalyze(2),
      didiDeviceHandler(audioDeviceHandler),
      didiRingBuffer(ringBufferSystem),
      runtimeMode(mode) {}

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

    compensationSettings().crossCorrelationWindowSize = static_cast<int>(sampleRate * 0.093);
    compensationSettings().maxDelaySamples = static_cast<int>(sampleRate * 0.02); 
    compensationSettings().interpolationSamples = static_cast<int>(samplesPerBlock * 0.1);  
}

void Settings::setDeviceConfig(std::shared_ptr<juce::AudioDeviceManager> deviceManager) {
   if (runtimeMode != RuntimeMode::Standalone) {
        DBG("Skipping device config because we are in plugin mode.");
        return;
    }

    initializeDeviceConfig(deviceManager);
    initializeBufferSettings();
    updateDeviceIndices();
    validateChannelCounts();
}

void Settings::initializeDeviceConfig(std::shared_ptr<juce::AudioDeviceManager> deviceManager) {
    deviceConfig().deviceManager = deviceManager;
    deviceConfig().availableAudioDevices = didiDeviceHandler->getDeviceList();

    if(deviceConfig().availableAudioDevices.isEmpty()) {
        DBG("No audio devices found!");
        deviceConfig().availableAudioDevices.add("No Device");
    }
}

void Settings::setPluginAudioConfig(double sampleRate, int bufferSize, int inputChannels, int outputChannels) {
    if (runtimeMode != RuntimeMode::Plugin) {
        DBG("setPluginAudioConfig called in non-plugin mode");
        return;
    }

    bufferSettings().sampleRate = static_cast<int>(sampleRate);
    bufferSettings().bufferSize = bufferSize;

    didiInputChannels = inputChannels;
    didiOutputChannels = outputChannels;
    didiChannelsToAnalyze = std::min(inputChannels, outputChannels);

    DBG("Plugin mode config: SR=" << sampleRate << ", BlockSize=" << bufferSize
                                  << ", In=" << inputChannels << ", Out=" << outputChannels);
}


void Settings::initializeBufferSettings() {
   if (runtimeMode != RuntimeMode::Standalone) {
        DBG("Skipping initialize Buffer Settings because we are in plugin mode.");
        return;
    }
    bufferSettings().availableSampleRates = didiDeviceHandler->getAvailableSampleRates();
    bufferSettings().availableBufferSizes = didiDeviceHandler->getAvailableBufferSizes();
}

void Settings::updateDeviceIndices() {
    deviceConfig().inputDeviceIndex = didiDeviceHandler->getInputDeviceIndex();
    deviceConfig().outputDeviceIndex = didiDeviceHandler->getOutputDeviceIndex();
}

void Settings::validateChannelCounts() {
    auto maxInputs = didiDeviceHandler->getMaxInputChannelCount();
    if(maxInputs < didiInputChannels) {
        didiInputChannels = maxInputs;
        std::cout << "Number of inputs changed to: " << maxInputs << "\n";
    }

    auto maxOutputs = didiDeviceHandler->getMaxOutputChannelCount();
    if(maxOutputs < didiOutputChannels) {
        didiOutputChannels = maxOutputs;
        std::cout << "Number of outputs changed to: " << maxOutputs << "\n";
    }
}

DelayCompensationSettings& Settings::compensationSettings() {
    return didiCompensationSettings;
}

AudioBufferSettings& Settings::bufferSettings() {
    return didiBufferSettings;
}

AudioDeviceConfig& Settings::deviceConfig() {
    return didiDeviceConfig;
}

DelayAnalysisResults& Settings::analysisResults() {
    return didiAnalysisResults;
}

DelayAmplitudeResults& Settings::amplitudeResults() {
    return didiAnalysisResults.amplitudeResults;
}

DelayTrackingResults& Settings::trackingResults() {
    return didiAnalysisResults.trackingResults;
}

DelayCorrelationResults& Settings::correlationResults() {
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

audio_plugin::RingBuffer*& Settings::ringBuffer() {
    return didiRingBuffer;
}
} // namespace audio_settings
