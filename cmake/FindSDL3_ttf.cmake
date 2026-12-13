# FindSDL3_ttf: the package's own CMake config files first, then pkg-config
# (sdl3-ttf.pc), for distributions that ship only the latter. Defines
# SDL3_ttf::SDL3_ttf. Used by cmake/mc2_sdl3.cmake, which builds the pinned
# sources when neither finds it.

find_package(SDL3_ttf ${SDL3_ttf_FIND_VERSION} CONFIG QUIET)
if(NOT SDL3_ttf_FOUND)
    find_package(PkgConfig QUIET)
    if(PKG_CONFIG_FOUND)
        if(SDL3_ttf_FIND_VERSION)
            pkg_check_modules(PC_SDL3_ttf QUIET IMPORTED_TARGET "sdl3-ttf>=${SDL3_ttf_FIND_VERSION}")
        else()
            pkg_check_modules(PC_SDL3_ttf QUIET IMPORTED_TARGET sdl3-ttf)
        endif()
        if(PC_SDL3_ttf_FOUND)
            add_library(SDL3_ttf::SDL3_ttf INTERFACE IMPORTED)
            target_link_libraries(SDL3_ttf::SDL3_ttf INTERFACE PkgConfig::PC_SDL3_ttf)
            set(SDL3_ttf_VERSION "${PC_SDL3_ttf_VERSION}")
        endif()
    endif()
    include(FindPackageHandleStandardArgs)
    find_package_handle_standard_args(SDL3_ttf
        REQUIRED_VARS PC_SDL3_ttf_FOUND VERSION_VAR SDL3_ttf_VERSION)
endif()
