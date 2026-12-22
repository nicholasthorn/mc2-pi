cmake_minimum_required (VERSION 3.10)
project(gameos)

set(SOURCES ${SOURCES}
    gameos.cpp
    gameos_graphics.cpp
    gameos_res.cpp
    gameos_fileio.cpp
    gameos_input.cpp
    gameos_debugging.cpp
    gameos_sound.cpp
    gos_render.cpp
    gos_font.cpp
    gos_input.cpp
    gos_net.cpp
    gos_net_lan.cpp
    gos_overlay.cpp
    gos_overlay_gl.cpp

    utils/stream.cpp
    utils/camera.cpp
    utils/gl_utils.cpp
    utils/pixel_repack.cpp
    utils/audio_pan.cpp
    utils/jpeg_decode.cpp
    utils/bcdec_impl.cpp
    utils/ktx2.cpp
    utils/ktx2_decode.cpp
    utils/ktx2_basis.cpp
    utils/stb_image_impl.cpp
    utils/pe_strings.cpp
    utils/overlay_layout.cpp
    render_options.cpp
    gos_mods.cpp
    utils/str_bounded.cpp
    utils/stereo.cpp
    utils/vr_eye.cpp
    utils/vr_controls.cpp
    utils/vr_pointer.cpp
    utils/world_pick.cpp
    utils/table_anchor.cpp
    utils/ar_view.cpp
    utils/args_file.cpp
    utils/screen_fit.cpp
    utils/gl_render_constants.cpp
    utils/Image.cpp
    utils/logging.cpp
    utils/shader_builder.cpp
    utils/matrix.cpp
    utils/vec.cpp
    utils/timing.cpp
    utils/string_utils.cpp
    utils/file_utils.cpp
    )
if(MC2_OPENXR)
    list(APPEND SOURCES gos_xr.cpp)
    set_source_files_properties(gos_xr.cpp PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")
endif()
if(MC2_ARCORE)
    list(APPEND SOURCES gos_ar.cpp)
    set_source_files_properties(gos_ar.cpp PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")
endif()

# frame_stats, tga_writer, log_file, the touch screen (gos_touch,
# touch_gestures), the screen keyboard (gos_screen_keyboard), the overlay's test
# screen (gos_overlay_test) and the Android data install (android_data) are only
# used by the main loop. The link line lists gameos before gameos_main, so in
# gameos they would never be pulled in.
set(MAIN_SRC gameosmain.cpp gos_logfile.cpp utils/log_file.cpp utils/frame_stats.cpp utils/tga_writer.cpp
    gos_touch.cpp utils/touch_gestures.cpp utils/touch_bar.cpp android_data.cpp utils/data_manifest.cpp
    gos_screen_keyboard.cpp utils/screen_keyboard.cpp gos_overlay_test.cpp)

include_directories("../include"  ".")
# thirdparty/stb (this directory is added before the top level adds thirdparty)
include_directories(SYSTEM "${CMAKE_SOURCE_DIR}/thirdparty")
include_directories(${THIRDPARTY_INCLUDE_DIRS})
if(MC2_OPENXR)
    include_directories(SYSTEM "${OPENXR_INCLUDE_DIR}")
endif()
if(MC2_ARCORE)
    include_directories(SYSTEM "${ARCORE_INCLUDE_DIR}")
endif()

if(MC2_NET)
    list(APPEND SOURCES gos_net_gns.cpp)
endif()
# The logging facade (utils/mc2log.h): its own library, so gameos, gameos_main and the
# game all reach it whatever the order of the link line.
add_library(mc2_log STATIC utils/mc2log.cpp)
target_link_libraries(mc2_log PUBLIC mc2_gate)
set_source_files_properties(utils/mc2log.cpp PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")

# Dear ImGui (thirdparty/imgui), for the overlay screens. Its GL backend is in
# gos_overlay_gl.cpp.
set(_mc2_imgui_dir "${CMAKE_SOURCE_DIR}/thirdparty/imgui")
add_library(mc2_imgui STATIC ${_mc2_imgui_dir}/imgui.cpp ${_mc2_imgui_dir}/imgui_draw.cpp
    ${_mc2_imgui_dir}/imgui_tables.cpp ${_mc2_imgui_dir}/imgui_widgets.cpp)
# every file that includes imgui.h must see the same set of these
target_compile_definitions(mc2_imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_include_directories(mc2_imgui SYSTEM PUBLIC "${_mc2_imgui_dir}")

# Basis Universal's transcoder and its Zstd decompressor (thirdparty/basisu),
# for utils/ktx2_basis.cpp. Only the targets that file asks for are built in:
# no PVRTC, ATC, FXT1, EAC RG11 or HDR.
set(_mc2_basisu_dir "${CMAKE_SOURCE_DIR}/thirdparty/basisu")
add_library(mc2_basisu STATIC ${_mc2_basisu_dir}/transcoder/basisu_transcoder.cpp ${_mc2_basisu_dir}/zstd/zstddeclib.c)
target_compile_definitions(mc2_basisu PUBLIC BASISD_SUPPORT_KTX2=1 BASISD_SUPPORT_KTX2_ZSTD=1
    BASISD_SUPPORT_PVRTC1=0 BASISD_SUPPORT_PVRTC2=0 BASISD_SUPPORT_ATC=0 BASISD_SUPPORT_FXT1=0
    BASISD_SUPPORT_ETC2_EAC_RG11=0 BASISD_SUPPORT_UASTC_HDR=0)
# Its x64 bit reader loads 16-bit words from odd addresses unless this is 0
# (only a Clang UBSan build turns it off itself); arm64 already reads bytes.
target_compile_definitions(mc2_basisu PRIVATE BASISD_USE_UNALIGNED_WORD_READS=0)
target_include_directories(mc2_basisu SYSTEM PUBLIC "${CMAKE_SOURCE_DIR}/thirdparty")
if(NOT MSVC)
    # third-party code: no warnings of ours. basisu_containers_impl.h uses
    # std::terminate without <exception>, which libc++ (Android) does not bring in.
    target_compile_options(mc2_basisu PRIVATE -w "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include exception>")
endif()

add_library(gameos ${SOURCES})
target_link_libraries(gameos PUBLIC mc2_imgui)
target_link_libraries(gameos PRIVATE mc2_basisu)
target_link_libraries(gameos PUBLIC SDL3::SDL3 SDL3_mixer::SDL3_mixer)
target_link_libraries(gameos PUBLIC mc2_gate mc2_log)	# Gates/: the MC2_* switches
target_link_libraries(gameos PUBLIC mc2_mod_layers)	# utils/CMakeLists.txt
if(MSVC)
    target_link_libraries(gameos PRIVATE ws2_32)	# gos_net_lan.cpp, in a build without MC2_NET too
endif()
if(MC2_NET)
    target_link_libraries(gameos PRIVATE mc2_gns)	# only gos_net_gns.cpp sees its headers
endif()
add_library(gameos_main ${MAIN_SRC})
target_link_libraries(gameos_main PUBLIC SDL3::SDL3 mc2_imgui)
target_link_libraries(gameos_main PUBLIC mc2_gate mc2_log)

# new, GL-free code: strict warnings (see MC2_STRICT_WARNINGS)
set_source_files_properties(utils/pixel_repack.cpp utils/audio_pan.cpp utils/frame_stats.cpp utils/tga_writer.cpp
    utils/jpeg_decode.cpp utils/pe_strings.cpp utils/str_bounded.cpp utils/stereo.cpp utils/vr_eye.cpp utils/vr_controls.cpp utils/vr_pointer.cpp utils/world_pick.cpp utils/table_anchor.cpp utils/ar_view.cpp utils/touch_gestures.cpp utils/touch_bar.cpp utils/args_file.cpp utils/data_manifest.cpp utils/screen_fit.cpp gos_mods.cpp
    utils/log_file.cpp android_data.cpp gos_logfile.cpp gos_net.cpp gos_net_lan.cpp gos_touch.cpp
    gos_screen_keyboard.cpp utils/screen_keyboard.cpp gos_overlay.cpp gos_overlay_test.cpp utils/overlay_layout.cpp
    utils/ktx2.cpp utils/ktx2_decode.cpp utils/ktx2_basis.cpp render_options.cpp
    PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")
if(MC2_NET)
    set_source_files_properties(gos_net_gns.cpp PROPERTIES COMPILE_OPTIONS "${MC2_GNS_CALLER_OPTIONS}")
endif()

# The version the log file names. release.yml passes its tag; otherwise the
# checkout's, as of the last configure.
set(MC2_VERSION "" CACHE STRING "Version named in mc2.log (default: git describe)")
set(_mc2_version "${MC2_VERSION}")
if(NOT _mc2_version)
    execute_process(COMMAND git describe --tags --always --dirty
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        OUTPUT_VARIABLE _mc2_version OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
# a copy made by scripts/native_source.sh has no .git, but this
if(NOT _mc2_version AND EXISTS "${CMAKE_SOURCE_DIR}/.mc2-version")
    file(STRINGS "${CMAKE_SOURCE_DIR}/.mc2-version" _mc2_version LIMIT_COUNT 1)
endif()
if(_mc2_version)
    set_property(SOURCE gos_logfile.cpp APPEND PROPERTY COMPILE_DEFINITIONS "MC2_VERSION=\"${_mc2_version}\"")
endif()

