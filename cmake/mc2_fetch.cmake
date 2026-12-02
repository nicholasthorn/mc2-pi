# Fetches one source archive into ExternalProject's download folder before its
# download step runs (mc2_gns.cmake), retrying with a growing wait. ExternalProject
# retries only connection errors, so an HTTP error from GitHub (CI has seen 618)
# failed the build at once. An archive already there with the right hash is kept
# (CI's cache of MC2_DOWNLOAD_DIR), and ExternalProject then skips its download.
#
#   cmake -DURL=<url> -DSHA256=<hash> -DFILE=<path> -P mc2_fetch.cmake
#
# A wrong URL (an HTTP 4xx other than 408 or 429) or a wrong hash is not retried.
# When the fetch fails it only warns: ExternalProject's own download then tries
# once more and gives its usual error.

foreach(_var URL SHA256 FILE)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "mc2_fetch: ${_var} is not set")
    endif()
endforeach()
string(TOLOWER "${SHA256}" _want)

# true when FILE is there with the right hash
function(_mc2_fetch_have out)
    set(_ok FALSE)
    if(EXISTS "${FILE}")
        file(SHA256 "${FILE}" _have)
        if(_have STREQUAL _want)
            set(_ok TRUE)
        endif()
    endif()
    set(${out} ${_ok} PARENT_SCOPE)
endfunction()

_mc2_fetch_have(_ok)
if(_ok)
    return()
endif()
file(REMOVE "${FILE}")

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
    # 300 s a try: ample for the largest archive (BoringSSL, tens of MB)
    file(DOWNLOAD "${URL}" "${_part}" STATUS _status LOG _log TLS_VERIFY ON
        INACTIVITY_TIMEOUT 60 TIMEOUT 300)
    list(GET _status 0 _code)
    if(_code EQUAL 0)
        file(SHA256 "${_part}" _have)
        if(_have STREQUAL _want)
            # another build sharing the folder may have put it there meanwhile;
            # on Windows a rename onto a file it is reading fails
            _mc2_fetch_have(_ok)
            if(_ok)
                file(REMOVE "${_part}")
                return()
            endif()
            if(CMAKE_VERSION VERSION_LESS 3.21)
                file(RENAME "${_part}" "${FILE}")
                return()
            endif()
            file(RENAME "${_part}" "${FILE}" RESULT _renamed)
            _mc2_fetch_have(_ok)
            if(_ok)
                file(REMOVE "${_part}")
                return()
            endif()
            set(_error "rename: ${_renamed}")
        else()
            # the server sent the wrong file: another try gets the same one
            file(REMOVE "${_part}")
            message(WARNING "mc2_fetch: ${URL}: SHA256 ${_have}, not ${_want}")
            return()
        endif()
    else()
        list(GET _status 1 _error)
        # the last response's status (after redirects); a 4xx will not change
        string(REGEX MATCHALL "HTTP/[0-9.]+ [0-9][0-9][0-9]" _replies "${_log}")
        if(_replies)
            list(GET _replies -1 _reply)
            string(REGEX REPLACE ".* " "" _http "${_reply}")
            if(_http MATCHES "^4" AND NOT _http MATCHES "^(408|429)$")
                file(REMOVE "${_part}")
                message(WARNING "mc2_fetch: ${URL}: HTTP ${_http}, not retried")
                return()
            endif()
        endif()
    endif()
    file(REMOVE "${_part}")
endforeach()
message(WARNING "mc2_fetch: could not fetch ${URL} (${_error})")
