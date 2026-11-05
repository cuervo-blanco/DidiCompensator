"""DocumentationTests: cited paths, the suite list, links and symbols. Rules: doc_checks.py.

Usage: test_documentation.py --ctest CTEST --build-dir BUILD [--config=CONFIG] [unittest args]
"""

import argparse
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import doc_checks  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OPTIONS = argparse.Namespace(ctest=None, build_dir=None, config="")

SUITES = """# Agents

## Test Suites

Legend line.

- `EngineTests` (`headless`; all) — engine
- `PersistenceTests` (`headless`, `persistence`; all) — serializer
- `ReleasePackagingTests` (none; Apple) — installer

## Next

- `NotASuite` (none; all) — outside the section
"""


def listing(*suites):
    return {
        "tests": [
            {
                "name": name,
                "properties": ([{"name": "LABELS", "value": labels}] if labels else []),
            }
            for name, labels in suites
        ]
    }


REGISTERED = listing(
    ("EngineTests", ["headless"]),
    ("PersistenceTests", ["headless", "persistence"]),
    ("ReleasePackagingTests", []),
)


class RepositoryDocumentation(unittest.TestCase):
    def test_cited_paths_exist(self):
        path_checked, _ = doc_checks.documents(ROOT)
        problems = []
        for document in path_checked:
            strict = document.name == "AGENTS.md"
            problems += doc_checks.missing_paths(ROOT, document, strict)
        self.assertEqual(problems, [])

    def test_links_resolve(self):
        _, link_checked = doc_checks.documents(ROOT)
        problems = []
        for document in link_checked:
            problems += doc_checks.broken_links(ROOT, document)
        self.assertEqual(problems, [])

    def test_cited_symbols_exist(self):
        words = doc_checks.source_words(ROOT)
        problems = []
        for name in doc_checks.SYMBOL_CHECKED:
            problems += doc_checks.missing_symbols(ROOT, ROOT / name, words)
        self.assertEqual(problems, [])

    def test_suite_list_matches_registration(self):
        if OPTIONS.ctest is None or OPTIONS.build_dir is None:
            self.fail("Pass --ctest and --build-dir (CTest does this)")
        documented = doc_checks.expected_suites(
            doc_checks.suite_list(ROOT / "AGENTS.md"), sys.platform
        )
        registered = doc_checks.registered_suites(
            doc_checks.read_registration(
                OPTIONS.ctest, Path(OPTIONS.build_dir), OPTIONS.config
            )
        )
        self.assertGreater(
            len(registered), 0, "no tests listed; multi-config builds need --config"
        )
        self.assertEqual(doc_checks.suite_differences(documented, registered), [])


class Fixture(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        (self.root / "docs").mkdir()
        (self.root / "plugin/src").mkdir(parents=True)
        (self.root / "plugin/src/Real.cpp").write_text(
            "namespace demo { struct RealThing { void doWork(); }; }\n"
        )
        (self.root / ".clang-tidy").write_text("")
        (self.root / "docs/target.md").write_text("# Target\n\n## Known Section\n")

    def write(self, name, text):
        path = self.root / name
        path.write_text(text)
        return path


class PathCheck(Fixture):
    def problems(self, text, strict=True):
        document = self.write("AGENTS.md", text)
        return doc_checks.missing_paths(self.root, document, strict)

    def test_existing_paths_pass(self):
        text = (
            "`plugin/src/Real.cpp`, `plugin/src/Real.cpp:12-30`, `plugin/src/`,\n"
            "`.clang-tidy`, `.md`, `build/anything`, `libs/juce`, `ctest -L x`,\n"
            "`test/*/CMakeLists.txt`, `https://x.invalid/a/b`\n"
            "```sh\nls plugin/src/Gone.cpp `plugin/src/Gone.cpp`\n```\n"
        )
        self.assertEqual(self.problems(text), [])

    def test_missing_directory_path_fails(self):
        problems = self.problems("See `plugin/src/Gone.cpp:4`.")
        self.assertEqual(len(problems), 1)
        self.assertIn("plugin/src/Gone.cpp", problems[0])

    def test_missing_bare_name_fails_only_in_strict_files(self):
        self.assertEqual(len(self.problems("`Gone.cpp` and `.gone-rc`")), 2)
        self.assertEqual(self.problems("`Gone.cpp`", strict=False), [])


class LinkCheck(Fixture):
    def problems(self, text):
        document = self.write("docs/page.md", text)
        return doc_checks.broken_links(self.root, document)

    def test_valid_links_pass(self):
        text = (
            "# Page\n\n## Own `Code` Heading\n\n"
            "[a](target.md) [b](target.md#known-section) [c](#own-code-heading)\n"
            "[d](../plugin/src/Real.cpp) [e](https://x.invalid/missing.md)\n"
            "`[f](missing.md)`\n"
        )
        self.assertEqual(self.problems(text), [])

    def test_missing_file_fails(self):
        problems = self.problems("[a](missing.md)")
        self.assertEqual(len(problems), 1)
        self.assertIn("missing file", problems[0])

    def test_missing_anchor_fails(self):
        problems = self.problems("[a](target.md#unknown) [b](#nowhere)")
        self.assertEqual(len(problems), 2)
        self.assertTrue(all("missing anchor" in p for p in problems))

    def test_duplicate_headings_get_numbered_anchors(self):
        self.write("docs/target.md", "# T\n\n## Same\n\n## Same\n")
        self.assertEqual(self.problems("[a](target.md#same-1)"), [])
        self.assertEqual(len(self.problems("[a](target.md#same-2)")), 1)


class SymbolCheck(Fixture):
    def problems(self, text):
        document = self.write("AGENTS.md", text)
        return doc_checks.missing_symbols(
            self.root, document, doc_checks.source_words(self.root)
        )

    def test_existing_symbols_pass(self):
        text = (
            "`RealThing`, `doWork()`, `demo::RealThing::doWork()`, `RealThing::doWork`,\n"
            "plain words and macros are not symbols: `headless`, `none`, `DIDI_FLAG`, `Gone`\n"
            "```cpp\nmissingInCode();\n```\n"
        )
        self.assertEqual(self.problems(text), [])

    def test_missing_symbol_fails(self):
        problems = self.problems("`doWorkRenamed()` and `missingThing`")
        self.assertEqual(len(problems), 2)
        self.assertIn("doWorkRenamed", problems[0])

    def test_missing_qualified_component_fails(self):
        problems = self.problems("`demo::Gone::doWork`")
        self.assertEqual(len(problems), 1)
        self.assertIn("(Gone)", problems[0])


class SuiteCheck(Fixture):
    def differences(self, text, registered=REGISTERED, platform="darwin"):
        listed = doc_checks.suite_list(self.write("AGENTS.md", text))
        return doc_checks.suite_differences(
            doc_checks.expected_suites(listed, platform),
            doc_checks.registered_suites(registered),
        )

    def test_matching_list_passes(self):
        self.assertEqual(self.differences(SUITES), [])

    def test_apple_entries_are_not_expected_elsewhere(self):
        registered = listing(
            ("EngineTests", ["headless"]),
            ("PersistenceTests", ["headless", "persistence"]),
        )
        self.assertEqual(self.differences(SUITES, registered, "linux"), [])

    def test_missing_entry_fails(self):
        text = SUITES.replace("- `EngineTests` (`headless`; all) — engine\n", "")
        problems = self.differences(text)
        self.assertEqual(
            problems,
            ["EngineTests: registered but missing from the AGENTS.md suite list"],
        )

    def test_extra_entry_fails(self):
        text = SUITES.replace(
            "— installer\n", "— installer\n- `GhostTests` (none; all) — nothing\n"
        )
        problems = self.differences(text)
        self.assertEqual(
            problems, ["GhostTests: in the AGENTS.md suite list but not registered"]
        )

    def test_wrong_label_fails(self):
        text = SUITES.replace("`headless`, `persistence`", "`headless`")
        problems = self.differences(text)
        self.assertEqual(len(problems), 1)
        self.assertIn("PersistenceTests: labels", problems[0])

    def test_bad_platform_or_labels_fail(self):
        with self.assertRaisesRegex(ValueError, "platform"):
            self.differences(SUITES.replace("(none; Apple)", "(none; macOS)"))
        with self.assertRaisesRegex(ValueError, "labels"):
            self.differences(SUITES.replace("(none; Apple)", "(headless; Apple)"))

    def test_missing_section_fails(self):
        with self.assertRaisesRegex(ValueError, "Test Suites"):
            doc_checks.suite_list(self.write("AGENTS.md", "# Agents\n"))

    def test_registration_is_read_from_a_build_directory(self):
        if OPTIONS.ctest is None:
            self.skipTest("needs --ctest")
        build = self.root / "build"
        (build / "sub").mkdir(parents=True)
        (build / "CTestTestfile.cmake").write_text('subdirs("sub")\n')
        (build / "sub/CTestTestfile.cmake").write_text(
            "if(CTEST_CONFIGURATION_TYPE MATCHES [==[^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$]==])\n"
            '  add_test([=[EngineTests]=] "/bin/true")\n'
            '  set_tests_properties([=[EngineTests]=] PROPERTIES LABELS "headless")\n'
            "endif()\n"
        )
        registered = doc_checks.registered_suites(
            doc_checks.read_registration(OPTIONS.ctest, build, "Release")
        )
        self.assertEqual(registered, {"EngineTests": {"headless"}})
        self.assertEqual(
            doc_checks.read_registration(OPTIONS.ctest, build)["tests"], []
        )
        self.assertFalse((build / "Testing").exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--ctest")
    parser.add_argument("--build-dir")
    parser.add_argument("--config", default="")
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0]] + remaining)
