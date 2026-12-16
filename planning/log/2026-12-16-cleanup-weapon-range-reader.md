One reader of gamesys.fit's `[WeaponRanges]` (a follow-up of the GAME RULES
screen, PR #291): `loadWeaponRanges` in `code/mover.cpp` fills the bands and the
optimal range points for a new mission and for a saved one, in place of two
equal copies in `mission.cpp` and `saveload.cpp`, and shares its reading with
the rules screen. mc2_01 and mc2_19 end in the same `-deterministic` state as
before. Seen on the way, not explained: one of five runs of mc2_01 on the build
before this change ended in another state (f3938f5a, not b0a33e94).
