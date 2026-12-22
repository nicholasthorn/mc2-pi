# 2026-12-22: the main checkout updates itself (`tools/update-main-checkout`)

The main checkout had fallen 422 commits behind `pi-port`, held there by a local
commit, so sessions started from it read old rules and wrote a plan against old
code. `scripts/update_main_checkout.sh` now fast-forwards it whenever a Claude
session starts, and says why when it cannot. It never discards or moves work.
