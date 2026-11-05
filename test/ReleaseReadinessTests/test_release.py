import copy
import csv
import io
import json
from pathlib import Path
import plistlib
import re
import shlex
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/release"))
import assess_performance
import check_readiness
import common
import prepare_candidate
import validate_plugins


class ReleaseChecks(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        for kind, relative in common.BUNDLES.items():
            contents = self.root / "artifacts" / relative / "Contents"
            (contents / "MacOS").mkdir(parents=True)
            (contents / "MacOS/test").write_bytes(b"test binary: " + kind.encode())
            (contents / "MacOS/test").chmod(0o755)
            with (contents / "Info.plist").open("wb") as stream:
                plistlib.dump(
                    {
                        "CFBundleExecutable": "test",
                        "CFBundleShortVersionString": "0.5.15",
                    },
                    stream,
                )
        artifacts = common.inventory(self.root / "artifacts")
        self.candidate = {
            "schema": 1,
            "artifacts": artifacts,
            "fingerprint": common.fingerprint(artifacts),
            "package": {"sha256": "test-package"},
            "mode": "protected",
            "protection": {"status": "verified_by_adapter"},
            "notarization": {"status": "Accepted"},
            "payload_check": "passed",
        }
        # Synthetic receipts test the release gate, never PACE enforcement.
        self.evidence = check_readiness.template(self.candidate)
        self.evidence["policy_reference"] = "fixture-policy"
        self.evidence["supported_configurations"] = "fixture-scope"
        log = self.root / "observations.txt"
        log.write_text("Synthetic unit-test observation, not a production test.")
        for entry in self.evidence["checks"]:
            entry.update(
                status="passed",
                tester="unit-test",
                observed="fixture",
                log=log.name,
                log_sha256=common.sha256(log),
            )
        self.wrappers = {
            "schema": 1,
            "fingerprint": self.candidate["fingerprint"],
            "artifacts": artifacts,
            "results": [
                {
                    "check": check,
                    "format": kind,
                    "status": "passed",
                    "log": log.name,
                    "log_sha256": common.sha256(log),
                }
                for check, kind in (
                    ("pluginval", "AU"),
                    ("pluginval", "VST3"),
                    ("auval", "AU"),
                )
            ],
        }
        self.validator = self.root / "validator"
        self.validator.write_text("unit-test validator, never executed")

    def problems(self):
        return check_readiness.check(
            self.candidate, self.evidence, self.wrappers, self.root
        )

    def test_complete_fixture_is_accepted(self):
        self.assertEqual(self.problems(), [])

    def test_template_never_claims_licensing_passes(self):
        template = check_readiness.template(self.candidate)
        self.assertTrue(
            all(entry["status"] == "pending" for entry in template["checks"])
        )
        self.assertTrue(
            check_readiness.check(self.candidate, template, self.wrappers, self.root)
        )

    def test_every_required_case_blocks_when_missing_failed_or_skipped(self):
        for index, entry in enumerate(self.evidence["checks"]):
            for status in ("failed", "blocked", "pending", "skipped", ""):
                with self.subTest(case=entry["id"], status=status):
                    old = entry["status"]
                    entry["status"] = status
                    self.assertTrue(self.problems())
                    entry["status"] = old
            missing = copy.deepcopy(self.evidence)
            del missing["checks"][index]
            self.assertTrue(
                check_readiness.check(self.candidate, missing, self.wrappers, self.root)
            )

    def test_stale_evidence_and_installer_are_rejected(self):
        self.evidence["fingerprint"] = "old binary"
        self.assertTrue(self.problems())
        self.evidence["fingerprint"] = self.candidate["fingerprint"]
        self.evidence["package_sha256"] = "old installer"
        self.assertTrue(self.problems())

    def test_unprotected_and_unnotarized_candidates_are_rejected(self):
        for key, value in (
            ("mode", "development"),
            ("protection", {"status": "unprotected"}),
            ("notarization", {"status": "Invalid"}),
            ("payload_check", "failed"),
        ):
            original = self.candidate[key]
            self.candidate[key] = value
            self.assertTrue(self.problems())
            self.candidate[key] = original

    def test_reports_need_policy_scope_and_real_unchanged_logs(self):
        self.evidence["policy_reference"] = ""
        self.assertTrue(self.problems())
        self.evidence["policy_reference"] = "fixture"
        (self.root / "observations.txt").write_text("modified")
        self.assertTrue(self.problems())
        self.evidence["checks"][0]["log"] = "../outside.txt"
        self.assertTrue(self.problems())

    def test_duplicate_cases_or_missing_wrapper_validation_fail(self):
        self.evidence["checks"].append(self.evidence["checks"][0])
        self.assertTrue(self.problems())
        self.evidence["checks"].pop()
        self.wrappers["results"].pop()
        self.assertTrue(self.problems())

    def test_digest_detects_resources_executable_and_symlink_changes(self):
        bundle = self.root / "artifacts" / common.BUNDLES["Standalone"]
        original = common.tree_digest(bundle)
        resource = bundle / "Contents/resource"
        resource.write_text("new resource")
        self.assertNotEqual(common.tree_digest(bundle), original)
        (bundle / "Contents/outside").symlink_to(self.root)
        with self.assertRaises(ValueError):
            common.tree_digest(bundle)

    def test_contradictory_wrapper_results_cannot_pass(self):
        duplicate = dict(self.wrappers["results"][0], status="failed")
        self.wrappers["results"].append(duplicate)
        self.assertTrue(self.problems())

    def test_timeout_and_missing_validator_are_not_passes(self):
        log = self.root / "process.log"
        self.assertEqual(
            common.run_logged(
                [sys.executable, "-c", "import time; time.sleep(60)"], log, timeout=0.05
            ),
            "failed",
        )
        self.assertIn("timed out", log.read_text())
        self.assertEqual(common.run_logged(["/missing/validator"], log), "blocked")

    def test_versions_and_incomplete_bundles_are_rejected(self):
        info = self.root / "artifacts" / common.BUNDLES["AU"] / "Contents/Info.plist"
        with info.open("wb") as stream:
            plistlib.dump(
                {"CFBundleExecutable": "test", "CFBundleShortVersionString": "0.5.14"},
                stream,
            )
        with self.assertRaises(ValueError):
            common.inventory(self.root / "artifacts")
        info.unlink()
        with self.assertRaises(OSError):
            common.inventory(self.root / "artifacts")

    def test_bundle_binary_must_be_executable(self):
        executable = (
            self.root
            / "artifacts"
            / common.BUNDLES["Standalone"]
            / "Contents/MacOS/test"
        )
        executable.chmod(0o644)
        with self.assertRaisesRegex(ValueError, "non-executable"):
            common.inventory(self.root / "artifacts")

    def test_protected_mode_requires_every_real_dependency(self):
        with self.assertRaisesRegex(ValueError, "Protected release blocked"):
            prepare_candidate.protected_preflight({})
        env = {key: "fixture" for key in prepare_candidate.REQUIRED_PROTECTED}
        env["DIDICOMPENSATOR_PACE_ADAPTER"] = "/missing/adapter"
        env["DIDICOMPENSATOR_PACE_INTEGRATION"] = "Wrapper"
        env["DIDICOMPENSATOR_MACOS_TEAM_ID"] = "ABCDEFGHIJ"
        with self.assertRaisesRegex(ValueError, "executable"):
            prepare_candidate.protected_preflight(env)

    def test_installer_requires_fixed_destinations_and_matching_version(self):
        info = ET.Element(
            "pkg-info",
            {
                "identifier": "com.didisounds.didicompensate.installer",
                "version": "0.5.15",
                "install-location": "/",
                "relocatable": "false",
            },
        )
        for relative in prepare_candidate.DESTINATIONS.values():
            ET.SubElement(info, "bundle", path="./" + relative)
        path = self.root / "PackageInfo"
        ET.ElementTree(info).write(path)
        prepare_candidate.verify_package_info(path, "0.5.15")
        for key, value in (
            ("version", "0.1.0"),
            ("install-location", "/tmp"),
            ("relocatable", "true"),
        ):
            old = info.get(key)
            info.set(key, value)
            ET.ElementTree(info).write(path)
            with self.assertRaises(ValueError):
                prepare_candidate.verify_package_info(path, "0.5.15")
            info.set(key, old)
        ET.SubElement(info, "scripts")
        ET.ElementTree(info).write(path)
        with self.assertRaises(ValueError):
            prepare_candidate.verify_package_info(path, "0.5.15")

    def test_validator_does_not_claim_an_old_installed_au(self):
        with patch.object(validate_plugins, "run_logged") as run:

            def simulated(command, log):
                Path(log).parent.mkdir(parents=True, exist_ok=True)
                Path(log).write_text("Num plugins found: 1\nDidiCompensator\nSUCCESS\n")
                return "passed"

            run.side_effect = simulated
            report = self.root / "report/wrappers.json"
            self.assertFalse(
                validate_plugins.validate(
                    self.root / "artifacts", self.validator, report
                )
            )
            data = json.loads(report.read_text())
            self.assertEqual(
                [item["status"] for item in data["results"]],
                ["passed", "blocked", "blocked"],
            )
            self.assertEqual(run.call_count, 1)

    def test_zero_exit_without_completed_validation_is_not_a_pass(self):
        with patch.object(validate_plugins, "run_logged") as run:

            def simulated(command, log):
                Path(log).write_text("Starting tests...")
                return "passed"

            run.side_effect = simulated
            report = self.root / "wrappers.json"
            self.assertFalse(
                validate_plugins.validate(
                    self.root / "artifacts", self.validator, report
                )
            )
            self.assertEqual(
                json.loads(report.read_text())["results"][0]["status"], "failed"
            )

    def test_mismatched_installed_au_is_not_validated(self):
        def simulated(command, log):
            Path(log).write_text("Num plugins found: 1\nDidiCompensator\nSUCCESS\n")
            return "passed"

        wrong_bundle = self.root / "artifacts" / common.BUNDLES["Standalone"]
        with patch.object(validate_plugins, "run_logged", side_effect=simulated) as run:
            self.assertFalse(
                validate_plugins.validate(
                    self.root / "artifacts",
                    self.validator,
                    self.root / "wrappers.json",
                    wrong_bundle,
                )
            )
            self.assertEqual(run.call_count, 1)


class PerformanceChecks(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "measurements.csv"
        self.base = dict(
            repeat="1",
            channels="8",
            rate="48000",
            buffer="128",
            profile="alignment",
            phase="steady",
            callbacks="10000",
            deadline_ms=str(128000 / 48000),
            wall_mean_ms="0.1",
            wall_p99_ms="0.2",
            wall_p999_ms="0.3",
            wall_max_ms="0.4",
            wall_misses="0",
            cpu_mean_ms="0.1",
            cpu_p99_ms="0.2",
            cpu_p999_ms="0.3",
            cpu_max_ms="0.4",
            cpu_misses="0",
            locked_callbacks="10000",
            learning_callbacks="0",
            phase_active_callbacks="0",
            max_residual_samples="0.1",
            max_lag_error_samples="0.1",
            classification="irrelevant",
        )

    def write(self, complete=True, repeats=3, omit=None):
        stream = io.StringIO()
        stream.write(
            "# schema=1 version=fixture revision=fixture\n# os=fixture\n"
            "# compiler=fixture build=Release sanitizer=none\n# fixture=broadband_colored\n"
        )
        writer = csv.DictWriter(stream, fieldnames=self.base)
        writer.writeheader()
        for repeat in range(1, repeats + 1):
            for phase in ("startup", "steady", "reconfigure"):
                if phase != omit:
                    writer.writerow(dict(self.base, repeat=str(repeat), phase=phase))
        if complete:
            stream.write("# complete\n")
        self.path.write_text(stream.getvalue())

    def status(self):
        return assess_performance.assess([self.path])["cells"][0]["status"]

    def test_complete_headroom_is_only_a_candidate(self):
        self.write()
        self.assertEqual(self.status(), "candidate")

    def test_invalid_configuration_cannot_qualify(self):
        for key, value in (("channels", "0"), ("rate", "0"), ("buffer", "0")):
            old = self.base[key]
            self.base[key] = value
            self.write()
            with self.assertRaises(ValueError):
                self.status()
            self.base[key] = old

    def test_wall_stalls_are_not_erased_by_good_cpu_times(self):
        self.base["wall_misses"] = "1"
        self.write()
        self.assertEqual(self.status(), "needs_host_validation")
        self.base["cpu_misses"] = "1"
        self.write()
        self.assertEqual(self.status(), "over_budget")

    def test_one_repeat_or_missing_reconfiguration_is_insufficient(self):
        self.write(repeats=1)
        self.assertEqual(self.status(), "insufficient_evidence")
        self.write(omit="reconfigure")
        self.assertEqual(self.status(), "insufficient_evidence")

    def test_incomplete_nan_and_unexercised_stages_fail(self):
        self.write(complete=False)
        with self.assertRaises(ValueError):
            self.status()
        self.base["cpu_max_ms"] = "nan"
        self.write()
        with self.assertRaises(ValueError):
            self.status()
        self.base["cpu_max_ms"] = "0.4"
        self.base["profile"] = "cascade_fir192"
        self.write()
        with self.assertRaisesRegex(ValueError, "never learned"):
            self.status()

    def test_duplicate_runs_and_bad_alignment_fail(self):
        self.write()
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            assess_performance.assess([self.path, self.path])
        self.base["max_lag_error_samples"] = "1"
        self.write()
        with self.assertRaises(ValueError):
            self.status()


class WorkflowPolicy(unittest.TestCase):
    """Validation must stay separate from release credentials and publishing."""

    validation = (ROOT / ".github/workflows/headless.yaml").read_text()
    release = (ROOT / ".github/workflows/ci.yaml").read_text()

    def test_validation_runs_on_pushes_and_pull_requests_only(self):
        triggers = self.validation.split("\non:\n", 1)[1].split("\nconcurrency:", 1)[0]
        self.assertIn("push:", triggers)
        self.assertIn("branches:", triggers)
        self.assertIn("pull_request:", triggers)
        self.assertNotIn("tags", triggers)
        self.assertNotIn("workflow_dispatch", triggers)
        self.assertNotIn("pull_request_target", self.validation)

    def test_validation_has_no_credentials_or_publishing(self):
        self.assertIn("permissions:\n  contents: read\n", self.validation)
        self.assertEqual(self.validation.count("permissions:"), 1)
        self.assertIn("persist-credentials: false", self.validation)
        for forbidden in (
            ": write",
            "write-all",
            "secrets.",
            "vars.",
            "GH_TOKEN",
            "GITHUB_TOKEN",
            "github.token",
            "action-gh-release",
            "gh release",
            "prepare_candidate",
            "validate_plugins",
            "pluginval",
            "VST2_SDK",
        ):
            with self.subTest(forbidden=forbidden):
                self.assertNotIn(forbidden, self.validation)

    def test_release_keeps_tag_and_manual_triggers_and_never_runs_on_pull_requests(
        self,
    ):
        triggers = self.release.split("\non:\n", 1)[1].split("\nconcurrency:", 1)[0]
        self.assertIn('tags:\n      - "v*"', triggers)
        self.assertIn("workflow_dispatch:", triggers)
        self.assertIn("create_release:", triggers)
        self.assertNotIn("pull_request", triggers)
        self.assertNotIn("branches", triggers)

    def test_validation_selects_the_shared_headless_list(self):
        self.assertIn("--target DidiAlignment HeadlessTests", self.validation)
        self.assertIn("-L headless --no-tests=error", self.validation)
        cmake = (ROOT / "test/CMakeLists.txt").read_text()
        self.assertIn("LABELS headless", cmake)
        self.assertIn("add_custom_target(HeadlessTests", cmake)

    def test_sanitizers_build_every_suite_they_run(self):
        sanitizers = (ROOT / ".github/workflows/sanitizers.yaml").read_text()
        executables, suites = registered_suites()
        commands = [
            shlex.split(line.split("run:", 1)[1])
            for line in sanitizers.splitlines()
            if line.strip().startswith(("run: cmake --build", "run: ctest"))
        ]
        build = [c for c in commands if c[:2] == ["cmake", "--build"]]
        test = [c for c in commands if c[0] == "ctest"]
        self.assertEqual(
            (len(build), len(test)), (1, 1), "one build and one ctest step"
        )
        built = set(build[0][build[0].index("--target") + 1 :])
        filters = dict(zip(test[0], test[0][1:]))
        for unsupported in ("-L", "-LE", "--label-regex", "--label-exclude", "-I"):
            self.assertNotIn(unsupported, test[0], "teach this test that filter")
        include = filters.get("-R", filters.get("--tests-regex", ""))
        exclude = filters.get("-E", filters.get("--exclude-regex"))
        run = {
            name
            for name in suites
            if re.search(include, name) and not (exclude and re.search(exclude, name))
        }
        run_executables = {suites[name] for name in run} & executables
        self.assertTrue(run_executables, "no test executable selected or parsed")
        self.assertEqual(
            sorted(run_executables - built),
            [],
            "sanitizer ctest runs suites whose executable it does not build",
        )
        self.assertEqual(
            sorted((built & executables) - run_executables),
            [],
            "sanitizer job builds test executables it does not run",
        )

    def test_suite_parser_reads_every_add_test_form(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "test/A").mkdir(parents=True)
            (root / "test/A/CMakeLists.txt").write_text(
                "project(Alpha)\n"
                "add_executable (${PROJECT_NAME} a.cpp)\n"
                "add_executable(\n    Beta b.cpp)\n"
                "add_test (NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME})\n"
                "add_test(\n    NAME Beta\n    COMMAND $<TARGET_FILE:Beta> --flag)\n"
                "add_test(NAME Script COMMAND ${Python3_EXECUTABLE} x.py)\n"
                "# add_test(commented out)\n"
            )
            self.assertEqual(
                registered_suites(root),
                (
                    {"Alpha", "Beta"},
                    {
                        "Alpha": "Alpha",
                        "Beta": "Beta",
                        "Script": "${Python3_EXECUTABLE}",
                    },
                ),
            )
            (root / "test/A/CMakeLists.txt").write_text("add_test(Old Old)\n")
            with self.assertRaisesRegex(ValueError, "unparsed add_test"):
                registered_suites(root)


def registered_suites(root=ROOT):
    """Test executables and CTest name -> command, read from test/**/CMakeLists.txt."""
    token = r"([^\s)]+)"
    test_call = re.compile(
        rf"\badd_test\s*\(\s*NAME\s+{token}\s+COMMAND\s+"
        rf"(?:\$<TARGET_FILE:([^>\s]+)>|{token})"
    )
    executables, suites = set(), {}
    for path in sorted((root / "test").glob("**/CMakeLists.txt")):
        text = re.sub(r"#.*", "", path.read_text())
        project = re.search(r"\bproject\s*\(\s*(\w+)", text)
        if project:
            text = text.replace("${PROJECT_NAME}", project.group(1))
        executables |= set(re.findall(rf"\badd_executable\s*\(\s*{token}", text))
        calls = test_call.findall(text)
        if len(calls) != len(re.findall(r"\badd_test\s*\(", text)):
            raise ValueError(f"unparsed add_test call in {path}")
        for name, target_file, command in calls:
            suites[name] = target_file or command
    return executables, suites


if __name__ == "__main__":
    unittest.main()
