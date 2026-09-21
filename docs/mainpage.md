# DidiCompensator Docs

DidiCompensator is a delay-alignment plugin for lav / boom dialogue tracks.

This documentation is meant to help with code reading, not to repeat every line
of implementation detail.

## Start Here

If you are reading the code for the first time, use this order:

1. `didi_compensator::AudioPluginAudioProcessor`
2. `didi_compensator::dsp::CrossCorrelator`
3. `didi_compensator::core::RingBuffer`
4. `didi_compensator::dsp::PhaseAssist`
5. `didi_compensator::dsp::AdaptiveFirFilter`
6. `didi_compensator::AudioPluginAudioProcessorEditor`
7. `didi_compensator::JsonSerializer`

For UI terminology, see @ref md_docs_2ui-glossary.

## Processing Pipeline

At a high level the processor does this:

1. Collect an analysis window for each active input path.
2. Estimate relative lag with GCC-PHAT.
3. Convert the lag estimate into per-channel target delays.
4. Slew applied delay toward the target through the delay ring buffer.
5. Optionally run `PhaseAssist` on non-reference channels.
6. Optionally run `AdaptiveFirFilter` on the current focus channel.
7. Apply manual polarity inversion.
8. Publish UI telemetry such as lag, confidence, correlation, skew, and added delay.

## Main Modules

- `AudioPluginAudioProcessor`: host entry point, DSP orchestration, parameter handling, and published UI state.
- `CrossCorrelator`: lag estimation, confidence / coherence tracking, low-signal hold and release, and polarity hinting.
- `RingBuffer`: delay-line storage and interpolated reads for fractional delay.
- `PhaseAssist`: conservative all-pass phase correction after delay alignment.
- `AdaptiveFirFilter`: optional post-alignment spectral matching that only learns under stable conditions.
- `AudioPluginAudioProcessorEditor`: dashboard-style editor for controls and telemetry.
- `JsonSerializer`: JSON persistence for parameters and compatibility migrations.

## Reliability

Release checks, wrapper validation, installer verification and the pending PACE
sign-off procedure are in [Release Readiness](release-readiness.md).

The test suite includes production-style cases for:

- fixed delay
- moving delay
- level mismatch
- polarity mismatch
- reverb-heavy reflections
- speech gaps
- quad alignment
- conservative Phase Assist behavior
- conservative Adaptive FIR behavior

The most useful entry point for these scenarios is `PluginProcessorTest.cpp`.
