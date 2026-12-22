# 2026-12-22: a reload no longer pays campaign money again (`fix/campaign-reload-money`)

Loading a campaign part way through an operation of several missions picked the
mission at the completed count, not the one the player had picked, and paid its
`AdditionalCBills` on top of the saved balance, every time. The load now picks
the saved mission again, by name, and keeps the saved balance (remaster
c73db5d08, its #63 and #64 only). Tests in `test_logistics_mission_info.cpp`.
