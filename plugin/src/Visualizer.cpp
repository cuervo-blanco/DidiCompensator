#include "DidiCompensate/Visualizer.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <juce_audio_devices/juce_audio_devices.h>

Visualizer::Visualizer()
    : visualizerSettings(nullptr), tabComponent(juce::TabbedButtonBar::TabsAtLeft) {
}

Visualizer::~Visualizer() {
}

void Visualizer::configureVisualizer(audio_settings::Settings* newSettings, bool async) {
    visualizerSettings = newSettings;
    tabComponent.addTab("Resumen", juce::Colours::transparentBlack, &configSummary, false);
    tabComponent.addTab(juce::CharPointer_UTF8("Configuraci\xc3\xb3n de fuentes"), juce::Colours::transparentBlack, &sourceConfig, false);
    tabComponent.addTab(juce::CharPointer_UTF8("Configuraci\xc3\xb3n de DSP"), juce::Colours::transparentBlack, &dspConfig, false);

    addAndMakeVisible(tabComponent);

    if(async) {
        juce::MessageManager::callAsync([this] { activateButtons(); });
    } else {
        activateButtons();
    }
}

void Visualizer::activateButtons() {
    if(! visualizerSettings) {
        DBG("Error: visualizerSettings is NULL in activateButtons");
        return;
    }
    sourceConfig.initialize(visualizerSettings);
    dspConfig.initialize(visualizerSettings);
    configSummary.initialize(visualizerSettings);
    configSummary.generateSummary();
    repaint();
}

void Visualizer::paint(juce::Graphics& g) {
    juce::ignoreUnused(g);
}

void Visualizer::resized() {
    tabComponent.setBounds(0, 0, 251, getBounds().getHeight() - 70);
}

#pragma region ConfigSummary

ConfigSummary::ConfigSummary()
    : configSettings(nullptr) {
}

ConfigSummary::~ConfigSummary() {
}

void ConfigSummary::initialize(audio_settings::Settings* newSettings) {
    if(! newSettings) {
        DBG("ConfigSummary::initialize received nullptr settings!");
        return;
    }
    configSettings = newSettings;

    cpuUsageText.setJustificationType(juce::Justification::right);

    inputDeviceLabel.setJustificationType(juce::Justification::right);
    addAndMakeVisible(inputDeviceLabel);
    outputDeviceLabel.setJustificationType(juce::Justification::right);
    addAndMakeVisible(outputDeviceLabel);
    sampleRateLabel.setJustificationType(juce::Justification::right);
    addAndMakeVisible(sampleRateLabel);
    bufferSizeLabel.setJustificationType(juce::Justification::right);
    addAndMakeVisible(bufferSizeLabel);

    addAndMakeVisible(&cpuUsageText);
    addAndMakeVisible(levelMeter);

    setCPUUsage(0.0f);

    juce::MessageManager::callAsync([this] {
        if(isShowing()) {
            generateSummary();
        } else {
            DBG("ConfigSummary is not visible yet, skipping generateSummary()");
        }
    });
}

void ConfigSummary::generateSummary() {
    auto& deviceConfig = configSettings->deviceConfig();
    DBG("generateSummary called");
    DBG("configSettings: " << (configSettings ? "Valid" : "NULL"));

    if(! configSettings) {
        DBG("configSettings is null! Skipping generateSummary()");
        return;
    }

    DBG("inputDeviceIndex: " << deviceConfig.inputDeviceIndex);
    DBG("outputDeviceIndex: " << deviceConfig.outputDeviceIndex);
    DBG("availableAudioDevices size: " << deviceConfig.availableAudioDevices.size());

    if(deviceConfig.inputDeviceIndex < 0 || deviceConfig.inputDeviceIndex >= deviceConfig.availableAudioDevices.size()) {
        DBG("inputDeviceIndex out of range! Skipping.");
        return;
    }
    if(deviceConfig.outputDeviceIndex < 0 || deviceConfig.outputDeviceIndex >= deviceConfig.availableAudioDevices.size()) {
        DBG("outputDeviceIndex out of range! Skipping.");
        return;
    }

    auto& bufferSettings = configSettings->bufferSettings();

    if(bufferSettings.sampleRate > 0) {
        sampleRateLabel.setText(juce::String(bufferSettings.sampleRate), juce::dontSendNotification);
    } else {
        DBG("Invalid sampleRate value!");
    }
    if(bufferSettings.bufferSize > 0) {
        bufferSizeLabel.setText(juce::String(bufferSettings.bufferSize), juce::dontSendNotification);
    } else {
        DBG("Invalid bufferSize value!");
    }

    inputDeviceLabel.setText(deviceConfig.availableAudioDevices.getReference(deviceConfig.inputDeviceIndex), juce::dontSendNotification);
    outputDeviceLabel.setText(deviceConfig.availableAudioDevices.getReference(deviceConfig.outputDeviceIndex), juce::dontSendNotification);
}

void ConfigSummary::setCPUUsage(float usage) {
    cpuUsageText.setText(juce::String(usage).substring(0, 4) + " %", juce::dontSendNotification);
}

void ConfigSummary::setLevel(float newLevel) {
    levelMeter.setLevel(newLevel);
    levelMeter.draw();
}

void ConfigSummary::paint(juce::Graphics& g) {
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 250;
    int MargenIzqTexto = 10;

    g.fillAll(getLookAndFeel().findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(juce::Colours::white);
    g.setFont(14.0f);
    g.drawText("Resumen:", 10, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);

    g.setFont(13.0f);
    g.drawText("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Frec. de muestreo:", MargenIzqTexto, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

    g.drawText("Nivel de entrada:", MargenIzqTexto, getLocalBounds().getHeight() - 80, AnchoX, 20, juce::Justification::left);
    g.drawText("Uso de CPU:", MargenIzqTexto, getLocalBounds().getHeight() - 50, AnchoX, 20, juce::Justification::left);

    g.setColour(juce::Colours::white);
}

void ConfigSummary::resized() {
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 120;

    inputDeviceLabel.setBounds(100, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    outputDeviceLabel.setBounds(100, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    sampleRateLabel.setBounds(100, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    bufferSizeLabel.setBounds(100, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

    levelMeter.setBounds(160, getLocalBounds().getHeight() - 80, 40, 20);
    cpuUsageText.setBounds(100, getLocalBounds().getHeight() - 50, 100, 20);
}

#pragma endregion

#pragma region Input Level Meter

InputLevelMeter::InputLevelMeter() {
}

InputLevelMeter::~InputLevelMeter() {
}

void InputLevelMeter::draw() {
    if(level > 0.005f) {
        repaint();
    }

    else {
        level = 0;
        repaint();
    }
}

void InputLevelMeter::paint(juce::Graphics& g) {
    // (add a bit of a skew to make the level more obvious)
    getLookAndFeel().drawLevelMeter(g, getWidth(), getHeight(), (float) std::exp(std::log(level) / 3.0));
}

void InputLevelMeter::setLevel(float lev) {
    level = lev;
}

#pragma endregion
#pragma region SourceConfig

SourceConfig::SourceConfig()
    : sourceConfigSettings(nullptr) {
}

SourceConfig::~SourceConfig() {
}

void SourceConfig::initialize(audio_settings::Settings* newSettings) {
    sourceConfigSettings = newSettings;
    if(numVirtualSources.getNumItems() > 0) {
        repopulate();
    } else
        populate();

    addAndMakeVisible(numVirtualSources);
    numVirtualSources.onChange = [this] { sendConfiguration(&numVirtualSources); };

    addAndMakeVisible(numRealFront);
    numRealFront.onChange = [this] { sendConfiguration(&numRealFront); };

    addAndMakeVisible(numRealSide);
    numRealSide.onChange = [this] { sendConfiguration(&numRealSide); };

    addAndMakeVisible(numRealBack);
    numRealBack.onChange = [this] { sendConfiguration(&numRealBack); };

    addAndMakeVisible(spacingRealSources);
    spacingRealSources.onChange = [this] { sendConfiguration(&spacingRealSources); };

    addAndMakeVisible(frontAntennaSpacing);
    frontAntennaSpacing.onChange = [this] { sendConfiguration(&frontAntennaSpacing); };

    addAndMakeVisible(sideAntennaSpacing);
    sideAntennaSpacing.onChange = [this] { sendConfiguration(&sideAntennaSpacing); };

    addAndMakeVisible(backAntennaSpacing);
    backAntennaSpacing.onChange = [this] { sendConfiguration(&backAntennaSpacing); };
}

void SourceConfig::populate() {
    for(int i = 0; i < 65; ++i) {
        numVirtualSources.addItem(juce::String(i), i + 1);
        numRealFront.addItem(juce::String(i), i + 1);
        numRealSide.addItem(juce::String(i), i + 1);
        numRealBack.addItem(juce::String(i), i + 1);
    }

    for(int i = 0; i < 200; ++i) {
        spacingRealSources.addItem(juce::String(100 + (i * 5)) + " mm", i + 1);
    }

    for(int i = 0; i < 40; ++i) {
        frontAntennaSpacing.addItem(juce::String((float) 1 + (i * 0.2f)) + " m", i + 1);
        sideAntennaSpacing.addItem(juce::String((float) 1 + (i * 0.1f)) + " m", i + 1);
        backAntennaSpacing.addItem(juce::String((float) 1 + (i * 0.2f)) + " m", i + 1);
    }
}

void SourceConfig::repopulate() {
    numVirtualSources.clear();
    numRealFront.clear();
    numRealSide.clear();
    numRealBack.clear();
    spacingRealSources.clear();
    frontAntennaSpacing.clear();
    sideAntennaSpacing.clear();
    backAntennaSpacing.clear();

    populate();
}

void SourceConfig::updateSelection() {
}

void SourceConfig::paint(juce::Graphics& g) {
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 140;
    int MargenIzqTexto = 10;

    g.fillAll(getLookAndFeel().findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(juce::Colours::white);
    g.setFont(14.0f);
    g.drawText("Fuentes:", MargenIzqTexto, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);

    g.setFont(13.0f);
    g.drawText("Fuentes Virtuales:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Fuentes Reales Front.:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Fuentes Reales Lat.:", MargenIzqTexto, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Fuentes Reales Tras.:", MargenIzqTexto, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

    g.setFont(14.0f);
    g.drawText("Distancia entre fuentes reales:", MargenIzqTexto, 255, 190, 30, juce::Justification::centred);
    g.drawLine(10, 290, 210, 290);

    g.setFont(13.0f);
    g.drawText("Dist. fuentes reales:", MargenIzqTexto, (4 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
    g.drawText("Dist. antena frontal:", MargenIzqTexto, (5 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
    g.drawText("Dist. antenas lat.:", MargenIzqTexto, (6 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
    g.drawText("Dist. antena trasera:", MargenIzqTexto, (7 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
}

void SourceConfig::resized() {
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int DisX = 130;
    int AnchoX = 80;

    numVirtualSources.setBounds(DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    numRealFront.setBounds(DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    numRealSide.setBounds(DisX, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    numRealBack.setBounds(DisX, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

    spacingRealSources.setBounds(DisX, (4 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
    frontAntennaSpacing.setBounds(DisX, (5 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
    sideAntennaSpacing.setBounds(DisX, (6 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
    backAntennaSpacing.setBounds(DisX, (7 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
}

void SourceConfig::flipBit(juce::BigInteger& bitMask, int index, int minNumber, int maxNumber) {
    juce::ignoreUnused(minNumber);
    if(bitMask[index]) {
        if(index >= maxNumber)
            bitMask.setBit(index, 0);
    } else {
        if(index < maxNumber)
            bitMask.setBit(index, true);
    }
}

void SourceConfig::sendConfiguration(juce::ComboBox* comboBox) {
    auto& deviceConfig = sourceConfigSettings->deviceConfig();
    auto& inputChannels = sourceConfigSettings->inputChannels();
    if(comboBox == &numVirtualSources) {
        if(comboBox->getSelectedId() - 1 != inputChannels) {
            auto numInputsSelected = comboBox->getSelectedId() - 1;

            auto deviceSetup = deviceConfig.deviceManager->getAudioDeviceSetup();

            for(int p = 0; p < 256; p++) {
                flipBit(deviceSetup.inputChannels, p, 2, numInputsSelected);
            }
            deviceConfig.deviceManager->initialise(numInputsSelected, deviceSetup.outputChannels.getHighestBit() + 1, nullptr, true, " ", &deviceSetup);

            auto NumInputs = deviceConfig.deviceManager->getAudioDeviceSetup().inputChannels.getHighestBit() + 1;
            if(NumInputs != numInputsSelected) {
                inputChannels = NumInputs;
                std::cout << "Number of inputs changeg to: " << NumInputs << "\n";
            }

            inputChannels = NumInputs;
        }
    }
}
#pragma region DSPConfig

DSPConfig::DSPConfig()
    : dspSettings(nullptr) {
}

DSPConfig::~DSPConfig() {
}

void DSPConfig::initialize(audio_settings::Settings* newSettings) {
    dspSettings = newSettings;
    repopulate();

    addAndMakeVisible(inputDevice);
    inputDevice.onChange = [this] { sendConfiguration(&inputDevice); };

    addAndMakeVisible(outputDevice);
    outputDevice.onChange = [this] { sendConfiguration(&outputDevice); };

    addAndMakeVisible(sampleRate);
    sampleRate.onChange = [this] { sendConfiguration(&sampleRate); };

    addAndMakeVisible(bufferSize);
    bufferSize.onChange = [this] { sendConfiguration(&bufferSize); };

    addAndMakeVisible(numInputs);
    numInputs.onChange = [this] { sendConfiguration(&numInputs); };

    addAndMakeVisible(numOutputs);
    numOutputs.onChange = [this] { sendConfiguration(&numOutputs); };
}

void DSPConfig::populate() {
    auto& deviceConfig = dspSettings->deviceConfig();
    auto& bufferSettings = dspSettings->bufferSettings();

    inputDevice.addItemList(deviceConfig.availableAudioDevices, 1);
    outputDevice.addItemList(deviceConfig.availableAudioDevices, 1);

    for(int i = 0; i < bufferSettings.availableSampleRates.size(); i++) {
        sampleRate.addItem(juce::String(bufferSettings.availableSampleRates.getUnchecked(i)), i + 1);
    }
    for(int i = 0; i < bufferSettings.availableBufferSizes.size(); i++) {
        bufferSize.addItem(juce::String(bufferSettings.availableBufferSizes.getUnchecked(i)), i + 1);
    }

    inputDevice.setSelectedItemIndex(deviceConfig.inputDeviceIndex); //Completar
    outputDevice.setSelectedItemIndex(deviceConfig.outputDeviceIndex); //Completar
    sampleRate.setSelectedItemIndex(bufferSettings.availableSampleRates.indexOf(bufferSettings.sampleRate)); //Completar
    bufferSize.setSelectedItemIndex(bufferSettings.availableBufferSizes.indexOf(bufferSettings.bufferSize)); //Completar

    for(int i = 0; i < 16; ++i) {
        numInputs.addItem(juce::String(i), i + 1);
        numOutputs.addItem(juce::String(i), i + 1);
    }
}

void DSPConfig::repopulate() {
    configured = false;
    inputDevice.clear();
    outputDevice.clear();
    sampleRate.clear();
    bufferSize.clear();

    numInputs.clear();
    numOutputs.clear();
    populate();

    configured = true;
}

void DSPConfig::paint(juce::Graphics& g) {
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 140;
    int MargenIzqTexto = 10;

    g.fillAll(getLookAndFeel().findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(juce::Colours::white);
    g.setFont(14.0f);
    g.drawText("Dispositivos E/S:", 5, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);

    g.setFont(13.0f);
    g.drawText("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

    g.setFont(14.0f);
    g.drawText("Preferencia de dispositivos:", 5, 165, 190, 30, juce::Justification::centred);
    g.drawLine(10, 200, 210, 200);

    g.setFont(13.0f);
    g.drawText("Frec. de muestreo:", MargenIzqTexto, (4 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (5 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

    g.setFont(14.0f);
    g.drawText("IO:", 5, 325, 190, 30, juce::Justification::centred);
    g.drawLine(10, 360, 210, 360);
    g.setFont(13.0f);
    g.drawText("Entradas:", MargenIzqTexto, (8 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8("Salidas:"), MargenIzqTexto, (9 * MargenEntreComps) + (MargenSuperior), AnchoX, 20, juce::Justification::left);
}

void DSPConfig::resized() {
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int DisX = 110;
    int AnchoX = 105;

    inputDevice.setBounds(DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    outputDevice.setBounds(DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

    sampleRate.setBounds(DisX, (4 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    bufferSize.setBounds(DisX, (5 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

    numInputs.setBounds(DisX, (8 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    numOutputs.setBounds(DisX, (9 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
}

void DSPConfig::sendConfiguration(juce::ComboBox* comboBox) {
    auto& deviceConfig = dspSettings->deviceConfig();
    auto& bufferSettings = dspSettings->bufferSettings();
    if(configured) {
        if(comboBox == &inputDevice) {
            if(comboBox->getSelectedId() - 1 != deviceConfig.inputDeviceIndex) {
                deviceConfig.inputDeviceIndex = comboBox->getSelectedId() - 1;
            }
        } else if(comboBox == &outputDevice) {
            if(comboBox->getSelectedId() - 1 != deviceConfig.outputDeviceIndex) {
                deviceConfig.outputDeviceIndex = comboBox->getSelectedId() - 1;
            }
        } else if(comboBox == &sampleRate) {
            if(bufferSettings.availableSampleRates.getUnchecked(comboBox->getSelectedId() - 1) != bufferSettings.sampleRate) {
                bufferSettings.sampleRate = bufferSettings.availableSampleRates.getUnchecked(comboBox->getSelectedId() - 1);
            }
        } else if(comboBox == &bufferSize) {
            if(bufferSettings.availableBufferSizes.getUnchecked(comboBox->getSelectedId() - 1) != bufferSettings.bufferSize) {
                bufferSettings.bufferSize = bufferSettings.availableBufferSizes.getUnchecked(comboBox->getSelectedId() - 1);
            }
        } else if(comboBox == &numInputs) {
        }
    }
}
#pragma endregion
