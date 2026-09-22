# Maintaining The Developer Site

[Docs home](mainpage.md) | [Start here](developer-concepts.md) | [Developer handbook](developer-handbook.md)

## Tools And Outputs

The developer site uses **Doxygen + Graphviz**, not a separate frontend app.
Doxygen provides source links, search and navigation. Graphviz lays out the
hand-authored object and flow diagrams and renders them as SVG at build time.
There are no CDN scripts, web fonts or diagram servers needed to read the site.

| Input / tool                            | Purpose                                                                           | Generated output                          |
| --------------------------------------- | --------------------------------------------------------------------------------- | ----------------------------------------- |
| `docs/*.md`                             | Narrative and tables                                                              | Doxygen HTML pages                        |
| `docs/diagrams/*.dot`                   | Labeled objects and relationships                                                 | Local SVG illustrations                   |
| Public headers and implementation files | Searchable source reference                                                       | Files / Classes / source views            |
| `docs/Doxyfile.in`                      | Project paths and rendering configuration                                         | `build/docs/Doxyfile`                     |
| `docs/handbook.css`                     | Reading width, diagrams, tables, print layout                                     | Copied stylesheet                         |
| `scripts/prepare_developer_site.py`     | Replace fixed SVG frames with linked responsive images; copy performance evidence | Finished static site                      |
| `scripts/check_developer_docs.py`       | Check diagram references and generated links                                      | Console result; nonzero on a broken check |

The product embeds `docs/UserGuide.html`, **not this site**. Do not edit the
generated pages under `build/docs/html` or the old ignored `docs/html` directory.

## Build And Check

```sh
brew install doxygen graphviz
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target docs
open build/docs/html/index.html
```

Only the docs target requires these two tools. Product compilation and release
CI do not acquire a Graphviz dependency. Installing tools after configuration
requires rerunning CMake. Python 3.9+, already required by the project's test
setup, runs the checker.

The target checks source references, invokes Doxygen, and then checks every
generated Markdown page plus the home page for missing local files and anchors.
It also verifies that every referenced diagram produced a labeled SVG. It does
not crawl external links or claim that a picture's architecture is correct.

Run the checks separately when troubleshooting:

```sh
python3 scripts/check_developer_docs.py --source docs
python3 scripts/check_developer_docs.py --source docs --html build/docs/html
ctest --test-dir build -R DocumentationTests --output-on-failure
```

Check the rendered handbook at a narrow browser width and in print preview as
well. Tables can scroll horizontally on narrow screens; diagrams keep their
aspect ratio. The adjacent prose/tables must carry the essential meaning even
when an illustration is not visible.

## Diagram Conventions

| Question                        | Use                                                | Avoid                                                            |
| ------------------------------- | -------------------------------------------------- | ---------------------------------------------------------------- |
| Who owns this object?           | Ownership map with counts and labeled arrows       | An unlabeled arrow that could mean a call or inheritance         |
| What happens next?              | Signal or operation flow                           | Placing build targets and runtime objects in one sequence        |
| Which thread touches this?      | Named execution boundaries and copied-value arrows | Implying that each C++ class runs on its own thread              |
| What happens after uncertainty? | Decision flow plus an evidence trace table         | A state machine that hides initial acquisition or waveform gates |
| What does the number mean?      | Worked table with units and measurement points     | Decorative percentages with no denominator                       |

Keep graphs to one question. Name real classes where useful; grouped boxes must
say they are groups. Label conditional paths, capacities and the one-pair FIR
limitation explicitly. Use blue for control/adaptation boundaries, green for
audio ownership or accepted results, and amber for held/pending/manual work.
Labels, not colors, must identify the meaning. Dashed edges always carry a verb.

To add a diagram, put its `.dot` source in `docs/diagrams` and reference it with
Doxygen's `dotfile` command, a filename and a meaningful caption. A graph title
must be unique. Follow it with a short relationship or responsibility table,
and add source references to the relevant handbook section. Do not check in
generated SVG or HTML.

We intentionally disable automatic include/collaboration graphs: they tend to
show implementation detail rather than the ownership rules being taught. The
source browser remains available for exhaustive detail.

The configuration follows Doxygen's [diagram settings](https://www.doxygen.nl/manual/config.html#cfg_dot_image_format)
and [dotfile command](https://www.doxygen.nl/manual/commands.html#cmddotfile).
Graphviz's [DOT language](https://graphviz.org/doc/info/lang.html) describes the
diagram source syntax.

## Keep It Current

When changing a boundary, check four places: the source contract, the relevant
test, the diagram, and its explanatory table. Update the handbook's source
baseline only after reviewing version-sensitive statements such as state schema,
parameters, timing/bypass semantics and release scope. Historical test reports
should retain the version they actually measured.
