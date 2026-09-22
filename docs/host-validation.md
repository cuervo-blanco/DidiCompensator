# Host Validation

These tests exercise the processor through JUCE's host-facing API. They do not
load an AU/VST3 wrapper or open a physical audio device.

For the separate AU/VST3 validators, installer checks and manual host/licensing
sign-off, see [Release Readiness](release-readiness.md).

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
  PluginProcessorTest RingBufferTest CrossCorrelatorTests ModuleBehaviorTests PerformanceSummaryTests
cmake --build build-ubsan --parallel 4 --target StandaloneTests
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build-ubsan --output-on-failure --timeout 240
```

Use separate build directories for `thread` and `address`. To reuse dependencies
without fetching them, append `-DCPM_JUCE_SOURCE="$PWD/libs/juce"` and
`-DCPM_DOCTEST_SOURCE="$PWD/libs/doctest"` to the configure command.

The older TSan/ASan runtimes failed before `main()` on this workstation
(macOS 26.5.1, Apple Silicon). An isolated backport of the upstream LLVM dyld
startup fix now allows both to run, without changes to production code or the
system toolchain. See [Sanitizer Builds](sanitizers.md) for the pinned recipe.
Configuration checks both successful startup and detection of a known bug.

The `Sanitizers` GitHub workflow runs all three configurations on macOS 14 and
uploads diagnostics. It is manual-only and has not been executed as part of
this change. Release triggers are unchanged. Do not sign off race or memory
safety until the corresponding instrumented suites actually pass.

The earlier instrumentation pass covered eight CTest suites with Release, ASan,
TSan and UBSan. The standalone refactor added a ninth suite, verified with Release,
ASan and TSan. Release-readiness tooling adds a tenth, Python-only suite that tests
the evidence checks, not PACE enforcement. These are separate from actual host
wrapper or device validation.

## Processing Budget

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDIDICOMPENSATOR_BUILD_BENCHMARK=ON
cmake --build build --parallel 4 --target CallbackBenchmark
build/test/PerformanceTests/CallbackBenchmark --csv build/performance.csv
```

The dedicated matrix measures 44.1/48/96/192 kHz at 16/32/64/128/256 samples,
including startup, steady processing and configuration changes. It records
wall and thread CPU times, deadline misses and workload validation in CSV.
See [Processing Budget](performance.md) for methodology and results.
Ordinary tests assert bounded work and fair service, not hardware-specific timing.

## DAW Checklist {#daw-checklist}

- Scan and load the newly built AU/VST3, checking its version and binary path.
- Exercise stereo, quad and eight-channel tracks with several instances.
- Change device, sample rate and buffer size; stop, seek and restart playback.
- Automate gain, bypass, reference, window and FIR settings during dialogue.
- Save, close and reopen a session, including a learned filter in Hold.
- Compare live playback, offline export and the end of the exported tail.
- Repeat the real microphone listening checks and watch the host's overload counter.

Wrapper validation, device drivers, actual DAW scheduling and installer tests
remain separate from the unit tests above.
