# Code conventions

## Legacy code vs new code

Most of the tree is 2001 Microsoft code plus alariq's port. Treat it as legacy:

- **Match the surrounding style** (tabs, Hungarian-ish names, `long`/`DWORD`,
  comment density). Do not reformat, rename or reorder legacy code you are not
  changing: it wrecks `git blame`. The exception is a rename or split that
  follows the Vulkan remaster's layout (`future-features/REMASTER-ALIGNMENT.md`).
- **Fix the cause, and keep the diff focused.** Find the assumption behind a bug
  and where else it is made, and prefer one fix or helper over a patch per case.
  Every changed line should serve that fix: no unrelated cleanup or reformatting.
  Add a short comment when the reason is not obvious (why a null check, why
  `memcpy`). In gameplay code without tests, pin the current behaviour first, or
  fix only the case you found and say so.
- **When data broke an assumption, sweep the data.** If the cause is a sheet's
  size, a row count, a layout index, a list limit or a name's spelling, check
  every row and every related file, on stock and Omnitech, not just the one that
  showed the bug: temporary logging over the whole set, a script, or a sanitizer
  run on the UI walks. Do this as part of the fix, before anyone asks. Say in the
  PR what you checked and what you left.
- **`STOP(...)` ends the game** (log, message box, exit 1), but
  `MC2_STOP_EXITS=0` makes it log and carry on, and `gosASSERT` compiles to
  nothing unless `_ARMOR` is defined. So a null check that only calls `STOP`
  or `gosASSERT` still needs an explicit return or bail-out. `Fatal()` and
  `ABL_Fatal()` are `[[noreturn]]`: code after them never runs. A problem the
  game can survive (bad mission data, a missing optional file) is a `PAUSE`
  (log and carry on) plus a bail-out, not a `STOP`.
- **Networking is mostly stubbed.** Calls into the MP layer can return NULL or dummy
  data (`getPlayerInfo()` etc.); guard them. What comes off the network is untrusted, and
  the 2001 chunk handlers end the game on a bad value: check it before it gets there.
- **Some bugs are kept as shipped.** Original-game behaviour that changes how
  the game plays (forest pathing, fog bytes, ...) is kept on purpose
  and listed under "Kept as shipped" in `planning/PROGRESS.md`, with a comment
  at the code. Do not "fix" one of those without a decision from the user. A
  new case like it is reported for a decision, not fixed.

New code (new files, or substantial new functions):

- C++20 (the build's standard on every compiler; no `std::format` until the Pi's GCC has it), `<cstdint>` fixed-width types, `nullptr`, RAII where it does
  not fight the engine's own heap.
- Put pure logic in a file with no GL / SDL dependency so it can be unit-tested.
- Platform differences go behind `GameOS/`, not as `#ifdef`s scattered through
  `code/`.
- Log through `GameOS/gameos/utils/mc2log.h` (`MC2_LOG(Cat, Level, "{}", x)`,
  the Vulkan remaster's API): format strings are checked at compile time, and
  `MC2_LOG=cat:level,...` picks what prints. Tagged lines that scripts read
  (`[MISSION]`, `[BENCH]`, ...) are `MC2_EVENT_NOVER_OUT(Cat, "TAG", ...)`, which
  keeps their bytes. Formatting without logging: `mc2::fmt::format` /
  `to_buf` (`mclib/mc2format.h`), until the Pi's GCC has `std::format`.

## Paths and files

- Use `PATH_SEPARATOR` / `PATH_SEPARATOR_AS_CHAR` from `mclib/paths.h`; it is `/`
  on every platform because `LINUX_BUILD` is always defined.
- Paths read from data files use `\`; `File::open` converts them under
  `LINUX_BUILD`. Do not add a second conversion elsewhere.
- Never write files outside the user's config/save directory
  (`$XDG_CONFIG_HOME` / `$HOME` handling in `GameOS/gameos/gameos.cpp`).

## Back-ports

Fixes copied from `mc2-opengl-remastered` follow `/mc2-backport`: cite the
remaster commit in the commit message, drop remaster-only diagnostics and
features, and keep the fix self-contained.

## Review checklist (use before saying work is done)

- Builds in all four configurations, or the unbuilt ones are named.
- Both renderers considered for any GL / shader / texture change.
- No new `#version`, no int literals in float shader math.
- No new pointer-in-`long`, no type punning, no x86 assumptions.
- No reformatting of untouched legacy code.
- Log entry written (`planning/log/`).
