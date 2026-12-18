# glTF models attached to the shape type (2026-12-18)

A follow-up to #305 (item 18 of `REMASTER-ALIGNMENT.md`, glTF static props),
from its review: the mod's model hung off each building and tree, and
`bdactor.cpp` mirrored the stock shape's life by hand in about a dozen places
(make, swap on a status change, move, draw, shadows, delete), so any new way
the game swaps a shape had to remember the model too.

- The model now hangs off the stock shape types. `ModelOverrideShapes::attach`
  points every level of detail of the intact shape at the mod's model
  (`TG_TypeMultiShape::drawnAs`), and the stock wreck at the mod's wreck.
- `TG_MultiShape` makes the model's instance the first time it is moved or
  drawn, and then moves, draws and shadows it in its own place
  (`DrawnModel`): the copies the game makes only to mark passability and line
  of sight never get one, and a level-of-detail switch or a wreck follows
  from the type.
- The one rule the type cannot carry, a mod's wreck where the stock object has
  none, is the instance's `SetWrecked`, set each frame from the object's
  status, because the game remakes those instances while it marks the map.
- `bdactor.cpp` is back to the stock code but for loading, `attach`, that
  call, and a shadow shape giving way to the model's shadow; `modelShape`,
  `ModelOverrideShapes::create`, `restate` and `follow` are gone.
- `ModelOverride` (one model, its textures loaded once at mission load, as
  the handles are the type's) is what a type points at. Making an instance
  is then only `CreateFrom`, so the first one in view, or one remade at a
  level-of-detail switch, reads no file in mid-game.
- Made lazily, a model's instance is created between `SetLightList` and the
  transform, and a new `TG_Shape` cleared the shared light list
  (`TG_Shape::init`): the first modded run crashed there. `init` no longer
  clears it. Every reader indexes it up to `s_numLights`, which `init` left
  alone, so a cleared list with lights counted could only ever crash: no path
  that works changes.
- Without a mod the cost is one inline pointer test per transform and draw
  (`DrawnModel`, `HasModel`).
- Known cost: a level-of-detail switch remakes the stock instance and so the
  model's (a `CreateFrom`, no file read). Buildings and trees cross a level
  rarely; passing the instance on at each of bdactor's swaps would bring back
  the hand-kept code this change removed.

Verified, under llvmpipe in WSL, mc2_01 and mc2_19 at 3000 frames:

- With the test mod of box models on, the same `[STATEHASH]` as stock
  (`b0a33e94`, `c69d4bf5`) on desktop GL and GLES, no errors, and the same
  `[MODEL]` lines.
- On desktop GL, screenshots at frames 300, 1500 and 2900 identical to
  #305's binary, pixel for pixel, with the mod on and without it.
- Rerun after the review fixes (textures at load, `TG_Shape::init`, the
  inline checks): the same on both renderers.
- Without the mod, the stock hashes.

Not run: Windows MSVC, Clang and arm64 (CI builds them); a wreck model on
screen, now also the mod's wreck where the stock object has none (no building
fell in the runs); the Pi and the Quest (`HARDWARE-TESTS.md`, "glTF static
props").
