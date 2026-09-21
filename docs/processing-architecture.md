# Processing Architecture

Version 0.5.15 working tree. The product version has not changed.

## Boundaries

`DidiAlignment` is a static processing library. It uses JUCE audio buffers, DSP,
and core facilities, but does not depend on AudioProcessor, the editor, assets,
presets, or licensing. `EngineTests` links this target directly.

| Object                           | Owns                                                                                          |
| -------------------------------- | --------------------------------------------------------------------------------------------- |
| `AudioPluginAudioProcessor`      | Host parameters, session transactions, metadata, persistence, cross-thread publication        |
| `processing::AlignmentEngine`    | Analysis history, delay storage, per-channel Phase Assist, one FIR pair, processing lifecycle |
| `processing::Settings`           | A block's parameter and channel-enable values                                                 |
| `processing::DelayPlanner`       | Pure conversion from relative arrivals to non-negative delay targets                          |
| `processing::OutputStage`        | Dry input scratch, gain/polarity ramps, compensation crossfades                               |
| `processing::TelemetryCollector` | Audio-thread measurements and summary calculations                                            |
| `core::AtomicSnapshot`           | Coherent fixed-size publication without making the audio thread wait                          |

The correlator estimates arrivals. It no longer reads parameter pointers or
writes another object's delay history. The engine resolves the effective
reference and owns both target and applied delays.

## Thread And Lifetime Rules

- Call `prepare()` before processing, and again after a channel-layout or device
  change. Preparation, release, and destruction require processing to be stopped.
- During playback, only the processing thread accesses engine state. Audio
  buffers are borrowed for the duration of `process()`; the engine retains no
  host buffer pointers. Oversized blocks are split into prepared-size views.
  Calibration request generations must increase; stale requests are ignored.
- Engine telemetry references are for the owning thread only. The processor
  publishes a completed value frame, with session generation and sample count,
  for other threads. `getUiState()` returns a copy, not a live reference.
- Preset restore and Default use an off-audio transaction. If that transaction
  overlaps a callback, processing keeps its previous complete settings until a
  later callback. Default requests a reset; it does not clear live DSP directly.
- Names and session saving use an off-audio mutex. Saving can wait for a coherent
  calibration publication. Do not call persistence or metadata APIs from the
  audio callback. Individual host automation events remain independent; they
  are not implicitly grouped into one preset transaction.
- `AtomicSnapshot` has one publisher and multiple readers. Its payload words
  are atomic, with sequentially consistent ordering. Readers make at most three
  attempts. A busy reader never delays the audio publisher. Request publishers
  are serialized by the control transaction lock.

No processing worker thread was introduced. The engine has no shutdown joins,
background activation work, or dependency on a running message loop.

## Processing Policy

Only enabled channels participate in reference selection and delay planning.
If the selected reference is disabled, the first enabled path becomes the
effective reference. With every path disabled, compensation is dry. Manual
polarity and post gain still apply, as they do with global compensation off.

Gain and polarity changes ramp for 5 ms. Global and per-channel compensation
changes crossfade between raw and processed audio for 5 ms. This avoids a hard
waveform switch; it does not guarantee an inaudible transition between signals
with different delays. Short comb filtering or a level dip remains possible.
Delay movement continues to use interpolated reads and a bounded slew.

Analysis runs no more often than every 128/48000 seconds of audio. Low-signal
release and large-jump confirmation use elapsed time. FIR readiness requires a
continuous safe gate and closes immediately when that gate fails. Phase Assist
uses a fixed-duration history and searches every 512/48000 seconds, staggered
across paths. Smoothing uses elapsed samples rather than callback count.
Results may differ within an analysis/block interval when buffers are repartitioned.

The reference FFT is shared across measured paths for the same input history.
Window weights are prepared when the analysis configuration changes. Conjugate
frequency bins are evaluated once and mirrored for the inverse FFT.

Polarity is applied after Phase Assist and FIR. Stage before/after readings are
therefore pre-polarity; overall post correlation includes polarity and post gain.
The processor reports a conservative nonzero tail. Per-path acoustic delays are
not reported as a single uniform host-compensatable latency.

## FIR Recall

FIR remains one selected reference/target pair, not eight independent filters.
Once established, the pair stays fixed rather than following competing channel
scores on every block. In Hold, an incompatible reference or unavailable target
suspends the correction without discarding it.

JSON state version 9 stores the pair, sample rate, tap count, and learned/applied
coefficients. Old states still load; a pre-v9 Hold preset cannot recover a
correction that was never saved. Invalid coefficient data rejects the entire
preset before parameter changes are applied.

Bypass and same-rate device restarts retain calibration. A different sample
rate preserves it but does not apply it in Hold; returning to the matching rate
can resume it. Auto may learn a new calibration. Changing taps or selecting
Default deliberately resets calibration. Readiness counters and audio histories
are transient and are not restored from JSON.

## Verification

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
DIDI_BENCHMARK=1 build/test/EngineTests/EngineTests --test-case='eight-channel*'
```

Seven CTest suites cover the existing production scenarios plus reset/restore
during processing, disabled references, coherent frames, concurrent metadata,
FIR recall, independent editor themes, transition bounds, timing at different
sample rates, and headless layouts from two to eight channels. The Apple heap
guard still checks allocation and deallocation during playback reconfiguration.
Legacy white-box tests use explicit friends; production headers no longer change
class definitions under `UNIT_TESTING`.

Development builds support `-DDIDICOMPENSATOR_SANITIZER=thread` or `address` in a
separate build directory. When reusing downloaded dependencies, pass
`-DCPM_JUCE_SOURCE="$PWD/libs/juce"` and
`-DCPM_DOCTEST_SOURCE="$PWD/libs/doctest"` to avoid another fetch.

ThreadSanitizer could not run on this workstation: Apple Clang 17 and Homebrew
Clang 20 runtimes faulted during initialization, before test execution. An empty
instrumented program reproduced the failure. The concurrent tests pass normally,
but that is not a substitute for a successful race-detector run on another host.

The opt-in benchmark reports p99 and maximum callback time rather than asserting
a machine-dependent CI deadline. Eight channels with a 4096-sample analysis
window, Cascade and 192 FIR taps can exceed a 64-sample callback budget on this
machine. A final local run measured the following times in milliseconds:

| Block samples |   p99 | Maximum | Audio budget |
| ------------- | ----: | ------: | -----------: |
| 64            | 1.323 |   1.396 |        1.333 |
| 128           | 1.418 |   3.170 |        2.667 |
| 512           | 1.786 |   1.926 |       10.667 |

These are observations, not portable thresholds. The engine extraction does not
establish a hard real-time guarantee.
Repeat the measurement on supported hardware and inside a DAW before release.
No DAW validation or installer installation was performed for this refactor.
