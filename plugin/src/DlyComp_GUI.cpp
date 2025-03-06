/*
  ==============================================================================

    DlyComp_GUI.cpp
    Created: 2 Aug 2021 10:35:57am
    Author:  Raymi Morales

  ==============================================================================
*/

#include <JuceHeader.h>
#include "DlyComp_GUI.h"

//==============================================================================
DlyComp_GUI::DlyComp_GUI(): TabComp(juce::TabbedButtonBar::TabsAtLeft)
{
    // In your constructor, you should add any child components, and
    // initialise any special settings that your component needs.

}

DlyComp_GUI::~DlyComp_GUI()
{
}

void DlyComp_GUI::ConfigurarVisu(dlyCompVars* mDlyCompVars)
{
    pDlyCompVars = mDlyCompVars;
    
    TabComp.addTab("==  Resumen  ==", juce::Colours::transparentBlack, &configResumen, true);
    TabComp.addTab(juce::CharPointer_UTF8 ("Configuraci\xc3\xb3n de fuentes"), juce::Colours::transparentBlack, &confFuentes, true);
    TabComp.addTab(juce::CharPointer_UTF8 ("Configuraci\xc3\xb3n de DSP"), juce::Colours::transparentBlack, &confDSP, true);
    
    addAndMakeVisible(TabComp);
    
    activarBotones();
    
}

void DlyComp_GUI::activarBotones() {
    
    confFuentes.Inicializar(pDlyCompVars);
    confDSP.Inicializar(pDlyCompVars);
    configResumen.Inicializar(pDlyCompVars);
    configResumen.GenerarResumen();
    //oscMon.repaint();
    
}

void DlyComp_GUI::paint (juce::Graphics& g)
{
    
}

void DlyComp_GUI::resized()
{
    // This method is where you should set the bounds of any child
    // components that your component contains..
   
    
    // ====
    
    TabComp.setBounds(0, 0, 251, getBounds().getHeight() - 70);
   // oscMon.setBounds(25, getBounds().getHeight() - 70, 225, 100);
    
    // ====
    
    
    
}


//======
#pragma mark -
#pragma mark ConfigResumen
#pragma mark -
//==============================================================================
ConfigResumen::ConfigResumen()
{
    
}

ConfigResumen::~ConfigResumen()
{
}

void ConfigResumen::Inicializar (dlyCompVars* mDlyCompVars) {
    
    pDlyCompVars = mDlyCompVars;
    
    cpuUsageText.setJustificationType (juce::Justification::right);
    
    DispEntradaLabel.setJustificationType (juce::Justification::right);
    addAndMakeVisible(DispEntradaLabel);
    DispSalidaLabel.setJustificationType (juce::Justification::right);
    addAndMakeVisible(DispSalidaLabel);
    FrecMuestreoLabel.setJustificationType (juce::Justification::right);
    addAndMakeVisible(FrecMuestreoLabel);
    TamBufferLabel.setJustificationType (juce::Justification::right);
    addAndMakeVisible(TamBufferLabel);
    
    addAndMakeVisible (&cpuUsageText);
    addAndMakeVisible(medDeNivel);
    
    /////
    //setNivel(0.1f);
    setCPUUsage(0.0f);

        GenerarResumen();
    
    
}

void ConfigResumen::GenerarResumen() {
    
    DispEntradaLabel.setText(pDlyCompVars->DisposivosDeAudioDisponibles.getReference(pDlyCompVars->IdxDispEntrada),  juce::dontSendNotification);
    DispSalidaLabel.setText(pDlyCompVars->DisposivosDeAudioDisponibles.getReference(pDlyCompVars->IdxDispSalida), juce::dontSendNotification);
    
    FrecMuestreoLabel.setText(juce::String(pDlyCompVars->FrecMuestreo), juce::dontSendNotification);
    TamBufferLabel.setText(juce::String(pDlyCompVars->bufferSize), juce::dontSendNotification);
    
    
}

void ConfigResumen::setCPUUsage (float usage) {
    cpuUsageText.setText(juce::String(usage).substring(0, 4) + " %", juce::dontSendNotification);
}

void ConfigResumen::setNivel (float nivel) {
    medDeNivel.setLevel(nivel);
    medDeNivel.dibujar();
}

void ConfigResumen::paint (juce::Graphics& g)
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 250;
    int MargenIzqTexto = 10;
    //float entraSonido =0.7f;
    
    g.fillAll(getLookAndFeel().findColour(juce::PopupMenu::backgroundColourId));
    g.setColour (juce::Colours::white);
    g.setFont (14.0f);
    g.drawText("Resumen:", 10, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);
    
    g.setFont (13.0f);
    g.drawText("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Frec. de muestreo:", MargenIzqTexto, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8 ("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    
    g.drawText("Nivel de entrada:", MargenIzqTexto, getLocalBounds().getHeight() - 80, AnchoX, 20, juce::Justification::left);
    g.drawText("Uso de CPU:", MargenIzqTexto, getLocalBounds().getHeight() - 50, AnchoX, 20, juce::Justification::left);
    
    g.setColour (juce::Colours::white);
}

void ConfigResumen::resized()
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 120;
    
    DispEntradaLabel.setBounds(100, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    DispSalidaLabel.setBounds(100, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    FrecMuestreoLabel.setBounds(100, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    TamBufferLabel.setBounds(100, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    
    medDeNivel.setBounds(160, getLocalBounds().getHeight() - 80, 40, 20);
    cpuUsageText.setBounds(100, getLocalBounds().getHeight() - 50, 100, 20);
}

//========


#pragma mark -
#pragma mark Input Level Meter
#pragma mark -

InputLevelMeter::InputLevelMeter ()
{
    //startTimerHz (20);
    //inputLevelGetter = manager.getInputLevelGetter();
}

InputLevelMeter::~InputLevelMeter()
{
}

void InputLevelMeter::dibujar()
{
    
    
    if (level > 0.005f)
    {
        repaint();
    }
    
    else
    {
        level = 0;
        repaint();
    }
}

void InputLevelMeter::paint (juce::Graphics& g)
{
    // (add a bit of a skew to make the level more obvious)
    getLookAndFeel().drawLevelMeter (g, getWidth(), getHeight(),
                                     (float) std::exp (std::log (level) / 3.0));
}

void InputLevelMeter::setLevel(float lev) {
    level = lev;
}
#pragma mark -
#pragma mark ConfFuentes
#pragma mark -
//==============================================================================
ConfFuentes::ConfFuentes()
{
}

ConfFuentes::~ConfFuentes()
{
}

void ConfFuentes::Inicializar (dlyCompVars* mDlyCompVars)
{
    pDlyCompVars = mDlyCompVars;
    //repoblar();
    if (NumFueVir.getNumItems() > 0) {
        repoblar();
    }
    else poblar();
    
    
    addAndMakeVisible(NumFueVir);
    NumFueVir.onChange  = [this] { enviarConfiguracion(&NumFueVir); };
    //NumFueVir.setSelectedItemIndex(pDlyCompVars->VirtualNbCh);
    
    addAndMakeVisible(NumFueReaFront);
    NumFueReaFront.onChange  = [this] { enviarConfiguracion(&NumFueReaFront); };
    //NumFueReaFront.setSelectedItemIndex(pDlyCompVars->NumFuentes.getUnchecked(mParams.PnumFRFrontal));
    
    addAndMakeVisible(NumFueReaLat);
    NumFueReaLat.onChange  = [this] { enviarConfiguracion(&NumFueReaLat); };
    //NumFueReaLat.setSelectedItemIndex(pDlyCompVars->NumFuentes.getUnchecked(mParams.PnumFRLateral));
    
    addAndMakeVisible(NumFueReaTras);
    NumFueReaTras.onChange  = [this] { enviarConfiguracion(&NumFueReaTras); };
    //NumFueReaTras.setSelectedItemIndex(pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRTrasero));
    
    addAndMakeVisible(DisEntreFueRea);
    DisEntreFueRea.onChange  = [this] { enviarConfiguracion(&DisEntreFueRea); };
    //int idx = ((pDlyCompVars->distanciasFuentesReales.getUnchecked(mParams.PDEntreFuentesReales)*1000)-100)/5;
    //DisEntreFueRea.setSelectedItemIndex(idx);
    
    addAndMakeVisible(DistAntenaFront);
    DistAntenaFront.onChange  = [this] { enviarConfiguracion(&DistAntenaFront); };
    //idx = (pDlyCompVars->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancoFrontal) - 1) / 0.2f;
    //DistAntenaFront.setSelectedItemIndex(idx);
    
    addAndMakeVisible(DistAntenasLat);
    DistAntenasLat.onChange  = [this] { enviarConfiguracion(&DistAntenasLat); };
    //idx = (pDlyCompVars->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancosLaterales) - 1) / 0.1f;
    //DBG(pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancosLaterales));
    //DistAntenasLat.setSelectedItemIndex(idx);
    
    addAndMakeVisible(DistAntenaTrasera);
    DistAntenaTrasera.onChange  = [this] { enviarConfiguracion(&DistAntenaTrasera); };
    //idx = (pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancoTrasero) - 1) / 0.2f;
    //DistAntenaTrasera.setSelectedItemIndex(idx);
    //NumFueVir, NumFueReaFront, NumFueReaLat, NumFueReaTras, DisEntreFueRea, DistAntenaFront, DistAntenasLat, DistAntenaTrasera;
}


void ConfFuentes::poblar () {
    
    for (int i = 0; i < 65; ++i) {
        NumFueVir.addItem(juce::String (i), i+1);
        NumFueReaFront.addItem(juce::String (i), i+1);
        NumFueReaLat.addItem(juce::String (i), i+1);
        NumFueReaTras.addItem(juce::String (i), i+1);
    }
    
    for (int i = 0; i < 200; ++i) {
        DisEntreFueRea.addItem(juce::String (100 + (i*5)) + " mm", i+1);
    }
    
    for (int i = 0; i < 40; ++i) {
        DistAntenaFront.addItem(juce::String ((float)1 + (i*0.2f)) + " m", i+1);
        DistAntenasLat.addItem(juce::String ((float)1 + (i*0.1f)) + " m", i+1);
        DistAntenaTrasera.addItem(juce::String ((float)1 + (i*0.2f)) + " m", i+1);
    }
}

void ConfFuentes::repoblar () {
    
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

void ConfFuentes::actualizarSeleccion () {
    //NumFueVir.setSelectedItemIndex(pDlyCompVars->VirtualNbCh);
    
    //NumFueReaLat.setSelectedItemIndex(pDlyCompVars->NumFuentes.getUnchecked(mParams.PnumFRLateral));
    //NumFueReaTras.setSelectedItemIndex(pDlyCompVars->NumFuentes.getUnchecked(mParams.PnumFRTrasero));
    
    
    //int idx = ((pDlyCompVars->distanciasFuentesReales.getUnchecked(mParams.PDEntreFuentesReales)*1000)-100)/5;
    //DisEntreFueRea.setSelectedItemIndex(idx);
    
    
    //idx = (pDlyCompVars->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancoFrontal) - 1) / 0.2f;
    //DistAntenaFront.setSelectedItemIndex(idx);
    
    
    //idx = (pDlyCompVars->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancosLaterales) - 1) / 0.1f;
    
    //DistAntenasLat.setSelectedItemIndex(idx);
    
    
    //idx = (pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancoTrasero) - 1) / 0.2f;
    //DistAntenaTrasera.setSelectedItemIndex(idx);
}

void ConfFuentes::paint (juce::Graphics& g)
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 140;
    int MargenIzqTexto = 10;
    
    g.fillAll(getLookAndFeel().findColour(juce::PopupMenu::backgroundColourId));
    g.setColour (juce::Colours::white);
    g.setFont (14.0f);
    g.drawText("Fuentes:", MargenIzqTexto, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);
    
    g.setFont (13.0f);
    g.drawText("Fuentes Virtuales:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Fuentes Reales Front.:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Fuentes Reales Lat.:", MargenIzqTexto, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Fuentes Reales Tras.:", MargenIzqTexto, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    
    g.setFont (14.0f);
    g.drawText("Distancia entre fuentes reales:", MargenIzqTexto, 255, 190, 30, juce::Justification::centred);
    g.drawLine(10, 290, 210, 290);
    
    g.setFont (13.0f);
    g.drawText("Dist. fuentes reales:", MargenIzqTexto, (4 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20, juce::Justification::left);
    g.drawText("Dist. antena frontal:", MargenIzqTexto, (5 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20, juce::Justification::left);
    g.drawText("Dist. antenas lat.:", MargenIzqTexto, (6 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20, juce::Justification::left);
    g.drawText("Dist. antena trasera:", MargenIzqTexto, (7 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20, juce::Justification::left);
    
}

void ConfFuentes::resized()
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int DisX = 130;
    int AnchoX = 80;
    
    NumFueVir.setBounds(DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    NumFueReaFront.setBounds(DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    NumFueReaLat.setBounds(DisX, (2 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    NumFueReaTras.setBounds(DisX, (3 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    
    DisEntreFueRea.setBounds(DisX, (4 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20);
    DistAntenaFront.setBounds(DisX, (5 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20);
    DistAntenasLat.setBounds(DisX, (6 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20);
    DistAntenaTrasera.setBounds(DisX, (7 * MargenEntreComps) + (MargenSuperior*3), AnchoX, 20);
}

void ConfFuentes::flipBit (juce::BigInteger& chans, int index, int minNumber, int maxNumber)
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

void ConfFuentes::enviarConfiguracion(juce::ComboBox* comp) {
    
    //for (auto* comp: comps) {
    if (comp == &NumFueVir) {
        if (comp->getSelectedId()-1 != pDlyCompVars->inChannels) {
            //pDlyCompVars->apagon = true;

            auto numInputsSelected = comp->getSelectedId()-1;

            auto deviceSetup = pDlyCompVars->DeviceManager->getAudioDeviceSetup();
           
            for (int p = 0; p < 256; p++) {
                flipBit(deviceSetup.inputChannels, p, 2, numInputsSelected);
            }
            pDlyCompVars->DeviceManager->initialise(numInputsSelected, deviceSetup.outputChannels.getHighestBit()+1, nullptr, true, " ", &deviceSetup);

            
            auto NumInputs = pDlyCompVars->DeviceManager->getAudioDeviceSetup().inputChannels.getHighestBit()+1;
            // Check max ins and outs
            if (NumInputs != numInputsSelected) {
                 pDlyCompVars->inChannels = NumInputs;
                 std::cout << "Number of inputs changeg to: " << NumInputs <<"\n";
             }
            
            pDlyCompVars->inChannels = NumInputs;
             
            //pDlyCompVars->apagon = false;
            
            // reiniciar cuadros dependientes de las entradas
            
            
        }
    }
 /*   else if (comp == &NumFueReaFront) {
        
        if (comp->getSelectedId()-1 != pDlyCompVars->NumFuentes.getUnchecked(mParams.PnumFRFrontal)) {
            pDlyCompVars->apagon = true;
            
            pDlyCompVars->NumFuentes.set(mParams.PnumFRFrontal, comp->getSelectedId()-1);
            pDlyCompVars->NumFuentes.set(mParams.PnumFRTotal, pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRFrontal)+pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRLateral)+pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRTrasero));
            //ver nueva
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueNumFRFront, true);
        }
    }
    else if (comp == &NumFueReaLat) {
        if (comp->getSelectedId()-1 != pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRLateral)) {
            pWFSProcConf->apagon = true;
            pWFSProcConf->NumFuentes.set(mParams.PnumFRLateral, comp->getSelectedId()-1);
            pWFSProcConf->NumFuentes.set(mParams.PnumFRTotal, pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRFrontal)+pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRLateral)+pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRTrasero));
            //ver nueva
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueNumFRLat, true);
        }
    }
    else if (comp == &NumFueReaTras) {
        if (comp->getSelectedId()-1 != pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRTrasero)) {
            pWFSProcConf->apagon = true;
            pWFSProcConf->NumFuentes.set(mParams.PnumFRTrasero, comp->getSelectedId()-1);
            pWFSProcConf->NumFuentes.set(mParams.PnumFRTotal, pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRFrontal)+pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRLateral)+pWFSProcConf->NumFuentes.getUnchecked(mParams.PnumFRTrasero));
            //ver nueva
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueNumFRTras, true);
        }
    }
    else if (comp == &DisEntreFueRea) {
        float dist = 100.0f + ((comp->getSelectedId()-1) * 5.0f);
        if (dist != pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDEntreFuentesReales) * 1000) {
            pWFSProcConf->distanciasFuentesReales.set(mParams.PDEntreFuentesReales, dist / 1000.0f);
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueDistEntreFR, true);
        }
    }
    else if (comp == &DistAntenaFront) {
        float dist = 1.0f + ((comp->getSelectedId()-1) * 0.2f);
        if (dist != pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancoFrontal)) {
            pWFSProcConf->distanciasFuentesReales.set(mParams.PDCentroBancoFrontal, dist);
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueDistAntFront, true);
        }
    }
    else if (comp == &DistAntenasLat) {
        float dist = 1.0f + ((comp->getSelectedId()-1) * 0.1f);
        if (dist != pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancosLaterales)) {
            pWFSProcConf->distanciasFuentesReales.set(mParams.PDCentroBancosLaterales, dist);
            //pWFSProcConf->DistAntLatAuto = false;
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueDistAntlat, true);
        }
    }
    else if (comp == &DistAntenaTrasera) {
        float dist = 1.0f + ((comp->getSelectedId()-1) * 0.2f);
        if (dist != pWFSProcConf->distanciasFuentesReales.getUnchecked(mParams.PDCentroBancoTrasero)) {
            pWFSProcConf->distanciasFuentesReales.set(mParams.PDCentroBancoTrasero, dist);
            pWFSProcConf->recalcular.set(mParams.PRecalcCambioFuentes, true);
            pWFSProcConf->DeltaFue.set(mParams.PRecalcFueDistAntTras, true);
        }
    }*/
    
}
#pragma mark -
#pragma mark ConfDSP
#pragma mark -
//==============================================================================
ConfDSP::ConfDSP()
{
}

ConfDSP::~ConfDSP()
{
}

void ConfDSP::Inicializar (dlyCompVars* mDlyCompVars)
{
    pDlyCompVars = mDlyCompVars;
    repoblar();
    
    addAndMakeVisible(DispEntrada);
    DispEntrada.onChange  = [this] { enviarConfiguracion(&DispEntrada); };
    
    
    addAndMakeVisible(DispSalida);
    DispSalida.onChange  = [this] { enviarConfiguracion(&DispSalida); };
    
    
    addAndMakeVisible(FrecMuestreo);
    FrecMuestreo.onChange  = [this] { enviarConfiguracion(&FrecMuestreo); };
    
    
    addAndMakeVisible(TamDeBuffer);
    TamDeBuffer.onChange  = [this] { enviarConfiguracion(&TamDeBuffer); };
    
    
    //Num IO NumEntradas, NumSalidas
    addAndMakeVisible(NumEntradas);
    NumEntradas.onChange  = [this] { enviarConfiguracion(&NumEntradas); };
    
    addAndMakeVisible(NumSalidas);
    NumSalidas.onChange  = [this] { enviarConfiguracion(&NumSalidas); };
}


void ConfDSP::poblar () {
    
    DispEntrada.addItemList(pDlyCompVars->DisposivosDeAudioDisponibles, 1);
    DispSalida.addItemList(pDlyCompVars->DisposivosDeAudioDisponibles, 1);
    
    for (int i = 0; i < pDlyCompVars->FrecsMuestreoDisponibles.size(); i++) {
        FrecMuestreo.addItem(juce::String (pDlyCompVars->FrecsMuestreoDisponibles.getUnchecked(i)), i+1);
    }
    for (int i = 0; i < pDlyCompVars->TamsDeBufferDisponibles.size(); i++) {
        TamDeBuffer.addItem(juce::String (pDlyCompVars->TamsDeBufferDisponibles.getUnchecked(i)), i+1);
    }
    
    DispEntrada.setSelectedItemIndex(pDlyCompVars->IdxDispEntrada); //Completar
    DispSalida.setSelectedItemIndex(pDlyCompVars->IdxDispSalida); //Completar
    FrecMuestreo.setSelectedItemIndex(pDlyCompVars->FrecsMuestreoDisponibles.indexOf(pDlyCompVars->FrecMuestreo)); //Completar
    TamDeBuffer.setSelectedItemIndex(pDlyCompVars->TamsDeBufferDisponibles.indexOf(pDlyCompVars->bufferSize)); //Completar
    
    //Num IO NumEntradas, NumSalidas
    for (int i = 0; i < 16; ++i) {
        NumEntradas.addItem(juce::String (i), i+1);
        NumSalidas.addItem(juce::String (i), i+1);
    }
}

void ConfDSP::repoblar () {
    configurado = false;
    DispEntrada.clear();
    DispSalida.clear();
    FrecMuestreo.clear();
    TamDeBuffer.clear();
    
    //Num IO NumEntradas, NumSalidas
    NumEntradas.clear();
    NumSalidas.clear();
    poblar();
    
    configurado = true;
}

void ConfDSP::paint (juce::Graphics& g)
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int AnchoX = 140;
    int MargenIzqTexto = 10;
    
    g.fillAll(getLookAndFeel().findColour(juce::PopupMenu::backgroundColourId));
    g.setColour (juce::Colours::white);
    g.setFont (14.0f);
    g.drawText("Dispositivos E/S:", 5, 5, 190, 30, juce::Justification::centred);
    g.drawLine(10, 40, 210, 40);
    
    g.setFont (13.0f);
    g.drawText("Disp. de entrada:", MargenIzqTexto, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText("Disp. de salida:", MargenIzqTexto, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    
    g.setFont (14.0f);
    g.drawText("Preferencia de dispositivos:", 5, 165, 190, 30, juce::Justification::centred);
    g.drawLine(10, 200, 210, 200);
    
    g.setFont (13.0f);
    g.drawText("Frec. de muestreo:", MargenIzqTexto, (4 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8 ("Tama\xc3\xb1o de Buffer:"), MargenIzqTexto, (5 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    
    //Num IO NumEntradas, NumSalidas
    
    g.setFont (14.0f);
    g.drawText("IO:", 5, 325, 190, 30, juce::Justification::centred);
    g.drawLine(10, 360, 210, 360);
    g.setFont (13.0f);
    g.drawText("Entradas:", MargenIzqTexto, (8 * MargenEntreComps) + MargenSuperior, AnchoX, 20, juce::Justification::left);
    g.drawText(juce::CharPointer_UTF8 ("Salidas:"), MargenIzqTexto, (9 * MargenEntreComps) + (MargenSuperior), AnchoX, 20, juce::Justification::left);
    
}

void ConfDSP::resized()
{
    int MargenSuperior = 50;
    int MargenEntreComps = 40;
    int DisX = 110;
    int AnchoX = 105;
    
    DispEntrada.setBounds(DisX, (0 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    DispSalida.setBounds(DisX, (1 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    
    FrecMuestreo.setBounds(DisX, (4 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    TamDeBuffer.setBounds(DisX, (5 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    
    //Num IO NumEntradas, NumSalidas
    NumEntradas.setBounds(DisX, (8 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
    NumSalidas.setBounds(DisX, (9 * MargenEntreComps) + MargenSuperior, AnchoX, 20);
}

void ConfDSP::enviarConfiguracion(juce::ComboBox* comp) {
    if(configurado) {
        //for (auto* comp: comps) {
        if (comp == &DispEntrada) {
            if (comp->getSelectedId()-1 != pDlyCompVars->IdxDispEntrada) {
                pDlyCompVars->IdxDispEntrada = comp->getSelectedId()-1;
                //pDlyCompVars->recalcular.set(mParams.PRecalcCambConf, true);
                //pDlyCompVars->DeltaConf.set(mParams.PRecalcConfDispEntrada, true);
            }
        }
        else if (comp == &DispSalida) {
            if (comp->getSelectedId()-1 != pDlyCompVars->IdxDispSalida) {
                pDlyCompVars->IdxDispSalida = comp->getSelectedId()-1;
                //pWFSProcConf->recalcular.set(mParams.PRecalcCambConf, true);
                //pWFSProcConf->DeltaConf.set(mParams.PRecalcConfDispSalida, true);
            }
        }
        else if (comp == &FrecMuestreo) {
            if (pDlyCompVars->FrecsMuestreoDisponibles.getUnchecked(comp->getSelectedId()-1) != pDlyCompVars->FrecMuestreo) {
                pDlyCompVars->FrecMuestreo = pDlyCompVars->FrecsMuestreoDisponibles.getUnchecked(comp->getSelectedId()-1);
                //pDlyCompVars->recalcular.set(mParams.PRecalcCambConf, true);
                //pDlyCompVars->DeltaConf.set(mParams.PRecalcConfFrecMuestreo, true);
            }
        }
        else if (comp == &TamDeBuffer) {
            if (pDlyCompVars->TamsDeBufferDisponibles.getUnchecked(comp->getSelectedId()-1) != pDlyCompVars->bufferSize) {
                pDlyCompVars->bufferSize = pDlyCompVars->TamsDeBufferDisponibles.getUnchecked(comp->getSelectedId()-1);
                //pDlyCompVars->recalcular.set(mParams.PRecalcCambConf, true);
                //pDlyCompVars->DeltaConf.set(mParams.PRecalcConfTamanoBuffer, true);
            }
        }
        //Num IO NumEntradas, NumSalidas
        else if (comp == &NumEntradas) {
           /* if (pDlyCompVars->FrecsMuestreoDisponibles.getUnchecked(comp->getSelectedId()-1) != pDlyCompVars->FrecMuestreo) {
                pDlyCompVars->FrecMuestreo = pDlyCompVars->FrecsMuestreoDisponibles.getUnchecked(comp->getSelectedId()-1);
                //pDlyCompVars->recalcular.set(mParams.PRecalcCambConf, true);
                //pDlyCompVars->DeltaConf.set(mParams.PRecalcConfFrecMuestreo, true);
            }*/
        }
        else if (comp == &NumSalidas) {
           /* if (pDlyCompVars->TamsDeBufferDisponibles.getUnchecked(comp->getSelectedId()-1) != pDlyCompVars->bufferSize) {
                pDlyCompVars->bufferSize = pDlyCompVars->TamsDeBufferDisponibles.getUnchecked(comp->getSelectedId()-1);
                //pDlyCompVars->recalcular.set(mParams.PRecalcCambConf, true);
                //pDlyCompVars->DeltaConf.set(mParams.PRecalcConfTamanoBuffer, true);
            }*/
        }
    }
}
