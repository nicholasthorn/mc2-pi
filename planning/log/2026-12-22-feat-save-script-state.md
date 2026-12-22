# 2026-12-22: a save holds what the mission's scripts have set and done (`feat/save-script-state`)

The user's decision on the "Save compatibility decision" item: optional named
fields. An in-mission save now has a `[ScriptState]` block in its mission data
(`code/scriptstate.h`): the orders each script's state has finished, the
salvage, repair, artillery and deployer overrides, invulnerability, and the
script timers. Before, units gave their scripts' orders again from the first
after a load, and the settings came back as they were just before the load.

- No fixed record changed. An older save has no such block and loads as it did;
  an older build ignores the block.
- The never-ending cheat (Ctrl+Alt+Shift+C) is off after every load.
- `script.*:ordersDone` is no longer among the known differences of
  `scripts/restore_differences.txt`.
