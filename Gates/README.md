# Gates

The typed gate table: every `MC2_*` environment variable the engine reads is a row in `gate_rows.inc` (compiled by `gate_table.cpp`), and code reads it by registered name.
From mc2-vulkan-remastered (pinned `c5bc87466`), alignment step 11; the module is theirs, the rows are ours.

- Read: `mc2::gate::get<"MC2_X">()` (`gate.h`); a name that is not in the table does not compile. String rows: `str<>()`, or `raw<>()` for the text or `nullptr` as `getenv` gave it (`gate_cold.h`).
- Add a row: one line in `gate_rows.inc`, sorted by name, with the rule of the reader it replaces (`gate_types.h` lists them) and its default; then `python3 tools/gate_gen.py --write`. CI runs `--check`.
- `MC2_CONFIG_DUMP=all` prints every row and its value at startup as `[CONFIG v1]` lines; by default only the rows the environment sets and a summary. `MC2_CONFIG_STRICT=1` makes a bad value or an unregistered `MC2_*` variable fatal (exit 78).
- Raw `getenv("MC2_...")` outside `Gates/` fails the legacy-idiom ratchet (`tools/cxx17_ratchet`, LG19/LG20).
- Not taken from the remaster: its player-run environment policy (`enableEnvPolicy`), which ignores most `MC2_*` variables in a release build.

## Setting a gate from a test driver or tool

Do not set a gate with a string literal (`_putenv("MC2_X=1")`, `setenv("MC2_X", ...)`): no registry check sees the name, so a rename or a retired row leaves the driver silently setting nothing.
Use `gate::ScopedOverride` (`gate_cold.h`):

```cpp
{
    gate::ScopedOverride<"MC2_SSAO"> ssao("1");   // name checked against the table at compile time
    spawnChild();                                  // the child inherits MC2_SSAO=1
}                                                  // previous value (or "unset") restored, gate cache cleared
```

- The change is made in the process environment, so child processes started inside the scope inherit it.
- The constructor and the destructor both drop the gate's cached value, so `gate::get<>()` in the same process sees the new text at once.
- `nullptr` or `""` clears the variable for the scope (the Windows CRT cannot hold an empty value).
- Scopes nest and unwind in reverse order. Single-threaded phases only, the same contract as `gate::invalidate()`.
- `ScopedEnv(name, value)` is the untyped base; use it only where the name is a runtime string.
