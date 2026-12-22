# Dependencies:

Apt based distros:
```
sudo apt install cmake ninja-build pkg-config zlib1g-dev libglew-dev \
    $(grep -v '^#' scripts/sdl3-apt-packages.txt)
```

SDL3, SDL3_mixer and SDL3_ttf (pinned versions, `cmake/mc2_sdl3.cmake`) come
from the system when it has them at those versions; otherwise (Ubuntu 22.04 and
24.04, Debian bookworm, and every distribution for SDL3_mixer today) the first
configure downloads their sources and builds them as static libraries, which
takes a few minutes. SDL loads X11, Wayland, ALSA and PulseAudio when the game
runs, so the build needs their headers: `scripts/sdl3-apt-packages.txt` lists
them, and configure stops if SDL found no video or no audio driver. To keep the
built SDL3 between build directories, set `MC2_SDL3_DIR` the same way as
`MC2_DOWNLOAD_DIR` below; `-DMC2_SDL3_SOURCE=ON` always builds the pinned
sources, even where the system has SDL3.

glm (1.0.1, header-only) is vendored in `thirdparty/glm`: nothing to install.


The first build also downloads and compiles the network transport's libraries
(GameNetworkingSockets, protobuf, BoringSSL: pinned versions, `cmake/mc2_gns.cmake`),
which takes a few minutes and needs no packages. For a build with no network, or
without them, configure with `-DMC2_NET=OFF`.
Each download is retried; to keep the archives between build directories, set `MC2_DOWNLOAD_DIR` (a CMake option, or the environment variable at the first configure) to a folder of your own.

# Directory Setup

This guide assumes you have the following directory structure:

```
some-empty-directory
|
+---mc2
\---mc2srcdata


```
To properly clone `mc2srcdata` you will need `git-lfs`. Make sure it's installed on your system.

From an empty directory issue the following commands.

```
git clone https://github.com/alariq/mc2.git
git clone https://github.com/alariq/mc2srcdata.git
```


# Compiling

## Executable
```
cd mc2
mkdir build64
cd build64
cmake -DCMAKE_LIBRARY_ARCHITECTURE=x64 ..
make
```

Copy `mc2` executable and the `shaders` folder to your executable folder of preference (say mc2exe):

```
cp -r mc2 ../shaders <mc2exe location>
```

## Resource library
```
cd mc2
cd test_scripts/res_conv
./res_conv.pl
cd ../../res
mkdir build64
cd build64
cmake -DCMAKE_LIBRARY_ARCHITECTURE=x64 ..
make
```
Copy `libmc2res_64.so` to your executable folder of preference (say mc2exe):
```
cp libmc2res_64.so <mc2exe location>
```

## Building data

`mc2srcdata/build_scripts` has its own `README.md`

```
cd mc2srcdata
cd build_scripts
```


### Prerequisites

You need to build data tools from mc2 repository. And copy executeables in `build_scripts` folder.
Those are the necessary tools (they are built along with a game, so no additional actions should be taken):
 - aseconv
 - makefst
 - makersp
 - pak
 - text\_tool

```
cp ../../mc2/build64/out/data_tools/{aseconv,makefst,makersp,pak} .
cp ../../mc2/build64/out/text_tool/text_tool .

```
### Dependencies
 * `ffmpeg` is used to convert movies. You should have it in the PATH environment variable or just puch absolute path in `config.mk`

### Building
`make all BUILD_PLATFORM=linux`

### How to clean data:
`make clean BUILD_PLATFORM=linux`

### Move data to where you've built the game

You'll need to copy the following files to the game directory (mc2exe):

* data
* assets
* \*.cfg
* \*.fst
* testtxm.tga

```
cp -r assets/ data/ *.cfg *.fst testttxm.tga <location of mc2exe>
```

# Running the game

Go to your `mc2exe` folder and execute `./mc2`, your game should hopefully run! Have fun!

# Tested setups (pi-port)

- **Ubuntu 26.04 (WSL2)**: the main development environment. GCC 15.2,
  Clang 21, CMake 4.2, cppcheck 2.19, glslang 16. For the
  checks in `scripts/check.sh` and smoke runs also install `cppcheck`,
  `glslang-tools`, `xvfb` and `mesa-utils`, and build with Ninja:
  `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo`.
- **WSL with the checkout on a Windows disk** (`/mnt/c/...`): do not point
  CMake at it, since WSL reads files there about 50 times slower than on its own
  disk and the build mostly waits. Either clone inside WSL (`~/mc2`), or
  use `scripts/configure_build.sh --name mc2` and then
  `scripts/build.sh --build-dir ~/mc2-build/mc2/gl`, which build a copy on
  WSL's disk and keep it up to date (needs `rsync`).
- **Ubuntu 24.04**: the CI runners (`.github/workflows/`).
- **Ubuntu 22.04 (GCC 11)**: still builds (the release build for x64 runs
  there). SDL3 is built from source. Where a distribution has SDL3_mixer or
  SDL3_ttf without CMake config files, `cmake/FindSDL3_*.cmake` fall back to
  pkg-config.
- Under WSLg, `scripts/smoke.sh` still runs headless (Xvfb); pass
  `--display` to watch a run.
- Under WSLg the game does not grab the mouse: there a grab makes the window
  lose focus at once, so after Alt+Tab the game would ignore input. The cursor
  is still hidden while the game has focus. On any other display where focus
  goes the moment the game grabs, it stops grabbing for the rest of the run and
  says so in the log (`[INPUT] the mouse is not grabbed from now on`).
  `MC2_MOUSE_GRAB=0` never grabs, `MC2_MOUSE_GRAB=1` always does.
