# Recorded voice fixture

`voice-for-audio-recording-test-comparison.wav` was supplied by the developer
for regression testing. It is 20 seconds of mono, 44.1 kHz, 16-bit PCM audio.
Keep the original WAV: lossy encoding changes the waveform being tested.

SHA-256: `caaa4c192001d82a3745ada89568dec4dfde044dc0ee30ca16f68b719c8dbcfd`

The source copy lives here, not under `build/`, so clean builds can run the same
tests. It is test data only and is not embedded in the app or installer.
No permission for redistribution outside this project's testing is implied.

See [recorded-audio regression tests](../../docs/recorded-audio-tests.md).
