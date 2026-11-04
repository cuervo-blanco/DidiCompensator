# Reading Guide

Use the [Developer Handbook](developer-handbook.md) for the full explanation.
This page is a short route through the current source, not the old monolithic
processor/editor structure.

## Start At The Boundaries

Read `processing/Settings.h` and `processing/Telemetry.h` first. They show what
goes into the engine and what comes out for observers. Then read
@ref PluginProcessor.cpp; its callback captures settings, calls the engine and
publishes runtime snapshots. It no longer implements the entire DSP pipeline.

@ref AlignmentEngine.cpp owns that pipeline. Follow its preparation and
processing functions through these objects:

1. `CrossCorrelator`: input history, GCC-PHAT, confidence/coherence and lag tracking.
2. `DelayPlanner`: convert relative arrivals into non-negative target delays.
3. `RingBuffer`: retain audio and read fractional delays while transitions settle.
4. `PhaseAssist`: optional per-path all-pass correction after delay alignment.
5. `AdaptiveFirFilter`: optional matching of one stable reference/target pair.
6. `OutputStage`: raw/processed crossfade followed by manual gain and polarity.
7. `TelemetryCollector`: measure and summarize the result.

The reference is an estimation anchor, not a path guaranteed to remain undelayed.
Earlier arrivals are delayed to meet the latest enabled arrival. FIR is one pair
even in an eight-channel layout; its calibration is not moved between unrelated
microphones as their scores fluctuate.

## Follow One Parameter And One Session

Trace `analysisWindowSize` from parameter creation, through `captureSettings()`,
to logical analysis reconfiguration in the engine. The supported capacity is
prepared ahead of playback; a window change retains the applied delay while
analysis refills.

Next trace `getStateInformation()` and `setStateInformation()` through
`captureSession`/`applySession` in the processor and @ref JsonSerializer.cpp. Read
`ControlTransaction` and `AtomicSnapshot` alongside
them. A restore publishes requests; the audio owner changes live DSP. Saving
and metadata APIs are off-audio operations, not safe callback utilities.

## Follow A Measurement To The Screen

`TelemetryCollector` produces raw values. The processor publishes a coherent
frame. `EditorTelemetryPresenter` formats and smooths it; components render the
result. The UI never owns the estimator or filter state.

@ref PluginEditor.cpp composes `Header`, `AnalysisPanel`, `OverviewPanel` and
`ChannelTable`, whose rows are `ChannelRow` objects. Bindings, presets, help,
theme and drawing live in purpose-specific objects. For application-only
behavior, continue into `StandaloneApp.cpp`, `standalone/Window.cpp` and the
[Standalone Shell](standalone-architecture.md) notes.

## Read Tests Alongside Code

Start with `EngineTests` for the headless contract and `ModuleBehaviorTests` for
individual correction stages. `PluginProcessorTest` contains the acoustic
scenarios. `ReliabilityTests` covers concurrent state, allocations and host-like
lifecycle sequences; `StandaloneTests` covers shell behavior and lifetime.

The handbook maps all ten macOS CTest suites, build targets and release scripts.
The benchmark is separate from CTest: behavior passing and meeting an audio
deadline are different questions.
