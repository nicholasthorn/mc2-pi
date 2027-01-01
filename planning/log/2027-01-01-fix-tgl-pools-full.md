# TGL pools full at a mission's start (branch `fix/tgl-pools-full`)

The headset's log said "TGL pools full: shapes not drawn this turn" as most
Omnitech missions began (m1_0101, m1_0501), also after PR #404. The pools were
emptied after each draw, but a mission started from the menus updates twice
before its first draw, and on those two turns every object on the map is
transformed. They are now emptied where an update clears the texture manager's
counts. In VR the objects outside the game camera's view are transformed a
second time in a tick, so m1_0501 (82,000 triangles) could ask for four times
that, over the pool's 320,000.

Measured on the desktop's VR paths, started through the menus with the
headset's options and its `hd` buildings, triangles at the first draw:
m1_0501 209,044 before, 104,500 after; m1_0101 214,642 and 107,297. The desktop
never filled the pools itself; not yet run in the headset.
