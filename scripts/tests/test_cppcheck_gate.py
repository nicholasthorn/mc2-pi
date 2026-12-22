#!/usr/bin/env python3
"""Tests for how scripts/cppcheck_gate.py places cppcheck's findings in the
checkout, above all through a build directory's src link
(scripts/configure_build.sh), where every finding was once dropped and the
gate passed whatever the code held.

Run: python3 -m unittest discover -s scripts/tests
"""

import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import cppcheck_gate as gate  # noqa: E402

MESSAGE = "Member variable 'CPrefs::displayNumber' is not initialized in the constructor."


def line(path, severity="warning", check="uninitMemberVar", line_no="12"):
    return gate.SEP.join([path, line_no, severity, check, MESSAGE])


def can_link():
    with tempfile.TemporaryDirectory() as tmp:
        try:
            os.symlink(gate.ROOT, os.path.join(tmp, "src"))
            return True
        except (OSError, NotImplementedError):
            return False


CAN_LINK = can_link()


@contextlib.contextmanager
def build_dir(src, linked=True):
    """A scratch build directory laid out as configure_build.sh makes it:
    TREE/src (a link to src, or nothing there when linked is False) and
    TREE/gl, whose compile_commands.json names two files under TREE/src."""
    with tempfile.TemporaryDirectory() as tree:
        link = os.path.join(tree, "src")
        if linked:
            os.symlink(src, link)
        build = os.path.join(tree, "gl")
        os.mkdir(build)
        with open(os.path.join(build, "compile_commands.json"), "w") as f:
            json.dump([{"directory": build, "file": link + "/code/prefs.cpp"},
                       {"directory": build, "file": link + "/tests/unit/a.cpp"}], f)
        yield link, build


def quietly(fn, *args):
    with contextlib.redirect_stdout(io.StringIO()) as out:
        return fn(*args), out.getvalue()


class ProjectPath(unittest.TestCase):
    def test_a_file_in_the_checkout(self):
        self.assertEqual(gate.project_path(os.path.join(gate.ROOT, "code", "prefs.cpp")),
                         "code/prefs.cpp")

    def test_outside_the_checkout(self):
        outside = os.path.dirname(gate.ROOT)
        self.assertIsNone(gate.project_path(os.path.join(outside, "other", "x.h")))
        self.assertIsNone(gate.project_path(outside))

    def test_a_directory_whose_name_starts_with_dots_is_inside(self):
        self.assertEqual(gate.project_path(os.path.join(gate.ROOT, "..x", "a.h")), "..x/a.h")

    @unittest.skipUnless(CAN_LINK, "no symlinks here")
    def test_through_the_build_directory_link(self):
        with build_dir(gate.ROOT) as (link, _):
            self.assertEqual(gate.project_path(os.path.join(link, "code", "prefs.h")),
                             "code/prefs.h")


class CompiledFiles(unittest.TestCase):
    @unittest.skipUnless(CAN_LINK, "no symlinks here")
    def test_the_link_is_named_for_the_excludes(self):
        with build_dir(gate.ROOT) as (link, build):
            compiled, roots = gate.compiled_files(build)
        self.assertEqual(len(compiled), 2)
        self.assertEqual(roots, sorted([gate.ROOT, link]))

    @unittest.skipUnless(CAN_LINK, "no symlinks here")
    def test_a_build_of_another_checkout_checks_nothing(self):
        with tempfile.TemporaryDirectory() as other, build_dir(other) as (_, build):
            with self.assertRaises(SystemExit) as e:
                quietly(gate.compiled_files, build)
        self.assertEqual(e.exception.code, 2)

    def test_no_compile_commands_is_a_failure_not_new_findings(self):
        with tempfile.TemporaryDirectory() as build:
            with self.assertRaises(SystemExit) as e:
                quietly(gate.compiled_files, build)
        self.assertEqual(e.exception.code, 2)

    def test_a_relative_file_is_relative_to_its_directory(self):
        with tempfile.TemporaryDirectory() as build:
            with open(os.path.join(build, "compile_commands.json"), "w") as f:
                json.dump([{"directory": os.path.join(gate.ROOT, "code"),
                            "file": "prefs.cpp"}], f)
            compiled, _ = gate.compiled_files(build)
        self.assertEqual(gate.project_path(compiled[0]), "code/prefs.cpp")

    def test_paths_that_do_not_resolve_check_nothing(self):
        with build_dir(gate.ROOT, linked=False) as (_, build):
            with self.assertRaises(SystemExit) as e:
                quietly(gate.compiled_files, build)
        self.assertEqual(e.exception.code, 2)


class ParseFindings(unittest.TestCase):
    @unittest.skipUnless(CAN_LINK, "no symlinks here")
    def test_findings_through_the_link_are_kept(self):
        with build_dir(gate.ROOT) as (link, _):
            findings, outside = gate.parse_findings(line(os.path.join(link, "code", "prefs.h")))
        self.assertEqual(outside, [])
        self.assertEqual(list(findings),
                         [gate.key("code/prefs.h", "warning", "uninitMemberVar", MESSAGE)])

    def test_system_headers_notes_and_excluded_dirs(self):
        stderr = "\n".join([
            line("/usr/include/stdio.h"),
            line("nofile", severity="information", check="checkersReport", line_no="0"),
            line(os.path.join(gate.ROOT, "tests", "unit", "a.cpp")),
            "a line that is not a finding",
        ])
        findings, outside = gate.parse_findings(stderr)
        self.assertEqual(outside, ["/usr/include/stdio.h"])
        self.assertEqual(len(findings), 0)


@unittest.skipUnless(CAN_LINK, "no symlinks here")
class Run(unittest.TestCase):
    def run_with(self, stderr_for):
        """run_cppcheck on a linked build directory, cppcheck replaced by one
        that prints stderr_for(link)."""
        with build_dir(gate.ROOT) as (link, build):
            result = subprocess.CompletedProcess([], 0, stdout="", stderr=stderr_for(link))
            with mock.patch.object(gate.subprocess, "run", return_value=result) as run:
                findings, out = quietly(gate.run_cppcheck, build, [], 1)
        return findings, run.call_args[0][0], link, out

    def test_findings_through_the_link_are_counted(self):
        findings, cmd, link, out = self.run_with(
            lambda link: line("/usr/include/stdio.h") + "\n" + line(link + "/code/prefs.h"))
        self.assertEqual(sum(findings.values()), 1)
        self.assertIn("1 finding(s) outside", out)
        self.assertIn("-i" + os.path.join(gate.ROOT, "tests"), cmd)
        self.assertIn("-i" + os.path.join(link, "tests"), cmd)

    def test_no_findings_is_a_pass(self):
        findings, _, _, out = self.run_with(lambda link: "")
        self.assertEqual(len(findings), 0)
        self.assertEqual(out, "")


class NinjaDeps(unittest.TestCase):
    def deps_from(self, stdout, returncode=0):
        result = subprocess.CompletedProcess([], returncode, stdout=stdout, stderr="")
        with mock.patch.object(gate.subprocess, "run", return_value=result):
            return gate.ninja_deps(gate.ROOT)

    def test_each_record_maps_its_source_to_what_it_read(self):
        root = gate.ROOT.replace("\\", "/")
        deps = self.deps_from(
            "CMakeFiles/mc2.dir/code/prefs.cpp.o: #deps 3, deps mtime 1 (VALID)\n"
            "    %s/code/prefs.cpp\n"
            "    code/prefs.h\n"          # relative to the build directory
            "    /usr/include/stdio.h\n"  # outside: dropped
            "\n"
            "gui/CMakeFiles/gui.dir/asystem.cpp.o: #deps 2, deps mtime 1 (VALID)\n"
            "    %s/gui/asystem.cpp\n"
            "    %s/gui/asystem.h\n" % (root, root, root))
        self.assertEqual(deps, {"code/prefs.cpp": {"code/prefs.h"},
                                "gui/asystem.cpp": {"gui/asystem.h"}})

    def test_not_a_ninja_build_has_none(self):
        self.assertEqual(self.deps_from("ninja: error: loading 'build.ninja'", 1), {})


class Includers(unittest.TestCase):
    SOURCES = ["code/a.cpp", "code/prefs.cpp", "code/b.cpp", "code/c.cpp",
               "tests/unit/test_prefs.cpp"]
    TEXT = {"code/a.cpp": ("mclib.h",), "code/prefs.cpp": ("prefs.h",),
            "code/b.cpp": ("../code/prefs.h",), "code/c.cpp": ("other.h",),
            "tests/unit/test_prefs.cpp": ("prefs.h",),
            "mclib/mclib.h": ("prefs.h",), "code/other.h": ()}

    def includers(self, deps, limit=8, skip=()):
        compiled = [os.path.join(gate.ROOT, s) for s in self.SOURCES]
        with mock.patch.object(gate, "compiled_files", return_value=(compiled, [gate.ROOT])), \
             mock.patch.object(gate, "ninja_deps", return_value=deps), \
             mock.patch.object(gate, "header_files", return_value=["mclib/mclib.h", "code/other.h"]), \
             mock.patch.object(gate, "included_names", side_effect=self.TEXT.get):
            return gate.includers("build", ["code/prefs.h"], limit, skip)

    def test_from_ninja_deps_own_cpp_first_then_direct_includers(self):
        deps = {s: {"code/prefs.h"} for s in self.SOURCES}
        deps["code/c.cpp"] = {"code/other.h"}
        self.assertEqual(self.includers(deps),
                         (["code/prefs.cpp", "code/b.cpp", "code/a.cpp"], 3, "ninja deps"))

    def test_limited_but_counted(self):
        deps = {s: {"code/prefs.h"} for s in self.SOURCES}
        self.assertEqual(self.includers(deps, limit=1),
                         (["code/prefs.cpp"], 4, "ninja deps"))

    def test_skipped_files_take_no_place(self):
        deps = {s: {"code/prefs.h"} for s in self.SOURCES}
        self.assertEqual(self.includers(deps, limit=1, skip=["code/prefs.cpp"]),
                         (["code/b.cpp"], 4, "ninja deps"))

    def test_without_ninja_deps_the_include_lines_through_headers(self):
        # a.cpp reaches prefs.h only through mclib.h: found, after the direct ones
        self.assertEqual(self.includers({}),
                         (["code/prefs.cpp", "code/b.cpp", "code/a.cpp"], 3, "#include lines"))


class DefaultJobs(unittest.TestCase):
    def jobs(self, level, processors=16):
        env = {} if level is None else {"CMAKE_BUILD_PARALLEL_LEVEL": level}
        with mock.patch.dict(os.environ, env), \
                mock.patch.object(gate.os, "cpu_count", return_value=processors):
            if level is None:
                os.environ.pop("CMAKE_BUILD_PARALLEL_LEVEL", None)
            return gate.default_jobs()

    def test_the_builds_limit_is_cppchecks_too(self):
        self.assertEqual(self.jobs("3"), 3)

    def test_half_the_processors_without_one(self):
        self.assertEqual(self.jobs(None), 8)
        self.assertEqual(self.jobs(None, processors=1), 1)
        self.assertEqual(self.jobs(None, processors=None), 1)

    def test_a_limit_that_is_no_number_is_ignored(self):
        for level in ("", "0", "many", "-2"):
            self.assertEqual(self.jobs(level), 8, level)


if __name__ == "__main__":
    unittest.main()
