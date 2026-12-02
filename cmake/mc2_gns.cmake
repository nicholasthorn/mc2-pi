# The network transport's library: GameNetworkingSockets (GNS), its protobuf and
# its crypto, built from pinned sources as separate projects and linked
# statically (planning/future-features/NETWORKING.md, Decision 4).
#
# Separate projects, not add_subdirectory: the game's global flags (-std=c++0x,
# -fsigned-char, -Werror=array-bounds, sanitizers) are for the game's own code.
# They always build as Release. Sources are downloaded at build time into
# MC2_DOWNLOAD_DIR (below), retried there by mc2_fetch.cmake; -DMC2_NET=OFF builds
# the game without any of this.
#
# Crypto: BoringSSL, which needs no Perl and so builds the same on Linux, Quest and
# from Git Bash (GNS needs a small patch for it: mc2_gns_boringssl_patch.cmake); on
# Windows, GNS's own BCrypt backend, part of the system.
#
# Gives an interface target, mc2_gns, for what uses GNS (GameOS/gameos/gos_net_gns.cpp).

include(ExternalProject)

set(_gns_prefix "${CMAKE_BINARY_DIR}/mc2_gns")
set(_gns_lib "${_gns_prefix}/lib")
set(_gns_include "${_gns_prefix}/include/GameNetworkingSockets")
file(MAKE_DIRECTORY "${_gns_include}")

# Where the source archives go: the build directory's own by default. Point
# MC2_DOWNLOAD_DIR (the option, or the environment variable at first configure)
# at a folder that outlives the build, as CI's cache does, and an archive already
# there with the right hash is not downloaded again.
if(NOT "$ENV{MC2_DOWNLOAD_DIR}" STREQUAL "")
    file(TO_CMAKE_PATH "$ENV{MC2_DOWNLOAD_DIR}" _gns_download_default)
else()
    set(_gns_download_default "${_gns_prefix}/download")
endif()
set(MC2_DOWNLOAD_DIR "${_gns_download_default}" CACHE PATH
    "Folder for the network transport's source archives, kept between builds")
file(MAKE_DIRECTORY "${MC2_DOWNLOAD_DIR}")

# target's archive (name: its file in MC2_DOWNLOAD_DIR): ExternalProject_Add's
# download arguments in _gns_dl, and the archive kept under the target's name for
# mc2_gns_prefetch
function(mc2_gns_archive target url hash name)
    set(_gns_dl URL ${url} URL_HASH SHA256=${hash}
        DOWNLOAD_DIR "${MC2_DOWNLOAD_DIR}" DOWNLOAD_NAME ${name} PARENT_SCOPE)
    set(_gns_fetch_${target} -DURL=${url} -DSHA256=${hash}
        "-DFILE=${MC2_DOWNLOAD_DIR}/${name}" PARENT_SCOPE)
endfunction()

# Fetches target's archive (mc2_gns_archive), with retries, before its download
# step, which then finds it in place (mc2_fetch.cmake)
set(_gns_fetch_script "${CMAKE_CURRENT_LIST_DIR}/mc2_fetch.cmake")
function(mc2_gns_prefetch target)
    if(NOT DEFINED _gns_fetch_${target})
        message(FATAL_ERROR "mc2_gns_prefetch: no mc2_gns_archive for ${target}")
    endif()
    ExternalProject_Add_Step(${target} prefetch
        COMMAND ${CMAKE_COMMAND} ${_gns_fetch_${target}} -P "${_gns_fetch_script}"
        DEPENDERS download
        COMMENT "Fetching the ${target} sources")
endfunction()

set(_gns_args
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_INSTALL_PREFIX=${_gns_prefix}"
    -DCMAKE_INSTALL_LIBDIR=lib
    "-DCMAKE_PREFIX_PATH=${_gns_prefix}"
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
if(NOT MSVC)
    list(APPEND _gns_args
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCMAKE_C_COMPILER_LAUNCHER=${CMAKE_C_COMPILER_LAUNCHER}"
        "-DCMAKE_CXX_COMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}"
        "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}")
endif()
if(ANDROID)
    list(APPEND _gns_args
        "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
        "-DANDROID_ABI=${ANDROID_ABI}" "-DANDROID_PLATFORM=${ANDROID_PLATFORM}"
        "-DCMAKE_FIND_ROOT_PATH=${_gns_prefix}")
endif()

# One configuration, whatever the generator
set(_gns_build ${CMAKE_COMMAND} --build <BINARY_DIR> --config Release)
set(_gns_install ${CMAKE_COMMAND} --install <BINARY_DIR> --config Release)

if(MSVC)
    set(_gns_library "${_gns_lib}/GameNetworkingSockets_s.lib")
    set(_gns_protobuf "${_gns_lib}/libprotobuf.lib")
else()
    set(_gns_library "${_gns_lib}/libGameNetworkingSockets_s.a")
    set(_gns_protobuf "${_gns_lib}/libprotobuf.a")
endif()
set(_gns_libs "${_gns_library}" "${_gns_protobuf}")

# protobuf 21.12: the last before Abseil. Cross-compiling needs a protoc for the
# machine doing the build, which comes prebuilt.
set(_gns_protobuf_args -Dprotobuf_BUILD_TESTS=OFF -Dprotobuf_WITH_ZLIB=OFF
    -Dprotobuf_BUILD_SHARED_LIBS=OFF -Dprotobuf_MSVC_STATIC_RUNTIME=OFF)
if(CMAKE_CROSSCOMPILING)
    list(APPEND _gns_protobuf_args -Dprotobuf_BUILD_PROTOC_BINARIES=OFF)
    if(CMAKE_HOST_WIN32)
        set(_gns_protoc_url https://github.com/protocolbuffers/protobuf/releases/download/v21.12/protoc-21.12-win64.zip)
        set(_gns_protoc_hash 71852a30cf62975358edfcbbff93086e8857a079c8e4d6904881aa968d65c7f9)
        set(_gns_protoc_exe protoc.exe)
    else()
        set(_gns_protoc_url https://github.com/protocolbuffers/protobuf/releases/download/v21.12/protoc-21.12-linux-x86_64.zip)
        set(_gns_protoc_hash 3a4c1e5f2516c639d3079b1586e703fc7bcfa2136d58bda24d1d54f949c315e8)
        set(_gns_protoc_exe protoc)
    endif()
    get_filename_component(_gns_protoc_name ${_gns_protoc_url} NAME)
    mc2_gns_archive(mc2_gns_protoc ${_gns_protoc_url} ${_gns_protoc_hash} ${_gns_protoc_name})
    ExternalProject_Add(mc2_gns_protoc
        ${_gns_dl}
        DOWNLOAD_NO_EXTRACT FALSE
        PREFIX "${_gns_prefix}/protoc"
        CONFIGURE_COMMAND "" BUILD_COMMAND "" INSTALL_COMMAND "")
    mc2_gns_prefetch(mc2_gns_protoc)
    ExternalProject_Get_Property(mc2_gns_protoc SOURCE_DIR)
    set(_gns_protoc "${SOURCE_DIR}/bin/${_gns_protoc_exe}")
    set(_gns_host_protoc -DProtobuf_PROTOC_EXECUTABLE=${_gns_protoc} -DGNS_HOST_PROTOC=${_gns_protoc})
    set(_gns_protoc_dep mc2_gns_protoc)
endif()

mc2_gns_archive(mc2_gns_protobuf https://github.com/protocolbuffers/protobuf/releases/download/v21.12/protobuf-cpp-3.21.12.tar.gz
    4eab9b524aa5913c6fffb20b2a8abf5ef7f95a80bc0701f3a6dbb4c607f73460 protobuf-cpp-3.21.12.tar.gz)
ExternalProject_Add(mc2_gns_protobuf
    ${_gns_dl}
    PREFIX "${_gns_prefix}/protobuf"
    CMAKE_ARGS ${_gns_args} ${_gns_protobuf_args}
    BUILD_COMMAND ${_gns_build}
    INSTALL_COMMAND ${_gns_install}
    BUILD_BYPRODUCTS "${_gns_protobuf}")
mc2_gns_prefetch(mc2_gns_protobuf)

if(MSVC)
    set(_gns_crypto -DUSE_CRYPTO=BCrypt)
    set(_gns_crypto_dep "")
else()
    # only libcrypto, and only by hand: its install rule wants everything built
    set(_gns_crypto_lib "${_gns_lib}/libcrypto.a")
    mc2_gns_archive(mc2_gns_boringssl https://github.com/google/boringssl/archive/refs/tags/0.20260929.0.tar.gz
        04da9ba0664e0a7f028e961c38d604f2cc6dac852a84ca0e51dc1fa051d4c8fe boringssl-0.20260929.0.tar.gz)
    ExternalProject_Add(mc2_gns_boringssl
        ${_gns_dl}
        PREFIX "${_gns_prefix}/boringssl"
        CMAKE_ARGS ${_gns_args} -DBUILD_TESTING=OFF
        BUILD_COMMAND ${_gns_build} --target crypto
        INSTALL_COMMAND ${CMAKE_COMMAND} -E make_directory "${_gns_lib}" "${_gns_prefix}/include"
        COMMAND ${CMAKE_COMMAND} -E copy <BINARY_DIR>/libcrypto.a "${_gns_crypto_lib}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory <SOURCE_DIR>/include/openssl "${_gns_prefix}/include/openssl"
        BUILD_BYPRODUCTS "${_gns_crypto_lib}")
    mc2_gns_prefetch(mc2_gns_boringssl)
    # GNS's checks link through FindOpenSSL, which can pull in a system OpenSSL's
    # pkg-config flags and so fail. BoringSSL has both functions; linking proves it.
    set(_gns_crypto -DUSE_CRYPTO=OpenSSL "-DOPENSSL_ROOT_DIR=${_gns_prefix}"
        -DOPENSSL_NEW_ENOUGH=ON -DOPENSSL_HAS_25519_RAW=ON)
    set(_gns_crypto_dep mc2_gns_boringssl)
    set(_gns_patch ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_LIST_DIR}/mc2_gns_boringssl_patch.cmake")
    list(APPEND _gns_libs "${_gns_crypto_lib}")
endif()

mc2_gns_archive(mc2_gns_library https://github.com/ValveSoftware/GameNetworkingSockets/archive/refs/tags/v1.6.1.tar.gz
    4091ddcb5285134d5d0e97385ae4792b828e5b103c8ae2c79652dc7d177366d9 GameNetworkingSockets-1.6.1.tar.gz)
ExternalProject_Add(mc2_gns_library
    ${_gns_dl}
    PREFIX "${_gns_prefix}/gns"
    DEPENDS mc2_gns_protobuf ${_gns_crypto_dep} ${_gns_protoc_dep}
    PATCH_COMMAND ${_gns_patch}
    CMAKE_ARGS ${_gns_args} ${_gns_crypto} ${_gns_host_protoc}
        -DBUILD_STATIC_LIB=ON -DBUILD_SHARED_LIB=OFF -DENABLE_ICE=ON
        -DProtobuf_USE_STATIC_LIBS=ON
    BUILD_COMMAND ${_gns_build}
    INSTALL_COMMAND ${_gns_install}
    BUILD_BYPRODUCTS "${_gns_library}")
mc2_gns_prefetch(mc2_gns_library)

# For the one file that calls into the library. UBSan's vptr check cannot follow a
# call into code built without it, and reports every one as a bad object.
set(MC2_GNS_CALLER_OPTIONS ${MC2_STRICT_WARNINGS})
if(MC2_SANITIZE MATCHES "undefined")
    list(APPEND MC2_GNS_CALLER_OPTIONS -fno-sanitize=vptr)
endif()

add_library(mc2_gns INTERFACE)
add_dependencies(mc2_gns mc2_gns_library)
target_include_directories(mc2_gns SYSTEM INTERFACE "${_gns_include}")
target_compile_definitions(mc2_gns INTERFACE STEAMNETWORKINGSOCKETS_STATIC_LINK)
target_link_libraries(mc2_gns INTERFACE ${_gns_libs})
if(WIN32)
    target_link_libraries(mc2_gns INTERFACE ws2_32 iphlpapi crypt32 bcrypt winmm)
elseif(ANDROID)
    target_link_libraries(mc2_gns INTERFACE log)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(mc2_gns INTERFACE Threads::Threads)
endif()
