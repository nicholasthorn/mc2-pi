#!/usr/bin/env python3
"""Compare two bench.sh outputs without pooling unrelated workloads."""
import argparse
import csv
import math
import sys
from collections import defaultdict
from pathlib import Path
from statistics import median

METRICS = "fps avg_ms p50_ms p95_ms p99_ms max_ms logic_ms render_ms swap_ms draws tris".split()
SETTINGS = "host renderer display vsync options_cfg gl_renderer governor".split()


def warn(message):
    print(f"warning: {message}", file=sys.stderr)


def read_runs(path):
    if path.is_dir():
        segments = path / "segments.csv"
        if segments.exists():
            with segments.open(newline="") as stream:
                if next(csv.DictReader(stream), None):
                    path = segments
        if path.is_dir():
            path /= "results.csv"
    groups = defaultdict(list)
    failed = 0
    with path.open(newline="", encoding="utf-8-sig") as stream:
        reader = csv.DictReader(stream)
        fields = set(reader.fieldnames or ())
        missing = set(METRICS + ["mission", "status", "frames", "commit", *SETTINGS[:5]]) - fields
        if ("scenario" in fields) != ("segment" in fields):
            raise ValueError(f"{path}: incomplete segment header")
        if missing:
            raise ValueError(f"{path}: missing {sorted(missing)}")
        for row in reader:
            if row["status"] == "FAIL":
                failed += 1
                continue
            where = f"{path} line {reader.line_num}"
            if row["status"] != "PASS" or None in row or None in row.values():
                raise ValueError(f"{where}: malformed run")
            key = (row["mission"], row.get("scenario", "-"), row.get("segment", "all"), row["renderer"])
            if not all(key) or not row["frames"].isdigit() or int(row["frames"]) < 1:
                raise ValueError(f"{where}: missing workload or invalid frame count")
            for name in METRICS:
                try:
                    value = float(row[name])
                    if not math.isfinite(value) or value < 0:
                        raise ValueError
                except ValueError:
                    raise ValueError(f"{where}: invalid {name}") from None
                row[name] = value
            groups[key].append(row)
    if failed:
        warn(f"{path}: excluded {failed} FAIL rows")
    for key, rows in groups.items():
        for field in ["commit", "frames", "label", *SETTINGS]:
            if len({r.get(field) for r in rows}) > 1:
                raise ValueError(f"{path} {key}: mixed {field}, split the input first")
    return groups


def summary(rows, metric):
    values = [r[metric] for r in rows]
    return median(values), max(values) - min(values)


def compare(a, b):
    common = a.keys() & b.keys()
    if not common:
        raise ValueError("no matching PASS workloads (check mission, scenario, segment and renderer)")
    for key in sorted(a.keys() ^ b.keys()):
        warn(f"skipping unmatched {'/'.join(key)}")
    for key in a:
        if key not in common:
            continue
        left, right = a[key], b[key]
        first, second = left[0], right[0]
        if first["frames"] != second["frames"]:
            raise ValueError(f"{key}: different frame counts")
        mismatches = [k for k in SETTINGS if first.get(k) != second.get(k)]
        if mismatches:
            warn(f"{key}: different {', '.join(mismatches)}, showing deltas only")
        enough = min(len(left), len(right)) >= 2
        print(f"\n{'/'.join(key)}  {first['commit']} ({len(left)}) -> "
              f"{second['commit']} ({len(right)})  {first['frames']} frames")
        if not enough:
            print("insufficient repeats to estimate spread")
        print("metric         A median    range    B median    range     change")
        for metric in METRICS:
            x, dx = summary(left, metric)
            y, dy = summary(right, metric)
            delta = y - x
            pct = f"{delta / x:+.2%}" if x else "n/a"
            flag = ""
            if enough and not mismatches and abs(delta) > max(dx, dy):
                if metric in ("draws", "tris"):
                    flag = "more" if delta > 0 else "fewer"
                else:
                    flag = "faster" if (delta > 0) == (metric == "fps") else "slower"
            print(f"{metric:12} {x:10.2f} {dx:8.2f} {y:11.2f} {dy:8.2f} {pct:>10} {flag}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("a", type=Path)
    parser.add_argument("b", type=Path)
    args = parser.parse_args()
    try:
        compare(read_runs(args.a), read_runs(args.b))
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
