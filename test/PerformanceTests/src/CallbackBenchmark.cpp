#include "DidiCompensator/PluginProcessor.h"
#include "Summary.h"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <time.h>

namespace {
using Processor = didi_compensator::AudioPluginAudioProcessor;
using Clock = std::chrono::steady_clock;

struct Options {
    int channels = 8, callbacks = 10000, repeats = 3, rate = 0, buffer = 0;
    bool alignmentOnly = false, phaseSkew = false;
    std::string csv;
};

auto parse(int argc, char** argv) -> Options
{
    Options o;
    for(int i = 1; i < argc; ++i) {
        const std::string key = argv[i];
        if(key == "--alignment-only") {
            o.alignmentOnly = true;
            continue;
        }
        if(key == "--phase-skew") {
            o.phaseSkew = true;
            continue;
        }
        if(i + 1 == argc)
            throw std::invalid_argument("Missing value for " + key);
        const std::string value = argv[++i];
        if(key == "--csv")
            o.csv = value;
        else if(key == "--channels")
            o.channels = std::stoi(value);
        else if(key == "--callbacks")
            o.callbacks = std::stoi(value);
        else if(key == "--repeats")
            o.repeats = std::stoi(value);
        else if(key == "--rate")
            o.rate = std::stoi(value);
        else if(key == "--buffer")
            o.buffer = std::stoi(value);
        else
            throw std::invalid_argument("Unknown option: " + key);
    }
    if(o.csv.empty() || o.channels < 2 || o.channels > 8 || o.callbacks < 1000 || o.callbacks > 1000000 || o.repeats < 1
       || o.repeats > 100 || (o.rate != 0 && o.rate != 44100 && o.rate != 48000 && o.rate != 96000 && o.rate != 192000)
       || (o.buffer != 0 && (o.buffer < 16 || o.buffer > 2048)))
        throw std::invalid_argument(
            "Use --csv PATH [--channels 2..8] [--callbacks 1000..1000000] [--repeats 1..100] "
            "[--alignment-only] [--phase-skew] [--rate 44100|48000|96000|192000] [--buffer 16..2048]");
    return o;
}

void parameter(Processor& p, const char* id, float value)
{
    auto* control = p.getValueTreeState().getParameter(id);
    if(control == nullptr)
        throw std::runtime_error(std::string("Missing parameter: ") + id);
    control->setValueNotifyingHost(control->convertTo0to1(value));
}

auto cpuTimeNs() -> int64_t
{
    timespec time {};
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time) != 0)
        throw std::runtime_error("Thread CPU clock unavailable");
    return static_cast<int64_t>(time.tv_sec) * 1000000000 + time.tv_nsec;
}

auto noise(int64_t position) -> float
{
    auto x = static_cast<uint32_t>(position);
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    return (static_cast<float>((x ^ (x >> 16)) >> 8) / 16777216.0f - 0.5f) * 0.4f;
}

void fill(juce::AudioBuffer<float>& block, int64_t position, double rate, bool phaseSkew)
{
    for(int c = 0; c < block.getNumChannels(); ++c)
        for(int s = 0; s < block.getNumSamples(); ++s) {
            const auto n = position + s - c * 11;
            // Shared broadband source, small microphone coloration, known integer lag.
            auto value = noise(n) + (c == 0 ? 0 : 0.08f * noise(n - 1));
            if(phaseSkew) {
                const auto phase = juce::MathConstants<double>::twoPi * 1500.0 * static_cast<double>(n) / rate;
                value = 0.15f * value + 0.25f * static_cast<float>(std::sin(phase + (c == 0 ? -0.40 : 0.0)));
            }
            block.setSample(c, s, value);
        }
}

struct Evidence {
    int locked {}, learning {}, phaseActive {};
    float maxResidual {}, maxLagError {};
};

void runPhase(Processor& p,
              const Options& o,
              double rate,
              int size,
              int repeat,
              std::string_view phase,
              int count,
              int64_t& position,
              std::ofstream& csv)
{
    juce::AudioBuffer<float> block(o.channels, size);
    juce::MidiBuffer midi;
    std::vector<double> wall, cpu;
    wall.reserve(static_cast<size_t>(count));
    cpu.reserve(static_cast<size_t>(count));
    Evidence e;
    for(int i = 0; i < count; ++i) {
        // Parameter publication is outside the callback; applying/rebuilding state is inside it.
        const auto quarter = i * 4 / count;
        if(phase == "reconfigure" && (i == 0 || quarter != (i - 1) * 4 / count)) {
            const bool alternate = quarter % 2 != 0;
            parameter(p, "referenceChannel", alternate ? 0.0f : static_cast<float>(o.channels - 1));
            parameter(p, "analysisWindowSize", alternate ? 3.0f : 2.0f);
            parameter(p, "adaptiveFirTapCount", alternate ? 3.0f : 2.0f);
            parameter(p, "channel1PostGainDb", alternate ? 0.0f : -6.0f);
        }
        fill(block, position, rate, o.phaseSkew);
        const auto cpuStart = cpuTimeNs();
        const auto start = Clock::now();
        p.processBlock(block, midi);
        const auto end = Clock::now();
        const auto cpuEnd = cpuTimeNs();
        wall.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        cpu.push_back(static_cast<double>(cpuEnd - cpuStart) / 1.0e6);
        position += size;

        // Validation and telemetry reads are deliberately outside the measured callback.
        for(int c = 0; c < o.channels; ++c)
            for(int s = 0; s < size; ++s)
                if(! std::isfinite(block.getSample(c, s)))
                    throw std::runtime_error("Non-finite output");
        const auto state = p.getUiState();
        bool locked = state.analysisPrimed;
        for(int c = 0; c < o.channels; ++c)
            if(c != state.referenceChannel) {
                locked = locked && state.channels[static_cast<size_t>(c)].estimateAccepted
                         && ! state.channels[static_cast<size_t>(c)].estimateHeld;
                const auto expected = static_cast<float>((c - state.referenceChannel) * 11);
                e.maxLagError = std::max(e.maxLagError,
                                         std::abs(state.channels[static_cast<size_t>(c)].trackedLagSamples - expected));
            }
        e.locked += locked ? 1 : 0;
        e.learning += state.adaptiveFirLearning ? 1 : 0;
        e.phaseActive += state.phaseAssistActive ? 1 : 0;
        e.maxResidual = std::max(e.maxResidual, state.alignmentErrorSamples);
    }
    const auto deadline = size * 1000.0 / rate;
    const auto w = performance::summarize(wall, deadline);
    const auto c = performance::summarize(cpu, deadline);
    csv << repeat << ',' << o.channels << ',' << rate << ',' << size << ','
        << (o.alignmentOnly ? "alignment" : "cascade_fir192") << ',' << phase << ',' << count << ',' << deadline;
    for(const auto& s : {w, c})
        csv << ',' << s.mean << ',' << s.p99 << ',' << s.p999 << ',' << s.maximum << ',' << s.misses;
    csv << ',' << e.locked << ',' << e.learning << ',' << e.phaseActive << ',' << e.maxResidual << ',' << e.maxLagError
        << ',' << performance::classify(w, c, deadline) << '\n';
    csv.flush();
    std::cout << repeat << ' ' << rate << '/' << size << ' ' << phase << " wall p99.9=" << w.p999
              << " max=" << w.maximum << " cpu max=" << c.maximum << " budget=" << deadline << " misses=" << w.misses
              << '/' << count << " learning=" << e.learning << '\n'
              << std::flush;
    if(phase == "steady"
       && (e.locked != count || e.maxResidual >= 0.5f || e.maxLagError >= 0.5f || (! o.alignmentOnly && e.learning == 0)
           || (o.phaseSkew && ! o.alignmentOnly && e.phaseActive == 0)))
        throw std::runtime_error(
            "Workload validation failed: steady analysis must lock, align and exercise enabled correction stages");
}
} // namespace

auto main(int argc, char** argv) -> int
{
    try {
        const auto o = parse(argc, argv);
        juce::ScopedJuceInitialiser_GUI juceSystem;
        std::ofstream csv(o.csv);
        csv.exceptions(std::ios::failbit | std::ios::badbit);
        std::vector<double> overhead;
        for(int i = 0; i < 1000; ++i) {
            const auto cpuStart = cpuTimeNs();
            const auto start = Clock::now();
            const auto end = Clock::now();
            const auto cpuEnd = cpuTimeNs();
            overhead.push_back(std::max(std::chrono::duration<double, std::milli>(end - start).count(),
                                        static_cast<double>(cpuEnd - cpuStart) / 1.0e6));
        }
        const auto clockCost = performance::summarize(overhead, 1.0);
        csv << std::setprecision(9) << "# schema=1 version=" << DIDI_BENCHMARK_VERSION
            << " revision=" << DIDI_BENCHMARK_REVISION << '\n'
            << "# compiler=" << __VERSION__ << " build=Release sanitizer=none\n"
            << "# os=" << juce::SystemStats::getOperatingSystemName() << " cpu=" << juce::SystemStats::getCpuModel()
            << " cores=" << juce::SystemStats::getNumCpus()
            << " ram_mb=" << juce::SystemStats::getMemorySizeInMegabytes() << '\n'
            << "# timestamp=" << juce::Time::getCurrentTime().toISO8601(true) << " seed=20260921\n"
            << "# fixture=" << (o.phaseSkew ? "broadband_plus_phase_skewed_tone" : "broadband_colored") << '\n'
            << "# empty_clock_bracket_p999_ms=" << clockCost.p999 << " max_ms=" << clockCost.maximum << '\n'
            << "# unpaced single-instance processBlock; no host/UI/device; input/validation excluded; clock overhead included\n"
            << "# measured_headroom requires zero observed misses and wall p99.9 <=70% budget; not a real-time guarantee\n"
            << "repeat,channels,rate,buffer,profile,phase,callbacks,deadline_ms,wall_mean_ms,wall_p99_ms,wall_p999_ms,wall_max_ms,wall_misses,cpu_mean_ms,cpu_p99_ms,cpu_p999_ms,cpu_max_ms,cpu_misses,locked_callbacks,learning_callbacks,phase_active_callbacks,max_residual_samples,max_lag_error_samples,classification\n";
        // Fixed shuffle avoids always giving one rate the coldest/warmest machine.
        std::vector<std::pair<double, int>> grid;
        const std::vector<double> rates = o.rate == 0 ? std::vector<double> {44100, 48000, 96000, 192000}
                                                      : std::vector<double> {static_cast<double>(o.rate)};
        const std::vector<int> sizes =
            o.buffer == 0 ? std::vector<int> {16, 32, 64, 128, 256} : std::vector<int> {o.buffer};
        for(double rate : rates)
            for(int size : sizes)
                grid.emplace_back(rate, size);
        std::mt19937 random(20260921);
        for(int repeat = 1; repeat <= o.repeats; ++repeat) {
            std::shuffle(grid.begin(), grid.end(), random);
            for(const auto& [rate, size] : grid) {
                Processor p;
                juce::AudioProcessor::BusesLayout buses;
                buses.inputBuses.add(juce::AudioChannelSet::discreteChannels(o.channels));
                buses.outputBuses = buses.inputBuses;
                if(! p.setBusesLayout(buses))
                    throw std::runtime_error("Unsupported channel layout");
                parameter(p, "analysisThreshold", -80);
                parameter(p, "minimumConfidence", 0.1f);
                parameter(p, "analysisWindowSize", 3);
                parameter(p, "phaseAssistMode", o.alignmentOnly ? 0.0f : 2.0f);
                parameter(p, "adaptiveFirMode", o.alignmentOnly ? 0.0f : 1.0f);
                parameter(p, "adaptiveFirTapCount", 3);
                parameter(p, "adaptiveFirMix", 1);
                parameter(p, "adaptiveFirIntensity", 1);
                p.setNonRealtime(false);
                p.prepareToPlay(rate, size);
                int64_t position = 0;
                const auto halfSecond = static_cast<int>(std::ceil(rate * 0.5 / size));
                runPhase(p, o, rate, size, repeat, "startup", halfSecond, position, csv);
                runPhase(p, o, rate, size, repeat, "steady", o.callbacks, position, csv);
                runPhase(p, o, rate, size, repeat, "reconfigure", halfSecond * 2, position, csv);
                p.releaseResources();
            }
        }
        csv << "# complete\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
