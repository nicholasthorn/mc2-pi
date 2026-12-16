Stuff math to glm, G6, the last step (`REMASTER-ALIGNMENT.md` step 10, plan
`future-features/STUFF-TO-GLM.md`): the Stuff vector, matrix, rotation and OBB
types leave the engine. They moved to `tests/unit/stuff_reference/`, where the
identity corpus still compares glm against them; no game target builds them.
Eleven MLR files and `extentpoly`, which were in no build, are deleted.
