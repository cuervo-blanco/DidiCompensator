# Processing Budget

[Recorded M1 Max results](history/performance-results.md) (0.5.15 snapshot) include the full grid and raw CSVs.

## Run the Matrix

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDIDICOMPENSATOR_BUILD_BENCHMARK=ON
cmake --build build --parallel 4 --target CallbackBenchmark
build/test/PerformanceTests/CallbackBenchmark --csv build/performance-full.csv
build/test/PerformanceTests/CallbackBenchmark --phase-skew --csv build/performance-phase.csv
build/test/PerformanceTests/CallbackBenchmark --alignment-only --csv build/performance-alignment.csv
```

Do not run compilers, other benchmarks, or sanitizer tests at the same time.
The optional benchmark refuses instrumented or non-Release configurations.
It is separate from CTest, whose assertions must not depend on machine speed.

Options: `--channels 2..8` (default 8), `--callbacks N` (default 10000, minimum
1000), `--repeats N` (default 3), `--alignment-only`, `--phase-skew`, and required `--csv PATH`.
For a focused follow-up use `--rate 44100|48000|96000|192000` and/or
`--buffer 16..2048`; without these overrides the full 20-cell grid runs.
The output directory must already exist. Use a fresh output filename to keep
earlier measurements. A final `# complete` marks a finished, validated run.

Every run covers 44.1/48/96/192 kHz and 16/32/64/128/256 samples, in a seeded
shuffled order. Each repeat creates a fresh processor and measures:

1. Startup: the first half-second of audio, including initial lock acquisition.
2. Steady: the requested number of callbacks after startup.
3. Reconfigure: one second of audio, changing reference, analysis window, FIR
   taps and channel gain four times, without stopping processing.

The full profile uses a 4096-sample window, Cascade Phase Assist on all measured
paths, FIR Auto with 192 taps, and full mix/strength. Reconfiguration alternates
2048/4096 windows and 96/192 taps. Alignment-only keeps Phase Assist and FIR off.
The input is a deterministic shared broadband source with 11-sample delay steps
and mild microphone coloration. It keeps the estimator and FIR learning busy;
it is not a collection of every possible acoustic worst case. Phase Assist
continues candidate searches even when no correction improves this signal.
The additional `--phase-skew` fixture mixes in a 1.5 kHz tone, offset by 0.40
radians on the reference. That run also requires Phase Assist to engage during
steady playback, exercising correction as well as searching.

The benchmark rejects non-finite output and requires every steady callback to
have all measured paths locked, residual skew and known-lag error below 0.5
samples, and at least some FIR learning in the full profile. The CSV records
lock, learning and active phase-correction counts rather than assuming that an
enabled setting implies actual work.

## Reading Results

The measured interval is the complete `AudioProcessor::processBlock`, including
parameter capture, DSP and telemetry publication. Input generation, buffer
allocation, telemetry reads, validation and CSV writing are outside the interval.

Wall time includes preemption. Thread CPU time helps distinguish processing
cost from scheduling delays, but cannot prove the cause of an individual spike.
Both retain all samples. Clock overhead is recorded, not subtracted. Percentiles
use the nearest-rank convention; means, p99, p99.9, maximum, and deadline-miss
counts are written separately for each phase/repeat. Do not average percentiles
across runs; use the worst reported tail when choosing a conservative boundary.

The callback deadline is `buffer / sample_rate`. Classification is deliberately
conservative:

| Result              | Meaning                                                                   |
| ------------------- | ------------------------------------------------------------------------- |
| `cpu_overrun`       | At least one measured CPU duration exceeded the entire callback budget.   |
| `wall_overrun`      | Wall deadline misses occurred, even though CPU time stayed within budget. |
| `limited_headroom`  | No misses, but wall p99.9 exceeded 70% of the budget.                     |
| `measured_headroom` | No observed misses and wall p99.9 used at most 70% of the budget.         |

This is an empirical envelope for one instance on the recorded machine. It is
not a hard real-time guarantee or a certified minimum DAW buffer. The loop is
unpaced, with no device, host wrapper or visible editor. Host wake-up deadlines,
thermal conditions, efficiency-core scheduling, other plugins, and more
instances can move the boundary. Zero misses in a finite test is not proof
that the next callback will meet its deadline.

The existing headless engine microbenchmark remains available for comparison:

```sh
DIDI_BENCHMARK=1 build/test/EngineTests/EngineTests --test-case='eight-channel*'
```

Use the full processor matrix, not this microbenchmark, for the operating-envelope
report. Keep the [DAW checklist](host-validation.md#daw-checklist) as a separate
release requirement.
