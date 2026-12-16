Stuff math to glm, G5d (`REMASTER-ALIGNMENT.md` step 10, plan
`future-features/STUFF-TO-GLM.md`): the rest of `mclib` and all of `code/`.
Every `Vector3D` and `Point3D` is `glm::vec3`, the cameras' matrices are
`glm::mat4`. Only `Vector4D` and `Vector2DOf`, which stay, are still used
outside `mclib/stuff`. Converted by a script that rewrites only the plain forms and
lists the rest, then by hand. Eleven sites would have compiled and changed
meaning (Stuff's `==` on vectors is tolerant, its division multiplies by one
reciprocal); a temporary build that flags those operators found them, and `glm_config.h` now deletes them.
Next: G6, which deletes the types.

Checked at 84716e3c: builds and unit tests on both renderers, `[STATEHASH]`
unchanged for mc2_01 and mc2_19 (3000 frames, twice each, desktop GL and
GLES on llvmpipe), eight desktop GL screenshots of `bench/mc2_19.fit`
byte-identical to the base, CI and its smoke missions green, and the Quest APK builds. Not run
on the Quest or the Pi; GLES screenshots not compared.
