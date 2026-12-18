# Build conventions

## CMake is the only build

- Top-level `CMakeLists.txt` adds `mclib/`, `mclib/mlr`, `mclib/gosfx`,
  `mclib/stuff`, `gui/`, `GameOS/gameos`, `GameOS/src`, and lists `code/*.cpp`
  in `SOURCES` by hand. A new game `.cpp` must be added to that list.
- Do not edit `MechCmd2.vcproj` / `mc2res.vcproj`; they are not built.
- Build type: `RelWithDebInfo` unless asked otherwise.
- The language is C++20 on every compiler (`CMAKE_CXX_STANDARD 20`, extensions
  off, set once in the top-level `CMakeLists.txt`). Do not add `-std=` or
  `/std:` flags per target. No `<format>` / `std::format` yet: Pi OS
  Bookworm's GCC 12 does not have it (GCC 13 does). C++23 comes later
  (`planning/future-features/REMASTER-ALIGNMENT.md`).

## The four configurations

Every change must build in all four (CI checks them on every push and PR):

| Config | Compiler | Renderer |
|---|---|---|
| Linux x64 | GCC | desktop GL (`MC2_GLES=OFF`) |
| Linux x64 | Clang | desktop GL |
| Linux arm64 | GCC | GLES (`MC2_GLES=ON`) |
| Windows x64 | MSVC (VS 2022) | desktop GL |

When you can only build one locally, say which ones were not built.

## Platform macros

- `LINUX_BUILD` is defined for **every** build, Windows included. Do not use it to
  mean "running on Linux".
- `PLATFORM_WINDOWS` is defined only by MSVC builds. Use it for real
  Windows-only code.
- `MC2_GLES` selects the GLES renderer.
- `USE_ASSEMBLER_CODE=0` always; never add inline x86 assembly. Use portable C++ or
  compiler builtins (such as `__builtin_return_address`).

## Portability traps already hit

- **`char` signedness.** The code assumes signed `char` (x86/MSVC). GCC/Clang
  builds pass `-fsigned-char` because `char` is unsigned on ARM. Do not remove it.
  In new code, use `int8_t` / `uint8_t` when the sign matters.
- **Fused multiply-add.** GCC/Clang builds pass `-ffp-contract=off` (decided
  2026-12-14): arm64 has FMA in its base set and both compilers fuse `a*b+c` by
  default, so float results there changed with inlining. Off, arm64 rounds as
  x64 does. Do not remove it, and add no `-ffast-math` or `/fp:fast`.
- **Pointer size.** On 64-bit Linux `long` is 64-bit but on Windows it is
  32-bit. Use `intptr_t` / `uintptr_t` / `size_t` for a pointer held as an
  integer. GCC and Clang reject `(int)ptr` and `(DWORD)ptr` but accept
  `(long)ptr`; the MSVC build makes pointer truncation an error (`/we4311
  /we4302 /we4312`), so CI's Windows job catches it.
- **Type punning.** GCC `-O2` breaks `*(long*)&someDouble` style punning (see the
  `ablxstd.cpp` fix). Use `memcpy`.
- **Windows header macros.** On MSVC, `<windows.h>` (reached through the
  platform headers) defines `small`, `near`, `far`, `min`, `max` and others as
  macros, so a variable called `small` breaks only the Windows build
  (`4b98eee`). Avoid those names, even in tests.
- **`-fpermissive` is gone** (the tree builds without it). Do not bring it back:
  it hid code that Clang and MSVC reject.

- **On-disk structs.** `code/ondisksizes.cpp` pins the sizes of the main structs
  in save games and game data files, for both `long` sizes (not all of them, and
  size only, not field order). A build failure there means a struct changed: fix
  it, or, if the change is intended, update the number and accept that older
  saves stop loading. New save structs get a pin.

## Warnings and static analysis

- **New code builds with `-Wall -Wextra -Werror`** (GCC/Clang) via
  `MC2_STRICT_WARNINGS`, applied per source file with
  `set_source_files_properties(<file> PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")`
  in the directory that owns the target. Add every new `.cpp` to that list.
  Legacy files keep the global flags; do not turn the strict set on for them
  wholesale.
- A target that holds new code but includes legacy headers should include those
  headers as `SYSTEM` (see `tests/unit/CMakeLists.txt`), so warnings report the
  new code only.
- **cppcheck** (`scripts/cppcheck_gate.py`) compares against
  `scripts/cppcheck-baseline.txt` and fails on any finding not in it: changed
  `.cpp` files, and up to 8 files that include a changed header, on every
  push/PR (`ci.yml`), the full tree nightly (`static.yml`). Fix new findings; for a genuine false positive use an inline
  `// cppcheck-suppress <id>` with a reason. Never add lines to the baseline by
  hand; regenerate it with the `update_baseline` run of `static.yml` (the
  baseline depends on the cppcheck version, so it comes from CI) after fixing
  findings, so counts only go down.
- **cppcheck versions.** The gate runs 2.19.0, built from source and cached
  (`.github/actions/cppcheck`, which pins the commit). The nightly run also runs
  Ubuntu 24.04's 2.13 against the same baseline, because each finds things the
  other misses. Checks that only fire on a pattern the legacy code uses
  everywhere are turned off in the gate, with the reason, not baselined.

## Dependencies

- The network transport (GameNetworkingSockets, protobuf, BoringSSL) is not a
  system package: `cmake/mc2_gns.cmake` builds pinned, hash-checked sources as
  separate projects at build time, so the game's flags stay out of them.
  `-DMC2_NET=OFF` leaves it out. Each archive is fetched with retries
  (`cmake/mc2_fetch.cmake`) into `MC2_DOWNLOAD_DIR`, which CI caches
  (`.github/actions/mc2-downloads`): a job that builds the game uses that
  action after its checkout. A new GNS version means checking
  `cmake/mc2_gns_boringssl_patch.cmake`, and its Windows backend is BCrypt.
- SDL3, SDL3_mixer and SDL3_ttf (`cmake/mc2_sdl3.cmake`, pinned with
  SHA-256, the remaster's versions): an installed package if it has the
  version, else on MSVC SDL's `*-devel-VC.zip`, else the sources built static
  at configure time into `MC2_SDL3_DIR`, which CI caches through the same
  action (`sdl3: true`; the key is the system and the compiler). Their build
  needs the headers in `scripts/sdl3-apt-packages.txt`: a Linux job installs
  them, with the rest of its build dependencies, through that action's
  `install: true` (`scripts/ci_linux_deps.sh`). `scripts/android/env.sh`
  reads the versions, hashes and SDL_mixer options for the APK from
  `cmake/mc2_sdl3.cmake`, so they are pinned once.
- Linux: system packages (`zlib1g-dev`, `libglew-dev` / `libgles-dev`, and
  SDL3's list above).
- Windows: `3rdparty.zip` (git-lfs), now for GLEW and zlib only. CI caches it
  by LFS object id to save LFS bandwidth: do not make CI fetch LFS objects on
  every run.
- Adding a dependency means updating: the apt list in `scripts/ci_linux_deps.sh`, the Windows
  `3rdparty` story, and all three `BUILD-*.md` files.

## Commits

- One logical change per commit; prefix with the area (`render:`, `gles:`,
  `arm64:`, `build:`, `ci:`, `fix:`, `msvc:`, `clang:`).
- Push to the `pi` remote only.
