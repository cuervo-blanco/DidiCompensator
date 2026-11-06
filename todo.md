[DONE] **1. Establish baseline tests** — [#5](https://github.com/cuervo-blanco/DidiCompensator/issues/5)

Build and run the existing headless and plugin tests. Identify the recorded-audio regression suite and confirm whether its fixtures are available. Add missing characterization coverage for CrossCorrelator resets, held estimates and confidence decay before refactoring them. Record existing failures separately.

[DONE] **2. Validate pushes and pull requests** — [#6](https://github.com/cuervo-blanco/DidiCompensator/issues/6)

Add CI for pushes and pull requests that builds the headless library and runs its tests. Preserve tag-triggered release packaging and manual dispatch. Keep release credentials and publishing steps out of PR validation.

[DONE] **3. Consolidate product options** — [#7](https://github.com/cuervo-blanco/DidiCompensator/issues/7)

Make Options.h the authoritative source for analysis-window options, FIR-tap options and the channel limit, following the existing lookahead pattern. Replace duplicate tables, serializer formulas and relevant bare literals. Preserve option ordering, serialized values and invalid-index handling. Test option mapping and session round trips.

[DONE] **4. Consolidate parameter IDs** — [#8](https://github.com/cuervo-blanco/DidiCompensator/issues/8)

Move duplicated parameter ID construction and parsing into ParameterIds.h. Update all consumers without changing any externally visible IDs. Test channel boundaries, malformed IDs and compatibility with existing automation and sessions.

[DONE] **5. Unify persistence and migrations** — [#9](https://github.com/cuervo-blanco/DidiCompensator/issues/9)

Give the serializer one authoritative implementation of legacy migrations and persistence transformations. Reduce the processor to capturing and applying state through that interface. Preserve existing schemas, defaults and unknown-field behavior. Test current round trips and supported legacy fixtures.

[DONE] **6. Unify normalized correlation** — [#10](https://github.com/cuervo-blanco/DidiCompensator/issues/10)

Compare the three normalized-correlation implementations and their call-site requirements. Consolidate shared computation into Statistics.h with explicit silence and near-zero-energy behavior. Preserve intentional differences through named policies. Test silent inputs, near-silence, polarity inversion and bounded finite results. Identify any resulting estimator behavior change.

Landed as `dsp/NormalizedCorrelation.h` (commit 9499b87) instead of Statistics.h: one shared zero-lag kernel with an explicit measured/unmeasured contract; each caller (AdaptiveFirFilter, TelemetryCollector, PhaseAssist) passes its own silence threshold and decides what an unmeasured window reports.

[DONE] **7. Consolidate per-channel correlator state** — [#11](https://github.com/cuervo-blanco/DidiCompensator/issues/11)

Replace CrossCorrelator’s parallel per-channel arrays with a PathState struct. Map all seven reset paths to explicit named reset operations, preserving exactly which state each clears. Do not change tuning or algorithm order. Validate against reset characterization and recorded-audio regressions.

Landed as `CrossCorrelator::PathState` in `dsp/CrossCorrelator.h`, one prepared vector of paths with named resets (`clearAll`, `clearTrack`, `becomeReference`, `withdrawLock`, `invalidateLock`, `clearPendingEvidence`); coherence histories stay a separate unit. `getActiveChannelsForAnalysis()` was removed (`analysisEnabled` is published per channel). Bitwise-equivalent to the previous arrays on randomized call sequences and on recorded audio through AlignmentEngine, with one exception: enabling or disabling a channel outside the prepared range is now ignored (debug assert), where `juce::Array::set` appended an entry at index `size()` that a later growing `prepare()` could surface as an enabled channel.

[DONE] **8. Name correlator policies and thresholds** — [#12](https://github.com/cuervo-blanco/DidiCompensator/issues/12)

Extract the repeated held-estimate and confidence-decay calculation into one helper. Name the remaining tuning thresholds and document their units and purpose. Preserve all values, comparison boundaries and update order. Avoid adding public configuration or changing estimator behavior.

Landed as two private helpers, `CrossCorrelator::decayOverAnalysisStep` (per-decay-unit factor raised to the elapsed step; also used for coherence smoothing) and `CrossCorrelator::heldConfidence` (capped, floored decayed confidence), used by all four hold sites; each site keeps its own coherence rule. The tuning literals are named `constexpr` constants in the anonymous namespace of `plugin/src/dsp/CrossCorrelator.cpp`, grouped by purpose with unit comments; the 128-sample decay unit is named separately from the 128-sample analysis cadence. The 48 kHz reference rate, the cadence and the 44.1 kHz fallback are private static members shared with the header defaults. Bitwise-equivalent to the previous code on randomized call sequences and on recorded audio through AlignmentEngine.

[DONE] **9. Split CrossCorrelator by responsibility** — [#13](https://github.com/cuervo-blanco/DidiCompensator/issues/13)

Separate CrossCorrelator buffering, GCC-PHAT estimation and stabilization into focused internal components. Keep its public interface and state ownership clear. Preserve processing order and allocation behavior, with no new audio-thread locks or allocations. Run recorded-audio regressions.

Landed as internal components in `plugin/include/DidiCompensator/dsp/correlator/` (sources in `plugin/src/dsp/correlator/`), held by value: `correlator::AnalysisHistory` (rolling windows, linear copies, RMS), `correlator::GccPhatCorrelation` (FFT plans and buffers, cached reference spectrum, coherence histories, window, correlation curve, `findPeak` over any curve range, dominant-phase estimate), the stateless lag tracker (`correlator::followTrack`, `correlator::holdCommittedLag`, `correlator::stabilizeLagEstimate`) and waveform matching (`correlator::alignedCorrelation`, `correlator::matchWaveformDelay`). `CrossCorrelator` keeps its public interface, configuration, `correlator::PathState` (moved out of the class), the analysis schedule and publication, and runs the stages in the previous order; each tuning constant moved with the only component that uses it (shared ones in `correlator/Common.h` and `correlator/WaveformMatching.h`). `plugin/src/dsp/CrossCorrelator.cpp` went from 1050 to 424 lines. Bitwise-equivalent to the previous code on 320 randomized call sequences (800,000 calls, all per-path and component state compared after every call) and on 12 recorded-audio engine scenarios; same prepared capacities. Two performance changes keep the cost of cross-file calls off the hot path: the GCC-vs-tonal waveform fits are computed only when a tonal estimate exists (the compiler had previously skipped them when they could not be used), and the peak scan marks a new maximum `[[unlikely]]`. The callback benchmark is 1.1 % faster with alignment only and 0.7 % faster in the full profile.

**10. Make the editor palette explicit** — [#14](https://github.com/cuervo-blanco/DidiCompensator/issues/14)

Replace thread-local ScopedTheme context and implicit global fallback with an explicit Palette owned by the look-and-feel. Pass palette access to consumers with safe lifetimes. Preserve appearance and verify multiple editor instances can use independent themes.

**11. Simplify presenter state access** — [#15](https://github.com/cuervo-blanco/DidiCompensator/issues/15)

Refactor the large presenter update function into focused operations. Capture the required session state coherently under one short lock, then derive presentation state outside it. Reuse the existing coherent telemetry frame. Avoid additional audio-thread blocking and verify consistent UI state during concurrent updates.

**12. Make editor refresh change-driven** — [#16](https://github.com/cuervo-blanco/DidiCompensator/issues/16)

Replace unconditional editor rebuilding and repainting with change detection for telemetry, session state, theme and layout. Refresh only affected components. Keep periodic work only where polling, metering or animation requires it. Verify user edits appear without a new audio frame and idle editors stop unnecessary refresh work.

**13. Avoid redundant FIR telemetry copies** — [#17](https://github.com/cuervo-blanco/DidiCompensator/issues/17)

Remove unconditional per-block copying of unchanged FIR calibration data into UI telemetry. Use change-aware publication with coherent ownership and safe reader lifetimes. Preserve the existing telemetry thread-safety guarantees and add no audio-thread allocation or blocking. Verify calibration changes and resets reach the UI.

**14. Simplify RingBuffer** — [#18](https://github.com/cuervo-blanco/DidiCompensator/issues/18)

Audit RingBuffer call sites, remove genuinely unused internal API and simplify the hot path without changing semantics. Test wraparound, boundary sizes and channel handling. Measure relevant performance before and after; retain optimizations only when supported by the measurements.

**15. Audit locking noexcept methods** — [#19](https://github.com/cuervo-blanco/DidiCompensator/issues/19)

Inspect the two noexcept methods that acquire mutexes. Identify their callers, thread requirements and exception contracts. Correct inappropriate noexcept declarations or synchronization design without hiding errors. If either is reachable from audio processing, remove blocking from that path. Explain the chosen contract.

**16. Split and standardize tests** — [#20](https://github.com/cuervo-blanco/DidiCompensator/issues/20)

Split the large test translation unit by subsystem and standardize test CMake setup with shared helpers where useful. Preserve every test, fixture, registration and test name where practical. Confirm test discovery and headless execution still work.

**17. Fix DidiAlignment dependency propagation** — [#21](https://github.com/cuervo-blanco/DidiCompensator/issues/21)

Audit JUCE usage in DidiAlignment’s public headers and implementation. Express required include paths, definitions and libraries through correct CMake PUBLIC, PRIVATE or INTERFACE dependencies. Remove redundant consumer configuration. Verify a minimal consumer builds by linking DidiAlignment alone, without pulling in the plugin wrapper.

**18. Automate sanitizers and static analysis** — [#22](https://github.com/cuervo-blanco/DidiCompensator/issues/22)

Add CI jobs that execute the supported sanitizers and existing clang-tidy configuration. Use separate jobs for incompatible sanitizer combinations. Prioritize headless coverage, keep checks scoped to project code and document any narrow suppressions. Confirm the jobs actually execute analysis and tests.

**19. Add platform build coverage** — [#23](https://github.com/cuervo-blanco/DidiCompensator/issues/23)

Extend CI to validate supported macOS, Windows and Linux configurations, including the LV2 build on Linux. Run headless tests on each platform where supported and compile relevant plugin targets. Keep signing and distribution separate. Clearly report any configuration that cannot be validated.

**20. Document limits and expose correction headroom** — [#24](https://github.com/cuervo-blanco/DidiCompensator/issues/24)

Verify and document the actual correctable-delay formula, its relationship to analysis-window size and its duration at supported sample rates. Add a contextual UI warning when an estimate approaches the supported boundary, without implying out-of-range delays can always be detected. Also document positive-only correction, host-latency behavior, single-pair adaptive FIR and block-based delay crossfades without gap waiting. Do not change those processing policies.

**21. Improve fractional-delay interpolation** — [#25](https://github.com/cuervo-blanco/DidiCompensator/issues/25)

Characterize the current fractional-delay interpolation across frequency, fractional offsets and sample rates. Compare third-order Lagrange and Thiran approaches against magnitude error, phase error, stability, CPU cost and variable-delay behavior; implement the suitable replacement. Preserve exact integer delays and account explicitly for any added latency or buffer headroom. Test frequency response, delay accuracy, transitions, boundaries and recorded audio. Document the audible behavior change and remaining tradeoffs.

**22. Verify closure** — [#26](https://github.com/cuervo-blanco/DidiCompensator/issues/26)

Audit the completed changes against every finding in the original report. Provide a compact resolved, partial or deferred checklist with file references and executed validation. Check parameter and session compatibility, headless independence, real-time safety and CI coverage. Identify intentional audio changes and unsupported claims. Do not start unrelated refactors.

**23. Measure how well the plugin solves alignment** — [#27](https://github.com/cuervo-blanco/DidiCompensator/issues/27)

Create an alignment benchmark covering fractional delays, polarity inversion, gain differences, noise, reverberation, periodic signals, silence, moving sources and unrelated microphone content. Use known ground truth where available and separate synthetic from recorded-audio results. Measure delay error, false locks, acquisition time, tracking stability, CPU cost and correction artifacts. Identify the largest practical weaknesses.

**24. Improve delay estimation under difficult conditions** — [#28](https://github.com/cuervo-blanco/DidiCompensator/issues/28)

Use the benchmark to improve the estimator’s largest accuracy weakness. Evaluate suitable approaches without assuming GCC-PHAT must be replaced. Distinguish a shared source arriving at different times from unrelated content or reflections. Implement the best-supported improvement and demonstrate gains on held-out cases without hiding regressions.

**25. Make confidence control correction reliably** — [#29](https://github.com/cuervo-blanco/DidiCompensator/issues/29)

Evaluate whether confidence actually predicts delay-estimate accuracy. Improve acceptance, holding and reacquisition behavior so ambiguous, silent or unrelated inputs do not cause unjustified corrections. Balance false-lock prevention against acquisition speed. Validate confidence against measured error and test recovery after source changes.

**26. Make correction transitions audibly safer** — [#30](https://github.com/cuervo-blanco/DidiCompensator/issues/30)

Evaluate artifacts when the estimated delay changes, including clicks, pitch modulation and crossfade comb filtering. Improve the transition policy for stationary and moving sources while bounding response time. Compare against the current block-based crossfade using objective measurements and rendered listening examples. Document any mode-dependent tradeoffs.

**27. Improve usable delay range across sample rates** — [#31](https://github.com/cuervo-blanco/DidiCompensator/issues/31)

Evaluate ways to maintain a useful correction range in milliseconds across supported sample rates. Account separately for estimator range, delay-buffer capacity, acquisition time, CPU, memory and host latency. Implement the best-supported approach while preserving existing sessions and clearly exposing any changed limits.

**28. Ensure adaptive FIR improves the result** — [#32](https://github.com/cuervo-blanco/DidiCompensator/issues/32)

Evaluate when adaptive FIR improves alignment and when it overfits noise, reflections or unrelated content. Measure convergence, spectral coloration, stability and behavior after source changes. Improve adaptation gating, constraints and recovery where benchmarks justify it. Compare against delay-only correction and preserve a reliable fallback.

**29. Optimize computation where measurements justify it** — [#33](https://github.com/cuervo-blanco/DidiCompensator/issues/33)

Profile release builds under representative worst-case workloads and measure audio-callback timing, including spikes. Optimize the dominant bottleneck using the most maintainable approach, considering algorithm changes, data layout, SIMD or optimized DSP libraries. Use intrinsics or assembly only with demonstrated benefit. Preserve numerical accuracy, portability and real-time safety, and report before-and-after results.
