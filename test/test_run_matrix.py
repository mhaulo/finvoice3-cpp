"""Standard-library unit tests for the optional build-matrix runner."""

import argparse
from contextlib import redirect_stderr, redirect_stdout
import io
import tempfile
from pathlib import Path
import unittest
from unittest.mock import patch

import run_matrix


class MatrixRunnerTests(unittest.TestCase):
    def test_labels_cannot_escape_the_build_directory(self):
        for value in ("../escape=/tmp", "/absolute=/tmp", "=path", "missing-equals", "label="):
            with self.subTest(value=value):
                with self.assertRaises(argparse.ArgumentTypeError):
                    run_matrix.labelled_path(value)

    def test_existing_dependency_directory_is_resolved(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(run_matrix.labelled_path("v3=" + directory),
                             ("v3", str(Path(directory).resolve())))

    def test_sanitizers_preserve_custom_options_but_enforce_failure_and_leak_checks(self):
        original = {"ASAN_OPTIONS": "verbosity=1:detect_leaks=0", "OTHER": "kept"}
        result = run_matrix.sanitizer_environment(original)
        self.assertEqual(result["OTHER"], "kept")
        self.assertTrue(result["ASAN_OPTIONS"].startswith(original["ASAN_OPTIONS"] + ":"))
        self.assertTrue(result["ASAN_OPTIONS"].endswith("detect_leaks=1:halt_on_error=1:exitcode=86"))
        self.assertIn("halt_on_error=1", result["UBSAN_OPTIONS"])
        self.assertEqual(original["ASAN_OPTIONS"], "verbosity=1:detect_leaks=0")
        self.assertNotIn("UBSAN_OPTIONS", original)

    def test_configuration_selects_cmake_compiler_mode_and_dependency_discovery(self):
        arguments = run_matrix.cmake_arguments("/usr/bin/clang++", "sanitize", {})
        self.assertIn("-DCMAKE_CXX_COMPILER=/usr/bin/clang++", arguments)
        self.assertIn("-DCMAKE_BUILD_TYPE=Debug", arguments)
        self.assertIn("-DFINVOICE_ENABLE_SANITIZERS=ON", arguments)
        self.assertIn("-DFINVOICE_CATCH2_DISCOVERY=AUTO", arguments)
        self.assertIn("-DFINVOICE_TEST_FILTER=", arguments)
        release = run_matrix.cmake_arguments("g++", "release", {"prefix": "/custom/catch"})
        self.assertIn("-DCMAKE_BUILD_TYPE=Release", release)
        self.assertIn("-DFINVOICE_ENABLE_SANITIZERS=OFF", release)
        self.assertIn("-DFINVOICE_CATCH2_DISCOVERY=CONFIG", release)
        self.assertIn("-DFINVOICE_CATCH2_PREFIX=/custom/catch", release)
        pkgconfig = run_matrix.cmake_arguments("g++", "debug", {"pkgconfig": "/selected"})
        self.assertIn("-DFINVOICE_CATCH2_DISCOVERY=PKGCONFIG", pkgconfig)

    def report(self, xml):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "results.xml"
            path.write_text(xml, encoding="utf-8")
            return run_matrix.read_junit(path)

    def test_junit_counts_failures_errors_and_skips(self):
        result = self.report('<testsuites><testsuite><testcase name="pass"/>'
                             '<testcase name="fail"><failure/></testcase>'
                             '<testcase name="error"><error/></testcase>'
                             '<testcase name="skip"><skipped/></testcase>'
                             '</testsuite></testsuites>')
        self.assertEqual(result, dict(entries=4, failures=1, errors=1, skipped=1))

    def test_a_suite_root_is_also_supported(self):
        self.assertEqual(self.report('<testsuite><testcase name="pass"/></testsuite>')["entries"], 1)

    def test_empty_or_all_skipped_reports_are_not_successes(self):
        for xml in ('<testsuites/>', '<testsuite tests="5"/>',
                    '<testsuite><testcase><skipped/></testcase></testsuite>'):
            with self.subTest(xml=xml):
                with self.assertRaises(ValueError):
                    self.report(xml)

    def test_job_and_seed_counts_must_be_positive(self):
        self.assertEqual(run_matrix.positive_integer("2"), 2)
        for value in ("0", "-1"):
            with self.assertRaises(argparse.ArgumentTypeError):
                run_matrix.positive_integer(value)

    def configuration(self, directory, **changes):
        arguments = dict(source=Path(directory), directory=Path(directory) / "configuration",
                         cmake="cmake", compiler="g++", mode="sanitize",
                         dependency={"label": "system"}, environment={}, jobs=2,
                         selection="", seed=12345)
        arguments.update(changes)
        with patch.object(run_matrix, "read_test_executable", return_value=Path(directory) / "finvoice3_tests"):
            return run_matrix.run_configuration(**arguments)

    def test_build_failure_does_not_attempt_to_run_tests(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix, "run_command", side_effect=[0, 2]) as command:
                result = self.configuration(directory)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["stage"], "build")
        self.assertEqual(command.call_count, 2)

    def test_passing_report_and_process_are_both_required(self):
        report = dict(entries=1, failures=0, errors=0, skipped=0)
        examples = [(0, report, "passed"), (41, report, "failed"), (86, report, "failed"),
                    (-11, report, "failed"), (0, dict(report, failures=1), "failed"),
                    (0, dict(report, errors=1), "failed")]
        for code, counts, status in examples:
            with self.subTest(code=code, counts=counts), tempfile.TemporaryDirectory() as directory:
                with patch.object(run_matrix, "run_command", side_effect=[0, 0, code]):
                    with patch.object(run_matrix, "read_junit", return_value=counts):
                        result = self.configuration(directory)
                self.assertEqual(result["status"], status)

    def test_missing_report_cannot_turn_a_zero_exit_into_a_pass(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix, "run_command", return_value=0):
                with patch.object(run_matrix, "read_junit", side_effect=FileNotFoundError("missing report")):
                    result = self.configuration(directory)
        self.assertEqual(result["status"], "failed")
        self.assertIn("missing report", result["report_error"])

    def test_filter_is_explicit_and_build_uses_the_same_cmake_tree_and_configuration(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix, "run_command", return_value=0) as command:
                with patch.object(run_matrix, "read_junit", return_value=dict(entries=1, failures=0, errors=0, skipped=0)):
                    result = self.configuration(directory, selection="~[regression]")
        self.assertEqual(result["status"], "passed")
        self.assertEqual(command.call_count, 3)
        configure = command.call_args_list[0].args[0]
        build = command.call_args_list[1].args[0]
        self.assertIn("-DFINVOICE_ENABLE_SANITIZERS=ON", configure)
        self.assertIn("-DCMAKE_CXX_COMPILER=g++", configure)
        self.assertIn("-DFINVOICE_TEST_FILTER=~[regression]", configure)
        self.assertEqual(configure[configure.index("-B") + 1], build[build.index("--build") + 1])
        self.assertEqual(build[build.index("--config") + 1], "Debug")
        self.assertEqual(command.call_args_list[-1].args[0][-1], "~[regression]")
        self.assertIn("detect_leaks=1", command.call_args_list[-1].args[2]["ASAN_OPTIONS"])

    def test_main_defaults_to_all_tests_and_does_not_whitelist_known_failures(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix.shutil, "which", side_effect=lambda name: "/tools/" + name):
                with patch.object(run_matrix, "run_command", return_value=0):
                    with patch.object(run_matrix, "run_configuration", return_value={
                            "status": "failed", "stage": "tests", "returncode": 41}) as configuration:
                        with redirect_stdout(io.StringIO()):
                            code = run_matrix.main(["--build-root", directory, "--compiler", "g++"])
            self.assertEqual(code, 1)
            self.assertEqual(configuration.call_count, 2)
            for call in configuration.call_args_list:
                self.assertEqual(call.kwargs["selection"], "")
            self.assertEqual({call.kwargs["mode"] for call in configuration.call_args_list}, {"debug", "release"})

    def test_missing_requested_compiler_is_an_error_before_creating_builds(self):
        with tempfile.TemporaryDirectory() as directory:
            lookup = lambda name: None if name == "missing-compiler" else "/tools/" + name
            with patch.object(run_matrix.shutil, "which", side_effect=lookup):
                with redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as error:
                    run_matrix.main(["--build-root", directory, "--compiler", "missing-compiler"])
            self.assertEqual(error.exception.code, 2)
            self.assertEqual(list(Path(directory).iterdir()), [])

    def test_dependency_environment_is_isolated_from_ambient_catch_prefix(self):
        original = {"CATCH2_INSTALL_DIR": "/wrong", "Catch2_DIR": "/wrong/config",
                    "PKG_CONFIG_PATH": "/existing"}
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix, "run_command", return_value=0) as command:
                with patch.object(run_matrix, "read_junit", return_value=dict(entries=1, failures=0, errors=0, skipped=0)):
                    self.configuration(directory, environment=original,
                                       dependency={"label": "v3", "pkgconfig": "/selected"})
        for call in command.call_args_list:
            environment = call.args[2]
            self.assertNotIn("CATCH2_INSTALL_DIR", environment)
            self.assertNotIn("Catch2_DIR", environment)
            self.assertEqual(environment["PKG_CONFIG_PATH"], "/selected" + run_matrix.os.pathsep + "/existing")
        self.assertEqual(original, {"CATCH2_INSTALL_DIR": "/wrong", "Catch2_DIR": "/wrong/config",
                                    "PKG_CONFIG_PATH": "/existing"})

    def test_relative_tool_paths_are_resolved_before_changing_build_directories(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix.shutil, "which", side_effect=lambda name: "tools/" + name):
                with patch.object(run_matrix, "run_command", return_value=0):
                    with patch.object(run_matrix, "run_configuration", return_value={
                            "status": "passed", "stage": "tests", "returncode": 0}) as configuration:
                        with redirect_stdout(io.StringIO()):
                            code = run_matrix.main(["--build-root", directory, "--compiler", "g++"])
            self.assertEqual(code, 0)
            for call in configuration.call_args_list:
                for name in ("cmake", "compiler"):
                    self.assertTrue(Path(call.kwargs[name]).is_absolute())

    def test_executable_manifest_supports_generator_specific_layouts(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            executable = root / "test" / "Debug" / "finvoice3_tests"
            executable.parent.mkdir(parents=True)
            executable.touch()
            manifest = root / "test-executable-Debug.txt"
            manifest.write_text(str(executable) + "\n", encoding="utf-8")
            self.assertEqual(run_matrix.read_test_executable(root, "Debug"), executable)
            for invalid in ("", "relative/path", str(root / "missing")):
                manifest.write_text(invalid, encoding="utf-8")
                with self.assertRaises(ValueError):
                    run_matrix.read_test_executable(root, "Debug")

    def test_missing_executable_manifest_prevents_test_execution(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix, "run_command", return_value=0) as command:
                with patch.object(run_matrix, "read_test_executable", side_effect=FileNotFoundError("no manifest")):
                    result = run_matrix.run_configuration(
                        source=Path(directory), directory=Path(directory) / "row",
                        cmake="cmake", compiler="g++", mode="debug", dependency={},
                        environment={}, jobs=2, selection="", seed=12345)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["stage"], "locate-tests")
        self.assertIn("no manifest", result["execution_error"])
        self.assertEqual(command.call_count, 2)

    def test_generator_selection_is_forwarded_without_shell_splitting(self):
        with tempfile.TemporaryDirectory() as directory:
            with patch.object(run_matrix, "run_command", return_value=0) as command:
                with patch.object(run_matrix, "read_junit", return_value=dict(entries=1, failures=0, errors=0, skipped=0)):
                    result = self.configuration(directory, generator="Unix Makefiles")
        self.assertEqual(result["status"], "passed")
        self.assertEqual(command.call_args_list[0].args[0][-2:], ["-G", "Unix Makefiles"])


if __name__ == "__main__":
    unittest.main()
