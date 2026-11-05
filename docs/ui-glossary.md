# UI Glossary

This page maps on-screen terms to current processing behavior. For measurement
points and limits, see [Processing Architecture](processing-architecture.md);
the correlation readout formula and its silence contract are in
`plugin/include/DidiCompensator/dsp/NormalizedCorrelation.h`.

## Main Controls

- `Enable compensation`: blends correction on or off; manual gain and polarity remain active.
- `Reference channel`: chooses the timing anchor that the other active channels follow.
- `Analysis window`: sets how many samples the correlator inspects for each lag estimate.
- `Lookahead`: optional common delay before correction; the analyzer reads undelayed input. Changes add real latency, including with compensation off.
- `Compensation range`: readout of the limit derived from the analysis window, not an independent control.
- `Signal threshold`: minimum input RMS level, expressed in dBFS, for analysis.
- `Confidence floor`: minimum lag confidence required before a new estimate is accepted.
- `Tracking response`: how conservatively new delays replace established timing. Five levels from Ultra Fast to Ultra Slow; no added audio latency. See [tracking response](tracking-response.md).
- `Frame rate`: converts sample and millisecond timing into film frames for display.
- `Phase Assist`: optional post-delay phase shaping stage.
- `Adaptive mode`: `Off`, `Auto`, or `Hold` for the FIR matching stage.
- `Adaptive taps`: FIR filter length.
- `Adaptive mix`: wet / dry blend for the FIR stage.
- `Adaptive strength`: adjusts FIR learning rate, warmup and allowed correction size.

## Alignment Overview

- `Status`: high-level analyzer state such as `Listening`, `Locked`, or `Ambiguous`.
- `Added delay`: lookahead plus the largest applied alignment delay, not total interface/DAW latency.
- `Output skew`: estimated remaining arrival spread from tracked lags plus applied delays.
- `Overall correlation (post)`: confidence-weighted mean of available enabled measured-to-reference output correlations.
- `Weakest path`: the lowest available signed post correlation, with its channel name.
- `Polarity summary`: global summary of inverse-polarity warnings or manual polarity flips.

## Channel Rows

- `Reference path`: the timing anchor channel.
- `Measured path`: a channel being compared against the reference.
- `Align`: enables correction for that channel; does not mute it or bypass manual gain/polarity.
- `Gain (post)`: output gain after correction.
- `Target compensation`: ideal delay the analyzer wants on that channel.
- `Applied compensation`: delay currently being applied after smoothing and safety rules.
- `Input`: pre-processing RMS level meter with a separate peak clip indicator.
- `Output`: post-processing RMS level meter with a separate peak clip indicator.
- `Confidence`: strength of the current lag estimate for that channel.
- `Polarity`: inverse-polarity hint or manual invert state.
- `Correlation`: post-processing similarity between the reference and that channel.
- `phi`: manual polarity invert toggle for that channel.

## Optional Stage Readouts

- `Before assist -> After assist`: mean stage-local signed correlation over enabled measured paths, including inactive stage readings.
- `Before FIR -> After FIR`: signed correlation before and after the selected FIR pair's wet mix, not readiness or an all-channel mean.
- `Delta`: after minus before, in correlation units, not dB or a learning percentage.

Stage-local comparisons precede manual polarity and post gain. Overall post
correlation follows them. Auto readiness is a safety warmup, not a guarantee of
completed learning or audible improvement; Hold stops new coefficient learning.
