# UI Glossary

This page keeps the on-screen terms short and maps them to what the processor is actually showing.

## Main Controls

- `Enable compensation`: turns the delay-alignment stage on or off.
- `Reference channel`: chooses the timing anchor that the other active channels follow.
- `Analysis window`: sets how many samples the correlator inspects for each lag estimate.
- `Compensation range`: caps how far the plugin is allowed to search for lag.
- `Signal threshold`: minimum input level required before a channel is treated as valid analysis material.
- `Confidence floor`: minimum lag confidence required before a new estimate is accepted.
- `Frame rate`: converts sample and millisecond timing into film frames for display.
- `Phase Assist`: optional post-delay phase shaping stage.
- `Adaptive mode`: `Off`, `Auto`, or `Hold` for the FIR matching stage.
- `Adaptive taps`: FIR filter length.
- `Adaptive mix`: wet / dry blend for the FIR stage.
- `Adaptive strength`: how quickly the FIR stage is allowed to move while learning.

## Alignment Overview

- `Status`: high-level analyzer state such as `Listening`, `Locked`, or `Ambiguous`.
- `Added delay`: total delay currently inserted by the processor.
- `Output skew`: timing difference at the outputs after compensation is applied.
- `Worst correlation (post)`: the weakest active post-processing correlation across the measured channels.
- `Polarity summary`: global summary of inverse-polarity warnings or manual polarity flips.

## Per-Channel Cards

- `Reference path`: the timing anchor channel.
- `Measured path`: a channel being compared against the reference.
- `Target compensation`: ideal delay the analyzer wants on that channel.
- `Applied compensation`: delay currently being applied after smoothing and safety rules.
- `Input`: pre-processing channel level meter.
- `Output`: post-processing channel level meter.
- `Confidence`: strength of the current lag estimate for that channel.
- `Polarity`: inverse-polarity hint or manual invert state.
- `Correlation`: post-processing similarity between the reference and that channel.
- `phi`: manual polarity invert toggle for that channel.

## Optional Stage Readouts

- `Before assist -> After assist`: average correlation before and after `Phase Assist`.
- `Before FIR -> After FIR`: average correlation before and after `Adaptive FIR`.
- `Delta`: the improvement contributed by that stage over the same comparison window.
