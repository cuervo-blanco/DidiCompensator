# DidiCompensator Developer Docs

Start with [Audio And Object Concepts](developer-concepts.md), then the
[Developer Handbook](developer-handbook.md). It is an illustrated, end-to-end
explanation of the 0.7.0 source: how the build produces the app and plugins, who
owns runtime state, how audio is processed, how the UI connects, and what tests
and release checks establish.

For a shorter path through the source, use the [Reading Guide](reading-guide.md).
The Files and Classes views provide code browsing; the handbook explains why
the pieces connect as they do.

## Project Map

@dotfile product-boundaries.dot "Start with the host, processor and engine boundaries"

| Reading route                    | Start with                                          | Then follow                                    |
| -------------------------------- | --------------------------------------------------- | ---------------------------------------------- |
| New to audio plugins             | [Concepts and worked tables](developer-concepts.md) | Samples -> timing -> measurements -> objects   |
| Changing DSP                     | [Handbook](developer-handbook.md), sections 4-9     | Ownership -> audio flow -> tracking -> threads |
| Changing controls or saved state | Handbook, sections 9-11                             | Parameters -> transactions -> JSON -> editor   |
| Building or releasing            | Handbook, sections 3 and 12-13                      | Targets -> tests -> candidate -> installer     |
| Maintaining this site            | [Documentation tooling](documentation-site.md)      | Markdown + Graphviz -> Doxygen -> validation   |

`DidiAlignment` is the headless processing library. It still uses JUCE audio/DSP
facilities, but has no editor or AudioProcessor dependency. Standalone menus,
device settings and application lifetime live separately under `standalone/`.

## Focused Notes

| Page                                                  | Use it for                                                                    |
| ----------------------------------------------------- | ----------------------------------------------------------------------------- |
| [Processing Architecture](processing-architecture.md) | Ownership, real-time boundaries, state transactions and FIR recall            |
| [Standalone Shell](standalone-architecture.md)        | Menus, devices, preferences and destruction order                             |
| [UI Glossary](ui-glossary.md)                         | User-facing terms and controls                                                |
| [Lookahead](lookahead.md)                             | Common preview delay, host latency and bypass boundaries                      |
| [Tracking Response](tracking-response.md)             | Five response modes, timing memory and retiming safeguards                    |
| [Host Validation](host-validation.md)                 | Lifecycle coverage and the manual DAW checklist                               |
| [Processing Budget](performance.md)                   | Running and interpreting the callback benchmark                               |
| [Recorded Results](performance-results.md)            | Measured machine-specific limits and raw evidence                             |
| [Sanitizer Builds](sanitizers.md)                     | ASan/TSan/UBSan setup and runtime preflight                                   |
| [Release Readiness](release-readiness.md)             | Wrapper checks, installer payloads and pending protected-release requirements |

## Scope

These are developer docs, not the in-app user guide. The product embeds
`docs/UserGuide.html`; this website is generated separately with Doxygen.

Passing automated tests does not certify every host/device combination. Current
release artifacts are unprotected Apple Silicon development prereleases. Actual
DAW performance, clean-machine installation and PACE integration remain separate
sign-off work.
