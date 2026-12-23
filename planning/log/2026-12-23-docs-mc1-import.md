# 2026-12-23 docs/mc1-import

Feasibility study for importing MechCommander 1 (Gold) campaigns:
`planning/future-features/MC1-IMPORT.md`, with `scripts/mc1_extract.py`
(and `mc1_formats.py`), which reads a mission out of the user's own copy of
the game as JSON. Decided the same day: each mission on its own converted
map, for the Omnitech mod. The first mission was converted on the local
spike branch `spike/mc1-map`: won headless on stock data (desktop GL), then
rebuilt for Omnitech (smoke and the campaign's logistics walk pass headless on
desktop GL) and put on the Quest with MC1's briefing text, music and operation
film. All 42
missions were surveyed; what converts and what does not is in the spec.
MC1's own unit brain scripts run in the engine through Omnitech's copy of
MC1's orders library; mission 1 uses them. PR #397.
