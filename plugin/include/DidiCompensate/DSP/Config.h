#pragma once
namespace audio_plugin::dsp {
struct Config {
    int bufferSize;
    int numWindows;
    int inputChannels;
    int correlationWindowSize;
};
} // namespace audio_plugin::dsp
