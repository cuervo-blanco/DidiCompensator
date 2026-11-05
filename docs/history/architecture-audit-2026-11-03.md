# Code Audit, 2026-11-03

> Snapshot as of 2026-11-03, version 0.7.0, commit `b8ce7c2`; not current.

Baseline: `b8ce7c2`, main, version 0.7.0. Scope: `plugin/`, `test/`, CMake, CI,
scripts and docs. This is a follow-up to [the September audit](architecture-audit.md),
whose nine findings (A1-A9) are all resolved in the current tree. The focus here
is structure, maintainability, modularity and remaining limitations.

## Verdict

The codebase is in good shape for a single-developer audio plugin. The
September extraction worked: `AlignmentEngine` is a real single-writer
processing core, host/editor/persistence concerns sit outside it, telemetry
is published as a coherent frame, and the headless `DidiAlignment` library
builds and tests without the plugin wrapper. Real-time safety is treated
seriously (preallocation, bounded splitting of oversize callbacks, heap
monitor test, sanitizer builds).

The remaining debt is concentrated in four places:

1. **Duplicated product constants** (option tables, parameter IDs, channel
   limits, legacy migrations) spread across the processor, engine, serializer
   and editor. This is the most likely source of future drift bugs.
2. **`CrossCorrelator`** is a 1000-line struct-of-arrays state machine with
   seven hand-written reset paths and repeated decay expressions. It works, but
   it is the hardest file to change safely.
3. **Theme state is ambient** (a thread-local drawing context) rather than
   explicit, and the editor repaints everything at 30 Hz unconditionally.
4. **CI does not run on pushes or pull requests**, only on tags and manual
   dispatch, and only on macOS. clang-tidy is configured but never executed.

None of these are blockers. The ordering below is by expected payoff per hour.

## Layering as built

```text
DidiAlignment (static, headless)      AudioPlugin (JUCE plugin target)       AudioPlugin_Standalone
  core/   RingBuffer, AnalysisBuffer,   PluginProcessor (APVTS, JSON, host)     StandaloneApp, standalone/Window,
          AtomicSnapshot,               JsonSerializer                          EditorHost, MenuModel, Preferences,
          ControlTransaction,           PluginEditor + editor/components        Localization, Theme, AudioSettings
          DelayHistory, Utils           editor/EditorTheme, EditorDrawing,
  dsp/    CrossCorrelator, LagTracking,        EditorTelemetryPresenter,
          PhaseAssist, AdaptiveFirFilter        ParameterBindings, PresetManager
  processing/ AlignmentEngine, Settings,
          Telemetry(+Collector), OutputStage,
          LookaheadBuffer, DelayPlanner, Timing
```

Dependency direction is correct: `processing` depends on `dsp` and `core`;
nothing below `PluginProcessor` knows about APVTS, JUCE components or files.
The one inversion is `DidiStandaloneSupport` linking `PUBLIC AudioPlugin`
(`plugin/CMakeLists.txt:254`), which makes `StandaloneTests` pull the whole
plugin and editor.

Thread model (verified in source): the audio thread is the only writer of
engine state. Control threads mutate host parameters and session metadata
under `sessionMutex` and bump `sessionSequence`; the audio thread keeps its
previous `Settings` while the sequence is odd (`PluginProcessor.cpp:362-392`).
Telemetry and FIR calibration cross to the UI via `core::AtomicSnapshot`,
a word-wise atomic seqlock with a bounded reader (`AtomicSnapshot.h:40-55`).
Default/restore publish a reset generation and a calibration request; the
engine consumes both at block boundaries (`AlignmentEngine.cpp:123-130, 169-175`).
This is sound.

## Functional limitations

These are product limits, not defects. Several are already documented; the
ones marked **new** are not called out anywhere in `docs/`.

| Limit                                                                                                                | Where                                                      | Note                                                                                                                                                                                                                                                                                                                         |
| -------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --- | -------------------------------------------------------- |
| Maximum correctable delay is `analysisWindow / 2` samples, so at most 2048 samples                                   | `AlignmentEngine.cpp:274`                                  | **new**: the range is in samples, not time. 42.7 ms at 48 kHz, 21.3 ms at 96 kHz, 10.7 ms at 192 kHz. A 3 m boom is ~8.7 ms, so 192 kHz sessions have little headroom and the UI only shows the sample/ms range, not a warning.                                                                                              |
| Fractional delay uses two-point linear interpolation                                                                 | `RingBuffer.cpp:256-268`                                   | **new**: a 0.5-sample fractional delay is a comb low-pass (about -2 dB at 10 kHz, -∞ at Nyquist). The estimator snaps exact integer matches (`CrossCorrelator.cpp:779-787`), which hides this in synthetic tests but not on real fractional paths. Third-order Lagrange or a Thiran all-pass would remove it at modest cost. |
| Only positive delays; every path is delayed to the latest arrival                                                    | `DelayPlanner.h:15-20`                                     | Inherent to a causal aligner. Documented.                                                                                                                                                                                                                                                                                    |
| Alignment delay is not reported as host latency; only lookahead is                                                   | `PluginProcessor.cpp:336`                                  | Documented decision; other tracks in the session are not compensated for the added alignment delay.                                                                                                                                                                                                                          |
| One adaptive FIR for one automatically selected pair                                                                 | `AlignmentEngine.h:49`, `.cpp:322-371`                     | Documented. The focus selector heuristic (`score += 0.25 \*                                                                                                                                                                                                                                                                  | lag | ` etc.) is inline in the engine with no test of its own. |
| Delay jumps are crossfaded within a block, at most 0.33 × block samples per block                                    | `AlignmentEngine.cpp:9, 190-199`, `RingBuffer.cpp:162-192` | Documented tradeoff (A8). A 2048-sample jump at 128-sample blocks is 48 consecutive comb-filtered crossfades (~128 ms). No "wait for a gap" policy exists; tracking confirmation reduces how often this happens.                                                                                                             |
| Phase Assist searches a fixed grid of 6 or 25 phase candidates at two fixed centre frequencies                       | `PhaseAssist.cpp:12-16`                                    | Conservative by design. Cannot follow frequency-dependent delay beyond the two bands.                                                                                                                                                                                                                                        |
| Legacy XML sessions lose lookahead and tracking response                                                             | `PluginProcessor.cpp:441-444`                              | Reset to defaults on load; acceptable but silent.                                                                                                                                                                                                                                                                            |
| When the host delivers fewer channels than prepared, audio passes through untouched and lookahead latency disappears | `AlignmentEngine.cpp:87-91`                                | Edge case; a layout change should trigger `prepareToPlay`, but the fallback changes latency without notice.                                                                                                                                                                                                                  |
| CI builds and validates macOS arm64 only                                                                             | `.github/workflows/ci.yaml:819-825`                        | LV2, Windows AAX and VST2 branches in CMake are untested.                                                                                                                                                                                                                                                                    |

## Findings

### F1. High value: product constants are defined in several places

| Constant                                                              | Definitions                                                                                                                                                                                                                        |
| --------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Analysis window options `{512,1024,2048,4096}`                        | `PluginProcessor.cpp:17`, `AlignmentEngine.cpp:7`                                                                                                                                                                                  |
| FIR tap options `{24,48,96,192}`                                      | `PluginProcessor.cpp:18`, `AlignmentEngine.cpp:8`, as `24 << index` in `JsonSerializer.cpp:213, 375`                                                                                                                               |
| Channel limit 8                                                       | `Telemetry.h:7-8` (two names), `PluginProcessor.h:32`, `JsonSerializer.h:21`, `ChannelTable.h:14`, `PluginEditor.h:50`, literal `8` in `Settings.h:23-25`, `OutputStage.h:68`, `AdaptiveFirFilter.cpp:80`, `AnalysisPanel.cpp:127` |
| Parameter ID helpers (`invertChannelNPolarity`, `channelNPostGainDb`) | `PluginProcessor.cpp:122-130`, `JsonSerializer.cpp:52-60`, `EditorSupport.cpp:9-17`                                                                                                                                                |
| Parameter ID string literals                                          | 40 occurrences across `PluginProcessor.cpp`, `JsonSerializer.cpp`, `ParameterBindings.cpp`                                                                                                                                         |
| Threshold dB clamp and legacy gain-to-dB migration                    | `PluginProcessor.cpp:39-49`, `JsonSerializer.cpp:40-50`, `CrossCorrelator.cpp:9`, `AlignmentEngine.cpp:18-21`                                                                                                                      |
| Legacy FIR-mode migration                                             | `PluginProcessor.cpp:132-139`, `JsonSerializer.cpp:120-127`                                                                                                                                                                        |
| Choice labels (`Off/Broad/Cascade`, `Off/Auto/Hold`, channel names)   | `PluginProcessor.cpp:92-110` and again in `AnalysisPanel.cpp:127-135`                                                                                                                                                              |
| Normalised correlation of two buffers                                 | `TelemetryCollector.cpp:18`, `AdaptiveFirFilter.cpp:445`, `PhaseAssist.cpp:111` (returns -1 on silence, the others 0)                                                                                                              |

`LookaheadBuffer.h:8-16` already shows the right pattern: one `inline constexpr`
table plus one conversion function, consumed by the processor, serializer and
engine. Apply the same to the rest.

**Recommendation.** Add `processing/Options.h` (window, tap, lookahead and
tracking tables plus index-to-value helpers and the channel limit),
`ParameterIds.h` (every APVTS ID as a `constexpr` plus the two per-channel
helpers) and `dsp/Statistics.h` (RMS and normalised correlation). Delete the
copies. This is mechanical, low risk, and removes the most likely class of
future bug (a table edited in one place).

### F2. High value: `CrossCorrelator` per-channel state is a struct of arrays with seven reset paths

`CrossCorrelator.h:118-135` holds fifteen parallel per-channel `juce::Array`s.
Subsets of them are reset by hand in `clear()` (`.cpp:148-173`),
`invalidateTracking()` (`200-211`), `resetTrackingState()` (`382-397`), the
all-disabled branch (`912-926`), the reference-channel block (`934-944`), the
`clearMeasuredChannel` lambda (`948-959`) and the silence branch (`971-983`).
Each list is slightly different, which is correct today but is exactly the
shape of code that breaks when a sixteenth field is added.

The "hold previous estimate with decayed confidence" expression is written out
four times (`440-452`, `745-752`, `753-764`, `826-835`), each repeating
`std::pow(holdConfidenceDecay, analysisStepSeconds * 48000.0 / 128.0)`.

`stabilizeLagEstimate` and `estimateLagGccPhat` carry about twenty unnamed
thresholds (`0.99999`, `0.95`, `0.8`, `0.5`, `0.01`, `16..48`, `/64`,
`0.12 + 0.88 c²`). They are tuned and tested, but they are not discoverable.

**Recommendation.**

- Introduce `struct PathState { float committedLag, confidence, coherence, rms, polarityCorrelation; bool signalDetected, accepted, held, potentialInversion, trackInitialized, reacquiring; LagTrackingMemory memory; int samplesSinceEstimate; void clearTrack(); void withdrawLock(); void clearAll(); }` and hold `std::array<PathState, 8>`. Each of the seven reset sites becomes one named call.
- Extract `heldEstimate(const PathState&, float incomingCoherence)` for the decayed-hold value, and `decayPerStep()` for the time normalisation.
- Move the tuning constants into a `CorrelatorTuning` struct in the header with one comment each. Keep the values identical so the recorded-audio tests stay green.
- Split the file: `CrossCorrelator.cpp` (buffering, cadence, `analyze()`), `GccPhat.cpp` (spectral estimate), `LagStabilizer.cpp` (`stabilizeLagEstimate` and the hold logic). Each is independently testable through the existing `CorrelatorAccess` friend.

### F3. Medium: engine policy constants and the focus heuristic are inline

The adaptive-FIR gate thresholds (`AlignmentEngine.cpp:231-241`: `0.22`,
`0.18`, `0.25`, `0.05`, `0.35`, `0.30`, `1.5`) and the focus-channel scoring
(`349-368`) are policy, not plumbing. They live in the engine with no names
and no direct tests. `DelayPlanner` shows the right shape: a tiny pure
function with a test.

**Recommendation.** `processing/FirGatePolicy.h` (pure function from
`ChannelAnalysisState` + block correlation to `GateState`) and
`processing/FocusSelector.h` (pure function from analysis states and
calibration to a channel index). Both become unit-testable without audio.

### F4. Medium: per-block copies of the FIR calibration

`AdaptiveFirFilter::Calibration` is about 1.6 KB (two 192-float arrays).
`AlignmentEngine` copies it three times per block: in `getSelectedFocusChannel`
(`.cpp:324` via `calibration()`), in `updateTelemetry` (`391`), and again in
`PluginProcessor::publishRuntime` (`PluginProcessor.cpp:338`), which then
performs ~400 atomic 32-bit stores into the `AtomicSnapshot` every callback
even when nothing changed.

**Recommendation.** Cache the live calibration once per block in the engine
and publish `calibrationResults` only when its generation or coefficients
changed (a dirty flag set by the filter when it learns). This is a few lines
and removes measurable per-callback work at small buffer sizes.

### F5. Medium: `RingBuffer` hot path is per-sample and half its API is unused

`store` writes sample by sample through `setSample` (`RingBuffer.cpp:55-60`);
`fetch` reads through `readSampleInterpolated`, which bounds-checks every
sample twice (`240-268`). For 8 channels this is the single largest non-FFT
cost in the callback. `fetchAdd`, `fetchInterpolatedAdd`, the gain overloads,
`getOffset`, and `Utils.h` `isPow2/nextPow2/ceilDiv/roundUpToMultiple/chooseRingSize_pow2Blocks`
have no callers in product code. `RingBufferStatus::bufferUnderrun` and
`cpuOverload` are never returned.

**Recommendation.** Copy in at most two contiguous segments with
`juce::FloatVectorOperations` for store and integer fetch; keep the interpolated
path only for the fractional part. Delete the unused overloads and helpers, or
move them to the test tree if the tests need them. This also pairs with
replacing linear interpolation (see limitations) because that is the one
remaining per-sample loop.

### F6. Medium: persistence is split between the serializer and the processor

`JsonSerializer::deserialize` parses, validates, and then applies values
straight into APVTS with `setValueNotifyingHost` (`JsonSerializer.cpp:392,
437-482`). The legacy XML path and its migrations live in the processor
instead (`PluginProcessor.cpp:141-176, 436-452`). So the serializer cannot be
tested without an APVTS, and a reader has to look in two files to learn what
"restore" means.

**Recommendation.** Make the serializer pure: `parse(stream) -> Expected<SessionState>`
and `write(const SessionState&) -> String`, where `SessionState` is a plain
struct (parameters, channel names, enables, appearance, calibration). The
processor owns one `applySession(const SessionState&)` used by JSON, legacy
XML and `resetToDefaultState`. This also lets the standalone `Preferences`
and the release scripts reuse the format without JUCE plugin headers.

### F7. Medium: editor theme is ambient state

Every colour function in `EditorTheme.cpp:74-343` reads a `thread_local`
drawing context set by `ScopedTheme` (`EditorTheme.cpp:8-9, 31-53`). Forgetting
a `ScopedTheme` does not fail; it silently falls back to the process-wide
standalone mode. The editor currently has thirteen `ScopedTheme` guards and
each component re-enters one in `paint`, `setState` and `applyTheme`. The
look-and-feel object is also destroyed and recreated on every appearance
change (`PluginEditor.cpp:397-399`).

**Recommendation.** Replace the free functions with a `Palette` value type
(`struct Palette { Colour appBackground, panelBackground, ...; static Palette forMode(ResolvedAppearance); }`)
owned by `EditorLookAndFeel`. Components get it via
`dynamic_cast<EditorLookAndFeel&>(getLookAndFeel()).palette()` or receive a
`const Palette&` in `setState`. The presenter already builds colours into
`ChannelRowState`, so most call sites are a one-line change. Remove the
thread-local and the standalone global once the standalone shell passes its
mode explicitly.

### F8. Medium: UI refresh is unconditional

`timerCallback` (`PluginEditor.cpp:606-620`) rebuilds the whole presentation,
calls `repaint()` on the editor and the channel table, and `refreshTelemetry`
calls `repaint()` again (`731`), thirty times a second, whether or not the
engine produced a new frame. `EditorTelemetryPresenter::build` is one
450-line function (`EditorTelemetryPresenter.cpp:75-526`) and takes the
processor's session lock up to 17 times per frame via `getChannelDisplayName`
and `isChannelAlignmentEnabled`.

**Recommendation.**

- Skip the rebuild when `UiState::processedSamples` and `settingsGeneration` are unchanged, and when the processor's session sequence is unchanged.
- Give the processor a `SessionSnapshot sessionSnapshot() const` (names + enables under one lock) and pass it to the presenter.
- Split `build` into `buildChannelRow`, `buildPolaritySummary`, `buildStatus`, `buildStageReadouts`. Keep the smoothing state in a small `VisualSmoother` struct per channel so the arrays of parallel members in the presenter header (`EditorTelemetryPresenter.h:40-60`) collapse the same way as F2.
- Have components repaint only the regions whose state changed; `VerticalMeterComponent` already paints from a reference and is cheap, the big cost is the card backgrounds.

### F9. Low: small API and hygiene items

- `TelemetryCollector::finish` takes ten parameters (`TelemetryCollector.h:39-48`). Pass a `const EngineView&` struct instead.
- `DelayHistory` uses `juce::Array<float>` resized at prepare (`DelayHistory.h:24-25`); a `std::array<float, maximumSupportedChannelCount>` removes a heap object and the `size()` guards in the collector.
- `setChannelAlignmentEnabled` and `applyPersistentChannelState` are `noexcept` but lock a mutex and assign `juce::String`s (`PluginProcessor.cpp:531-567`). Either drop `noexcept` or accept that an exception terminates.
- `getStateInformation` spins with `std::this_thread::yield()` until a coherent calibration frame is read (`PluginProcessor.cpp:414-415`). Bounded in practice, but a `for` with a retry cap plus the cached value would be safer under a suspended audio thread.
- `getEditorDimensionsForChannelCount` ignores its argument (`EditorTheme.cpp:344-348`).
- `translateHelpKey` is a forty-branch `if` chain over string keys (`EditorSupport.cpp:26-187`). A `static const std::unordered_map<juce::String, const char*>` or a `switch` on an enum is clearer and lets the documentation test check that every registered help key exists.
- `EditorTheme.h` exports 55 free colour functions plus layout constants; after F7 this header shrinks to the `Palette` and the layout constants.
- `AudioPlugin` is the CMake target name while the product is `DidiCompensator` (`plugin/CMakeLists.txt:106`). Renaming is a global search-and-replace across tests, scripts and CI; worth doing once before adding more targets.
- `DidiAlignment` links JUCE `PRIVATE` but its public headers include JUCE (`plugin/CMakeLists.txt:125-129`), so every consumer re-adds `${JUCE_SOURCE_DIR}/modules`. Link `PUBLIC` and delete those lines from the seven test `CMakeLists.txt`.
- The `JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1` define (`:126`) bypasses JUCE's module configuration check. It works, but a generated `AppConfig.h` or `juce_add_module`-style target is the supported route.

## Tests

Coverage is strong for a project of this size: 144 doctest cases across ten
executables, recorded-voice regressions, a macOS heap-activity guard, host
lifecycle tests, pluginval in CI, and Python checks for docs and release
packaging. The move from `UNIT_TESTING` macros to friend `testing::*Access`
structs is a clear improvement.

Weak points:

- `PluginProcessorTest.cpp` is 2664 lines and 41 cases in one translation unit. Compile time and navigation both suffer; split by scenario (`StateMigrationTest`, `LayoutTest`, `TransitionTest`, ...), as `EngineTests` already does.
- `ProcessorAccess` (`test/support/ProcessorAccess.h:43-73`) derives from the processor and re-exposes engine internals as reference members. It is clever but means a private rename breaks every host test. Prefer asserting through `UiState` and the engine's public `telemetry()`; keep `EngineAccess` for the handful of true white-box checks.
- Test CMake files are inconsistent: four use `project()`, `enable_testing()`, and warning flags; four are one-liners with no warnings. A `didi_add_test(name sources... LINK target)` function in `test/CMakeLists.txt` removes ~100 lines and applies `-Wall -Wextra -Wpedantic` (and `-Werror` in CI) everywhere.
- No test covers the focus-channel heuristic, the FIR gate policy, or the standalone `Preferences`/`MenuModel` without the whole plugin linked.
- The performance benchmark is opt-in and manual (`PerformanceTests/CMakeLists.txt:6`), which is right, but there is no regression check that compares against the committed CSVs in `docs/performance-data/`.

## Build, CI and repository

- **CI runs only on `v*` tags and manual dispatch** (`.github/workflows/ci.yaml:3-7`). Nothing validates a push to `main` or a pull request. Add a `push`/`pull_request` job that configures, builds and runs `ctest` (without packaging). This is the single most valuable process change in this audit.
- Sanitizers are manual only (`sanitizers.yaml:4-5`). A weekly schedule plus the PR job above is cheap.
- `.clang-tidy` exists with a broad check set but nothing runs it; `.pre-commit-config.yaml` runs clang-format, black and prettier. Add clang-tidy to pre-commit (changed files only) or a CI job over `compile_commands.json`; expect a first run to be noisy because of the identifier-naming rules.
- macOS only in CI; `elseif(UNIX)` adds LV2 and `WIN32` adds AAX (`plugin/CMakeLists.txt:151-155`) with no evidence either compiles. Either add a Linux build job (cheap, catches portability drift) or drop the branches until they are supported.
- Seven `build*` directories live in the working tree. They are ignored, but `scripts/` and docs refer only to `build/`; a `docs/sanitizers.md` note on the naming would help a second contributor.
- `CMAKE_POLICY_VERSION_MINIMUM 3.5` (`CMakeLists.txt:3-5`) is a workaround for CMake 4 and CPM/JUCE 8.0.13. Pin or bump when JUCE ships a fix; otherwise it will be forgotten.
- `docs/` is extensive (3.5k lines, diagrams, Doxygen, a checker). The cost is that `README.md`, `docs/mainpage.md` and `docs/release-readiness.md` repeat the same release caveats. Keep one source and link to it.

## Suggested order

1. CI on push/PR with ctest, then clang-tidy in pre-commit. (half a day)
2. F1: `Options.h`, `ParameterIds.h`, `Statistics.h`; delete duplicates. (half a day, mechanical, tests unchanged)
3. F4 and F5: calibration publish-on-change; segment copies in `RingBuffer`; delete unused API. (one day, verify with `CallbackBenchmark` and the heap test)
4. F2: `PathState`, `heldEstimate`, tuning struct, file split. (one to two days; recorded-audio tests are the safety net)
5. F6: pure serializer and `SessionState`. (one day; `ReliabilityTests` fixtures already cover the formats)
6. F7 and F8: `Palette`, change-driven UI refresh, presenter split. (one to two days)
7. F3 plus tests for the extracted policies. (half a day)
8. Replace linear interpolation with Lagrange or Thiran, and add a sample-rate-aware range warning in the UI. (product decisions; one day each)

Items 1-3 carry almost no behavioural risk. Items 4-6 change structure but
not behaviour and are protected by the existing suites. Item 8 changes audio
and needs listening checks and updated recorded-audio tolerances.
