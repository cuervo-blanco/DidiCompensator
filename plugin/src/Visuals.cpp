#include "DidiCompensate/Visualizer.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <juce_audio_devices/juce_audio_devices.h>

Visualizer::Visualizer()
  : visualizerSettings (nullptr), TabComp (juce::TabbedButtonBar::TabsAtLeft) {
}

Visualizer::~Visualizer() {
}

void Visualizer::ConfigurarVisu (Settings* newSettings) {
  visualizerSettings = newSettings;
  TabComp.addTab ("==  Resumen  ==", juce::Colours::transparentBlack, &configSummary, true);
  TabComp.addTab (juce::CharPointer_UTF8 ("Configuraci\xc3\xb3n de fuentes"), juce::Colours::transparentBlack, &sourceConfig, true);
  TabComp.addTab (juce::CharPointer_UTF8 ("Configuraci\xc3\xb3n de DSP"), juce::Colours::transparentBlack, &dspConfig, true);

  addAndMakeVisible (TabComp);

  activarBotones();
}

void Visualizer::activarBotones() {
  if (!visualizerSettings) {
    DBG ("Error: visualizerSettings is NULL in activarBotones");
    return;
  }
  sourceConfig.Inicializar (visualizerSettings);
  dspConfig.Inicializar (visualizerSettings);
  configSummary.Inicializar (visualizerSettings);
  configSummary.GenerarResumen();
  repaint();
}

void Visualizer::paint (juce::Graphics& g) {
  juce::ignoreUnused (g);
}

void Visualizer::resized() {
  // This method is where you should set the bounds of any child
  // components that your component contains..
  TabComp.setBounds (0, 0, 251, getBounds().getHeight() - 70);
  // oscMon.setBounds(25, getBounds().getHeight() - 70, 225, 100);
}

#pragma region ConfigSummary

ConfigSummary::ConfigSummary()
  : configSettings (nullptr) {
}

ConfigSummary::~ConfigSummary() {
}

void ConfigSummary::Inicializar (Settings* newSettings) {
  if (! newSettings) {
    DBG ("ConfigSummary::Inicializar received nullptr settings!");
    return;
  }
  configSettings = newSettings;

  cpuUsageText.setJustificationType (juce::Justification::right);

  DispEntradaLabel.setJustificationType (juce::Justification::right);
  addAndMakeVisible (DispEntradaLabel);
  DispSalidaLabel.setJustificationType (juce::Justification::right);
  addAndMakeVisible (DispSalidaLabel);
  FrecMuestreoLabel.setJustificationType (juce::Justification::right);
  addAndMakeVisible (FrecMuestreoLabel);
  TamBufferLabel.setJustificationType (juce::Justification::right);
  addAndMakeVisible (TamBufferLabel);

  addAndMakeVisible (&cpuUsageText);
  addAndMakeVisible (medDeNivel);

  setCPUUsage (0.0f);
  GenerarResumen();
}

void ConfigSummary::GenerarResumen() {
  DBG ("GenerarResumen called");
  DBG ("configSettings: " << (configSettings ? "Valid" : "NULL"));

  if (! configSettings) {
    DBG ("configSettings is null! Skipping GenerarResumen()");
    return;
  }

  DBG ("inputDeviceIndex: " << configSettings->inputDeviceIndex);
  DBG ("outputDeviceIndex: " << configSettings->outputDeviceIndex);
  DBG ("availableAudioDevices size: " << configSettings->availableAudioDevices.size());

  if (configSettings->inputDeviceIndex < 0 || configSettings->inputDeviceIndex >= configSettings->availableAudioDevices.size()) {
    DBG ("inputDeviceIndex out of range! Skipping.");
    return;
  }
  if (configSettings->outputDeviceIndex < 0 || configSettings->outputDeviceIndex >= configSettings->availableAudioDevices.size()) {
    DBG ("outputDeviceIndex out of range! Skipping.");
    return;
  }

  if (configSettings->sampleRate > 0) {
    FrecMuestreoLabel.setText (juce::String (configSettings->sampleRate), juce::dontSendNotification);
  } else {
    DBG ("Invalid sampleRate value!");
  }
  if (configSettings->bufferSize > 0) {
    TamBufferLabel.setText (juce::String (configSettings->bufferSize), juce::dontSendNotification);
  } else {
    DBG ("Invalid bufferSize value!");
  }

  DispEntradaLabel.setText (configSettings->availableAudioDevices.getReference (configSettings->inputDeviceIndex), juce::dontSendNotification);
  DispSalidaLabel.setText (configSettings->availableAudioDevices.getReference (configSettings->outputDeviceIndex), juce::dontSendNotification);
}

void ConfigSummary::setCPUUsage (float usage) {
  cpuUsageText.setText (juce::String (usage).substring (0, 4) + " %", juce::dontSendNotification);
}

void ConfigSummary::setNivel (float newNivel) {
  medDeNivel.setLevel (newNivel);
  medDeNivel.dibujar();
}

void ConfigSummary::paint (juce::Graphics& g) {
  int MargenSuperior = 50;
  int MargenEntreComps = 40;
  int AnchoX = 250;
  int MargenIzqTexto = 10;

  g.fillAll (getLookAndFeel().findColour (juce::PopupMenu::backgroundColourId));
  g.setColour (juce::Colours::white);
  g.setFont (14.0f);
  g.drawText ("Resumen:", 10, 5, 190, 30, juce::Justification::centred);
  g.drawLine (10, 40, 210, 40);

  g.setFont (13.0f);
  g.drawText ("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText ("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText ("Frec. de muestreo:", MargenIzqTexto, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText (juce::CharPointer_UTF8 ("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

  g.drawText ("Nivel de entrada:", MargenIzqTexto, getLocalBounds().getHeight() - 80, AnchoX, 20, juce::Justification::left);
  g.drawText ("Uso de CPU:", MargenIzqTexto, getLocalBounds().getHeight() - 50, AnchoX, 20, juce::Justification::left);

  g.setColour (juce::Colours::white);
}

void ConfigSummary::resized() {
  int MargenSuperior = 50;
  int MargenEntreComps = 40;
  int AnchoX = 120;

  DispEntradaLabel.setBounds (100, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  DispSalidaLabel.setBounds (100, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  FrecMuestreoLabel.setBounds (100, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  TamBufferLabel.setBounds (100, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

  medDeNivel.setBounds (160, getLocalBounds().getHeight() - 80, 40, 20);
  cpuUsageText.setBounds (100, getLocalBounds().getHeight() - 50, 100, 20);
}

#pragma endregion

#pragma region Input Level Meter

InputLevelMeter::InputLevelMeter() {
}

InputLevelMeter::~InputLevelMeter() {
}

void InputLevelMeter::dibujar() {
  if (level > 0.005f) {
    repaint();
  }

  else {
    level = 0;
    repaint();
  }
}

void InputLevelMeter::paint (juce::Graphics& g) {
  // (add a bit of a skew to make the level more obvious)
  getLookAndFeel().drawLevelMeter (g, getWidth(), getHeight(), (float) std::exp (std::log (level) / 3.0));
}

void InputLevelMeter::setLevel (float lev) {
  level = lev;
}

#pragma endregion
#pragma region SourceConfig

SourceConfig::SourceConfig()
  : sourceConfigSettings (nullptr) {
}

SourceConfig::~SourceConfig() {
}

void SourceConfig::Inicializar (Settings* newSettings) {
  sourceConfigSettings = newSettings;
  if (NumFueVir.getNumItems() > 0) {
    repoblar();
  } else
    poblar();

  addAndMakeVisible (NumFueVir);
  NumFueVir.onChange = [this] { enviarConfiguracion (&NumFueVir); };

  addAndMakeVisible (NumFueReaFront);
  NumFueReaFront.onChange = [this] { enviarConfiguracion (&NumFueReaFront); };

  addAndMakeVisible (NumFueReaLat);
  NumFueReaLat.onChange = [this] { enviarConfiguracion (&NumFueReaLat); };

  addAndMakeVisible (NumFueReaTras);
  NumFueReaTras.onChange = [this] { enviarConfiguracion (&NumFueReaTras); };

  addAndMakeVisible (DisEntreFueRea);
  DisEntreFueRea.onChange = [this] { enviarConfiguracion (&DisEntreFueRea); };

  addAndMakeVisible (DistAntenaFront);
  DistAntenaFront.onChange = [this] { enviarConfiguracion (&DistAntenaFront); };

  addAndMakeVisible (DistAntenasLat);
  DistAntenasLat.onChange = [this] { enviarConfiguracion (&DistAntenasLat); };

  addAndMakeVisible (DistAntenaTrasera);
  DistAntenaTrasera.onChange = [this] { enviarConfiguracion (&DistAntenaTrasera); };
}

void SourceConfig::poblar() {
  for (int i = 0; i < 65; ++i) {
    NumFueVir.addItem (juce::String (i), i + 1);
    NumFueReaFront.addItem (juce::String (i), i + 1);
    NumFueReaLat.addItem (juce::String (i), i + 1);
    NumFueReaTras.addItem (juce::String (i), i + 1);
  }

  for (int i = 0; i < 200; ++i) {
    DisEntreFueRea.addItem (juce::String (100 + (i * 5)) + " mm", i + 1);
  }

  for (int i = 0; i < 40; ++i) {
    DistAntenaFront.addItem (juce::String ((float) 1 + (i * 0.2f)) + " m", i + 1);
    DistAntenasLat.addItem (juce::String ((float) 1 + (i * 0.1f)) + " m", i + 1);
    DistAntenaTrasera.addItem (juce::String ((float) 1 + (i * 0.2f)) + " m", i + 1);
  }
}

void SourceConfig::repoblar() {
  NumFueVir.clear();
  NumFueReaFront.clear();
  NumFueReaLat.clear();
  NumFueReaTras.clear();
  DisEntreFueRea.clear();
  DistAntenaFront.clear();
  DistAntenasLat.clear();
  DistAntenaTrasera.clear();

  poblar();
}

void SourceConfig::actualizarSeleccion() {
}

void SourceConfig::paint (juce::Graphics& g) {
  int MargenSuperior = 50;
  int MargenEntreComps = 40;
  int AnchoX = 140;
  int MargenIzqTexto = 10;

  g.fillAll (getLookAndFeel().findColour (juce::PopupMenu::backgroundColourId));
  g.setColour (juce::Colours::white);
  g.setFont (14.0f);
  g.drawText ("Fuentes:", MargenIzqTexto, 5, 190, 30, juce::Justification::centred);
  g.drawLine (10, 40, 210, 40);

  g.setFont (13.0f);
  g.drawText ("Fuentes Virtuales:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText ("Fuentes Reales Front.:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText ("Fuentes Reales Lat.:", MargenIzqTexto, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText ("Fuentes Reales Tras.:", MargenIzqTexto, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

  g.setFont (14.0f);
  g.drawText ("Distancia entre fuentes reales:", MargenIzqTexto, 255, 190, 30, juce::Justification::centred);
  g.drawLine (10, 290, 210, 290);

  g.setFont (13.0f);
  g.drawText ("Dist. fuentes reales:", MargenIzqTexto, (4 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
  g.drawText ("Dist. antena frontal:", MargenIzqTexto, (5 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
  g.drawText ("Dist. antenas lat.:", MargenIzqTexto, (6 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
  g.drawText ("Dist. antena trasera:", MargenIzqTexto, (7 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20, juce::Justification::left);
}

void SourceConfig::resized() {
  int MargenSuperior = 50;
  int MargenEntreComps = 40;
  int DisX = 130;
  int AnchoX = 80;

  NumFueVir.setBounds (DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  NumFueReaFront.setBounds (DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  NumFueReaLat.setBounds (DisX, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  NumFueReaTras.setBounds (DisX, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

  DisEntreFueRea.setBounds (DisX, (4 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
  DistAntenaFront.setBounds (DisX, (5 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
  DistAntenasLat.setBounds (DisX, (6 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
  DistAntenaTrasera.setBounds (DisX, (7 * MargenEntreComps) + (MargenSuperior * 3), AnchoX, 20);
}

void SourceConfig::flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber) {
  juce::ignoreUnused (minNumber);
  if (chans[index]) {
    if (index >= maxNumber)
      chans.setBit (index, 0);
  } else {
    if (index < maxNumber)
      chans.setBit (index, true);
  }
}

void SourceConfig::enviarConfiguracion (juce::ComboBox* comp) {
  if (comp == &NumFueVir) {
    if (comp->getSelectedId() - 1 != sourceConfigSettings->inputChannels) {
      auto numInputsSelected = comp->getSelectedId() - 1;

      auto deviceSetup = sourceConfigSettings->deviceManager->getAudioDeviceSetup();

      for (int p = 0; p < 256; p++) {
        flipBit (deviceSetup.inputChannels, p, 2, numInputsSelected);
      }
      sourceConfigSettings->deviceManager->initialise(numInputsSelected, deviceSetup.outputChannels.getHighestBit() + 1, nullptr, true, " ", &deviceSetup);

      auto NumInputs = sourceConfigSettings->deviceManager->getAudioDeviceSetup().inputChannels.getHighestBit() + 1;
      if (NumInputs != numInputsSelected) {
        sourceConfigSettings->inputChannels = NumInputs;
        std::cout << "Number of inputs changeg to: " << NumInputs << "\n";
      }

      sourceConfigSettings->inputChannels = NumInputs;
    }
  }
}
#pragma region DSPConfig

DSPConfig::DSPConfig()
  : dspSettings (nullptr) {
}

DSPConfig::~DSPConfig() {
}

void DSPConfig::Inicializar (Settings* newSettings) {
  dspSettings = newSettings;
  repoblar();

  addAndMakeVisible (DispEntrada);
  DispEntrada.onChange = [this] { enviarConfiguracion (&DispEntrada); };

  addAndMakeVisible (DispSalida);
  DispSalida.onChange = [this] { enviarConfiguracion (&DispSalida); };

  addAndMakeVisible (FrecMuestreo);
  FrecMuestreo.onChange = [this] { enviarConfiguracion (&FrecMuestreo); };

  addAndMakeVisible (TamDeBuffer);
  TamDeBuffer.onChange = [this] { enviarConfiguracion (&TamDeBuffer); };

  addAndMakeVisible (NumEntradas);
  NumEntradas.onChange = [this] { enviarConfiguracion (&NumEntradas); };

  addAndMakeVisible (NumSalidas);
  NumSalidas.onChange = [this] { enviarConfiguracion (&NumSalidas); };
}

void DSPConfig::poblar() {
  DispEntrada.addItemList (dspSettings->availableAudioDevices, 1);
  DispSalida.addItemList (dspSettings->availableAudioDevices, 1);

  for (int i = 0; i < dspSettings->availableSampleRates.size(); i++) {
    FrecMuestreo.addItem (juce::String (dspSettings->availableSampleRates.getUnchecked (i)), i + 1);
  }
  for (int i = 0; i < dspSettings->availableBufferSizes.size(); i++) {
    TamDeBuffer.addItem (juce::String (dspSettings->availableBufferSizes.getUnchecked (i)), i + 1);
  }

  DispEntrada.setSelectedItemIndex (dspSettings->inputDeviceIndex); //Completar
  DispSalida.setSelectedItemIndex (dspSettings->outputDeviceIndex); //Completar
  FrecMuestreo.setSelectedItemIndex (dspSettings->availableSampleRates.indexOf (dspSettings->sampleRate)); //Completar
  TamDeBuffer.setSelectedItemIndex (dspSettings->availableBufferSizes.indexOf (dspSettings->bufferSize)); //Completar

  for (int i = 0; i < 16; ++i) {
    NumEntradas.addItem (juce::String (i), i + 1);
    NumSalidas.addItem (juce::String (i), i + 1);
  }
}

void DSPConfig::repoblar() {
  configurado = false;
  DispEntrada.clear();
  DispSalida.clear();
  FrecMuestreo.clear();
  TamDeBuffer.clear();

  NumEntradas.clear();
  NumSalidas.clear();
  poblar();

  configurado = true;
}

void DSPConfig::paint (juce::Graphics& g) {
  int MargenSuperior = 50;
  int MargenEntreComps = 40;
  int AnchoX = 140;
  int MargenIzqTexto = 10;

  g.fillAll (getLookAndFeel().findColour (juce::PopupMenu::backgroundColourId));
  g.setColour (juce::Colours::white);
  g.setFont (14.0f);
  g.drawText ("Dispositivos E/S:", 5, 5, 190, 30, juce::Justification::centred);
  g.drawLine (10, 40, 210, 40);

  g.setFont (13.0f);
  g.drawText ("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText ("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

  g.setFont (14.0f);
  g.drawText ("Preferencia de dispositivos:", 5, 165, 190, 30, juce::Justification::centred);
  g.drawLine (10, 200, 210, 200);

  g.setFont (13.0f);
  g.drawText ("Frec. de muestreo:", MargenIzqTexto, (4 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText (juce::CharPointer_UTF8 ("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (5 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);

  g.setFont (14.0f);
  g.drawText ("IO:", 5, 325, 190, 30, juce::Justification::centred);
  g.drawLine (10, 360, 210, 360);
  g.setFont (13.0f);
  g.drawText ("Entradas:", MargenIzqTexto, (8 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
  g.drawText (juce::CharPointer_UTF8 ("Salidas:"), MargenIzqTexto, (9 * MargenEntreComps) + (MargenSuperior), AnchoX, 20, juce::Justification::left);
}

void DSPConfig::resized() {
  int MargenSuperior = 50;
  int MargenEntreComps = 40;
  int DisX = 110;
  int AnchoX = 105;

  DispEntrada.setBounds (DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  DispSalida.setBounds (DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

  FrecMuestreo.setBounds (DisX, (4 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  TamDeBuffer.setBounds (DisX, (5 * MargenEntreComps) + MargenSuperior, AnchoX, 20);

  NumEntradas.setBounds (DisX, (8 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
  NumSalidas.setBounds (DisX, (9 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
}

void DSPConfig::enviarConfiguracion (juce::ComboBox* comp) {
  if (configurado) {
    if (comp == &DispEntrada) {
      if (comp->getSelectedId() - 1 != dspSettings->inputDeviceIndex) {
        dspSettings->inputDeviceIndex = comp->getSelectedId() - 1;
      }
    } else if (comp == &DispSalida) {
      if (comp->getSelectedId() - 1 != dspSettings->outputDeviceIndex) {
        dspSettings->outputDeviceIndex = comp->getSelectedId() - 1;
      }
    } else if (comp == &FrecMuestreo) {
      if (dspSettings->availableSampleRates.getUnchecked (comp->getSelectedId() - 1) != dspSettings->sampleRate) {
        dspSettings->sampleRate = dspSettings->availableSampleRates.getUnchecked (comp->getSelectedId() - 1);
      }
    } else if (comp == &TamDeBuffer) {
      if (dspSettings->availableBufferSizes.getUnchecked (comp->getSelectedId() - 1) != dspSettings->bufferSize) {
        dspSettings->bufferSize = dspSettings->availableBufferSizes.getUnchecked (comp->getSelectedId() - 1);
      }
    } else if (comp == &NumEntradas) {
    }
  }
}
#pragma endregion
