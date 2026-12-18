# glTF texture coordinates no longer upside down (2026-12-18)

Found by the first detailed models tried in a mission (a DropShip and
willows for sm_03, made as a test mod): every texture on a mod's glTF model
was drawn upside down, so on an atlas each part showed another part's
picture (the bay doors had the engine glow, the engines the emblem).

- glTF's v runs down from the image's top. The engine's does too: `tgl.cpp`
  turns 3ds Max's upward v of the stock models with `1 - v`. The glb reader
  (`gltf_mesh.cpp`, #305) turned glTF's v as well, so it came out upward.
- The remaster has the same `1 - v` (`toMC2V`), but it reads glTF through
  assimp, whose glTF2 importer turns v upward first; a model's v reaches its
  engine unchanged. Ours reads the file itself and kept only the second turn.
  The same files now look the same in both games.
- The unit test that pinned the turn now pins glTF's v as it is.

Verified: Linux x64 desktop GL (WSL, llvmpipe), sm_03 with the test mod:
upside down with KTX2 and with TGA textures before, right after. Unit tests,
cppcheck and the ratchet pass (`check.sh`). Not run: GLES and Windows (CI
builds them; the change is in GL-free code), the Quest (the test mod and
this build are installed there for the user to try).

Seen on the way, not fixed: a 2048 x 1024 TGA beside a model did not load
(the model was drawn white); the same picture as KTX2 did.
