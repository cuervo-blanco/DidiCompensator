# Developer Handbook

[Docs home](mainpage.md) | [Start here](developer-concepts.md) | [Site tooling](documentation-site.md)

Source baseline: **0.7.0**, tag `v0.7.0`, commit `ba953e0`, September 21, 2026.
This edition includes lookahead, five tracking-response levels and JSON schema 11.

New to audio processing or this architecture? Read
[Start Here: Audio And Object Concepts](developer-concepts.md) first. It introduces
samples, blocks, timing, ownership and measurement units with small worked tables.

This is a guide to reading and changing DidiCompensator. It follows a signal,
a parameter change, a saved session, and a release through the project. It
describes the implementation at this baseline, not a proposed architecture.
When the implementation changes, update the affected explanation alongside it.

Paths below are relative to the repository root. In the generated HTML,
source references such as @ref AlignmentEngine.cpp open the corresponding code
page. The **Files** sidebar provides source browsing. Commands assume a shell
in the repository root unless noted otherwise.

[TOC]

### Reading The Illustrations

Diagrams are deliberately small maps, not every field and method in a class.
Their titles and edge labels say whether an arrow means ownership, dependency,
audio flow or a copied value. Do not infer inheritance from an arrow.

| Visual convention           | Meaning                                                 | How to use it                                       |
| --------------------------- | ------------------------------------------------------- | --------------------------------------------------- |
| Labeled solid arrow         | The relationship named on that edge                     | Read the verb: owns, links, or processes            |
| Dashed arrow                | Borrowed relationship, control signal or value transfer | Check the label; it is not ownership                |
| Box inside a named boundary | Execution context or subsystem                          | It is not automatically a separate thread           |
| Number / array size         | Actual cardinality or prepared capacity                 | Capacity is not necessarily an active host channel  |
| Table below a diagram       | Precise responsibilities, units or exceptions           | Read this before changing code based on the picture |

The SVG diagrams are generated locally with Graphviz. They remain readable
offline, can be opened as images for a closer view, and have textual equivalents
in the surrounding tables. The handbook is a reading route; Files and Classes
remain the detailed source reference.

## 1. The Mental Model

DidiCompensator compares related microphone signals and delays earlier arrivals
to meet later ones. It does not move recorded sound backwards in time, identify
speakers, remove room reverberation, or make different microphones identical.

There are three distinct parts to the product:

| Part                | Job                                                                   | Principal entry point                                      |
| ------------------- | --------------------------------------------------------------------- | ---------------------------------------------------------- |
| Processing library  | Estimate delays, apply correction, measure the result                 | `processing::AlignmentEngine`                              |
| JUCE plugin adapter | Accept host audio, parameters and session state; publish measurements | `AudioPluginAudioProcessor`                                |
| User interfaces     | Present controls and measurements; host the standalone audio device   | `AudioPluginAudioProcessorEditor` and `standalone::Window` |

The plugin formats and standalone use the same processor and engine. A different
window does not imply different DSP. The standalone supplies its own device
manager; a DAW supplies the plugin's audio buffers and transport environment.

@dotfile product-boundaries.dot "Two hosting environments, one processing boundary"

The most important distinction in the code is **requested state versus live
processing state**. A knob requests a value. At an audio callback boundary,
the processor captures settings and the engine applies them. The UI reads a
published measurement frame; it does not inspect or modify the engine's live
filters. This separation is what allows processing to continue while a preset
is loaded or an editor is closed.

### What Is Supported Here

- The processor accepts 2 through 8 input channels. Hosted plugin layouts
  require matching input/output counts; the standalone also permits fewer
  outputs than inputs for monitoring.
- Each enabled non-reference path has delay analysis and optional Phase Assist.
  Adaptive FIR currently operates on **one reference/target pair**, not every
  channel independently.
- Every channel has manual polarity and post gain, including the reference.
- The current release workflow builds **Apple Silicon, macOS 14.0 or newer**.
  It does not publish Intel, legacy macOS, Windows or Linux builds.
- Licensing is not active. The release is an unprotected development prerelease,
  not a PACE-protected or notarized production product.

The CMake files still contain other platform/format branches. Those branches
are not evidence that the current source has been validated on those systems.

## 2. Finding Your Way Around

```text
CMakeLists.txt                 language, dependencies, sanitizers, docs
plugin/CMakeLists.txt          libraries, assets, plugin formats, standalone
plugin/include/DidiCompensator/
  PluginProcessor.h           host adapter and session boundary
  PluginEditor.h              editor composition and event coordination
  JsonSerializer.h            pure saved-state format: SessionState to/from bytes, all migrations
  ProductIdentity.h           persistent identity, including legacy name
  ParameterIds.h              host parameter IDs, also used as session keys
  core/                       buffers and cross-thread primitives
  dsp/                        correlator, all-pass assist, adaptive FIR
  processing/                 engine, settings, options, delay policy, output, telemetry
  editor/                     bindings, presentation, theme, presets, help
    components/               Header, AnalysisPanel, OverviewPanel,
                              ChannelTable, ChannelRow
  standalone/                 app shell, menus, device settings, preferences
plugin/src/                   implementations; mirrors most include paths
test/                         component, processor, lifecycle, release tests
cmake/                        dependency/bootstrap and instrumented-build support
scripts/                      packaging, validation, release evidence
.github/workflows/            headless validation, release CI, manual sanitizers
assets/logo/                  source PNG assets
docs/                         this handbook, focused notes, user guide, evidence
libs/                         fetched dependencies; not project implementation
build/                        generated files and compiled outputs
dist/                         local packaged outputs; not the source of truth
```

Headers describe the boundary an object exposes; implementations describe its
policy. Some small policy classes, including `DelayPlanner`, `OutputStage`,
`Settings`, `AtomicSnapshot` and `ControlTransaction`, are implemented in headers.
Do not assume a missing `.cpp` means a module is unfinished.

`plugin/src/editor/EditorSupport.h` is an internal editor helper, not another
public module. `EditorTheme` supplies colors and widget styling; `EditorDrawing`
supplies drawing routines. There are no longer separate
`PluginEditorLayout.cpp` / `PluginEditorTelemetry.cpp` implementation fragments.
The editor composes objects with their own responsibilities instead.

### Names That Must Not Be Renamed Casually

The display name is DidiCompensator. Several older identities deliberately
remain unchanged so sessions and installations keep recognizing the product.

| Identity                    | Current value or role                                              |
| --------------------------- | ------------------------------------------------------------------ |
| Main namespace              | `didi_compensator`                                                 |
| Plugin CMake target         | `AudioPlugin`; a build-target name, not the displayed product name |
| JSON product ID             | `com.didisounds.didicompensate`                                    |
| Accepted old display name   | `DidiCompensate`                                                   |
| Manufacturer / plugin codes | `DIDI` / `DDCP`                                                    |
| LV2 URI                     | `urn:didisounds:didi-compensate`                                   |
| Installer identifier        | `com.didisounds.didicompensate.installer`                          |

`ProductIdentity.h` governs JSON compatibility. The format identifiers in
`plugin/CMakeLists.txt` govern host recognition. Changing a title is not a reason
to change either. Parameter IDs are also persistent contracts with DAW sessions
and automation. A global search-and-replace is unsafe across these boundaries.

## 3. What Happens When You Build

### Configure, Compile, Link, Package

These are separate operations:

1. **Configure:** CMake reads project rules, finds the compiler and dependencies,
   creates targets, and generates the build system.
2. **Compile:** the compiler turns each translation unit into object code.
   On macOS, `.mm` files also permit Objective-C++ platform integration.
3. **Link:** libraries and object code become test executables, the application,
   and plugin bundles. A compiler success does not guarantee a linker success.
4. **Package:** a separate script copies completed bundles into an installer.
   Packaging neither compiles the source nor installs the package.

The root `CMakeLists.txt` is the version source of truth. It requires CMake 3.22+
and C++23, disables compiler language extensions, and exports a compile database
for supporting tools. The small forced include `cmake/juce_cxx23_compat.h` supplies
`<type_traits>` for JUCE headers that rely on it under Apple Clang C++23. It is
not an alternative standard library or a change to DSP behavior.

CPM bootstraps dependency handling through `cmake/cpm.cmake`, then fetches
**JUCE 8.0.13** and **doctest 2.4.11** into `libs/`. On a fresh checkout this needs
network access. JUCE configures and builds `juceaide`, a helper used to generate
resources and other build artifacts. Seeing a small build during configuration
is therefore expected.

A configure never deletes or overwrites a dependency directory. From a fresh
build directory, CPM's fetch first clears `libs/<package>` and then clones into it,
so `didicompensator_guard_dependency_dir` in `cmake/cpm.cmake` decides first:

- `-DCPM_JUCE_SOURCE` / `-DCPM_DOCTEST_SOURCE` set: that directory is used as is.
- `libs/juce` or `libs/doctest` already has a `CMakeLists.txt`: its version (JUCE's
  `project(JUCE VERSION …)`, doctest's `scripts/version.txt`) must match the pin in
  the root `CMakeLists.txt`. It is then used as is and nothing is fetched. On a
  mismatch or an unreadable version the configure stops; CMake never deletes or
  fetches over it. Update or replace that directory yourself, or pass
  `CPM_<PACKAGE>_SOURCE`, which is used without a version check.
- The directory is missing or empty: it is fetched, but only when its real path
  is inside this checkout. A `libs/` symlink to another checkout stops the
  configure with an error instead of clearing that checkout's dependencies.
- Any other content (a non-empty directory without `CMakeLists.txt`) stops the
  configure; repair or remove it yourself.

### Target Graph

An arrow means **depends on**, not “runs next.” A build target is a recipe;
an object created at runtime is a different thing.

@dotfile build-targets.dot "Build dependencies: wrappers reuse the shared processor and engine"

| Target / test family               | Kind                       | Reuses                                   | Does not create                           |
| ---------------------------------- | -------------------------- | ---------------------------------------- | ----------------------------------------- |
| `DidiAlignment`                    | Static library             | JUCE audio/core/DSP                      | A window, host processor or audio device  |
| `DidiPersistence`                  | Static library             | Engine (and its compiled JUCE core)      | An `AudioProcessor`, editor or wrapper    |
| `AudioPlugin`                      | Shared-code static library | Engine, persistence, editor, assets      | A separate DSP implementation per format  |
| `AudioPlugin_AU`, `_VST3`, `_AAX`  | Format bundles             | Shared processor code                    | Standalone native menus                   |
| `AudioPlugin_Standalone`           | App bundle                 | Shared processor and shell support       | A DAW track or host routing configuration |
| `DidiStandaloneSupport`            | Object library             | Shell support implementations            | The top-level application / window itself |
| Engine / correlator / module tests | Executables                | Headless engine library                  | A plugin editor                           |
| Persistence tests                  | Executable                 | Persistence library and session fixtures | A processor or plugin wrapper             |
| Processor / reliability tests      | Executables                | Shared processor code                    | A real DAW                                |
| Standalone tests                   | Executable                 | Shell support and processor              | Proof of physical device compatibility    |

`DidiAlignment` is a static, position-independent processing library. It has no
editor, `AudioProcessor`, presets, binary assets or licensing dependency. It
**still uses JUCE** buffers, FFTs and core facilities. It is the reusable engine
boundary, not yet a separately packaged, JUCE-free SDK.

`DidiPersistence` holds `JsonSerializer`: the session JSON format, legacy XML
decoding and every migration. It needs only `juce_core`, which it takes from
`DidiAlignment`, so persistence builds and tests without `AudioProcessor`, the
editor or the plugin wrapper. It decodes `AudioProcessor::copyXmlToBinary`'s
container itself, the same way JUCE's `getXmlFromBinary` does, and
`PluginProcessorTest` checks both against each other. The saved `"pluginName"`
comes from `DIDICOMPENSATOR_PRODUCT_NAME` in `plugin/CMakeLists.txt`, the same
value that sets the plugin's `PRODUCT_NAME`.

`AudioPlugin` is JUCE's shared-code target. It contains the host processor and
editor, and links the engine, persistence library and embedded assets. JUCE generates
the format wrappers around it. For example, a VST3 entry point creates the same
processor that the standalone uses, but the surrounding host protocol differs.

`DidiStandaloneSupport` is an object library shared by the standalone and shell
tests. Its compiled objects cover menus, preferences, translations, theme,
editor hosting and audio settings. `StandaloneApp.cpp` and `standalone/Window.cpp`
belong only to the standalone target. A plugin does not install the application's
native menus or open its own audio-device manager.

JUCE module targets contribute source files to consuming targets. You may see
`juce_core.mm` or `juce_dsp.mm` compiled under more than one target. Do not remove
these lines merely because their filenames repeat. The generated target graph
and link commands determine which objects each executable needs.

The shared plugin target uses JUCE's recommended Release link-time optimization
flags. The engine target does not explicitly enable LTO. This distinction matters
when diagnosing toolchain/link failures; it is not a separate audio path.

### Assets And Generated Code

`DidiCompensatorGuideData` embeds the light and dark header PNGs plus
`docs/UserGuide.html` as generated `BinaryData` C++ arrays. The rounded icon PNG
is passed to JUCE's plugin setup to generate platform icons/resources. Generated
files live in the build tree, including `JuceLibraryCode`, resource files,
bundle metadata and the VST3 manifest helper. Change their source inputs, not
the generated files.

`docs/UserGuide.html` is the **user-facing bundled help**. This developer handbook
is not bundled into the product. Doxygen generates a separate developer website.

### Normal Local Commands

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure --timeout 240
```

Python 3.9+ is required because release-tool tests are registered during
configuration. GUI tests on macOS need a logged-in graphical session; a sandbox
without Window Server access is not equivalent to that environment.

To reuse already fetched dependencies without requesting them again, configure
as usual; an existing `libs/juce` and `libs/doctest` are used without fetching.
To use another copy, name it explicitly:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCPM_JUCE_SOURCE=/path/to/juce \
  -DCPM_DOCTEST_SOURCE=/path/to/doctest
```

Use a **new build directory** for a clean comparison or different compiler,
architecture or sanitizer. Reusing an incompatible CMake cache can produce
misleading results. `cmake --build` uses an existing configuration; it is not a
replacement for choosing the correct configuration first.

In a second worktree, give it its own build directory; never reuse another
checkout's CMake cache. For its dependencies, either make `libs/` a real
directory (on APFS, `cp -c -R <main>/libs <worktree>/libs` makes a cheap clone),
or pass `CPM_JUCE_SOURCE` and `CPM_DOCTEST_SOURCE`. Never symlink `libs/` to
another checkout: before the guard above, a fresh configure through such a
symlink emptied the main checkout's `libs/juce`.

### Outputs And Platform Scope

On the current macOS Release build, look under:

```text
build/plugin/AudioPlugin_artefacts/Release/
  Standalone/DidiCompensator.app
  VST3/DidiCompensator.vst3
  AU/DidiCompensator.component
  AAX/DidiCompensator.aaxplugin
  libDidiCompensator_SharedCode.a
```

VST2 appears only if a usable external SDK is configured through
`DIDICOMPENSATOR_VST2_SDK_PATH`. An absent optional SDK is not a failed default
build. A bad explicitly supplied SDK path is a configuration problem; optional
does not mean any invalid input is silently accepted. LV2 is added on non-Apple
Unix builds, not the current macOS release.

The compiled standalone and a DAW's installed plugin are different files.
Rebuilding one build directory does not prove a DAW loaded that directory's
bundle. The current plugin definition does not request automatic copy-after-build.
Installation, rescan and host restart are separate steps when needed.

## 4. Startup, Ownership And Lifetime

### Inside A DAW

JUCE's wrapper creates `AudioPluginAudioProcessor` through `createPluginFilter()`.
The processor constructs its parameter tree, engine and publication objects.
The host negotiates buses, restores state, and calls `prepareToPlay()` before
audio processing. The exact host ordering can vary, so state restoration must
not depend on an editor existing or on audio having started.

The processor supports matching channel **counts** from 2 to 8. It is not a
separate stereo plugin plus a separate quad plugin. The wrapper and host still
have to negotiate a layout both accept. A UI cannot create physical inputs or
force a DAW track into a different bus layout.

Processing uses floating-point sample buffers. This is an audio effect with no
MIDI input/output requirement; receiving a MIDI buffer in the JUCE callback
does not mean the product implements MIDI features. The host's one placeholder
program is also separate from the editor's JSON preset interface.

The host may create, close and recreate the editor while processing continues.
The processor owns session state; the editor borrows the processor. Closing the
editor does not destroy the delay estimate, learned coefficients or parameters.

@dotfile engine-ownership.dot "Runtime ownership: shared estimator, per-path assist, one FIR pair"

| Object or value                                 | Owner                        | Cardinality                             | Lifetime / mutation boundary                                               |
| ----------------------------------------------- | ---------------------------- | --------------------------------------- | -------------------------------------------------------------------------- |
| `AlignmentEngine`                               | Processor                    | 1 per instance                          | Prepare/release with processing stopped; process on audio owner            |
| `CrossCorrelator`                               | Engine                       | 1, with per-channel histories           | Audio owner changes estimates and accepted lags                            |
| `LagTrackingMemory`                             | Correlator's prepared vector | 1 per configured channel                | Pending evidence, not serialized audio history                             |
| `PhaseAssist`                                   | Engine array                 | 8 reserved slots                        | Only eligible measured paths run; reference is not corrected by this stage |
| `AdaptiveFirFilter`                             | Engine                       | 1 selected pair                         | Learned/applied coefficients; compatible calibration can be saved          |
| `LookaheadBuffer`, `RingBuffer`, `DelayHistory` | Engine                       | Shared objects with per-channel storage | Audio history, current targets and applied delays                          |
| Host audio buffer                               | Host / holder                | Borrowed per callback                   | Do not keep its pointers after return                                      |
| `Settings` / `UiState`                          | Copied across boundaries     | Fixed-size values                       | They do not transfer ownership of live filters                             |

### Inside The Standalone

| Owner                     | Owns                                           | Borrows / depends on          | Must outlive                         |
| ------------------------- | ---------------------------------------------- | ----------------------------- | ------------------------------------ |
| `standalone::Application` | Properties and `Window`                        | JUCE application/message loop | The window's use of preferences      |
| `Window`                  | Holder, editor host, dialog, theme, menu model | Application preferences       | Dialog/editor callbacks              |
| `StandalonePluginHolder`  | Processor and device manager                   | Device callback environment   | Editor and audio settings dialog     |
| `EditorHost`              | Processor editor                               | Processor                     | Its editor/component listeners       |
| Audio settings dialog     | Settings controls                              | Device manager and mute state | Nothing that owns the device manager |

`StandaloneApp.cpp` loads preferences, installs translations, creates the window
and installs the native macOS menu. `Window` creates JUCE's
`StandalonePluginHolder`, which connects device callbacks to the processor.
Preferred layouts are offered from 8 channels down to 2. Device capabilities and
the active channels selected in settings constrain what can actually run.

The standalone permits more analysis inputs than monitor outputs. That does not
implement a monitor mixdown: extra input channels can participate in analysis
without each having a physical output. Check actual device routing rather than
assuming an eight-input setup produces eight hardware outputs.

Input can also be muted by the holder's feedback-protection setting. Silence in
standalone therefore requires checking device/channel selection, permissions
and feedback mute before investigating the DSP. MIDI controls are intentionally
disabled; this is an audio effect, not a MIDI instrument.

### Teardown Order Is Part Of Correctness

The application detaches its native menu before destroying the window. The
window closes the audio dialog synchronously, stops playback, detaches its
resize constrainer, destroys the editor host, then destroys the audio holder.
Settings and theme objects outlive their users.

`EditorHost` removes its component/value listeners and informs the processor
with `editorBeingDeleted()` before releasing the editor. File chooser and popup
callbacks use safe component pointers so a late callback cannot use a destroyed
window. The dialog must not survive its borrowed device manager.

A declaration's order can also encode lifetime. In the editor, parameter
attachments are destroyed before the controls they attach to. The look-and-feel
pointer is detached before its owned object disappears. When moving members
during a refactor, check destruction order, not just whether the code compiles.

Source: @ref StandaloneApp.cpp, @ref Window.cpp, @ref EditorHost.cpp.

## 5. One Audio Callback, End To End

The host-facing callback is deliberately short:

```text
PluginProcessor::processBlock
  captureSettings()        retain the previous snapshot if a restore overlaps
  engine.process(...)     only this thread touches live engine state
  publishRuntime()         publish value snapshots, not engine references
```

`prepareToPlay()` delegates capacity preparation to the engine and publishes
initial telemetry. `releaseResources()` releases processing state and publishes
the stopped state. Preparation/release/destruction require processing to have
stopped; the engine is not a concurrently reconfigurable device manager.

### Preparation Versus Reconfiguration

Preparation reserves the supported analysis capacity (up to 4096), FFT plans,
delay storage, dry scratch buffers, Phase Assist histories/search scratch and
FIR storage (up to 192 taps), plus common lookahead history up to 500 ms.
Delay storage is sized for the channel count and
prepared callback capacity and rounded to a power of two.

Changing the analysis window during playback selects a logical size within this
prepared capacity. It refills analysis history but preserves the current applied
delay while the new estimate settles. It does not call the allocating preparation
path from every callback. Similar distinctions apply to selecting FIR taps and
clearing histories inside already reserved storage.

The host's advertised maximum block size is treated as a prepared processing
capacity, not trusted as an absolute promise. An oversized callback is split
into borrowed views no larger than that capacity. A zero-sample callback does
not advance audio-time ramps or histories. Host buffer pointers never escape
the processing call.

### Processing Order

@dotfile audio-flow.dot "One slice: live analysis and delayed audio take different paths"

| Step | Audio point                        | Data produced / consumed            | Why order matters                                            |
| ---: | ---------------------------------- | ----------------------------------- | ------------------------------------------------------------ |
|    1 | Live input                         | Input RMS/peak and analysis history | Output gain/polarity cannot bias arrival analysis            |
|    2 | Live analysis                      | Accepted lags; planner targets      | These are decisions, not processed audio                     |
|    3 | Common lookahead                   | Buffered audio for all outputs      | Analysis can see newer audio than is being heard             |
|    4 | Compensation-dry capture           | Copy of that buffered audio         | Bypass must not mix undelayed dry with lookahead-delayed wet |
|    5 | Fractional delay reads             | Per-channel correction              | Applied delay may still be transitioning toward target       |
|    6 | Phase Assist then FIR              | Optional post-delay correction      | FIR learns the signal after the earlier stage                |
|    7 | Compensation blend, gain, polarity | Final output                        | Manual controls survive compensation bypass                  |
|    8 | Output telemetry                   | RMS/peak and post correlation       | Overall reading includes manual controls                     |

Analysis uses **raw inputs**, before post gain or manual polarity. This prevents
the output controls from changing the signal being used to estimate arrivals.
FIR sees the delay-aligned and phase-assisted signal. Overall post correlation
sees the final output, including the manual polarity and gain controls.

Lookahead does not keep a timestamped queue of decisions: the latest accepted
timing is used on buffered audio. Increasing preview to 500 ms can therefore
hurt rapidly moving-mic material. See [Lookahead](lookahead.md).

For each bounded audio slice, the engine applies settings, handles pending reset
and calibration requests, updates analysis, builds delay targets, moves the
delay reads, runs optional filters, blends correction and applies output gain.
It then accumulates elapsed samples and finishes its telemetry frame. When a
host callback is split, level/correlation measurements describe the most recent
slice, not a statistical aggregate over the entire oversized callback.

Source: @ref PluginProcessor.cpp and @ref AlignmentEngine.cpp.

## 6. Delay Analysis And Compensation

### Histories With Different Jobs

| Storage             | Retains                                             | Reader needs it for                         | Saved in a preset?              |
| ------------------- | --------------------------------------------------- | ------------------------------------------- | ------------------------------- |
| `AnalysisBuffer`    | Recent live samples                                 | Comparison / FFT evidence                   | No                              |
| `LookaheadBuffer`   | Live audio waiting for common preview delay         | Equal preview delay on all outputs          | No; selected amount only        |
| `RingBuffer`        | Audio after common lookahead                        | Per-path fractional compensation reads      | No                              |
| `LagTrackingMemory` | Proposed lag, duration, trend, small-change history | Deciding whether to replace accepted timing | No; selected response mode only |

`AnalysisBuffer` retains the latest analysis window for each input. Samples are
appended in their actual callback lengths, not padded to an assumed block size.
Once the window is full, the correlator can copy a chronological view for FFT
analysis. Window size controls how much recent material is considered.

`RingBuffer` retains actual audio for delayed playback. It uses a power-of-two
capacity and an absolute write position; wrapping uses a mask. Reads outside
valid history yield silence. This is different storage with a different purpose:
refilling an analysis window must not require throwing away audible delay history.

### GCC-PHAT In Practical Terms

| Term              | Plain meaning                                           | Role here                                                   |
| ----------------- | ------------------------------------------------------- | ----------------------------------------------------------- |
| Time domain       | Amplitude in chronological sample order                 | The audio that arrives and leaves                           |
| FFT / spectrum    | Represent that history by frequency components          | Compare how the two signals relate at different frequencies |
| Cross spectrum    | Frequency-by-frequency relationship of the two signals  | Encodes their relative timing/phase                         |
| PHAT weighting    | Reduce the dominance of large spectral magnitudes       | Keep a loud frequency from being the only timing cue        |
| Inverse transform | Convert the weighted comparison into scores across lags | Produces candidate timing peaks, not corrected output audio |
| Peak selection    | Choose among those candidate lags                       | Needs range, confidence, waveform and memory policies       |

For a toy repeating pattern `+1, -1, +1, -1`, moving by two samples looks the
same as not moving at all. Speech is not this toy pattern, but voiced syllables
can also offer several similar peaks. A convincing correlation peak is therefore
evidence to evaluate, not a command to move the delay immediately.

`CrossCorrelator` estimates each enabled measured path against an effective
reference. Conceptually, its analysis does the following:

1. Apply window weights and transform recent reference/target samples.
2. Form the cross spectrum and normalize its magnitude (PHAT).
3. Weight frequency bins using smoothed coherence information.
4. Inverse-transform to obtain a score for candidate lags.
5. Compare peaks within the allowed lag range and refine the selected peak
   to a fractional-sample position.
6. Decide whether to accept, confirm, hold or reject the new estimate.

PHAT reduces the influence of overall level and spectral magnitude. Coherence
weighting reduces trust in frequency regions that do not behave consistently
between the signals. The reverb-robust weighting is always part of the current
estimator; there is no separate user-facing robust-mode switch.

This does not mean level is irrelevant. Low signal-to-noise ratio and the RMS
threshold still affect whether analysis is permitted. Equalizing both inputs'
RMS would not recover information buried in noise or distinguish which speaker
produced a shared component. There is no separate analysis-normalize option.

The reference FFT can be shared by paths looking at the same history. Pair work
is distributed across callbacks; level safety gates still update for every
path. Stereo retains a nominal 128/48000-second analysis cadence. With eight
active paths a nominal sweep takes 224/48000 seconds, rounded to callback
boundaries. This scheduling reduces bursts, not the need for CPU headroom.

### Confidence, Coherence And Polarity Are Different

**Confidence** expresses how convincing the selected lag peak is relative to
competing peaks. It is not a statistical probability that the actor is correctly
aligned. The confidence floor controls acceptance of new estimates; it does not
scale the amount of delay or directly set the post-correlation value.

**Coherence** reflects frequency-domain consistency over recent analyses. It
helps weighting and FIR safety gates. **Correlation** is a time-domain similarity
readout. A convincing lag can coexist with modest output correlation if the
microphones capture substantially different material.

The polarity warning uses aligned signed correlation. It is advisory. Only the
user's polarity toggle inverts output; the detector does not automatically fix it.

### Why Estimates Do Not Immediately Follow Every Peak

The tracker confirms large lag jumps over repeated observations, favors a
competitive local solution, and holds an accepted estimate during short unsafe
sections. Small changes can be accepted more quickly. A pending estimate and
an applied delay are separate state.

Compared with 0.6.2, a quiet
passage withdraws lock/confidence indicators without resetting delay to zero.
Reacquisition relaxes the old local-search bias, while retaining timing until
new evidence is accepted. Proposed revisions must not worsen a strong fit to
the overlapping waveforms. See [recorded-audio tests](recorded-audio-tests.md)
for the failure reproduction and sample-level checks.

The 0.7.0 tracking update adds [five response levels](tracking-response.md).
`LagTrackingMemory` owns pending evidence and local median filtering for each
path; `CrossCorrelator` still owns accepted timing and waveform validation.
The large-jump confirmation is 4/16/80/250/500 ms depending on the level, with
shorter waits for smaller jumps. Fast retains the previous nominal speed.

@dotfile tracking-decisions.dot "Established-track decisions: hold, confirm, or accept"

| Situation                                              | Accepted timing                        | Pending proposal                | Important exception                                                      |
| ------------------------------------------------------ | -------------------------------------- | ------------------------------- | ------------------------------------------------------------------------ |
| No accepted track yet                                  | Initial acquisition has separate rules | No old timing to protect        | The diagram starts after a trustworthy lag exists                        |
| Low level or unsupported observation                   | Retained                               | Cleared                         | A held estimate is not new evidence                                      |
| Weak peak contrast but near-exact current waveform fit | Retained until confirmation            | May continue                    | Fresh waveform support must be nearly exact and old timing clearly worse |
| Return to established lag                              | Retained                               | Cleared                         | Disconnected confirmations cannot add up later                           |
| Supported stable cluster / consistent trajectory       | Retained while waiting                 | Accumulates audio-time evidence | At least two observations, even in Ultra Fast                            |
| New lag accepted                                       | Replaced                               | Cleared                         | Audible delay transitions still occur downstream                         |

Changing confidence or threshold invalidates confidence and pending evidence,
not the established delay, so the new gate is considered during playback
without an artificial trip to zero. The engine does not require a transport stop/start.
This does not imply that every change must produce a different lag: the same
delay may still be the best estimate under both settings.

### Lag Sign And Target Delay

Positive lag means a path arrived **later** than the reference. Negative means
earlier. The reference defines a zero for estimation, not an output that is
guaranteed to remain undelayed.

The planner calculates, over enabled paths:

```text
latestArrival = max(0, trackedLag[each enabled path])
targetDelay[i] = clamp(latestArrival - trackedLag[i], 0, maximumDelay)
```

If the selected reference is disabled, the engine uses the first enabled path
as the effective reference, even with no editor open. Disabled paths are excluded
from the plan. With every path disabled, correction is dry; manual output controls
still work.

At 48 kHz, consider a three-channel estimate:

| Channel   | Relative arrival |       Planned delay | Arrival after delay |
| --------- | ---------------: | ------------------: | ------------------: |
| Reference |        0 samples | 480 samples / 10 ms |         480 samples |
| Late mic  |     +480 samples |           0 samples |         480 samples |
| Early mic |      -96 samples | 576 samples / 12 ms |         480 samples |

That is why applied compensation can appear on the reference. No path is
advanced into the future. `DelayPlanner` computes targets only; the engine owns
the history and the currently applied delays.

The search and delay limits depend on the selected window. At 48 kHz:

| Window | History duration | Maximum delay (`window / 2`) |
| -----: | ---------------: | ---------------------------: |
|    512 |         10.67 ms |        256 samples / 5.33 ms |
|   1024 |         21.33 ms |       512 samples / 10.67 ms |
|   2048 |         42.67 ms |      1024 samples / 21.33 ms |
|   4096 |         85.33 ms |      2048 samples / 42.67 ms |

These durations change with sample rate. A larger window is not automatically
an equal amount of output latency. Also, individually detectable positive and
negative lags can have a total spread exceeding the maximum delay. Clamping can
then prevent complete alignment across all paths.

The processor reports a conservative nonzero render tail so hosts can drain
delayed audio/filter history. It does not report these unequal, changing acoustic
delays as one uniform host-compensatable latency. **Common lookahead is reported**
as host latency. Device buffering and other DAW latency are outside the engine's
Added delay measurement.

### Fractional Delay And Moving Delay

A fractional read linearly interpolates neighboring samples. For a position
`k + f`, the value is `(1-f) * sample[k] + f * sample[k+1]`. This is real
fractional-sample compensation, not rounding to a whole sample. It is also not
an ideal band-limited interpolator; its high-frequency response depends on `f`.

When the target changes, the engine limits delay movement and crossfades between
old and new fixed delay reads. The current bound is 0.33 samples of delay change
per processed sample. This reduces abrupt switching and avoids simply sweeping
one tap at unrestricted speed. It cannot guarantee that a large correction
change is inaudible; two different delayed waveforms can interfere during a fade.

Source: @ref CrossCorrelator.cpp, @ref AnalysisBuffer.cpp, @ref RingBuffer.cpp,
@ref DelayPlanner.h.

## 7. Phase Assist And Adaptive FIR

Both stages run **after delay alignment** and are optional. Neither is a
replacement for a valid shared acoustic source.

### Phase Assist Is The All-Pass Controller

Phase Assist searches a small set of all-pass configurations and applies a
candidate only when its correlation score exceeds the unfiltered score by the
minimum improvement. It is not a third alternative to all-pass filtering.

| Mode    | Structure                        | Search centers     |
| ------- | -------------------------------- | ------------------ |
| Off     | No assist correction             | None               |
| Broad   | One first-order all-pass section | 1500 Hz            |
| Cascade | Two first-order sections         | 700 Hz and 2600 Hz |

There is one Phase Assist state per path. Broad tests six small phase-lag
candidates; Cascade tests a 5-by-5 grid. Searches are spread over about 10.7 ms
of audio time instead of evaluating a complete cascade grid in every callback.
All candidates in a search see the **same captured history**, even if the search
spans callbacks. An unsafe gate cancels unfinished/cached searches.

An all-pass changes phase versus frequency while preserving its steady-state
magnitude response. The controller smooths correction changes and relaxes toward
neutral when it cannot justify an improvement. It cannot independently choose
an arbitrary phase at every frequency or reverse all room reflections. Silence
or already aligned audio need not produce an audible effect.

### What FIR Learns

The adaptive filter learns coefficients that make its selected measured signal
more like the reference after the earlier stages. A causal FIR combines the
present and past measured samples:

```text
filtered[n] = sum(coefficient[k] * measured[n-k])
```

The neutral filter is `[1, 0, 0, ...]`: output equals input. This is what
"passthrough" means here. It does not mean replacing the mic with audio copied
from the reference; the reference supplies an error signal for learning.

The implementation uses a constrained normalized-LMS-style update. Input energy
normalizes the update, error magnitude is bounded, leakage pulls coefficients
toward the neutral filter, and a norm limit prevents unconstrained drift. Learned
coefficients and the coefficients currently applied to audio are separate arrays,
with smoothing between them. Mix blends filtered and unfiltered measured audio.

Strength changes learning rate, safety warmup and correction limits. At the
current extremes, nominal learning rate ranges from 0.0015 to 0.0085 and allowed
coefficient deviation norm from 0.45 to 1.35, with sample-rate scaling. It is not
a guaranteed audible-distortion control. If the microphones already match, a
stronger setting may still do almost nothing.

### Off, Auto And Hold

| Mode | Learning                                        | Application                                                                     |
| ---- | ----------------------------------------------- | ------------------------------------------------------------------------------- |
| Off  | No new learning                                 | FIR wet contribution is disabled; calibration need not be discarded             |
| Auto | Learns while safety conditions remain satisfied | Applies the smoothed correction at the selected mix                             |
| Hold | No new learning                                 | Keeps a compatible learned correction; applied coefficients may finish settling |

Auto does **not** permanently freeze itself after becoming ready. A readiness
readout means the safety warmup has been satisfied, not that an optimal sound
has been proven or that learning is complete. A settling readout describes the
distance between learned and applied coefficients, not remaining audible error.

Learning requires primed analysis, sufficient RMS level, an accepted non-held
lag, small remaining delay movement, and adequate confidence, correlation and
coherence. Current gates include confidence at least `max(0.25, floor + 0.05)`,
absolute pair correlation at least 0.35, coherence at least 0.30, and delay error
at most 1.5 samples. Low level, poor confidence or reverb-heavy evidence closes
the gate immediately. A continuously safe interval is required before reopening
learning. UI smoothing must never be used to make these audio safety decisions.

### Pair Ownership And Recall

In stereo the pair is the reference and the other channel. With more channels,
the engine selects a target and retains that pair once calibration is established;
it does not move learned coefficients between microphones every time their
scores change. A valid calibration record describes a compatible pair and
coefficient set; validity alone does not mean meaningful improvement was learned.

Hold suspends an incompatible pair without destroying its calibration. Bypass and
same-rate restarts preserve it. A different sample rate prevents application in
Hold; returning to the matching rate can resume it. Auto can learn new calibration.
Changing taps or choosing Default deliberately resets calibration.

Tap choices are 24, 48, 96 and 192. At 48 kHz, 192 taps cover approximately 4 ms
of history. More taps permit a longer response and cost more work; they do not
promise a better result. This is not a linear-phase design with an automatic
fixed latency of half the tap count. The learned response determines its effect.

### Limits With Different Speakers

Two microphones dominated by different voices can still share enough bleed for
the estimator to lock to a common component. That is not a clean same-speaker
match. A high confidence lag is not proof that matching the complete waveforms
is desirable. Neither all-pass filtering nor one linear FIR can separate two
independent voices whose mixture changes over time.

The tests intentionally record this limitation. Improving it would require a
separate source-selection/quality policy or source-separation approach, with
new acceptance criteria. Raising aggressiveness or confidence indiscriminately
does not solve the ambiguity.

Source: @ref PhaseAssist.cpp, @ref AdaptiveFirFilter.cpp, @ref AlignmentEngine.cpp.

## 8. Output Controls And Measurement Meaning

### Compensation Bypass Is Not A Full Signal Bypass

`OutputStage` holds an input copy **after common lookahead** and smooths correction enablement and signed
gain over 5 ms of audio time. Conceptually:

```text
wet = globalCompensationEnabled && channelAlignmentEnabled
signedGain = 10^(postGainDb / 20) * (inverted ? -1 : 1)
output = (previewDry + wetRamp * (corrected - previewDry)) * signedGainRamp
```

Turning compensation or a channel's Align switch off removes that channel's
correction contribution through the fade. **Manual gain and polarity still
apply.** Align is not a mute or an all-processing bypass. With unity gain, normal
polarity and a completed bypass fade, output returns to the lookahead-delayed
input. With lookahead Off this is the original input.

| Switch / state                            | Common lookahead | Alignment / Phase Assist / FIR contribution | Manual gain and polarity                                |
| ----------------------------------------- | ---------------- | ------------------------------------------- | ------------------------------------------------------- |
| Compensation enabled and channel Align on | Retained         | Enabled stages may contribute               | Applied                                                 |
| Compensation off                          | Retained         | Fades to compensation-dry                   | Applied                                                 |
| One channel Align off                     | Retained         | That channel fades to compensation-dry      | Applied                                                 |
| Host bypass callback                      | Retained         | Fades to compensation-dry                   | Requested as unity / normal polarity, with output ramps |

There is no output limiter. Positive gain can exceed full scale. The peak clip
indicator and RMS level have different purposes: a short clipped peak need not
make the RMS meter reach 0 dBFS. During active delay, input and output RMS can
also differ because a given callback contains different moments of the signal.

### Readouts And Their Measurement Points

| Readout                    | Source and meaning                                                        | Not a promise of                                           |
| -------------------------- | ------------------------------------------------------------------------- | ---------------------------------------------------------- |
| Lag                        | Tracked arrival relative to effective reference                           | Absolute device or system latency                          |
| Target compensation        | Planner's desired per-path delay                                          | Delay already fully applied                                |
| Applied compensation       | Current delay after bounded movement                                      | A new independent lag measurement                          |
| Added delay                | Common lookahead plus largest applied alignment delay among enabled paths | End-to-end interface/DAW latency                           |
| Output skew                | Spread of `tracked lag + applied delay` among enabled paths               | Independently remeasured residual delay after every filter |
| Input/output level         | RMS before/after processing; separate peak clipping check                 | True-peak metering or loudness in LUFS                     |
| Confidence                 | Lag estimate quality score                                                | Probability, volume, or amount of correction               |
| Polarity warning           | Evidence of negative aligned correlation                                  | Automatic inversion                                        |
| Phase Assist before/after  | Signed stage-local correlation, averaged across enabled measured paths    | Median or all-pairs correlation                            |
| FIR before/after           | Signed correlation of the one selected pair, before/after its wet mix     | Learning readiness or an all-channel average               |
| Overall correlation (post) | Confidence-weighted measured-to-reference mean after output controls      | Correlation between every possible pair                    |
| Weakest path               | Lowest available signed post correlation among enabled measured paths     | A source-identification verdict                            |

The stage-local readings precede manual polarity/post gain; the overall reading
follows them. Their histories and smoothing also differ. Do not expect the
overall number to equal the FIR "after" number in a multichannel session.

For this code, correlation is a normalized dot product:

```text
r = sum(reference[n] * measured[n])
    / sqrt(sum(reference[n]^2) * sum(measured[n]^2))
```

There is no mean subtraction in this calculation. It ranges from -1 to +1 when
enough energy is available. `1.000 -> 1.000` means no visible improvement in that
stage-local similarity measure at the displayed precision, not "100% learned."
A change from 0.70 to 0.80 is +0.10 correlation units, not a 10 dB improvement.
Correlation alone is not an audio-quality score.

One implementation, @ref NormalizedCorrelation.h, serves the post readouts,
FIR and Phase Assist. Each stage passes its own energy floor, and a window at or
below it is unmeasured rather than uncorrelated: the post readouts mark that path
unavailable, FIR reads 0, and Phase Assist scores it -1 so that silence can never
win its search or count as an improvement. The polarity detector's aligned
correlation is separate: it interpolates a fractional lag and gates on overlap.

The main meter uses the available enabled non-reference paths. If all their
confidence weights are zero it falls back to their arithmetic mean. The
reference's own 1.0 marker is not counted as an extra success. Phase Assist's
aggregate currently includes inactive zero-valued stage readings in its enabled
path average; this can depress its multichannel number. It is not a median.

Frames are a display conversion: `samples / sampleRate * framesPerSecond`.
They do not change audio processing. Clicking the Added delay or Output skew
readout cycles the display units; this choice is local editor presentation state.

Source: @ref OutputStage.h, @ref TelemetryCollector.cpp,
@ref EditorTelemetryPresenter.cpp.

## 9. Parameters, Threads And Real-Time Rules

### The Parameter Contract

The processor's `AudioProcessorValueTreeState` (APVTS) owns host parameters.
`ParameterBindings` owns the UI attachments that connect those parameters to
controls. `Settings` is a fixed-size audio-facing value object; it contains no
widgets, strings, parameter pointers or file handles.

Indices in the following table are zero-based. Channel numbers in parameter IDs
are one-based. Choice ordering is part of session compatibility. Option tables,
choice names, plain ranges and defaults are defined once in
`processing/Options.h`; the parameter layout, `SessionState`, `Settings`,
`UiState` and the editor's selectors all read them from there.

| Parameter ID             | Plain values / choices                        | Default                                |
| ------------------------ | --------------------------------------------- | -------------------------------------- |
| `compensationEnabled`    | Boolean                                       | On                                     |
| `referenceChannel`       | Channel 1 through 8                           | Channel 1                              |
| `analysisThreshold`      | -96 to 0 dBFS, 0.5 dB steps                   | -34 dBFS                               |
| `minimumConfidence`      | 0 to 0.95, 0.01 steps                         | 0.10 (10%)                             |
| `analysisWindowSize`     | 512, 1024, 2048, 4096                         | 4096                                   |
| `lookahead`              | Off, 5, 10, 20, 40, 80, 120, 160, 250, 500 ms | Off; deliberately not host-automatable |
| `trackingResponse`       | Ultra Fast, Fast, Medium, Slow, Ultra Slow    | Fast                                   |
| `framesPerSecond`        | 23.976, 24, 25, 29.97, 30                     | 24                                     |
| `invertChannelNPolarity` | Boolean, N = 1..8                             | Off                                    |
| `channelNPostGainDb`     | -24 to +24 dB, 0.1 dB steps                   | 0 dB                                   |
| `phaseAssistMode`        | Off, Broad, Cascade                           | Off                                    |
| `adaptiveFirMode`        | Off, Auto, Hold                               | Off                                    |
| `adaptiveFirTapCount`    | 24, 48, 96, 192                               | 24                                     |
| `adaptiveFirMix`         | 0 to 1, 0.01 steps                            | 0.35 (35%)                             |
| `adaptiveFirIntensity`   | 0 to 1, 0.01 steps                            | 0.35 (35%)                             |
| `adaptiveFirEnabled`     | Legacy compatibility parameter                | Off; current processing follows mode   |

The GUI displays percentages while DSP stores fractions. Changing formatting
must not accidentally change the parameter range, or 35% can become 0.35% or
100 times the intended amount. Host normalized values are another distinct
representation: use the parameter's `convertTo0to1()` when notifying the host
with a plain value.

The signal threshold is **RMS amplitude expressed in dBFS**, not a peak trigger.
A sine peaking at -18 dBFS has lower RMS than -18 dBFS. At a 0 dBFS RMS threshold,
ordinary program material will not qualify for new analysis. Established timing
is retained while confidence is withdrawn; threshold is not a mute or a command
to return delay to zero.

Per-channel Align flags, user channel names, appearance and FIR calibration are
additional session state, not separate APVTS automation parameters. Frame rate
is a parameter but affects display only; it is absent from DSP `Settings`.

### Thread Map

| Context                        | May do                                                                                 | Must not do                                                                                 |
| ------------------------------ | -------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Audio processing thread        | Capture bounded settings, process prepared storage, publish atomic value frames        | File/network I/O, dialogs, metadata locks, waiting for UI, allocating new pipeline capacity |
| JUCE message thread            | Own widgets, attachments, timers, menus, dialogs, translation/theme changes            | Read or mutate live engine filters                                                          |
| Off-audio state/control caller | Save/restore sessions, update metadata, publish requests under the control transaction | Assume the caller owns audio state or that it is necessarily the GUI thread                 |
| Host lifecycle caller          | Prepare/release when processing has stopped                                            | Destroy or reprepare the engine concurrently with its callback                              |

There is no custom processing worker thread. The engine does not require the
message loop to make progress. A host may render offline faster than real time;
learning and ramps depend on processed samples, not wall-clock playback time.

@dotfile thread-handoffs.dot "Threads exchange requests and copies, not live engine references"

The host can also automate parameters from its own control or audio context;
the diagram's off-audio box specifically describes **multi-value session restore**.
It is not a claim that all APVTS writes originate on the message thread.

| Event                        | Audio callback sees                     | User interface sees                        | Reason                                                           |
| ---------------------------- | --------------------------------------- | ------------------------------------------ | ---------------------------------------------------------------- |
| Ordinary parameter edit      | New scalar on a successful next capture | Attachment reflects parameter              | Not a whole-preset transaction                                   |
| Restore overlaps capture     | Previous complete `Settings`            | May already be updating controls           | Audio does not wait for a partially written preset               |
| Publication overlaps UI read | Processing continues                    | Previous complete snapshot if retries fail | A stale complete frame is preferable to blocking audio           |
| Lookahead changed            | New buffered delay through a transition | Requested value immediately                | 20 Hz message-thread notification tells host about latency later |
| Editor closes                | Processing continues                    | No visible widgets                         | Processor owns session and DSP lifetime                          |

### Crossing Into The Audio Thread

Ordinary host parameter changes are atomic scalar updates. At the next callback,
the processor captures them into one `Settings` value and uses that value for
the entire callback, including internal subdivisions. Separate automation events
are not magically grouped into a single transaction.

Preset restore is different: it changes many values that should become visible
together. `ControlTransaction` serializes off-audio writers with a recursive
mutex and marks a sequence odd while the outer transaction is in progress. The
audio reader checks that sequence before and after capture. If a transaction
overlaps, it keeps its **previous complete settings** for this callback rather
than blocking or accepting half a preset.

Default similarly publishes a reset generation. The audio owner consumes the
request; the UI does not clear live FFT history or coefficient arrays itself.
Calibration transfers have generations so a stale request cannot replace newer
learned state. These are ownership mechanisms, not just counters for display.

### Crossing Out Of The Audio Thread

`AtomicSnapshot<T>` publishes trivially copyable frames as atomic 32-bit words
guarded by a sequence. There is one publisher and potentially multiple readers.
Readers have a bounded number of attempts (three), and a failed read leaves
their previous value intact. This is not a seqlock over ordinary non-atomic C++
memory, which would introduce data races despite the sequence checks.

The processor publishes UI state and calibration separately, with generation
information so state saving can associate the right results with the requested
session. `getUiState()` returns a value copy and uses a reader-side mutex to
protect its cached fallback; it is **not an audio-thread API**. Engine telemetry
references are valid for the owning processing context only.

State saving can yield/retry until it obtains coherent calibration, or retain
the pending requested calibration while the audio owner has not consumed it.
That is permissible off audio, not inside `processBlock()`.

### What Real-Time Safe Means Here

Preparation allocates. Playback reuses reserved capacity and uses bounded
snapshot operations. Release tests instrument heap activity on the measured
thread and assert no allocation **or deallocation** during the tested callbacks
and parameter changes. Other tests exercise concurrency and lifecycle rules.

This is not a claim of zero cost or guaranteed deadlines. FFTs, FIR taps,
Phase Assist searches and copying atomic frames all consume time. Maximum-load
measurements still exceed short-buffer budgets in some configurations. Avoiding
heap allocation removes one source of unpredictability; it does not make the
remaining work free.

Source: @ref Settings.h, @ref ControlTransaction.h, @ref AtomicSnapshot.h,
@ref PluginProcessor.cpp.

## 10. Saved State, Presets And Preferences

### Four Different Kinds Of Memory

| Kind                                          | Owner/storage                               | Lifetime                              |
| --------------------------------------------- | ------------------------------------------- | ------------------------------------- |
| Audio history and tracking                    | Engine buffers/counters                     | Transient; reset/reprepared as needed |
| Session controls and FIR calibration          | Processor, serialized JSON                  | DAW session or saved preset           |
| Recent preset list and display units          | Editor's `PresetManager` and editor members | Current editor lifetime               |
| Standalone device/window/language preferences | JUCE properties file                        | Application launches on this machine  |

The preset dropdown is not a factory-preset database or the host's program list.
It offers Default, recently loaded/saved files, and load/save commands. Its arrows
cycle Default and that in-memory recent list. Closing/recreating the editor
loses the recent-list navigation state, not the processor's current parameters.

### JSON Schema And Compatibility

`JsonSerializer` writes **state version 11**. It stores stable product identity,
plain parameter values and choice indices, per-channel controls/names, appearance,
and compatible learned/applied FIR coefficients. It does not dump the complete
engine, live audio history, meter smoothing, or every JUCE widget.

A shortened example of the structure (not a complete exported preset):

```json
{
  "stateVersion": 11,
  "productId": "com.didisounds.didicompensate",
  "pluginName": "DidiCompensator",
  "referenceChannel": 0,
  "analysisWindowIndex": 3,
  "lookaheadIndex": 0,
  "trackingResponseIndex": 1,
  "analysisThreshold": -34.0,
  "minimumConfidence": 0.1,
  "channel1PostGainDb": 0.0,
  "channelAlignmentEnabled1": true,
  "channelName1": "Boom",
  "appearanceMode": "dark"
}
```

Notice that a parameter ID and a JSON property need not have the same spelling:
`analysisWindowSize` is saved as `analysisWindowIndex`. The serializer owns that
mapping. Reordering the choice array without migration changes the meaning of
old indices even if the JSON still parses successfully.

Current compatibility rules include:

- Versions 1 through 11 are supported; future or invalid versions are rejected.
- Stable `productId` takes precedence over display name. Older states without
  that ID accept the current or old name; version 8+ requires the stable ID.
- Thresholds in pre-version-4 state are converted from linear gain to dBFS.
- Old FIR enabled/mode state is migrated to Off/Auto/Hold semantics.
- Old measured-only polarity can map to its remembered focus channel when
  per-channel polarity fields are absent.
- Legacy XML parameter state (the `Parameters` tree) is decoded by
  `JsonSerializer::deserialize` itself, the way the pre-JSON processor applied it.
  Only exact parameter IDs are read. The first threshold entry is converted from
  linear gain to dBFS, and the last FIR mode entry to Off/Auto/Hold using the last
  enable flag. Entries then apply in document order: a `value` sets the parameter
  and an entry without one restores its default, so with repeated IDs the last
  entry wins. Out-of-range values clamp to the parameter range (see below). The
  `adaptiveFirEnabled` flag keeps its XML value even without a mode entry; JSON
  derives it from the mode. Every parameter absent from the XML, lookahead and
  tracking response included, is reset to its default. Calibration is cleared;
  channel names, enables and appearance are left untouched. Unknown entries and
  attributes are ignored.
- Version 9 adds FIR calibration. An older Hold preset cannot recover coefficients
  that it never stored.
- Version 10 adds lookahead; earlier states default to Off.
- Version 11 adds tracking response; earlier states default to Fast.

Numeric data and FIR calibration are validated before applying the preset.
Calibration checks include finite values, channel/pair bounds, sample rate,
tap count, array lengths and coefficient norm. Bad calibration rejects the
**whole preset**, rather than applying its controls and failing halfway through
the correction. Missing supported fields use migration/default rules.

A successful `deserialize` returns parameters inside their host parameter's
domain: every choice index lies in `[0, count - 1]` and every continuous value in
its `[minimum, maximum]`. Both restore paths first read and migrate the stored
values (JSON truncates a fractional index, legacy XML rounds it and saturates
huge values; the legacy XML FIR mode entry instead uses wrapping
`juce::roundToInt` before its Off/Auto/Hold migration), then one shared step
clamps every parameter. The clamp does not snap to the parameter step; the host
parameter quantizes as before, and in-range values pass through bit for bit.
JSON rejects non-finite numbers. Legacy XML can spell `inf` and `nan`:
infinities land on the range ends and a NaN choice index becomes 0. The first
legacy `analysisThreshold` entry is a linear gain, whose migration turns NaN
into -96 dB; any other NaN continuous value stays NaN because the host parameter
has always stored it that way. JSON derives `adaptiveFirEnabled` from the stored
(pre-clamp) mode, so a restored session may hold the flag on with mode Off, as
the host did before; `serialize()` writes the flag from the mode.

Parameter defaults come from `processing/Options.h` through
`JsonSerializer::SessionState::Parameters`, and the parameter layout reads them.

### Saving And Restoring A Session

```text
SAVE (off audio)
  lock session/control boundary
  capture the session (controls + names + enables + appearance)
  obtain coherent live or pending calibration and put it in the session
  JsonSerializer::serialize into a replacement MemoryBlock
  host owns the resulting bytes, or editor writes a .json file

RESTORE (off audio -> next audio callback)
  begin control transaction
  capture the current session
  JsonSerializer::deserialize (JSON, else legacy XML) into it;
    reject before applying if invalid
  one applySession: parameter values + metadata
  publish reset/calibration requests with new generations
  finish transaction
  audio captures a complete new Settings value and consumes requests
```

Default applies the default `SessionState` through the same `applySession` path.

Repeated saves replace the destination; they do not append another JSON object.
Preset file I/O and native file choosers are kept outside DSP. The processor's
host restore method returns `void`; invalid data is rejected internally. The
editor currently does not receive a structured parse result and can remember a
selected filename even when restoration was rejected. Keep that limitation in
mind when debugging a preset that appears selected but changes no parameters.

### Standalone Preferences

On macOS, the application settings file is
`~/Library/Application Support/DidiCompensator.settings`. If it does not yet
exist but the old `DidiCompensate.settings` does, startup copies the old settings
to preserve the previous installation's preferences.

`Preferences` preserves the `standaloneLanguage` and `standaloneAppearance` keys.
The holder stores plugin state under `filterState` and maintains device settings.
The window stores position keys `windowX` and `windowY`. A remembered plugin
appearance takes precedence when an existing plugin state is restored. An
appearance change made in the editor (header toggle, loaded or reset preset) is
reported through `AudioPluginAudioProcessorEditor::onAppearanceChanged` and applied
like a Window > Appearance selection, so it updates `standaloneAppearance` too.

Do not treat a developer's settings file as a test fixture or overwrite it to
test a default. Use isolated property sets in tests, as `StandaloneTests` does.

Source: @ref JsonSerializer.cpp, @ref PluginProcessor.cpp, @ref PresetManager.cpp,
@ref Preferences.cpp.

## 11. How The Editor Is Composed

@dotfile editor-relationships.dot "Editor composition: owned views, attachments, and copied telemetry"

### Responsibilities, Not File Splits

| Object                            | Owns or coordinates                                                        |
| --------------------------------- | -------------------------------------------------------------------------- |
| `AudioPluginAudioProcessorEditor` | Section composition, outer layout, events, timer, host processor reference |
| `Header`                          | Product labels, preset selector/arrows, appearance control                 |
| `AnalysisPanel`                   | Analysis/filter controls and quick help layout                             |
| `OverviewPanel`                   | Summary readouts and stage comparison rendering                            |
| `ChannelTable`                    | Column layout, visible row count and channel viewport                      |
| `ChannelRow`                      | One channel's controls, labels, meters and row drawing                     |
| `ParameterBindings`               | APVTS attachments and their lifetimes                                      |
| `EditorTelemetryPresenter`        | Turn processor snapshots into strings, colors and smoothed visual values   |
| `EditorTheme`                     | Palette, look-and-feel, sizing constants and scoped appearance             |
| `EditorDrawing`                   | Reusable rendering of meters, comparison bars and other primitives         |
| `HoverHelp`                       | Help targets and translated contextual explanations                        |
| `PresetManager`                   | Recent file selection and preset action descriptions                       |

The components are more self-contained than the former editor fragments, but
not entirely independent libraries. Some expose controls for bindings and
callbacks. The presenter does not see the processor: each refresh, the editor
gathers a `TelemetryInput` (the published `UiState` plus channel names and Align
flags, read under one session lock) and passes it to `build`. The editor also
retains asynchronous file chooser orchestration. These are visible couplings to
evaluate in future refactors, not hidden proof of complete reuse.

### Construction And Updates

The editor creates and configures components, installs help/event handlers,
then attaches parameters. It refreshes preset choices, translated strings,
appearance and visible channel names, sets its dimensions, reads telemetry,
and starts a 30 Hz timer.

The timer handles changes in resolved appearance and channel count, rebuilds
presentation from a published processor snapshot, refreshes help, and repaints.
The audio thread does not call `repaint()`, create strings or send GUI messages.
The presenter computes the weakest path and user-facing statuses without changing
the engine's acceptance decisions.

### Scrolling And Sizing

The default editor size is 1100 by 650, with limits of 825 by 488 and 2200 by 1300. Resizing is available in plugin and standalone editors; the host still
controls how a plugin window is embedded. Standalone's Window > Resize menu
selects predefined dimensions, rather than changing the sample rate or DSP load.

The header and overview remain outside the channel viewport. `ChannelTable`
scrolls the rows while retaining its heading. The Analysis controls have a
separate viewport for insufficient height. It is not a single scrollable page.
Only channels present in the current input layout are visible; unused capacity
up to eight is not shown as phantom inactive rows.

The dimensions are actual component-layout dimensions, not one uniform zoom
transform applied to a canvas. Section widths, table columns, row height and
control minimum sizes all affect what fits. Fix a column alignment problem in
the shared table/row layout rather than independently nudging each label.

### Smoothing Does Not Change DSP

The presenter smooths level progress with a faster rise than fall (currently
0.55 / 0.045 per presentation update) and confidence with 0.12 / 0.06. Correlation
markers use another smoothing rate, and filter comparison markers are smoothed
separately from their displayed numeric readings. Level text derives from the
smoothed level; not every number shares the same smoothing path.

These UI coefficients are update-based, unlike the sample-time DSP ramps. A
busy message thread can change visual motion without changing processed audio.
Clipping also has an audio-time hold and a visual hold, so an instantaneous peak
can remain visible between frames. Keep raw measurements and presentation
smoothing separate when adding tests or changing meter behavior.

### Appearance, Translation And Help

Appearance is stored per processor. Scoped theme selection and instance-owned
look-and-feel prevent one open plugin editor's light/dark choice from repainting
another in the wrong palette. System mode resolves the operating system's
appearance; the sun/moon control reflects that resolved mode. Selecting a mode
must not recreate or discard the processor.

The standalone has a separate `Theme` look-and-feel for device settings and shell
controls. It draws with the `EditorTheme` palette functions, which resolve the
process-wide mode set with `plugin_editor::setCurrentAppearanceMode` when no
`ScopedTheme` is active, so a palette change applies to both. The window applies
that mode whenever the processor's appearance changes, whether from the menu, the
editor's header toggle or a preset.

`standalone::Localization` contains English (US), Spanish (Puerto Rico) and
French (Canada) mappings. JUCE's current translation mapping is process-wide.
Standalone language selection installs it and refreshes existing labels and
menus. The plugin editor uses translated strings, but it does not have an
independent per-instance language preference/menu. Appearance isolation should
not be mistaken for language isolation.

Hover help keys and their English texts form one table, `editor::helpTexts()` in
`HoverHelp`. Catalogs are keyed by the English text, so rewording a help text
needs new Spanish and French entries; `StandaloneTests` fails when a help text
has no exact translation in either catalog or when a component registers a key
that the table lacks.

The Help action extracts embedded `UserGuide.html` to a temporary file and opens
it in the default browser. It does not navigate to README. Updating that bundled
guide requires rebuilding the binary-data target and product; regenerating
Doxygen alone does not change in-app help.

Source: @ref PluginEditor.cpp, @ref ParameterBindings.cpp,
@ref EditorTelemetryPresenter.cpp, @ref EditorTheme.cpp, @ref EditorDrawing.cpp.

## 12. Testing: What Each Layer Establishes

The 0.7.0 release has **11 registered CTest suites on macOS**; this documentation
pass adds `DocumentationTests` as the twelfth. A suite is
not one assertion: each C++ executable contains many doctest cases, and the
release suites exercise scripts separately.

| Suite                     | What to look for                                                                                     |
| ------------------------- | ---------------------------------------------------------------------------------------------------- |
| `RingBufferTest`          | Capacity/wrapping, delayed and fractional reads, crossfades, channel isolation                       |
| `CrossCorrelatorTests`    | Lag signs, long range, jump confirmation, held-estimate coherence                                    |
| `ModuleBehaviorTests`     | Phase/FIR transparency, correction, safety, strength and tap behavior                                |
| `EngineTests`             | Headless layouts, delay policy, scheduling budgets, snapshot coherence, FIR pair recall              |
| `RecordedAudioTests`      | Supplied voice recording, exact-copy residuals, long/short delay stability and microphone variants   |
| `PluginProcessorTest`     | Parameters/state, end-to-end acoustic fixtures, gain/polarity, editor control regressions            |
| `ReliabilityTests`        | Concurrent restore/metadata, heap guard, variable/oversized blocks, instance/lifecycle/offline cases |
| `PerformanceSummaryTests` | Correct percentile/deadline classification; invalid evidence must not pass                           |
| `StandaloneTests`         | Menus/preferences/translations, editor lifetime, dialog teardown and appearance                      |
| `ReleaseReadinessTests`   | Release tool validation, evidence and failure handling                                               |
| `ReleasePackagingTests`   | macOS installer-script checks, including invalid/empty inputs                                        |
| `DocumentationTests`      | Diagram input checks, broken-link detection and responsive SVG preparation                           |

The executable target names are not always identical to directory names.
`test/PluginProcessorTests` builds `PluginProcessorTest`, for example.

### Production-Style Audio Fixtures

`PluginProcessorTest.cpp` contains deterministic synthetic lav/boom fixtures:
known delays, moving delay, microphone coloration, different levels, inverse
polarity, reflections, speech gaps, quad alignment, separate voices with bleed,
and a shared boom with alternating speakers. Because the original delay is known,
the test can check lag error rather than using correlation as its only oracle.

The separate-speaker/bleed case intentionally documents a limited outcome: shared
bleed can produce a lock without a large post-correlation improvement. A test
can pass by confirming a limitation accurately; "all tests pass" does not mean
every acoustic scenario has been solved.

`HostLifecycleTest.cpp` adds simultaneous instances compared against isolated
renders, offline/live equivalence, repeated initialization, device-rate changes,
session reopen, tail draining, zero-length and oversized buffers. These are
host-like sequences through the processor, not proof that every DAW obeys the
same sequences or supports every bus arrangement.

The fixtures in `test/ReliabilityTests/fixtures/` are `didicompensate-v1-unversioned.json`,
`didicompensate-v3.json`, `didicompensate-v4.json`, `didicompensate-v7.json`,
`didicompensate-v9.json` and `didicompensate-v10.json` (the v1, v3, v4, v7, v9 and v10
schemas; v4 pins the first version that stores the threshold in dBFS and the FIR mode as
Off/Auto/Hold). The v4 file pairs `"adaptiveFirEnabled": false` with Auto on purpose:
a real v4 save wrote the flag from the mode, so this pairing is synthetic. It catches a
restore that takes the flag from the JSON key instead of the mode, or that runs the
pre-v4 enable+mode migration on v4. Then come `didicompensate-v11.json`
(the golden file of the current schema) and `didicompensate-legacy-parameters.xml`
(legacy parameter state). They represent the old schemas, not captured commercial DAW
projects. Keep that distinction when describing compatibility coverage. Real sessions
and recordings remain useful independent fixtures. `SessionFixtureTest.cpp`
(`ReliabilityTests`) restores them through the processor, and `SessionSerializerTest.cpp`
(`PersistenceTests`) tests the serializer directly, without a processor.
`SessionIntegrationTest.cpp` (`PluginProcessorTest`) checks the serializer against
the plugin: its parameter map, JUCE's legacy XML container and the plugin name.

### Running Focused Tests

```sh
ctest --test-dir build -C Release --output-on-failure
ctest --test-dir build -C Release -R 'EngineTests|ReliabilityTests' --output-on-failure
build/test/PluginProcessorTests/PluginProcessorTest --test-case='production-style*'
```

Persistence changes need only the headless persistence suite. It builds without
the plugin wrapper or GUI modules:

```sh
cmake --build build --target PersistenceTests --parallel
ctest --test-dir build -C Release -L persistence --output-on-failure
```

Doctest selection syntax applies when running the executable directly; CTest's
`-R` selects registered suite names. Use `ctest --test-dir build -N` to inspect
what this configuration actually registered. The last CTest run log is under
`build/Testing/Temporary/LastTest.log`.

Tests needing internal access use explicit friends in `test/support`, rather
than redefining production classes with a `UNIT_TESTING` macro. Conditional
class definitions across translation units can cause ODR/link failures, notably
in optimized builds. Prefer public behavioral assertions where possible.

### Heap Guard And Sanitizers

On ordinary macOS builds, `ReliabilityHeapMonitor` is a **test-only** allocation
interceptor. It records activity on the observed thread; it is not linked into
the standalone or plugin bundles. A fresh-thread regression checks initialization
and isolation. Its hooks must not allocate or trigger allocating TLS setup.

ASan checks memory access, TSan checks instrumented concurrent access, and UBSan
checks undefined operations. They complement the heap guard, not replace it.
Sanitizer builds disable the local allocation shim because the sanitizer owns
allocator interception. Do not benchmark or distribute instrumented binaries.

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DDIDICOMPENSATOR_SANITIZER=address
cmake --build build-asan --parallel 3
ASAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build-asan --output-on-failure --timeout 240
```

Use separate `thread` or `undefined` builds with the corresponding runtime
options. Configuration first runs a correct threaded probe and a deliberately
faulty negative control. A sanitizer that crashes before startup or fails to
report the known error causes configuration to fail. It is not silently replaced
with an uninstrumented build.

On the development Mac, older ASan/TSan runtimes failed on macOS 26.5.1 before
product code ran. The optional pinned runtime backport and isolated toolchain
are documented in [Sanitizer Builds](sanitizers.md). They do not replace Xcode
or become a release dependency. Use a maintained compiler/runtime pair when it
passes both preflight controls. The separate sanitizer workflow is manual-only.

### Performance Is A Different Test

`CallbackBenchmark` is optional and outside CTest. It requires a non-instrumented
Release build. It measures the full processor callback, including settings and
publication, not just a convenient inner DSP loop.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DDIDICOMPENSATOR_BUILD_BENCHMARK=ON
cmake --build build --target CallbackBenchmark --parallel 3
build/test/PerformanceTests/CallbackBenchmark --csv build/performance-full.csv
```

The default grid is 44.1/48/96/192 kHz by 16/32/64/128/256 samples, with repeated
startup, steady and live-reconfiguration phases. Full correction, alignment-only
and phase-skew fixtures are distinct workloads. Counters verify that locking,
learning and correction were actually exercised, not merely enabled.

The deadline is `bufferSize / sampleRate`. At 48 kHz, 64 samples give about
1.33 ms; at 192 kHz they give about 0.33 ms. Wall time includes scheduling delays;
thread CPU time helps interpret processing cost. Neither justifies discarding
deadline misses as inconvenient outliers. Do not average percentiles across runs.

The recorded M1 Max envelope still has CPU overruns under maximum eight-channel
correction at small buffers, and wall misses even in CPU-clean cells. There is
no certified minimum DAW buffer. Read [Processing Budget](performance.md) and
[Recorded Results](performance-results.md) before quoting a safe operating scope.

## 13. From Build To Release

@dotfile release-pipeline.dot "Current release route: tag to unprotected development artifacts"

### A Local Package Is Not A Rebuild

```sh
bash scripts/create_macos_installer.sh
```

With no arguments, this reads the version from root CMake and packages existing
bundles under `build/plugin/AudioPlugin_artefacts/Release` into
`dist/DidiCompensator_<version>.pkg`. It does **not** build or check that every
available bundle was rebuilt from the current source. Merely changing the package
filename cannot update the code inside it.

The low-level script copies formats it finds and rejects an empty payload.
For a release candidate, use the stricter release script below, which requires
the expected formats and verifies versions and payloads.

| Bundle     | Installer destination                                                        |
| ---------- | ---------------------------------------------------------------------------- |
| Standalone | `/Applications/DidiCompensator.app`                                          |
| VST3       | `/Library/Audio/Plug-Ins/VST3/DidiCompensator.vst3`                          |
| AU         | `/Library/Audio/Plug-Ins/Components/DidiCompensator.component`               |
| AAX        | `/Library/Application Support/Avid/Audio/Plug-Ins/DidiCompensator.aaxplugin` |

Bundles are marked non-relocatable so installation does not redirect to an old
copy in Downloads. VST2 is not included by this installer script; the workflow
can include it separately when its SDK is configured.

### Candidate And Evidence Tools

| Script                          | Responsibility                                                                                                      |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| `project_version.sh`            | Read the product version without duplicating it in packaging configuration                                          |
| `fetch_pluginval.sh`            | Fetch the pinned validator and verify its checksum                                                                  |
| `release/common.py`             | Inventory bundles, hash trees and run commands with logs                                                            |
| `release/validate_plugins.py`   | Run pluginval for AU/VST3 and auval for the matching installed AU                                                   |
| `release/prepare_candidate.py`  | Stage bundles, check versions, package and verify expanded payload; optionally enforce protected-mode prerequisites |
| `release/assess_performance.py` | Check repeat/fixture/workload coverage and classify timing evidence                                                 |
| `release/check_readiness.py`    | Require complete, matching manual and automated sign-off evidence                                                   |

Example development candidate, using a new output directory:

```sh
python3 scripts/release/prepare_candidate.py \
  --artifact-root build/plugin/AudioPlugin_artefacts/Release \
  --output-dir build/release-readiness/candidate-doc-example \
  --mode development
```

The script stages copies, creates a `.pkg`, expands it without installing it,
and checks its payload against the staged bundle inventory. `candidate.json`
records successful evidence and fingerprints. A failed operation must not leave
a report that claims success.

Wrapper validation must name the **same bytes** that will be packaged. An AU
must be installed for the system validator and must match the candidate, not
another old copy. The validation script does not replace a developer's installed
AU on its own. CI installs into its disposable runner's user plugin directory.

### Current GitHub Workflows

`.github/workflows/headless.yaml` validates pushes to `main` and pull requests.
It builds `DidiAlignment` and the `HeadlessTests` target (engine and persistence
suites), then runs the CTest
`headless` label. A suite joins both by calling `didicompensator_headless_test`
in its own `CMakeLists.txt`. It has
read-only repository access and uses no secrets, repository variables, plugin
wrappers or packaging. It does not build the plugin, so `PluginProcessorTest`,
`ReliabilityTests`, pluginval and auval still run only in the release workflow
or locally. `WorkflowPolicy` in `test/ReleaseReadinessTests/test_release.py`
enforces this separation.

The release workflow is `.github/workflows/ci.yaml`:

1. A `v*` tag push triggers it. An ordinary push to `main` does not. Manual
   dispatch is also available, with release creation off by default.
2. It uses `macos-14`, explicitly selects **Xcode 16.2**, targets **arm64** and
   sets the deployment target to **14.0**. It records toolchain details.
3. It reads CMake's version and requires a pushed version tag to match.
4. It resolves the optional VST2 SDK, configures, and builds with three jobs.
5. It runs CTest, then pinned pluginval level 5 on AU/VST3 and Apple's auval.
6. It retains logs and wrapper evidence, including on failure.
7. For release requests, it creates a development candidate and verifies that
   its bundle fingerprints equal the validated build's fingerprints.
8. It uploads the `.pkg` and archive. A dependent job publishes a GitHub
   **prerelease** only if that release does not already exist.

The archive contains separate plugin bundles, the installer and evidence. The
standalone app is delivered through the installer rather than a loose app bundle
in the archive. The `.pkg` is also a direct downloadable release asset.

Concurrency cancellation is scoped to workflow/ref, so overlapping runs on the
same ref can cancel an earlier run. This is workflow policy, not evidence that
someone manually canceled a particular architecture build.

The runner OS, compiler/SDK, CPU architecture, deployment target and plugin
format are separate choices. A universal binary would require both architecture
slices; the current release is not universal. Lowering a deployment target alone
does not prove that the resulting binary works on an older OS.

### Why The 0.6.0 Release Needed Repairs

The first 0.6.0 cloud attempt compiled the product wrappers but failed while
linking test executables with AppleClang 15: `invalid use of branch fixup`.
Pinning Xcode 16.2 addressed the toolchain failure without removing tests.

The 0.6.1 run then exposed a different issue: test-only allocation hooks accessed
C++ thread-local storage whose initialization could itself allocate on macOS 14.
That re-entered the hook before tests started. The 0.6.2 repair uses a prepared
pthread key inside interception and keeps C++ TLS access outside the hook.

The 0.6.2 cloud run passed the build, all 10 suites, AU/VST3 wrapper validation
and installer payload checks, and published development assets. This is evidence
for those exact artifacts, not proof of PACE authorization or live DAW performance.
Old failed tags were left intact rather than silently moved.

### Signing, Permissions And Licensing Are Separate

The standalone's microphone usage description is generated through JUCE's
`MICROPHONE_PERMISSION_ENABLED` / `MICROPHONE_PERMISSION_TEXT` settings. That
allows the app to explain its input request; it does not grant permission on
the user's behalf and does not implement a license.

Ad-hoc code signing performed during local/JUCE builds is not Developer ID
distribution signing. A `.pkg` preserves bundle structure and chooses installation
locations; it does not by itself solve Gatekeeper, notarization, microphone
authorization or AAX protection. AAX compilation is not certification that a
retail Pro Tools installation will accept the bundle.

No PACE runtime integration is present at this baseline. Protected candidate
mode requires external vendor integration, signing identities and notarization
configuration. Its adapter contract is repository-owned scaffolding, **not an
invented PACE API implementation**. It deliberately fails when prerequisites
are missing. Do not put a mock adapter into release packaging to make it pass.

The detailed protected sequence, private environment variables, and pending
authorization/host cases are in [Release Readiness](release-readiness.md).

## 14. Making Changes Without Breaking The Boundaries

### Add A Parameter

1. Define a stable ID and host-facing text in the processor. Add its plain range or
   option table and its default to `processing/Options.h`.
2. Add the captured value to `Settings` if DSP needs it. Keep display-only data
   out of the engine.
3. Implement its engine behavior without allocating new playback capacity.
   Decide how it changes histories, ramps, readiness and saved calibration.
4. Add the field to the `JsonSerializer::SessionState::Parameters` struct, to
   `visitParameters`/`setParameter` and to the shared clamp in
   `normalizeRestoredParameters`, give it its JSON key at its fixed position, and add
   any migration there. Extend `SessionSerializerTest.cpp`. Do not reorder choices silently.
5. Add the control to its component, bind through `ParameterBindings`, and provide
   translated labels/help and correct unit formatting.
6. Test defaults, automation during playback, round-trip and old-state migration,
   edge values, and the result on audio. A moving knob is not proof of DSP effect.

### Add A Measurement

Start by defining its measurement point, unit, aggregation and availability
rule. Put raw collection in `TelemetryCollector` or the owning DSP stage. Add
fixed-size fields to `UiState`, then format/smooth them in the presenter and
render them in the appropriate component. Test a known signal and silence.
Do not have the UI compute a second hidden version of the audio algorithm.

### Change An Algorithm

Establish a regression fixture before moving code. Compare known-lag error,
false locks, reacquisition, output discontinuities and similarity as appropriate.
Preserve an Off/transparency test. Then run processor and host-lifecycle tests,
heap checks, sanitizer builds and a separate performance measurement. A better
average correlation that exceeds the callback deadline is not a production win.

### Use The Engine Without The Plugin

The existing `EngineTests` target demonstrates the dependency boundary. A minimal
single-threaded caller looks like this after linking `DidiAlignment`:

```cpp
#include "DidiCompensator/processing/AlignmentEngine.h"

auto main() -> int
{
    using namespace didi_compensator::processing;
    juce::AudioBuffer<float> block(2, 256);
    block.clear();
    Settings settings;
    AlignmentEngine engine;
    engine.prepare(48000.0, 256, 2, settings); // Outside real-time playback.
    engine.process(block, settings);         // Borrowed stereo audio for this call.
    const auto frame = engine.telemetry();   // Copy on the owning thread.
    (void) frame;
    engine.releaseResources();               // After processing has stopped.
    return 0;
}
```

This example illustrates the API, not a useful one-block alignment measurement:
it supplies silence and analysis needs enough continuous samples to fill its
window. A real caller keeps
the engine alive across callbacks and supplies a compatible channel layout.
For cross-thread readers, publish a value snapshot as the processor does; do not
share the live `telemetry()` reference.

Further library extraction should preserve that separation. The next reusable
boundary is a deliberately versioned API and dependency/build package, not just
moving more files into a folder called library.

### Keep Documentation At The Right Level

Explain invariants, ownership, signal points, compatibility and surprising
behavior. Leave straightforward assignments to the source. Update this handbook
when those contracts change; update the user guide when the user-facing behavior
changes. They serve different readers and are built differently.

## 15. Troubleshooting And Reading Routes

| Symptom                                     | Start here                                                                                                             |
| ------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| Standalone changed, plugin did not          | Verify actual built and installed bundle paths, architecture/version, DAW scan/cache and process restart               |
| Reference has applied delay                 | Read the latest-arrival planning example; reference is an analysis anchor, not an undelayed promise                    |
| Lower confidence floor changes nothing      | Check signal gate, competing peaks, held state and whether the same lag remains best                                   |
| No standalone input                         | Device, enabled input channels, OS permission and feedback mute before engine debugging                                |
| Gain moves but output does not              | Parameter binding, plain versus normalized units, captured `gainDb`, output ramp and actual loaded binary              |
| FIR never learns                            | Pair availability, accepted/non-held lag, delay settling, level/confidence/coherence gates, mode and continuous warmup |
| FIR reads 1.000 before/after                | It is correlation, not readiness; check that the fixture actually has a correctable mismatch                           |
| Phase average seems low in multichannel     | Check enabled inactive stage contributions and stage-local versus overall measurement points                           |
| Session sounds different after restart      | Sample rate/taps/pair compatibility, schema version and persisted calibration; audio history itself is not serialized  |
| Sanitizer crashes before a test starts      | Inspect `sanitizer-preflight.log` and compiler/runtime compatibility, not just DSP code                                |
| Compilation passes, release fails           | Separate compiler, linker, tests, wrapper validation, candidate inventory and installer payload stages                 |
| `.pkg` has the new version but old behavior | Packaging uses existing binaries; compare bundle versions/fingerprints and rebuild before packaging                    |

For a first code-reading session, use this route:

1. `processing/Settings.h` and `processing/Telemetry.h`: inputs and outputs of the
   processing boundary.
2. `PluginProcessor.cpp`: host lifecycle and the small callback adapter.
3. `processing/AlignmentEngine.cpp`: actual processing order and ownership.
4. `processing/DelayPlanner.h` and `OutputStage.h`: delay and bypass/gain policy.
5. `dsp/CrossCorrelator.cpp`, then the two optional filter implementations.
6. `JsonSerializer.cpp` and the transaction/snapshot primitives.
7. `PluginEditor.cpp`, its components, bindings and presenter.
8. `StandaloneApp.cpp` and `standalone/Window.cpp`, then focused shell objects.
9. Root/plugin/test CMake, the CI workflow and release scripts.

Read the relevant tests alongside each module. They show the intended behavior
with actual inputs and assertions, including cases where doing nothing is the
correct conservative result.

### Generating This Website

Doxygen is optional for building the product but required for the `docs` target.
Graphviz supplies the `dot` renderer for the object and flow diagrams. Neither is
linked into the plugin. If installed after configuration, rerun CMake so it can
discover the executables. On macOS: `brew install doxygen graphviz`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target docs
open build/docs/html/index.html
```

The generated site is under `build/docs/html`, not a manually maintained copy
under `docs/html`. Never edit generated HTML to fix an explanation. Edit this
Markdown or the appropriate source comment and regenerate. The product's embedded
`UserGuide.html` remains a separate hand-authored source asset.

The docs target checks diagram inputs before rendering, then checks the generated
narrative pages for missing local links, anchors and images. Diagram source lives
in `docs/diagrams/*.dot`; styling lives in `docs/handbook.css`. See
[Maintaining The Developer Site](documentation-site.md) for the visual conventions
and validation commands.

### Evidence And Remaining Work

The automated baseline is useful: direct engine tests, production-style fixtures,
host-like lifecycle tests, tested state migrations, callback heap checks, sanitizer
support, wrapper validation and installer payload verification. It does not
remove the need for real recordings, actual Logic/REAPER/Pro Tools sessions,
physical device changes, clean-machine installs and post-protection measurements.

The current most consequential limits are the one-pair FIR model, ambiguous
different-speaker material, maximum-load short-buffer overruns, process-wide
language mapping, and incomplete production authorization/distribution setup.
Keep those visible when deciding what the next architecture change should solve.

Focused references: [Processing Architecture](processing-architecture.md),
[Standalone Shell](standalone-architecture.md), [Host Validation](host-validation.md),
[Processing Budget](performance.md), [Sanitizer Builds](sanitizers.md),
[Release Readiness](release-readiness.md), [UI Glossary](ui-glossary.md).
