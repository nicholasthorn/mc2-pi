# FindSDL3_mixer: the package's own CMake config files first, then pkg-config
# (sdl3-mixer.pc), for distributions that ship only the latter. Defines
# SDL3_mixer::SDL3_mixer. Used by cmake/mc2_sdl3.cmake, which builds the pinned
# sources when neither finds it.

find_package(SDL3_mixer ${SDL3_mixer_FIND_VERSION} CONFIG QUIET)
if(NOT SDL3_mixer_FOUND)
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        if(SDL3_mixer_FIND_VERSION)
            pkg_check_modules(PC_SDL3_mixer QUIET IMPORTED_TARGET "sdl3-mixer>=${SDL3_mixer_FIND_VERSION}")
        else()
            pkg_check_modules(PC_SDL3_mixer QUIET IMPORTED_TARGET sdl3-mixer)
        endif()
        if(PC_SDL3_mixer_FOUND)
            add_library(SDL3_mixer::SDL3_mixer INTERFACE IMPORTED)
            target_link_libraries(SDL3_mixer::SDL3_mixer INTERFACE PkgConfig::PC_SDL3_mixer)
            set(SDL3_mixer_VERSION "${PC_SDL3_mixer_VERSION}")
        endif()
    endif()
    include(FindPackageHandleStandardArgs)
    find_package_handle_standard_args(SDL3_mixer
        REQUIRED_VARS PC_SDL3_mixer_FOUND VERSION_VAR SDL3_mixer_VERSION)
endif()
