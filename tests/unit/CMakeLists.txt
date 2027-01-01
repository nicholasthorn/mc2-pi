# tests/unit: doctest unit tests for GL-free engine code, run through CTest.
#
# Built as part of the main build (MC2_BUILD_TESTS, default ON) so the tests
# see exactly the production compile environment: LINUX_BUILD,
# USE_ASSEMBLER_CODE=0, -fsigned-char, PLATFORM_WINDOWS on MSVC, MC2_GLES.
#
#   cmake --build build && ctest --test-dir build --output-on-failure
#
# Harness ported from mc2-opengl-remastered tests/unit. heap_shim.cpp stands
# in for the GameOS globals, so real engine TUs link without the game, SDL
# or GL.

set(MC2_SRC "${CMAKE_SOURCE_DIR}")

# Every test_*.cpp here is compiled in, so a new test needs no line in this
# file: a shared list was edited by most PRs, which then conflicted with each
# other. The directory is checked again on every build (CONFIGURE_DEPENDS).
file(GLOB _mc2_test_files CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
     "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp")
# ... but for the tests of the libraries that cannot reach the game
# (GameOS/gameos/utils/CMakeLists.txt), which run without it, as <library>_tests
set(_mc2_isolated mc2_mod_layers mc2_view_input)
set(_mc2_mod_layers_tests test_mod_layers.cpp test_mod_picker.cpp)
set(_mc2_view_input_tests test_ar_view.cpp test_input_latch.cpp test_pointer_latch.cpp test_screen_fit.cpp
    test_screen_keyboard.cpp test_stereo.cpp test_table_anchor.cpp test_touch_bar.cpp
    test_touch_gestures.cpp test_vr_controls.cpp test_vr_eye.cpp test_vr_hud.cpp test_vr_pointer.cpp test_world_pick.cpp)
foreach(_lib ${_mc2_isolated})
    list(REMOVE_ITEM _mc2_test_files ${_${_lib}_tests})
endforeach()

# New engine and game code the tests link, held to the strict warnings below.
# In alphabetical order: add a file in its place, not at the end, so that two
# branches adding one seldom touch the same line.
set(_mc2_new_code
    ${MC2_SRC}/code/battle_value.cpp
    ${MC2_SRC}/code/battle_value_tiers.cpp
    ${MC2_SRC}/code/benchscenario.cpp
    ${MC2_SRC}/code/briefingpanes.cpp
    ${MC2_SRC}/code/missile_salvo.cpp
    ${MC2_SRC}/code/campaignglobals.cpp
    ${MC2_SRC}/code/campaignstart.cpp
    ${MC2_SRC}/code/forcegroupcycle.cpp
    ${MC2_SRC}/code/formation.cpp
    ${MC2_SRC}/code/gamesystem.cpp
    ${MC2_SRC}/code/iconsheet.cpp
    ${MC2_SRC}/code/logistics_files.cpp
    ${MC2_SRC}/code/mc2xsupport.cpp
    ${MC2_SRC}/code/mechtypefit.cpp
    ${MC2_SRC}/code/missaim.cpp
    ${MC2_SRC}/code/mission_script_files.cpp
    ${MC2_SRC}/code/msglines.cpp
    ${MC2_SRC}/code/netfiles.cpp
    ${MC2_SRC}/code/netforce.cpp
    ${MC2_SRC}/code/netlan.cpp
    ${MC2_SRC}/code/netlobby.cpp
    ${MC2_SRC}/code/netrules.cpp
    ${MC2_SRC}/code/netsession.cpp
    ${MC2_SRC}/code/netwire.cpp
    ${MC2_SRC}/code/pilotname.cpp
    ${MC2_SRC}/code/campaignsavecheck.cpp
    ${MC2_SRC}/code/savecheck.cpp
    ${MC2_SRC}/code/scriptstate.cpp
    ${MC2_SRC}/code/typename.cpp
    ${MC2_SRC}/code/uismokewalk.cpp
    ${MC2_SRC}/GameOS/gameos/gos_mods.cpp
    ${MC2_SRC}/GameOS/gameos/gos_net.cpp
    ${MC2_SRC}/GameOS/gameos/gos_net_lan.cpp
    ${MC2_SRC}/GameOS/gameos/render_options.cpp
    ${MC2_SRC}/GameOS/gameos/utils/args_file.cpp
    ${MC2_SRC}/GameOS/gameos/utils/audio_pan.cpp
    ${MC2_SRC}/GameOS/gameos/utils/data_manifest.cpp
    ${MC2_SRC}/GameOS/gameos/utils/frame_stats.cpp
    ${MC2_SRC}/GameOS/gameos/utils/jpeg_decode.cpp
    ${MC2_SRC}/GameOS/gameos/utils/ktx2.cpp
    ${MC2_SRC}/GameOS/gameos/utils/ktx2_basis.cpp
    ${MC2_SRC}/GameOS/gameos/utils/ktx2_decode.cpp
    ${MC2_SRC}/GameOS/gameos/utils/log_file.cpp
    ${MC2_SRC}/GameOS/gameos/utils/overlay_layout.cpp
    ${MC2_SRC}/GameOS/gameos/utils/pe_strings.cpp
    ${MC2_SRC}/GameOS/gameos/utils/pixel_repack.cpp
    ${MC2_SRC}/GameOS/gameos/utils/str_bounded.cpp
    ${MC2_SRC}/GameOS/gameos/utils/tga_writer.cpp
    ${MC2_SRC}/mclib/footstep_sound.cpp
    ${MC2_SRC}/mclib/gltf_mesh.cpp
    ${MC2_SRC}/mclib/ground_bake.cpp
    ${MC2_SRC}/mclib/sky_dome.cpp
    ${MC2_SRC}/mclib/valley_fog.cpp
    ${MC2_SRC}/mclib/impact_decals.cpp
    ${MC2_SRC}/mclib/json_value.cpp
    ${MC2_SRC}/mclib/model_overrides.cpp
    ${MC2_SRC}/mclib/scriptlog.cpp
    ${MC2_SRC}/mclib/texture_packer.cpp
)

add_executable(mc2_tests
    ${_mc2_test_files}       # test_main.cpp owns DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
    ${_mc2_new_code}
    heap_shim.cpp
    ase_shim.cpp             # the rest of tgl.cpp and msl.cpp, for mclib/tgl_parse.cpp

    # Fuzz targets (fuzz/fuzz_targets.h), replayed by test_fuzz_replay.cpp
    # and built as libFuzzer executables with MC2_FUZZ.
    fuzz/fuzz_support.cpp
    fuzz/fuzz_ase.cpp
    fuzz/fuzz_fit.cpp
    fuzz/fuzz_csv.cpp
    fuzz/fuzz_ktx2.cpp
    fuzz/fuzz_gltf.cpp
    fuzz/fuzz_tga.cpp
    fuzz/fuzz_abl.cpp

    # Real engine TUs: the file / ini / packet / FST / CSV stack. This is the
    # whole link frontier; nothing else from mclib or GameOS is needed.
    ${MC2_SRC}/mclib/file.cpp
    ${MC2_SRC}/mclib/inifile.cpp
    ${MC2_SRC}/mclib/packet.cpp
    ${MC2_SRC}/mclib/ffile.cpp
    ${MC2_SRC}/mclib/fastfile.cpp
    ${MC2_SRC}/mclib/lzdecomp.cpp
    ${MC2_SRC}/mclib/lzcomp.cpp
    ${MC2_SRC}/mclib/err.cpp
    ${MC2_SRC}/mclib/csvfile.cpp
    ${MC2_SRC}/mclib/cident.cpp
    ${MC2_SRC}/mclib/paths.cpp
    ${MC2_SRC}/mclib/estring.cpp
    ${MC2_SRC}/mclib/routines.cpp      # RollDice / RandomNumber (gos_rand from test_routines.cpp)
    ${MC2_SRC}/mclib/waveparse.cpp     # wave_ParseWaveMemory (sound bite chunk walk)
    ${MC2_SRC}/mclib/pqueue.cpp        # PriorityQueue (A* open list)
    ${MC2_SRC}/mclib/tgainfo.cpp       # terrain tile and mask TGA readers
    # Stuff's streams and strings, and gosFX's curves
    ${MC2_SRC}/mclib/stuff/memorystream.cpp
    ${MC2_SRC}/mclib/stuff/registeredclass.cpp
    ${MC2_SRC}/mclib/stuff/mstring.cpp
    ${MC2_SRC}/mclib/stuff/scalar.cpp
    ${MC2_SRC}/mclib/stuff/style.cpp
    ${MC2_SRC}/mclib/gosfx/fcurve.cpp
    # the ABL compiler and VM, for fuzz/fuzz_abl.cpp
    ${MC2_SRC}/mclib/abldbug.cpp
    ${MC2_SRC}/mclib/abldecl.cpp
    ${MC2_SRC}/mclib/ablenv.cpp
    ${MC2_SRC}/mclib/ablerr.cpp
    ${MC2_SRC}/mclib/ablexec.cpp
    ${MC2_SRC}/mclib/ablexpr.cpp
    ${MC2_SRC}/mclib/ablrtn.cpp
    ${MC2_SRC}/mclib/ablscan.cpp
    ${MC2_SRC}/mclib/ablstd.cpp
    ${MC2_SRC}/mclib/ablstmt.cpp
    ${MC2_SRC}/mclib/ablsymt.cpp
    ${MC2_SRC}/mclib/ablxexpr.cpp
    ${MC2_SRC}/mclib/ablxstd.cpp
    ${MC2_SRC}/mclib/ablxstmt.cpp

    # GameOS and game files that keep the global flags
    ${MC2_SRC}/GameOS/gameos/gameos_fileio.cpp    # gosFileStream
    ${MC2_SRC}/GameOS/gameos/utils/bcdec_impl.cpp
    ${MC2_SRC}/GameOS/gameos/utils/stb_image_impl.cpp
    ${MC2_SRC}/GameOS/gameos/utils/Image.cpp
    ${MC2_SRC}/GameOS/gameos/utils/vec.cpp
    ${MC2_SRC}/mclib/cooked_texture.cpp
    ${MC2_SRC}/mclib/derived_file.cpp
    ${MC2_SRC}/mclib/film_source.cpp
    ${MC2_SRC}/mclib/terrain_cache.cpp
    ${MC2_SRC}/mclib/tgl_parse.cpp
    ${MC2_SRC}/mclib/mc2xart.cpp
    ${MC2_SRC}/code/logisticsmissioninfo.cpp
)

# Engine headers are legacy code: include them as SYSTEM headers (replacing the
# plain -I paths inherited from the top-level include_directories) so the
# strict warnings below report the test code, not the 2001 headers it uses.
get_target_property(_mc2_engine_includes mc2_tests INCLUDE_DIRECTORIES)
function(mc2_test_includes target)
    set_target_properties(${target} PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(${target} SYSTEM PRIVATE
        ${_mc2_engine_includes}
        ${MC2_SRC}/mclib
        ${MC2_SRC}/GameOS/include
        ${MC2_SRC}/GameOS/gameos
        ${MC2_SRC}/thirdparty
        ${MC2_SRC}/code
    )
endfunction()
mc2_test_includes(mc2_tests)

# New code in this target is held to -Wall -Wextra -Werror (GCC/Clang); the
# legacy engine .cpp files above keep the global flags.
set_source_files_properties(
    ${_mc2_test_files}
    ${_mc2_new_code}
    heap_shim.cpp
    fuzz/fuzz_support.cpp fuzz/fuzz_ase.cpp fuzz/fuzz_fit.cpp fuzz/fuzz_csv.cpp fuzz/fuzz_ktx2.cpp fuzz/fuzz_gltf.cpp fuzz/fuzz_tga.cpp
    fuzz/fuzz_abl.cpp
    fuzz/libfuzzer_main.cpp fuzz/fuzz_gos_stubs.cpp
    PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS}")
# Source slices (as in the Vulkan remaster's tests): a test compiles one
# production function, cut from its file between two markers, against stubs of
# what it calls, so legacy game code is tested without linking the game. The
# slice is cut at build time (source_slice.cmake), when its file changes, so an
# edit to the file costs no configure run; a marker that moved fails the build.
function(mc2_source_slice name source begin end)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/slices/${name}.inc")
    add_custom_command(OUTPUT "${out}"
        COMMAND ${CMAKE_COMMAND} "-DSOURCE=${MC2_SRC}/${source}" "-DBEGIN=${begin}" "-DEND=${end}"
                "-DOUTPUT=${out}" -P "${CMAKE_CURRENT_SOURCE_DIR}/source_slice.cmake"
        DEPENDS "${MC2_SRC}/${source}" "${CMAKE_CURRENT_SOURCE_DIR}/source_slice.cmake"
        COMMENT "Cutting ${name} from ${source}"
        VERBATIM)
    target_sources(mc2_tests PRIVATE "${out}")
endfunction()
mc2_source_slice(create_explosion code/objmgr.cpp
    "CarnagePtr GameObjectManager::createExplosion (" "LightPtr GameObjectManager::createLight (")
mc2_source_slice(letterbox_fade mclib/camera.cpp
    "void Camera::updateLetterboxAndFade (void)" "long Camera::update (void)")
mc2_source_slice(radio_playback code/gamesound.cpp
    "void GameSoundSystem::update (void)" "// End of radio playback")
mc2_source_slice(radio_remove_queued code/gamesound.cpp
    "void GameSoundSystem::removeQueuedMessage (long msgNumber)" "bool GameSoundSystem::checkMessage (")
mc2_source_slice(radio_queue code/gamesound.cpp
    "long GameSoundSystem::queueRadioMessage (RadioData" "void GameSoundSystem::update (void)")
mc2_source_slice(sample_fade mclib/soundsys.cpp
    "// Check all samples to see if one should end." "if (!gamePaused)")
mc2_source_slice(set_hot_key code/missiongui.cpp
    "int MissionInterfaceManager::setHotKey( int whichCommand" "int MissionInterfaceManager::getHotKey( int whichCommand")
mc2_source_slice(audio_sliders GameOS/gameos/gameos_sound.cpp
    "static void setChannelFrequency(" "// Play, Loop, Stop, Pause, or Continue a particular channel")
mc2_source_slice(order_move_to_object code/ablmc2_orders.cpp
    "void execOrderMoveToObject (void) {" "void execOrderMoveToContact (void) {")
mc2_source_slice(path_exists mclib/move.cpp
    "void GlobalMap::clearPathExistsTable (void)" "long GlobalMap::exitDirection (long doorIndex")
mc2_source_slice(area_team mclib/move.cpp
    "void GlobalMap::setAreaTeamID (long area" "void GlobalMap::setAreaOwnerWID (long area")
mc2_source_slice(objective_destroy_unit code/objective.cpp
    "objective_status_type CDestroySpecificEnemyUnit::Status() {"
    "EString CSpecificStructureObjectiveCondition::InstanceDescription() {")
mc2_source_slice(objective_destroy_number code/objective.cpp
    "objective_status_type CDestroyNumberOfEnemyUnits::Status() {"
    "EString CSpecificUnitObjectiveCondition::InstanceDescription() {")
mc2_source_slice(objective_status code/objective.cpp
    "objective_status_type CObjective::Status() {" "objective_status_type CObjective::Status(CObjectives &objectives) {")
mc2_source_slice(objective_changed code/objective.cpp
    "bool CObjective::StatusChangedSuccess (void)" "EString CObjective::LocalizedTitle() const {")
mc2_source_slice(objective_capture_failure code/objective.cpp
    "static bool CapturedFromStart (" "objective_status_type CDeadOrFledAllEnemyUnits::Status() {")
mc2_source_slice(objective_capture_status code/objective.cpp
    "objective_status_type CCaptureOrDestroySpecificEnemyUnit::Status()"
    "bool CCaptureOrDestroySpecificStructure::Read( FitIniFile* missionFile )")
mc2_source_slice(objective_fled_status code/objective.cpp
    "objective_status_type CDeadOrFledSpecificEnemyUnit::Status()"
    "bool CCaptureUnit::Read( FitIniFile* missionFile )")
mc2_source_slice(objective_guard_status code/objective.cpp
    "objective_status_type CGuardSpecificUnit::Status()"
    "objective_status_type CGuardSpecificStructure::Status()")
mc2_source_slice(best_target code/ablmc2_camera.cpp
    "GameObjectPtr calcBestTarget (MoverPtr attacker" "void execSetMovieMode (void)")
mc2_source_slice(leg_status code/mech.cpp
    "long BattleMech::calcLegStatus (void)" "long BattleMech::calcTorsoStatus (void)")
mc2_source_slice(gate_collision code/gate.cpp
    "bool GateType::handleCollision (GameObjectPtr collidee" "bool GateType::handleDestruction (GameObjectPtr collidee")
mc2_source_slice(lost_refit_buddy code/warrior.cpp
    "void MechWarrior::releaseLostRefitBuddy (void)" "long MechWarrior::mainDecisionTree (void)")
mc2_source_slice(no_move_path code/warrior.cpp
    "long MechWarrior::handleNoMovePath (void)" "long MechWarrior::handleGateClosing (void)")
mc2_source_slice(trigger_class code/trigger.h "#define	MAX_TRIGGER_AREAS" "// End of TriggerAreaManager")
mc2_source_slice(trigger_areas code/trigger.cpp
    "void TriggerAreaManager::destroy (void)" "void DEBUGWINS_print (char* s")
mc2_source_slice(shot_info code/gameobj.h "typedef struct _WeaponShotInfo" "typedef struct _SalvageItem")
# a part of BattleMech::loadGameSystem (markers without ";", a CMake list separator)
mc2_source_slice(mech_class_weights code/mech.cpp
    "result = mechFile->seekBlock(\"Mech:Class\")" "result = mechFile->seekBlock(\"Mech:Movement\")")
mc2_source_slice(vehicle_collision code/gvehicl.cpp
    "bool GroundVehicleType::handleCollision (GameObjectPtr collidee"
    "bool GroundVehicleType::handleDestruction (GameObjectPtr collidee")
# for ase_shim.cpp
mc2_source_slice(node_destroy mclib/tgl.cpp "void TG_TypeNode::destroy (void)" "// This function creates an instance of a TG_Shape from a TG_TypeNode.")
mc2_source_slice(shape_destroy mclib/tgl.cpp "void TG_TypeShape::destroy (void)" "void TG_Shape::destroy (void)")
mc2_source_slice(multi_shape_destroy mclib/msl.cpp "void TG_TypeMultiShape::destroy (void)" "void TG_MultiShape::destroy (void)")
mc2_source_slice(animation_load mclib/msl.cpp
    "void _TG_Animation::SaveBinaryCopy (File *binFile)" "//This function copies the pointers to the animation data")
# the tests that include a slice
set(_mc2_slice_tests ${_mc2_test_files})
list(FILTER _mc2_slice_tests INCLUDE REGEX "^test_slice_")
set_source_files_properties(${_mc2_slice_tests} ase_shim.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/slices")

# These include file.h from their own folder, so not as a SYSTEM header:
# dstd.h's MSVC "#pragma warning" lines are allowed, as in mclib/CMakeLists.txt
if(MC2_STRICT_WARNINGS)
    set_source_files_properties(${MC2_SRC}/mclib/cooked_texture.cpp ${MC2_SRC}/mclib/derived_file.cpp ${MC2_SRC}/mclib/film_source.cpp ${MC2_SRC}/mclib/mc2xart.cpp ${MC2_SRC}/mclib/terrain_cache.cpp
        PROPERTIES COMPILE_OPTIONS "${MC2_STRICT_WARNINGS};-Wno-unknown-pragmas")
endif()

# Fixtures are copied next to the tests and opened by RELATIVE path:
# File::open lowercases the whole name, so an absolute path with upper-case
# directories (e.g. /mnt/c/Users/...) would not resolve on Linux.
# Copied afresh on every build (not at configure time), so an edited,
# renamed or deleted fixture is never tested from a stale copy.
add_custom_target(mc2_test_fixtures ALL
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_CURRENT_BINARY_DIR}/fixtures
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/fixtures ${CMAKE_CURRENT_BINARY_DIR}/fixtures
    # the shipped bench scenarios, so a test can check they still load
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${MC2_SRC}/bench ${CMAKE_CURRENT_BINARY_DIR}/fixtures/bench
    # the fuzz seeds, replayed by test_fuzz_replay.cpp
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus ${CMAKE_CURRENT_BINARY_DIR}/fixtures/fuzz_corpus
    # the remaster's rule data, read by the battle value tests as
    # MC2_REPO_ROOT "/data/defs/..." (test_repo_root.h)
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${MC2_SRC}/data/defs ${CMAKE_CURRENT_BINARY_DIR}/fixtures/data/defs)

# The seed list for test_fuzz_replay.cpp ("<target> <path under fixtures/>"),
# which predates the move to C++17 and so does not list a directory itself. Re-globbed on
# every build, so a new seed is picked up without reconfiguring by hand.
file(GLOB _mc2_fuzz_seeds CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus
     ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus/*/*)
set(_mc2_fuzz_list "")
foreach(_seed ${_mc2_fuzz_seeds})
    string(REGEX REPLACE "/.*" "" _target "${_seed}")
    string(APPEND _mc2_fuzz_list "${_target} fuzz_corpus/${_seed}\n")
endforeach()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/fuzz_corpus.txt "${_mc2_fuzz_list}")
add_dependencies(mc2_tests mc2_test_fixtures)
target_compile_definitions(mc2_tests PRIVATE MC2_TEST_FIXTURE_DIR="fixtures")

# windows = GameOS/src Win32 emulation (S_strlwr, _filelength, MessageBoxA...)
target_link_libraries(mc2_tests PRIVATE mc2_gate mc2_log ${_mc2_isolated} mc2_basisu windows ZLIB::ZLIB ${ADDITIONAL_LIBS})
if(MSVC)
    target_link_libraries(mc2_tests PRIVATE ws2_32)	# gos_net_lan.cpp
endif()

add_test(NAME mc2_tests COMMAND mc2_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Linked with their library and nothing else, so a call into the game fails to
# link. Built with mc2_tests, which CI asks for by name.
foreach(_lib ${_mc2_isolated})
    add_executable(${_lib}_tests test_main.cpp ${_${_lib}_tests})
    set_target_properties(${_lib}_tests PROPERTIES INCLUDE_DIRECTORIES
        "${CMAKE_CURRENT_SOURCE_DIR};${MC2_SRC}/GameOS/gameos")
    target_compile_options(${_lib}_tests PRIVATE ${MC2_STRICT_WARNINGS})
    target_link_libraries(${_lib}_tests PRIVATE ${_lib})
    add_dependencies(mc2_tests ${_lib}_tests)
    add_test(NAME ${_lib}_tests COMMAND ${_lib}_tests)
endforeach()
# ... and which includes stop their build
add_test(NAME mc2_isolated_includes
    COMMAND ${CMAKE_COMMAND} -DMC2_SRC=${MC2_SRC} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/isolated_includes
            -P ${CMAKE_CURRENT_SOURCE_DIR}/isolated_includes.cmake)

if(MC2_NET)
    target_sources(mc2_tests PRIVATE ${MC2_SRC}/GameOS/gameos/gos_net_gns.cpp)
    set_source_files_properties(${MC2_SRC}/GameOS/gameos/gos_net_gns.cpp
        PROPERTIES COMPILE_OPTIONS "${MC2_GNS_CALLER_OPTIONS}")
    target_link_libraries(mc2_tests PRIVATE mc2_gns)
    # built with the tests, since CI asks for mc2 and mc2_tests by name
    add_dependencies(mc2_tests net_ping)
    add_test(NAME net_two_process
        COMMAND ${CMAKE_COMMAND} -DNET_PING=$<TARGET_FILE:net_ping> -P ${MC2_SRC}/tests/net/two_process.cmake)
    set_tests_properties(net_two_process PROPERTIES TIMEOUT 90)
endif()

# libFuzzer executables (-DMC2_FUZZ=ON, Clang; fuzz/README.md): the same
# engine files and shim as mc2_tests, without the tests, one per target.
if(MC2_FUZZ)
    get_target_property(_mc2_test_sources mc2_tests SOURCES)
    set(_mc2_fuzz_sources "")
    foreach(_src ${_mc2_test_sources})
        get_filename_component(_name "${_src}" NAME)
        # (the slices, .inc, stay in the list: ase_shim.cpp needs some cut before it compiles)
        if(NOT _name MATCHES "^test_" AND NOT _name STREQUAL "gos_net_gns.cpp")
            list(APPEND _mc2_fuzz_sources "${_src}")
        endif()
    endforeach()
    # <target>:<function in fuzz_targets.h>
    foreach(_pair fit:fuzzFitFile csv:fuzzCsvFile ktx2:fuzzKtx2 gltf:fuzzGltf models:fuzzModelsJson tga:fuzzTga
            abl:fuzzAblScript ase:fuzzAse)
        string(REPLACE ":" ";" _pair "${_pair}")
        list(GET _pair 0 _target)
        list(GET _pair 1 _fn)
        add_executable(mc2_fuzz_${_target} ${_mc2_fuzz_sources} fuzz/libfuzzer_main.cpp fuzz/fuzz_gos_stubs.cpp)
        mc2_test_includes(mc2_fuzz_${_target})
        target_compile_definitions(mc2_fuzz_${_target} PRIVATE MC2_FUZZ_TARGET=${_fn})
        target_link_options(mc2_fuzz_${_target} PRIVATE -fsanitize=fuzzer)
        target_link_libraries(mc2_fuzz_${_target} PRIVATE mc2_gate mc2_log ${_mc2_isolated} mc2_basisu windows ZLIB::ZLIB ${ADDITIONAL_LIBS})
    endforeach()
endif()

# For the Stuff/glm identity corpus (planning/future-features/STUFF-TO-GLM.md):
# the 2001 Stuff math it compares glm against, which the game no longer has.
# After the fuzz targets, which copy this target's sources and do not need
# these. SYSTEM: legacy headers, no strict warnings.
target_include_directories(mc2_tests SYSTEM PRIVATE stuff_reference)
target_sources(mc2_tests PRIVATE
    stuff_reference/vector3d.cpp
    ${MC2_SRC}/mclib/stuff/vector4d.cpp
    stuff_reference/point3d.cpp
    stuff_reference/unitvector.cpp
    stuff_reference/matrix.cpp
    stuff_reference/affinematrix.cpp
    stuff_reference/linearmatrix.cpp
    stuff_reference/rotation.cpp
    stuff_reference/obb.cpp
)
