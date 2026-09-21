# Lookahead

Unreleased feature, added after 0.6.2. Default: **Off**.

Choose **Off, 5, 10, 20, 40, 80, 120, 160, 250 or 500 ms** in Analysis. The setting is saved in
sessions and presets. Older states open with lookahead off.

## What It Does

The analyzer receives live input while the audio waits in a common buffer.
Delay correction then processes that buffered audio using the newer estimates.
This gives a short shared event, such as a consonant attack or percussion hit,
more time to be aligned before it reaches the output.

This is not a limiter, de-plosive, or transient shaper. It does not reduce peaks,
remove wind noise, or fix a plosive that only one microphone captures. Both
microphones still need related material, enough level, and a detectable delay.

Try 20 ms first, then compare against Off using the same passage. Longer amounts
give more reaction time but add monitoring latency. A short lookahead does not
guarantee that a large analysis window will be ready at the very start of playback.
The analysis window, sample rate, microphone spacing and confidence gates still
matter. Lookahead does not increase the compensation range.

The longer settings are for comparison, not automatically better correction.
The engine uses the latest estimate on buffered audio; it does not keep a
time-stamped history of delay decisions. If microphone spacing changes quickly,
500 ms of preview may apply timing from a different moment and work worse than
a shorter setting. Compare using the actual material.

## Timing And Bypass

- Every output receives the common delay, including channels with Align off.
- Turning compensation off retains lookahead, manual gain and polarity.
- Host bypass retains lookahead but bypasses gain and polarity as well.
- Added delay shows lookahead plus the largest applied alignment delay.
- The per-channel Applied compensation values exclude common lookahead.
- Output skew remains the estimated difference between paths, not total latency.
- Only common lookahead is reported to the DAW for latency compensation. The
  changing, unequal microphone-alignment delays cannot be represented by that
  one host value. Interface buffering is separate again.

At 48 kHz, 20 ms is 960 samples. At other sample rates, the delay is rounded to
the nearest whole sample. Changing the selector starts a 5 ms crossfade between
fixed delay taps; rapid changes wait for the current fade, then apply the latest
selection. This avoids sweeping a delay tap, but a latency change is not a
sample-transparent operation and can still be audible.

**Change lookahead between takes.** Audio responds on the next callback; host
latency notifications are sent by the message thread on a 20 Hz timer, never by
the audio callback. A busy UI or a host that postpones delay-compensation changes
can take longer to catch up. Stop/restart playback if other tracks remain out of
time. Latency is also reported synchronously during preparation, including an
offline render. The selector is deliberately not host-automatable.

## Implementation

`processing::LookaheadBuffer` owns preallocated history and crossfade scratch
space. It sits between the live analyzer and the existing correction chain.
Both the wet path and the compensation-bypass path use the delayed input; there
is no undelayed dry signal mixed against a delayed wet signal.

The tracker retains its last delay through low-level passages, with or without
lookahead. Lock indicators still close when signal is insufficient. Proposed
lag revisions are checked against the existing fit on the overlapping audio;
a strong match is not replaced by worse timing. See
[recorded-audio tests](recorded-audio-tests.md) for the speech regression that
required this behavior. This does not permanently freeze tracking or remove
the normal gates.

Phase Assist and Adaptive FIR remain optional downstream processes. Lookahead
does not add an independent future-analysis pass for either filter.

JSON state version 10 adds `lookaheadIndex`. The product version is unchanged
until the next requested release. Audio history is not saved.

## Checks

The tests cover sample-exact common delay for 2-8 channels at 44.1, 48, 96 and
192 kHz, changing/oversized callbacks, selector transitions, latency reporting,
state migration, host bypass and allocation-free parameter changes. Transient
tests compare waveform mismatch with and without lookahead, check retained
energy, and exercise separated multichannel bursts with changing arrival order.
Another test confirms that a one-mic plosive is not falsely treated as a match.

These are synthetic regression tests, not a guarantee for every recording or
DAW. Check live monitoring, host bypass, playback restart and offline export in
the actual host before using a new lookahead setting on a session.
