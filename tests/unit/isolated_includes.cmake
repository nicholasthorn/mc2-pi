# CTest: which includes a library that must not reach the game may have
# (cmake/mc2_isolated_library.cmake). A compiler may well find the refused ones.
#
#   cmake -DMC2_SRC=<checkout> -DWORK=<scratch folder> -P isolated_includes.cmake

cmake_minimum_required(VERSION 3.16)
include("${MC2_SRC}/cmake/mc2_isolated_library.cmake")

function(expect allowed include)
    set(file "${WORK}/own.h")
    file(WRITE "${file}" "#include <vector>\n${include}\n")
    mc2_foreign_include(foreign "${file}")
    if(allowed AND foreign)
        message(SEND_ERROR "refused, but may be included: ${include}")
    elseif(NOT allowed AND NOT foreign)
        message(SEND_ERROR "not refused: ${include}")
    endif()
endfunction()

expect(TRUE "#include <string_view>")
expect(TRUE "#include \"own.h\"")
expect(FALSE "#include \"file.h\"")
expect(FALSE "  #  include \"graphics.h\"   // beside it in utils/")
expect(FALSE "#include \"../gos_mods.h\"")
expect(FALSE "#include <SDL3/SDL.h>")
expect(FALSE "#include <GL/glew.h>")
expect(FALSE "#include <openxr/openxr.h>")
expect(FALSE "#include <windows.h>")
expect(FALSE "#include GAME_HEADER")
