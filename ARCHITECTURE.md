# MC2 architecture

MC2 runs the same missions on desktop, Pi, Quest and Android phones. A new
display should change how the player sees and controls a mission. A new mod
should change its content or rules. Neither should require a separate mission
implementation.

Use these principles for new work and when changing legacy code. The
[phased refactoring plan](planning/ARCHITECTURE-REFACTORING.md) tracks where
the current implementation falls short and how to migrate it.

## Where code belongs

| Responsibility | Home | Boundary |
| --- | --- | --- |
| Application startup, shutdown and session transitions | `code/mechcmd2.cpp`, `code/logistics.cpp` | Connect the game to GameOS through `Environment` callbacks. Assemble dependencies here. |
| Campaign, rules, missions and player orders | `code/` | Own gameplay decisions, mission lifetime and serialization of game state. |
| Screens and widgets | Game screens in `code/`, reusable controls in `gui/` | Translate interaction into actions. Keep campaign and combat policy out of widgets. |
| Engine services | `mclib/` | Provide file and archive readers, terrain, camera math, ABL and shared engine functionality. Keep screen and campaign knowledge in the game. |
| Rendering | `code/gamecam.cpp`, `mclib/` including TGL, MLR and gosfx, GameOS graphics | The game chooses the scene, the engine prepares geometry and draw lists, GameOS owns graphics API calls and presentation. |
| Platform services | `GameOS/` | Own SDL, GL/GLES, OpenXR, ARCore, device input, audio, OS lifecycle and network transport. Expose game-facing operations through public headers. |
| Runtime switches and diagnostics | `Gates/` | Declare switches and defaults centrally. Interpret them in the subsystem that owns the behavior. |

Dependencies generally run from game to engine and widgets to platform.
When a lower layer needs information from above, pass a value, a narrow
query or an explicit callback. For example, the mission UI measures usable
screen space and supplies it to the camera. The camera should have no need
to find the current mission interface.

## Principles

### 1. Give mutable state an owner and a lifetime

Distinguish application resources, campaign state, mission state and
per-frame samples. The owner initializes, resets and releases its state,
including on failure. A mission change invalidates picks, selections and
camera state tied to the old world.

Pass the smallest useful set of dependencies. At a legacy boundary, read
existing globals once and pass the resulting values or references into new
code. Avoid new cross-module mutable globals and catch-all service objects.
Use scoped cleanup for temporary changes such as mouse capture, progress
callbacks and render state.

### 2. Construct a mission through one path

Campaign start, quickstart, multiplayer, in-mission load and Android resume
share configuration parsing, defaults and subsystem setup. Keep the
differences explicit. Restoring a save applies persisted state, while
starting a new mission creates initial state. Neither path should depend
on values left by the previous mission.

Resolve the effective rules before systems that depend on them run. Keep
player defaults, saved campaign rules and network policy distinct. Add
gameplay options through [GameRules](code/game_rules.h) and its shared
validation and persistence logic. See [game rules](planning/future-features/GAME-RULES.md)
and [save compatibility](planning/future-features/SAVE-COMPAT.md).

### 3. Keep simulation independent of display timing

GameOS samples devices. Game interaction code interprets HUD hits, world
picks and gestures. The simulation consumes orders. A display frame can
update the head pose and pointer preview without taking a game step.

Associate button edges with the sample that supplies their target. Consume
each edge once, even across several display frames. If picking needs
render-time data, hand off a complete sample with explicit validity and
age. Rendering the same state twice must not issue orders or advance
gameplay. Keep visibility for drawing separate from eligibility for
selection and simulation.

### 4. Ask for the capability that drives the decision

Choose rendering paths by the properties of the current view. Choose input
behavior by the available interaction method. Choose text-entry defaults by
the text-entry policy. A headset, phone tabletop and desktop diagnostic
run may share a rendering path while needing different UI behavior.

Keep device and SDK detection in GameOS. Derive related decisions together
and refresh them on session or mode changes. Pass view-specific values
to rendering code. Avoid a new general-purpose platform flag for every
combination. Preserve desktop GL and GLES support.

### 5. Resolve content consistently

Use logical game paths. Keep layer ordering and path eligibility in
[mod_layers](GameOS/gameos/utils/mod_layers.h), physical access in the
GameOS and engine file adapters, and game-specific interpretation in the
appropriate loader. Keep player files separate from mod overlays.

For each asset type, specify how lookup, existence checks, enumeration,
aliases, archives and derived files agree. Record where a selected asset
came from when later decisions depend on it. A generated file is reusable
only for the inputs and conversion settings that produced it. A timestamp
alone cannot establish that relationship across layers.

Normalize alternative names, formats and layouts at load time. Keep
intentional gameplay differences in explicit rules or content definitions.
Document exceptions in the [mod format](planning/future-features/MOD-FORMAT.md)
or [compatibility notes](planning/future-features/MOD-COMPAT.md).

### 6. Share the definition of gameplay content

The loaders and multiplayer compatibility checks should use the same
discovery logic for gameplay data. Classify new inputs by whether peers
must agree on them. Include relevant scripts and rules in that decision.
Keep purely visual assets out of compatibility checks when they cannot
affect play. Document changes to peer compatibility in the
[networking plan](planning/future-features/NETWORKING.md).

### 7. Let the campaign decide what happens between missions

Keep persistent choices, reputation, roster identity and story consequences
in the campaign session. A mission receives the deployment and objectives
it needs and reports outcomes before its objects are destroyed. Record
facts such as an escorted pilot surviving. The campaign decides whether
that unlocks a mission, changes a contract offer or triggers a radio call.

Use stable campaign identifiers for anything that must survive a mission
or save round trip. A live mover, display name or slot in the roster is
temporary. Apply each outcome once, even when the results screen is
reopened. Keep choices made during salvage and promotion explicit.

### 8. Keep story decisions independent of media playback

Build voices, movies and briefing art offline with the campaign tools.
Refer to them by logical content names. Keep generation providers, source
art and authoring tools out of the game runtime. A scene can control when
the next screen appears. Skipping it or failing to load a clip must leave
the same campaign consequences as watching it to completion. If a scene
offers a choice, record the player's decision separately from the clip.

### 9. Make decisions easy to test

Follow the pattern in `vr_controls`, `mod_layers`, `game_rules` and
`netrules`. Put decisions in small functions with explicit inputs and
outputs. Keep I/O, device calls and logging at the edges. Test both the
decision and the handoff to its caller when timing, lifetime or precedence
matters.

A helper that needs only the standard library can be a library of its own,
listed with `mc2_isolated_library` in
[GameOS/gameos/utils/CMakeLists.txt](GameOS/gameos/utils/CMakeLists.txt)
(`mc2_mod_layers`, `mc2_view_input`). A game, SDL, GL or headset include in it then
stops the build; [cmake/mc2_isolated_library.cmake](cmake/mc2_isolated_library.cmake)
has the rule.

Prefer incremental changes behind existing APIs. Separate mechanical moves
from behavior changes. Keep save layouts, mod conventions and wire formats
compatible unless a change is explicitly designed and tested. Coordinate
file moves with [remaster alignment](planning/future-features/REMASTER-ALIGNMENT.md).

## Questions for review

- Which layer owns the decision? Could another target or mod reuse it?
- Who owns any new state, and what happens on a failed load, mission
  change, suspend or device disconnect?
- Can a skipped game step or an extra display frame change the result?
- Do stock, modded, restored and networked sessions read the intended data?
- Which test catches a regression? Which target or hardware checks remain?

Use the [quality roadmap](planning/QUALITY-ROADMAP.md) for automated coverage
and [hardware checklist](planning/HARDWARE-TESTS.md) for device-only checks.
