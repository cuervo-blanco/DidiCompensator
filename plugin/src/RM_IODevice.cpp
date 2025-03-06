/*
  ==============================================================================

    RM_IODevice.cpp
    Created: 26 May 2021 10:38:51am
    Author:  Raymi Morales

  ==============================================================================
*/

#include <JuceHeader.h>
#include "RM_IODevice.h"

//==============================================================================
RM_IODevice_Gui::RM_IODevice_Gui()
{
    // In your constructor, you should add any child components, and
    // initialise any special settings that your component needs.
    InDevs.set(0, "NULL");
    OutDevs.set(0, "NULL");
    sampleRates.set(0, "NULL");
    bufferSizes.set(0, "NULL");
    
    DispEntrada.addItem("Null", 1);
    DispSalida.addItem("Null", 1);
    FrecMuestreo.addItem("Null", 1);
    TamDeBuffer.addItem("Null", 1);
    
    addAndMakeVisible(DispEntrada);
    DispEntrada.onChange  = [this] { updateSettings(&DispEntrada); };
    
    
    addAndMakeVisible(DispSalida);
    DispSalida.onChange  = [this] { updateSettings(&DispSalida); };
    
    
    addAndMakeVisible(FrecMuestreo);
    FrecMuestreo.onChange  = [this] { updateSettings(&FrecMuestreo); };
    
    
    addAndMakeVisible(TamDeBuffer);
    TamDeBuffer.onChange  = [this] { updateSettings(&TamDeBuffer); };
}

RM_IODevice_Gui::~RM_IODevice_Gui()
{
}

void RM_IODevice_Gui::paint (juce::Graphics& g)
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 140;
    int MargenIzqTexto = 10;
    
    g.fillAll(juce::Colour::fromRGB(50,50,50));
    g.setColour (juce::Colours::black);
    g.drawLine(getLocalBounds().getWidth(), 0, getLocalBounds().getWidth(), getLocalBounds().getHeight());
    g.setColour (juce::Colours::white);
    g.setFont (14.0f);
    g.drawText("Dispositivos E/S:", 5, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);
    
    g.setFont (13.0f);
    g.drawText("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    
    g.setFont (14.0f);
    g.drawText("Preferencia de dispositivos:", 5, 205, 190, 30, juce::Justification::centred);
    g.drawLine(10, 240, 210, 240);
    
    g.setFont (13.0f);
    g.drawText("Frec. de muestreo:", MargenIzqTexto, (4 * MargenEntreComps) + (MargenSuperior*2), AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8 ("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (5 * MargenEntreComps) + (MargenSuperior*2), AnchoX, 20, juce::Justification::left);
}

void RM_IODevice_Gui::resized()
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int DisX = 110;
    int AnchoX = 105;
    
    DispEntrada.setBounds(DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    DispSalida.setBounds(DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    
    FrecMuestreo.setBounds(DisX, (4 * MargenEntreComps) + (MargenSuperior*2), AnchoX, 20);
    TamDeBuffer.setBounds(DisX, (5 * MargenEntreComps) + (MargenSuperior*2), AnchoX, 20);

}

void RM_IODevice_Gui::setInputDevices(juce::AudioDeviceManager* mDevManager, juce::StringArray InDevices) {
    pDevManager = mDevManager;
    DispEntrada.clear();
    DispEntrada.addItemList(InDevices, 1);
}

void RM_IODevice_Gui::setOutputDevices(juce::AudioDeviceManager* mDevManager, juce::StringArray OutDevices) {
    pDevManager = mDevManager;
    DispSalida.clear();
    DispSalida.addItemList(OutDevices, 1);
}

void RM_IODevice_Gui::setIODevices(juce::AudioDeviceManager* mDevManager, juce::StringArray InDevices, juce::StringArray OutDevices, juce::StringArray SampleRates, juce::StringArray BufferSizes) {
    pDevManager = mDevManager;
    DispEntrada.clear();
    DispSalida.clear();
    FrecMuestreo.clear();
    TamDeBuffer.clear();
    
    DispEntrada.addItemList(InDevices, 1);
    InDevs = InDevices;
    DispSalida.addItemList(OutDevices, 1);
    OutDevs = OutDevices;
    FrecMuestreo.addItemList(SampleRates, 1);
    sampleRates = SampleRates;
    TamDeBuffer.addItemList(BufferSizes, 1);
    bufferSizes = BufferSizes;
    
    int in = InDevs.indexOf(pDevManager->getAudioDeviceSetup().inputDeviceName);
    int out = OutDevs.indexOf(pDevManager->getAudioDeviceSetup().outputDeviceName);
    int Freq = sampleRates.indexOf(juce::String(pDevManager->getAudioDeviceSetup().sampleRate));
    int Buff = bufferSizes.indexOf(juce::String(pDevManager->getAudioDeviceSetup().bufferSize));
    
    DispEntrada.setSelectedItemIndex(in);
    DispSalida.setSelectedItemIndex(out);
    FrecMuestreo.setSelectedItemIndex(Freq);
    TamDeBuffer.setSelectedItemIndex(Buff);
    //
    
    
    
    //DispEntrada.sel
}

void RM_IODevice_Gui::updateSettings(juce::ComboBox* comb) {
    if (comb == &DispEntrada) {
        auto SelectedDevice = comb->getText();
        auto ActualDevice = pDevManager->getAudioDeviceSetup().inputDeviceName;
               if (SelectedDevice != ActualDevice) {
                   //Change IOdevice setup
                   auto deviceSetup = pDevManager->getAudioDeviceSetup();
                   deviceSetup.inputDeviceName = SelectedDevice;
                   pDevManager->initialise(deviceSetup.inputChannels.getHighestBit()+1, deviceSetup.outputChannels.getHighestBit()+1, nullptr, true, " ", &deviceSetup);
               }
           }
    else if (comb == &DispSalida) {
        auto SelectedDevice = comb->getText();
        auto ActualDevice = pDevManager->getAudioDeviceSetup().outputDeviceName;
        if (SelectedDevice != ActualDevice) {
            //Change IOdevice setup
            auto deviceSetup = pDevManager->getAudioDeviceSetup();
            deviceSetup.outputDeviceName = SelectedDevice;
            pDevManager->initialise(deviceSetup.inputChannels.getHighestBit()+1, deviceSetup.outputChannels.getHighestBit()+1, nullptr, true, " ", &deviceSetup);
        }
    }
    
    else if (comb == &FrecMuestreo) {
        auto SelectedFreq = comb->getText();
        auto ActualFreq = juce::String(pDevManager->getAudioDeviceSetup().sampleRate);
        if (SelectedFreq != ActualFreq) {
            //Change IOdevice setup
            auto deviceSetup = pDevManager->getAudioDeviceSetup();
            deviceSetup.sampleRate = SelectedFreq.getIntValue();
            pDevManager->initialise(deviceSetup.inputChannels.getHighestBit()+1, deviceSetup.outputChannels.getHighestBit()+1, nullptr, true, " ", &deviceSetup);
        }
    }
    
    else if (comb == &TamDeBuffer) {
        auto SelectedBuffSize = comb->getText();
        auto ActualBuff = juce::String(pDevManager->getAudioDeviceSetup().bufferSize);
               if (SelectedBuffSize != ActualBuff) {
                   //Change IOdevice setup
                   auto deviceSetup = pDevManager->getAudioDeviceSetup();
                   deviceSetup.bufferSize = SelectedBuffSize.getIntValue();
                   pDevManager->initialise(deviceSetup.inputChannels.getHighestBit()+1, deviceSetup.outputChannels.getHighestBit()+1, nullptr, true, " ", &deviceSetup);
               }
           }
}

//********************   IO Device class

/*RMAudioDevice::RMAudioDevice() {
    AvalibleAudioDevices.add("NULL");
    AvalibleInputDevices.add("NULL");
    AvalibleOutputDevices.add("NULL");
}*/

const juce::OwnedArray <juce::AudioIODeviceType> &RMAudioDevice::getIODevicesTypes() {
    const juce::OwnedArray<juce::AudioIODeviceType>& types = pDeviceManager->getAvailableDeviceTypes();
    return types;
}

juce::StringArray RMAudioDevice::getIODevicesArray() {

    IODevices.clear();
    
    
    const juce::OwnedArray<juce::AudioIODeviceType>& types = pDeviceManager->getAvailableDeviceTypes();

    if (types.size() > 0)
    {
        for (int i = 0; i < types.size(); ++i) {
            IODevices.addArray(types.getUnchecked(i)->getDeviceNames());
        }
    }
    return IODevices;
}

juce::StringArray RMAudioDevice::getAvailableSampleRatesArray() {
    SampleRates.clear();
    juce::StringArray SampleRatesStrArr;
    juce::AudioIODevice* currentDevice = pDeviceManager->getCurrentAudioDevice();
    
    SampleRates = currentDevice->getAvailableSampleRates();
    
    for (int i = 0; i < SampleRates.size(); i++) {
        SampleRatesStrArr.add(juce::String(SampleRates.getUnchecked(i)));
    }
    
    return SampleRatesStrArr;
}

juce::Array<int> RMAudioDevice::getAvailableSampleRates() {
    juce::Array<int> splRates;
     
    juce::AudioIODevice* currentDevice = pDeviceManager->getCurrentAudioDevice();
    juce::Array<double> SampleRates = currentDevice->getAvailableSampleRates();
    for (int i = 0; i < SampleRates.size(); i++) {
        splRates.set(i, int(SampleRates.getUnchecked(i)));
    }
    return splRates;
}

juce::StringArray RMAudioDevice::getAvailableBufferSizesArray() {
    BufferSizes.clear();
    juce::StringArray BufferSizesStrArr;
    juce::AudioIODevice* currentDevice = pDeviceManager->getCurrentAudioDevice();
    
    BufferSizes = currentDevice->getAvailableBufferSizes();
    
    for (int i = 0; i < BufferSizes.size(); i++) {
        BufferSizesStrArr.add(juce::String(BufferSizes.getUnchecked(i)));
    }
    
    return BufferSizesStrArr;
}

juce::Array<int> RMAudioDevice::getAvailableBufferSizes() {
    juce::AudioIODevice* currentDevice = pDeviceManager->getCurrentAudioDevice();
    return currentDevice->getAvailableBufferSizes();
}

juce::String RMAudioDevice::getInputDeviceName() {
    auto config = pDeviceManager->getAudioDeviceSetup();
    return config.inputDeviceName;
}

int RMAudioDevice::getInputDeviceIdx() {
    return IODevices.indexOf(getInputDeviceName());
}

juce::String RMAudioDevice::getOutputDeviceName() {
    auto config = pDeviceManager->getAudioDeviceSetup();
    return config.outputDeviceName;
}

int RMAudioDevice::getOutputDeviceIdx() {
    return IODevices.indexOf(getOutputDeviceName());
}

int RMAudioDevice::getInputNumberChannels() {
    auto* device = pDeviceManager->getCurrentAudioDevice();
    auto activeInputChannels  = device->getActiveInputChannels();
    auto maxInputChannels  = activeInputChannels .getHighestBit() + 1;
    return maxInputChannels;
}

int RMAudioDevice::getMaxInputNumberChannels() {
    auto* device = pDeviceManager->getCurrentAudioDevice();
    auto inputChannelsNames = device->getInputChannelNames();
    return inputChannelsNames.size();
}

int RMAudioDevice::getOutputNumberChannels() {
    auto* device = pDeviceManager->getCurrentAudioDevice();
    auto activeOutputChannels = device->getActiveOutputChannels();
    auto maxOutputChannels = activeOutputChannels.getHighestBit() + 1;
    return maxOutputChannels;
}

int RMAudioDevice::getMaxOutputNumberChannels() {
    auto* device = pDeviceManager->getCurrentAudioDevice();
    auto outputChannelsNames = device->getOutputChannelNames();
    return outputChannelsNames.size();
}

void RMAudioDevice::Initialise(juce::AudioDeviceManager *mDeviceManager, int NbInputs, int NbOutputs) {
    pDeviceManager = mDeviceManager;
    
    auto Devs = getIODevicesArray();

    pDeviceManager->initialise(NbInputs, NbOutputs, nullptr, true);
}

void RMAudioDevice::setNumInputs(int numInputs) {
    auto deviceSetup = pDeviceManager->getAudioDeviceSetup();
    
    for (int p = 0; p < 256; p++) {
        flipBit(deviceSetup.inputChannels, p, 2, numInputs);
    }
    
    pDeviceManager->initialise(numInputs, deviceSetup.outputChannels.getHighestBit()+1, nullptr, true, " ", &deviceSetup);
}

void RMAudioDevice::setNumOutputs(int numOutputs) {
    auto deviceSetup = pDeviceManager->getAudioDeviceSetup();
    
    for (int p = 0; p < 256; p++) {
        flipBit(deviceSetup.outputChannels, p, 2, numOutputs);
    }
    pDeviceManager->initialise(deviceSetup.inputChannels.getHighestBit()+1, numOutputs, nullptr, true, " ", &deviceSetup);
}

void RMAudioDevice::setNumInsAndOuts(int numInputs, int numOutputs) {
    auto deviceSetup = pDeviceManager->getAudioDeviceSetup();
    
    for (int p = 0; p < 256; p++) {
        flipBit(deviceSetup.inputChannels, p, 2, numInputs);
        flipBit(deviceSetup.outputChannels, p, 2, numOutputs);
    }
    pDeviceManager->initialise(numInputs, numOutputs, nullptr, true, " ", &deviceSetup);
}

void RMAudioDevice::flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber)
{
    if (chans[index])
    {
        if (index >= maxNumber)
            chans.setBit (index, 0);
    }
    else
    {
        if (index < maxNumber)
            chans.setBit (index, true);
    }
}
