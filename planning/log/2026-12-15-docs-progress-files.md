Log entries are now a file per branch in `planning/log/`, and the unit tests are
found by name (`tests/unit/CMakeLists.txt` globs `test_*.cpp`; the engine files
they link are one alphabetical list). Of the last 176 times a PR branch merged
`pi-port` in (#200 to #278), 162 conflicted, 147 of them in `PROGRESS.md` and 28
in that CMake file.
