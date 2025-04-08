#pragma once

#include <memory>
#include "DidiCompensate/Settings.h"

std::unique_ptr<audio_settings::Settings> makeTestSettings(int sampleRate = 48000, int bufferSize = 512, int fftSize = 1024);
void generateSine(std::vector<float>& buf, double fs, double freq, double phase);
void generateSawtooth(std::vector<float>& buf, double fs, double freq, double phase);
