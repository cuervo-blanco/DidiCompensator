#pragma once
namespace audio_plugin::dsp {
struct Config {
    int bufferSize;
    int numWindows;
    int inputChannels;
    int correlationWindowSize;
    float minPeakDominancePercent = 7.0f;
};
} // namespace audio_plugin::dsp
