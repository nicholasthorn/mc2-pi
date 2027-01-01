cmake_minimum_required (VERSION 3.10)
project(mclib)

set(SOURCES ${SOURCES}
    alphapalette.cpp
    cident.cpp
    cmponent.cpp
    color.cpp
    debugging.cpp
    err.cpp
    floathelp.cpp
    lzcomp.cpp
    lzdecomp.cpp
    mathfunc.cpp
    mouse.cpp
    msl.cpp
    paths.cpp
    cooked_texture.cpp
    derived_file.cpp
    film_source.cpp
    terrain_cache.cpp
    texture_packer.cpp
    gltf_mesh.cpp
    ground_bake.cpp
    sky_dome.cpp
    valley_fog.cpp
    impact_decals.cpp
    footstep_sound.cpp
    footsteps.cpp
    valleyfog.cpp
    groundcover.cpp
    json_value.cpp
    model_override_shape.cpp
    model_overrides.cpp
    scriptlog.cpp
    pqueue.cpp
    routines.cpp
    scale.cpp
    sortlist.cpp
    tgainfo.cpp
    tgl.cpp
    tgl_parse.cpp
    timing.cpp
    txmmgr.cpp
    userinput.cpp
    vport.cpp
    weaponfx.cpp
    csvfile.cpp
    fastfile.cpp
    ffile.cpp
    file.cpp
    gamelog.cpp
    inifile.cpp
    packet.cpp
    celement.cpp
    celine.cpp
    cellip.cpp
    cepane.cpp
    cevfx.cpp
    vfx_ellipse.cpp
    vfx_map_polygon.cpp
    vfx_transform.cpp
    vfx_translatedraw.cpp
    vfxtile.cpp
    abldbug.cpp
    abldecl.cpp
    ablenv.cpp
    ablerr.cpp
    ablexec.cpp
    ablexpr.cpp
    ablrtn.cpp
    ablscan.cpp
    ablstd.cpp
    ablstmt.cpp
    ablsymt.cpp
    ablxexpr.cpp
    ablxstd.cpp
    ablxstmt.cpp
    camera.cpp
    clouds.cpp
    crater.cpp
    mapdata.cpp
    quad.cpp
    terrain.cpp
    terrtxm.cpp
    terrtxm2.cpp
    txmconv.cpp
    appear.cpp
    apprtype.cpp
    bdactor.cpp
    genactor.cpp
    gvactor.cpp
    mech3d.cpp
    soundsys.cpp
    waveparse.cpp
    mc2xart.cpp
    move.cpp
    echarstring.cpp
    estring.cpp
    ewcharstring.cpp
    tacmap.cpp
    utilities.cpp
    )

include_directories(${COMMON_INCLUDE_DIRS} "./mclib" "../Editor" "../DirectX8/include" "./")
include_directories(${THIRDPARTY_INCLUDE_DIRS})

add_definitions(-DBGR)
add_library(mclib ${SOURCES})
target_link_libraries(mclib PUBLIC mc2_gate)	# Gates/: the MC2_* switches

# new code: strict warnings (see MC2_STRICT_WARNINGS); file.h brings in dstd.h's
# MSVC "#pragma warning" lines, as for the code/ files in the top-level list
if(MC2_STRICT_WARNINGS)
    set_source_files_properties(cooked_texture.cpp derived_file.cpp film_source.cpp mc2xart.cpp terrain_cache.cpp PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS};-Wno-unknown-pragmas")
    # model_override_shape.cpp and groundcover.cpp keep the global flags: they
    # use the engine's shapes and map, and the strict set fails on tgl.h, msl.h
    # and camera.h (groundcover.cpp's logic is ground_scatter.h, tested strict)
    set_source_files_properties(footstep_sound.cpp gltf_mesh.cpp ground_bake.cpp sky_dome.cpp valley_fog.cpp impact_decals.cpp json_value.cpp model_overrides.cpp scriptlog.cpp texture_packer.cpp PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")
    # tgl_parse.cpp keeps the global flags too (tgl.h, msl.h; what it reads
    # with is ase_reader.h, tested strict), and valleyfog.cpp: it reads the terrain and the
    # camera, and their headers (tgl.h, stuff/) fail the strict set; its math
    # is valley_fog.cpp, which has it. So does footsteps.cpp, for the same
    # reason; what it decides is footstep_sound.cpp, which has it
endif()

# cat MCLib.vcproj | grep ".cpp" | perl -pe 's/.+\"(\w+\.cpp)\".+/\1/g' >> CMakeLists.txt

