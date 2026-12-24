# Frames of two ticks (branch `fix/two-tick-frames`, PR #404)

The compass, the sky and shadows flickered in the headset (Omnitech, m1_0101). A
slow frame runs two or three ticks. The compass and the sky were transformed
before them, on an older turn than the one drawn, so they were missing from
every such frame; they are transformed after the ticks now, and so are the
waypoint markers, which had the same fault. Each tick also kept its room in the
draw pools though only the last is drawn, so the pools could run out and drop
shapes and shadows; a further tick now starts from where the first did
(`mclib/draw_count_mark.h`). A turning unit's shadow took the sun's direction
from the tick's pose while the unit is drawn between ticks, and shook. Not yet
seen in the headset.
