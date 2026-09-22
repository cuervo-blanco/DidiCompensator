# Tracking Response

The selector is in **Analysis**, below **Lookahead**, in the standalone and
plugin editors. It changes the acceptance of new timing estimates, not the
audio latency, search range or FIR learning rate. Fast is the default, including
when opening presets from before this parameter existed.

| Mode       | Nominal large-change confirmation | Small-change handling                            |
| ---------- | --------------------------------- | ------------------------------------------------ |
| Ultra Fast | 4 ms                              | More responsive local tracking; no median filter |
| Fast       | 16 ms                             | Previous local tracking speed; no median filter  |
| Medium     | 80 ms                             | Median of 3 recent proposals                     |
| Slow       | 250 ms                            | Median of 5 recent proposals                     |
| Ultra Slow | 500 ms                            | Median of 7 recent proposals                     |

These are evidence times, not guaranteed acquisition times. The large-change
column applies to jumps over 96 samples. Jumps of 7-24 samples use one third
of that time; 25-96 samples use two thirds. At least two observations are
required. The analysis window, callback cadence, evidence quality and output
crossfade add their own response time. Changes of up to 6 samples use the local
tracking path; slower modes remove isolated outliers without requiring a moving
microphone to stop before it can be followed. Initial acquisition is separate:
there is no established timing to preserve until the first valid estimate.

**Ultra Fast can cause audible retiming.** It retains waveform validation but
has less protection against brief misleading estimates. Slower modes resist
false changes better, but can leave temporary misalignment when microphones
really move. Start with Fast or Medium and compare using the actual material.

## Memory Rules

`CrossCorrelator` owns the accepted lag and one `LagTrackingMemory` per path.
These objects are allocated in `prepare`, then updated only by the audio thread.

- Silence and unsupported estimates retain accepted timing but clear pending
  proposals. Interrupted evidence cannot count toward a later lock. If peak
  contrast becomes ambiguous, a pending proposal may still be confirmed by a
  near-exact match against the current overlapping samples, provided the old
  timing is clearly worse. That is new waveform evidence, not stale votes.
- A proposal needs a waveform match. An equally strong periodic peak is not
  sufficient reason to replace a convincing established lag.
- Stable proposals are compared with their original anchor. A consistent
  trajectory can continue beyond that tolerance, so moving paths can qualify.
- Confidence-floor, threshold and response-mode changes discard pending
  evidence without sending known delay to zero. Explicit reset, reference and
  layout changes still invalidate the old timing relationship.
- Slow modes use bounded median history for small changes. This is candidate
  filtering, not averaging the audio between a good delay and an outlier.

Memory is local to the running analysis. It is not AI, a recorded voice model or
a delay blindly reused in a different session. The **selected response mode**
is saved in JSON schema 11 and exposed as host parameter `trackingResponse`.
Old states default to index 1 (Fast); existing parameter IDs/order are retained.

## Tests

`TrackingResponseTest.cpp` checks confirmation time across four sample rates and
four block sizes, interruption/trajectory handling, local outlier rejection and
real sustained changes to and from zero delay. Correlator tests check that gaps,
held estimates and gate changes cannot bypass confirmation. Host tests check
the visible selector, warning, state round trips and legacy defaults. The heap
monitor exercises mode changes during processing. The recorded-voice case runs
the reported 14.291 ms settings and three control delays through all five modes.

These tests do not establish that the remaining REAPER-specific event is fixed.
An actual stereo input capture is still needed to reproduce that event.
