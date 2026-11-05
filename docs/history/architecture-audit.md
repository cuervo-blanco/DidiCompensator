# Architecture Audit

> Snapshot as of 2026-09-20, version 0.5.15, commit `7b462e4`; not current.

Baseline: `7b462e4`, main, version 0.5.15. Audit date: 2026-09-20.
This records the pre-fix assessment. Implementation follow-up is summarized below;
see [Processing Architecture](../processing-architecture.md) for the current contracts.

## Decision

Do not start by moving `processBlock()` into an `AlignmentEngine`. That would
move the current ownership and policy problems without resolving them.

A small processing engine is a reasonable eventual boundary. It should own
audio runtime state, accept explicit settings, and return measurements. It
should not own APVTS, JSON, files, editor state, device selection, host callbacks,
or licensing activation. First establish those contracts in the existing code.

## Current Ownership And Threads

| State                                              | Owner today                                     | Access                                               | Concern                                                     |
| -------------------------------------------------- | ----------------------------------------------- | ---------------------------------------------------- | ----------------------------------------------------------- |
| Parameters                                         | Processor/APVTS                                 | Host, editor, parameter listeners, audio callback    | Individual atomics, not one configuration transaction       |
| Channel names                                      | Processor                                       | Editor and host save/restore                         | Unsynchronized mutable strings                              |
| Channel enable flags                               | Processor                                       | Editor/restore write; processor/estimator consume    | Atomic flags, but separate reference-selection policies     |
| Analysis history, delay buffers, Phase Assist, FIR | Processor and DSP members                       | Normally audio; Default preset also mutates directly | Runtime has more than one writer                            |
| Target and applied delays                          | Processor's `DelayHistory`                      | Estimator and processor both write                   | Estimation owns part of compensation policy                 |
| Telemetry                                          | Processor's `UiState`                           | Audio writes; presenter reads; reset also publishes  | Independently atomic values are not a coherent frame        |
| Theme                                              | Per-processor setting plus process-global theme | Editors read/write the global                        | Instances can affect one another                            |
| Preset chooser and presentation smoothing          | Editor                                          | Message thread                                       | Appropriate UI lifetime; not an audio-engine responsibility |

The runtime path is currently:

```text
host callback
  -> processor reads parameters and configures analysis
  -> CrossCorrelator reads parameter pointers, estimates lag, writes DelayHistory
  -> processor slews delays through RingBuffer
  -> PhaseAssist per measured channel
  -> one AdaptiveFirFilter on an automatically selected channel
  -> polarity and post gain
  -> independently published telemetry atomics
  -> editor presenter
```

## Findings

### A1. High: Default preset mutates live DSP from the message thread

The preset callback calls `processorRef.resetToDefaultState()` directly. That
clears the estimator, resets all filters, rewrites delay arrays, and reads DSP
again to publish telemetry. There is no handoff or exclusion against processing.
Clearing vectors and filter histories while the audio callback uses them is a
data race, not merely a possible visual glitch.

Evidence: `plugin/src/PluginEditor.cpp:342` and
`plugin/src/PluginProcessor.cpp:936`, particularly lines 951-968.

The audio thread must be the sole runtime writer during playback. Default/reset
should publish an explicit request that processing consumes at a defined
boundary. Preparation and teardown may mutate runtime only while processing is
quiescent. Do not solve this with a mutex that the callback must wait on.

### A2. High: Reference and channel-enable policy has three owners

The editor changes the selected reference when its Align toggle is disabled.
The processor independently chooses an enabled fallback. The correlator instead
clamps the raw parameter and returns it before checking whether it is enabled.
Preset restoration and headless use do not run the editor's workaround.

Evidence: `plugin/src/PluginEditor.cpp:660`,
`plugin/src/PluginProcessor.cpp:1021`,
`plugin/src/dsp/CrossCorrelator.cpp:188` and `:844`.

Confirmed with a public-API probe: four delayed copies, offsets 0/7/14/21 samples,
selected reference 0, channel 0 disabled. Telemetry reported reference 1 but its
tracked lag was still 7 samples. The disabled channel received 21 samples of
applied delay. This is audible-processing policy, not just inconsistent labels.

Resolve active paths and effective reference once. Give every stage that same
resolved configuration, including the all-disabled case. The editor should
display the result, not supply a rule required for correct DSP behavior.

### A3. High: Session metadata has no thread-safety contract

`channelDisplayNames` contains ordinary `juce::String` objects. Editor renaming
writes them; telemetry presentation and saving read them; host restoration
replaces them. Nothing serializes these accesses if a host saves/restores on a
different thread. String reference counting does not synchronize mutation of
the same String object.

Evidence: `plugin/src/PluginProcessor.cpp:857`, `:879`, `:912`, `:922`, and
`plugin/src/editor/EditorTelemetryPresenter.cpp:165`.

Put non-audio metadata behind an explicit synchronized snapshot or off-audio
lock. Do not move strings or this lock into the DSP callback. Define which host
callbacks can call each API; do not assume all state callbacks are UI callbacks.

### A4. Medium: Hold does not preserve the learned correction across a session reload

JSON saves FIR mode, taps, mix, and strength, but not coefficients or the learned
channel pair. `prepare()` resets the filter. Reloading a session saved in Hold
therefore restores an identity filter that cannot relearn while held.

Evidence: `plugin/src/JsonSerializer.cpp:97`,
`plugin/src/dsp/AdaptiveFirFilter.cpp:48` and `:174`.

Confirmed with a public-API probe at 48 kHz: a mild coloration learned from
correlation 0.9810 to 0.9994. After saving in Hold and restoring into a fresh
processor, mode remained Hold, the stage was inactive, and correlation was
0.9807 before and after.

There is also only one FIR object. The processor selects its target every block;
changing reference or target calls `reset()`, even in Hold. A second channel's
score can thus discard the first channel's learned filter.

Evidence: `plugin/include/DidiCompensator/PluginProcessor.h:172`,
`plugin/src/PluginProcessor.cpp:1037`,
`plugin/src/dsp/AdaptiveFirFilter.cpp:111`.

Decide whether FIR is per-path or explicitly one selected pair. Define retention
for Hold, bypass, reference changes, device changes, and reload. Preserve learned
coefficients separately from transient sample histories if session recall must
preserve the sound. Restoring coefficients needs a safe audio-thread handoff too.

### A5. Medium: Configuration and telemetry are not coherent snapshots

The processor and estimator reread parameter atomics at different points in a
block. JSON applies parameters one by one, then separately applies channel flags
and names. A callback can observe part of an old preset and part of a new one.
Independent atomic accesses prevent races on those individual scalars, not this
logical inconsistency.

Evidence: `plugin/src/JsonSerializer.cpp:330`,
`plugin/src/PluginProcessor.cpp:485`, `:516`, `:678`, `:834`.

Telemetry has the corresponding problem: input meters are published early,
output data later, then reference/status data. The presenter reads each atomic
separately. It can combine different blocks or different references even though
each read is individually safe.

Evidence: `plugin/src/PluginProcessor.cpp:497`, `:767`, `:1164`,
`plugin/src/editor/EditorTelemetryPresenter.cpp:80`.

Use a block settings value and a completed telemetry frame with a configuration
generation/sample position. Reading parameters once per block is useful but
does not by itself make a multi-parameter preset restore atomic. That requires
an explicit publication protocol. A bounded SPSC telemetry queue is one option
once the audio thread is the only producer; a naive shared double buffer is not.

### A6. Medium: Important timing rules depend on callback count

Low-signal release takes 16 analysis calls; FIR readiness takes 6-16 calls;
coefficient/mix smoothing uses fixed per-call factors. Phase Assist history size
depends on the prepared block size. Equivalent audio partitioned into different
host buffers therefore changes the time behavior and, potentially, the result.

For example, 16 callbacks at 48 kHz represent 21.3 ms with 64-sample blocks and
341.3 ms with 1024-sample blocks, after the analysis window is below threshold.
Oversize callbacks split into smaller views advance these counters per view.

Evidence: `plugin/src/dsp/CrossCorrelator.cpp:20`, `:805`,
`plugin/src/dsp/AdaptiveFirFilter.cpp:17`, `:132`, `:169`,
`plugin/src/dsp/PhaseAssist.cpp:68`.

Use elapsed samples/time and a defined analysis hop for these policies. Keep
callback partitioning separate from acoustic behavior. Validate tolerance across
partitions rather than require bit-identical floating-point output.

### A7. Medium: Appearance state leaks between plugin instances

`EditorTheme.cpp` stores a process-global `currentAppearanceMode`. Each editor
sets it from its own processor, while drawing helpers consult that global.
Opening a Light instance can affect an already-open Dark instance. Its cached
colors and dynamically drawn colors can disagree because its own setting did
not change and therefore does not trigger another theme refresh.

Evidence: `plugin/src/editor/EditorTheme.cpp:7`, `:24`, `:48`,
`plugin/src/PluginEditor.cpp:45`, `:355`.

Theme should be an editor-owned value passed to its components/look-and-feel.
This is outside the proposed audio engine, but demonstrates why a smaller
processor alone would not provide instance isolation.

### A8. Medium: Audio transitions are not uniformly controlled

Delay changes have a transition, but post gain and polarity are applied as
constant block multipliers. Disabling compensation immediately takes the dry
branch and clears applied delays/FIR. These operations can introduce waveform
discontinuities when automated during nonzero audio.

Evidence: `plugin/src/PluginProcessor.cpp:543`, `:638`, `:709`.

Give transitions a documented policy: gain ramps, bounded polarity/bypass
crossfades, and deliberate filter reset/retention. Test discontinuity bounds,
not only final gain or zero-allocation behavior. A crossfade itself has audible
tradeoffs for differently delayed signals; do not silently choose one here.

### A9. Medium: Positional result construction already hides a fallback error

One tracked-lag fallback returns three aggregate values, ending in `true`.
`LagEstimate` now contains lag, confidence, coherence, and valid, so this sets
coherence to 1 and leaves valid false. The stabilizer subsequently handles it
as invalid and can propagate the artificial coherence of 1 into gating.

Evidence: `plugin/src/dsp/CrossCorrelator.cpp:628`, `:363`, and
`plugin/include/DidiCompensator/dsp/CrossCorrelator.h:75`.

Use named construction and distinguish a fresh measurement from a held estimate.
That distinction belongs in the analysis contract, not in UI interpretation.
This finding is from source inspection; the rare fallback was not independently
driven by the public-API probes.

## Real-Time Safety And Lifetime

The recent preallocation work is valuable. Prepared FFT plans, reusable scratch
storage, and bounded-size views for oversized callbacks remove known heap work
from the tested processing paths. Existing APVTS listeners only set atomic flags.

There is not yet a deadline guarantee. GCC-PHAT runs every callback for each
measured path and recomputes the reference FFT for each pair. Cascade Phase
Assist evaluates 25 candidates per path over retained history every callback,
even when `allowUpdate` is false. Buffer movement and telemetry add further
work. Measure worst-case processing time, not just allocations or average CPU.
Sources: `CrossCorrelator.cpp:450`, `PhaseAssist.cpp:166` and `:247`.

Do not introduce a worker thread merely because an engine exists. First measure
and set an analysis cadence. An asynchronous estimator would additionally need
bounded queues, reference/configuration generations, stale-result rejection,
overrun policy, and a shutdown/join contract. The audio thread must never wait
for it, and offline rendering must remain defined.

Existing lifetimes are mostly understandable: processor-owned DSP, APVTS declared
before its borrowers, DelayHistory declared before the estimator, listeners
removed in the processor destructor, and SafePointer-protected file dialogs.
Keep these properties. Public APIs still expose a mutable active-channel array
and depend on a multi-step prepare/set-history/set-size protocol. Replace those
implicit preconditions with one preparation contract and narrow value APIs.

## Testability

All six existing CTest suites passed for this baseline. They provide meaningful
DSP scenarios, state migration checks, and an Apple heap-activity guard. They do
not establish race freedom, coherent concurrent preset loading, host callback
deadlines, or correct learned-state persistence.

Many older tests compile headers with `UNIT_TESTING`, changing private access to
public, and write raw parameter atomics. That couples tests to implementation,
bypasses parameter notifications, and gives test/production translation units
different class definitions. New reliability tests use the public parameter
API, which is the better direction.

DSP tests still link the plugin shared-code target. A reusable processing target
should build and run without the editor, assets, standalone window, or host
adapter. Keeping JUCE core/audio-buffer/FFT dependencies initially is reasonable;
removing all JUCE or adding a generic virtual DSP graph is not required.

Before extraction, add regressions for:

- Default/reset and state recall during processing, including ThreadSanitizer runs.
- Disabling/restoring the reference with no editor, and all channels disabled.
- Learn -> Hold -> save -> fresh instance -> restore, plus focus/reference changes.
- Same stream and timed events under multiple sample rates and block partitions.
- Concurrent editor metadata changes and host save/restore.
- Two simultaneous editors with different themes, followed by closing/reopening either.
- Gain, polarity, bypass and configuration transitions with waveform error bounds.
- Worst-case eight-channel, 4096-window, Cascade, 192-tap Auto processing deadlines.

The audit used a separate temporary public-API probe for A2 and A4. No DAW,
ThreadSanitizer, or deadline benchmark was run as part of this audit.

## Recommended Boundaries And Order

1. Fix the single-writer/reset and reference-policy defects with failing regressions first.
2. Separate persistent session settings, learned calibration, and transient audio history.
3. Introduce explicit block configuration and a coherent telemetry handoff; document producers, consumers, and overflow behavior.
4. Separate estimation results from delay planning. The correlator should not modify externally owned applied-delay state.
5. Move the stabilized runtime behind a small concrete engine with prepare, process and reset contracts. Keep APVTS, migrations, host identity, UI, and activation outside.
6. Create a headless processing test target and only then generalize interfaces needed by a second consumer.

An eventual engine can own the analysis history, shared scratch buffers, delay
planner, and per-path runtime. Per-channel objects should not each duplicate
reference FFTs or decide the global reference. FIR ownership must follow the
explicit product decision in A4, not whatever is easiest to move.

Unresolved host contracts also need decisions: the processor reports zero tail
despite buffered audio (`PluginProcessor.cpp:356`), added acoustic alignment delay
is not automatically the same as one uniform host-compensatable latency, and
polarity currently follows both adaptive stages. Define intended offline tails,
bypass, and signed-correlation semantics before preserving them as public APIs.

PACE is not a reason to rush this extraction. Keep its eventual host/application
integration isolated and keep blocking authorization work away from processing.
Choose any processing policy boundary after obtaining the selected PACE
integration requirements, rather than inventing a licensing engine now.

## Implementation Follow-Up

The fixes were established in the processor with regression tests before the
runtime was extracted. The resulting processor delegates DSP to `AlignmentEngine`,
rather than moving host parameters, JSON, or editor responsibilities into it.

| Finding | Change                                                                                                          |
| ------- | --------------------------------------------------------------------------------------------------------------- |
| A1      | Default and restore publish reset requests; the audio thread is the only live DSP writer                        |
| A2      | Enabled-path reference resolution is shared by processing and telemetry; editor no longer supplies a workaround |
| A3      | Session metadata and persistence are synchronized outside audio processing                                      |
| A4      | Versioned FIR calibration persists; Hold retains its pair and suspends incompatible processing                  |
| A5      | Transactional preset capture and coherent telemetry/calibration frames                                          |
| A6      | Sample/time-based gates and smoothing, bounded analysis cadence, fixed Phase Assist history                     |
| A7      | Editor-owned appearance, scoped rendering context, independent-instance regression                              |
| A8      | Five-millisecond post-gain/polarity ramps and compensation crossfades                                           |
| A9      | Named held-result construction, actual coherence, explicit held/fresh distinction                               |

Estimator/delay-history ownership and test-definition discrepancies were also
removed. The headless library and its tests build without the plugin adapter.

Follow-up: local ASan and TSan now run with the isolated upstream runtime fix
described in [Sanitizer Builds](../sanitizers.md); the instrumented suites pass.
No ownership workaround or sanitizer suppression was needed. The expanded
[performance matrix](../performance.md) records the operating envelope by sample
rate and buffer size, rather than treating 64 samples as one universal budget.
Tiny-buffer overloads and actual DAW validation remain separate concerns.
