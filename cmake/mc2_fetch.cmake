# Fetches one source archive into ExternalProject's download folder before its
# download step runs (mc2_gns.cmake), retrying with a growing wait. ExternalProject
# retries only connection errors, so an HTTP error from GitHub (CI has seen 618)
# failed the build at once. An archive already there with the right hash is kept
# (CI's cache of MC2_DOWNLOAD_DIR), and ExternalProject then skips its download.
#
#   cmake -DURL=<url> -DSHA256=<hash> -DFILE=<path> -P mc2_fetch.cmake
#
# When every try fails it only warns: ExternalProject's own download then tries
# once more and gives its usual error.

foreach(_var URL SHA256 FILE)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "mc2_fetch: ${_var} is not set")
    endif()
endforeach()
string(TOLOWER "${SHA256}" _want)

if(EXISTS "${FILE}")
    file(SHA256 "${FILE}" _have)
    if(_have STREQUAL _want)
        return()
    endif()
    file(REMOVE "${FILE}")
endif()

# a name of its own, so two builds sharing the folder do not write one file
string(RANDOM LENGTH 8 _tag)
set(_part "${FILE}.${_tag}.part")
set(_wait 2)
foreach(_try RANGE 1 6)
    if(_try GREATER 1)
        message(STATUS "mc2_fetch: ${URL}: try ${_try} in ${_wait} s (${_error})")
        execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep ${_wait})
        math(EXPR _wait "${_wait} * 2")
    endif()
    file(DOWNLOAD "${URL}" "${_part}" STATUS _status TLS_VERIFY ON
        INACTIVITY_TIMEOUT 60 TIMEOUT 900)
    list(GET _status 0 _code)
    if(_code EQUAL 0)
        file(SHA256 "${_part}" _have)
        if(_have STREQUAL _want)
            file(RENAME "${_part}" "${FILE}")
            return()
        endif()
        set(_error "SHA256 ${_have}, not ${_want}")
    else()
        list(GET _status 1 _error)
    endif()
    file(REMOVE "${_part}")
endforeach()
message(WARNING "mc2_fetch: could not fetch ${URL} (${_error})")
