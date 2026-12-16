A pilot file can name its pilot: `st DisplayName = "Adam Steiner"` in
`[General]` is shown in place of the resource string at `DescIndex`, so a
campaign's own pilots need no string in `mc2res` (`code/pilotname.*`, tested).
The label over a player's mech draws the pilot's loaded name. Stock files have
no `DisplayName` and are unchanged, and so are saves.
