#include "../../support/ProcessorAccess.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <doctest/doctest.h>

TEST_CASE("host parameters preserve recorded voice timing with variable callbacks and either reference")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(
        format.createReaderFor(new juce::FileInputStream(juce::File(RECORDED_AUDIO_FIXTURE)), true));
    REQUIRE(reader != nullptr);
    REQUIRE(reader->sampleRate == doctest::Approx(44100));
    juce::AudioBuffer<float> voice(1, static_cast<int>(reader->lengthInSamples));
    REQUIRE(reader->read(&voice, 0, voice.getNumSamples(), 0, true, false));
    const auto sample = [&](int n) { return n >= 0 && n < voice.getNumSamples() ? voice.getSample(0, n) : 0.0f; };
    const auto delayed = [&](double n) {
        const auto whole = static_cast<int>(std::floor(n));
        return sample(whole) + static_cast<float>(n - whole) * (sample(whole + 1) - sample(whole));
    };

    for(const auto delay : {44.1, 882.0, 1323.0})
        for(const auto reference : {0, 1})
            for(const auto preview : {0, didi_compensator::processing::maximumLookaheadIndex}) {
                CAPTURE(delay);
                CAPTURE(reference);
                CAPTURE(preview);
                didi_compensator::testing::ProcessorAccess processor;
                const auto parameter = [&](const char* id, float value) {
                    auto* p = processor.getValueTreeState().getParameter(id);
                    REQUIRE(p != nullptr);
                    p->setValueNotifyingHost(p->convertTo0to1(value));
                };
                parameter("minimumConfidence", 0);
                parameter("analysisThreshold", -80);
                parameter("referenceChannel", static_cast<float>(reference));
                parameter("lookahead", static_cast<float>(preview));
                processor.prepareToPlay(44100, 128);
                const auto latency = didi_compensator::processing::lookaheadSamples(preview, 44100);
                CHECK(processor.getLatencySamples() == latency);
                juce::MidiBuffer midi;
                float peakResidual = 0, maximumLagError = 0, minimumPost = 1;
                int offset = 0;
                for(int callback = 0; offset < voice.getNumSamples() + latency; ++callback) {
                    const auto size = std::array {16, 32, 64, 128, 256, 511}[static_cast<size_t>(callback % 6)];
                    juce::AudioBuffer<float> block(2, size);
                    for(int n = 0; n < size; ++n) {
                        block.setSample(0, n, sample(offset + n));
                        block.setSample(1, n, delayed(offset + n - delay));
                    }
                    processor.processBlock(block, midi);
                    if(offset >= 44100 + latency) {
                        const auto state = processor.getUiState();
                        const auto& path = state.channels[static_cast<size_t>(1 - reference)];
                        maximumLagError = std::max(
                            maximumLagError,
                            static_cast<float>(std::abs(path.trackedLagSamples - (reference == 0 ? delay : -delay))));
                        if(path.postCorrelationAvailable)
                            minimumPost = std::min(minimumPost, path.postCorrelation);
                        for(int n = 0; n < size; ++n)
                            for(int ch = 0; ch < 2; ++ch)
                                peakResidual =
                                    std::max(peakResidual,
                                             std::abs(block.getSample(ch, n) - delayed(offset + n - latency - delay)));
                    }
                    offset += size;
                }
                CHECK(maximumLagError < 0.01f);
                CHECK(peakResidual < 1e-5f);
                CHECK(minimumPost > 0.9999f);
                processor.releaseResources();
            }
}
