# Recorded-Audio Regression Tests

`RecordedAudioTests` runs the engine on the supplied 20-second voice recording.
It uses the actual PCM samples, not a synthesized speech substitute. Test setup
creates additional paths; it does not modify the original file.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target RecordedAudioTests --parallel 4
ctest --test-dir build -R '^RecordedAudioTests$' --output-on-failure
```

To retain callback-level traces and the test summary:

```sh
mkdir -p build/recorded-audio/report
DIDI_VOICE_REPORT_DIR=build/recorded-audio/report \
  build/test/RecordedAudioTests/RecordedAudioTests \
  > build/recorded-audio/report/results.txt 2>&1
```

CSV files contain input time, estimated lag, target/applied delay, confidence,
level and post correlation. File I/O occurs in the test harness, not in the
audio callback. The tests do not require a DAW or audio device.

## Reproduced Failure

A windowed PHAT peak could move on a consonant even though microphone timing
had not changed. At long delays, more of the two analysis windows contains
different syllables. The dominant-frequency fallback can also suggest a
different cycle of a voiced sound.

There was a separate low-level problem: after a brief hold the tracker cleared
a known delay to zero. A pause or quiet syllable caused retiming, followed by
reacquisition. Extra lookahead could reduce some errors without fixing the cause.

The original 1 ms test produced a 0.119 full-scale peak error near 7.05 seconds,
while correlation stayed close to one. The 40 ms case produced errors exceeding
1.0 full scale. These are residuals against correctly delayed audio, not the
signal's peak level.

The tracker now checks proposed changes against unwindowed overlapping audio.
It does not replace a strong existing fit with a poorer one. An integer PHAT
candidate is kept integer only when the waveforms match to numerical precision;
arbitrary fractional delays are not rounded. Silence withdraws lock indicators
but retains delay. On return, local-search bias is relaxed so movement can be
reacquired without first sending compensation to zero. Explicit resets and
channel/reference changes still reset tracking.

Fractional comparisons now delay the earlier waveform, as the output stage
does. Advancing an already interpolated delayed copy blurred it a second time
and biased validation. A bounded, allocation-free two-tap fit refines a PHAT
candidate only when the overlapping audio matches that model to near-numerical
precision; it does not try to fit arbitrary microphone coloration. Large
retiming proposals also need at least 0.5 absolute waveform correlation before
they can accumulate confirmations. Otherwise the previous timing is held.

## Measurements

The exact-copy matrix covers 0, 1, 2, 5, 10, 20, 30 and 40 ms, with Off/40 ms
lookahead and -34/-80 dBFS thresholds. Delays are rounded to whole samples for
this matrix. Both outputs are compared with a known fixed-delay reference
after correct alignment settles. Settling must occur within 0.5 seconds, and
its measured time is printed.

Assertions cover residual energy, peak residual, the derivative of the summed
output's residual, lag error, finite samples and unexpected timing jumps. This
is stricter than averaged correlation. Startup is separate: without prior
audio, the analyzer cannot know the correct lag immediately.

Other cases exercise lower gain, inverted polarity with manual correction,
early reflections, all-pass phase change, low-pass coloration, fractional delay
and continuously moving delay. The moving test compares Off with 40 ms
lookahead. A five-second problem excerpt is also tested at 44.1/48/96/192 kHz
using stereo, quad and eight-channel layouts, different block sizes, and early
and late references. This is a selected matrix, not every possible combination.
This excerpt can take longer to acquire at 192 kHz with eight channels; it
allows up to one second for initial settling, then applies the same stringent
residual limit. Acquisition time is not counted as clean aligned playback.

For altered microphones, residual against an unchanged reference measures
timing-induced changes on that reference; it does not mean the two microphones
should become identical. Phase Assist/FIR are off here to isolate alignment.
Their existing behavioral and processor tests remain separate checks.

The extended matrix covers all four window sizes at 44.1/48 kHz, floors of
0/10/50%, and integer/fractional delays at 25% and 95% of the search range.
Once aligned, it checks every callback for a zero-lag excursion, timing drift
and waveform error. High floors can delay initial acquisition significantly:
the 512-sample/50% case near the range limit took about 8.8 seconds at 48 kHz
in the initial run. A floor is a rejection setting, not an acquisition-time
guarantee. The lower-floor cases must acquire within one second.

Separate cases cover exact fractional millisecond delays at 44.1 kHz with a
0% floor, edited silent gaps, and quiet uncorrelated noise. A processor-level
test uses the same WAV through host parameters with either reference channel,
variable 16-511 sample callbacks, and Off/500 ms lookahead. It compares actual
output samples, including delayed tail samples, not only displayed correlation.

A reported-settings case uses 44.1 kHz, a 4096-sample window, 80 ms lookahead,
channel 1 as reference, a 17% confidence floor and a -59.5 dBFS threshold.
It covers 14.291, 10.921, 16.253 and 0.771 ms at 64/128/256/512-sample block
sizes. Fractional delays use linear interpolation; Phase Assist and FIR are off.
After initial settling it checks lag, post correlation, both output waveforms
and discontinuities in the summed output's residual, including the delayed tail.
With `DIDI_VOICE_REPORT_DIR` set, `reported-*.csv` files record each callback.

## Limits

One recording cannot establish artifact-free behavior for all material.
Reverb, coloration, unrelated speakers and movement have different achievable
accuracy. Recheck this file in REAPER with the newly built binary, first with
Phase Assist/FIR off, and compare against a fixed-delay reference.

The search range remains half the analysis window. With 4096 samples it is
about 46.4 ms at 44.1 kHz, 42.7 ms at 48 kHz, 21.3 ms at 96 kHz and 10.7 ms at
192 kHz. High-rate tests stay within range. Beyond it, alignment cannot be
guaranteed; lookahead does not expand the range. At 44.1 kHz:

| Window       | Maximum relative delay |
| ------------ | ---------------------- |
| 512 samples  | 5.80 ms                |
| 1024 samples | 11.61 ms               |
| 2048 samples | 23.22 ms               |
| 4096 samples | 46.44 ms               |

The confidence display is primarily contrast between correlation-curve peaks,
not a probability of correct timing. A 60% peak-contrast score means the next
competing peak has about 40% of the winning peak's strength. Tracking/hold
logic also affects the reported value. Perfect output correlation does not
require 100% estimator confidence. Setting the floor to zero admits more
ambiguous proposals; it does not make the estimator more certain.

The reported REAPER excursion to approximately -0.47 post correlation has not
yet been reproduced with the exact delayed-copy setup in these tests. Do not
treat their success as proof that every DAW routing/delay implementation is
covered. If it persists in the rebuilt plugin, retain a two-channel render of
the signals immediately before this plugin, plus settings and a timestamp.
That captures the actual input pair rather than inferring it from the mono file.

Dated results from 2026-09-21 are in
[the results snapshot](history/recorded-audio-results-2026-09-21.md).
