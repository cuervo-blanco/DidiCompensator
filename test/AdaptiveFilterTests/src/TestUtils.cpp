#include "TestUtils.h"

std::unique_ptr<audio_settings::Settings> makeTestSettings(int sampleRate, int bufferSize, int fftSize) {
    auto settings = 
      std::make_unique<audio_settings::Settings>(nullptr, nullptr, audio_settings::RuntimeMode::Plugin);
    settings->setDefaultBufferSettings(sampleRate, bufferSize);
    settings->compensationSettings().crossCorrelationWindowSize = fftSize;
    return settings;
}

void generateSine(std::vector<float>& buf, double fs, double freq, double phase) {
    const int N = static_cast<int>(buf.size());
    const double w = 2.0 * juce::MathConstants<double>::pi * freq / fs;
    for (int n = 0; n < N; ++n)
        buf[static_cast<size_t>(n)] = static_cast<float>(std::sin(w * n + phase));
}

void generateSawtooth(std::vector<float>& buf, double fs, double freq, double phase) {
    const int N = static_cast<int>(buf.size());
    const double T = fs / freq;
    for (int n = 0; n < N; ++n)
        buf[static_cast<size_t>(n)] = static_cast<float>(2.0 * ((n + phase * T / (2.0 * juce::MathConstants<double>::pi)) / T - std::floor(0.5 + (n + phase * T / (2.0 * juce::MathConstants<double>::pi)) / T)));
}
