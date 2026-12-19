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
            spread = max(dx, dy)
            # Subtraction can put equal decimal differences a few ulps apart.
            outside = abs(delta) > spread and not math.isclose(abs(delta), spread)
            if enough and not mismatches and outside:
                if metric in ("draws", "tris"):
                    flag = "more" if delta > 0 else "fewer"
                else:
                    flag = "faster" if (delta > 0) == (metric == "fps") else "slower"
            print(f"{metric:12} {x:10.2f} {dx:8.2f} {y:11.2f} {dy:8.2f} {pct:>10} {flag}")


def read_frames(path):
    samples = []
    with path.open(newline="", encoding="utf-8-sig") as stream:
        reader = csv.DictReader(stream)
        if not {"frame", "total_ms", "segment"} <= set(reader.fieldnames or ()):
            raise ValueError(f"{path}: expected a bench.sh frames CSV")
        for row in reader:
            try:
                frame = int(row["frame"])
                ms = float(row["total_ms"])
                segment = int(row["segment"])
                if frame != len(samples) or ms < 0 or not math.isfinite(ms):
                    raise ValueError
            except (ValueError, TypeError):
                raise ValueError(f"{path} line {reader.line_num}: invalid frame") from None
            samples.append((ms, segment, row.get("state")))
    if len(samples) < 2:
        raise ValueError(f"{path}: need at least two frames")
    return samples


def plot(a, b, output):
    """Plot every sample at a shared scale so short spikes survive."""
    from html import escape

    if output.suffix.lower() != ".svg":
        raise ValueError("--plot requires an .svg filename")
    if output.resolve() in (a.resolve(), b.resolve()):
        raise ValueError("plot output would replace an input")
    left, right = read_frames(a), read_frames(b)
    if len(left) != len(right) or any(x[1] != y[1] for x, y in zip(left, right)):
        raise ValueError("frame counts or segment boundaries differ")
    if any(x[2] != y[2] for x, y in zip(left, right)):
        warn("simulation states differ between traces")
    peak = max(1, max(t for samples in (left, right) for t, _, _ in samples))

    def xpos(i):
        return 80 + 1040 * i / (len(left) - 1)

    # A square-root axis keeps the slow first frame and reveals smaller spikes.
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1160 630">',
           '<rect width="100%" height="100%" fill="white"/>',
           '<g font-family="sans-serif" fill="#193247" font-size="14">',
           '<text x="80" y="36" font-size="22">Frame time (ms) / square-root scale / lower is faster</text>']
    for index, (path, samples, color) in enumerate(
            [(a, left, "#006e82"), (b, right, "#b44816")]):
        base = 295 + index * 265
        values = [row[0] for row in samples]
        label = f"{'AB'[index]}   {escape(path.name[:65])}"
        stats = f"median {median(values):.2f} ms   /   peak {max(values):.2f} ms"
        svg.append(f'<text x="80" y="{base-210}" fill="{color}">{label}</text>')
        svg.append(f'<text x="1120" y="{base-210}" text-anchor="end">{stats}</text>')
        for tick in range(5):
            y = base - 45 * tick
            svg.append(f'<path d="M80 {y}h1040" stroke="#dce4e8"/>')
            svg.append(f'<text x="70" y="{y+5}" text-anchor="end">{peak*(tick/4)**2:.1f}</text>')
        for i, (_, segment, _) in enumerate(samples):
            if i and segment != samples[i-1][1]:
                svg.append(f'<path d="M{xpos(i):.2f} {base}v-180" stroke="#71808b" stroke-dasharray="4 3"/>')
        points = " ".join(f"{xpos(i):.2f},{base-180*math.sqrt(v/peak):.2f}" for i, v in enumerate(values))
        svg.append(f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="1.4"/>')
    intervals = min(5, len(left) - 1)
    for tick in range(intervals + 1):
        i = round(tick * (len(left) - 1) / intervals)
        svg.append(f'<text x="{xpos(i):.2f}" y="583" text-anchor="middle">{i}</text>')
    svg.append('<text x="80" y="615">Gameplay frame   /   dashed lines mark segment changes</text></g></svg>')
    output.write_text("\n".join(svg) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("a", type=Path)
    parser.add_argument("b", type=Path)
    parser.add_argument("--plot", type=Path, metavar="CHART.svg",
                        help="read two *.frames.csv traces instead of summary tables")
    args = parser.parse_args()
    try:
        if args.plot:
            plot(args.a, args.b, args.plot)
        else:
            compare(read_runs(args.a), read_runs(args.b))
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
