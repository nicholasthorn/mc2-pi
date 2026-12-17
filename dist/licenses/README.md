# Licences

MechCommander 2 (this engine) is under the GNU General Public License v3:
`license.txt` next to the game. The source of each release is the tagged
commit at https://github.com/nicholasthorn/mc2-pi.

Game data is included only in `-full` packages. It is built from
https://github.com/alariq/mc2srcdata (the commit is in `DATA-VERSION`) and is
Microsoft's, distributed on a non-commercial basis under `EULA.txt` beside the
game. No other package contains it.

## Compiled into the game (every package)

| Library | Use | Licence | File |
|---|---|---|---|
| pl_mpeg | Movie playback | MIT | `pl_mpeg.txt` |
| stb_image | Image loading | MIT or public domain | `stb.txt` |
| bcdec 0.98 | Decoding compressed textures | MIT or public domain | `bcdec.txt` |
| Dear ImGui 1.91.8 | Overlay screens | MIT | `imgui.txt` |
| Karla Regular | The overlay's font | SIL Open Font License 1.1 | `imgui.txt` |

## SDL (every package)

The Linux packages link SDL3 and SDL3_mixer into `mc2` (and SDL3_ttf into
`tools/text_tool`); the Windows package ships them as DLLs; the Quest APK as
shared libraries. SDL_mixer is built with only the decoders that need no other
library.

| Library, version | Licence | File here |
|---|---|---|
| SDL 3.4.20 (`SDL3.dll`, `libSDL3.so`) | zlib | `SDL3.txt` |
| SDL_mixer 3.2.4 (`SDL3_mixer.dll`, `libSDL3_mixer.so`) | zlib | `SDL3_mixer.txt` |
| dr_flac, dr_mp3 (FLAC, MP3), in SDL_mixer | MIT-0 or public domain | `SDL3_mixer-dr_libs.txt` |
| stb_vorbis (Ogg Vorbis), in SDL_mixer | MIT or public domain | `stb.txt` |
| SDL_ttf 3.2.2, in `tools/text_tool` (Linux packages) | zlib | `SDL3_ttf.txt` |

`text_tool` uses the system's FreeType, which comes with its licence through
the system package manager.

## Bundled with the Windows package

The Linux packages use the system's own GLEW and zlib, which come with their
licences through the system package manager. `mc2.exe` links zlib
statically, so its licence is listed although there is no zlib DLL.

| File | Library, version | Licence | File here |
|---|---|---|---|
| `glew32.dll` | GLEW 2.2.0 | Modified BSD, MIT, Khronos | `GLEW.txt` |
| (in `mc2.exe`) | zlib 1.3.1 | zlib | `zlib.txt` |
| `vcruntime140.dll`, `vcruntime140_1.dll`, `msvcp140.dll` | Microsoft Visual C++ runtime | Distributable code under the Visual Studio licence terms | |

## The network transport

Compiled into the game in every package and the Quest APK. Windows uses the
system's BCrypt in place of BoringSSL.

| Library | Licence | File |
|---|---|---|
| GameNetworkingSockets 1.6.1, patched (`cmake/mc2_gns_boringssl_patch.cmake`) | BSD-3-Clause | `GameNetworkingSockets.txt` |
| curve25519-donna, ed25519-donna, in GameNetworkingSockets | Public domain | `GameNetworkingSockets-bundled.txt` |
| sha1-wpa, in GameNetworkingSockets | BSD | `GameNetworkingSockets-bundled.txt` |
| protobuf 21.12 | BSD-3-Clause | `protobuf.txt` |
| BoringSSL 0.20260929.0 | Apache-2.0 | `BoringSSL.txt` |

## Bundled with the Meta Quest APK

Besides SDL (above):

| File | Library, version | Licence | File here |
|---|---|---|---|
| `libopenxr_loader.so` | OpenXR loader 1.1.65 | Apache 2.0 | `OpenXR-loader.txt` |

SDL_mixer's optional decoders (libxmp, Opus, WavPack, GME, FluidSynth,
Timidity) are turned off in every build, so they are not listed.
