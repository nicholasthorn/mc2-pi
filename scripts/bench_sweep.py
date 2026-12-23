#!/usr/bin/env python3
"""Run matched bench.sh trials in disposable game directories."""
import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
FILTERS = ("TexAnisoTerrain", "TexAnisoProps", "TexAnisoMechs")


def profiles(api):
    stock = dict.fromkeys(FILTERS, 0)
    stock.update(TexMipBias=0.0, ScreenBrightness=0.0, ScreenGamma=1.0,
                 MissileTrail=0, MissileModels=False, ProceduralBeams=False,
                 VfxLitParticles=False, GroundAo=False, ImpactDecals=0, ShorelineLook=0,
                 SkyDome=False, ValleyFog=0, GroundCover=0, GroundDetail=0, GroundDetailReach=0)
    default = dict(stock, GroundAo=True, GroundCover=1, **dict.fromkeys(FILTERS, 2))
    if api == "gl":
        default.update(MissileTrail=2, MissileModels=True, ProceduralBeams=True, ImpactDecals=2,
                       ShorelineLook=1, SkyDome=True, ValleyFog=2, GroundCover=2, GroundDetail=2,
                       **dict.fromkeys(FILTERS, 4))
    cases = {"stock": (None, stock), "default": ("stock", default)}

    def add(name, base="stock", **changes):
        cases[name] = (base, dict(cases[base][1], **changes))

    for name, key in [("ao", "GroundAo"), ("sky", "SkyDome"), ("models", "MissileModels"),
                      ("beams", "ProceduralBeams"), ("particles", "VfxLitParticles")]:
        add(name, **{key: True})
    for level in (1, 2):
        for name, key in [("cover", "GroundCover"), ("detail", "GroundDetail"),
                          ("fog", "ValleyFog"), ("decals", "ImpactDecals"), ("trail", "MissileTrail")]:
            add(f"{name}-{level}", **{key: level})
        add(f"shore-{level}", "ao", ShorelineLook=level)
    for level in (1, 2):
        add(f"reach-{level}", "detail-2", GroundDetailReach=level)
    for level in range(1, 5):
        add(f"aniso-{2**level}x", **dict.fromkeys(FILTERS, level))
    add("gamma", ScreenGamma=1.2)
    add("brightness", ScreenBrightness=0.5)
    add("mip", TexMipBias=-0.5)
    return cases


def select(cases, names):
    order = []
    for name in names:
        if name not in cases:
            raise ValueError(f"unknown profile: {name}")
        base = cases[name][0]
        if base:
            for parent in select(cases, [base]):
                if parent not in order:
                    order.append(parent)
        if name not in order:
            order.append(name)
    return order


def schedule(names, runs):
    for i in range(runs):
        for name in (reversed(names) if i % 2 else names):
            yield i + 1, name


def configure(raw, settings):
    # Keep unrelated blocks, byte values and line endings intact.
    lines = raw.decode("latin1").splitlines(keepends=True)
    keys = {k.lower() for k in settings}
    result = []
    inside = found = False
    for line in lines:
        text = line.strip().lower()
        if text.startswith("[") or text.startswith("fitend"):
            inside = text == "[mechcommander2]"
            if inside:
                if found:
                    raise ValueError("duplicate MechCommander2 block")
                found = True
                nl = "\r\n" if line.endswith("\r\n") else "\n"
                result.append(line)
                for key, value in settings.items():
                    tag = {bool: "b", float: "f", int: "l"}[type(value)]
                    result.append(f"{tag} {key} = {str(value).upper()}{nl}")
                continue
        match = re.match(r"\w+\s+(\w+)\s*=", text)
        if not (inside and match and match[1] in keys):
            result.append(line)
    if not found:
        raise ValueError("missing [MechCommander2] in options.cfg")
    return "".join(result).encode("latin1")


def trial_config(raw, settings):
    # Despite the name useWaterInterestTexture, quad.cpp checks this flag
    # for the terrain detail pass too. Keep the same prerequisite in history.
    return configure(raw, dict(settings, DetailTexture=True))


def build_info(build):
    cache = (build / "CMakeCache.txt").read_text().splitlines()

    def setting(key):
        for line in cache:
            if line.startswith(key + ":"):
                return line.split("=", 1)[1]
        raise ValueError(f"{build}: missing {key}")

    source = Path(setting("CMAKE_HOME_DIRECTORY")).resolve()
    if not (build / "mc2").is_file() or not (source / "scripts/bench.sh").is_file():
        raise ValueError(f"missing binary or bench.sh: {build}")
    api = "gles" if setting("MC2_GLES") in ("ON", "TRUE", "1") else "gl"
    return source, api, setting("CMAKE_BUILD_TYPE")


def audit_fields(log, settings):
    lines = [line for line in log.splitlines() if line.startswith("[AUDIT] ")]
    if not lines:
        raise ValueError("missing [AUDIT] record, rebuild the current engine")
    values = dict(pair.split("=", 1) for pair in lines[-1].split()[1:])
    for key, expected in settings.items():
        if key not in values or not math.isclose(float(values[key]), expected, abs_tol=1e-5):
            raise ValueError(f"{key}: requested {expected}, renderer got {values.get(key)}")
    return values


def run(args):
    if args.gpu_timing and args.baseline_build:
        raise ValueError("collect historical comparisons without GPU instrumentation")
    builds = [args.build_dir.resolve()]
    if args.baseline_build:
        builds.append(args.baseline_build.resolve())
    info = [build_info(path) for path in builds]
    if info[0][0] != ROOT or any(i[1:] != info[0][1:] for i in info):
        raise ValueError("use the current checkout and matching APIs and build types")
    binaries = [hashlib.sha256((path / "mc2").read_bytes()).hexdigest() for path in builds]
    api = info[0][1]
    cases = profiles(api)
    names = select(cases, list(cases) if args.profiles == ["all"] else args.profiles)
    if args.baseline_build:
        names = ["history"] + select(cases, ["stock", *names])
        cases["history"] = (None, {})
    data = args.game_dir.resolve()
    out = args.out.resolve()
    if data == out or data in out.parents or not (data / "data").is_dir():
        raise ValueError("provide built game data and a separate new output directory")
    config = data / "options.cfg"
    original = (config if config.exists() else data / "minprefs.cfg").read_bytes()
    scenarios = [p.resolve(strict=True) for p in args.scenario]
    if len({p.stem for p in scenarios}) != len(scenarios):
        raise ValueError("scenario names must be unique")
    out.mkdir(parents=True)
    env = dict(os.environ)
    if args.renderer == "cpu":
        env.pop("DISPLAY", None)
        env.pop("WAYLAND_DISPLAY", None)
        env["SDL_VIDEODRIVER"] = "x11"
    with tempfile.TemporaryDirectory(prefix="mc2-sweep-") as tmp:
        game = Path(tmp) / "game"
        shutil.copytree(data, game)
        for scenario in scenarios:
            for n, name in schedule(names, args.runs):
                index = int(name == "history")
                source = info[index][0]
                control, settings = cases[name]
                if name == "stock" and args.baseline_build:
                    control = "history"
                dest = out / scenario.stem / name / f"run-{n:02}"
                dest.mkdir(parents=True)
                cfg = trial_config(original, settings)
                (game / "options.cfg").write_bytes(cfg)
                (dest / "options.cfg").write_bytes(cfg)
                env["XDG_CONFIG_HOME"] = str(dest / "config")
                Path(env["XDG_CONFIG_HOME"]).mkdir()
                meta = dict(profile=name, control=control, api=api, build_type=info[index][2],
                            scenario=scenario.stem, run=n, settings=settings, fov=args.fov,
                            detail_texture=True,
                            binary_sha256=binaries[index],
                            scenario_sha256=hashlib.sha256(scenario.read_bytes()).hexdigest())
                command = ["bash", "scripts/bench.sh", "--game-dir", str(game), "--build-dir",
                           str(builds[index]), "--renderers", args.renderer, "--runs", "1",
                           "--scenario", str(scenario), "--label", name, "--out", str(dest)]
                if args.gpu_timing:
                    command.append("--gpu-timing")
                if args.fov:
                    command += ["--fov", str(args.fov)]
                print(f"{scenario.stem} {name} repeat {n}", flush=True)
                start = time.monotonic()
                subprocess.run(command, cwd=source, env=env, check=True)
                meta["wall_seconds"] = time.monotonic() - start
                with (dest / "results.csv").open(newline="") as stream:
                    row, = csv.DictReader(stream)
                if row["status"] != "PASS":
                    raise ValueError(f"failed run: {dest}")
                if not index:
                    log, = (dest / "logs").glob("*.log")
                    meta["effective"] = audit_fields(log.read_text(errors="replace"), settings)
                (dest / "trial.json").write_text(json.dumps(meta, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("game-dir", "build-dir", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--baseline-build", type=Path, help="historical build in its own checkout")
    parser.add_argument("--scenario", type=Path, nargs="+", required=True)
    parser.add_argument("--profiles", nargs="+", default=["default"], help="all or: " + " ".join(profiles("gl")))
    parser.add_argument("--renderer", choices=("gpu", "cpu"), default="gpu")
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--gpu-timing", action="store_true", help="request asynchronous GPU queries")
    parser.add_argument("--fov", type=float)
    args = parser.parse_args()
    if args.runs < 1 or (args.fov is not None and not 0 < args.fov < 170):
        parser.error("runs must be positive and FOV between 0 and 170")
    try:
        run(args)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
