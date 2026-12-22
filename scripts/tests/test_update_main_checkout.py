"""scripts/update_main_checkout.sh against throwaway repositories."""
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parents[1] / "update_main_checkout.sh"


def find_bash():
    # on Windows, `bash` on PATH can be WSL's: use the one that came with git
    if os.name == "nt":
        git = shutil.which("git")
        for parent in pathlib.Path(git).parents if git else ():
            if (parent / "bin" / "bash.exe").exists():
                return str(parent / "bin" / "bash.exe")
        return None
    return shutil.which("bash")


BASH = find_bash()


@unittest.skipUnless(BASH, "needs bash")
class UpdateMainCheckout(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(self.tmp.cleanup)
        root = pathlib.Path(self.tmp.name)
        self.env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        self.env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1",
                        GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.com",
                        GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.com")
        self.seed, self.main = root / "seed", root / "main"
        self.seed.mkdir()
        self.git(self.seed, "init", "-q", "-b", "pi-port")
        self.commit(self.seed, "a.txt", "one")
        self.git(root, "clone", "-q", "-o", "pi", str(self.seed), str(self.main))
        self.commit(self.seed, "a.txt", "two")

    def git(self, cwd, *args):
        return subprocess.run(["git", *args], cwd=cwd, env=self.env, check=True,
                              capture_output=True, text=True).stdout.strip()

    def commit(self, repo, name, text):
        (repo / name).write_text(text)
        self.git(repo, "add", name)
        self.git(repo, "commit", "-q", "-m", text)

    def run_script(self, cwd=None):
        done = subprocess.run([BASH, str(SCRIPT)], cwd=cwd or self.main, env=self.env,
                              capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        return done.stdout

    def head(self, repo):
        return self.git(repo, "rev-parse", "HEAD")

    def assert_left_alone(self, out, before, reason):
        self.assertIn("NOT UPDATED, 1 commit(s) behind", out)
        self.assertIn(reason, out)
        self.assertEqual(self.head(self.main), before)

    def test_updates_then_says_nothing(self):
        self.assertIn("updated by 1 commit(s)", self.run_script())
        self.assertEqual(self.head(self.main), self.head(self.seed))
        self.assertEqual(self.run_script(), "")

    def test_updates_the_main_checkout_from_another_worktree(self):
        other = self.main.parent / "other"
        self.git(self.main, "worktree", "add", "-q", "--detach", str(other))
        before = self.head(other)
        self.assertIn("updated by 1", self.run_script(cwd=other))
        self.assertEqual(self.head(self.main), self.head(self.seed))
        self.assertEqual(self.head(other), before)

    def test_unrelated_edits_are_kept_and_the_update_goes_in(self):
        (self.main / "notes.txt").write_text("mine")
        self.assertIn("updated by 1", self.run_script())
        self.assertEqual((self.main / "notes.txt").read_text(), "mine")

    def test_edits_in_the_way_stop_the_update(self):
        before = self.head(self.main)
        (self.main / "a.txt").write_text("mine")
        self.assert_left_alone(self.run_script(), before, "uncommitted files")
        self.assertEqual((self.main / "a.txt").read_text(), "mine")

    def test_local_commits_stop_the_update(self):
        self.commit(self.main, "b.txt", "mine")
        self.assert_left_alone(self.run_script(), self.head(self.main), "1 local commit(s)")

    def test_another_branch_stops_the_update(self):
        self.git(self.main, "switch", "-q", "-c", "work")
        self.assert_left_alone(self.run_script(), self.head(self.main), "it is on work")

    def test_failed_fetch_is_reported_and_does_not_fail(self):
        self.git(self.main, "fetch", "-q", "pi")
        self.git(self.main, "remote", "set-url", "pi", str(self.main.parent / "gone"))
        out = self.run_script()
        self.assertIn("could not fetch pi", out)
        self.assertIn("updated by 1", out)

    def test_clone_without_our_remote_is_ignored(self):
        self.git(self.main, "remote", "rename", "pi", "origin")
        self.assertEqual(self.run_script(), "")


if __name__ == "__main__":
    unittest.main()
