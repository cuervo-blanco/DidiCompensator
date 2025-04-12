#include "DidiCompensate/BufferDelay.h"
#include <juce_audio_basics/juce_audio_basics.h>


//==============================================================================
BufferDelay::BufferDelay()
{
    // In your constructor, you should add any child components, and
    // initialise any special settings that your component needs.

}

BufferDelay::~BufferDelay()
{
}

void BufferDelay::initialize(int numCh, int buffSize, int numVueltas) {
    dataBuffer.setSize(numCh, buffSize*numVueltas);
    bufferSize = buffSize;
    relBuff = numVueltas;
}

void BufferDelay::pushBuffer(int numCh, const float* inData) {
    dataBuffer.copyFrom(numCh, writeIdx*bufferSize, inData, bufferSize);
    writeIdx = (writeIdx + 1) % relBuff;
}

void BufferDelay::pushBuffer(juce::AudioBuffer<float>* inData) {
    for (int channel = 0; channel < inData->getNumChannels(); ++channel) {
        auto* pInData = inData->getReadPointer(channel);
        dataBuffer.copyFrom(channel, writeIdx*bufferSize, pInData, bufferSize);
    }
    writeIdx = (writeIdx + 1) % relBuff;
}

juce::AudioBuffer<float> BufferDelay::getBufferCompleto(int Ch) {

    juce::AudioBuffer<float> res;
    res.setSize(1, dataBuffer.getNumSamples());
    if (writeIdx == 0) {
        res.copyFrom(0, 0, dataBuffer, Ch, 0, dataBuffer.getNumSamples());
    }
    else {
        res.copyFrom(0, 0, dataBuffer, Ch, writeIdx*bufferSize, dataBuffer.getNumSamples()-(writeIdx*bufferSize));
        res.copyFrom(0, dataBuffer.getNumSamples()-(writeIdx*bufferSize), dataBuffer, Ch, 0,writeIdx*bufferSize);
        }
    return res;
}

const float* BufferDelay::getBufferCompletoPtr(int Ch) {

    tmpBuffer.clear();
    tmpBuffer.setSize(1, dataBuffer.getNumSamples());
    if (writeIdx == 0) {
        tmpBuffer.copyFrom(0, 0, dataBuffer, Ch, 0, dataBuffer.getNumSamples());
    }
    else {
        tmpBuffer.copyFrom(0, 0, dataBuffer, Ch, writeIdx*bufferSize, dataBuffer.getNumSamples()-(writeIdx*bufferSize));
        tmpBuffer.copyFrom(0, dataBuffer.getNumSamples()-(writeIdx*bufferSize), dataBuffer, Ch, 0,writeIdx*bufferSize);
        //tmpBuffer.copyFrom(<#int destChannel#>, <#int destStartSample#>, <#const AudioBuffer<float> &source#>, <#int sourceChannel#>, <#int sourceStartSample#>, <#int numSamples#>)
        }

    const float* res = tmpBuffer.getReadPointer(0);

    return res;

}

juce::AudioBuffer<float> BufferDelay::getLastBuffer(int Ch) {
    juce::AudioBuffer<float> res;
    res.setSize(1, bufferSize);
    if (writeIdx == 0) {
        int idx = dataBuffer.getNumSamples() - bufferSize - 1;
        res.copyFrom(0, 0, dataBuffer, Ch, idx, bufferSize);
    }
    else {
        res.copyFrom(0, 0, dataBuffer, Ch, (writeIdx-1)*bufferSize, bufferSize);
    }
    return res;
}

float BufferDelay::getMax(int Ch) {
    float maxSample = 0;
    for (int i = 0; i < dataBuffer.getNumSamples(); i++) {
        float actSample = dataBuffer.getSample(Ch, i);
        if (actSample > maxSample) {
            maxSample = actSample;
        }
    }
    return maxSample;
}

float BufferDelay::getMaxLast(int Ch) {
    float maxSample = 0;
    int idx = 0;

    if (writeIdx == 0) {
        idx = relBuff - 1;
    }
    else {
        idx = writeIdx - 1;
    }

    for (int i = idx*bufferSize; i < (idx+1)*bufferSize; i++) {
        float actSample = dataBuffer.getSample(Ch, i);
        if (actSample > maxSample) {
            maxSample = actSample;
        }
    }
    return maxSample;
}

float BufferDelay::getMaxMiddle(int Ch) {
    float maxSample = 0;
    int difPosAnalisis = relBuff/2;
    int in = 0;
    if (writeIdx-1 >= difPosAnalisis) {
        in = (writeIdx-1) - difPosAnalisis;
    }
    else {
        in = relBuff - (difPosAnalisis - (writeIdx-1));
    }

    for (int i = in*bufferSize; i < (in+1)*bufferSize; i++) {
        float actSample = dataBuffer.getSample(Ch, i);
        if (actSample > maxSample) {
            maxSample = actSample;
        }
    }
    return maxSample;
}

float BufferDelay::getProm(int Ch) {
    float promSample = 0;
    for (int i = 0; i < dataBuffer.getNumSamples(); i++) {
        promSample += abs(dataBuffer.getSample(Ch, i));
    }
    promSample = promSample/dataBuffer.getNumSamples();
    return promSample;
}
