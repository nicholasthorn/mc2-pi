#!/usr/bin/env python3
"""Render a single bench_sweep.py output directory as an offline HTML report."""
import argparse
import base64
import csv
import hashlib
from html import escape
import json
import math
from pathlib import Path
from statistics import median
import struct
import zlib


def png(data):
    """Convert the engine's uncompressed bottom-up BGR screenshots."""
    if len(data) < 18 or data[:3] != bytes([0, 0, 2]) or data[16:18] != bytes([24, 0]):
        raise ValueError("expected a bench TGA24")
    w, h = struct.unpack_from("<HH", data, 12)
    if not w or not h or len(data) != 18 + w*h*3:
        raise ValueError("invalid TGA size")

    def chunk(tag, payload):
        return (struct.pack(">I", len(payload)) + tag + payload
                + struct.pack(">I", zlib.crc32(tag + payload)))

    scan = bytearray()
    for y in reversed(range(h)):
        start = 18 + y*w*3
        row = bytearray(data[start:start+w*3])
        row[0::3], row[2::3] = row[2::3], row[0::3]
        scan.append(0)
        scan.extend(row)
    header = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(scan)) + chunk(b"IEND", b""))


def signal(a, b):
    if min(len(a), len(b)) < 2:
        return "single run"
    delta = median(b) - median(a)
    spread = max(max(x) - min(x) for x in (a, b))
    if abs(delta) <= spread or math.isclose(abs(delta), spread):
        return "within spread"
    return "slower" if delta > 0 else "faster"


def measure(rows):
    stats = {}
    if "total_ms" not in rows[0] or None in rows[0]:
        raise ValueError("invalid frame trace")
    for key in rows[0]:
        if not (key.endswith("_ms") or key in ("draws", "tris")):
            continue
        values = [float(row[key]) for row in rows if row[key] not in ("", None)]
        if not all(math.isfinite(v) and v >= 0 for v in values):
            raise ValueError(f"invalid {key}")
        if key == "gpu_ms":
            stats["GPU coverage %"] = 100 * len(values) / len(rows)
        if key == "total_ms":
            if len(values) != len(rows):
                raise ValueError("missing frame time")
            values.sort()
            for p in (95, 99):
                stats[f"p{p}"] = values[math.ceil(len(values)*p/100)-1]
        if values:
            stats[key] = median(values)
    return stats


def read_csv(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def read_trial(path):
    root = path.parent
    meta = json.loads(path.read_text())
    run, = read_csv(root / "results.csv")
    segments = read_csv(root / "segments.csv")
    traces, = (root / "logs").glob("*.frames.csv")
    rows = read_csv(traces)
    if (not segments or run["status"] != "PASS" or len(rows) != int(run["frames"])
            or any(int(row["frame"]) != i for i, row in enumerate(rows))):
        raise ValueError(f"incomplete run: {root}")
    effective = meta.get("effective", {})
    offset = 0
    for i, seg in enumerate(segments):
        count = int(seg["frames"])
        part = rows[offset:offset+count]
        offset += count
        if (seg["status"] != "PASS" or not part or len(part) != count
                or any(int(row["segment"]) != i for row in part)):
            raise ValueError(f"segment mismatch: {root}")
        if seg["segment"] == "settle":
            continue
        stats = measure(part)
        if "init_ms" in effective:
            stats["init_ms"] = float(effective["init_ms"])
        if "rss_kib" in effective:
            stats["peak MiB"] = float(effective["rss_kib"]) / 1024
        state = hashlib.sha256(",".join(row["state"] for row in part).encode()).hexdigest()
        shot = traces.with_name(traces.stem + "_" + seg["segment"] + ".tga")
        yield (meta["scenario"], seg["segment"]), dict(
            meta=meta, run=run, stats=stats, state=state, count=count, shot=shot,
            trace=[float(row["total_ms"]) for row in part])
    if offset != len(rows):
        raise ValueError(f"unassigned frames: {root}")


def comparisons(root):
    groups = {}
    for trial_dir in root.glob("*/*/run-*"):
        if not (trial_dir / "trial.json").is_file():
            raise ValueError(f"incomplete trial: {trial_dir}")
    for path in sorted(root.glob("*/*/run-*/trial.json")):
        for key, trial in read_trial(path):
            meta = trial["meta"]
            group = groups.setdefault(key, {}).setdefault(meta["profile"], {})
            if meta["run"] in group:
                raise ValueError(f"duplicate run: {path}")
            group[meta["run"]] = trial
    if not groups:
        raise ValueError("no completed sweep trials")
    for key, profiles in groups.items():
        for name, runs in profiles.items():
            control = next(iter(runs.values()))["meta"]["control"]
            if not control:
                continue
            bases = [control]
            if name == "default" and "history" in profiles:
                bases.append("history")
            for base in bases:
                if base not in profiles or runs.keys() != profiles[base].keys():
                    raise ValueError(f"unpaired repeats: {key} {name} vs {base}")
                yield compare(key, base, name, list(profiles[base].values()), list(runs.values()))


def compare(key, base, name, a, b):
    for part in (a, b):
        for field in ("binary_sha256", "settings", "control"):
            if any(r["meta"][field] != part[0]["meta"][field] for r in part):
                raise ValueError(f"mixed {field} for {key}")
        if len({r["run"]["options_cfg"] for r in part}) != 1:
            raise ValueError(f"mixed configurations for {key}")
    for field in ("host", "renderer", "display", "vsync", "gl_renderer", "mission", "governor"):
        if len({r["run"][field] for r in a+b}) != 1:
            raise ValueError(f"mixed {field} for {key}")
    for field in ("api", "build_type", "fov", "scenario_sha256", "detail_texture"):
        if len({r["meta"][field] for r in a+b}) != 1:
            raise ValueError(f"mixed {field} for {key}")
    if len({r["meta"].get("effective", {}).get("gpu", "off") for r in a+b}) != 1:
        raise ValueError(f"mixed GPU instrumentation for {key}")
    if len({r["count"] for r in a+b}) != 1:
        raise ValueError(f"unequal frame counts for {key}")
    if base != "history" and a[0]["meta"]["binary_sha256"] != b[0]["meta"]["binary_sha256"]:
        raise ValueError(f"different feature binaries for {key}")
    times = [[r["stats"]["total_ms"] for r in part] for part in (a, b)]
    verdict = signal(*times)
    if any(r["run"].get("throttle_flags", "") not in ("", "0") for r in a+b):
        verdict = "throttled"
    if len({r["state"] for r in a+b}) != 1:
        verdict = "state differs"
    return dict(key=key, base=base, name=name, a=a, b=b, verdict=verdict,
                delta=median(times[1])-median(times[0]))


def traces(a, b):
    peak = max(1, max(a), max(b))
    lines = []
    for points, color in [(a, "#067f89"), (b, "#ad5014")]:
        coords = " ".join(f"{i*900/max(1,len(points)-1):.2f},{130-125*math.sqrt(t/peak):.2f}"
                          for i, t in enumerate(points))
        lines.append(f'<polyline fill="none" stroke="{color}" stroke-width="1.6" points="{coords}"/>')
    return (f'<p>First repeat / {len(a)} frames / peak {peak:.2f} ms / square-root scale</p>'
            '<svg viewBox="0 0 900 135" role="img" aria-label="Frame times over the first repeat">'
            + "".join(lines) + '</svg>')


def midpoint(group, metric):
    return median(r["stats"][metric] for r in group)


def detail(pair, budget, images, scale):
    a, b = pair["a"], pair["b"]
    left, right = a[0], b[0]
    fields = set.intersection(*(set(r["stats"]) for r in a+b))
    order = ["total_ms", "p95", "p99", "gpu_ms", "gpu_world_ms", "gpu_ui_ms", "GPU coverage %",
             "logic_ms", "render_ms", "swap_ms", "draws", "tris", "init_ms", "peak MiB"]
    rows = []
    for key in sorted(fields, key=lambda k: (order.index(k) if k in order else len(order), k)):
        x, y = midpoint(a, key), midpoint(b, key)
        rows.append(f"<tr><td>{escape(key)}</td><td>{x:.3f}</td><td>{y:.3f}</td><td>{y-x:+.3f}</td></tr>")
    shots = []
    for trial in [left, right]:
        path = trial["shot"]
        if path.exists():
            if path not in images:
                images[path] = base64.b64encode(png(path.read_bytes())).decode()
            shots.append(f'<figure><img loading="lazy" alt="Scene" src="data:image/png;base64,{images[path]}">'
                         f'<figcaption>{escape(trial["meta"]["profile"])}</figcaption></figure>')
    warning = ""
    if len(shots) == 2 and images[left["shot"]] == images[right["shot"]]:
        warning = "<small class='bad'>Identical screenshot. Check visibility.</small>"
    label = escape(" / ".join(pair["key"]))
    name, base = escape(pair["name"]), escape(pair["base"])
    verdict = pair["verdict"]
    p95 = midpoint(b, "p95")
    delta = pair["delta"]
    color = {"slower": "bad", "faster": "good"}.get(verdict, "")
    provenance = " / ".join(escape(t["run"]["commit"]) for t in (left, right))
    options = escape(json.dumps(right["meta"]["settings"], sort_keys=True))
    timing = escape(right["meta"].get("effective", {}).get("gpu", "off"))
    ranges = []
    for group in (a, b):
        values = [r["stats"]["total_ms"] for r in group]
        ranges.append(f"{min(values):.2f} to {max(values):.2f}")
    gpu = "GPU unavailable"
    if "gpu_ms" in fields:
        gpu = f"GPU {midpoint(b, 'gpu_ms')-midpoint(a, 'gpu_ms'):+.2f} ms"
    width = abs(delta) / scale * 100
    return f"""
<details>
<summary><span><b>{name}</b> vs {base}<small>{label}</small>{warning}</span>
<span class="{color}">{delta:+.2f} ms<small>{delta/budget:+.1%} of budget</small><i style="width:{width:.1f}%"></i></span>
<span>{p95:.2f} ms<small>p95 / {gpu}</small></span><span>{verdict}<small>{len(a)} repeats each</small></span></summary>
<section>
<p><b class="good">{base}</b> and <b class="bad">{name}</b> / {provenance}.
Median frame ranges {ranges[0]} and {ranges[1]} ms.</p>
<div class="shots">{''.join(shots)}</div>
{traces(left['trace'], right['trace'])}
<table><thead><tr><th>Metric</th><th>{base}</th><th>{name}</th><th>Change</th></tr></thead>
<tbody>{''.join(rows)}</tbody></table>
<p>GPU timer / {timing}. Trial settings / {options}</p>
</section></details>"""


STYLE = """
*{box-sizing:border-box} body{margin:32px auto;padding:0 20px;max-width:1080px;font:16px/1.55 system-ui;
color:#192f3f;background:#f3f6f7;font-variant-numeric:tabular-nums} h1{font-size:2.2em;margin:.3em 0}
h2{font-size:1.15em;margin-top:2em} small{display:block;color:#536675;font-size:.83em}
header{border-top:5px solid #09787c} details{margin:7px 0;background:white;border:1px solid #d2dde1}
summary{display:grid;grid-template-columns:2fr 1fr 1fr 1fr;cursor:pointer;gap:12px;padding:16px}
summary i{display:block;height:3px;margin-top:6px;background:currentColor}summary:hover,details[open] summary{background:#e2eff1} summary b:before{content:"+  "}
details[open] summary b:before{content:"−  "} section{padding:0 16px 14px;overflow-wrap:anywhere}
.bad{color:#a14612}.good{color:#006b72} .shots{display:flex;gap:10px}figure{margin:0;flex:1}
img,svg,table{width:100%}svg{background:#f5f8fa;border-bottom:1px solid #849aa8}
th,td{text-align:right;padding:6px;border-bottom:1px solid #d7e2e8}td:first-child,th:first-child{text-align:left}
@media(max-width:680px){summary{grid-template-columns:1fr 1fr}.shots{display:block}body{font-size:14px}}
"""


def render(root, hz):
    pairs = sorted(comparisons(root), key=lambda p: -p["delta"])
    if not pairs:
        raise ValueError("need a control and at least one other profile")
    budget = 1000 / hz
    conditions = {(r["run"]["host"], r["run"]["renderer"], r["run"]["gl_renderer"],
                   r["meta"]["api"], r["meta"]["fov"], r["meta"]["build_type"])
                  for pair in pairs for r in pair["b"]}
    if len(conditions) != 1:
        raise ValueError("use a separate report per device, renderer, FOV and build type")
    first = pairs[0]["b"][0]
    meta, run = first["meta"], first["run"]
    host = escape(" / ".join(filter(None, (run["host"], meta["api"], run["renderer"],
                                         run["gl_renderer"], meta["build_type"]))))
    software = run["renderer"] == "cpu"
    advice = []
    if software:
        advice.append("Software rendering. Use this run to verify coverage only. No hardware preset inferred.")
    else:
        for pair in pairs:
            if pair["base"] == "history" or pair["verdict"] != "slower":
                continue
            if midpoint(pair["b"], "p95") > budget >= midpoint(pair["a"], "p95"):
                advice.append(f"Retest {escape(pair['base'])} in place of {escape(pair['name'])} "
                              f"on {escape(' / '.join(pair['key']))}. The trial crosses the p95 budget.")
        if not advice:
            advice.append("No repeatable budget crossing isolated. Check p95 against the target before raising quality.")
    images = {}
    scale = max(0.001, max(abs(p["delta"]) for p in pairs))
    detail_mode = "on" if meta.get("detail_texture") else "from input"
    parts = [f"""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>MC2 graphics audit</title><style>{STYLE}</style><body><header>
<p>MC2 / {host}</p><h1>Graphics cost by scene</h1>
<p>{hz:g} Hz target &nbsp; / &nbsp; {budget:.2f} ms per frame &nbsp; / &nbsp; {len(pairs)} comparisons &nbsp; / &nbsp; DetailTexture {detail_mode}</p>
<p>{'<br>'.join(advice)}</p></header>
<p>Expand a row for screenshots, frame traces and stage times. Positive changes cost time.
Numbers are medians across repeats of per-run values. A direction requires a change larger
than both run ranges. A different simulation state makes attribution uncertain.
Stage times can overlap. GPU blanks are unavailable samples. Initialization and memory apply to the whole run.</p>"""]
    for historical, title in [(True, "Historical comparisons"), (False, "Settings ranked by median frame cost")]:
        group = [p for p in pairs if (p["base"] == "history") == historical]
        if group:
            parts.append(f"<h2>{title}</h2>")
            parts.extend(detail(p, budget, images, scale) for p in group)
    return "".join(parts) + "</body></html>\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--hz", type=float, default=72)
    args = parser.parse_args()
    if not 0 < args.hz <= 1000 or args.out.suffix.lower() != ".html":
        parser.error("use a positive target up to 1000 Hz and an .html output")
    try:
        args.out.write_text(render(args.root, args.hz), encoding="utf-8")
    except (OSError, ValueError, KeyError, csv.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
