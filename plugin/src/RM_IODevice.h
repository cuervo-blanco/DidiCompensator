/*
  ==============================================================================

    RM_IODevice.h
    Created: 26 May 2021 10:38:51am
    Author:  Raymi Morales

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

//********************   IO Device class
class RMAudioDevice {
    //RMAudioDevice();
private:
    void flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber);
public:
    //std::unique_ptr<juce::AudioDeviceManager> pDeviceSelectorComp;
    //juce::AudioDeviceSelectorComponent DeviceSelectorComp;
    juce::AudioDeviceManager* pDeviceManager;
    //juce::AudioDeviceManager DeviceManager;
    juce::StringArray IODevices {"Null"};
    juce::Array<double> SampleRates {0.0f};
    juce::Array<int> BufferSizes {0};
    
    //juce::StringArray AvalibleAudioDevices;
    juce::StringArray AvalibleInputDevices;
    juce::StringArray AvalibleOutputDevices;
    
    int maxInputChannels;
    int maxOutputChannels;
    
    const juce::OwnedArray<juce::AudioIODeviceType>& getIODevicesTypes();

    juce::StringArray getIODevicesArray();
    
    juce::StringArray getAvailableSampleRatesArray();
    
    juce::Array<int> getAvailableSampleRates();
    
    juce::StringArray getAvailableBufferSizesArray();
    
    juce::Array<int> getAvailableBufferSizes();

    juce::String getInputDeviceName ();

    int getInputDeviceIdx ();

    juce::String getOutputDeviceName ();

    int getOutputDeviceIdx ();

    int getInputNumberChannels();
    
    int getMaxInputNumberChannels();

    int getOutputNumberChannels();
    
    int getMaxOutputNumberChannels();

    void Initialise(juce::AudioDeviceManager* mDeviceManager, int NbInputs, int NbOutputs);
    
    void setNumInputs(int numInputs);
    
    void setNumOutputs(int numOutputs);
    
    void setNumInsAndOuts(int numInputs, int numOutputs);
    
    
    
};

//==============================================================================
/*
*/
class RM_IODevice_Gui  : public juce::Component
{
public:
    RM_IODevice_Gui();
    ~RM_IODevice_Gui() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void setInputDevices(juce::AudioDeviceManager* mDevManager, juce::StringArray InDevices);
    void setOutputDevices(juce::AudioDeviceManager* mDevManager, juce::StringArray OutDevices);
    void setIODevices(juce::AudioDeviceManager* mDevManager, juce::StringArray InDevices, juce::StringArray OutDevices, juce::StringArray SampleRates, juce::StringArray BufferSizes);
private:
    juce::ComboBox DispEntrada, DispSalida, FrecMuestreo, TamDeBuffer;
    void updateSettings(juce::ComboBox* comb);
   
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RM_IODevice_Gui)
    //RMAudioDevice mRMAudioDevice;
    juce::AudioDeviceManager* pDevManager;
    
    juce::StringArray InDevs;
    juce::StringArray OutDevs;
    juce::StringArray sampleRates;
    juce::StringArray bufferSizes;
};



