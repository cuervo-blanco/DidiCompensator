# DidiCompensator

Delay-alignment plugin for lav / boom dialogue tracks.

## What It Does

- Estimates inter-channel delay with GCC-PHAT.
- Applies fractional delay compensation.
- Supports matched input/output layouts from 2 to 8 channels.
- Provides per-channel polarity invert.
- Provides optional `Phase Assist`.
- Provides optional `Adaptive FIR` matching.
- Shows lag, applied compensation, confidence, correlation, skew, and added delay.

The editor includes a `Quick guide`. Hover a control or readout to see its short description.

## Current Release Output

GitHub releases currently publish modern macOS artifacts only.

The current workflow produces unprotected development prereleases, not signed,
notarized or PACE-protected production releases. See [release checks](docs/release-readiness.md).

Release files:

- `DidiCompensator_<version>_development.pkg`
- `DidiCompensator.vst3`
- `DidiCompensator.component`
- `DidiCompensator.aaxplugin`

Latest release:

[Download releases and prereleases](https://github.com/cuervo-blanco/DidiCompensator/releases)

## Install On macOS

1. Download the latest `macos-apple-silicon` release archive.
2. Extract it.
3. Run the included `.pkg`, or download the `.pkg` directly.
4. Rescan plugins in the DAW.

Manual install locations:

- VST3: `~/Library/Audio/Plug-Ins/VST3` or `/Library/Audio/Plug-Ins/VST3`
- AU: `~/Library/Audio/Plug-Ins/Components` or `/Library/Audio/Plug-Ins/Components`
- AAX: `/Library/Application Support/Avid/Audio/Plug-Ins`

The installer also places the standalone app in `/Applications`.

## Build

Requirements:

- CMake 3.22 or newer
- C++23 compiler
- Git
- Python 3.9 or newer (release-check tests)

Configure and build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Optional VST2 build:

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DDIDICOMPENSATOR_VST2_SDK_PATH=/absolute/path/to/VST2_SDK
cmake --build build --config Release --parallel
```

Create a macOS installer from the current build:

```bash
./scripts/create_macos_installer.sh
```

The script defaults to:

- artifact root: `build/plugin/AudioPlugin_artefacts/Release`
- version: read from `CMakeLists.txt`
- output: `dist/DidiCompensator_<version>.pkg`

Explicit form:

```bash
./scripts/create_macos_installer.sh \
  build/plugin/AudioPlugin_artefacts/Release \
  <version> \
  dist/DidiCompensator_<version>.pkg
```

## Developer Docs

Start with [Audio And Object Concepts](docs/developer-concepts.md). The illustrated
[Developer Handbook](docs/developer-handbook.md) then covers ownership, audio flow,
threading, saved state, UI, build targets, testing and releases.

Build the browsable HTML docs with Doxygen and Graphviz installed (on macOS,
`brew install doxygen graphviz`; rerun configuration after installing tools):

```bash
cmake --build build --target docs
```

Open `build/docs/html/index.html`. This is separate from the bundled user guide.
Diagrams render locally as SVG; the generated site needs no network connection.
The target also checks diagram inputs and generated links. See
[documentation tooling](docs/documentation-site.md).

## Test

Run the full suite:

```bash
ctest --test-dir build --output-on-failure
```

Run the main processor scenario tests:

```bash
ctest --test-dir build -R PluginProcessorTest --output-on-failure
```

Run the [recorded-voice regressions](docs/recorded-audio-tests.md):

```bash
ctest --test-dir build -R RecordedAudioTests --output-on-failure
```

## Reliability Checks

The automated tests cover these scenarios:

- fixed lav / boom delay
- moving boom / changing delay
- level mismatch
- polarity mismatch
- reverb-heavy reflections
- short speech gaps
- retained delay through low-signal passages, without a false lock indication
- recorded voice: short/long delays, sample-level residuals, level, phase and reverb differences
- quad session routing and alignment
- Phase Assist staying conservative when it cannot prove an improvement
- Adaptive FIR learning, holding, and low-level freeze behavior
- 2-8 channel alignment at 44.1 and 96 kHz with variable callback lengths
- callbacks larger than the host's advertised block size
- analysis window changes without discarding the currently applied delay
- old `DidiCompensate` JSON state loading, malformed state rejection, and repeated saves
- no audio-thread heap allocations or frees in the tested configurations (macOS)
- installer rejection of empty artifact directories

The heap monitor is a test-only library. It is not linked into the app or plugins.
The version-7 JSON fixture represents the previous state schema; it is not a captured DAW session.

These tests do not replace host validation. Before calling a release reliable, still check:

- Logic Pro
- Pro Tools
- Reaper
- different buffer sizes
- different sample rates
- session reopen / state restore
- live monitoring
- offline bounce

## Controls

- `Enable compensation`: turns delay compensation on or off.
- `Reference channel`: selects the timing anchor.
- `Analysis window`: sets the lag-analysis window size.
- `Lookahead`: holds audio back by 5-500 ms so analysis can react before a transient reaches the output. Off by default; change between takes. It does not increase the compensation range. See [lookahead](docs/lookahead.md).
- `Signal threshold`: minimum input level for analysis.
- `Confidence floor`: minimum confidence required before accepting a lag estimate.
- `Tracking response`: Ultra Fast / Fast / Medium / Slow / Ultra Slow. Slower modes require longer evidence before changing established timing. Fast is the default; Ultra Fast can cause audible timing jumps. See [tracking response](docs/tracking-response.md).
- `Frame rate`: display-only conversion from delay to frames.
- `Phase Assist`: optional post-delay phase correction.
- `Adaptive mode`: `Off`, `Auto`, or `Hold`.
- `Adaptive taps`: FIR length.
- `Adaptive mix`: wet / dry amount for the FIR stage.
- `Adaptive strength`: learning intensity for the FIR stage.

## Notes

- The plugin and the standalone share the same DSP code.
- Standalone language selection is available from the standalone app menu.
- Source builds on platforms outside the current macOS release flow are possible, but they are not part of the current release CI.
