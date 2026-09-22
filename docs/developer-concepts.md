# Start Here: Audio And Object Concepts

[Docs home](mainpage.md) | [Developer handbook](developer-handbook.md) | [Site tooling](documentation-site.md)

This is the short route into the [Developer Handbook](developer-handbook.md).
The examples are deliberately small. They explain the vocabulary used by the
code, not a simplified replacement for its implementation.

[TOC]

## 1. What Arrives At A Plugin?

One callback supplies a **block**: a small stretch of samples for each channel.
The host decides when to call; the processor must finish before the next block
is needed during real-time playback.

| Term        | Picture it as                             | In this project                                           |
| ----------- | ----------------------------------------- | --------------------------------------------------------- |
| Sample      | One amplitude at one instant              | A `float`; 0 is silence, +1/-1 is nominal full scale      |
| Channel     | One row of amplitudes                     | One microphone path, not necessarily a left/right speaker |
| Block       | A short table of channels by time         | A borrowed `juce::AudioBuffer<float>`                     |
| Sample rate | The spacing between columns of that table | 48,000 samples each second at 48 kHz                      |
| Callback    | A request to process the next table       | `AudioPluginAudioProcessor::processBlock()`               |
| History     | Earlier columns retained for later use    | Analysis, lookahead and delay buffers                     |

At 48 kHz, a 128-sample block represents `128 / 48000 = 2.67 ms`. That is the
nominal callback budget, not a guaranteed amount of free CPU time. Other plugins,
the host, scheduling and device work also need resources.

Here is a toy eight-sample input. The single pulse in channel 2 arrives two
samples later. Real speech has many overlapping features instead of one pulse.

| Path / sample index    |   0 |     1 |   2 |     3 |   4 |   5 |   6 |   7 |
| ---------------------- | --: | ----: | --: | ----: | --: | --: | --: | --: |
| Reference input        |   0 | **1** |   0 |     0 |   0 |   0 |   0 |   0 |
| Measured input         |   0 |     0 |   0 | **1** |   0 |   0 |   0 |   0 |
| Reference delayed by 2 |   0 |     0 |   0 | **1** |   0 |   0 |   0 |   0 |
| Measured delayed by 0  |   0 |     0 |   0 | **1** |   0 |   0 |   0 |   0 |

The reference is a **measurement origin**, not a channel promised to remain
undelayed. This causal processor waits for late arrivals; it cannot output a
sample that has not arrived yet. A fractional delay reads between stored samples.

## 2. Three Different Time Controls

| Control           | What it changes                                                           | What it does not change                                   |
| ----------------- | ------------------------------------------------------------------------- | --------------------------------------------------------- |
| Analysis window   | How much recent audio is compared; also the supported lag range           | It is not a fixed output delay equal to the window length |
| Lookahead         | How long all output waits while the analyzer sees current input           | It does not expand the lag search range                   |
| Tracking response | How much supporting evidence a change needs before replacing known timing | It does not add a separate output buffer or host latency  |

Think of these as **the length of the observation**, **the audio waiting room**,
and **the decision policy**. They are independent settings with interacting
consequences: Slow tracking can outlast a short lookahead, and a large lookahead
can apply a newer estimate to audio from an earlier microphone position.

At 48 kHz, suppose channel 2 is 10 ms late and lookahead is 20 ms:

| Stage                                                   | Reference path | Measured path | Difference in arrival |
| ------------------------------------------------------- | -------------: | ------------: | --------------------: |
| At the input                                            |           0 ms |        +10 ms |                 10 ms |
| Common lookahead                                        |         +20 ms |        +20 ms |           Still 10 ms |
| Per-path compensation                                   |         +10 ms |         +0 ms |   0 ms after settling |
| Final event position relative to the original reference |          30 ms |         30 ms |               Aligned |

The host is told about the **20 ms common lookahead**, not an assumption that
every path has the same 30 ms added delay. See the handbook's measurement table
for Added delay versus Output skew.

## 3. A Class Is Not A Thread

@dotfile product-boundaries.dot "Product boundaries: two hosts, one processor and engine"

The arrows above describe relationships, not simultaneous execution. The engine
is an object called by the audio owner, not a background thread. The editor is
another object, normally running its callbacks on the JUCE message thread.

| Relationship | Meaning                                       | Example                                     | Consequence                                                      |
| ------------ | --------------------------------------------- | ------------------------------------------- | ---------------------------------------------------------------- |
| Owns         | Responsible for the object's lifetime         | Processor owns engine                       | Destroying the owner destroys this state                         |
| Borrows      | May use an object owned elsewhere             | Editor borrows processor                    | The borrower must stop using it before destruction               |
| Copies       | Transfers independent values                  | `Settings` passed into the engine           | No widget or parameter pointer needs to cross into DSP           |
| Publishes    | Makes a bounded snapshot available to readers | Processor publishes `UiState`               | UI may display an older complete frame instead of blocking audio |
| Requests     | Asks the owner to perform a change            | Preset restore publishes a reset generation | The caller does not clear live filter memory itself              |

`const` alone does not make shared state thread-safe. A reference can still point
to memory that another thread is changing. Copying a published snapshot is a
different contract from borrowing the engine's live telemetry reference.

## 4. From A Knob To Sound

Follow a post-gain change. The exact widget is not important; the boundaries are.

| Step | Object / location           | Value or operation                           | Who may access it?                            |
| ---: | --------------------------- | -------------------------------------------- | --------------------------------------------- |
|    1 | Channel control             | User selects -6 dB                           | Message thread                                |
|    2 | `ParameterBindings` / APVTS | Attachment updates `channelNPostGainDb`      | Host parameter API; automation can also write |
|    3 | `captureSettings()`         | Copy plain dB value into `Settings::gainDb`  | Audio callback, bounded capture               |
|    4 | `OutputStage`               | Convert dB to amplitude and smooth toward it | Audio owner only                              |
|    5 | `TelemetryCollector`        | Measure processed output                     | Audio owner only                              |
|    6 | Processor / presenter       | Publish, copy, smooth for display            | Audio publishes; message thread reads         |

Plain dB, normalized host values and sample amplitude are **different units**.
For -6 dB, the amplitude multiplier is approximately 0.501, not -6 and not the
host's normalized slider position. UI meter smoothing changes only the drawing.

## 5. What Does A Good Measurement Mean?

| Quantity    | Question it answers                                                     | Example reading                        | Do not infer                                              |
| ----------- | ----------------------------------------------------------------------- | -------------------------------------- | --------------------------------------------------------- |
| Lag         | Where does a shared feature arrive relative to the reference?           | +14.29 ms                              | Which microphone sounds better                            |
| Confidence  | How distinct is the chosen timing peak from alternatives?               | 60%                                    | A 60% statistical chance of correctness                   |
| Coherence   | Which frequency regions behave consistently across recent observations? | An internal score used by safety gates | That two different speakers have become the same source   |
| Correlation | How similar are the samples at this measurement point?                  | 0.97 before, 0.98 after                | That 1% of noise was removed, or learning is 98% complete |
| RMS level   | How much average signal energy is present?                              | -24 dBFS                               | That there were no instantaneous clipped peaks            |

A periodic voiced syllable can produce several convincing timing peaks. That
is why a peak finder alone is insufficient. The tracker also asks whether a new
proposal fits the current waveform and remains supported over time.

## 6. What Kind Of Memory?

The following is an **illustrative decision trace**, not a captured test result.
Assume an established lag of 630 samples and Medium's 80 ms large-change policy.
Each row supplies 20 ms of new evidence. All accepted candidates must still pass
the waveform checks; real analysis cadence depends on callbacks and scheduling.

| Observation                       |  Proposal | Decision                                    | Accepted lag | Pending evidence         |
| --------------------------------- | --------: | ------------------------------------------- | -----------: | ------------------------ |
| Good steady material              |       630 | Keep current timing                         |          630 | None                     |
| Misleading isolated peak          |         0 | Reject worse fit                            |          630 | None                     |
| Brief silence                     |      None | Withdraw confidence; retain timing          |          630 | Cleared                  |
| Real position change begins       |       740 | Start supported proposal                    |          630 | 20 ms                    |
| Same change continues             |       741 | Same cluster                                |          630 | 40 ms                    |
| Speech gap interrupts it          |      None | Discard proposal, not accepted lag          |          630 | Cleared                  |
| Supported change resumes          |       740 | Start again; do not reuse the earlier 40 ms |          630 | 20 ms                    |
| Three more supported observations | About 740 | Reach confirmation duration                 |    About 740 | Cleared after acceptance |

A consistent movement can also qualify without being perfectly stationary.
Small changes use a separate local/median policy. This is short-term numerical
history, **not AI, stored speech, or a lag loaded from yesterday's session**.
See [Tracking Response](tracking-response.md) for the exact five profiles.

## 7. Three Corrections, Three Jobs

| Stage              | Tiny conceptual model                                                        | Useful for                                     | Cannot promise                                                                            |
| ------------------ | ---------------------------------------------------------------------------- | ---------------------------------------------- | ----------------------------------------------------------------------------------------- |
| Delay compensation | Read an earlier sample from history                                          | Different arrival times                        | Identical microphone tone or room sound                                                   |
| Phase Assist       | Rotate phase differently at different frequencies with all-pass sections     | Some residual phase mismatch after alignment   | Arbitrary room inversion or magnitude EQ                                                  |
| Adaptive FIR       | Weighted sum of present/past measured samples, learned against the reference | Some repeatable linear spectral/phase mismatch | Source separation, unlimited reverb removal or an audible improvement on identical copies |

For FIR, `[1, 0, 0, ...]` means “use the current measured sample unchanged.”
Changing the weights changes that microphone's response. The reference is a
learning target; it is not copied into the measured channel. More taps mean more
history and more work, not an automatic quality upgrade.

## 8. A Build Is Also A Pipeline

| Verb           | Input                               | Output                         | A success here does not prove                 |
| -------------- | ----------------------------------- | ------------------------------ | --------------------------------------------- |
| Configure      | CMake rules, compiler, dependencies | Build rules / cache            | The source compiles                           |
| Compile        | C++ / Objective-C++ source          | Object files                   | Symbols can be linked                         |
| Link           | Objects and libraries               | App, plugin and test binaries  | Tests or hosts accept them                    |
| Test           | Binaries plus fixtures              | Assertions / reports           | Every DAW/device combination is safe          |
| Package        | Existing built bundles              | `.pkg` installer               | The bundles were rebuilt or installed         |
| Install / scan | Package or plugin bundle            | A host-loadable installed copy | The host discarded an already loaded old copy |

The generated developer website is another output, not part of the DSP build.
Editing Markdown and building `docs` will not update the bundled user guide or
replace a plugin installed in `/Library/Audio/Plug-Ins`.

## Continue With The Handbook

Read the handbook's ownership and audio-flow diagrams first, then its thread
handoffs and saved-state tables. Keep the corresponding source page open beside
each explanation. If a diagram and code disagree, investigate the implementation
and its tests rather than treating the diagram as executable truth.
