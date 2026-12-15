# Releases

Status: phases 1 and 2 built (2026-11-01, branch `release/prep`): packages
from `scripts/package.sh`, `.github/workflows/release.yml` making a draft
release from a `v*` tag. Phases 3 onwards (AppImages, package smoke tests,
the first release candidate) are still to do. This is the plan for
downloadable builds on GitHub Releases. Progress is tracked in `PROGRESS.md`.

## Goals

Two audiences, one release:

1. **Constrained systems, first-class:** the Raspberry Pi 4 and Pi 400 (4 GB,
   shared with the GPU; V3D GPU with OpenGL ES 3.1) on Raspberry Pi OS. It is
   the hardest target and where the fork started, so the Pi package gets the
   most care: small, tuned defaults, tested on hardware before a release is
   called supported.
2. **Everyone else:** ready-to-run builds for ordinary Linux and Windows PCs, so
   anyone can play without compiling anything.

Each platform has a `-full` package with the game data, so one download is
enough; this is allowed non-commercially by Microsoft's EULA 3(A), and nothing
about a release may charge for it. Engine-only packages stay, and the Linux ones
ship the data tools (see "Game data" below).

## Packages

| Package | For | Renderer | Built on | Format |
|---|---|---|---|---|
| `mc2-<ver>-rpi-arm64.tar.gz` | Pi 4 / 400 (and Pi 5) on Raspberry Pi OS 64-bit (bookworm) | GLES 3.1 | `debian:bookworm` container on the arm64 runner | Tarball; SDL3 linked in statically, other libraries from the system (`apt` line in the README) |
| `mc2-<ver>-linux-x86_64.AppImage` | Most Linux PCs | Desktop GL | Oldest supported base (Ubuntu 22.04, glibc 2.35) | AppImage bundling GLEW, zlib (SDL3 is linked in) |
| `mc2-<ver>-linux-arm64.AppImage` | Other arm64 Linux machines (SBCs, ARM laptops) | GLES 3.1 | `debian:bookworm` on the arm64 runner | AppImage, as above |
| `mc2-<ver>-windows-x64.zip` | Windows 10 / 11 | Desktop GL | `windows-2022`, MSVC | Zip: unpack and run |
| `mc2-<ver>-quest-arm64.apk`, with `-files.tar.gz` (shaders, licences) and `-symbols.tar.gz` | Meta Quest 2 / 3 / Pro, sideloaded (test build) | GLES 3.1, OpenXR | `ubuntu-24.04`, Android NDK | APK; job `quest` in `release.yml`, setup in `android/README.md` |
| `mc2-<ver>-<platform>-full.tar.gz` or `.zip` | The Pi, Linux x64 and Windows packages above, plus game data, `options.cfg` and `EULA.txt`: unpack and play | As the package | Job `full` in `release.yml`, added to the package | Tarball or zip, no movies |
| `mc2-<ver>-debug-symbols.tar.gz` | Crash reports | | All of the above | Separate, so the game packages stay small |
| `SHA256SUMS` | Checking downloads | | | |

Every game package contains: the game executable, the resource library
(`libmc2res_64.so` / `mc2res.dll`), `shaders/`, the data tools in `tools/`,
`scripts/build_gamedata.sh`, an install note, `license.txt` (GPL v3), and the
third-party licenses for anything bundled.

### Raspberry Pi package (constrained target)

- **Matches Raspberry Pi OS exactly.** Built in a `debian:bookworm` arm64
  container, so the glibc version is the Pi's. SDL3 is built from its pinned
  sources and linked in statically (bookworm has no SDL3 packages).
  A binary built on `ubuntu-24.04-arm` (as CI does today) would need a newer
  glibc than Raspberry Pi OS has.
- **Lean.** Stripped binaries (symbols in the separate archive), system
  libraries instead of bundled ones, no upscaled textures.
- **Tuned for the Pi's CPU** without excluding other arm64 chips: generic
  ARMv8-A code with `-mtune=cortex-a72` (Pi 4/400). Measure before going
  further (`-mcpu` would tie it to one core type).
- **Low settings by default.** The game's first launch runs a hardware "sniffer"
  to pick settings; check what it picks on the Pi, and ship a low-detail
  `options.cfg` template if it picks too high.
- **Requirements to state in the release notes:** Raspberry Pi OS 64-bit
  (bookworm or later) with the desktop, the default KMS graphics driver
  (Mesa V3D), and the RAM figure measured in testing. 32-bit Raspberry Pi OS is
  not supported at first (see open questions).
- **Hardware check before calling it supported:** until a Pi runs in CI
  (`QUALITY-ROADMAP.md` Phase 7), each release gets a manual run on a Pi 400:
  main menu, two missions to completion, frame rate noted in the release notes.

### General Linux and Windows packages (everyone)

- **Linux AppImage:** one file that runs on most distributions without
  installing anything. Built with `linuxdeploy` on the oldest base we support,
  so it also runs on newer ones. Desktop GL (any GPU with OpenGL 4.0 or later).
- **Linux arm64 AppImage:** the GLES build for arm64 machines other than the Pi.
  Built in CI and smoke-tested, but not hardware-tested each release.
- **Windows zip:** `mc2.exe`, `mc2res.dll`, `shaders/`, the SDL3 / SDL3_mixer
  DLLs from SDL's own packages, GLEW from `3rdparty.zip`, and the Microsoft C++
  runtime DLLs (`vcruntime140.dll`, `vcruntime140_1.dll`, `msvcp140.dll`) next
  to the executable, so nothing needs installing. Not code-signed, so Windows
  SmartScreen will warn on first run; the release notes say how to proceed.

## Support levels

| Level | Platforms | Meaning |
|---|---|---|
| Tested | Pi 4/400 on Raspberry Pi OS 64-bit; Windows 10/11 x64; Linux x64 AppImage on Ubuntu LTS | Run by hand before each release |
| Built | Linux arm64 AppImage; other Linux distributions | Built and smoke-tested in CI only |
| Test build | Meta Quest APK | Built in CI, not smoke-tested there; run on a headset by hand |

The Pi moves to "Tested" once a release has been run on real hardware; until
then the release notes say it is untested on hardware.

## Game data

- The `-full` packages have it, from job `gamedata` (shared cache with `smoke.yml`,
  no movies, so no Git LFS traffic on the upstream repo).
- Otherwise players build the data from [alariq/mc2srcdata](https://github.com/alariq/mc2srcdata)
  once; the result is platform independent, so it can be built on a PC and
  copied to a Pi.
- `scripts/build_gamedata.sh` needs a `--tools-dir` option so it can use the
  packaged `tools/` instead of a CMake build tree.
- It is a bash + GNU make pipeline. Windows players need WSL or MSYS2, or can
  build the data on any Linux machine (including a Pi) and copy it over. A
  Windows-native data build is a possible later improvement.

## How a release is made

0. Tag a commit that `smoke.yml` passed on: it runs after the merge, so the tip
   of `pi-port` may not have been tested yet, or may be failing (the issue
   "Smoke is failing on pi-port").
   `GH_REPO=nicholasthorn/mc2-pi scripts/ci_last_green.sh smoke.yml pi-port pi/pi-port`
   prints the newest one that passed.
1. `.github/workflows/release.yml` runs on `push: tags: ['v*']`:
   - one job per package, each running the unit tests before packaging;
   - a **package smoke test**: unpack the Linux packages and run
     `scripts/smoke.sh` on them with the cached game data from `smoke.yml`
     (tests what users download, not the build tree);
   - a final job that writes `SHA256SUMS` and creates a **draft** release with
     generated notes (`gh release create`, `permissions: contents: write`).
2. Review the draft, run the hardware checks above, add the Pi results to the
   notes, publish.
3. Versions: `vMAJOR.MINOR.PATCH`. Minor for features, patch for fixes;
   release candidates as `v0.2.0-rc1` (marked pre-release). This repository
   starts at **0.2**: upstream `alariq/mc2` has released `v0.1.0` to `v0.1.3`,
   and `pi-port` contains all of them (decided 2026-11-01). The upstream tags
   are in a local clone through the `origin` remote: push a release tag by
   name (`git push pi refs/tags/v0.2.0-rc1`), never with `--tags`, which
   would push upstream's tags too and start a release run for each.

The rest of the one-download plan (a single Quest APK, an Omnitech helper) is in
`future-features/EASY-INSTALL.md`.

## Licensing checklist

- Game data only in `-full` packages, with `EULA.txt`, keeping its notices; no
  charge for any download. No Omnitech data in any package: its licence grants
  no right to redistribute it.
- `license.txt` (GPL v3); the source for each release is the tagged commit,
  which GitHub attaches automatically.
- Third-party licenses for bundled libraries: SDL3, SDL3_mixer (and the
  decoders built into it), SDL3_ttf, GLEW, zlib, pl_mpeg; and Microsoft's
  redistribution terms for the C++ runtime DLLs.

## Phases

| Phase | What | Exit criterion |
|---|---|---|
| 1. Packaging scripts | `scripts/package.sh` (Linux) and a Windows equivalent; `--tools-dir` for `build_gamedata.sh`; install notes; license bundle | A package built locally runs on a clean machine |
| 2. Release workflow | `release.yml` with the Pi tarball, Windows zip and a plain Linux x64 tarball; draft release | A test tag produces a draft with all three |

### As built (phases 1 and 2)

- `scripts/package.sh --build-dir DIR --platform rpi-arm64|linux-x86_64|windows-x64
  --version VER` stages a game directory without data and archives it, one
  script for all three (bash runs on the Windows runner too). Binaries are
  stripped; their debug information goes in `<package>-symbols.tar.gz`
  (Linux `.debug` files with a debuglink, Windows `.pdb`).
- The package is the game folder: `mc2` (or `mc2.exe`), the resource
  library, `shaders/`, `license.txt`, `licenses/`, `INSTALL.md` (from
  `dist/`), `VERSION`. Linux and Pi packages add `tools/` and
  `build_gamedata.sh`, which uses that `tools/` when given neither
  `--build-dir` nor `--tools-dir`, so `./build_gamedata.sh --src-data ...
  --out .` fills the unpacked package with data.
- **Windows has no data tools,** a change from the plan above: the data build
  is bash and make, so Windows players build the data with a Linux package
  (WSL, a Linux PC or the Pi) and copy it over. The zip bundles only the
  DLLs `mc2.exe` imports, `SDL3.dll`, `SDL3_mixer.dll` and `glew32.dll`
  (zlib is linked statically from `zlib.lib`; SDL3_ttf is used only by
  `text_tool`), and the MSVC runtime from the runner's Visual Studio.
- Third-party licences are in `dist/licenses/`, from upstream at the
  versions shipped (SDL 3.4.20, SDL_mixer 3.2.4 with its built-in dr_flac,
  dr_mp3 and stb_vorbis, SDL_ttf 3.2.2, GLEW 2.2.0, zlib 1.3.1); pl_mpeg and
  stb are compiled into every build. The Linux packages link SDL3 in
  statically (SDL 2 came from the system before the 2026-12 port).
- `release.yml`: the Pi package in `debian:bookworm` on the arm64 runner with
  `-mtune=cortex-a72`, Linux x64 on `ubuntu-22.04` (glibc 2.35), Windows on
  `windows-2022`; unit tests in each; a tag creates a draft release with
  `SHA256SUMS`, a pre-release for tags with a hyphen. `workflow_dispatch`
  and pull requests that touch the packaging are dry runs (artifacts only).
- `3rdparty.zip` had zlib 1.2.3 (2005), linked statically into `mc2.exe`;
  replaced 2026-11-01 with zlib 1.3.1 built from the official tag
  (`madler/zlib` `51b7f2ab`) with its own `win32/Makefile.msc` on a GitHub
  `windows-2022` runner, x64 and x86, same file names.
| 3. AppImages | Linux x64 and arm64 AppImages on old bases | AppImage runs on Ubuntu 22.04 and a current Fedora |
| 4. Package smoke tests | Smoke runs against the unpacked packages in `release.yml` | Release fails if a package does not start a mission |
| 5. First release candidate | `v0.2.0-rc1`, pre-release | Downloaded and run on Windows, Linux x64 and a Pi 400 |
| 6. First release | `v0.2.0` | Pi hardware results in the notes |

## Open questions

- 32-bit Raspberry Pi OS (armhf): still common on older installs. Worth a
  package? It needs a CI build and a check of the 32-bit code paths.
- A `.deb` for the Pi instead of (or as well as) the tarball?
- Pi 5: should work (same GLES 3.1 level); test when hardware is available.
- Minimum RAM: does a 2 GB Pi 4 run the game? Measure.
- Flatpak or a distribution package for Linux, later?
- Code signing for Windows: costs money; only if SmartScreen warnings become a
  real problem.
