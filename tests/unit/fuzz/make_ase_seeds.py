#!/usr/bin/env python3
"""Writes the seeds of the ase fuzz target (corpus/ase) and its dictionary.

A 3D Studio MAX ASCII export as the stock models have it, cut down to two
triangles, with the movement of its nodes in the same file (the game keeps a
model and each animation in files of their own; the target reads both out of
one). bad-* seeds are files the reader must turn down.

usage: python3 tests/unit/fuzz/make_ase_seeds.py
"""

import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent


def standard(name):
    return f"""*MATERIAL_CLASS "Standard"
\t\t*MAP_DIFFUSE {{
\t\t\t*BITMAP "\\\\art\\{name}"
\t\t}}"""


def materials(parts):
    if len(parts) == 1:
        body = standard(parts[0])
    else:
        body = '*MATERIAL_CLASS "Multi/Sub-Object"\n\t\t*NUMSUBMTLS %d\n' % len(parts)
        body += "\n".join(f"\t\t*SUBMATERIAL {i} {{\n\t\t{standard(p)}\n\t\t}}" for i, p in enumerate(parts))
    return f"*MATERIAL_LIST {{\n\t*MATERIAL_COUNT 1\n\t*MATERIAL 0 {{\n\t\t{body}\n\t}}\n}}\n"


def helper(name, parent, pos="0.0000\t0.0000\t2.0000"):
    parent = f'\t*NODE_PARENT "{parent}"\n' if parent else ""
    return f'*HELPEROBJECT {{\n\t*NODE_NAME "{name}"\n{parent}\t*NODE_TM {{\n\t\t*TM_POS {pos}\n\t}}\n}}\n'


def mesh(name, parent, faces=((0, 1, 2), (2, 1, 3)), mapped=True):
    points = ((0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 2.5))
    out = [f'*GEOMOBJECT {{\n\t*NODE_NAME "{name}"']
    if parent:
        out.append(f'\t*NODE_PARENT "{parent}"')
    out.append("\t*NODE_TM {\n\t\t*TM_POS 3.0000\t4.0000\t5.0000\n\t}\n\t*MESH {")
    out.append(f"\t\t*MESH_NUMVERTEX {len(points)}\n\t\t*MESH_NUMFACES {len(faces)}\n\t\t*MESH_VERTEX_LIST {{")
    for i, p in enumerate(points):
        out.append("\t\t\t*MESH_VERTEX %4d\t%.4f\t%.4f\t%.4f" % (i, *p))
    out.append("\t\t}\n\t\t*MESH_FACE_LIST {")
    for i, f in enumerate(faces):
        out.append("\t\t\t*MESH_FACE %4d:    A: %4d B: %4d C: %4d AB:    1 BC:    1 CA:    0\t *MESH_SMOOTHING 1 \t*MESH_MTLID %d"
                   % (i, *f, i))
    out.append("\t\t}")
    if mapped:
        out.append("\t\t*MESH_NUMTVERTEX 3\n\t\t*MESH_TVERTLIST {")
        for i, uv in enumerate(((0, 0), (1, 0.25), (250, 1))):
            out.append("\t\t\t*MESH_TVERT %d\t%.4f\t%.4f\t0.0000" % (i, *uv))
        out.append("\t\t}\n\t\t*MESH_NUMTVFACES %d\n\t\t*MESH_TFACELIST {" % len(faces))
        for i in range(len(faces)):
            out.append("\t\t\t*MESH_TFACE %d\t0\t1\t2" % i)
        out.append("\t\t}\n\t\t*MESH_NUMCVERTEX 2\n\t\t*MESH_CVERTLIST {")
        out.append("\t\t\t*MESH_VERTCOL 0\t1.0000\t0.5000\t0.0000\n\t\t\t*MESH_VERTCOL 1\t-22.9000\t45.6000\t0.2000")
        out.append("\t\t}\n\t\t*MESH_NUMCVFACES %d\n\t\t*MESH_CFACELIST {" % len(faces))
        for i in range(len(faces)):
            out.append("\t\t\t*MESH_CFACE %d\t0\t1\t0" % i)
        out.append("\t\t}")
    out.append("\t\t*MESH_NORMALS {")
    for i, f in enumerate(faces):
        out.append("\t\t\t*MESH_FACENORMAL %d\t0.0000\t0.0000\t1.0000" % i)
        out += ["\t\t\t\t*MESH_VERTEXNORMAL %d\t0.0000\t0.6000\t0.8000" % v for v in f]
    out.append("\t\t}\n\t}\n}")
    return "\n".join(out) + "\n"


def header(first=0, last=3):
    return ("*3DSMAX_ASCIIEXPORT\t200\n*SCENE {\n\t*SCENE_FIRSTFRAME %d\n\t*SCENE_LASTFRAME %d\n"
            "\t*SCENE_FRAMESPEED 30\n\t*SCENE_TICKSPERFRAME 160\n}\n" % (first, last))


def movement():
    return """*TM_ANIMATION {
\t*NODE_NAME "joint_hip"
\t*CONTROL_POS_TRACK {
\t\t*CONTROL_POS_SAMPLE 0\t0.0000\t0.0000\t2.0000
\t\t*CONTROL_POS_SAMPLE 160\t1.0000\t0.0000\t2.0000
\t\t*CONTROL_POS_SAMPLE 480\t3.0000\t0.5000\t2.0000
\t}
\t*CONTROL_ROT_TRACK {
\t\t*CONTROL_ROT_SAMPLE 160\t0.0000\t0.0000\t1.0000\t0.5000
\t\t*CONTROL_ROT_SAMPLE 320\t0.0000\t1.0000\t0.0000\t-0.2500
\t}
}
*TM_ANIMATION {
\t*NODE_NAME "body"
\t*CONTROL_ROT_TRACK {
\t\t*CONTROL_ROT_SAMPLE 0\t1.0000\t0.0000\t0.0000\t1.5708
\t}
}
"""


def main():
    nodes = helper("joint_hip", None) + helper("handle_hip", "joint_hip") + helper("World", None)
    two = header() + materials(["hull.tga", "glass.tga"]) + nodes + mesh("body", "joint_hip") + movement()
    plain = header() + materials(["hull.tga"]) + mesh("plate", None, mapped=False)
    seeds = {
        "two-materials.ase": two,
        "plain.ase": plain,
        # a vertex the shape has not got, and a name with no extension to lose
        "stray-vertex.ase": header() + materials(["x"]) + mesh("plate", None, faces=((0, 1, 99), (-4, 1, 3))),
        "no-vertices.ase": plain.replace("*MESH_NUMVERTEX 4", "*MESH_NUMVERTEX 0"),
        # the model is whole; its movement must be turned down
        "huge-frames.ase": two.replace("*SCENE_LASTFRAME 3", "*SCENE_LASTFRAME 2147483647"),
        "backward-frames.ase": two.replace("*SCENE_FIRSTFRAME 0", "*SCENE_FIRSTFRAME 9"),
        "cut-sample.ase": two[:two.index("SAMPLE 320") + len("SAMPLE 320\t0.0000")],
        "bad-cut-position.ase": re.sub(r"TM_POS 3\.0000.*", "TM_POS 3.0000", plain, flags=re.S),
        "bad-no-materials.ase": header() + mesh("plate", None),
        "bad-no-submaterial-count.ase": two.replace("*NUMSUBMTLS 2", ""),
        "bad-vertex-count.ase": plain.replace("*MESH_NUMVERTEX 4", "*MESH_NUMVERTEX 2000000000"),
        "bad-face-count.ase": plain.replace("*MESH_NUMFACES 2", "*MESH_NUMFACES -1"),
        "bad-nameless-helper.ase": header() + materials(["hull.tga"]) + "*HELPEROBJECT {\n}\n",
        "bad-helpers-only.ase": header() + materials(["hull.tga"]) + helper("World", None),
    }
    folder = HERE / "corpus" / "ase"
    folder.mkdir(parents=True, exist_ok=True)
    for name, text in seeds.items():
        # MAX's line ends: the reader steps through an animation by them
        (folder / name).write_bytes(text.replace("\n", "\r\n").encode("ascii"))

    keys = sorted(set(re.findall(r"\*[A-Z_0-9]+", two)))
    extra = ["A:", "B:", "C:", '"None"', '"World"', '"handle', " {", "}", "-1", "99999999999", "1e39", "0.0000", "\\x00"]
    lines = ["# libFuzzer dictionary for mc2_fuzz_ase (written by make_ase_seeds.py)"]
    lines += ['"%s"' % k.replace('"', '\\"') for k in keys + extra]
    (HERE / "ase.dict").write_bytes(("\n".join(lines) + "\n").encode("ascii"))


if __name__ == "__main__":
    main()
