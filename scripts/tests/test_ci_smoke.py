#!/usr/bin/env python3
"""Tests for the scripts behind smoke.yml: ci_last_green.sh, ci_smoke_report.sh
and ci_multiplayer.sh, in a made-up repository with a stand-in for gh.

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import subprocess
import sys
import tempfile
import unittest

SCRIPTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')

# Answers each gh command from a file, as gh would after --jq, and logs the
# commands that change something, with the text they would post.
GH = '''#!/bin/bash
d="$(dirname "$0")"
case "$1 $2" in
    "issue create"|"issue comment"|"issue close")
        echo "$1 $2 $3" >> "$d/log"
        while [ $# -gt 0 ]; do [ "$1" = --body-file ] && cat "$2" >> "$d/log"; shift; done ;;
    "issue list")       # GitHub finds a bot's issues by this name only, not by the "app/" one gh prints
        case " $* " in *" --author github-actions[bot] "*) cat "$d/issue-list" 2>/dev/null ;; esac ;;
    *) cat "$d/$1-$2" 2>/dev/null ;;
esac
exit 0
'''


@unittest.skipIf(sys.platform == 'win32', 'bash scripts, run on Linux')
class CiSmokeTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.bin = os.path.join(tmp.name, 'bin')
        self.repo = os.path.join(tmp.name, 'repo')
        os.makedirs(self.bin)
        os.makedirs(self.repo)
        gh = os.path.join(self.bin, 'gh')
        with open(gh, 'w') as f:
            f.write(GH)
        os.chmod(gh, 0o755)
        self.git('init', '-q')
        self.shas = [self.commit('code/a.cpp', n) for n in ('one', 'two @someone (#2)', 'three')]

    def git(self, *args):
        return subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@t', *args], cwd=self.repo,
                              check=True, capture_output=True, text=True).stdout.strip()

    def commit(self, path, subject):
        full = os.path.join(self.repo, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, 'a') as f:
            f.write(subject + '\n')
        self.git('add', '-A')
        self.git('commit', '-q', '-m', subject)
        return self.git('rev-parse', 'HEAD')

    def answer(self, command, text):
        with open(os.path.join(self.bin, command), 'w') as f:
            f.write(text)

    def run_script(self, name, *args):
        env = dict(os.environ, PATH=self.bin + os.pathsep + os.environ['PATH'], GITHUB_REPOSITORY='o/r')
        return subprocess.run(['bash', os.path.join(SCRIPTS, name), *args], cwd=self.repo, env=env,
                              check=True, capture_output=True, text=True).stdout.strip()

    def log(self):
        try:
            with open(os.path.join(self.bin, 'log')) as f:
                return f.read()
        except FileNotFoundError:
            return ''

    def test_last_green_is_the_newest_commit_not_the_newest_run(self):
        one, two, three = self.shas
        self.answer('run-list', f'{one}\n{two}\n' + 'f' * 40 + '\n')
        self.assertEqual(self.run_script('ci_last_green.sh', 'smoke.yml', 'pi-port', three), two)

    def test_last_green_leaves_out_commits_after_head(self):
        one, two, _ = self.shas
        self.answer('run-list', f'{two}\n{one}\n')
        self.assertEqual(self.run_script('ci_last_green.sh', 'smoke.yml', 'pi-port', one), one)

    def test_last_green_is_empty_without_a_pass(self):
        self.assertEqual(self.run_script('ci_last_green.sh', 'smoke.yml', 'pi-port', self.shas[2]), '')

    def test_failure_opens_an_issue_with_what_was_merged(self):
        one, _, three = self.shas
        self.answer('run-view', 'Smoke x64: Smoke\n')
        self.run_script('ci_smoke_report.sh', 'failed', three, '7', '1', one)
        log = self.log()
        self.assertIn('issue create', log)
        self.assertIn('- Smoke x64: Smoke', log)
        self.assertIn('two (at)someone (#2)', log)
        self.assertIn('three', log)
        self.assertNotIn(' one', log)
        self.assertIn(f'<!-- smoke-failed: {three} 1 -->', log)
        self.assertNotIn('Only setup steps', log)

    def test_second_failure_comments(self):
        self.answer('issue-list', '5\n')
        self.answer('run-view', 'Smoke x64: Install dependencies\n')
        self.run_script('ci_smoke_report.sh', 'failed', self.shas[2], '7', '1')
        self.assertIn('issue comment 5', self.log())
        self.assertIn('Only setup steps failed', self.log())
        self.assertIn('No earlier run', self.log())

    def passed(self, head, scope, *failures):
        self.answer('issue-list', '5\n')
        self.answer('issue-view', ''.join(f'text\n<!-- smoke-failed: {s} {n} -->\n' for s, n in failures))
        self.run_script('ci_smoke_report.sh', 'ok', head, '7', str(scope))
        return 'issue close 5' in self.log()

    def test_pass_closes_the_issue(self):
        one, two, three = self.shas
        self.assertTrue(self.passed(three, 1, (one, 1), (two, 1)))

    def test_pass_on_an_older_commit_leaves_it_open(self):
        one, two, three = self.shas
        self.assertFalse(self.passed(two, 3, (one, 1), (three, 1)))

    def test_pass_without_the_failed_steps_leaves_it_open(self):
        self.assertFalse(self.passed(self.shas[2], 1, (self.shas[0], 3)))

    def test_nightly_step_is_recorded(self):
        self.answer('run-view', 'Smoke x64: Exhaustive, a bad network\n')
        self.run_script('ci_smoke_report.sh', 'failed', self.shas[2], '7', '3')
        self.assertIn(f'{self.shas[2]} 3 -->', self.log())

    def test_step_of_the_short_run_needs_only_a_short_run(self):
        self.answer('run-view', 'Smoke x64: Multiplayer, two processes\n')
        self.run_script('ci_smoke_report.sh', 'failed', self.shas[2], '7', '1')
        self.assertIn(f'{self.shas[2]} 1 -->', self.log())

    def test_a_long_list_of_merges(self):
        for n in range(60):
            last = self.commit('code/a.cpp', f'merge {n} ' + 'x' * 2000)
        self.run_script('ci_smoke_report.sh', 'failed', last, '7', '1', self.shas[0])
        self.assertIn('merge 59', self.log())
        self.assertIn(f'{last} 1 -->', self.log())

    def test_nothing_to_do(self):
        self.run_script('ci_smoke_report.sh', 'ok', self.shas[2], '7', '1')
        self.run_script('ci_smoke_report.sh', 'cancelled', self.shas[2], '7', '1')
        self.assertEqual(self.log(), '')

    def test_multiplayer(self):
        one, _, three = self.shas
        mp = lambda base, head: self.run_script('ci_multiplayer.sh', base, head)  # noqa: E731
        self.assertEqual(mp(one, three), 'multiplayer=false')
        self.assertEqual(mp('', three), 'multiplayer=true')
        split = self.commit('code/mover_attack.cpp', 'split')
        self.assertEqual(mp(three, split), 'multiplayer=true')


if __name__ == '__main__':
    unittest.main()
