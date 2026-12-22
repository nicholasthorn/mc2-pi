"""scripts/native_source.sh: a build's copy of the source follows the checkout."""
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parents[1] / "native_source.sh"
TOOLS = os.name != "nt" and all(map(shutil.which, ("bash", "git", "rsync", "flock", "tar")))


@unittest.skipUnless(TOOLS, "needs Linux with git and rsync")
class NativeSource(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = pathlib.Path(tmp.name).resolve()
        self.env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        self.env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1",
                        GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.com",
                        GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.com")
        self.repo, self.tree = root / "a checkout", root / "tree"
        self.src = self.tree / "src"
        self.repo.mkdir()
        self.tree.mkdir()
        self.git("init", "-q")
        self.write(".gitignore", "*.cmake\nbuild/\n")
        self.write("a.cpp", "one\r\n")
        self.write("old name.h", "x\n")
        self.write("cmake/kept.cmake", "tracked though ignored\n")
        self.git("add", "-f", ".")
        self.git("commit", "-q", "-m", "first")

    def git(self, *args):
        return subprocess.run(["git", *args], cwd=self.repo, env=self.env, check=True,
                              capture_output=True, text=True).stdout

    def write(self, name, text):
        path = self.repo / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(text.encode())

    def run_script(self, copy="1", repo=None):
        return subprocess.run(["bash", str(SCRIPT), str(repo or self.repo), str(self.tree)],
                              env={**self.env, "MC2_NATIVE_SOURCE": copy},
                              capture_output=True, text=True)

    def sync(self, copy="1"):
        done = self.run_script(copy)
        self.assertEqual(done.returncode, 0, done.stderr)
        return done.stdout.strip()

    def files(self):
        return sorted(str(p.relative_to(self.src)) for p in self.src.rglob("*")
                      if p.is_file() and p.name != ".mc2-version")

    def test_copies_what_git_knows_and_new_files_but_not_ignored_ones(self):
        self.write("new.cpp", "untracked")
        self.write("build/a.o", "ignored")
        self.write("big.zip", "for Windows")
        self.assertEqual(self.sync(), str(self.src))
        self.assertEqual(self.files(),
                         [".gitignore", "a.cpp", "cmake/kept.cmake", "new.cpp", "old name.h"])
        self.assertEqual((self.src / "a.cpp").read_bytes(), b"one\r\n")

    def test_follows_edits_and_deletions_and_leaves_the_rest_untouched(self):
        self.sync()
        for name in self.files():
            os.utime(self.src / name, (1000, 1000))
        self.write("a.cpp", "two")
        (self.repo / "old name.h").unlink()
        self.sync()
        self.assertEqual((self.src / "a.cpp").read_text(), "two")
        self.assertGreater((self.src / "a.cpp").stat().st_mtime, 1000)
        self.assertEqual((self.src / "cmake/kept.cmake").stat().st_mtime, 1000)
        self.assertNotIn("old name.h", self.files())

    def test_names_the_version_a_build_would_ask_git_for(self):
        self.sync()
        self.assertEqual((self.src / ".mc2-version").read_text(),
                         self.git("describe", "--tags", "--always", "--dirty"))

    def test_undoes_edits_made_in_the_copy(self):
        self.sync()
        (self.src / "a.cpp").write_text("stray")
        self.sync()
        self.assertEqual((self.src / "a.cpp").read_bytes(), b"one\r\n")

    def test_leaves_the_checkout_and_its_index_alone(self):
        self.write("a.cpp", "staged")
        self.git("add", "a.cpp")
        self.write("a.cpp", "then edited")
        self.write("new.cpp", "untracked")
        before = self.git("status", "--porcelain"), self.git("diff", "--cached")
        self.sync()
        self.assertEqual((self.git("status", "--porcelain"), self.git("diff", "--cached")), before)
        self.assertEqual(list((self.repo / ".git").glob("*native-source*")), [])
        self.assertEqual((self.src / "a.cpp").read_text(), "then edited")

    def test_an_older_tree_changes_from_link_to_copy_and_the_checkout_survives(self):
        self.assertEqual(self.sync("0"), str(self.repo))
        self.assertTrue(self.src.is_symlink())
        self.sync()
        self.assertFalse(self.src.is_symlink())
        self.assertTrue((self.repo / "a.cpp").exists())
        self.sync("0")
        self.assertTrue(self.src.is_symlink())

    def test_a_tree_of_another_checkout_is_refused(self):
        other = self.repo.parent / "other"
        other.mkdir()
        for copy in "0", "1":
            self.sync(copy)
            done = self.run_script(copy, other)
            self.assertEqual(done.returncode, 2)
            self.assertIn("is for " + str(self.repo), done.stderr)

    def test_a_build_directory_configured_by_hand_is_left_alone(self):
        # beside a folder that only happens to be called src
        self.src.mkdir()
        (self.src / "mine").write_text("mine")
        build = self.tree / "gl"
        build.mkdir()
        cache = build / "CMakeCache.txt"
        args = ["bash", str(SCRIPT), str(self.repo), "--build-dir", str(build)]
        env = {**self.env, "MC2_NATIVE_SOURCE": "1"}
        cache.write_text("CMAKE_HOME_DIRECTORY:INTERNAL=%s\n" % self.repo)
        done = subprocess.run(args, env=env, capture_output=True, text=True)
        self.assertEqual((done.returncode, done.stdout.strip()), (0, str(self.repo)))
        self.assertEqual((self.src / "mine").read_text(), "mine")
        # and one whose source is that src is brought up to date
        shutil.rmtree(self.src)
        cache.write_text("CMAKE_HOME_DIRECTORY:INTERNAL=%s\n" % self.src)
        done = subprocess.run(args, env=env, capture_output=True, text=True)
        self.assertEqual((done.returncode, done.stdout.strip()), (0, str(self.src)), done.stderr)
        self.assertIn("a.cpp", self.files())

    def test_a_folder_it_did_not_make_is_refused(self):
        self.src.mkdir()
        (self.src / "mine").write_text("mine")
        self.assertEqual(self.run_script().returncode, 2)
        self.assertEqual((self.src / "mine").read_text(), "mine")


if __name__ == "__main__":
    unittest.main()
