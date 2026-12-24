# Models for mods (glTF)

A mod can draw a building or a tree with a model of its own, made in Blender
or any tool that writes glTF 2.0 binary (`.glb`). The game keeps using the
stock model for everything that is not drawing: where the building stands,
what blocks movement, what a shot hits, what you click. The new model is only
what you see. This is the Vulkan remaster's "render-only static prop", and
the same files work in both games.

## Where it goes

A list, `mods/<id>/data/model_overrides/models.json`, and the models beside
it (mod folders: `planning/future-features/MOD-FORMAT.md`):

```json
{
  "version": 1,
  "overrides": [
    {
      "type": "model",
      "replaces": "staticProp:LookoutTower",
      "source": "tower/tower.glb",
      "destroyed": { "source": "tower/tower_wreck.glb" },
      "renderOnly": true,
      "scale": 1.0,
      "fallback": "stock"
    }
  ]
}
```

- `replaces` is `staticProp:<name>` for a building, `tree:<name>` for a tree.
  The name is the `FileName` (or `FileName0`) in the object's `.ini` under
  `data/tgl/`: `staticProp:LookoutTower` replaces what
  `data/tgl/lookouttower.ini` draws. Case does not matter.
- `type`, `renderOnly`, `scale` and `fallback` must be as shown: anything else
  is the remaster's way of asking for something this game does not do, and the
  record is skipped with a line in the log.
- `source` is a `.glb` path inside `data/model_overrides/`, with `/` or `\`.
- `destroyed` is optional: the model once the building or tree is destroyed.
  Without it the stock wreck is drawn, or the model stays if the stock
  object has no wreck either.
- `"upAxis": "y"` is for a model in glTF's own axes, as Blender exports it
  with "+Y Up" ticked; without it the model is read in the remaster's axes
  (below).
- `lods` and `conditions` are read by the remaster only and are ignored here.
  `vehicle:` records are skipped: vehicles are not drawn from glTF here.
- When two mods replace the same object, the higher one in the load order wins.

## The model

- **Units and axes.** One unit is one game unit (a standard building is about
  30 to 80 high). With `"upAxis": "y"`, up is +y, the glTF convention, and the
  front faces +z. Without it, the model is in the remaster's axes, which its
  how-to's box script writes: height runs down the y axis (a point 10 above
  the ground has y = -10), and x is mirrored.
- **Size.** At most 32,768 triangles and 65,536 vertices in the whole model.
  A flat-screen game transforms every vertex on the processor each frame, so
  keep props near the stock ones (a few hundred to a few thousand triangles).
- **What is read:** positions, normals (made from the faces if missing), the
  first texture coordinates, vertex colours, and the base colour texture of
  each material. Node transforms and parent nodes are applied. Normal, metal,
  roughness and emissive maps, animation, skins and morph targets are not.
- **Not read:** `.gltf` files with a separate `.bin`, Draco or meshopt
  compression, sparse accessors, and anything in `extensionsRequired`. Export
  as "glTF Binary (.glb)" without compression.
- **Vertex colours** work as the stock models' do: black is lit normally, and
  the stock bright marker colours light up at night.

## Textures

The texture is found by the base colour image's file name, not by what is
inside the `.glb`: `Roof.png` becomes `roof.tga`, looked for beside the model,
then in `data/tgl/128/` and the other stock texture folders. A material whose
alpha mode is `MASK` or `BLEND` uses the name with `a_` in front
(`a_leaves.tga`), as the stock textures with see-through parts do. Ship the
TGA (or a `.ktx2` of the same name, `MOD-TEXTURES.md`) with the model.

## Not for

- Buildings with moving parts (turrets, radar dishes, flags and other
  animated ones): the stock model is kept, and the log says why.
- Gates, walls drawn as gates, turrets, bridges and other objects that are
  not plain buildings or trees: the record is not looked at.
- Mechs and vehicles. A new vehicle type's model is the stock kind, a 3ds
  Max ASCII file (`.ase`) named by `data/tgl/<type>.ini`, which a mod can
  carry as loose files: `mods/trains` (made by
  `scripts/make_train_models.py`) is an example with wrecks and shadows.

## Checking it

Start a mission that has the object. The log says, once per model, when the
mission loads:

```
[MODEL] staticprop 'LookoutTower': drawn as mods/props/data/model_overrides/tower/tower.glb, destroyed as mods/props/data/model_overrides/tower/tower_wreck.glb
```

or why it was not (`...; the stock one is drawn`), and names any texture it
could not find (that part is then drawn untextured). A record that was
skipped says why, with the mod's name, the first time a model is looked up.
