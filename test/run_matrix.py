"""Build/run isolated CMake test configurations without hiding failures."""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET


def labelled_path(value):
    label, separator, path = value.partition("=")
    if not separator or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", label) or not path:
        raise argparse.ArgumentTypeError("expected LABEL=PATH with a safe directory label")
    resolved = Path(path).expanduser().resolve()
    if not resolved.is_dir():
        raise argparse.ArgumentTypeError(f"directory does not exist: {resolved}")
    return label, str(resolved)


def positive_integer(value):
    number = int(value)
    if number < 1:
        raise argparse.ArgumentTypeError("must be positive")
    return number


def sanitizer_environment(environment):
    result = environment.copy()
    required = {
        "ASAN_OPTIONS": "detect_leaks=1:halt_on_error=1:exitcode=86",
        "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1:exitcode=87",
    }
    for name, options in required.items():
        result[name] = ":".join(filter(None, [result.get(name), options]))
    return result


def read_junit(path):
    root = ET.parse(path).getroot()
    cases = list(root.iter("testcase"))
    skipped = sum(case.find("skipped") is not None for case in cases)
    if not cases or skipped == len(cases):
        raise ValueError("JUnit report contains no executed test cases")
    return {
        "entries": len(cases),
        "failures": sum(len(case.findall("failure")) for case in cases),
        "errors": sum(len(case.findall("error")) for case in cases),
        "skipped": skipped,
    }


def cmake_arguments(compiler, mode, dependency, selection=""):
    configuration = "Release" if mode == "release" else "Debug"
    arguments = [
        f"-DCMAKE_CXX_COMPILER={compiler}",
        f"-DCMAKE_BUILD_TYPE={configuration}",
        "-DBUILD_TESTING=ON",
        "-DFINVOICE_ENABLE_SANITIZERS=" + ("ON" if mode == "sanitize" else "OFF"),
        f"-DFINVOICE_TEST_FILTER={selection}",
    ]
    if dependency.get("prefix"):
        arguments += ["-DFINVOICE_CATCH2_DISCOVERY=CONFIG",
                      f"-DFINVOICE_CATCH2_PREFIX={dependency['prefix']}"]
    elif dependency.get("pkgconfig"):
        arguments += ["-DFINVOICE_CATCH2_DISCOVERY=PKGCONFIG"]
    else:
        arguments += ["-DFINVOICE_CATCH2_DISCOVERY=AUTO"]
    return arguments


def read_test_executable(directory, configuration):
    manifest = directory / f"test-executable-{configuration}.txt"
    value = manifest.read_text(encoding="utf-8").strip()
    executable = Path(value)
    if not value or not executable.is_absolute() or not executable.is_file():
        raise ValueError(f"invalid test executable manifest: {manifest}")
    return executable


def run_command(command, directory, environment, log):
    with log.open("w", encoding="utf-8") as output:
        output.write(shlex.join([str(part) for part in command]) + "\n")
        output.flush()
        try:
            result = subprocess.run(command, cwd=directory, env=environment,
                                    stdin=subprocess.DEVNULL, stdout=output,
                                    stderr=subprocess.STDOUT, check=False)
            return result.returncode
        except OSError as error:
            output.write(str(error) + "\n")
            return 127


def run_configuration(source, directory, cmake, compiler, mode,
                      dependency, environment, jobs, selection, seed, generator=None):
    directory.mkdir()
    result = {
        "directory": str(directory), "compiler": compiler, "mode": mode,
        "catch2": dependency, "status": "failed", "stage": "configure",
    }
    environment = environment.copy()
    for name in ("CATCH2_INSTALL_DIR", "Catch2_DIR", "Catch2_ROOT", "CATCH2_ROOT"):
        environment.pop(name, None)
    if dependency.get("pkgconfig"):
        environment["PKG_CONFIG_PATH"] = os.pathsep.join(filter(None, [
            dependency["pkgconfig"], environment.get("PKG_CONFIG_PATH")]))
    if mode == "sanitize":
        environment = sanitizer_environment(environment)

    configuration = "Release" if mode == "release" else "Debug"
    command = [cmake, "-S", str(source), "-B", str(directory)]
    command.extend(cmake_arguments(compiler, mode, dependency, selection))
    if generator:
        command.extend(["-G", generator])
    build = [cmake, "--build", str(directory), "--config", configuration, "--parallel", str(jobs)]
    for stage, arguments in [("configure", command), ("build", build)]:
        result["stage"] = stage
        code = run_command(arguments, directory, environment, directory / f"{stage}.log")
        result["returncode"] = code
        if code != 0:
            return result

    result["stage"] = "locate-tests"
    try:
        executable = read_test_executable(directory, configuration)
    except (OSError, ValueError) as error:
        result["execution_error"] = str(error)
        return result

    result["stage"] = "tests"
    report = directory / "test-results.xml"
    command = [str(executable), "--reporter", "junit", "--out", str(report),
               "--order", "rand", "--rng-seed", str(seed)]
    if selection:
        command.append(selection)
    # Run away from both source and executable directories to exercise schema paths.
    code = run_command(command, directory, environment, directory / "tests.log")
    result["returncode"] = code
    result["report"] = str(report)
    try:
        result["junit"] = read_junit(report)
    except (OSError, ValueError, ET.ParseError) as error:
        result["report_error"] = str(error)
        return result
    if code == 0 and not result["junit"]["failures"] and not result["junit"]["errors"]:
        result["status"] = "passed"
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-root", required=True, type=Path,
                        help="parent for a fresh run directory; existing builds are never reused")
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--generator", help="optional CMake generator (otherwise CMake's default)")
    parser.add_argument("--compiler", action="append", help="repeatable C++ compiler executable")
    parser.add_argument("--catch2-prefix", action="append", type=labelled_path, default=[],
                        metavar="LABEL=PREFIX")
    parser.add_argument("--catch2-pkgconfig", action="append", type=labelled_path, default=[],
                        metavar="LABEL=PC_DIRECTORY")
    parser.add_argument("--sanitize", action="store_true", help="also run an ASan/UBSan debug build")
    parser.add_argument("--jobs", type=positive_integer, default=2)
    parser.add_argument("--test-filter", default="", help="default: run the full suite, including regressions")
    parser.add_argument("--seed", type=positive_integer, default=12345)
    args = parser.parse_args(argv)
    if os.name != "posix":
        parser.error("this runner's compiler selection currently supports POSIX hosts only")

    compilers = args.compiler or [name for name in ("g++", "clang++") if shutil.which(name)]
    if not compilers:
        parser.error("no GCC/Clang C++ compiler found; use --compiler")
    tools = {name: shutil.which(name) for name in [args.cmake] + compilers}
    for name, path in tools.items():
        if not path:
            parser.error(f"requested executable not found: {name}")
        tools[name] = str(Path(path).absolute())
    dependencies = [dict(label=label, prefix=path) for label, path in args.catch2_prefix]
    dependencies += [dict(label=label, pkgconfig=path) for label, path in args.catch2_pkgconfig]
    dependencies = dependencies or [dict(label="system")]
    labels = [item["label"] for item in dependencies]
    if len(set(labels)) != len(labels):
        parser.error("Catch2 labels must be unique across discovery methods")

    source = Path(__file__).resolve().parents[1]
    build_root = args.build_root.expanduser().resolve()
    build_root.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix="finvoice-matrix-", dir=build_root))
    summary = {
        "source": str(source), "directory": str(run), "test_filter": args.test_filter or "all",
        "cmake": tools[args.cmake], "generator": args.generator,
        "compilers": [tools[name] for name in compilers], "seed": args.seed, "results": [],
    }
    run_command([tools[args.cmake], "--version"], run, os.environ.copy(), run / "cmake-version.log")
    print(f"Build matrix: {run}", flush=True)
    modes = ["debug", "release"] + (["sanitize"] if args.sanitize else [])
    for index, name in enumerate(compilers, 1):
        compiler = str(Path(tools[name]).absolute())
        version = run / f"compiler-{index}-version.log"
        run_command([compiler, "--version"], run, os.environ.copy(), version)
        for dependency in dependencies:
            for mode in modes:
                directory = run / f"compiler-{index}-{dependency['label']}-{mode}"
                result = run_configuration(source=source, directory=directory,
                                           cmake=tools[args.cmake], compiler=compiler, mode=mode,
                                           dependency=dependency, environment=os.environ.copy(),
                                           jobs=args.jobs, selection=args.test_filter,
                                           seed=args.seed, generator=args.generator)
                summary["results"].append(result)
                (run / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
                print(f"{result['status'].upper()}: {name} / {dependency['label']} / {mode} "
                      f"({result['stage']}, exit {result['returncode']})", flush=True)
    failed = sum(result["status"] != "passed" for result in summary["results"])
    print(f"{len(summary['results']) - failed} passed, {failed} failed; summary: {run / 'summary.json'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
