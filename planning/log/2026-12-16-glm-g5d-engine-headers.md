Stuff math to glm, G5d (`REMASTER-ALIGNMENT.md` step 10, plan
`future-features/STUFF-TO-GLM.md`): the rest of `mclib` and all of `code/`.
Every `Vector3D` and `Point3D` is `glm::vec3`, the cameras' matrices are
`glm::mat4`. Only `Vector4D` and `Vector2DOf`, which stay, are still used
outside `mclib/stuff`. Converted by a script that rewrites only the plain forms and
lists the rest, then by hand. Eleven sites would have compiled and changed
meaning (Stuff's `==` on vectors is tolerant, its division multiplies by one
reciprocal); a temporary build that flags those operators found them, and `glm_config.h` now deletes them.
Next: G6, which deletes the types.
