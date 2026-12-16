Stuff math to glm, G6, the last step (`REMASTER-ALIGNMENT.md` step 10, plan
`future-features/STUFF-TO-GLM.md`): the Stuff vector, matrix, rotation and OBB
types leave the engine. They moved to `tests/unit/stuff_reference/`, where the
identity corpus still compares glm against them; no game target builds them.
Eleven MLR files and `extentpoly`, which were in no build, are deleted.

Checked at bed2b24e: builds and unit tests on both renderers, `[STATEHASH]`
unchanged for mc2_01 and mc2_19 (3000 frames, twice each, desktop GL and
GLES on llvmpipe), eight desktop GL screenshots byte-identical, CI and its
smoke missions green, the Quest APK builds. Not run on the Quest or the Pi;
GLES screenshots not compared.
