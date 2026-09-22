#include "DidiCompensator/processing/AlignmentEngine.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <doctest/doctest.h>
#include <iostream>
#include <fstream>

using namespace didi_compensator::processing;
namespace {
auto loadVoice() -> juce::AudioBuffer<float>
{
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(
        format.createReaderFor(new juce::FileInputStream(juce::File(RECORDED_AUDIO_FIXTURE)), true));
    REQUIRE(reader != nullptr);
    REQUIRE(reader->sampleRate == doctest::Approx(44100.0));
    REQUIRE(reader->numChannels == 1);
    REQUIRE(reader->lengthInSamples == 882000);
    juce::AudioBuffer<float> audio(1, static_cast<int>(reader->lengthInSamples));
    REQUIRE(reader->read(&audio, 0, audio.getNumSamples(), 0, true, false));
    return audio;
}
auto at(const juce::AudioBuffer<float>& audio, int position) -> float
{
    return position >= 0 && position < audio.getNumSamples() ? audio.getSample(0, position) : 0.0f;
}
auto atFractional(const juce::AudioBuffer<float>& audio, double position) -> float
{
    const auto n = static_cast<int>(std::floor(position));
    const auto mix = static_cast<float>(position - n);
    return at(audio, n) + mix * (at(audio, n + 1) - at(audio, n));
}
} // namespace

TEST_CASE("recorded voice never loses a settled in-range delay across window sizes and confidence floors")
{
    const auto original = loadVoice();
    for(const auto rate : {44100.0, 48000.0}) {
        juce::AudioBuffer<float> voice(1, static_cast<int>(20 * rate));
        for(int n = 0; n < voice.getNumSamples(); ++n)
            voice.setSample(0, n, atFractional(original, n * 44100.0 / rate));
        for(const auto windowIndex : {0, 1, 2, 3})
            for(const auto fraction : {0.0, 0.375})
                for(const auto floor : {0.0f, 0.1f, 0.5f})
                    for(const auto proportion : {0.25, 0.95}) {
                        const auto delay = std::floor((512 << windowIndex) * 0.5 * proportion) + fraction;
                        Settings settings;
                        settings.analysisWindowIndex = windowIndex;
                        settings.analysisThreshold = -60;
                        settings.minimumConfidence = floor;
                        AlignmentEngine engine;
                        engine.prepare(rate, 128, 2, settings);
                        juce::AudioBuffer<float> block(2, 128);
                        int settled = -1, nearZero = 0;
                        float worstLag = 0, worstStep = 0, lastLag = 0, minimumPost = 1;
                        double error = 0, energy = 0;
                        for(int offset = 0; offset < voice.getNumSamples(); offset += 128) {
                            for(int n = 0; n < 128; ++n) {
                                block.setSample(0, n, at(voice, offset + n));
                                block.setSample(1, n, atFractional(voice, offset + n - delay));
                            }
                            engine.process(block, settings);
                            const auto& path = engine.telemetry().channels[1];
                            if(settled < 0 && path.estimateAccepted && std::abs(path.trackedLagSamples - delay) < 0.01
                               && std::abs(engine.telemetry().channels[0].appliedDelaySamples - delay) < 0.01)
                                settled = offset + 128;
                            if(settled >= 0 && offset >= settled) {
                                worstLag =
                                    std::max(worstLag, static_cast<float>(std::abs(path.trackedLagSamples - delay)));
                                worstStep = std::max(worstStep, std::abs(path.trackedLagSamples - lastLag));
                                if(std::abs(path.trackedLagSamples) < 1)
                                    ++nearZero;
                                if(path.signalPresent)
                                    minimumPost = std::min(minimumPost, path.postCorrelation);
                                for(int n = 0; n < 128; ++n) {
                                    const auto expected = atFractional(voice, offset + n - delay);
                                    const auto residual = block.getSample(0, n) - expected;
                                    error += residual * residual;
                                    energy += expected * expected;
                                }
                            }
                            lastLag = path.trackedLagSamples;
                        }
                        std::cout << "matrix rate=" << rate << " window=" << (512 << windowIndex) << " delay=" << delay
                                  << " floor=" << floor << " ready=" << settled / rate << " lagError=" << worstLag
                                  << " step=" << worstStep << " zero=" << nearZero << " minPost=" << minimumPost
                                  << " residual=" << 10 * std::log10(error / energy) << "dB\n";
                        CAPTURE(rate);
                        CAPTURE(windowIndex);
                        CAPTURE(delay);
                        CAPTURE(floor);
                        CAPTURE(engine.telemetry().channels[1].trackedLagSamples);
                        REQUIRE(settled >= 0);
                        // A high floor deliberately permits slower acquisition.
                        if(floor < 0.2f)
                            CHECK(settled < rate);
                        CHECK(nearZero == 0);
                        CHECK(worstLag < 0.01f);
                        CHECK(worstStep < 0.01f);
                        CHECK(error / energy < 1e-10);
                    }
    }
}

TEST_CASE("recorded voice fractional millisecond delays stay fixed with a zero confidence floor")
{
    const auto voice = loadVoice();
    for(const auto delay : {44.1, 88.2, 441.0, 882.0, 1323.0, 44.5, 882.5, 1323.5}) {
        Settings settings;
        settings.minimumConfidence = 0;
        settings.analysisThreshold = -80;
        AlignmentEngine engine;
        engine.prepare(44100, 128, 2, settings);
        juce::AudioBuffer<float> block(2, 128);
        double error = 0, energy = 0;
        float worstLag = 0, minimumPost = 1;
        int nearZero = 0;
        for(int offset = 0; offset < voice.getNumSamples(); offset += 128) {
            for(int n = 0; n < 128; ++n) {
                block.setSample(0, n, at(voice, offset + n));
                block.setSample(1, n, atFractional(voice, offset + n - delay));
            }
            engine.process(block, settings);
            if(offset < 44100)
                continue;
            const auto& path = engine.telemetry().channels[1];
            worstLag = std::max(worstLag, static_cast<float>(std::abs(path.trackedLagSamples - delay)));
            if(std::abs(path.trackedLagSamples) < 1)
                ++nearZero;
            if(path.postCorrelationAvailable)
                minimumPost = std::min(minimumPost, path.postCorrelation);
            for(int n = 0; n < 128; ++n) {
                const auto expected = atFractional(voice, offset + n - delay);
                const auto residual = block.getSample(0, n) - expected;
                error += residual * residual;
                energy += expected * expected;
            }
        }
        std::cout << "native fractional delay=" << delay << " lagError=" << worstLag << " zero=" << nearZero
                  << " minPost=" << minimumPost << " residual=" << 10 * std::log10(error / energy) << "dB\n";
        CAPTURE(delay);
        CHECK(nearZero == 0);
        CHECK(worstLag < 0.01f);
        CHECK(minimumPost > 0.9999f);
        CHECK(error / energy < 1e-10);
    }
}

TEST_CASE("recorded voice holds the reported REAPER delays with 80 ms lookahead")
{
    const auto voice = loadVoice();
    constexpr double rate = 44100;
    for(int mode = 0; mode < 5; ++mode)
        for(const auto milliseconds : {14.291, 10.921, 16.253, 0.771})
            for(const auto blockSize : {64, 128, 256, 512}) {
                const auto delay = milliseconds * rate / 1000;
                Settings settings;
                settings.referenceChannel = 0;
                settings.analysisWindowIndex = 3;
                settings.lookaheadIndex = 5;
                settings.minimumConfidence = 0.17f;
                settings.analysisThreshold = -59.5f;
                settings.trackingResponseIndex = mode;
                const auto preview = lookaheadSamples(settings.lookaheadIndex, rate);
                AlignmentEngine engine;
                engine.prepare(rate, blockSize, 2, settings);
                juce::AudioBuffer<float> block(2, blockSize);
                int settled = -1, nearZero = 0, correlationReadings = 0, worstPosition = 0;
                float worstLag = 0, minimumPost = 1, peakResidual = 0;
                double error = 0, energy = 0, previousResidual = 0, worstDiscontinuity = 0;
                std::ofstream trace;
                if(const auto* directory = std::getenv("DIDI_VOICE_REPORT_DIR")) {
                    trace.open(std::string(directory) + "/reported-" + std::to_string(milliseconds) + "-"
                               + std::to_string(blockSize) + "-" + std::to_string(mode) + ".csv");
                    trace << "seconds,lag,target,applied,confidence,rms,accepted,held,post\n";
                }
                const auto end = voice.getNumSamples() + preview + static_cast<int>(std::ceil(delay)) + blockSize;
                for(int offset = 0; offset < end; offset += blockSize) {
                    for(int n = 0; n < blockSize; ++n) {
                        block.setSample(0, n, at(voice, offset + n));
                        block.setSample(1, n, atFractional(voice, offset + n - delay));
                    }
                    engine.process(block, settings);
                    const auto& path = engine.telemetry().channels[1];
                    const auto& reference = engine.telemetry().channels[0];
                    if(trace)
                        trace << offset / rate << ',' << path.trackedLagSamples << ',' << reference.targetDelaySamples
                              << ',' << reference.appliedDelaySamples << ',' << path.confidence << ',' << path.inputRms
                              << ',' << path.estimateAccepted << ',' << path.estimateHeld << ',' << path.postCorrelation
                              << '\n';
                    if(settled < 0 && path.estimateAccepted && std::abs(path.trackedLagSamples - delay) < 0.01
                       && std::abs(reference.appliedDelaySamples - delay) < 0.01)
                        settled = offset + blockSize;
                    if(settled < 0 || offset < settled)
                        continue;
                    worstLag = std::max(worstLag, static_cast<float>(std::abs(path.trackedLagSamples - delay)));
                    if(std::abs(path.trackedLagSamples) < 1)
                        ++nearZero;
                    if(path.postCorrelationAvailable) {
                        minimumPost = std::min(minimumPost, path.postCorrelation);
                        ++correlationReadings;
                    }
                    for(int n = 0; n < blockSize; ++n) {
                        const auto expected = atFractional(voice, offset + n - preview - delay);
                        const auto residual = 0.5 * (block.getSample(0, n) + block.getSample(1, n)) - expected;
                        worstDiscontinuity = std::max(worstDiscontinuity, std::abs(residual - previousResidual));
                        previousResidual = residual;
                        for(int channel = 0; channel < 2; ++channel) {
                            const auto channelResidual = block.getSample(channel, n) - expected;
                            error += channelResidual * channelResidual;
                            energy += expected * expected;
                            if(std::abs(channelResidual) > peakResidual) {
                                peakResidual = std::abs(channelResidual);
                                worstPosition = offset + n;
                            }
                        }
                    }
                }
                std::cout << "reported mode=" << mode << " delayMs=" << milliseconds << " block=" << blockSize
                          << " ready=" << settled / rate << " lagError=" << worstLag << " zero=" << nearZero
                          << " minPost=" << minimumPost << " residual=" << 10 * std::log10(error / energy)
                          << "dB peak=" << peakResidual << " at=" << worstPosition / rate
                          << "s discontinuity=" << worstDiscontinuity << '\n';
                CAPTURE(milliseconds);
                CAPTURE(blockSize);
                CAPTURE(mode);
                REQUIRE(settled >= 0);
                CHECK(settled < rate);
                CHECK(nearZero == 0);
                CHECK(worstLag < 0.01f);
                REQUIRE(correlationReadings > 0);
                CHECK(minimumPost > 0.9999f);
                REQUIRE(energy > 0);
                CHECK(error / energy < 1e-10);
                CHECK(peakResidual < 1e-5f);
                CHECK(worstDiscontinuity < 1e-5);
            }
}

TEST_CASE("recorded voice retains a constant delay without syllable-triggered retiming")
{
    const auto voice = loadVoice();
    for(const auto milliseconds : {0, 1, 2, 5, 10, 20, 30, 40})
        for(const auto threshold : {-34.0f, -80.0f})
            for(const auto preview : {0, 4}) {
                const int delay = juce::roundToInt(milliseconds * 44.1);
                Settings settings;
                settings.analysisThreshold = threshold;
                settings.lookaheadIndex = preview;
                AlignmentEngine engine;
                engine.prepare(44100, 128, 2, settings);
                juce::AudioBuffer<float> block(2, 128);
                double error = 0, energy = 0;
                float worstError = 0, worstLag = 0, previousLag = 0;
                int jumps = 0, worstPosition = 0, settledOffset = -1;
                bool finite = true;
                double previousResidual = 0, worstDiscontinuity = 0;
                std::ofstream trace;
                if(const auto* directory = std::getenv("DIDI_VOICE_REPORT_DIR")) {
                    trace.open(std::string(directory) + "/voice-" + std::to_string(milliseconds) + "-"
                               + std::to_string(static_cast<int>(threshold)) + "-" + std::to_string(preview) + ".csv");
                    trace << "seconds,lag,target,applied,confidence,rms,accepted,held,post\n";
                }
                for(int offset = 0; offset < voice.getNumSamples() + 8192; offset += 128) {
                    for(int n = 0; n < 128; ++n) {
                        block.setSample(0, n, at(voice, offset + n));
                        block.setSample(1, n, at(voice, offset + n - delay));
                    }
                    engine.process(block, settings);
                    const auto& path = engine.telemetry().channels[1];
                    if(settledOffset < 0 && path.estimateAccepted && std::abs(path.trackedLagSamples - delay) < 0.01f
                       && std::abs(engine.telemetry().channels[0].appliedDelaySamples - delay) < 0.01f)
                        settledOffset = offset + 128;
                    if(trace)
                        trace << offset / 44100.0 << ',' << path.trackedLagSamples << ','
                              << engine.telemetry().channels[0].targetDelaySamples << ','
                              << engine.telemetry().channels[0].appliedDelaySamples << ',' << path.confidence << ','
                              << path.inputRms << ',' << path.estimateAccepted << ',' << path.estimateHeld << ','
                              << path.postCorrelation << '\n';
                    if(settledOffset >= 0 && offset >= settledOffset) {
                        if(path.signalPresent) {
                            worstLag = std::max(worstLag, std::abs(path.trackedLagSamples - delay));
                            if(std::abs(path.trackedLagSamples - previousLag) > 4)
                                ++jumps;
                        }
                        for(int n = 0; n < 128; ++n) {
                            const auto expected = at(voice, offset + n - delay - lookaheadSamples(preview, 44100));
                            const auto mixResidual = 0.5 * (block.getSample(0, n) + block.getSample(1, n)) - expected;
                            worstDiscontinuity = std::max(worstDiscontinuity, std::abs(mixResidual - previousResidual));
                            previousResidual = mixResidual;
                            for(int ch = 0; ch < 2; ++ch) {
                                const auto residual = block.getSample(ch, n) - expected;
                                finite = finite && std::isfinite(residual);
                                error += residual * residual;
                                energy += expected * expected;
                                if(std::abs(residual) > worstError) {
                                    worstError = std::abs(residual);
                                    worstPosition = offset + n;
                                }
                            }
                        }
                    }
                    previousLag = path.trackedLagSamples;
                }
                std::cout << "voice delay=" << milliseconds << " threshold=" << threshold << " preview=" << preview
                          << " residual=" << 10 * std::log10(error / std::max(1e-12, energy))
                          << "dB peak=" << worstError << " at=" << worstPosition / 44100.0 << "s lagError=" << worstLag
                          << " jumps=" << jumps << " ready=" << settledOffset / 44100.0
                          << "s discontinuity=" << worstDiscontinuity << '\n';
                CAPTURE(milliseconds);
                CAPTURE(threshold);
                CAPTURE(preview);
                REQUIRE(settledOffset >= 0);
                CHECK(settledOffset < 22050);
                CHECK(finite);
                CHECK(worstDiscontinuity < 1.0e-5);
                // Not a correlation threshold: compare actual samples to the
                // ideal fixed delay after the initial acquisition interval.
                CHECK(error / energy < 1.0e-10);
                CHECK(worstError < 1.0e-5f);
                CHECK(worstLag < 0.01f);
                CHECK(jumps == 0);
            }
}

TEST_CASE("recorded voice keeps known timing across edited silent gaps and low noise")
{
    auto voice = loadVoice();
    // DAW edits/noise gates can make pauses exactly silent, unlike the room
    // noise retained in the supplied recording. Timing has not changed.
    for(int n = 0; n < voice.getNumSamples(); ++n)
        if((n / 22050) % 3 == 1)
            voice.setSample(0, n, 0.0f);
    for(const auto milliseconds : {2, 20, 40})
        for(const auto noise : {0.0f, 0.00001f}) {
            Settings settings;
            settings.analysisThreshold = -80;
            AlignmentEngine engine;
            engine.prepare(44100, 128, 2, settings);
            const auto delay = juce::roundToInt(milliseconds * 44.1);
            juce::AudioBuffer<float> block(2, 128);
            juce::Random random(41);
            int settled = -1, nearZero = 0;
            float worstLag = 0;
            for(int offset = 0; offset < voice.getNumSamples(); offset += 128) {
                for(int n = 0; n < 128; ++n) {
                    block.setSample(0, n, at(voice, offset + n));
                    block.setSample(1, n, at(voice, offset + n - delay) + noise * (random.nextFloat() - 0.5f));
                }
                engine.process(block, settings);
                const auto& path = engine.telemetry().channels[1];
                if(settled < 0 && std::abs(path.trackedLagSamples - delay) < 0.1f)
                    settled = offset;
                if(settled >= 0) {
                    worstLag = std::max(worstLag, std::abs(path.trackedLagSamples - delay));
                    if(std::abs(path.trackedLagSamples) < 1)
                        ++nearZero;
                }
            }
            std::cout << "gaps delay=" << delay << " noise=" << noise << " lagError=" << worstLag
                      << " zero=" << nearZero << '\n';
            CAPTURE(milliseconds);
            CAPTURE(noise);
            REQUIRE(settled >= 0);
            CHECK(nearZero == 0);
            CHECK(worstLag < 0.5f);
        }
}

TEST_CASE("recorded voice with microphone differences keeps timing errors bounded")
{
    const auto voice = loadVoice();
    for(const auto variant : {"level", "polarity", "reverb", "allpass", "colour", "fractional"}) {
        const std::string mode(variant);
        CAPTURE(mode);
        juce::AudioBuffer<float> measured(1, voice.getNumSamples());
        float memory = 0, lastInput = 0;
        const float gain = mode == "level" ? 0.125f : (mode == "polarity" ? -0.5f : 0.7f);
        for(int n = 0; n < voice.getNumSamples(); ++n) {
            auto sample = at(voice, n);
            if(mode == "reverb")
                sample += 0.25f * at(voice, n - 485) + 0.12f * at(voice, n - 1191) + 0.06f * at(voice, n - 2249);
            if(mode == "allpass") {
                const auto output = 0.4f * sample + lastInput - 0.4f * memory;
                lastInput = sample;
                memory = output;
                sample = output;
            }
            if(mode == "colour") {
                memory += 0.3f * (sample - memory);
                sample = memory;
            }
            measured.setSample(0, n, sample * gain);
        }
        Settings settings;
        settings.analysisThreshold = -60;
        settings.inverted[1] = mode == "polarity";
        AlignmentEngine engine;
        engine.prepare(44100, 128, 2, settings);
        juce::AudioBuffer<float> block(2, 128);
        double error = 0, energy = 0;
        float worstLag = 0, biggestStep = 0, previous = 0;
        float targetError = 0;
        bool finite = true;
        const auto delayAt = [&](int position) {
            juce::ignoreUnused(position);
            return 1058.0 + (mode == "fractional" ? 0.375 : 0.0);
        };
        for(int offset = 0; offset < voice.getNumSamples(); offset += 128) {
            for(int n = 0; n < 128; ++n) {
                block.setSample(0, n, at(voice, offset + n));
                block.setSample(1, n, atFractional(measured, offset + n - delayAt(offset + n)));
            }
            engine.process(block, settings);
            const auto& path = engine.telemetry().channels[1];
            if(offset > 44100) {
                if(path.signalPresent) {
                    worstLag =
                        std::max(worstLag, static_cast<float>(std::abs(path.trackedLagSamples - delayAt(offset))));
                    biggestStep = std::max(biggestStep, std::abs(path.trackedLagSamples - previous));
                }
                for(int n = 0; n < 128; ++n) {
                    const auto expected = atFractional(voice, offset + n - delayAt(offset + n));
                    const auto residual = block.getSample(0, n) - expected;
                    error += residual * residual;
                    energy += expected * expected;
                    finite = finite && std::isfinite(block.getSample(1, n));
                    const auto expectedTarget =
                        atFractional(measured, offset + n - delayAt(offset + n)) * (mode == "polarity" ? -1.0f : 1.0f);
                    targetError = std::max(targetError, std::abs(block.getSample(1, n) - expectedTarget));
                }
            }
            previous = path.trackedLagSamples;
        }
        std::cout << "variant=" << mode << " residual=" << 10 * std::log10(error / energy) << "dB lagError=" << worstLag
                  << " step=" << biggestStep << '\n';
        const bool identical = mode == "level" || mode == "polarity";
        CHECK(finite);
        CHECK(targetError < 1.0e-5f);
        CHECK(error / energy < (identical ? 1.0e-10 : 0.02));
        CHECK(worstLag < (identical ? 0.01f : 8.0f));
        CHECK(biggestStep < 4.0f);
    }
}

TEST_CASE("lookahead reduces tracking lag for a slowly moving recorded voice path")
{
    const auto voice = loadVoice();
    std::array<double, 2> error {}, energy {};
    for(int mode = 0; mode < 2; ++mode) {
        Settings settings;
        settings.analysisThreshold = -60;
        settings.lookaheadIndex = mode == 0 ? 0 : 4;
        const auto preview = lookaheadSamples(settings.lookaheadIndex, 44100);
        AlignmentEngine engine;
        engine.prepare(44100, 128, 2, settings);
        juce::AudioBuffer<float> block(2, 128);
        const auto delayAt = [](int n) { return 1058.0 + 88.0 * std::sin(n / 44100.0 * 0.7); };
        for(int offset = 0; offset < voice.getNumSamples(); offset += 128) {
            for(int n = 0; n < 128; ++n) {
                block.setSample(0, n, at(voice, offset + n));
                block.setSample(1, n, atFractional(voice, offset + n - delayAt(offset + n)));
            }
            engine.process(block, settings);
            if(offset > 44100)
                for(int n = 0; n < 128; ++n) {
                    const auto position = offset + n - preview;
                    const auto expected = atFractional(voice, position - delayAt(position));
                    const auto residual = block.getSample(0, n) - expected;
                    error[static_cast<size_t>(mode)] += residual * residual;
                    energy[static_cast<size_t>(mode)] += expected * expected;
                }
        }
    }
    std::cout << "moving residual off=" << 10 * std::log10(error[0] / energy[0])
              << "dB lookahead=" << 10 * std::log10(error[1] / energy[1]) << "dB\n";
    CHECK(error[1] / energy[1] < 0.02);
    CHECK(error[1] < 0.5 * error[0]);
}

TEST_CASE("all response modes follow continuous recorded-voice movement rather than freezing timing")
{
    const auto voice = loadVoice();
    for(int mode = 0; mode < 5; ++mode) {
        Settings settings;
        settings.analysisThreshold = -60;
        settings.trackingResponseIndex = mode;
        AlignmentEngine engine;
        engine.prepare(44100, 128, 2, settings);
        juce::AudioBuffer<float> block(2, 128);
        const auto delayAt = [](int n) { return 1058.0 + 88.0 * std::sin(n / 44100.0 * 0.7); };
        double totalError = 0, worstError = 0;
        int readings = 0;
        for(int offset = 0; offset < voice.getNumSamples(); offset += 128) {
            for(int n = 0; n < 128; ++n) {
                block.setSample(0, n, at(voice, offset + n));
                block.setSample(1, n, atFractional(voice, offset + n - delayAt(offset + n)));
            }
            engine.process(block, settings);
            const auto& path = engine.telemetry().channels[1];
            // Timing during silence is intentionally retained, not invented.
            if(offset > 44100 && path.inputRms > 0.03f) {
                const auto error = std::abs(path.trackedLagSamples - delayAt(offset));
                totalError += error;
                worstError = std::max(worstError, error);
                ++readings;
            }
        }
        CAPTURE(mode);
        REQUIRE(readings > 100);
        std::cout << "moving response=" << mode << " meanLagError=" << totalError / readings
                  << " worstLagError=" << worstError << " samples\n";
        CHECK(totalError / readings < 10);
        CHECK(worstError < 50);
    }
}

TEST_CASE("recorded voice aligns multichannel layouts at different sample rates")
{
    const auto original = loadVoice();
    struct Configuration {
        double rate;
        int blockSize;
        int channels;
    };
    for(const auto config : {Configuration {44100, 32, 8},
                             Configuration {48000, 128, 4},
                             Configuration {96000, 256, 2},
                             Configuration {192000, 64, 8}}) {
        CAPTURE(config.rate);
        CAPTURE(config.blockSize);
        CAPTURE(config.channels);
        juce::AudioBuffer<float> voice(1, static_cast<int>(5 * config.rate));
        for(int n = 0; n < voice.getNumSamples(); ++n)
            voice.setSample(0, n, atFractional(original, 6.5 * 44100 + n * 44100.0 / config.rate));
        const auto latest = std::min(1900, static_cast<int>(config.rate * 0.03));
        for(const auto reference : {0, config.channels - 1}) {
            CAPTURE(reference);
            Settings settings;
            settings.referenceChannel = reference;
            settings.analysisThreshold = -60;
            AlignmentEngine engine;
            engine.prepare(config.rate, config.blockSize, config.channels, settings);
            juce::AudioBuffer<float> block(config.channels, config.blockSize);
            double error = 0, energy = 0;
            int settledOffset = -1;
            std::array<float, 8> worstLag {};
            std::array<double, 8> worstTime {}, firstLock {};
            firstLock.fill(-1);
            std::array<double, 8> channelError {};
            for(int offset = 0; offset < voice.getNumSamples(); offset += config.blockSize) {
                for(int ch = 0; ch < config.channels; ++ch)
                    for(int n = 0; n < config.blockSize; ++n)
                        block.setSample(ch,
                                        n,
                                        (0.125f + 0.125f * ch)
                                            * at(voice, offset + n - latest * ch / (config.channels - 1)));
                engine.process(block, settings);
                bool settled = true;
                for(int ch = 0; ch < config.channels; ++ch) {
                    const auto expectedLag =
                        latest * ch / (config.channels - 1) - latest * reference / (config.channels - 1);
                    if(firstLock[static_cast<size_t>(ch)] < 0
                       && std::abs(engine.telemetry().channels[static_cast<size_t>(ch)].trackedLagSamples - expectedLag)
                              < 0.01f)
                        firstLock[static_cast<size_t>(ch)] = offset / config.rate;
                    settled = settled && engine.telemetry().channels[static_cast<size_t>(ch)].estimateAccepted
                              && std::abs(engine.telemetry().channels[static_cast<size_t>(ch)].appliedDelaySamples
                                          - (latest - latest * ch / (config.channels - 1)))
                                     < 0.01f;
                }
                if(settled && settledOffset < 0)
                    settledOffset = offset + config.blockSize;
                if(settledOffset >= 0 && offset >= settledOffset) {
                    for(int ch = 0; ch < config.channels; ++ch) {
                        const auto expectedLag =
                            latest * ch / (config.channels - 1) - latest * reference / (config.channels - 1);
                        const auto lagError = std::abs(
                            engine.telemetry().channels[static_cast<size_t>(ch)].trackedLagSamples - expectedLag);
                        if(lagError > worstLag[static_cast<size_t>(ch)]) {
                            worstLag[static_cast<size_t>(ch)] = lagError;
                            worstTime[static_cast<size_t>(ch)] = offset / config.rate;
                        }
                        for(int n = 0; n < config.blockSize; ++n) {
                            const auto expected = (0.125f + 0.125f * ch) * at(voice, offset + n - latest);
                            const auto residual = block.getSample(ch, n) - expected;
                            error += residual * residual;
                            channelError[static_cast<size_t>(ch)] += residual * residual;
                            energy += expected * expected;
                        }
                    }
                }
            }
            if(error / energy > 1e-10)
                for(int ch = 0; ch < config.channels; ++ch)
                    std::cout << "rate=" << config.rate << " ref=" << reference << " channel=" << ch
                              << " lagError=" << worstLag[static_cast<size_t>(ch)]
                              << " error=" << channelError[static_cast<size_t>(ch)]
                              << " worstAt=" << worstTime[static_cast<size_t>(ch)]
                              << " firstLock=" << firstLock[static_cast<size_t>(ch)]
                              << " finalLag=" << engine.telemetry().channels[static_cast<size_t>(ch)].trackedLagSamples
                              << '\n';
            CAPTURE(error / energy);
            REQUIRE(settledOffset >= 0);
            CHECK(settledOffset < config.rate);
            CHECK(error / energy < 1.0e-10);
        }
    }
}
