Buildings a map lacks, placed from the mission spec (PR #280): a
`[[building]]` in `build_mission.py` adds a building type, by number or its
`object2.pak` name, to the mission's copy of the map's object list
(`scripts/pakfile.py`). The map's move data does not know it: put it beside
where units walk, or rebuild the move data. Found when the Strikers' sm_03 had
no DropShip Kwaidan: with her added and the spike's move-data rebuild run, sm_03
played headless without errors, flat and with `MC2_VR_PATHS=1`, and she stands
in the start cut's held pose. Script tests only; no engine change.
