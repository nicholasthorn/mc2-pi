# mc2_isolated_library(<name> <file>...): a static library that needs nothing but
# the C++ standard library and its own files, so that it builds, links and tests
# without the game, SDL, GL or a headset SDK (ARCHITECTURE.md, "Make decisions
# easy to test").
#
# Building it alone does not prove that: a header beside a source file is found
# without an include path, and SDL's or GL's may be installed in the system's. So
# every #include in <file>... is read before they are compiled, and any that is
# not a standard header (<string>: no folder, no extension) or one of these files
# stops the build. As in tests/unit/source_slice.cmake, a build step runs this
# file for that, so an edit costs no configure run.

cmake_policy(SET CMP0057 NEW)   # if(IN_LIST), which CMake 3 leaves off in a -P script

# Sets <out> to the first #include in <file>... that is not allowed, or to "".
function(mc2_foreign_include out)
    set(${out} "" PARENT_SCOPE)
    set(own "")
    foreach(file ${ARGN})
        get_filename_component(file_name "${file}" NAME)
        list(APPEND own "${file_name}")
    endforeach()
    foreach(file ${ARGN})
        file(STRINGS "${file}" lines REGEX "^[ \t]*#[ \t]*include")
        foreach(line IN LISTS lines)
            if(line MATCHES "^[ \t]*#[ \t]*include[ \t]*<[a-z0-9_]+>")
                continue()
            endif()
            if(line MATCHES "^[ \t]*#[ \t]*include[ \t]*\"([^\"]+)\"" AND CMAKE_MATCH_1 IN_LIST own)
                continue()
            endif()
            string(STRIP "${line}" line)
            set(${out} "${file}: ${line}" PARENT_SCOPE)
            return()
        endforeach()
    endforeach()
endfunction()

function(mc2_isolated_library name)
    set(files "")
    foreach(file ${ARGN})
        get_filename_component(file "${file}" ABSOLUTE)
        list(APPEND files "${file}")
    endforeach()
    list(JOIN files "," joined)
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${name}_includes.stamp")
    add_custom_command(OUTPUT "${stamp}"
        COMMAND ${CMAKE_COMMAND} "-DNAME=${name}" "-DFILES=${joined}" "-DSTAMP=${stamp}"
                -P "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
        DEPENDS ${files} "${CMAKE_CURRENT_FUNCTION_LIST_FILE}"
        VERBATIM)
    add_library(${name} STATIC ${files} "${stamp}")
    # none of the include paths of the directory it is listed in
    set_target_properties(${name} PROPERTIES INCLUDE_DIRECTORIES "")
    target_compile_features(${name} PUBLIC cxx_std_20)
    # new code: strict warnings (see MC2_STRICT_WARNINGS in the top-level CMakeLists.txt)
    if(MC2_STRICT_WARNINGS)
        target_compile_options(${name} PRIVATE ${MC2_STRICT_WARNINGS})
    endif()
endfunction()

# the build step
if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    string(REPLACE "," ";" FILES "${FILES}")
    mc2_foreign_include(foreign ${FILES})
    if(foreign)
        message(FATAL_ERROR "${NAME} may include only standard headers and its own files, but ${foreign}")
    endif()
    file(TOUCH "${STAMP}")
endif()
