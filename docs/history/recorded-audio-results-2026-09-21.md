# Recorded-Audio Results, 2026-09-21

> Snapshot as of 2026-09-21 (local results); not current.
> The test procedure is [Recorded-Audio Regression Tests](../recorded-audio-tests.md).

## Local Results

- All 32 native-rate exact-copy combinations had zero sample residual and zero
  timing jumps after settling. Settling took approximately 93-238 ms.
- Lower gain and manually corrected inverse polarity also had zero residual.
- Reflections, all-pass, coloration and fractional-delay cases passed their
  bounded-error checks. They are not claimed to be sample-identical.
- Moving-path reference error fell from -12.56 dB without lookahead to -24.20 dB
  with 40 ms lookahead, relative to the known correctly timed reference energy.
- All eleven Release suites passed. StandaloneTests needed a rerun with desktop
  access after the sandbox could not see the macOS display. No test was skipped
  or changed to suppress that environmental failure.
- EngineTests and RecordedAudioTests passed under AddressSanitizer; its runtime
  preflight and deliberately faulty control also behaved as expected.

A separate stereo alignment-only timing run at 48 kHz/128 samples had no
deadline misses during startup, steady processing or reconfiguration. This was
one short synthetic benchmark on the development machine, not a new certified
operating boundary. The eight-channel Cascade/192-tap stress benchmark still
overran callbacks at high sample rates. Such CPU overload can cause dropouts
independently of the timing-estimation issue fixed here.

### Follow-up: fractional validation and retiming evidence

The 96 in-range window/rate/floor combinations pass with less than 0.01 sample
drift and residual energy below -100 dB relative to the fixed-delay reference
after acquisition and its crossfade finish. There are no subsequent near-zero
excursions in that matrix. The native-rate 1/2 ms fractional-copy cases improve
from roughly -48/-45 dB residual to -132/-127 dB; their output correlation remains
1 within displayed precision. These numbers concern the test interpolation
model, not every third-party delay effect.

The new processor-level recording case passes for both reference choices and
all twelve delay/lookahead combinations. The different-speaker/bleed regression
now averages about 0.28 post correlation versus 0.19 bypassed, while retaining
the shared bleed timing. Its assertions reject degradation and unstable timing
rather than requiring the old poor result. It still does not reach a strong
same-speaker match.

All eleven Release suites passed after correcting the acquisition marker in
the new test and rerunning the native dialog check with desktop access.
EngineTests, RecordedAudioTests and CrossCorrelatorTests also passed under
AddressSanitizer with no memory-error reports.
No product version or installed plugin was changed during this pass.

### Follow-up: reported 14.291 ms settings

All sixteen delay/block-size combinations pass (165 assertions). For 14.291 ms,
initial settling takes 128-136 ms, maximum subsequent lag error is below
0.000007 samples, and output residual energy is approximately -123 dB relative
to the fixed-delay reference. There are no subsequent zero-lag excursions;
post correlation stays above 0.9999 whenever available. This does not reproduce
the reported REAPER event. A stereo capture immediately before the plugin is
still needed to test the actual pair, rather than the generated delay model.
This follow-up adds a regression case only; it does not change tracking policy.
