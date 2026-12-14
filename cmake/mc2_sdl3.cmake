# SDL3, SDL3_mixer and SDL3_ttf: the platform layer's window, input, sound
# and the text tool's fonts. The versions are the remaster's (its
# 3rdparty/vcpkg.json at c5bc87466); scripts/android/env.sh pins the same two
# for the Quest and phone builds.
#
# Each library comes from the first of:
#   1. an installed package (CMake config files; for the two satellite
#      libraries also pkg-config): distributions that ship SDL3, Homebrew,
#      or a prefix passed in CMAKE_PREFIX_PATH;
#   2. on MSVC, SDL's own development package for Visual C++ (the *-devel-VC.zip
#      of the release), downloaded and checked against its SHA-256: no
#      3rdparty.zip change and no Git LFS traffic;
#   3. elsewhere, the release's sources, built while CMake configures and
#      installed as static libraries into the build tree. Ubuntu 22.04/24.04 and
#      Raspberry Pi OS bookworm have no SDL3 packages, and no distribution has
#      SDL3_mixer 3.x yet, so this is the usual path on Linux. Static linking
#      keeps the release packages free of an SDL3 runtime the system cannot
#      supply; SDL itself still loads X11, Wayland, KMSDRM, ALSA, PulseAudio and
#      PipeWire when the game runs, so the build needs their -dev packages
#      (BUILD-LINUX.md, BUILD-PI.md) and fails here when it found none.
#
# MC2_SDL3_SOURCE=ON skips 1 and builds the pinned sources (the release
# workflows use it, so a package never depends on what a runner had
# installed); MSVC still takes 2, SDL's own build of the same release. The archives go to MC2_DOWNLOAD_DIR and the built libraries to
# MC2_SDL3_DIR (default: inside the build tree; both are also read from the
# environment), which CI keeps in its cache (.github/actions/mc2-downloads), so
# a job builds SDL3 only when this file changes. Compilers and ccache are
# passed through.
#
# Defines SDL3::SDL3, SDL3_mixer::SDL3_mixer and (not on Android) SDL3_ttf::SDL3_ttf,
# and MC2_SDL3_RUNTIME_DLLS: on Windows the DLLs to copy next to the executables.

# The pins and the SDL_mixer options below are also the Android build's:
# scripts/android/env.sh reads them from this file, so keep each pin a
# one-line set() and the options one block.
set(MC2_SDL3_VERSION 3.4.20)
set(MC2_SDL3_MIXER_VERSION 3.2.4)
set(MC2_SDL3_TTF_VERSION 3.2.2)
set(_sdl3_src_sha     f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f)
set(_sdl3_mixer_sha   182a07c745375e113dc740d43964ff21b0be29f29f59876c4dbc4db3d32f6901)
set(_sdl3_ttf_sha     63547d58d0185c833213885b635a2c0548201cc8f301e6587c0be1a67e1e045d)
set(_sdl3_vc_sha       1ec3009655ee37b1f73e52b3b120acc5afd8abaf9532f3303b1bf1dfe91b5969)
set(_sdl3_mixer_vc_sha f4263ed5082fb7018059d64952017534e26821e9e878ce6b8c924b77cb17c4fb)
set(_sdl3_ttf_vc_sha   67805c5babfc49ca0c56882dc9b8cabbcdd1e6f9edde10ddac91ddb38f3afb8c)

# WAV is the only format the game loads. The decoders that need no other
# library (WAV, AIFF, VOC, AU, dr_flac, dr_mp3, stb_vorbis) stay on; the rest
# are off
set(_sdl3_mixer_opts
    -DSDLMIXER_VENDORED=OFF -DSDLMIXER_DEPS_SHARED=OFF -DSDLMIXER_TESTS=OFF -DSDLMIXER_EXAMPLES=OFF
    -DSDLMIXER_FLAC_LIBFLAC=OFF -DSDLMIXER_GME=OFF -DSDLMIXER_MOD=OFF -DSDLMIXER_MP3_MPG123=OFF
    -DSDLMIXER_MIDI=OFF -DSDLMIXER_OPUS=OFF -DSDLMIXER_VORBIS_VORBISFILE=OFF -DSDLMIXER_WAVPACK=OFF
)

option(MC2_SDL3_SOURCE "Always build the pinned SDL3 sources instead of using installed packages" OFF)

# Shared with cmake/mc2_gns.cmake, whichever is included first defines it
if(NOT "$ENV{MC2_DOWNLOAD_DIR}" STREQUAL "")
    file(TO_CMAKE_PATH "$ENV{MC2_DOWNLOAD_DIR}" _mc2_download_default)
else()
    set(_mc2_download_default "${CMAKE_BINARY_DIR}/mc2_downloads")
endif()
set(MC2_DOWNLOAD_DIR "${_mc2_download_default}" CACHE PATH
    "Folder for third-party source archives (SDL3, the network transport), kept between builds")
file(MAKE_DIRECTORY "${MC2_DOWNLOAD_DIR}")

if(NOT "$ENV{MC2_SDL3_DIR}" STREQUAL "")
    file(TO_CMAKE_PATH "$ENV{MC2_SDL3_DIR}" _sdl3_root_default)
else()
    set(_sdl3_root_default "${CMAKE_BINARY_DIR}/mc2_sdl3")
endif()
set(MC2_SDL3_DIR "${_sdl3_root_default}" CACHE PATH
    "Folder where SDL3 is unpacked and, when built from source, installed (its prefix/)")
set(_sdl3_root "${MC2_SDL3_DIR}")
set(_sdl3_prefix "${_sdl3_root}/prefix")
set(MC2_SDL3_RUNTIME_DLLS "")
set(_sdl3_fetch_script "${CMAKE_CURRENT_LIST_DIR}/mc2_fetch.cmake")

# Downloads url (sha256) into MC2_DOWNLOAD_DIR, with mc2_fetch.cmake's retries,
# and unpacks it under _sdl3_root/src; sets <out> to the folder it made
function(_mc2_sdl3_unpack out url sha dirname)
    get_filename_component(_name "${url}" NAME)
    set(_archive "${MC2_DOWNLOAD_DIR}/${_name}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -DURL=${url} -DSHA256=${sha} "-DFILE=${_archive}"
        -P "${_sdl3_fetch_script}")
    if(NOT EXISTS "${_archive}")
        message(FATAL_ERROR "SDL3: could not download ${url}")
    endif()
    file(SHA256 "${_archive}" _have)
    if(NOT _have STREQUAL sha)
        message(FATAL_ERROR "SDL3: ${_archive} has SHA-256 ${_have}, not ${sha}")
    endif()
    set(_dir "${_sdl3_root}/src/${dirname}")
    if(NOT EXISTS "${_dir}/.mc2-unpacked-${sha}")
        file(REMOVE_RECURSE "${_dir}")
        file(MAKE_DIRECTORY "${_sdl3_root}/src")
        file(ARCHIVE_EXTRACT INPUT "${_archive}" DESTINATION "${_sdl3_root}/src")
        file(WRITE "${_dir}/.mc2-unpacked-${sha}" "")
    endif()
    set(${out} "${_dir}" PARENT_SCOPE)
endfunction()

# Configures, builds and installs one library from its sources into
# _sdl3_prefix, once per set of arguments (a stamp records them)
function(_mc2_sdl3_build name url sha dirname)
    set(_args
        -DCMAKE_BUILD_TYPE=Release
        "-DCMAKE_INSTALL_PREFIX=${_sdl3_prefix}"
        -DCMAKE_INSTALL_LIBDIR=lib
        "-DCMAKE_PREFIX_PATH=${_sdl3_prefix}"
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON
        -DBUILD_SHARED_LIBS=OFF
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
        "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        ${ARGN})
    if(CMAKE_GENERATOR_PLATFORM)
        list(APPEND _args -A "${CMAKE_GENERATOR_PLATFORM}")
    endif()
    if(CMAKE_OSX_ARCHITECTURES)
        list(APPEND _args "-DCMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}")
    endif()
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        list(APPEND _args "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
    # the stamp leaves the compiler launcher out: ccache or not, the result is the same
    set(_stamp "${_sdl3_root}/${name}.stamp")
    string(SHA256 _want "${sha};${CMAKE_GENERATOR};${_args}")
    list(APPEND _args
        "-DCMAKE_C_COMPILER_LAUNCHER=${CMAKE_C_COMPILER_LAUNCHER}"
        "-DCMAKE_CXX_COMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}")
    if(EXISTS "${_stamp}")
        file(READ "${_stamp}" _have)
        if(_have STREQUAL _want)
            return()
        endif()
    endif()
    # unpacked only to build: the sources go again once it is installed
    _mc2_sdl3_unpack(_src "${url}" "${sha}" "${dirname}")
    set(_bin "${_sdl3_root}/build-${name}")
    file(REMOVE_RECURSE "${_bin}")
    message(STATUS "SDL3: building ${dirname} from source into ${_sdl3_prefix}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -S "${_src}" -B "${_bin}" -G "${CMAKE_GENERATOR}" ${_args}
        OUTPUT_FILE "${_sdl3_root}/${name}-configure.log" ERROR_FILE "${_sdl3_root}/${name}-configure.log"
        RESULT_VARIABLE _rv)
    if(NOT _rv EQUAL 0)
        file(READ "${_sdl3_root}/${name}-configure.log" _log)
        message(FATAL_ERROR "SDL3: configuring ${dirname} failed:\n${_log}")
    endif()
    include(ProcessorCount)
    ProcessorCount(_jobs)
    if(_jobs EQUAL 0)
        set(_jobs 4)
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" --build "${_bin}" --config Release --target install --parallel ${_jobs}
        OUTPUT_FILE "${_sdl3_root}/${name}-build.log" ERROR_FILE "${_sdl3_root}/${name}-build.log"
        RESULT_VARIABLE _rv)
    if(NOT _rv EQUAL 0)
        file(READ "${_sdl3_root}/${name}-build.log" _log)
        string(LENGTH "${_log}" _len)
        if(_len GREATER 20000)
            math(EXPR _from "${_len} - 20000")
            string(SUBSTRING "${_log}" ${_from} -1 _log)
        endif()
        message(FATAL_ERROR "SDL3: building ${dirname} failed (end of ${_sdl3_root}/${name}-build.log):\n${_log}")
    endif()
    # a static SDL without a way to show a window or play a sound builds, and
    # then fails on the player's machine: stop here instead
    if(name STREQUAL "sdl3" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        file(GLOB_RECURSE _sdl3_cfg "${_bin}/include-config-release/build_config/SDL_build_config.h")
        if(NOT _sdl3_cfg)
            file(GLOB_RECURSE _sdl3_cfg "${_bin}/*SDL_build_config.h")
        endif()
        if(NOT _sdl3_cfg)
            message(FATAL_ERROR "SDL3: no SDL_build_config.h in ${_bin}, so the video and audio drivers cannot be checked")
        endif()
        list(GET _sdl3_cfg 0 _sdl3_cfg)
        file(READ "${_sdl3_cfg}" _cfg)
        set(_video "")
        set(_audio "")
        foreach(_d X11 WAYLAND KMSDRM)
            if(_cfg MATCHES "#define SDL_VIDEO_DRIVER_${_d} 1")
                list(APPEND _video ${_d})
            endif()
        endforeach()
        foreach(_d ALSA PULSEAUDIO PIPEWIRE)
            if(_cfg MATCHES "#define SDL_AUDIO_DRIVER_${_d} 1")
                list(APPEND _audio ${_d})
            endif()
        endforeach()
        if(NOT _video OR NOT _audio)
            message(FATAL_ERROR "SDL3 was built without a video (${_video}) or audio (${_audio}) driver: "
                "install the -dev packages BUILD-LINUX.md lists (X11, Wayland, ALSA, PulseAudio) and configure again")
        endif()
        message(STATUS "SDL3: video ${_video}, audio ${_audio}")
    endif()
    # only the installed files are used from here on: dropping the sources
    # and the build keeps a cached MC2_SDL3_DIR small
    file(REMOVE_RECURSE "${_bin}" "${_src}")
    file(WRITE "${_stamp}" "${_want}")
endfunction()

set(_sdl3_rel "https://github.com/libsdl-org")
set(_sdl3_need_ttf TRUE)
if(ANDROID)
    # the Android build has no text_tool; scripts/android/build.sh supplies
    # SDL3 and SDL3_mixer through CMAKE_PREFIX_PATH
    set(_sdl3_need_ttf FALSE)
endif()

# 1. installed packages
if(NOT MC2_SDL3_SOURCE)
    find_package(SDL3 ${MC2_SDL3_VERSION} CONFIG QUIET)
    if(SDL3_FOUND)
        find_package(SDL3_mixer ${MC2_SDL3_MIXER_VERSION} QUIET)
        if(_sdl3_need_ttf)
            find_package(SDL3_ttf QUIET)
        endif()
    endif()
endif()

if(ANDROID AND NOT (TARGET SDL3::SDL3 AND TARGET SDL3_mixer::SDL3_mixer))
    message(FATAL_ERROR "SDL3: the Android build takes SDL3 and SDL3_mixer from scripts/android/build.sh")
endif()

# 2. MSVC: SDL's development packages for Visual C++
if(MSVC)
    if(NOT TARGET SDL3::SDL3)
        _mc2_sdl3_unpack(_dir "${_sdl3_rel}/SDL/releases/download/release-${MC2_SDL3_VERSION}/SDL3-devel-${MC2_SDL3_VERSION}-VC.zip"
            ${_sdl3_vc_sha} SDL3-${MC2_SDL3_VERSION})
        find_package(SDL3 ${MC2_SDL3_VERSION} CONFIG REQUIRED NO_DEFAULT_PATH PATHS "${_dir}/cmake")
    endif()
    if(NOT TARGET SDL3_mixer::SDL3_mixer)
        _mc2_sdl3_unpack(_dir "${_sdl3_rel}/SDL_mixer/releases/download/release-${MC2_SDL3_MIXER_VERSION}/SDL3_mixer-devel-${MC2_SDL3_MIXER_VERSION}-VC.zip"
            ${_sdl3_mixer_vc_sha} SDL3_mixer-${MC2_SDL3_MIXER_VERSION})
        find_package(SDL3_mixer ${MC2_SDL3_MIXER_VERSION} CONFIG REQUIRED NO_DEFAULT_PATH PATHS "${_dir}/cmake")
    endif()
    if(_sdl3_need_ttf AND NOT TARGET SDL3_ttf::SDL3_ttf)
        _mc2_sdl3_unpack(_dir "${_sdl3_rel}/SDL_ttf/releases/download/release-${MC2_SDL3_TTF_VERSION}/SDL3_ttf-devel-${MC2_SDL3_TTF_VERSION}-VC.zip"
            ${_sdl3_ttf_vc_sha} SDL3_ttf-${MC2_SDL3_TTF_VERSION})
        find_package(SDL3_ttf ${MC2_SDL3_TTF_VERSION} CONFIG REQUIRED NO_DEFAULT_PATH PATHS "${_dir}/cmake")
    endif()
    foreach(_t SDL3::SDL3 SDL3_mixer::SDL3_mixer SDL3_ttf::SDL3_ttf)
        if(TARGET ${_t})
            list(APPEND MC2_SDL3_RUNTIME_DLLS "$<TARGET_FILE:${_t}>")
        endif()
    endforeach()
endif()

# 3. the pinned sources, built static
if(NOT TARGET SDL3::SDL3)
    set(_sdl3_opts -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF
        -DSDL_EXAMPLES=OFF -DSDL_INSTALL_DOCS=OFF
        # XTest only serves SDL's own test automation
        -DSDL_X11_XTEST=OFF)
    _mc2_sdl3_build(sdl3 "${_sdl3_rel}/SDL/releases/download/release-${MC2_SDL3_VERSION}/SDL3-${MC2_SDL3_VERSION}.tar.gz"
        ${_sdl3_src_sha} SDL3-${MC2_SDL3_VERSION} ${_sdl3_opts})
    find_package(SDL3 ${MC2_SDL3_VERSION} CONFIG REQUIRED NO_DEFAULT_PATH PATHS "${_sdl3_prefix}")
endif()

if(NOT TARGET SDL3_mixer::SDL3_mixer)
    _mc2_sdl3_build(sdl3_mixer "${_sdl3_rel}/SDL_mixer/releases/download/release-${MC2_SDL3_MIXER_VERSION}/SDL3_mixer-${MC2_SDL3_MIXER_VERSION}.tar.gz"
        ${_sdl3_mixer_sha} SDL3_mixer-${MC2_SDL3_MIXER_VERSION}
        ${_sdl3_mixer_opts} "-DSDL3_DIR=${SDL3_DIR}")
    find_package(SDL3_mixer ${MC2_SDL3_MIXER_VERSION} CONFIG REQUIRED NO_DEFAULT_PATH PATHS "${_sdl3_prefix}")
endif()

if(_sdl3_need_ttf AND NOT TARGET SDL3_ttf::SDL3_ttf)
    # text_tool only. FreeType comes from the system (libfreetype-dev,
    # Homebrew's freetype); no HarfBuzz or SVG emoji
    _mc2_sdl3_build(sdl3_ttf "${_sdl3_rel}/SDL_ttf/releases/download/release-${MC2_SDL3_TTF_VERSION}/SDL3_ttf-${MC2_SDL3_TTF_VERSION}.tar.gz"
        ${_sdl3_ttf_sha} SDL3_ttf-${MC2_SDL3_TTF_VERSION}
        -DSDLTTF_VENDORED=OFF -DSDLTTF_HARFBUZZ=OFF -DSDLTTF_PLUTOSVG=OFF -DSDLTTF_SAMPLES=OFF
        "-DSDL3_DIR=${SDL3_DIR}")
    find_package(SDL3_ttf ${MC2_SDL3_TTF_VERSION} CONFIG REQUIRED NO_DEFAULT_PATH PATHS "${_sdl3_prefix}")
endif()

get_target_property(_sdl3_type SDL3::SDL3 TYPE)
message(STATUS "SDL3 ${SDL3_VERSION} (${_sdl3_type}) from ${SDL3_DIR}")
