# tests/unit/source_slice.cmake: writes OUTPUT, the text of SOURCE from the
# marker BEGIN up to (not including) the marker END. Run at build time by
# mc2_source_slice (CMakeLists.txt); a marker that moved fails the build.
#
#   cmake -DSOURCE=<file> -DBEGIN=<text> -DEND=<text> -DOUTPUT=<file> -P source_slice.cmake

file(READ "${SOURCE}" text)
string(FIND "${text}" "${BEGIN}" first)
string(FIND "${text}" "${END}" last)
if(first LESS 0 OR last LESS first)
    message(FATAL_ERROR "source slice: a marker is missing from ${SOURCE}: '${BEGIN}' ... '${END}'")
endif()
math(EXPR length "${last} - ${first}")
string(SUBSTRING "${text}" ${first} ${length} body)
file(WRITE "${OUTPUT}" "${body}")
