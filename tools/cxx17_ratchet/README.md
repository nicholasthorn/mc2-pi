# cxx17_ratchet

Counts legacy C++ idioms (`NULL`, `typedef`, raw `new`/`delete`, C casts,
`#define` constants, raw `MC2_*` environment reads and so on, 21 in all) per
top-level directory, and fails when a count rises above `baseline.json`.
Counts may only go down. Ported from mc2-vulkan-remastered (pinned at
`c5bc87466`) for alignment step 11
(`planning/future-features/REMASTER-ALIGNMENT.md`); the detectors are theirs,
unchanged, so both trees are measured the same way.

```bash
python3 tools/cxx17_ratchet/cxx17_ratchet.py --report               # table per directory
python3 tools/cxx17_ratchet/cxx17_ratchet.py --report --by-file 10  # plus the top files per idiom
python3 tools/cxx17_ratchet/cxx17_ratchet.py --check                # committed tree (HEAD) vs baseline
python3 tools/cxx17_ratchet/cxx17_ratchet.py --check --worktree     # include uncommitted changes
python3 tools/cxx17_ratchet/cxx17_ratchet.py --check --tighten      # on success, lower the baseline
python3 tools/cxx17_ratchet/cxx17_ratchet.py --selftest
```

`scripts/check.sh` runs `--check --worktree` when C++ changed; CI
(`ci.yml`, job "Legacy-idiom ratchet") runs `--selftest` and `--check`.

## The rules

- **Per idiom, the repository total** may not rise. A rise in one directory
  while the total stays flat (code moved) is only a warning.
- **LG19 and LG20 (raw `MC2_*` environment reads and `"MC2_..."` literals)
  are strict per file**: a file may never gain one, and a new file must have
  none. They are driven to zero by the typed gate table (`Gates/`).
- **Win32 seam**: native Windows calls (`HWND`, cursor, timers, threads,
  processes) and `<windows.h>` includes, counted per file outside
  `GameOS/*/platform_*`; a file may never gain one. The counts are in
  `baseline.json` (`"win32"`); the remaster compares with a fixed commit.
- `tools/` and `tests/` count only LG20.

## When it fails

Use the modern form the failure names. If the legacy form is unavoidable,
remove one elsewhere. If code only moved between files and LG19/LG20 or the
Win32 seam fails, rewrite the baseline (`--write-baseline`) in the same
commit and say why in the message.

When a change lowers counts, `--check --tighten` (commit the new
`baseline.json`) keeps them from creeping back.

## Ours, not theirs

- Directories: `GameOS mclib code gui res data_tools Viewer text_tool`,
  plus `tools tests` (LG20 only). `thirdparty/` is skipped, and so is `Gates/`,
  the remaster's code as it is there (the remaster does not scan it either).
- Allocator allowlist (raw `new`/`delete` is their job): `mclib/heap.*`,
  `mclib/dheap.h`, `GameOS/include/memorymanager.hpp`.
- Their console-window helper for Windows child processes is not needed.
