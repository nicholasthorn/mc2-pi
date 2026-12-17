#!/usr/bin/env python3
"""Tests for how scripts/cppcheck_gate.py places cppcheck's findings in the
checkout, above all through a build directory's src link
(scripts/configure_build.sh), where every finding was once dropped and the
gate passed whatever the code held.

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import cppcheck_gate as gate  # noqa: E402


def line(path, check="uninitMemberVar", severity="warning", line_no="12"):
    return gate.SEP.join([path, line_no, severity, check,
                          "Member variable 'Prefs::displayNumber' is not "
                          "initialized in the constructor."])


def can_link():
    with tempfile.TemporaryDirectory() as tmp:
        try:
            os.symlink(gate.ROOT, os.path.join(tmp, "src"))
            return True
        except (OSError, NotImplementedError):
            return False


class BuildDir:
    """A scratch build directory laid out as configure_build.sh makes it:
    TREE/src, a link to the checkout, and TREE/gl, configured from TREE/src."""

    def __enter__(self):
        self.tmp = tempfile.TemporaryDirectory()
        tree = self.tmp.name
        self.src = os.path.join(tree, "src")
        os.symlink(gate.ROOT, self.src)
        self.build = os.path.join(tree, "gl")
        os.mkdir(self.build)
        with open(os.path.join(self.build, "CMakeCache.txt"), "w") as f:
            f.write("CMAKE_HOME_DIRECTORY:INTERNAL=%s\n" % self.src)
        return self

    def __exit__(self, *exc):
        self.tmp.cleanup()


class ProjectPath(unittest.TestCase):
    def test_a_file_in_the_checkout(self):
        self.assertEqual(gate.project_path(os.path.join(gate.ROOT, "code", "prefs.cpp")),
                         "code/prefs.cpp")

    def test_outside_the_checkout(self):
        outside = os.path.dirname(gate.ROOT)
        self.assertIsNone(gate.project_path(os.path.join(outside, "other", "x.h")))
        self.assertIsNone(gate.project_path(outside))

    def test_a_sibling_whose_name_starts_with_dots_is_inside(self):
        self.assertEqual(gate.project_path(os.path.join(gate.ROOT, "..x", "a.h")), "..x/a.h")

    @unittest.skipUnless(can_link(), "no symlinks here")
    def test_through_the_build_directory_link(self):
        with BuildDir() as b:
            self.assertEqual(gate.project_path(os.path.join(b.src, "code", "prefs.h")),
                             "code/prefs.h")

    @unittest.skipUnless(can_link(), "no symlinks here")
    def test_root_given_through_a_link(self):
        with BuildDir() as b:
            self.assertEqual(gate.project_path(os.path.join(gate.ROOT, "code", "a.cpp"),
                                               root=b.src), "code/a.cpp")


class SourceDirs(unittest.TestCase):
    @unittest.skipUnless(can_link(), "no symlinks here")
    def test_the_link_is_added_for_the_excludes(self):
        with BuildDir() as b:
            self.assertEqual(gate.source_dirs(b.build), [gate.ROOT, b.src])

    def test_a_build_directory_inside_the_checkout(self):
        with tempfile.TemporaryDirectory() as build:
            with open(os.path.join(build, "CMakeCache.txt"), "w") as f:
                f.write("CMAKE_HOME_DIRECTORY:INTERNAL=%s\n" % gate.ROOT)
            self.assertEqual(gate.source_dirs(build), [gate.ROOT])

    def test_another_checkout_is_not_added(self):
        with tempfile.TemporaryDirectory() as build:
            with open(os.path.join(build, "CMakeCache.txt"), "w") as f:
                f.write("CMAKE_HOME_DIRECTORY:INTERNAL=%s\n" % build)
            self.assertEqual(gate.source_dirs(build), [gate.ROOT])

    def test_no_cache(self):
        with tempfile.TemporaryDirectory() as build:
            self.assertEqual(gate.source_dirs(build), [gate.ROOT])


class ParseFindings(unittest.TestCase):
    @unittest.skipUnless(can_link(), "no symlinks here")
    def test_findings_through_the_link_are_kept(self):
        with BuildDir() as b:
            path = os.path.join(b.src, "code", "prefs.h")
            findings, inside, outside = gate.parse_findings(line(path) + "\n")
        self.assertEqual(inside, 1)
        self.assertEqual(outside, [])
        self.assertEqual(list(findings), [gate.key("code/prefs.h", "warning", "uninitMemberVar",
                                                   line("x").split(gate.SEP)[4])])

    def test_system_headers_and_notes(self):
        stderr = "\n".join([
            line("/usr/include/stdio.h"),
            line("nofile", severity="information", check="checkersReport", line_no="0"),
            line(os.path.join(gate.ROOT, "tests", "unit", "a.cpp")),
            "a line that is not a finding",
        ])
        findings, inside, outside = gate.parse_findings(stderr)
        self.assertEqual(outside, ["/usr/include/stdio.h"])
        self.assertEqual(inside, 1)   # in the checkout, then excluded
        self.assertEqual(len(findings), 0)


class Run(unittest.TestCase):
    def run_with(self, stderr, returncode=0):
        result = subprocess.CompletedProcess([], returncode, stdout="", stderr=stderr)
        with tempfile.TemporaryDirectory() as build, \
                mock.patch.object(gate.subprocess, "run", return_value=result) as run:
            findings = gate.run_cppcheck(build, [], 1)
        return findings, run.call_args[0][0]

    def test_every_finding_outside_is_not_a_pass(self):
        with self.assertRaises(SystemExit) as e:
            self.run_with(line("/elsewhere/mc2/code/prefs.h"))
        self.assertEqual(e.exception.code, 2)

    def test_no_findings_is_a_pass(self):
        findings, _ = self.run_with("")
        self.assertEqual(len(findings), 0)

    def test_findings_inside_and_outside(self):
        findings, cmd = self.run_with(line("/usr/include/stdio.h") + "\n"
                                      + line(os.path.join(gate.ROOT, "code", "prefs.h")))
        self.assertEqual(sum(findings.values()), 1)
        self.assertIn("-i" + os.path.join(gate.ROOT, "tests"), cmd)


if __name__ == "__main__":
    unittest.main()
