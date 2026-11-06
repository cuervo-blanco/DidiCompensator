# AGENTS.md

Entry point for coding agents. Contracts live in the headers named here; this
file indexes them. `DocumentationTests` checks this file: backticked paths
under `plugin/`, `test/`, `docs/`, `scripts/`, `cmake/`, `.github/`, `assets/`
and bare root file names exist; backticked C++ symbols occur in `plugin/` or
`test/` sources; the Test Suites list equals the registered suites and labels;
Markdown links and anchors resolve. Rules: `test/DocumentationTests/doc_checks.py`.

## What This Is

DidiCompensator: a JUCE 8 (C++23) audio effect that estimates inter-channel
delay (GCC-PHAT) for lav/boom dialogue and applies fractional compensation,
optional Phase Assist and one adaptive FIR pair.

- 2–8 input channels. Plugin layouts need matching input/output counts; the
  standalone may have fewer outputs than inputs.
- Phase Assist runs on non-reference paths; adaptive FIR works on **one**
  reference/target pair. Every channel has manual polarity and post gain.
- Formats: Standalone and VST3 everywhere; AU and AAX on Apple; AAX on Windows;
  LV2 on other Unix; VST2 only with `DIDICOMPENSATOR_VST2_SDK_PATH`
  (`plugin/CMakeLists.txt`).
- CI runs on GitHub's `macos-15` arm64 runners with Xcode 16.2; binaries target
  macOS 14.0+ (`CMAKE_OSX_DEPLOYMENT_TARGET`). Other platform
  branches in CMake are unvalidated. Releases are unsigned, unnotarized
  development prereleases without PACE licensing.

## Invariants

- **`libs/`**: never delete, re-fetch over, or symlink it. The guard in
  `cmake/cpm.cmake` stops configure on a version mismatch and never fetches
  through a `libs/` symlink into another checkout. A second worktree gets its
  own build dir and either a real `libs/` copy (`cp -c -R` on APFS) or
  `-DCPM_JUCE_SOURCE=… -DCPM_DOCTEST_SOURCE=…`. CPM itself is downloaded into
  `libs/cpm/` when missing.
- **Persistent identities** — never rename: product ID and legacy name
  (`plugin/include/DidiCompensator/ProductIdentity.h`); manufacturer/plugin
  codes `DIDI`/`DDCP`, LV2 URI, `DIDICOMPENSATOR_PRODUCT_NAME`
  (`plugin/CMakeLists.txt`); installer identifier
  `com.didisounds.didicompensate.installer` (`scripts/create_macos_installer.sh`,
  validated by `scripts/release/prepare_candidate.py`); namespace
  `didi_compensator`; target name `AudioPlugin`. A display-name change is not a
  reason to change any of them.
- **Parameter IDs** are never renamed or removed; add new ones
  (`plugin/include/DidiCompensator/ParameterIds.h`).
  `test/PluginProcessorTests/src/ParameterIdTest.cpp` spells them literally.
- **Option order is persistent**: tables, ranges and defaults live only in
  `plugin/include/DidiCompensator/processing/Options.h`; matching enums assert
  or comment their order.
- **State schema**: `currentStateVersion` in `plugin/src/JsonSerializer.cpp`;
  every migration and the clamp live in the serializer, never in the
  processor. Rules: `docs/persistence.md`.
- **Audio thread**: no locks, allocation, I/O or waiting in `processBlock`.
  Settings enter via atomics plus `ControlTransaction`
  (`plugin/include/DidiCompensator/core/ControlTransaction.h`); results leave
  via `AtomicSnapshot` (`plugin/include/DidiCompensator/core/AtomicSnapshot.h`).
  `sessionMutex` is never taken by audio. `getUiState()` locks — not for
  audio. `parameter_ids` channel helpers allocate. Prepare/release only with
  processing stopped. Full rules: `docs/processing-architecture.md`.
- **Version**: `project(DidiCompensator VERSION …)` in `CMakeLists.txt` is
  the only source; `scripts/project_version.sh` reads it and release CI
  requires the `v*` tag to match.

## Docs

- `README.md` — users: install, controls, build quickstart.
- `docs/processing-architecture.md` — ownership, threads, processing order, planner and capacity limits.
- `docs/persistence.md` — schema, migrations, save/restore, preferences, fixtures.
- `docs/standalone-architecture.md` — standalone shell ownership and teardown.
- `docs/lookahead.md`, `docs/tracking-response.md` — feature behaviour.
- `docs/ui-glossary.md` — on-screen terms.
- `docs/recorded-audio-tests.md` — recorded-voice regression procedure.
- `docs/host-validation.md` — lifecycle tests and DAW checklist.
- `docs/sanitizers.md` — instrumented builds.
- `docs/performance.md` — callback benchmark; data in `docs/performance-data/`.
- `docs/release-readiness.md` — release procedure.
- `docs/history/` — dated snapshots (audits, results, release log); not current.
- `docs/diagrams/` — runtime structure and build targets as D2 source plus SVG;
  the version in each file name is the release it describes. Each `.d2` starts
  with the exact `d2` command that reproduces its SVG; redraw when the
  structure changes.

## Layout

Headers in `plugin/include/DidiCompensator/`, implementations mirrored in
`plugin/src/`. Area — responsibility — key types — suites:

- PluginProcessor.h — host adapter: APVTS, session transactions, settings
  capture, telemetry publication — `AudioPluginAudioProcessor` —
  `PluginProcessorTest`, `ReliabilityTests`.
- PluginEditor.h — editor composition, 30 Hz timer —
  `AudioPluginAudioProcessorEditor` — `PluginProcessorTest`, `ReliabilityTests`.
- JsonSerializer.h — session bytes ↔ `SessionState`, legacy XML, migrations —
  `PersistenceTests`, `PluginProcessorTest`, `ReliabilityTests`.
- ParameterIds.h, ProductIdentity.h, AppearanceMode.h — persistent IDs,
  identity, system/dark/light enum — `PluginProcessorTest`, `PersistenceTests`.
- `core/` — buffers and cross-thread primitives: `RingBuffer`,
  `AnalysisBuffer`, `DelayHistory`, `AtomicSnapshot`, `ControlTransaction` —
  `RingBufferTest`, `EngineTests`, `ReliabilityTests`.
- `dsp/` — correlator, lag tracking, all-pass assist, adaptive FIR, normalized
  correlation: `CrossCorrelator`, `LagTrackingMemory`, `PhaseAssist`,
  `AdaptiveFirFilter`, `NormalizedCorrelation` — `CrossCorrelatorTests`,
  `ModuleBehaviorTests`, `EngineTests`, `RecordedAudioTests`.
  `dsp/correlator/` holds `CrossCorrelator`'s internal components, used by
  nothing else: `correlator::PathState`, `correlator::AnalysisHistory`,
  `correlator::GccPhatCorrelation`, the lag tracker
  (`correlator::stabilizeLagEstimate`) and waveform matching
  (`correlator::alignedCorrelation`). Tests reach private state through
  `test/support/DspAccess.h` and call the free functions directly.
- `processing/` — headless engine: `AlignmentEngine`, `Settings`, `UiState`,
  `DelayPlanner`, `OutputStage`, `LookaheadBuffer`, `TelemetryCollector`,
  options — `EngineTests`, `RecordedAudioTests`.
- `editor/` (+ `components/`) — `ParameterBindings`,
  `EditorTelemetryPresenter`, `ScopedTheme`, `EditorLookAndFeel`, `HoverHelp`,
  `PresetManager`, panels — `PluginProcessorTest`, `StandaloneTests`.
- `standalone/` — `Window`, `EditorHost`, `MenuModel`, `Preferences`,
  `Localization`, audio settings dialog — `StandaloneTests`.

Untested directly: `PresetManager`, `plugin/src/StandaloneApp.cpp`,
`plugin/src/standalone/Window.cpp`. `plugin/src/editor/EditorSupport.h` is
private to the editor.

- `test/` — one directory per suite; fixtures in
  `test/ReliabilityTests/fixtures/` and `test/TestFiles/`.
- `test/support/` — friend-struct access: `test/support/DspAccess.h`,
  `test/support/EngineAccess.h`, `test/support/ProcessorAccess.h`,
  `test/support/HostParameters.h` (`set` writes a plain value as the host
  does; `raw` reads what audio sees).
- `scripts/` — `scripts/create_macos_installer.sh`, `scripts/project_version.sh`,
  `scripts/fetch_pluginval.sh`, `scripts/build-sanitizer-runtime.sh`,
  `scripts/release/` (validation, candidate, readiness, performance tools).
- `cmake/` — `cmake/cpm.cmake`, `cmake/juce_cxx23_compat.h` (forced include),
  `cmake/SanitizerPreflight.cmake`, `cmake/toolchains/local-sanitizers.cmake`.
- `docs/UserGuide.html` is compiled into the product as `BinaryData`.

## Build Targets

- `DidiAlignment` — static, PIC: `core/`, `dsp/`, `processing/`; JUCE
  `audio_basics`/`dsp`; no AudioProcessor, editor or assets.
- `DidiPersistence` — static, PIC: `plugin/src/JsonSerializer.cpp`; links
  `DidiAlignment`; defines `DIDICOMPENSATOR_PRODUCT_NAME`.
- `DidiCompensatorGuideData` — binary data: header logos, `docs/UserGuide.html`.
- `AudioPlugin` — JUCE shared code: processor + editor, both libraries, JUCE
  recommended LTO flags.
- `AudioPlugin_<Format>` — wrappers (Standalone, VST3, AU, AAX, LV2, VST).
  `plugin/src/StandaloneApp.cpp` and `plugin/src/standalone/Window.cpp` go
  only into the standalone.
- `DidiStandaloneSupport` — object library shared by the standalone and
  `StandaloneTests`.
- `HeadlessTests` — builds every suite registered with
  `didicompensator_headless_test`.
- `CallbackBenchmark` — opt-in `-DDIDICOMPENSATOR_BUILD_BENCHMARK=ON`, Release
  only; `docs/performance.md`.

Every target that links a JUCE module (`DidiAlignment`, `AudioPlugin`, …)
compiles its own `juce_*.mm`; the repetition is not a duplicate to remove.

## Commands

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # Python >= 3.9 required
cmake --build build --parallel 8
ctest --test-dir build -L headless -E RecordedAudioTests --output-on-failure  # quick loop, seconds
ctest --test-dir build -R '^PersistenceTests$' --output-on-failure            # one suite
cmake --build build --target PersistenceTests && ctest --test-dir build -L persistence  # persistence only
build/test/PluginProcessorTests/PluginProcessorTest --test-case='production-style*'  # doctest filter
ctest --test-dir build --output-on-failure --timeout 400                      # everything
ctest --test-dir build -N                                                     # what is registered
./run_all_tests.sh                                                            # configure + build + everything
/opt/homebrew/opt/llvm/bin/clang-tidy -p build --quiet --checks='-*,readability-identifier-naming' --header-filter="^$PWD/(plugin|test)/" --extra-arg=-isysroot"$(xcrun --show-sdk-path)" $(git ls-files 'plugin/src/*.cpp')  # naming lint
```

- `RecordedAudioTests` takes about 165 s in Release; everything else is
  seconds. Last log: `build/Testing/Temporary/LastTest.log`.
- `StandaloneTests` needs a logged-in macOS desktop (Window Server).
  `PluginProcessorTest` and `ReliabilityTests` construct plugin editors; run
  them from a desktop session too.
- PR/main CI (`.github/workflows/headless.yaml`) builds `DidiAlignment` and
  `HeadlessTests`, then runs `ctest -L headless`. Tag/dispatch CI
  (`.github/workflows/ci.yaml`) runs every suite, pluginval, auval and
  packaging. `.github/workflows/sanitizers.yaml` is manual-only (no test
  checks its trigger) and builds and runs every C++ suite except
  `RecordedAudioTests` (too slow instrumented); it skips the Python/bash
  suites. `WorkflowPolicy` in `test/ReleaseReadinessTests/test_release.py`
  enforces the headless/release split and that the sanitizer job builds
  exactly the suites it runs.
- Sanitizers: separate build dir with `-DDIDICOMPENSATOR_SANITIZER=address|thread|undefined`;
  see `docs/sanitizers.md`.

## Test Suites

One line per suite: name (labels or `none`; `all` or `Apple`) — links; covers.
Names and labels must equal `ctest -N` (checked). Executables use the CTest name, not the directory
(`test/PluginProcessorTests/` builds `PluginProcessorTest`).

- `EngineTests` (`headless`; all) — `DidiAlignment`; layouts 2–8, planner, output stage, snapshots, lookahead, tracking response, option mapping
- `PersistenceTests` (`headless`, `persistence`; all) — `DidiPersistence`; serializer, migrations, JSON fixtures
- `RecordedAudioTests` (`headless`; all) — `DidiAlignment`; 20 s voice recording; slow
- `RingBufferTest` (`headless`; all) — `DidiAlignment`; ring buffer reads, wraps, crossfades
- `CrossCorrelatorTests` (`headless`; all) — `DidiAlignment`; lag estimation, reset characterization
- `ModuleBehaviorTests` (`headless`; all) — `DidiAlignment`; Phase Assist, adaptive FIR, normalized correlation
- `PluginProcessorTest` (none; all) — `AudioPlugin`; acoustic fixtures, parameter IDs and bindings, session integration, presenter, host lookahead/tracking
- `ReliabilityTests` (none; all) — `AudioPlugin` + heap monitor; heap guard, concurrency, host lifecycle, session fixtures
- `PerformanceSummaryTests` (none; all) — doctest only; benchmark summary classification
- `StandaloneTests` (none; all) — `DidiStandaloneSupport`; menus, preferences, localization, help translations, dialogs
- `DocumentationTests` (`headless`; all) — Python; these doc checks
- `ReleaseReadinessTests` (none; all) — Python; `scripts/release/` tools, workflow policy
- `ReleasePackagingTests` (none; Apple) — bash; `scripts/create_macos_installer.sh`

## Recipes

**Add a parameter or saved field**

1. ID in `plugin/include/DidiCompensator/ParameterIds.h`; range, options and
   default in `plugin/include/DidiCompensator/processing/Options.h`; layout in
   `AudioPluginAudioProcessor::createParameterLayout`.
2. Reach audio: add a cached `std::atomic<float>*` member set from
   `getRawParameterValue`, read it in `captureSettings()` into
   `processing::Settings`, and expose it in `test/support/ProcessorAccess.h`.
   Display-only values stay out of `Settings` and the engine.
3. Engine: no new playback allocation; decide how the value affects histories,
   ramps, readiness and FIR calibration.
4. Persistence: `JsonSerializer::SessionState::Parameters`,
   `visitParameters`/`setParameter`, `normalizeRestoredParameters`, and a JSON
   key written at a fixed position (the golden file is compared byte for
   byte); bump `currentStateVersion`, with a default for older states.
5. Tests: new golden file in `test/ReliabilityTests/fixtures/`; extend
   `test/PersistenceTests/src/SessionSerializerTest.cpp`,
   `test/PluginProcessorTests/src/ParameterIdTest.cpp` (ID and member pointer)
   and `test/ReliabilityTests/src/SessionFixtureTest.cpp`.
   `test/PluginProcessorTests/src/SessionIntegrationTest.cpp` fails until the
   serializer's parameter map covers the parameter.
6. UI: control in its component, bound through `ParameterBindings`;
   translated label, unit formatting and help (below). Test the effect on
   audio, not just the binding.

**Add a measurement**: collect it in `TelemetryCollector` (or the owning DSP
stage) → fixed-size field in `UiState` → format/smooth in
`EditorTelemetryPresenter` → draw in its component. Test a known signal and
silence. The UI never recomputes the algorithm.

**Add a test suite**

1. `test/<Name>/CMakeLists.txt` with `add_executable` and `add_test`; add the
   directory to `test/CMakeLists.txt`.
2. Links only `DidiAlignment`/`DidiPersistence`? Call
   `didicompensator_headless_test(<Name>)` in that same `CMakeLists.txt`,
   after `add_test`; the CTest name must equal the target name.
3. Link `doctest::doctest_with_main`. Do not define
   `DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` in another file of the
   `CrossCorrelatorTests`, `ModuleBehaviorTests` or `RingBufferTest`
   executables: one file in each already does, so a second gives two `main`s.
4. Add its line to Test Suites above.

**Change DSP numerics**: pin current output with a regression first; keep an
Off/transparency case; run `EngineTests`, `RecordedAudioTests`,
`PluginProcessorTest`, `ReliabilityTests` (heap guard) and a benchmark
(`docs/performance.md`). `plugin/include/DidiCompensator/dsp/NormalizedCorrelation.h`
documents why summation shape must not change.

**Add or reword hover help**: one entry in `editor::helpTexts()`
(`plugin/src/editor/HoverHelp.cpp`); catalogs in
`plugin/src/standalone/Localization.cpp` are keyed by the English text, so
add Spanish (PR) and French (CA) entries. `StandaloneTests` fails otherwise.

## Conventions

- `pre-commit run --files <changed>`: clang-format 17.0.6 (C/C++), black
  (Python), prettier 3.1.0 (Markdown/HTML).
- `.clang-format`: 4 spaces, 120 columns, `if(x)`, `! x`.
- Naming (`.clang-tidy`, not run in CI or pre-commit; command above): types
  and template parameters CamelCase, everything else camelBack, constants
  included (a `k` prefix appears only in the CrossCorrelator tests). Known
  deviations, left as findings: `chooseRingSize_pow2Blocks`, template
  parameter `size` in `plugin/src/PluginProcessor.cpp`, `EPS` in two tests.
  Do not rename to satisfy the linter. Trailing return types
  (`auto f() -> T`) are a convention no tool checks.
- Tests assert behaviour (audio, saved bytes, thread effects), not wiring.
- Private access: the production class declares
  `friend struct didi_compensator::testing::<Name>Access`; the struct lives in
  `test/support/`. Never use `#ifdef` test macros in production headers.

## Known Traps

Documented, not fixed:

- A local, ignored docs/html/ (old Doxygen output) and `build-*` sanitizer
  directories may exist; ignore them when searching. Keep local-only paths out
  of backticks: `DocumentationTests` checks backticked paths.
- prettier reformats Markdown tables on commit.
- PR CI runs only `headless` suites: processor, reliability and standalone
  failures surface on tag builds or locally.
- `PersistenceTests` reads `test/ReliabilityTests/fixtures/`;
  `RecordedAudioTests` and `PluginProcessorTest` share
  `test/TestFiles/voice-for-audio-recording-test-comparison.wav`.
- `AudioPlugin` uses LTO flags, `DidiAlignment` does not: link failures can
  differ between the two.
- Builds are not installed: no `COPY_PLUGIN_AFTER_BUILD`, so a DAW keeps
  loading the installed bundle until you copy it and rescan.
- `scripts/create_macos_installer.sh` packages whatever bundles already exist;
  rebuild first or the `.pkg` has the new version and old behaviour.
- The editor shows percentages; mix, strength and confidence are stored as
  0–1 fractions. Notify the host with `convertTo0to1()` on the parameter.
- No output limiter: post gain can exceed full scale. `outputClipped` (peak
  ≥ 0.999, `plugin/src/processing/TelemetryCollector.cpp`) is separate from
  the RMS meter.
- FIR never learns? Check the `GateState` built in
  `AlignmentEngine::processAudioBlock`: confidence ≥ max(0.25, floor + 0.05),
  |correlation| ≥ 0.35, coherence ≥ 0.30, delay transition ≤ 1.5 samples,
  lock not held.

## Task Queue

`todo.md`: numbered items linked to GitHub issues; a finished item starts with
`[DONE]` and may note where it landed.
