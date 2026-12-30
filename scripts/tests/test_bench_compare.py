import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "bench_compare.py"
HEADER = ("commit,host,renderer,display,vsync,options_cfg,mission,scenario,segment,"
          "frames,status,fps,avg_ms,p50_ms,p95_ms,p99_ms,max_ms,logic_ms,render_ms,swap_ms,draws,tris\n")


class Compare(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.a, self.b = [Path(tmp.name) / name for name in ("a.csv", "b.csv")]

    def rows(self, path, values):
        path.write_text(HEADER + "".join(
            f"abc,pc,gl,x,0,cfg,m,s,overview,600,PASS,50,{v},10,12,14,20,4,6,0,20,30\n"
            for v in values))

    def compare(self, *args):
        return subprocess.run([sys.executable, SCRIPT, self.a, self.b, *args],
                              capture_output=True, text=True)

    def test_median_noise_and_failure(self):
        self.rows(self.a, [10, 11, 12])
        self.rows(self.b, [15, 16, 17])
        with self.b.open("a") as stream:
            stream.write("abc,pc,gl,x,0,cfg,m,s,overview,600,FAIL,,,,,,,,,,,\n")
        result = self.compare()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("+45.45%", result.stdout)
        self.assertIn("slower", result.stdout)
        self.assertIn("FAIL", result.stderr)
        self.rows(self.b, [10, 13, 17])
        self.assertNotIn("slower", self.compare().stdout)

    def test_incompatible_and_single_runs(self):
        self.rows(self.a, [10])
        self.rows(self.b, [20])
        self.assertIn("insufficient", self.compare().stdout)
        self.b.write_text(self.b.read_text().replace(",gl,", ",gles,"))
        self.assertIn("renderer", self.compare().stderr)
        self.b.write_text(self.a.read_text())
        self.b.write_text(self.b.read_text().replace("overview", "different"))
        self.assertNotEqual(self.compare().returncode, 0)

    def test_mixed_commits_and_invalid_values(self):
        self.rows(self.a, [10, 11])
        self.rows(self.b, [10, 11])
        for replacement in ("def", "abc"):
            data = self.a.read_text().replace("abc", replacement, 1)
            self.b.write_text(data if replacement == "def" else data.replace(",11,", ",nan,"))
            self.assertNotEqual(self.compare().returncode, 0)

    def test_directory_with_both_renderers_and_plain_runs(self):
        self.rows(self.a, [10, 11])
        data = self.a.read_text().replace("scenario,segment,", "").replace("s,overview,", "")
        folder = self.a.parent
        (folder / "segments.csv").write_text(HEADER)
        (folder / "results.csv").write_text(data + data.split("\n", 1)[1].replace(",gl,", ",cpu,"))
        self.a = self.b = folder
        result = self.compare()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("all/cpu", result.stdout)
        self.assertIn("all/gl", result.stdout)

    def test_changed_settings_and_counts(self):
        self.rows(self.a, [10, 10])
        self.rows(self.b, [15, 15])
        data = self.b.read_text()
        self.b.write_text(data.replace(",cfg,", ",high,"))
        result = self.compare()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("options_cfg", result.stderr)
        self.assertNotIn("slower", result.stdout)
        self.b.write_text(data.replace(",600,", ",500,"))
        self.assertIn("frame counts", self.compare().stderr)

    def test_equal_to_spread_is_noise(self):
        self.rows(self.a, [10.1, 10.2, 10.2])
        self.rows(self.b, [10.3, 10.3, 10.3])
        self.assertNotIn("slower", self.compare().stdout)

    def test_plot_retains_spike_and_checks_alignment(self):
        import xml.etree.ElementTree as ET
        chart = self.a.with_suffix(".svg")
        a = self.a.with_suffix(".frames.csv")
        b = self.b.with_suffix(".frames.csv")
        data = "frame,total_ms,segment,state\n0,10,0,a\n1,90,0,b\n2,10,1,c\n"
        a.write_text(data)
        b.write_text(data.replace("90", "15"))
        self.a, self.b = a, b
        args = ("--plot", chart)
        result = self.compare(*args)
        self.assertEqual(result.returncode, 0, result.stderr)
        root = ET.parse(chart).getroot()
        self.assertEqual(len(root.findall(".//{*}polyline")), 2)
        self.assertIn("90.00", chart.read_text())
        chart.unlink()
        b.write_text(data.replace("2,10,1", "2,10,0"))
        self.assertNotEqual(self.compare(*args).returncode, 0)
        self.assertFalse(chart.exists())
        b.write_text(data.replace("90", "inf"))
        self.assertNotEqual(self.compare(*args).returncode, 0)
        self.assertFalse(chart.exists())
