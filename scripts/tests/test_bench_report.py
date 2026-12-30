import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bench_report as report


class ReportTests(unittest.TestCase):
    def test_signal_and_budget(self):
        self.assertEqual(report.signal([10], [15]), "single run")
        self.assertEqual(report.signal([10, 11], [11, 12]), "within spread")
        self.assertEqual(report.signal([10, 10], [13, 14]), "slower")
        self.assertEqual(report.signal([13, 14], [10, 10]), "faster")

    def test_p95_and_missing_gpu(self):
        frames = [{"total_ms": str(i), "gpu_ms": "", "state": "a"} for i in range(1, 101)]
        stats = report.measure(frames)
        self.assertEqual(stats["p95"], 95)
        self.assertEqual(stats["p99"], 99)
        self.assertNotIn("gpu_ms", stats)
        frames[1]["gpu_ms"] = "1.25"
        self.assertEqual(report.measure(frames)["gpu_ms"], 1.25)
        frames[1]["total_ms"] = "nan"
        with self.assertRaises(ValueError):
            report.measure(frames)

    def test_thumbnail(self):
        tga = bytes([0, 0, 2]) + bytes(9) + bytes([1, 0, 1, 0, 24, 0, 3, 2, 1])
        self.assertTrue(report.png(tga).startswith(b"\x89PNG"))
        with self.assertRaises(ValueError):
            report.png(tga[:-1])

    def test_report_pairs_repeats_and_escapes_names(self):
        import json
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in ("stock", "default"):
                dest = root / "forest" / name / "run-01"
                logs = dest / "logs"
                logs.mkdir(parents=True)
                meta = dict(profile=name, control=None if name == "stock" else "stock",
                            scenario="forest", run=1, binary_sha256="abc", settings={},
                            scenario_sha256="def", detail_texture=True, api="gl", build_type="Release", fov=None)
                (dest / "trial.json").write_text(json.dumps(meta))
                (dest / "results.csv").write_text(
                    "status,frames,commit,host,renderer,display,vsync,gl_renderer,mission,governor,options_cfg\n"
                    "PASS,2,abc,<host>,cpu,xvfb,0,mesa,m,default,cfg\n")
                (dest / "segments.csv").write_text("status,frames,segment\nPASS,2,grass\n")
                (logs / "a.frames.csv").write_text(
                    "frame,total_ms,state,segment\n0,10,a,0\n1,11,b,0\n")
                (logs / "a.frames_grass.tga").write_bytes(
                    bytes([0, 0, 2]) + bytes(9) + bytes([1, 0, 1, 0, 24, 0, 3, 2, 1]))
            html = report.render(root, 72)
            self.assertIn("Identical screenshot", html)
            self.assertIn("&lt;host&gt;", html)
            self.assertIn("single run", html)
            self.assertIn("Software rendering", html)
            meta["binary_sha256"] = "different"
            (dest / "trial.json").write_text(json.dumps(meta))
            with self.assertRaisesRegex(ValueError, "binaries"):
                report.render(root, 72)
            meta["run"] = 2
            (dest / "trial.json").write_text(json.dumps(meta))
            with self.assertRaisesRegex(ValueError, "unpaired"):
                report.render(root, 72)
