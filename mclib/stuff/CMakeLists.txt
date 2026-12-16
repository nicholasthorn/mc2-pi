cmake_minimum_required (VERSION 3.10)
project(stuff)

set(SOURCES ${SOURCES}
    style.cpp
    trace.cpp
    color.cpp
    random.cpp
    scalar.cpp
    vector4d.cpp
    mstring.cpp
    chain.cpp
    hash.cpp
    iterator.cpp
    link.cpp
    node.cpp
    plug.cpp
    registeredclass.cpp
    safechain.cpp
    safesocket.cpp
    slot.cpp
    socket.cpp
    sortedchain.cpp
    sortedsocket.cpp
    table.cpp
    tree.cpp
    database.cpp
    filestream.cpp
    filestreammanager.cpp
    memorystream.cpp
    namelist.cpp
    notationfile.cpp
    note.cpp
    page.cpp
    stuff.cpp
    stuffheaders.cpp
    )

include_directories(${COMMON_INCLUDE_DIRS})

add_library(stuff ${SOURCES})

# cat MCLib.vcproj | grep ".cpp" | perl -pe 's/.+\"(\w+\.cpp)\".+/\1/g' >> CMakeLists.txt

