cmake_minimum_required (VERSION 3.10)
project(windows)

set(SOURCES ${SOURCES}
    platform_winbase.cpp
    platform_winnls.cpp
    platform_winuser.cpp
    platform_stdlib.cpp
    platform_tchar.cpp
    platform_mbstring.cpp
    platform_crashdump.cpp
    platform_eh.cpp
    platform_filestamp.cpp
    platform_io.cpp
    platform_mmsystem.cpp
    platform_str.cpp
)

include_directories("../include" )

add_library(windows ${SOURCES})

# new code: strict warnings (MC2_STRICT_WARNINGS)
set_source_files_properties(platform_crashdump.cpp platform_filestamp.cpp PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")

