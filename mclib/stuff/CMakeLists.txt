cmake_minimum_required (VERSION 3.10)
project(stuff)

set(SOURCES ${SOURCES}
    style.cpp
    trace.cpp
    affinematrix.cpp
    angle.cpp
    color.cpp
    extentbox.cpp
    line.cpp
    linearmatrix.cpp
    matrix.cpp
    normal.cpp
    obb.cpp
    plane.cpp
    point3d.cpp
    polar.cpp
    random.cpp
    ray.cpp
    rotation.cpp
    scalar.cpp
    sphere.cpp
    unitvector.cpp
    vector3d.cpp
    vector4d.cpp
    matrixstack.cpp
    memoryblock.cpp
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

