#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

namespace audio_plugin {
struct IOSetup {
    int numInputs;
    int numOutputs;
    IOSetup(int inputs, int outputs)
        : numInputs(inputs), numOutputs(outputs) {}
};

class AudioDeviceHandler {
public:
    AudioDeviceHandler(std::shared_ptr<juce::AudioDeviceManager> newDeviceManager);
    AudioDeviceHandler(juce::AudioDeviceManager* existingManager); // non-owning, for tests
    virtual ~AudioDeviceHandler();

    const juce::OwnedArray<juce::AudioIODeviceType>& getDeviceTypes();
    virtual juce::StringArray getDeviceList();

    virtual juce::StringArray getAvailableSampleRatesList();
    virtual juce::Array<int> getAvailableSampleRates();
    juce::StringArray getAvailableBufferSizesList();
    virtual juce::Array<int> getAvailableBufferSizes();

    juce::String getInputDeviceName();
    virtual int getInputDeviceIndex();
    juce::String getOutputDeviceName();
    virtual int getOutputDeviceIndex();

    int getInputChannelCount();
    virtual int getMaxInputChannelCount();
    int getOutputChannelCount();
    virtual int getMaxOutputChannelCount();

    virtual void initialize(audio_plugin::IOSetup initialSetup);
    virtual void setNumInputs(int numInputs);
    virtual void setNumOutputs(int numOutputs);
    virtual void setNumInputsAndOutputs(audio_plugin::IOSetup initialSetup);

private:
    void flipBit(juce::BigInteger& channels, int index, int minNumber, int maxNumber);

    std::shared_ptr<juce::AudioDeviceManager> deviceManager;
    juce::StringArray IODevices { "Null" };
    juce::Array<double> sampleRates { 0.0f };
    juce::Array<int> bufferSizes { 0 };

    juce::StringArray availableInputDevices;
    juce::StringArray availableOutputDevices;
};

class AudioDeviceGUI : public juce::Component {
public:
    AudioDeviceGUI();
    ~AudioDeviceGUI() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void setInputDevices(juce::AudioDeviceManager* deviceManagerRef, juce::StringArray inputDeviceList);
    void setOutputDevices(juce::AudioDeviceManager* deviceManagerRef, juce::StringArray outputDeviceList);
    void setDeviceConfiguration(juce::AudioDeviceManager* deviceManagerRef, juce::StringArray inputDeviceList, juce::StringArray outputDeviceList, juce::StringArray sampleRatesList, juce::StringArray bufferSizesList);

    juce::ComboBox& getInputDeviceSelector();
    juce::ComboBox& getOutputDeviceSelector();
    juce::ComboBox& getSampleRateSelector();
    juce::ComboBox& getBufferSizeSelector();

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioDeviceGUI)
    void updateSettings(juce::ComboBox* comboBox);

    juce::ComboBox inputDeviceSelector;
    juce::ComboBox outputDeviceSelector;
    juce::ComboBox sampleRateSelector;
    juce::ComboBox bufferSizeSelector;

    juce::AudioDeviceManager* deviceManager;

    juce::StringArray inputDevices;
    juce::StringArray outputDevices;
    juce::StringArray sampleRates;
    juce::StringArray bufferSizes;
};
} // namespace audio_plugin
