# Processing Architecture

Ownership, threads and processing order of the shared processor and engine.
Saved state is in [Persistence](persistence.md); the standalone shell is in
[Standalone Shell](standalone-architecture.md).

![Runtime structure, 0.7.1](diagrams/runtime-structure-0.7.1.svg)

Build targets and what links them: [build-targets-0.7.1.svg](diagrams/build-targets-0.7.1.svg).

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

`DelayPlanner`, `OutputStage`, `LookaheadBuffer`, `Settings`, `AtomicSnapshot`
and `ControlTransaction` are header-only; a missing `.cpp` is not an
unfinished module.

The correlator estimates arrivals. It does not read parameter pointers or
write another object's delay history. The engine resolves the effective
reference and owns both target and applied delays.

`CrossCorrelator` keeps configuration, path state, the analysis schedule and
publication, and holds its internal components (`dsp/correlator/`, not used
outside it) by value. Per estimate it runs them in a fixed order: the history's
linear windows and levels, `correlator::GccPhatCorrelation` (spectra, coherence,
correlation curve), `correlator::followTrack` (track-aware peak selection),
`correlator::matchWaveformDelay` (integer snap or two-tap refinement), the tonal
fallback, then `correlator::stabilizeLagEstimate` (holds and jump
confirmation). The lag tracker and waveform matching keep no state of their own.

### Runtime Ownership

| Object                                          | Owner                        | Cardinality                             | Mutation boundary                                                   |
| ----------------------------------------------- | ---------------------------- | --------------------------------------- | ------------------------------------------------------------------- |
| `AlignmentEngine`                               | Processor                    | 1 per instance                          | Prepare/release with processing stopped; process on the audio owner |
| `CrossCorrelator`                               | Engine                       | 1, with per-channel histories           | Audio owner changes estimates and accepted lags                     |
| `correlator::PathState`                         | Correlator's prepared vector | 1 per configured channel                | Lag, lock, levels and pending `LagTrackingMemory`; not serialized   |
| `correlator::AnalysisHistory`                   | Correlator                   | 1, with per-channel windows             | Rolling analysis windows and their linear copies                    |
| `correlator::GccPhatCorrelation`                | Correlator                   | 1, with per-channel coherence histories | FFT plans and buffers, cached reference spectrum, correlation curve |
| `PhaseAssist`                                   | Engine array                 | 8 slots                                 | Runs on wet-active non-reference paths; only eligible ones search   |
| `AdaptiveFirFilter`                             | Engine                       | 1 selected pair                         | Learned/applied coefficients; compatible calibration is saved       |
| `LookaheadBuffer`, `RingBuffer`, `DelayHistory` | Engine                       | Shared objects with per-channel storage | Audio history, target and applied delays                            |
| Host audio buffer                               | Host                         | Borrowed per callback                   | No pointer survives the call                                        |
| `Settings` / `UiState`                          | Copied across boundaries     | Fixed-size values                       | Never transfer ownership of live filters                            |

The editor borrows the processor; closing it does not touch DSP or session
state. Editor attachments are declared so they are destroyed before their
controls; check destruction order when moving members.

## Thread And Lifetime Rules

| Context                        | May                                                                                    | Must not                                                                                    |
| ------------------------------ | -------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Audio processing thread        | Capture bounded settings, process prepared storage, publish atomic value frames        | File/network I/O, dialogs, metadata locks, waiting for UI, allocating new pipeline capacity |
| JUCE message thread            | Own widgets, attachments, timers, menus, dialogs, translation/theme changes            | Read or mutate live engine filters                                                          |
| Off-audio state/control caller | Save/restore sessions, update metadata, publish requests under the control transaction | Assume it owns audio state or is the GUI thread                                             |
| Host lifecycle caller          | Prepare/release when processing has stopped                                            | Destroy or reprepare the engine concurrently with its callback                              |

| Event                        | Audio callback sees                       | UI sees                                    |
| ---------------------------- | ----------------------------------------- | ------------------------------------------ |
| Ordinary parameter edit      | New scalar at the next successful capture | Attachment reflects the parameter          |
| Restore overlaps capture     | Previous complete `Settings`              | May already be updating controls           |
| Publication overlaps UI read | Processing continues                      | Previous complete snapshot if retries fail |
| Lookahead changed            | New buffered delay through a transition   | Requested value immediately                |
| Editor closes                | Processing continues                      | Nothing                                    |

- Call `prepare()` before processing, and again after a channel-layout or device
  change. Preparation, release, and destruction require processing to be stopped.
  Preparation allocates; playback reuses reserved capacity.
- During playback, only the processing thread accesses engine state. Audio
  buffers are borrowed for the duration of `process()`. Oversized blocks are
  split into prepared-size views. A zero-sample callback still captures
  settings but advances no audio history or ramp.
  Calibration request generations must increase; stale requests are ignored.
- Engine telemetry references are for the owning thread only. The processor
  publishes a completed value frame, with session generation and sample count,
  for other threads. `getUiState()` returns a copy and takes a reader-side
  mutex: it is not an audio-thread API.
- Preset restore and Default use an off-audio `ControlTransaction`. If that
  transaction overlaps a callback, processing keeps its previous complete
  settings until a later callback. Default requests a reset; it does not clear
  live DSP directly.
- Names and session saving use an off-audio mutex. Saving can wait for a coherent
  calibration publication. Do not call persistence or metadata APIs from the
  audio callback. Individual host automation events remain independent; they
  are not implicitly grouped into one preset transaction.
- `AtomicSnapshot` has one publisher and multiple readers. Its payload words
  are atomic, with sequentially consistent ordering. Readers make at most three
  attempts. A busy reader never delays the audio publisher. Request publishers
  are serialized by the control transaction lock.
- `prepareToPlay` sets the lookahead latency directly; later changes reach the
  host from a 20 Hz processor timer on the message thread, never from the
  callback.

There is no processing worker thread. The engine has no shutdown joins,
background activation work, or dependency on a running message loop; offline
rendering advances learning and ramps by processed samples.

## Processing Order

Per bounded slice in `AlignmentEngine::processAudioBlock`:

| Step | Audio point                        | Why the order matters                                        |
| ---: | ---------------------------------- | ------------------------------------------------------------ |
|    1 | Pending reset, input telemetry     | Analysis and meters see raw input, before gain/polarity      |
|    2 | Analysis, `DelayPlanner` targets   | Decisions only; no processed audio                           |
|    3 | Common lookahead                   | Analysis sees newer audio than is being heard                |
|    4 | Compensation-dry capture           | Bypass must not mix undelayed dry with lookahead-delayed wet |
|    5 | Fractional delay reads             | Applied delay may still be moving toward the target          |
|    6 | Phase Assist, then FIR             | FIR learns the signal after the earlier stage                |
|    7 | Compensation blend, gain, polarity | Manual controls survive compensation bypass                  |
|    8 | Output telemetry                   | Overall post correlation includes manual controls            |

Stage before/after readings are therefore pre-polarity. Lookahead keeps no
timestamped decision queue: the latest accepted timing is applied to buffered
audio. See [Lookahead](lookahead.md).

## Delay Planning And Limits

Positive lag means a path arrived later than the reference.

```text
latestArrival  = max(0, trackedLag[each enabled path])
targetDelay[i] = clamp(latestArrival - trackedLag[i], 0, maxDelay)
maxDelay       = analysisWindow / 2   (AlignmentEngine::configureAnalysisPipeline)
```

No path is advanced, so the reference itself can be delayed. At 48 kHz:

| Window |  History |           Maximum delay |
| -----: | -------: | ----------------------: |
|    512 | 10.67 ms |   256 samples / 5.33 ms |
|   1024 | 21.33 ms |  512 samples / 10.67 ms |
|   2048 | 42.67 ms | 1024 samples / 21.33 ms |
|   4096 | 85.33 ms | 2048 samples / 42.67 ms |

Positive and negative lags can spread wider than the maximum delay; clamping
then prevents full alignment. Per slice of N samples the applied delay moves
at most 0.33·N samples (`maximumDelayStepPerBlockFactor`), crossfading between
the old and new delay reads; reads interpolate linearly between neighbouring
samples. Only common lookahead is reported as
host latency; per-path delays are not.

### Prepared Capacity

`AlignmentEngine::prepare` reserves for the largest option, so switching
options during playback never allocates: the largest analysis window
(`analysisWindowOptions`, 4096), the most FIR taps
(`AdaptiveFirFilter::maximumTapCount`, 192) and the longest lookahead
(`lookaheadMilliseconds`, 500 ms). The delay ring holds half the largest window
plus two prepared blocks and the interpolation span, rounded up to a power of
two. Changing the window refills analysis history but keeps the applied delay.

## Processing Policy

Only enabled channels participate in reference selection and delay planning.
If the selected reference is disabled, the first enabled path becomes the
effective reference. With every path disabled, compensation is dry. Manual
polarity and post gain still apply, as they do with global compensation off.

Gain and polarity changes ramp for 5 ms. Global and per-channel compensation
changes crossfade between raw and processed audio for 5 ms. This avoids a hard
waveform switch; it does not guarantee an inaudible transition between signals
with different delays. Short comb filtering or a level dip remains possible.

The tracker verifies proposed timing changes against the overlapping waveform
fit and retains delay through quiet sections without claiming a fresh lock.
See [Recorded-Audio Tests](recorded-audio-tests.md).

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

The processor reports a conservative nonzero tail.

## FIR Recall

FIR remains one selected reference/target pair, not eight independent filters.
Once established, the pair stays fixed rather than following competing channel
scores on every block. In Hold, an incompatible reference or unavailable target
suspends the correction without discarding it.

Saved sessions store the pair, sample rate, tap count and learned/applied
coefficients; see [Persistence](persistence.md) for versions and rejection
rules.

Bypass and same-rate device restarts retain calibration. A different sample
rate preserves it but does not apply it in Hold; returning to the matching rate
can resume it. Auto may learn a new calibration. Changing taps or selecting
Default deliberately resets calibration. Readiness counters and audio histories
are transient and are not restored from JSON.

## Verification

Suites, labels and commands are listed in [AGENTS.md](../AGENTS.md#test-suites).
The Apple heap guard (`ReliabilityTests`) asserts no allocation or
deallocation on the audio thread during variable-size callbacks and
parameter-driven reconfiguration (not `prepareToPlay`, which allocates); it is
disabled in sanitizer builds. White-box tests use the friend structs in
`test/support`; production headers never change under a test macro.

See [Host Validation](host-validation.md) for lifecycle and DAW checks,
[Processing Budget](performance.md) for the callback matrix, and
[Sanitizer Builds](sanitizers.md) for instrumented builds.
