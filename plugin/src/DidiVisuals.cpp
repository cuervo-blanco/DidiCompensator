#include "DidiCompensate/DidiVisuals.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <juce_audio_devices/juce_audio_devices.h>

DidiVisuals::DidiVisuals()
  : visualSettings (nullptr), TabComp (juce::TabbedButtonBar::TabsAtLeft)  {
}

DidiVisuals::~DidiVisuals() {
}

void DidiVisuals::ConfigurarVisu (DidiSettings* newSettings) {
  visualSettings = newSettings;
  TabComp.addTab ("==  Resumen  ==", juce::Colours::transparentBlack, &configResumen, true);
  TabComp.addTab (juce::CharPointer_UTF8 ("Configuraci\xc3\xb3n de fuentes"), juce::Colours::transparentBlack, &confFuentes, true);
  TabComp.addTab (juce::CharPointer_UTF8 ("Configuraci\xc3\xb3n de DSP"), juce::Colours::transparentBlack, &confDSP, true);

  addAndMakeVisible (TabComp);

  activarBotones();
}

void DidiVisuals::activarBotones() {
  if (!visualSettings) {
    DBG("Error: visualSettings is NULL in activarBotones");
    return;
  }
  confFuentes.Inicializar (visualSettings);
  confDSP.Inicializar (visualSettings);
  configResumen.Inicializar (visualSettings);
  configResumen.GenerarResumen();
  repaint();
}

void DidiVisuals::paint (juce::Graphics& g) {
  juce::ignoreUnused (g);
}

void DidiVisuals::resized() {
  // This method is where you should set the bounds of any child
  // components that your component contains..
  TabComp.setBounds (0, 0, 251, getBounds().getHeight() - 70);
  // oscMon.setBounds(25, getBounds().getHeight() - 70, 225, 100);
}

//======
#pragma mark -
#pragma mark ConfigResumen
#pragma mark -
ConfigResumen::ConfigResumen() : configSettings (nullptr) {
}

ConfigResumen::~ConfigResumen() {
}

void ConfigResumen::Inicializar (DidiSettings* newSettings) {
  if (!newSettings) {
    DBG("ConfigResumen::Inicializar received nullptr settings!");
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

void ConfigResumen::GenerarResumen() {
  DBG("GenerarResumen called");
  DBG("configSettings: " << (configSettings ? "Valid" : "NULL"));

  if (!configSettings) {
      DBG("configSettings is null! Skipping GenerarResumen()");
      return;
  }

  DBG("IdxDispEntrada: " << configSettings->IdxDispEntrada);
  DBG("IdxDispSalida: " << configSettings->IdxDispSalida);
  DBG("DisposivosDeAudioDisponibles size: " << configSettings->DisposivosDeAudioDisponibles.size());

  if (configSettings->IdxDispEntrada < 0 || configSettings->IdxDispEntrada >= configSettings->DisposivosDeAudioDisponibles.size()) {
      DBG("IdxDispEntrada out of range! Skipping.");
      return;
  }
  if (configSettings->IdxDispSalida < 0 || configSettings->IdxDispSalida >= configSettings->DisposivosDeAudioDisponibles.size()) {
      DBG("IdxDispSalida out of range! Skipping.");
      return;
  }

  if (configSettings->FrecMuestreo > 0) {
      FrecMuestreoLabel.setText (juce::String (configSettings->FrecMuestreo), juce::dontSendNotification);
  } else {
      DBG("Invalid FrecMuestreo value!");
  }
  if (configSettings->bufferSize > 0) {
      TamBufferLabel.setText(juce::String(configSettings->bufferSize), juce::dontSendNotification);
  } else {
      DBG("Invalid bufferSize value!");
  }

  DispEntradaLabel.setText (configSettings->DisposivosDeAudioDisponibles.getReference (configSettings->IdxDispEntrada), juce::dontSendNotification);
  DispSalidaLabel.setText (configSettings->DisposivosDeAudioDisponibles.getReference (configSettings->IdxDispSalida), juce::dontSendNotification);
}

void ConfigResumen::setCPUUsage (float usage) {
  cpuUsageText.setText (juce::String (usage).substring (0, 4) + " %", juce::dontSendNotification);
}

void ConfigResumen::setNivel (float newNivel) {
  medDeNivel.setLevel (newNivel);
  medDeNivel.dibujar();
}

void ConfigResumen::paint (juce::Graphics& g) {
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

void ConfigResumen::resized() {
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

#pragma mark -
#pragma mark Input Level Meter
#pragma mark -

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
#pragma mark -
#pragma mark ConfFuentes
#pragma mark -

ConfFuentes::ConfFuentes() : confFuentesSettings (nullptr) {
}

ConfFuentes::~ConfFuentes() {
}

void ConfFuentes::Inicializar (DidiSettings* newSettings) {
  confFuentesSettings = newSettings;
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

void ConfFuentes::poblar() {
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

void ConfFuentes::repoblar() {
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

void ConfFuentes::actualizarSeleccion() {
}

void ConfFuentes::paint (juce::Graphics& g) {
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

void ConfFuentes::resized() {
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

void ConfFuentes::flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber) {
  juce::ignoreUnused (minNumber);
  if (chans[index]) {
    if (index >= maxNumber)
      chans.setBit (index, 0);
  } else {
    if (index < maxNumber)
      chans.setBit (index, true);
  }
}

void ConfFuentes::enviarConfiguracion (juce::ComboBox* comp) {
  if (comp == &NumFueVir) {
    if (comp->getSelectedId() - 1 != confFuentesSettings->inChannels) {
      auto numInputsSelected = comp->getSelectedId() - 1;

      auto deviceSetup = confFuentesSettings->DeviceManager->getAudioDeviceSetup();

      for (int p = 0; p < 256; p++) {
        flipBit (deviceSetup.inputChannels, p, 2, numInputsSelected);
      }
      confFuentesSettings->DeviceManager->initialise (numInputsSelected, deviceSetup.outputChannels.getHighestBit() + 1, nullptr, true, " ", &deviceSetup);

      auto NumInputs = confFuentesSettings->DeviceManager->getAudioDeviceSetup().inputChannels.getHighestBit() + 1;
      if (NumInputs != numInputsSelected) {
        confFuentesSettings->inChannels = NumInputs;
        std::cout << "Number of inputs changeg to: " << NumInputs << "\n";
      }

      confFuentesSettings->inChannels = NumInputs;
    }
  }
}
#pragma mark -
#pragma mark ConfDSP
#pragma mark -

ConfDSP::ConfDSP() : dspSettings (nullptr) {
}

ConfDSP::~ConfDSP() {
}

void ConfDSP::Inicializar (DidiSettings* newSettings) {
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

void ConfDSP::poblar() {
  DispEntrada.addItemList (dspSettings->DisposivosDeAudioDisponibles, 1);
  DispSalida.addItemList (dspSettings->DisposivosDeAudioDisponibles, 1);

  for (int i = 0; i < dspSettings->FrecsMuestreoDisponibles.size(); i++) {
    FrecMuestreo.addItem (juce::String (dspSettings->FrecsMuestreoDisponibles.getUnchecked (i)), i + 1);
  }
  for (int i = 0; i < dspSettings->TamsDeBufferDisponibles.size(); i++) {
    TamDeBuffer.addItem (juce::String (dspSettings->TamsDeBufferDisponibles.getUnchecked (i)), i + 1);
  }

  DispEntrada.setSelectedItemIndex (dspSettings->IdxDispEntrada); //Completar
  DispSalida.setSelectedItemIndex (dspSettings->IdxDispSalida); //Completar
  FrecMuestreo.setSelectedItemIndex (dspSettings->FrecsMuestreoDisponibles.indexOf (dspSettings->FrecMuestreo)); //Completar
  TamDeBuffer.setSelectedItemIndex (dspSettings->TamsDeBufferDisponibles.indexOf (dspSettings->bufferSize)); //Completar

  for (int i = 0; i < 16; ++i) {
    NumEntradas.addItem (juce::String (i), i + 1);
    NumSalidas.addItem (juce::String (i), i + 1);
  }
}

void ConfDSP::repoblar() {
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

void ConfDSP::paint (juce::Graphics& g) {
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

void ConfDSP::resized() {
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

void ConfDSP::enviarConfiguracion (juce::ComboBox* comp) {
  if (configurado) {
    if (comp == &DispEntrada) {
      if (comp->getSelectedId() - 1 != dspSettings->IdxDispEntrada) {
        dspSettings->IdxDispEntrada = comp->getSelectedId() - 1;
      }
    } else if (comp == &DispSalida) {
      if (comp->getSelectedId() - 1 != dspSettings->IdxDispSalida) {
        dspSettings->IdxDispSalida = comp->getSelectedId() - 1;
      }
    } else if (comp == &FrecMuestreo) {
      if (dspSettings->FrecsMuestreoDisponibles.getUnchecked (comp->getSelectedId() - 1) != dspSettings->FrecMuestreo) {
        dspSettings->FrecMuestreo = dspSettings->FrecsMuestreoDisponibles.getUnchecked (comp->getSelectedId() - 1);
      }
    } else if (comp == &TamDeBuffer) {
      if (dspSettings->TamsDeBufferDisponibles.getUnchecked (comp->getSelectedId() - 1) != dspSettings->bufferSize) {
        dspSettings->bufferSize = dspSettings->TamsDeBufferDisponibles.getUnchecked (comp->getSelectedId() - 1);
      }
    } else if (comp == &NumEntradas) {
    }
  }
}
