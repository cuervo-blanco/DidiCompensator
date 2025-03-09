#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

class AudioDeviceHandler {
  public:
    AudioDeviceHandler();
    ~AudioDeviceHandler();

    const juce::OwnedArray<juce::AudioIODeviceType>& getDeviceTypes();
    juce::StringArray getDeviceList();
      
    juce::StringArray getAvailableSampleRatesList();
    juce::Array<int> getAvailableSampleRates();
    juce::StringArray getAvailableBufferSizesList();
    juce::Array<int> getAvailableBufferSizes();

    juce::String getInputDeviceName();
    int getInputDeviceIndex();
    juce::String getOutputDeviceName();
    int getOutputDeviceIndex();

    int getInputChannelCount();
    int getMaxInputChannelCount();
    int getOutputChannelCount();
    int getMaxOutputChannelCount();

    void initialize(juce::AudioDeviceManager* newDeviceManager, int numInputs, int numOutputs);
    void setNumInputs (int numInputs);
    void setNumOutputs (int numOutputs);
    void setNumInputsAndOutputs(int numInputs, int numOutputs);

    private:
    void flipBit(juce::BigInteger& channels, int index, int minNumber, int maxNumber);

    juce::AudioDeviceManager* deviceManager;
    juce::StringArray IODevices { "Null" };
    juce::Array<double> sampleRates {0.0f};
    juce::Array<int> bufferSizes {0};
      
    juce::StringArray availableInputDevices;
    juce::StringArray availableOutputDevices;
      
    int maxInputChannels;
    int maxOutputChannels;
};

class AudioDeviceGUI : public juce::Component {
  public:
    AudioDeviceGUI();
    ~AudioDeviceGUI() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setInputDevices(juce::AudioDeviceManager* deviceManagerRef, juce::StringArray inputDeviceList);
    void setOutputDevices(juce::AudioDeviceManager* deviceManagerRef, juce::StringArray outputDeviceList);
    void setDeviceConfiguration(juce::AudioDeviceManager* deviceManagerRef, juce::StringArray inputDeviceList, juce::StringArray outputDeviceList, juce::StringArray sampleRatesList, juce::StringArray bufferSizesList);

  private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioDeviceGUI)
    void updateSettings (juce::ComboBox* comboBox);

    juce::ComboBox inputDeviceSelector, outputDeviceSelector, sampleRateSelector, bufferSizeSelector;

    juce::AudioDeviceManager* deviceManager;

    juce::StringArray inputDevices;
    juce::StringArray outputDevices;
    juce::StringArray sampleRates;
    juce::StringArray bufferSizes;
};
