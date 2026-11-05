# Local Performance Results: 2026-09-21

> Snapshot as of 2026-09-21, version 0.5.15, commit `40ab868`; not current.

Apple M1 Max, 10 cores, 32 GB RAM, macOS 26.5.1. Release build with Apple Clang
17, product 0.5.15, processing code at `40ab868`. Benchmark/tooling changes were
not yet committed. No concurrent builds or test runs; normal desktop applications
remained open. This is not a real-time-priority DAW callback.

## Full Processing

Eight channels, 4096-sample window, Cascade, FIR Auto/192 taps, full mix and
strength. Two inputs: colored broadband and broadband plus a phase-skewed tone.
Each input covers the 20-cell grid three times, with startup, 10000 steady
callbacks, and live reconfiguration per cell. Total: 1,614,342 callbacks.

All 1,200,000 steady callbacks had every measured path locked and FIR learning.
Phase correction was active on all 600,000 steady callbacks in the phase-skew
fixture. Worst known-lag error was 0.0242 samples; reported delay-compensation
residual was below 0.00001 samples. Timing failures did not become incorrect numerical output in
this unpaced test; a real device cannot wait for a late callback.

The CPU tail below is the **worst per-phase/per-repeat p99.9**, expressed as a
percentage of the buffer deadline. Miss counts include startup and changes,
summed across both fixtures and all repeats. CPU and wall misses overlap; do
not add them together.

| Rate     | Buffer | CPU p99.9 / budget | CPU misses | Wall misses | Callbacks |
| -------- | -----: | -----------------: | ---------: | ----------: | --------: |
| 44.1 kHz |     16 |             160.7% |         33 |         188 |     84822 |
| 44.1 kHz |     32 |              44.1% |          0 |          16 |     72420 |
| 44.1 kHz |     64 |              54.6% |          0 |           8 |     66210 |
| 44.1 kHz |    128 |              31.6% |          0 |          16 |     63114 |
| 44.1 kHz |    256 |              25.5% |          0 |           7 |     61566 |
| 48 kHz   |     16 |             165.3% |         21 |          90 |     87000 |
| 48 kHz   |     32 |              48.9% |          0 |          17 |     73500 |
| 48 kHz   |     64 |              36.9% |          0 |           7 |     66750 |
| 48 kHz   |    128 |              76.8% |          0 |          50 |     63384 |
| 48 kHz   |    256 |              33.4% |          0 |           5 |     61692 |
| 96 kHz   |     16 |             162.5% |      22831 |       22871 |    114000 |
| 96 kHz   |     32 |              89.2% |          2 |         145 |     87000 |
| 96 kHz   |     64 |              51.7% |          1 |           8 |     73500 |
| 96 kHz   |    128 |              46.3% |          0 |          51 |     66750 |
| 96 kHz   |    256 |              88.9% |          0 |         205 |     63384 |
| 192 kHz  |     16 |             318.3% |      20242 |       20260 |    168000 |
| 192 kHz  |     32 |             173.5% |      23416 |       23443 |    114000 |
| 192 kHz  |     64 |             226.9% |        203 |        1004 |     87000 |
| 192 kHz  |    128 |             144.6% |        553 |         745 |     73500 |
| 192 kHz  |    256 |             110.1% |         26 |          62 |     66750 |

The minimum tested buffers with no **CPU** overruns across both inputs were
32 at 44.1/48 kHz and 128 at 96 kHz. No setting up to 256 samples cleared that
bar at 192 kHz. None of the combined cells was completely wall-overrun-free.
That distinction matters: these are compute-budget observations, not certified
safe host settings. Scheduling outliers also make wall results non-monotonic.

Raw measurements:
[broadband](../performance-data/2026-09-21-m1-max-broadband.csv),
[phase skew](../performance-data/2026-09-21-m1-max-phase.csv).
See [methodology and reproduction commands](../performance.md).

## Larger 192 kHz Buffers

The phase-skewed profile was also measured at 512 samples, three repeats,
31,692 callbacks. It still had 92 CPU overruns and 162 wall overruns. The worst
CPU p99.9 was 2.878 ms against a 2.667 ms deadline. One repeat had no misses;
another failed. A single clean run would have given the wrong conclusion.
[Raw 512-sample measurements](../performance-data/2026-09-21-m1-max-phase-512.csv).

At 1024 samples, 30,846 callbacks had **zero CPU overruns**, but four wall
overruns. Worst CPU p99.9 was 2.396 ms against a 5.333 ms deadline. Maximum CPU
time was 5.298 ms, leaving almost no reserve in that single worst observation.
The largest wall stall was 89.510 ms with substantially less CPU time; this
normal-priority desktop loop cannot establish real device deadline safety.
[Raw 1024-sample measurements](../performance-data/2026-09-21-m1-max-phase-1024.csv).

For maximum correction settings on this machine, the first **tested** CPU-overrun-free
points were therefore 32/32/128/1024 samples at 44.1/48/96/192 kHz. Intermediate
buffer sizes were not tested. These are starting points for host validation,
not recommended universal minimums. In particular, 192 kHz still needs either
more processing headroom or a less expensive configuration before production sign-off.

## Alignment Only

With both optional correction stages off, the same 20-cell grid and three
repeats measured another 807,171 callbacks. CPU overruns remained at 48 kHz/16,
96 kHz/16 and 32, and 192 kHz/16 and 32. None were seen at 44.1 kHz, or from
64 samples upward at 96/192 kHz. At 192 kHz/64 the worst CPU p99.9 still used
77.9% of the budget; 128 samples used 40.5%.

Turning off the correction stages helps, but does not remove the FFT-pair
cost in the estimator. Smaller-buffer support should address those bounded
bursts as well as correction-stage cost, rather than hiding deadline misses
or silently reducing analysis quality.
[Raw alignment-only measurements](../performance-data/2026-09-21-m1-max-alignment.csv).

All recorded profiles total **2,484,051 callbacks**. Re-run them on the intended
release machine, then use the DAW overload counter with actual device scheduling,
several instances, editor activity, automation and real recordings. No configuration
in this report is a hard real-time guarantee.

## Release-Readiness Follow-up

A second pass used the current build at `a390628` with uncommitted release-tooling
changes, on the same M1 Max. It measured selected larger buffers, not a new full
boundary search. No builds or validators ran concurrently; ordinary desktop
activity remained present. Both fixtures ran three repeats each with 10000 steady
callbacks, startup and reconfiguration. This adds **188,460 callbacks**.

| Rate    | Buffer | CPU misses | Wall misses | Worst CPU maximum / budget | Callbacks |
| ------- | -----: | ---------: | ----------: | -------------------------: | --------: |
| 48 kHz  |    128 |          0 |           9 |                      72.7% |    63,384 |
| 96 kHz  |    256 |          0 |          14 |                      83.8% |    63,384 |
| 192 kHz |   1024 |          0 |          16 |                      98.4% |    61,692 |

All three cells classify as `needs_host_validation`. At 192 kHz, the worst
per-phase/per-repeat wall p99.9 exceeded the deadline even with a 1024-sample
buffer. This is not enough headroom to declare maximum correction reliable in a
production DAW. The unit-test successes and numerical alignment checks do not
erase timing failures.

Raw data: [48 kHz broadband](../performance-data/2026-09-21-current-48k-128-broadband.csv),
[48 kHz phase](../performance-data/2026-09-21-current-48k-128-phase.csv),
[96 kHz broadband](../performance-data/2026-09-21-current-96k-256-broadband.csv),
[96 kHz phase](../performance-data/2026-09-21-current-96k-256-phase.csv),
[192 kHz broadband](../performance-data/2026-09-21-current-192k-1024-broadband.csv),
[192 kHz phase](../performance-data/2026-09-21-current-192k-1024-phase.csv).
