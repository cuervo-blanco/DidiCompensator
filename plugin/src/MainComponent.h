#pragma once

#include <JuceHeader.h>
#include "DlyComp_GUI.h"
#include "RM_IODevice.h"
#include "RMRingBuffer.h"
#include "DlyComp_Proc.h"

//==============================================================================
/*
    This component lives inside our window, and this is where you should put all
    your controls and content.
*/
class MainComponent  : public juce::AudioAppComponent
{
public:
    //==============================================================================
    MainComponent();
    ~MainComponent() override;

    //==============================================================================
    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    //==============================================================================
    void resized() override;

private:
    //==============================================================================
    // Your private member variables go here...


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    dlyCompVars dlyVars;
    
    juce::AudioDeviceManager DeviceManager;
    RMAudioDevice mRMAudioDevice;
    
    RMRingBuffer mRingBuffer;
    DlyComp_Proc mProc;
    
    DlyComp_GUI mDlyComp_GUI;
};
