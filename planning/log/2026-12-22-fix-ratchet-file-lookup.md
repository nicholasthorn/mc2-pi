# 2026-12-22: the legacy-idiom ratchet passes on `pi-port` again (`fix/ratchet-file-lookup`)

Several PRs passed the ratchet on their own and together put `pi-port` three
over on `const char*` parameters (LG06, 1348 to 1351), which failed the check on
every open PR. Three of them came with #367 (`fileExists` with a spelling, and
the helper that opens a file to read): they take `std::string_view` now. Nothing
else changes.
