# glTF static props (2026-12-17)

Step 18 of `REMASTER-ALIGNMENT.md`, third part, on the KTX2 work of #299 and
#302. The spec (`KTX2-GLTF.md`) had left it waiting for content; the user
chose to build it now, so our campaigns can add props made in Blender.

- A mod's `data/model_overrides/models.json` names `.glb` models for
  buildings (`staticProp:`) and trees (`tree:`), with the remaster's rules:
  the same files work in both games. Records the remaster would drop are
  dropped with a reason; `vehicle:` records too, with their own.
- Three GL-free readers, unit tested and fuzzed (`fuzz_gltf.cpp`, targets
  `gltf` and `models`): a strict JSON reader (`json_value.*`, no locale, depth
  and size limits), the `.glb` reader (`gltf_mesh.*`: every offset checked in
  64 bits, node transforms, the remaster's two axis conventions, mirrored
  nodes, texture names), and the `models.json` reader (`model_overrides.*`).
- The model is drawn in the stock shape's place and nothing else changes: the
  stock shape is still transformed, and stays what the game selects, hits
  and paths around. `[STATEHASH]` with the model mod on is the stock one.
  The model takes the stock shape's highlight, fog, lights-out and shadow
  state each frame (`TG_MultiShape::CopyDrawState`, from the stock shape's
  first node), and casts the shadow in place of the stock shapes, which then
  skip theirs.
- A mod's wreck is drawn whenever the object is wrecked, even where the stock
  object has no wreck of its own; without one, the stock wreck is drawn, or
  the model stays. Textures are found once per model, not per instance.
- Animated buildings keep the stock model and say so in the log; gates,
  turrets and the other appearance types are not hooked.
- `TG_TypeShape::CreateVertexDeclaration` was split out of
  `LoadBinaryCopy` so a shape built in memory gets one too.
- `MOD-MODELS.md`: how a modder makes and lists one.

Verified: desktop GL and GLES under llvmpipe in WSL. mc2_01 and mc2_19 at
3000 frames with no mod: `b0a33e94` and `c69d4bf5`, and screenshots at
frames 300, 1500 and 2900 identical to the binary before the change. With a
scratch mod of box models (a tower in the remaster's axes, huts in y-up axes
with a wreck model, trees, a missing texture, a dropped record): the same
hashes, the models drawn upright and textured, the expected log lines. Not
run: Windows MSVC and the Clang build (CI builds them), a model from Blender,
a destroyed building's wreck model (no building fell in the runs), the Pi and
the Quest: `HARDWARE-TESTS.md`.

Review (`/simplify`, `/code-review high`) fixed: the wreck rule above, the
stock shadow work under a model, texture lookups per instance, a cppcheck
finding (a temporary bound to a reference), a stale comment and unused JSON
accessors. Left, as larger changes for later:

- attaching the model to the shape type (`TG_TypeMultiShape`) rather than to
  each building and tree, so a new appearance type (mechs, vehicles) needs no
  hooks of its own; it would also remove `CopyDrawState`;
- a cache of models by file, for types that share a `.glb`;
- one JSON reader: `mod_layers.cpp` has its own for `mod.json`, and
  `model_overrides.cpp` could use `data_manifest::safePath` for its paths;
- `model_override_shape.cpp` builds with the global flags, not the strict
  set, because `tgl.h` and `msl.h` fail it.
