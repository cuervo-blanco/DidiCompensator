# Host Validation

These tests exercise the processor through JUCE's host-facing API. They do not
load an AU/VST3 wrapper or open a physical audio device.

## Run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
build/test/ReliabilityTests/ReliabilityTests --test-case='host:*'
```

`HostLifecycleTest.cpp` checks:

| Scenario                                          | Check                                                                                                  |
| ------------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| Seven simultaneous instances, layouts 2 through 8 | Bit-identical output to isolated renders with separate settings and inputs                             |
| Live and offline processing                       | Identical samples for the same callback partition, including switching offline mode                    |
| Oversized offline buffers                         | Identical output to the equivalent prepared-size live callbacks                                        |
| Repeated preparation and release                  | Fresh-instance output after restart, including prepare without release and duplicate release           |
| Layout, sample-rate and buffer changes            | 2 through 8 channels; 44.1, 48, 88.2, 96 and 192 kHz; advertised blocks from 16 to 1024 samples        |
| Irregular callbacks                               | 0, 1, 3, 31, 64, 257 and 1537 samples; exact sample count; no buffer-guard writes or non-finite output |
| Empty callbacks                                   | No advancement of gain ramps or audio history                                                          |
| Session recall                                    | Restore before/after prepare; preserve channel names, disabled paths, gains and saved correction       |
| Render tail                                       | Delayed/filter output drains within the advertised tail                                                |

Lifecycle changes occur with processing stopped, as required by the processor
contract. Concurrent preset/metadata activity during processing is covered in
`ReliabilityTest.cpp`. The normal macOS build also verifies no heap allocation
or deallocation inside variable-size callbacks and parameter reconfiguration.

Known-delay fixtures check residual skew below 0.5 samples. Existing production
fixtures remain in `PluginProcessorTest.cpp`: moving boom, level/polarity
mismatch, reflections, speech gaps, speaker bleed and quad alignment. A good
correlation number alone is not the acceptance criterion.

## Sanitizers

```sh
cmake -S . -B build-ubsan -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DDIDICOMPENSATOR_SANITIZER=undefined
cmake --build build-ubsan --parallel 4 --target EngineTests ReliabilityTests \
  PluginProcessorTest RingBufferTest CrossCorrelatorTests ModuleBehaviorTests
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build-ubsan --output-on-failure --timeout 240
```

Use separate build directories for `thread` and `address`. To reuse dependencies
without fetching them, append `-DCPM_JUCE_SOURCE="$PWD/libs/juce"` and
`-DCPM_DOCTEST_SOURCE="$PWD/libs/doctest"` to the configure command.

On this workstation (macOS 26.5.1, Apple Silicon), TSan crashes before `main()`.
The same failure occurs with a minimal threaded program outside the sandbox,
using the Xcode, Command Line Tools and Homebrew Clang runtimes tested here.
ASan's minimal probe hangs. These failures cannot establish anything about
plugin memory safety. UBSan runs locally; it does not replace TSan or ASan.

The `Sanitizers` GitHub workflow runs all three configurations on macOS 14 and
uploads diagnostics. It is manual-only and has not been executed as part of
this change. Release triggers are unchanged. Do not sign off race or memory
safety until the corresponding instrumented suites actually pass.

Local verification: all seven CTest suites passed three consecutive Release
runs, and all seven passed with UndefinedBehaviorSanitizer. Standalone, AU,
VST3 and AAX also built successfully. This does not certify their host wrappers.

## Processing Budget

```sh
DIDI_BENCHMARK=1 build/test/EngineTests/EngineTests --test-case='eight-channel*'
DIDI_BENCHMARK=1 build/test/ReliabilityTests/ReliabilityTests --test-case='host callback deadline*'
```

Both benchmarks use eight channels, a 4096-sample window, Cascade Phase Assist
and a 192-tap FIR at full mix/strength. After 250 ms of warmup they measure 1000
callbacks. The processor measurement includes parameter capture and atomic
publication, not just the engine. Reports include p99, maximum time, the audio
deadline and the number of overruns. Run without compilers or other tests active.

The ordinary suite checks bounded FFT/candidate work and fair channel service
instead of asserting machine-dependent timing. Never infer a hard real-time
guarantee from a passing functional suite or a single timing run.

One local Release processor run on Apple Silicon measured:

| Rate    | Buffer | p99 ms | Maximum ms | Deadline ms | Overruns / 1000 |
| ------- | -----: | -----: | ---------: | ----------: | --------------: |
| 48 kHz  |     32 |  0.307 |      0.336 |       0.667 |               0 |
| 48 kHz  |     64 |  0.402 |      0.486 |       1.333 |               0 |
| 48 kHz  |    128 |  0.755 |      0.788 |       2.667 |               0 |
| 96 kHz  |     32 |  0.346 |      0.477 |       0.333 |              10 |
| 96 kHz  |     64 |  0.337 |      0.372 |       0.667 |               0 |
| 96 kHz  |    128 |  0.519 |      0.549 |       1.333 |               0 |
| 192 kHz |     32 |  0.213 |      0.318 |       0.167 |             250 |
| 192 kHz |     64 |  0.259 |      0.354 |       0.333 |               5 |
| 192 kHz |    128 |  0.412 |      0.453 |       0.667 |               0 |

The original 48 kHz/64-sample engine burst was about 1.35 ms at p99; the revised
engine measured about 0.46 ms. Spreading work removes that particular burst,
but does not make every configuration deadline-safe. In particular, one FFT
pair can still exceed a 32-sample deadline at 192 kHz. Start DAW testing at 64
samples for 48/96 kHz and 128 samples for 192 kHz, increasing the buffer if the
host reports overloads. These are starting points, not guaranteed minimums.
Supporting the extreme cases needs finer-grained FFT scheduling or a separately
designed asynchronous estimator, not hidden reductions in analysis quality.

## DAW Checklist

- Scan and load the newly built AU/VST3, checking its version and binary path.
- Exercise stereo, quad and eight-channel tracks with several instances.
- Change device, sample rate and buffer size; stop, seek and restart playback.
- Automate gain, bypass, reference, window and FIR settings during dialogue.
- Save, close and reopen a session, including a learned filter in Hold.
- Compare live playback, offline export and the end of the exported tail.
- Repeat the real microphone listening checks and watch the host's overload counter.

Wrapper validation, device drivers, actual DAW scheduling and installer tests
remain separate from the unit tests above.
