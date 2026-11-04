# Processing Architecture

Architecture introduced during 0.5.15 and retained in 0.7.0. For the full
walkthrough, see the [Developer Handbook](developer-handbook.md).

## Boundaries

`DidiAlignment` is a static processing library. It uses JUCE audio buffers, DSP,
and core facilities, but does not depend on AudioProcessor, the editor, assets,
presets, or licensing. `EngineTests` links this target directly.

| Object                           | Owns                                                                                                       |
| -------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| `AudioPluginAudioProcessor`      | Host parameters, session transactions, metadata, capturing and applying sessions, cross-thread publication |
| `JsonSerializer`                 | Saved-state format, validation and all migrations                                                          |
| `processing::AlignmentEngine`    | Analysis history, delay storage, per-channel Phase Assist, one FIR pair, processing lifecycle              |
| `processing::Settings`           | A block's parameter and channel-enable values                                                              |
| `processing::DelayPlanner`       | Pure conversion from relative arrivals to non-negative delay targets                                       |
| `processing::OutputStage`        | Dry input scratch, gain/polarity ramps, compensation crossfades                                            |
| `processing::TelemetryCollector` | Audio-thread measurements and summary calculations                                                         |
| `core::AtomicSnapshot`           | Coherent fixed-size publication without making the audio thread wait                                       |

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

The working-tree recorded-speech fix verifies proposed timing changes against
the overlapping waveform fit and retains delay through quiet sections without
claiming a fresh lock. See [Recorded-Audio Tests](recorded-audio-tests.md).

Analysis distributes FFT pairs across callbacks. Stereo retains its 128/48000
second cadence. With eight active paths, a nominal sweep takes 224/48000 seconds,
rounded to callback boundaries. Level gates still update for every path; a
pending FFT does not keep an unsafe gate open. Each pair tracks its own elapsed
time for coherence smoothing and jump confirmation. FIR readiness requires a
continuous safe gate and closes immediately when that gate fails. Phase Assist
distributes candidate evaluations over 512/48000 seconds, using one fixed audio
snapshot per search. An unsafe gate discards unfinished searches. Smoothing uses
elapsed samples rather than callback count.
Results may differ within an analysis/block interval when buffers are repartitioned.

The reference FFT is shared across measured paths for the same input history.
Window weights are prepared when the analysis configuration changes. Real-input
FFT transforms avoid computing redundant negative-frequency bins. All FFT and
phase-search storage is prepared before playback.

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

Eleven CTest suites on macOS cover the existing production scenarios plus reset/restore
during processing, disabled references, coherent frames, concurrent metadata,
FIR recall, independent editor themes, transition bounds, timing at different
sample rates, and headless layouts from two to eight channels. The Apple heap
guard still checks allocation and deallocation during playback reconfiguration.
Legacy white-box tests use explicit friends; production headers no longer change
class definitions under `UNIT_TESTING`.

The standalone shell has separate menu, preferences, and component-lifetime
tests. See [Standalone Shell](standalone-architecture.md) for its ownership rules.

Development builds support `-DDIDICOMPENSATOR_SANITIZER=thread`, `address`, or `undefined` in a
separate build directory. That configure uses the existing `libs/juce` and
`libs/doctest` without another fetch; `-DCPM_JUCE_SOURCE` and
`-DCPM_DOCTEST_SOURCE` select other copies.

Configuration runs a small threaded executable with a 15-second timeout, then
checks that a known faulty program produces the expected sanitizer diagnostic.
A failed control stops configuration and produces `sanitizer-preflight.log`;
it never silently substitutes an ordinary build.
The manual-only `Sanitizers` workflow provides a second execution environment.
Heap interception is tested separately in ordinary macOS builds, not combined
with sanitizer malloc interception.

See [Host Validation](host-validation.md) for lifecycle and DAW checks,
[Processing Budget](performance.md) for the full callback matrix, and
[Sanitizer Builds](sanitizers.md) for the isolated macOS runtime fix.
