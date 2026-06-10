# Reading Guide

## Processor

`AudioPluginAudioProcessor::processBlock()` is the main runtime path.

Things to watch there:

- analysis pipeline reconfiguration
- lag estimation and target delay updates
- delay slewing through the ring buffer
- optional `PhaseAssist`
- optional `AdaptiveFirFilter`
- manual polarity inversion
- UI telemetry publication

## State And UI

The processor keeps one published `UiState` snapshot for the editor. The editor
does not run analysis itself; it only reads this published state and smooths the
presentation for human-readable meters and status text.

## Delay Ownership

The plugin does not "move" audio earlier in time. It delays earlier-arriving
paths so that all active paths line up with the latest detected arrival.

That is why the reference path can still receive applied delay: if another path
arrives later, the reference must be delayed to meet it.

## Focus Channel

In stereo, the focus channel is simply the non-reference channel.

In quad, the processor chooses one measured channel as the current focus for
stages that operate on a single measured path at a time, such as the adaptive
FIR stage.

## Tests

The test suite is split by purpose:

- `CrossCorrelatorTests`: lag-estimation mechanics
- `PluginProcessorTests`: end-to-end processor behavior
- `ModuleBehaviorTests`: smaller DSP and gating rules
- `RingBufferTests`: delay-line mechanics
