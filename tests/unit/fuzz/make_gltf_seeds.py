#!/usr/bin/env python3
"""Writes the model fuzz seeds: corpus/gltf/ (.glb files, a few triangles
each, made here so that no one's art is in them) and corpus/models/
(models.json files).

usage: python3 tests/unit/fuzz/make_gltf_seeds.py
"""

import json
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent


class Model:
    """Binary data with a view and an accessor for each piece."""

    def __init__(self):
        self.bin = b""
        self.views = []
        self.accessors = []

    def add(self, fmt, values, component, kind, count, normalized=False):
        self.bin += b"\0" * (-len(self.bin) % 4)
        data = struct.pack("<%d%s" % (len(values), fmt), *values)
        self.views.append({"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)})
        accessor = {"bufferView": len(self.views) - 1, "componentType": component, "type": kind, "count": count}
        if normalized:
            accessor["normalized"] = True
        self.accessors.append(accessor)
        self.bin += data
        return len(self.accessors) - 1

    def glb(self, rest):
        doc = {"asset": {"version": "2.0"}, "buffers": [{"byteLength": len(self.bin)}],
               "bufferViews": self.views, "accessors": self.accessors}
        doc.update(rest)
        text = json.dumps(doc, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        data = self.bin + b"\0" * (-len(self.bin) % 4)
        total = 12 + 8 + len(text) + 8 + len(data)
        return (struct.pack("<3I", 0x46546C67, 2, total) + struct.pack("<2I", len(text), 0x4E4F534A) + text
                + struct.pack("<2I", len(data), 0x004E4942) + data)


def one_mesh(primitive, **extra):
    rest = {"meshes": [{"primitives": [primitive]}], "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0}
    rest.update(extra)
    return rest


def triangle():
    m = Model()
    m.add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0], 5126, "VEC3", 3)
    return m.glb(one_mesh({"attributes": {"POSITION": 0}}))


def textured_box():
    """A cube with normals, texture coordinates, colours and 16-bit indices."""
    m = Model()
    corners = [(x, y, z) for z in (0, 1) for y in (0, 1) for x in (0, 1)]
    m.add("f", [c for p in corners for c in p], 5126, "VEC3", 8)
    m.add("f", [c for p in corners for c in (p[0] * 2 - 1, p[1] * 2 - 1, p[2] * 2 - 1)], 5126, "VEC3", 8)
    m.add("f", [c for p in corners for c in (p[0], p[1])], 5126, "VEC2", 8)
    m.add("B", [c for p in corners for c in (p[0] * 255, p[1] * 255, p[2] * 255, 255)], 5121, "VEC4", 8, True)
    faces = [0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5]
    m.add("H", faces, 5123, "SCALAR", len(faces))
    return m.glb(one_mesh(
        {"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2, "COLOR_0": 3}, "indices": 4, "material": 0},
        materials=[{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
        textures=[{"source": 0}], images=[{"uri": "box.png"}]))


def node_tree():
    """Two nodes under a parent: translation, rotation, scale, a matrix and
    a mirror; 8-bit and 32-bit indices; a cut-out material."""
    m = Model()
    m.add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0], 5126, "VEC3", 4)
    m.add("B", [0, 1, 2, 2, 1, 3], 5121, "SCALAR", 6)
    m.add("I", [0, 1, 2], 5125, "SCALAR", 3)
    m.add("H", [0, 0, 65535, 0, 0, 65535, 32768, 32768], 5123, "VEC2", 4, True)
    rest = {
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 3}, "indices": 1, "material": 0}]},
                   {"primitives": [{"attributes": {"POSITION": 0}, "indices": 2, "mode": 4}]}],
        "materials": [{"alphaMode": "MASK", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
        "textures": [{"source": 0}],
        "images": [{"name": "Leaves", "mimeType": "image/png", "bufferView": 0}],
        "nodes": [{"children": [1, 2], "translation": [0, 0, 5]},
                  {"mesh": 0, "rotation": [0, 0.7071068, 0, 0.7071068], "scale": [2, 2, 2]},
                  {"mesh": 1, "matrix": [-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 3, 0, 0, 1]}],
        "scenes": [{"nodes": [0]}],
    }
    return m.glb(rest)


def no_scene():
    """No scenes: every root node is drawn; no normals given."""
    m = Model()
    m.add("f", [0, 0, 0, 0, 0, 1, 0, 1, 0], 5126, "VEC3", 3)
    m.add("f", [0, 0, 1, 0, 0, 1], 5126, "VEC2", 3)
    return m.glb({"meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}}]}],
                  "nodes": [{"mesh": 0}, {"mesh": 0, "translation": [4, 0, 0]}]})


def bad_index():
    m = Model()
    m.add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0], 5126, "VEC3", 3)
    m.add("H", [0, 1, 9, 0], 5123, "SCALAR", 3)
    return m.glb(one_mesh({"attributes": {"POSITION": 0}, "indices": 1}))


def bad_view():
    m = Model()
    m.add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0], 5126, "VEC3", 3)
    m.views[0]["byteOffset"] = 0xFFFFFFF0
    return m.glb(one_mesh({"attributes": {"POSITION": 0}}))


def bad_node_loop():
    m = Model()
    m.add("f", [0, 0, 0, 1, 0, 0, 0, 1, 0], 5126, "VEC3", 3)
    return m.glb({"meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}],
                  "nodes": [{"mesh": 0, "children": [1]}, {"children": [0]}], "scenes": [{"nodes": [0]}]})


def record(replaces, source, **extra):
    r = {"type": "model", "replaces": replaces, "source": source, "renderOnly": True, "scale": 1.0,
         "fallback": "stock"}
    r.update(extra)
    return r


def models(records):
    return json.dumps({"version": 1, "overrides": records}, indent=2).encode() + b"\n"


def main():
    glb = HERE / "corpus" / "gltf"
    glb.mkdir(parents=True, exist_ok=True)
    for name, data in [("triangle.glb", triangle()), ("textured-box.glb", textured_box()),
                       ("node-tree.glb", node_tree()), ("no-scene.glb", no_scene()),
                       ("bad-index.glb", bad_index()), ("bad-view-offset.glb", bad_view()),
                       ("bad-node-loop.glb", bad_node_loop())]:
        (glb / name).write_bytes(data)

    js = HERE / "corpus" / "models"
    js.mkdir(parents=True, exist_ok=True)
    (js / "howto.json").write_bytes(models([record("staticProp:LookoutTower", "howto_tower/howto_tower.glb")]))
    (js / "full.json").write_bytes(models([
        record("staticProp:Barracks", "props/barracks.glb", **{"class": "staticProp", "destroyed": {"source": "props/barracks_dead.glb"}}),
        record("tree:Pine1", "trees\\pine.glb", upAxis="y", lods=[{"lod": 1, "source": "trees/pine_lod1.glb"}]),
        record("vehicle:Truck", "vehicles/truck.glb"),
        record("staticProp:Wall", "../walls/wall.glb"),
        record("staticProp:Tank", "props/tank.glb", scale=2.0),
        {"type": "texture", "replaces": "x"},
    ]))
    (js / "bad-not-a-list.json").write_bytes(b'{"overrides": {"staticProp:a": "a.glb"}}\n')


if __name__ == "__main__":
    main()
