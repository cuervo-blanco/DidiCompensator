#include "DidiCompensate/DeviceManager.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace audio_plugin {

AudioDeviceHandler::AudioDeviceHandler(std::shared_ptr<juce::AudioDeviceManager> newDeviceManager)
    : deviceManager(std::move(newDeviceManager)) {
    if(! deviceManager) {
        DBG("Warning: deviceManager is nullptr. Some functions may not work.");
    }
}
AudioDeviceHandler::AudioDeviceHandler(juce::AudioDeviceManager* existingManager)
    : deviceManager(existingManager, [](juce::AudioDeviceManager*) {
          // no-op deleter, so we don’t delete a stack-allocated mock
      }) {}

AudioDeviceHandler::~AudioDeviceHandler() {
    if(deviceManager != nullptr) {
        DBG("AudioDeviceHandler destroyed, but deviceManager is externally owned.");
    }

    IODevices.clear();
    sampleRates.clear();
    bufferSizes.clear();
    availableInputDevices.clear();
    availableOutputDevices.clear();
}

const juce::OwnedArray<juce::AudioIODeviceType>& AudioDeviceHandler::getDeviceTypes() {
    static juce::OwnedArray<juce::AudioIODeviceType> emptyTypes;
    if(deviceManager == nullptr) {
        DBG("Warning: getDeviceTypes() called but deviceManager is nullptr.");
        return emptyTypes;
    }
    return deviceManager->getAvailableDeviceTypes();
}

juce::StringArray AudioDeviceHandler::getDeviceList() {
    static juce::StringArray emptyList;
    if(deviceManager == nullptr) {
        DBG("Warning: getDeviceList() called but deviceManager is nullptr.");
        return emptyList;
    }

    IODevices.clear();
    const juce::OwnedArray<juce::AudioIODeviceType>& types = deviceManager->getAvailableDeviceTypes();
    if(types.size() > 0) {
        for(int i = 0; i < types.size(); ++i) {
            IODevices.addArray(types.getUnchecked(i)->getDeviceNames());
        }
    }
    return IODevices;
}

juce::StringArray AudioDeviceHandler::getAvailableSampleRatesList() {
    static juce::StringArray emptyList;
    if(deviceManager == nullptr) {
        DBG("Warning: getAvailableSampleRatesList() called but deviceManager is nullptr.");
        return emptyList;
    }
    sampleRates.clear();
    juce::StringArray SampleRatesStrArr;
    juce::AudioIODevice* currentDevice = deviceManager->getCurrentAudioDevice();

    sampleRates = currentDevice->getAvailableSampleRates();

    for(int i = 0; i < sampleRates.size(); i++) {
        SampleRatesStrArr.add(juce::String(sampleRates.getUnchecked(i)));
    }

    return SampleRatesStrArr;
}

juce::Array<int> AudioDeviceHandler::getAvailableSampleRates() {
    static juce::Array<int> emptyList;
    if(deviceManager == nullptr) {
        DBG("Warning: getAvailableSampleRates() called but deviceManager is nullptr.");
        return emptyList;
    }
    juce::Array<int> splRates;

    juce::AudioIODevice* currentDevice = deviceManager->getCurrentAudioDevice();
    juce::Array<double> availableSampleRates = currentDevice->getAvailableSampleRates();
    for(int i = 0; i < availableSampleRates.size(); i++) {
        splRates.set(i, int(availableSampleRates.getUnchecked(i)));
    }
    return splRates;
}

juce::StringArray AudioDeviceHandler::getAvailableBufferSizesList() {
    static juce::StringArray emptyList;
    if(deviceManager == nullptr) {
        DBG("Warning: getAvailableBufferSizesList() called but deviceManager is nullptr.");
        return emptyList;
    }
    bufferSizes.clear();
    juce::StringArray BufferSizesStrArr;
    juce::AudioIODevice* currentDevice = deviceManager->getCurrentAudioDevice();

    bufferSizes = currentDevice->getAvailableBufferSizes();

    for(int i = 0; i < bufferSizes.size(); i++) {
        BufferSizesStrArr.add(juce::String(bufferSizes.getUnchecked(i)));
    }
    return BufferSizesStrArr;
}

juce::Array<int> AudioDeviceHandler::getAvailableBufferSizes() {
    static juce::Array<int> emptyList;
    if(deviceManager == nullptr) {
        DBG("Warning: getAvailableBufferSizes() called but deviceManager is nullptr.");
        return emptyList;
    }
    juce::AudioIODevice* currentDevice = deviceManager->getCurrentAudioDevice();
    return currentDevice->getAvailableBufferSizes();
}

juce::String AudioDeviceHandler::getInputDeviceName() {
    if(deviceManager == nullptr) {
        DBG("Warning: getInputDeviceName() called but deviceManager is nullptr.");
        return "No Input Device";
    }
    auto config = deviceManager->getAudioDeviceSetup();
    return config.inputDeviceName;
}

int AudioDeviceHandler::getInputDeviceIndex() {
    return IODevices.indexOf(getInputDeviceName());
}

juce::String AudioDeviceHandler::getOutputDeviceName() {
    if(deviceManager == nullptr) {
        DBG("Warning: getOutputDeviceName() called but deviceManager is nullptr.");
        return "No Output Device";
    }
    auto config = deviceManager->getAudioDeviceSetup();
    return config.outputDeviceName;
}

int AudioDeviceHandler::getOutputDeviceIndex() {
    return IODevices.indexOf(getOutputDeviceName());
}

int AudioDeviceHandler::getInputChannelCount() {
    if(deviceManager == nullptr) {
        DBG("Warning: getInputChannelCount() called but deviceManager is nullptr.");
        return 0;
    }
    auto* device = deviceManager->getCurrentAudioDevice();
    auto activeInputChannels = device->getActiveInputChannels();
    auto inputChannelOutput = activeInputChannels.countNumberOfSetBits();

    return inputChannelOutput;
}

int AudioDeviceHandler::getMaxInputChannelCount() {
    if(deviceManager == nullptr) {
        DBG("Warning: getMaxInputChannelCount() called but deviceManager is nullptr.");
        return 0;
    }
    auto* device = deviceManager->getCurrentAudioDevice();
    auto inputChannelsNames = device->getInputChannelNames();
    return inputChannelsNames.size();
}

int AudioDeviceHandler::getOutputChannelCount() {
    if(deviceManager == nullptr) {
        DBG("Warning: getOutputChannelCount() called but deviceManager is nullptr.");
        return 0;
    }
    auto* device = deviceManager->getCurrentAudioDevice();
    auto activeOutputChannels = device->getActiveOutputChannels();
    auto outputChannelCount = activeOutputChannels.countNumberOfSetBits();

    return outputChannelCount;
}

int AudioDeviceHandler::getMaxOutputChannelCount() {
    if(deviceManager == nullptr) {
        DBG("Warning: getMaxOutputChannelCount() called but deviceManager is nullptr.");
        return 0;
    }
    auto* device = deviceManager->getCurrentAudioDevice();
    auto outputChannelsNames = device->getOutputChannelNames();
    return outputChannelsNames.size();
}

void AudioDeviceHandler::initialize(IOSetup initialSetup) {
    if(deviceManager == nullptr) {
        DBG("Warning: initialize() called but deviceManager is nullptr.");
        return;
    }
    auto devices = getDeviceList();
    auto numInputs = initialSetup.numInputs;
    auto numOutputs = initialSetup.numOutputs;
    deviceManager->initialise(numInputs, numOutputs, nullptr, true);
}

void AudioDeviceHandler::setNumInputs(int numInputs) {
    if(deviceManager == nullptr) {
        DBG("Warning: setNumInputs() called but deviceManager is nullptr.");
        return;
    }
    auto deviceSetup = deviceManager->getAudioDeviceSetup();
    for(int p = 0; p < 256; p++) {
        flipBit(deviceSetup.inputChannels, p, 2, numInputs);
    }
    deviceManager->initialise(deviceSetup.inputChannels.countNumberOfSetBits(),
                              deviceSetup.outputChannels.countNumberOfSetBits(),
                              nullptr,
                              true,
                              " ",
                              &deviceSetup);
}

void AudioDeviceHandler::setNumOutputs(int numOutputs) {
    if(deviceManager == nullptr) {
        DBG("Warning: setNumOutputs() called but deviceManager is nullptr.");
        return;
    }
    auto deviceSetup = deviceManager->getAudioDeviceSetup();
    for(int p = 0; p < 256; p++) {
        flipBit(deviceSetup.outputChannels, p, 2, numOutputs);
    }
    deviceManager->initialise(deviceSetup.inputChannels.countNumberOfSetBits(),
                              deviceSetup.outputChannels.countNumberOfSetBits(),
                              nullptr,
                              true,
                              " ",
                              &deviceSetup);
}

void AudioDeviceHandler::setNumInputsAndOutputs(IOSetup setup) {
    if(deviceManager == nullptr) {
        DBG("Warning: setNumInputAndOutputs() called but deviceManager is nullptr.");
        return;
    }
    auto deviceSetup = deviceManager->getAudioDeviceSetup();
    int maxChannels = std::max(setup.numInputs, setup.numOutputs);
    for(int ch = 0; ch < maxChannels; ch++) {
        flipBit(deviceSetup.inputChannels, ch, 2, setup.numInputs);
        flipBit(deviceSetup.outputChannels, ch, 2, setup.numOutputs);
    }
    deviceManager->initialise(setup.numInputs, setup.numOutputs, nullptr, true, " ", &deviceSetup);
}

void AudioDeviceHandler::flipBit(juce::BigInteger& channels, int index, int minNumber, int maxNumber) {
    juce::ignoreUnused(minNumber);
    if(channels[index]) {
        if(index >= maxNumber)
            channels.setBit(index, 0);
    } else {
        if(index < maxNumber)
            channels.setBit(index, true);
    }
}
} // namespace audio_plugin
