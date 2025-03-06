#include "MainComponent.h"

//==============================================================================
MainComponent::MainComponent()
{
    setSize (800, 600);
    //** Dly Vars
    dlyVars.tresholdDetect = 0.05f;
    dlyVars.trackRef = 0;
    dlyVars.InterpNumSpls = 500;
    dlyVars.inChannels = 16;
    dlyVars.OutChannels = 2;
    dlyVars.XcorrWindowSize = 4096;
    dlyVars.maxDelayInSpl = 800;
    dlyVars.ringBuffer = &mRingBuffer;
    //** Dly Vars
    
    // Some platforms require permissions to open input channels so request that here
    if (juce::RuntimePermissions::isRequired (juce::RuntimePermissions::recordAudio)
        && ! juce::RuntimePermissions::isGranted (juce::RuntimePermissions::recordAudio))
    {
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio,
                                           [&] (bool granted) { setAudioChannels (granted ? 2 : 0, 2); });
    }
    else
    {
        // Specify the number of input and output channels that we want to open
        //setAudioChannels (16, 2);
    }
    // - Config Audio Device
    setAudioChannels (dlyVars.inChannels, dlyVars.OutChannels);
    mRMAudioDevice.Initialise(&DeviceManager, dlyVars.inChannels, dlyVars.OutChannels);
    
    dlyVars.DeviceManager = &DeviceManager;
    dlyVars.DisposivosDeAudioDisponibles = mRMAudioDevice.getIODevicesArray();
    dlyVars.FrecsMuestreoDisponibles = mRMAudioDevice.getAvailableSampleRates();
    dlyVars.TamsDeBufferDisponibles = mRMAudioDevice.getAvailableBufferSizes();
    dlyVars.IdxDispEntrada = mRMAudioDevice.getInputDeviceIdx();
    dlyVars.IdxDispSalida = mRMAudioDevice.getOutputDeviceIdx();
    
    // Check max ins and outs
    if (mRMAudioDevice.getMaxInputNumberChannels() < dlyVars.inChannels) {
        dlyVars.inChannels = mRMAudioDevice.getMaxInputNumberChannels();
        std::cout << "Number of inputs changeg to: " << mRMAudioDevice.getMaxInputNumberChannels() <<"\n";
    }
    if (mRMAudioDevice.getMaxOutputNumberChannels() < dlyVars.OutChannels) {
        dlyVars.OutChannels = mRMAudioDevice.getMaxOutputNumberChannels();
        std::cout << "Number of outputs changeg to: " << mRMAudioDevice.getMaxOutputNumberChannels() <<"\n";
    }
    
    // Config GUI
    
    //mDlyComp_GUI.init(&dlyVars);
    addAndMakeVisible(mDlyComp_GUI);
    mDlyComp_GUI.ConfigurarVisu(&dlyVars);
}

MainComponent::~MainComponent()
{
    // This shuts down the audio device and clears the audio source.
    shutdownAudio();
    mRingBuffer.Deallocate();
}

//==============================================================================
void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    // Initialise Array´s
    for (int Ch = 0; Ch < dlyVars.inChannels; Ch++)
    {
    //ultimo.set(i, slider1.getValue());  // OJOOOOO
        dlyVars.DelaysArrayAct.set(Ch, 0);
        dlyVars.DelaysArrayAnt.set(Ch, 0);
        dlyVars.ampMaxInst.set(Ch, dlyVars.tresholdDetect);
        dlyVars.ampMaxGlob.set(Ch, dlyVars.tresholdDetect);
        dlyVars.ampProm.set(Ch, 0.0f);
        dlyVars.CorrSumIdx.set(Ch, 0.0f);
    }
    
    // Initialise Processor
    dlyVars.bufferSize = samplesPerBlockExpected;
    dlyVars.FrecMuestreo = sampleRate;
    mProc.inicializar(&dlyVars);
    mProc.activarPistaParaAnalisis(1);
    mProc.activarPistaParaAnalisis(2);
    
    // Initialise Delay Line
    mRingBuffer.Allocate(dlyVars.inChannels, 65536);
    
    // Initialise GUI
    /*  OJO
    visu.actDatosInit();
     */
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    // add buffer to ringBuffer
    mRingBuffer.Store(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), 0);
    
    if (dlyVars.activateCompensation) {
        
        for (int Ch = 0; Ch < dlyVars.inChannels; Ch++) {

                
                int dlyNuevo = dlyVars.DelaysArrayAct.getUnchecked(Ch);
                int dlyViejo = dlyVars.DelaysArrayAnt.getUnchecked(Ch);
                
                if (dlyNuevo > dlyViejo+15 || dlyNuevo < dlyViejo-15) {
                        
                        bufferToFill.buffer->clear(Ch, 0, bufferToFill.buffer->getNumSamples());
                        mRingBuffer.FetchMovCrossFade(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), dlyViejo, dlyNuevo, Ch, Ch, dlyVars.InterpNumSpls);
                        
                        dlyVars.DelaysArrayAnt.set(Ch, dlyNuevo);
                    }
                    else
                    {
                        mRingBuffer.Fetch(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), dlyViejo, Ch, Ch);
                    }
                
            }
        }
    mProc.AnalizarCanales();
}

void MainComponent::releaseResources()
{
    // This will be called when the audio device stops, or when it is being
    // restarted due to a setting change.

    // For more details, see the help for AudioProcessor::releaseResources()
}

//==============================================================================


void MainComponent::resized()
{
    // This is called when the MainContentComponent is resized.
    // If you add any child components, this is where you should
    // update their positions.
    // ===============
    mDlyComp_GUI.setBounds(getLocalBounds().reduced(5));
    // ===============
}
