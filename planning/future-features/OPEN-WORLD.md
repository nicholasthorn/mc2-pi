# Open-world mercenary mode: star map, contracts, shops, eras

Status: study and proposal, nothing built. Written 2026-11-04 from a read of
`pi-port` (`ddd7e5e1`) and the `mc2srcdata` files. No code was changed and no
experiment was run: every limit below comes from reading code, and every size is
a judgement to be tested by the spikes in phase 0.

## The short version

Yes, this is possible, and most of it does not touch the engine's hard parts. The
idea is **a new layer above the missions, not a rewrite of them**:

```
Star map  ->  Planet  ->  Town / contract board  ->  Zone (a mission map)  ->  back
 jump, era     faction      shops, hire, repair       MC2 as it is today
```

Three findings shape everything:

1. **The game is already most of a mercenary RPG.** C-Bills, a mech bay, a mech
   lab, salvage, pilots who level up, captured buildings, repair bays and bought
   support all exist. What is missing is the freedom to choose where to go next,
   and consequences that last.
2. **Going to a new map is cheap; seamless streaming is not.** Destroying one
   mission and starting another in the same process works today. Streaming would
   mean rebuilding pathfinding, object identity and the save format.
3. **A map 4x the stock area looks reachable; 16x does not.** The engine's IDs
   were laid out for 240 vertices a side, and the largest stock maps are 120.

The recommendation: build **zones with loading screens**, the way Pokemon Legends:
Arceus and Monster Hunter World do, which still feel open. Start with a small
slice: a star map, a contract board that reuses stock maps, and damage that
carries between missions. It can be played and judged long before any new map
exists.

## Problem

MC2 is a corridor: 24 missions in 13 groups, in order, on one planet. The only
branching is a choice of missions inside a group, and hidden missions that unhide
(`code/logisticsmissioninfo.cpp:837-861`). Once it is finished there is little
reason to return. Players who like Pokemon, or open-world RPGs, want a world to
wander, a roster to collect and grow, and goals they pick themselves.

The BattleTech setting suits this well: a mapped galaxy, factions with their own
politics, mercenary contracts as the everyday job, and centuries of history.

## Scope

**In:** a new game mode beside the stock campaign; a star map; a contract
generator; lasting damage, reputation and rivals; shops and hiring; bigger maps up
to 240 vertices; selectable eras.

**Out:**

- Changing the stock campaign. It stays playable and its saves keep loading.
- Seamless planet-sized worlds, and real streaming (see "Why not streaming").
- Procedural terrain. Reusing and stitching maps gives more for far less.
- Swapping mechs in the middle of a mission.
- Online play or trading: networking does not exist
  (`planning/future-features/NETWORKING.md`).
- Anything from Pokemon beyond design ideas: no names, creatures or art.

## What Pokemon and modern games offer

The useful question is what makes these games compelling, then what MC2 already
has that could carry it.

### From Pokemon

| Pokemon | MC2 version | Base already in the game |
|---|---|---|
| Choosing a starter | Pick one of three starting lances, each with a pilot and a personality | Purchase files, pilot data |
| Catching | **Salvage is catching.** Disable a mech cleanly to claim it; a wrecked one is worth less | Salvage screen, recovery |
| The Pokedex | Mech and pilot collection log: seen, fought, owned | Mechlopedia screens |
| Levels and moves | Pilot skills, plus a choice of specialty at each rank | Skills and specialty skills |
| Type advantages | Give weapon families clear strengths against mech types, and let scouted enemies show their weakness | Component data; rules and balance are new |
| Gyms and badges | Each planet has a faction champion lance. Beating it earns a **licence** that opens the next stretch of the star map | Mission scripts, new gating |
| Elite Four | The Solaris VII arena ladder: small, fixed fights against named pilots | Small maps, scripted missions |
| The rival | A rival mercenary commander who turns up across the campaign, and whose lance grows with yours | Fixed pilots; needs the rival system below |
| Routes with wild encounters | Travelling across a zone sets off patrols and ambushes, tougher further from town | Dormant units, trigger areas |
| Towns and the Pokemon Center | Town with a repair bay, mech shop, bar for hiring and a contract board | Logistics screens |
| Legendaries | A rumoured lost Star League cache or unique mech, tracked through clues across worlds | Script flags, unique variants |

### From modern games

| Idea | From | What it would be here |
|---|---|---|
| Large separate zones around a base | Pokemon Legends: Arceus, Monster Hunter World | The core structure: town, then zones, then back |
| Contract negotiation, repair bills, lasting damage | BattleTech (2018) | Choose money against salvage rights; a damaged mech costs money and time. PCGamesN's review singled out this management layer |
| **Named enemies who remember you** | Middle-earth: Shadow of Mordor (Nemesis) | **The idea most worth stealing.** An enemy commander who escapes returns promoted, in better mechs, with a taunt about the last fight. It gives generated contracts a story, and needs only a small save table |
| A branching route under pressure | FTL, Slay the Spire | Jump routes with visible risks and rewards; a faction war front moves as you delay |
| Conflict zones | MechWarrior 5: Mercenaries | Regions of the star map with a fixed tier; the survey below found they do not move |
| Faction standing that closes doors | Mount and Blade, Fallout: New Vegas | Working for Steiner raises prices on Davion worlds and later brings hit squads |
| "See it, go there" | Breath of the Wild, Elden Ring | Landmarks visible on a zone map; capturing a sensor tower reveals nearby sites and optional fights |
| Rest points with a price | Elden Ring sites of grace, Darkest Dungeon | A field repair camp saves and repairs, but brings the patrols back |
| Permanent loss with legacy | XCOM, Battle Brothers | Pilots can die; retired veterans train recruits |
| A base that visibly grows | XCOM, Darkest Dungeon | The dropship gains bays: more mechs carried, faster repairs, a bigger bar for better pilots |

Things to avoid: a map covered in identical icons, and generated missions with
nothing to tell them apart. That is why rivals and factions come before scale here.

## What is feasible: the code as it stands

### The existing pieces

| Feature | Exists today | Change by data alone | Needs code |
|---|---|---|---|
| Campaign flow | Groups, mandatory and hidden missions | New campaigns, order, flags | World graph, outcome branching |
| Choosing a campaign | New Campaign dialog lists `campaign*.fit` (`code/logisticsdialog.cpp:566-599`) | Add a file | Sandbox mode flag |
| Unlocks | Purchase files per mission (`code/logisticsdata.cpp:1582-1701`) | Lists | Per-shop stock, scripted unlocks |
| Screens | Mech bay, purchase, lab, pilots: FIT layouts using a singleton | Position, art | New widgets; fixed control indexes |
| Pilots | Skills, specialties, medals | Roster, stats | Hiring, wages, medal rules |
| Economy | Lasting C-Bills, per-mission resource points | Amounts, rewards | Repair bills, wages |
| Damage | **None saved:** survivors return fresh (`code/logisticsmech.cpp:50-64`) | | Per-mech damage in the save |
| Unit spawning | `objectcreate` wakes a pre-placed unit; `addmovertoplayer` transfers one; infantry spawn | Dormant units placed in the FIT | General spawning, if ever needed |
| Objectives | Conditions and actions in the FIT | Everything in the FIT | Script control; named outcomes |
| Carry-over | C-Bills and bonus files; `globalMissionValues` (50 floats, not saved, `code/mission.h:393`) | | Campaign globals in the save |
| Buildings | Capture, repair bay refit, resource points | Flags, values | Click menus, shops |
| Support | Repair truck, scout, minelayer, guard tower, recovery, airstrike, sensor probe | On or off per mission | Costs and names are hard-coded (`code/controlgui.cpp:84-112`) |

Content to work with: 24 campaign missions and 46 mission packets including extras
(most 120 vertices a side), 24 chassis, 52 pilots, 420 building and object rows in
`art/buildings.csv`, and four map sizes. Mods add far more for players who install
them: see "Mods as content".

### Bigger maps

A stock map is at most 120 vertices a side, or 15360 world units. The next step,
**240 vertices (2x side, 4x area)**, is where the design points:
`MAX_MAP_CELL_WIDTH` is 720 cells (`mclib/terrain.h:58`) and the ID ranges fit
that. Rendering only handles a 30-60 vertex window around the camera, so draw
geometry does not grow with the map, and textures unused for 2 seconds already
leave VRAM (`mclib/txmmgr.cpp:1766-1783`).

What has to change first:

1. **Allow the size.** 240 is not on the list in `mclib/terrain.cpp:299-305`.
2. **`MAX_GLOBAL_PATH` is 50.** `GlobalMap::calcPath` now treats a longer route as
   no route, so a bigger map cannot overrun the fixed `globalPath` array
   (`code/warrior.h:454`), but its units would refuse long moves. Raising it
   changes the saved `MechWarrior` data (`code/warrior.h:495,745`).
3. **Collision grid.** It is 24x24 at radius 200, covering 4800 units and clamping
   anything outside to the edge (`code/collsn.cpp:258-280,417-420`).
4. **Bounds checks** on the special building and control tables (`code/objmgr.h`).
5. **Pilot history.** `MAX_MISSIONS` is 50 and it indexes a fixed array by mission
   ID (`code/logisticspilot.h:21`, `code/logisticspilot.cpp:265-268`), so a big
   world cannot give each contract its own ID: an ID past the end is logged and not
   recorded. Medals are hard-coded to stock mission numbers.
6. **A map builder.** This is the real blocker. The move data is precomputed and
   nothing in this repo calls `MOVE_buildData`. `mc2-opengl-remastered/editor` has
   a Windows mission editor that reaches it, but whether it can produce this format
   has not been checked.

Costs: about 38 MB of colormap in RAM at 240 vertices by inference, 2 MB per path
table. The real cost should be objects and movers, not terrain. mc2_14 has 4668
objects, so a dense 4x map may reach 18000, and some updates run for every object.
That is unmeasured, and the Pi is the limit. **Sparse wins:** a wide zone with
towns and empty country is what open worlds look like anyway.

**A cheap source of big maps: stitch stock ones.** A data tool could join four
120-vertex maps into one 240-vertex zone, with a cliff or river along the seams,
then rebuild the move data. It reuses art and needs no editor, but it still needs
the builder from point 6.

### Why not streaming

Hardest first:

1. **Pathfinding** is precomputed for the whole map, and `calcPath` searches all
   of it.
2. **Object identity:** handles are contiguous, part IDs are absolute, and lists
   are sized at load. Scripts and saves depend on those IDs.
3. **Simulation:** every mover always runs. Streaming means deciding what happens
   to units nobody can see, and storing them.
4. **I/O** is synchronous, and mid-mission reads already spike 300-500 ms on the Pi
   (`planning/future-features/PI-RENDER-PERF.md:26-27`).
5. **Saves** use fixed records and single-instance globals.

Terrain and textures, which seem the obvious problem, are the easiest part. So
streaming is close to the rewrite this proposal avoids. Zones give most of the
feel. If 240-vertex zones ever feel small, revisit it then.

### Shops on the map

Clicking a building today gives orders, not menus, and no logistics screen can open
during a mission: entry assumes the mission is over (`code/mechcmd2.cpp:2202`,
`code/missionbegin.cpp:178-215`). So there are three levels, cheapest first:

| Level | How it plays | What it needs |
|---|---|---|
| A. Town screen | A painted town between missions with hot spots: mech shop, bar, repair, contracts, like BattleTech's dropship screens | A new logistics screen; existing screens reused |
| B. Town zone with a mech walking in | Your lance walks around a real town. Entering a building ends the zone and opens the shop | Named mission outcomes; slow if each visit reloads the map |
| C. Overlay | Mission pauses and the shop opens over it | The options screen pauses the mission in a similar way (`code/mechcmd2.cpp:2159-2233`), but this reading did not prove the 3D previews and resolution switch can coexist |

Recommendation: start with A. Then add a small **in-mission** pause dialog for what
needs no mech swap: hire a pilot, buy a repair, take a rumour. Keep the full mech
lab in town. Capturing a building already exists as a verb, so "capture this repair
bay, then use it" is close to free.

### Contracts from existing maps

Units, pilots and objectives live in plain mission FIT sections (`[PartN]`,
`[WarriorN]`, `[Team0ObjectiveN]`), separate from the terrain in the `.pak`. So a
generator can write a new FIT for a stock map, with a template (assault, defend,
extract, assassinate), enemies chosen by faction, era and difficulty, and a generic
mission script. That is BattleTech (2018)'s approach: one reviewer noted that
generating missions across a wide set of maps reduced the sense of repetition.

Stock missions are hand-tuned and contain story. The generator needs each map's
safe spawn points and landing zones, recorded once per map in a small sidecar file.
It also has to fit two rules: generated files go only in the user's config or save
directory, and mission loading has to be able to read them from there (not yet
checked).

### Mods as content

Fan mods could make this mode much bigger, and this port already runs the main one.
MechCommander Omnitech 6.28 defines 144 mechs, 82 vehicles, 166 buildings and 19
turrets, against 24 stock chassis (`planning/future-features/MOD-COMPAT.md`). Its
Clan Wars campaign (28 missions) and nine campaign packs (5 to 24 missions each)
pass a headless smoke run here, which shows they load and run, not that they play
well. MC2X is another source of content, but it has not been made to load on this
port and we found no published source for it.

What that gives this mode:

- **A real collection.** A collection log is thin at 24 mechs and much more
  rewarding at well over 100. Shops can then differ by world and rarity.
- **Eras become possible.** The chassis shortage in early eras may mostly go away
  once mods are installed, subject to the same lore pass.
- **Ready-made worlds.** Each installed campaign could be a star system with its
  own maps and story, and its maps could host generated contracts too.
- **More variety in enemies:** vehicles, turrets and buildings for faction contract
  tables.

What it asks of the design:

- **Never required, never bundled.** Omnitech's licence grants no redistribution
  (`planning/future-features/EASY-INSTALL.md`), so stock alone must be a complete
  game. Players install mods themselves, unless the mod's team gives permission.
- **Detect, do not assume.** Star map, shops and contract tables list only what is
  installed. A save that refers to a missing mech needs a defined behaviour; it must
  not `STOP`.
- **Our own tables, about their content.** Era dates and rarity for a mod's mechs
  live in our own data files, keyed by mech name, so nothing of the mod is copied.
  A new mod gets a new table, and a mech with no table entry appears in no era until
  someone adds it.
- **Mods that clash.** The two Carver V packs replace the stock-named missions, so
  each needs its own folder. They cannot be two worlds in one install without
  isolated mod folders, and there is no `-mod` option yet.
- **Balance.** Modded mechs were tuned for their own campaigns, so prices and contract
  difficulty need to come from each mech's stats and not by hand.

### Saves

The save is a FIT file, and adding optional keys looks safe, since missing keys are
already handled (`code/logisticspilot.cpp:213-215`). **Never bump the version:**
the check is an exact match on 10004 (`code/logisticsdata.cpp:41,1156`) and
bumping it would orphan every save. World state belongs in new keys only used by
the new mode. In-mission `.ims` saves are positional and strict, so anything added
there needs care.

## Eras

The setting's history gives each era a different feel. The MC2 story, on Carver V
in the Chaos March as the Federated Commonwealth splits, belongs to the FedCom
Civil War, so that is home. Era dates below follow the Sarna and Catalyst lists.

| Era | Years | Feel | Content today |
|---|---|---|---|
| Star League | before 2781 | Golden-age tech, the Amaris coup | Needs new art and factions; last |
| Late Succession Wars | around 3025 | Scarce parts, salvage is life, every mech is an heirloom | Good on mechanics; few suitable chassis |
| Clan Invasion | 3050-3061 | Terrifying new enemies, an underdog story | **Strong fit:** Clan and Inner Sphere chassis both in stock |
| FedCom Civil War | 3062-3067 | Friends turned enemies, the stock campaign's setting | **Home:** all content fits |
| Jihad | 3068-3080 | Grim, everything falling apart | Mostly a story and map change |
| Dark Age | 3081 onward | New order, unfamiliar powers | Needs new units; last |

An era is mostly **data**: a star map snapshot (who owns what), allowed factions,
tech and mech lists with dates, prices by scarcity, a contract table and story
hooks. It is a filter over shared systems, so eras are cheap once the sandbox
exists.

Gaps:

- **The data has no tech dates or tech base.** `objects/compbas.csv` and the
  logistics code have no Clan or date field, so a table is needed, with a lore pass.
- **The 24 chassis are thin for early eras.** From memory, seven or so (Atlas,
  Hunchback, Catapult, JagerMech, Highlander, Zeus, Wolfhound) suit 3025, and the
  Mad Cat, Shadow Cat, Uller, Vulture and Blood Asp are Clan. That needs checking.
  Installed mods may fill much of this (see "Mods as content"), but stock alone has
  to work, so older-looking variants of existing models can stretch the stock list.
  `data_tools` can import new models, but modelling them is new art.

Two ways to play eras, and they combine:

- **Separate starts:** New Game asks which era. Simple, and the place to begin.
- **Dynasty (later):** the company lives through history. At the end of an era the
  game jumps ahead: veterans retire and train heirs, an old mech is handed down, and
  a rival's successor holds the grudge. It fits the setting's long history, and few
  games do it.

Writing has to be our own: stories and characters written for this mode, with no
text from novels, sourcebooks or wikis.

## Home base: the jumpship, and the dropship that lands

Decided 2026-11-29 (see "Decisions"). The company lives on a jumpship between
missions, and a dropship carries the lance down to each world and back. Catalyst
Game Labs' latest BattleTech game uses the jumpship as its home base; the
metaphor is all that is copied. Our ship, names, writing and art are our own.

**The jumpship is the hub.** The star map, the contract board and the logistics
screens (mech bay, lab, pilots, purchasing) become decks of one ship, not separate
menus: level A in "Shops on the map", a painted screen with hot spots. It needs no
engine work, and jumping between worlds (already in the slice) is the jumpship's
one verb.

**Base building is upgrading the ship.** Modules bought with C-Bills, each mostly a
number in the pure rules of `code/merccontract.cpp`, so unit-testable:

| Module | Effect |
|---|---|
| Repair bay | Cheaper repair bills; later, faster repairs once damage carries over |
| Hangar | More mechs kept in reserve |
| Barracks | More pilots, better ones in the hiring pool |
| Med bay | Injured pilots recover sooner |
| Drive refit | Cheaper jumps |
| Dropship cradle | A bigger dropship (below) |

Each module has an upkeep per jump, so the economy has a reason to keep taking
contracts. Building inside a mission stays out: buildings and their pathing are
baked into each map's `.pak`, and nothing places one at runtime. Deployable
defences are the in-mission version, through support units that already exist
(the guard tower is an immobile unit, not a building).

**The dropship is the link to each mission.**

- **Capacity is the lance limit.** Missions already have a drop weight
  (`dropWeight`); the dropship sets it, along with the number of mech slots.
  Upgrading the dropship is how the company fields heavier lances.
- **Deploy** is the mission start, at the player's start point.
- **Pickup** is a new way to end a mission: reach the landing zone and hold it.
  That gives contracts a second shape (raid, then extract), and lets a retreat
  count as a partial result instead of a loss. It needs a named outcome for
  "extracted", which phase 4 needs anyway.

In VR the jumpship's bridge is the natural place for the holotable star map
(`planning/future-features/VR-TABLETOP.md`).

## Option: exploring a world, RPG style

Raised 2026-11-29, not decided. Instead of (or as well as) a contract board, the
dropship lands on a world and the lance explores it: sites to find, people to
meet, optional fights, and a reason to come back.

What works on stock 120-vertex maps today, with no engine risk:

- **An exploration contract.** One zone holds several optional sites (a cache, a
  downed dropship, a pirate camp, a sensor tower), each a trigger area or a
  building objective in the generated FIT. Capturing a sensor tower reveals the
  others on the map, the "see it, go there" idea from "From modern games".
- **Patrols and ambushes** from dormant units woken by trigger areas, tougher
  further from the landing zone.
- **Returning to the dropship** ends the visit with what was found: pickup
  above. A world remembers its found sites in the save.
- **People and choices between visits**, as text on the board (a contact offers a
  job, a rumour points at a site), the way contract text already carries the
  rival's news. No dialogue screen is needed for that.

What it would need beyond that:

- **A world bigger than one map** means phase 6 (240-vertex zones, a map
  builder), the high-risk part of this study.
- **Talking to people in a mission** needs the in-mission pause dialog from
  "Shops on the map", and a real dialogue system is new UI on top of that.
- **Content.** Exploration lives on hand-placed sites and writing far more than
  contracts do; it leans on the authoring work in
  `planning/future-features/MISSION-AUTHORING.md`.

It sits well with the jumpship: the jumpship is the hub, a world is a place the
dropship visits, and a visit is either a contract or an exploration. Sensible
order: exploration contracts on stock maps after phase 2, and a whole explorable
world only if phase 6 happens.

## Survey: what the best games in each category do

Done 2026-11-29, to copy proven loops instead of inventing them. Research was
by web search and page reads. Several big review sites and the game wikis refused
automated reads, so points marked *(summary)* rest on search-result summaries of
the page, not the page itself, and mechanics numbers from wikis need checking in
the game before anyone balances against them. No developer postmortem was found
for most of these games; the exceptions are linked.

"Needs here" says what our code would need, using the split in "The existing
pieces".

### Mercenary company management

| Game | What to copy | Needs here |
|---|---|---|
| HBS BattleTech (2018) | A choice before each contract between pay and salvage, with salvage as priority picks plus a random share. Contracts are built from hand-made maps, a few generic templates and written flavour, which is our generator's design already ([Game Developer Q&A](https://www.gamedeveloper.com/design/q-a-building-and-balancing-i-battletech-i-s-procedural-missions)). Attrition, not enemy scaling, keeps lucky loot from breaking balance (same). Retreat pays a part fee (same) | A slider on the board; salvage screen exists, its share is new. Retreat pay needs the pickup outcome |
| Battle Brothers | Contracts that branch and remember: fewer carts saved means less pay and fewer offers, a betrayed employer sets an ambush later ([dev blog 61](https://battlebrothersgame.com/?p=7430)). Haggling over an advance against payment on completion, where pushing too hard ends the talk ([dev blog 95](https://www.moddb.com/news/dev-blog-95-contract-changes)). Ambitions as medium-term goals ([RPGWatch](https://rpgwatch.com/articles/battle-brothers-review-411.html)) | Contract outcomes kept in the save (like the rival's); an advance is a rule in `merccontract.cpp` |
| Jagged Alliance 2 | Hire contracts that come up for renewal; an unhappy pilot asks for more or leaves ([Turn Based Lovers](https://turnbasedlovers.com/review/jagged-alliance-2-cult-classic-review/)). Personalities with rules: a pilot refuses to sign while you employ one they hate | Pilot wages and a renewal rule; hiring is phase 3 |
| MechWarrior 5 | Conflict zones are **fixed** regions along faction borders, each with a reputation level that sets difficulty, pay and tonnage. Repairs at the front cost more and take longer (from +20% cost at the easiest zone to +300% at the hardest), and front markets are thin, so the loop is front for money, hub for repairs ([Sarna](https://cfw.sarna.net/wiki/Conflict_Zones)). Faction standing moves prices by up to 25% *(summary)* | A tier and a repair markup per world in `merc.fit`; prices by standing in the shop |

Warnings from the same games: reputation that buys nothing concrete is ignored
(the BattleTech developers said so of their own *(summary)*), and MW5's career
mode was faulted for repetitive generated missions *(summary)*. So standing must
change prices or which contracts appear, and contracts need the branching above.

### The mobile home base

| Game | What to copy | Needs here |
|---|---|---|
| HBS BattleTech, the Argo | Every module gives a bonus **and** raises the monthly bill, shown in one monthly report with a spending level the player sets (Spartan to Extravagant) that trades cost against morale ([Gaming Trend](https://gamingtrend.com/reviews/mechs-mayhem-and-death-from-above-battletech-review/)). The ship is captured as a derelict in a story mission and restored for the rest of the game ([Sarna](https://www.sarna.net/wiki/BattleTech_(Video_Game)/Capture_the_Argo)). Its rooms are its menus. Mechs in storage cost no upkeep | Upkeep per jump (our unit of time) in the merc rules; a hub screen; a "capture the jumpship" contract could open the mode |
| XCOM 2, the Avenger | Wreckage to clear before a module can go in, which paces the building ([Worthplaying](https://worthplaying.com/article/2016/2/5/reviews/98362-pc-review-xcom-2/)). A few named staff assigned to jobs | Sealed decks as a state per deck; staff could be techs from the existing pilot pool, or left out |
| FTL | Each jump costs fuel and lets a threat advance, so routes are planned ([Game Rant](https://gamerant.com/ftl-faster-than-light-reviews/)). FTL's designers cut anything that did not serve the feeling of being a captain ([postmortem](https://www.gamedeveloper.com/design/designing-without-a-pitch---an-em-ftl-em-postmortem)) | Jump cost exists; the threat should be soft here (creditors, a faction's heat), not run-ending |
| Darkest Dungeon, the hamlet | Recovery takes a unit out of the next mission, so a bench is needed and the med bay matters ([Tampere Playlab](https://blogs.tuni.fi/playlab/game-reviews/darkest-dungeon-stress-disease-and-desperation/)). Each building upgrades with its own kind of loot ([wiki](https://darkestdungeon.wiki.gg/wiki/Hamlet)) | Injured pilots sitting out a contract: a rule, pilot screens exist. Module parts as salvage is possible later |

The Argo's documented weakness: the tree is short and finished early, top morale
modules do nothing once morale is capped, and extra mech bays felt pointless when
only four mechs deploy (Steam threads, player opinion). So every module needs a
reason all game, the hangar must matter because the dropship and the bench
matter, and the bigger dropship is the late sink.

### Exploring a world

| Game | What to copy | Needs here |
|---|---|---|
| Mount & Blade II: Bannerlord | Sites and parties appear within sight range, and a skill (Scouting) widens it and finds hidden camps ([fextralife](https://mountandblade2bannerlord.wiki.fextralife.com/Eye+For+Ambush)). Criticised: a big, plain map where travel is busywork ([TheSixthAxis](https://www.thesixthaxis.com/2022/11/22/mount-blade-2-bannerlord-review/)) | Sensor towers and a scout mech as the skill; fog of war exists |
| Wasteland 3 | Every encounter is named first, with choices: evade (a skill check), ambush first, fight, talk ([Gamepressure](https://www.gamepressure.com/wasteland-3/events-what-is-a-random-event/z8d95f)). Game Informer still found random encounters mostly annoying ([review](https://gameinformer.com/review/wasteland-3/wasteland-3-review-a-cold-day-in-hell)). Areas opened by upgrading the vehicle | A choice on the board before a patrol fight; some worlds closed until the dropship is upgraded |
| Kenshi | A few named, permanent world states (a pirate base destroyed, raids fall), told by rumour ([wiki](https://kenshi.wiki/w/World_States)). Criticised for little worth finding | A short list of world flags in the save, each tied to a site |
| Breath of the Wild | Important places are tall and seen from afar, and towers were placed where testers got bored ([Nintendo Life on the CEDEC 2017 talk](https://www.nintendolife.com/news/2017/10/zelda_breath_of_the_wilds_ingenious_design_is_all_about_triangles_apparently)) | Each site marked by something tall (a mast, smoke, a wreck), with small sites between |

### Rivals and story from systems

**Shadow of Mordor's Nemesis system.** Each enemy keeps a small record (rank, power,
strengths, weaknesses, scars), a lucky killer is promoted, and survivors taunt
the player about the last fight ([Digital Trends](https://www.digitaltrends.com/gaming/middle-earth-shadow-mordor-review/)).
The developers note that it works only while the player can lose: it fails when
the player steamrolls ([Game Developer](https://www.gamedeveloper.com/design/upgrading-the-nemesis-system-for-i-middle-earth-shadow-of-war-i-)),
and it was simplified once by cutting faction morale ratings
([Game Informer](https://www.gameinformer.com/b/news/archive/2015/01/20/shadow-of-mordor-s-nemesis-system-was-once-a-bit-more-complicated.aspx)).
What to copy: a log entry per fight, quoted in the next briefing, and a rival who
improves on a win. The slice's rival already does a version of this.

**Patent: a design note, not legal advice.** Warner Bros. holds US 10,926,179
on the Nemesis system, granted 23 February 2021
([Patent Arcade](https://www.patentarcade.com/2021/02/warner-brothers-granted-patent-for-nemesis-system-from-middle-earth-video-games.html)),
with expiry reported as 2035 or August 2036
([TechRadar](https://www.techradar.com/gaming/shadow-of-mordors-nemesis-system-will-remain-warner-bros-property-until-2036)).
As summarised there, the main claim concerns an interaction with one hostile
character changing the parameters of a second, with the player told what changed.
The slice's single rival, changed by fights with the player, looks further from
that than a roster where one enemy's fate promotes another. Before rivals grow
into a hierarchy, someone should read the actual claims. Nobody here has.

### Campaigns that span eras

| Game | What to copy | Needs here |
|---|---|---|
| Crusader Kings III | Two kinds of progress: what dies with a person (traits, skills) and what the dynasty keeps (legacy perks bought with renown) ([ACOUP](https://acoup.blog/2022/09/16/collections-teaching-paradox-crusader-kings-iii-part-i-making-it-personal/)) | Pilots mortal across an era jump; a company legacy kept in the save |
| Total War: Warhammer III | Late-game crises (invasions) to stop a won campaign turning into a slog, with timing the player can set *(summary, PC Gamer)*. GameSpot faulted campaigns won hours before they end *(summary)* | Era crises fit the timeline: the Clan invasion, a civil war. Contract tables per era |
| Massive Chalice | Veterans retire to found houses whose heirs inherit traits; a famous hero's weapon becomes a family relic. Reviewers named the bloodline its best feature ([Wikipedia](https://en.wikipedia.org/wiki/Massive_Chalice)); some found the middle a slog | A retired pilot trains a recruit; a named heirloom mech |
| Fire Emblem: Genealogy of the Holy War | An explicit inheritance rule with a fallback: a missing heir is replaced by a weaker substitute, never a lost campaign ([Fire Emblem Wiki](https://www.fireemblemwiki.org/wiki/Inheritance)) | The dynasty's handover needs a default heir |

### RTS campaigns with a strategic layer (closest to MC2)

| Game | What to copy | Needs here |
|---|---|---|
| Dawn of War II: Chaos Rising | Four named squads instead of an army, levelling and looting gear; a corruption meter per squad, fed by choices, picks the traitor ([VideoGamer](https://www.videogamer.com/reviews/warhammer-40000-dawn-of-war-ii-chaos-rising-review)). The base game was faulted for reused maps and repeated missions ([Wikipedia](https://en.wikipedia.org/wiki/Warhammer_40,000:_Dawn_of_War_II)) | A drift value per pilot (loyalty, greed) in the save, with a payoff such as desertion |
| Company of Heroes 2: Ardennes Assault | Company strength carries between battles; reinforcing costs veterancy; beaten enemies fall back and reinforce neighbours, so the order of attacks matters ([TheSixthAxis](https://www.thesixthaxis.com/2014/11/17/company-of-heroes-2-ardennes-assault-review/)). Criticised: permanent loss with no manual save felt unfair | Carried damage is phase 2; the gentle failure rule already answers the criticism |
| MechCommander (1998) | A bonus for dropping under the weight limit, and salvage at the heart of the economy ([Wikipedia](https://en.wikipedia.org/wiki/MechCommander)) | Drop weight exists; the bonus is one rule |

### What this changes in the plan

The surveyed games agree on a few things, and they reorder phases 2 and 3:

1. **Everything costs upkeep, and time is jumps.** Modules, mechs in service and
   pilots raise a bill paid per jump (the Argo, Battle Brothers). This is the
   spine of the jumpship and the reason to keep taking contracts.
2. **The contract choice is pay against salvage**, made on the board before the
   drop (BattleTech). MC2's salvage makes it cheap.
3. **Losses carry over, with a way back** (Ardennes Assault, Fire Emblem):
   damage and injured pilots sit out the next drop, the bench and the med bay
   matter, and the guild's stake stays the floor.
4. **Worlds have a tier and a repair markup** (MW5): money at the front, repairs
   at the hub, and standing that changes prices.
5. **Contracts remember** (Battle Brothers, Kenshi): outcomes change later offers
   and set world flags; the rival quotes the last fight (Nemesis).
6. **Cheap rules first:** the under-weight bonus (MechCommander) and the advance
   (Battle Brothers) are a few lines each in `merccontract.cpp`, unit-testable.

Left for later: exploration encounters with a choice (Wasteland 3), legacy and
heirs for the dynasty (CK3, Massive Chalice), late-game era crises (Total War),
and pilot drift (Chaos Rising).

## Story arcs as priority contracts, and a second opinion

Added 2026-12-06, from notes by another agent that Nicholas brought in. Most of
them matched this study (a persistent company, a contract board, pay against
salvage, upkeep, standing, tiers). What they add, and where this study differs:

### Adopted: story arcs sit on the board

Authored story reaches the player as **priority contracts** among the generated
ones, the way HBS BattleTech's Flashpoints do: short chains of hand-made
missions, each opened by the one before. The player takes ordinary jobs between
them to pay for repairs and better mechs, so the story is followed, not forced.

This is where the mode meets the campaign authoring pipeline, which now exists
on `pi-port` (`scripts/build_mission.py`, `build_campaign.py`,
`validate_campaign.py`, and the authoring skills kept with the campaign
content):

- The sandbox gives a reason to play between story beats.
- The pipeline gives what generated contracts lack: missions with a voice.
- The game side is small. An arc is a list of authored missions; each sets a
  flag on a win, and the board offers the next one, marked as priority, on the
  world the arc names. The flags are world state in the save, the same kind
  "Contracts remember" needs.

Arc content follows the same rule as any campaign: it is not kept in this
repo, and stock alone must still be a complete mode, so the board works with no
arc installed.

So phase 4 moves up, to follow the economy rules of phase 2. It no longer
waits for the jumpship screens.

### Rejected: contracts tuned to the company's strength

The notes suggest generating contracts to match the company's current strength.
HBS BattleTech chose not to scale enemies to the player and let attrition do
the balancing (the Game Developer Q&A in the survey). Scaling makes progress
pointless, since a better lance only meets a better enemy. Difficulty here comes
from a fixed tier per world: an easy world stays easy, and coming back to it
with a stronger company should feel different.

### Shrunk to fit

- **Front lines that move.** A simulated front is state to save, balance and
  explain, and the survey found that even MechWarrior 5's zones are fixed. The
  small version: a short list of named world flags, each tied to a contract and
  told as a rumour (a raided fuel depot means lighter patrols on the next
  world). This is the Kenshi entry in the survey.
- **A generated living sector.** Nothing can be generated by a language model
  while the game runs: it must work offline and on the Pi. The generator is a
  tool that writes a sector pack ahead of time (worlds, contract templates,
  arcs), checked by `validate_campaign.py` before anyone plays it.

### Noted for later

- **Contract expiry, and dropping while damaged**, once damage carries over.
  Time counts in jumps, like upkeep: an offer lasts a number of jumps.
- **Job variety is the real gap.** The slice has one job type. Escort, raid,
  defend, recon and salvage recovery matter more than a bigger star map, given
  what reviewers said of MW5's generated missions.
  (Five job types since 2026-12-07: "Five kinds of job, and rain" below.)
- **Deniable jobs** (an idea credited to Starsector, which the survey did not
  cover, so this is unchecked): less pay, no loss of standing, more risk. One
  flag on a contract, and a good fit for a conspiracy arc.
- **Holding territory** (Jagged Alliance 2's sectors and militia) is left out:
  it is a different game unless the company is meant to own ground.

## Making the same maps feel different (2026-12-07)

The first playtest found contracts repetitive quickly, and the user's reading
is that the maps are the cause: the same ground, used the same way. This
section records what a stock map allows. Read from the code; the building
changes are not tested yet.

### How a map is laid out

| File | Holds | Changeable |
|---|---|---|
| `<name>.pak` | Terrain heights and textures, the baked movement grid, and the list of placed buildings, walls, turrets and trees | The object list by a tool; the terrain only by the editor |
| `<name>.fit` | Units and starts, teams, objectives, nav markers, forests, sky, weather, light, water, cameras | Freely: text, already generated |

The object list is one packet of the `.pak`: a count, then one 40-byte record
per object (type, position, rotation, damage, team, parent link, two padding
ints), read by `GameObjectManager::countTerrainObjects` (`code/objmgr.cpp`).
A script can rewrite it without the editor.

### What can vary

Already supported by `scripts/build_mission.py`, so free for contracts once the
board uses the pipeline:

- **Where the fight is.** Stock maps are large and each stock mission uses a
  fraction; a contract can start in another corner.
- **Who is there.** Units, skill, numbers, waves, convoys, guards, withdrawals.
- **What the job is.** Reach, destroy or capture a building, destroy or capture
  units, drive off, protect; deadlines and chained objectives.
- **Light and weather.** A map takes another mission's sky: night, fog, rain.
- **Who owns what.** Buildings and turrets change side; a captured gate control
  opens its gates.

With a new tool that rewrites the object packet:

- **Remove a building**, best by marking it already destroyed (the damage
  field), so it shows as rubble.
- **Change a building's team.**
- **Add a building**: it renders and can be targeted, named by an objective and
  captured.

Not without the editor: terrain shape, textures, roads, water bodies, cliffs.

### The catch: movement is baked

The movement grid lives in the `.pak` and is not derived from the buildings at
load. A deleted record leaves its footprint blocked (an invisible obstacle); a
building destroyed in play does open its cells (`TerrainObject::markMoveMap`),
hence "already destroyed" over deletion. An added building probably does not
block movement, so units would walk through it; the likely fix is to mark
footprints at load. The long-range path graph is baked too, so anything that
cuts an area off is out of reach.

### Decided (2026-12-07)

- **Added and removed buildings are tied to the mission**: resources, and things
  to capture or destroy (a depot to raid, a turret line, a resource building to
  hold). No set dressing for its own sake.
- **No added walls.** This also avoids the baked path graph problem.
- **Add NPCs**: units on the map that are neither the player's lance nor the
  enemy to kill. Not yet specified; candidates are allied units fighting
  alongside, neutral traffic and civilians, the client's own garrison to
  protect, and the rival's lance present as a third party. The builder already
  has the pieces (sides, `protect`, `convoy`, `withdraw`); what is missing is a
  neutral or allied side in the spec.
  **Chosen first (2026-12-07): both** allies and garrisons, and neutral
  civilians. The engine has room: 8 teams (`MAX_TEAMS`, `code/dteam.h`), and
  its built-in relations table (`code/team.cpp`) already makes team 2 neutral
  to the player's team 0, with every other pairing an enemy. So civilians go
  on team 2; allies and garrisons go on the player's team under another
  commander (each `[PartN]` names a team and a commander), the way stock
  missions field friendly units the player does not control. To check when
  building: that single-player keeps that table
  (`teamRelationsForSP`, `code/mission.cpp`), and that enemies do or do not
  shoot neutrals as wanted.

### The maps we have, and the survey (2026-12-07)

| Set | Maps | Surveyed | Notes |
|---|---|---|---|
| Stock | 46 | 42 | 24 campaign, 12 multiplayer, 5 tutorial, e3demo; 4 test maps do not load (`ai_glenn`, `m0101`, `mc2_demo`, `objtest`) |
| Omnitech | 101 | 101 | includes the 28 Clan Wars maps; up to 23,040 units a side |
| MC2X | 33 | 33 | 7 sandbox maps and a dummy, plus the 25 of the `reap3` pack; up to 38,400 a side |
| Total | 180 | 176 | by file; how many share terrain under different missions is not counted |

Surveyed means catalogued (`scripts/map_catalogue.py`: every building, turret
and start) and graphed (`scripts/map_poi.py`). Omnitech and MC2X are not ours
to ship: their results sit outside this repo, in the campaigns checkout
(`surveys/`, uncommitted), and only the stock summary is here
(`campaigns/pois.md`).

### Points of interest and what can be walked

`scripts/map_poi.py` turns a catalogued map into a small graph:

- **Points**: sites (buildings and turrets within 350 units of each other;
  walls left out; a lone ordinary building dropped, a lone notable one kept),
  the stock starts in groups, and nav markers.
- **Links**: for every pair, the straight-line distance, whether the pair can
  be walked (`open`), only through a closed gate (`gated`) or not at all
  (`no`), and the length of the walk.
- **Starts**: `map_poi.py ... starts MAP X Y MIN MAX` lists passable points
  whose walk to a target is within a range, for random starts.

The walkable part comes from the engine: `MC2_DUMP_AREAS=1` prints the ground
level of the baked path graph (each cell's area, the areas, the doors) on a
mission's first frame. The walk is measured door to door, so it is an estimate.

What the survey shows:

| Set | Sites per map (median) | All points walkable | Some gated | Some cut off |
|---|---|---|---|---|
| Stock (42) | 15 | 21 maps | 8 | 14 |
| Omnitech (101) | 12 | 64 | 8 | 32 |
| MC2X (33) | 29 | 9 | 2 | 24 |

A walk is typically 1.1 times the straight line (1.4 to 1.9 at the 90th
percentile), so straight-line distance is a fair first guess, but about four
maps in ten have at least one point that cannot be reached on foot: random
starts without the graph would strand the player there. Not yet checked: why
each cut-off point is cut off (an island, a walled yard, water), and whether
the site labels read well.

### Contracts start in different places (built 2026-12-07)

The first use of the graph. `map_poi.py --starts-fit` writes
`merc/data/campaign/mercstarts.txt`: for each of the nine contract maps, 16
pairs of player start and enemy position. A pair is:

- the enemy at a site or a stock enemy start, the bigger places first;
- the player on ground a walk of 1,500 to 3,500 units away, reachable without
  opening a gate, at least 900 units from every turret on the map;
- for one enemy position, up to three player starts from different sides;
- clear ground round both (6 cells each way for the player, 4 for the enemy)
  and nothing within 8 cells of the map's edge.

The game picks a pair from the contract's state and slot
(`mercPickStart`, `code/merccontract.cpp`), so a save still holds only the
state, and puts the player's units, the camera, the enemy lance and the
objective marker there. A map with no pairs, or a game without the file,
starts as before. The file is `.txt` because every `.fit` in the campaign
folder is listed as a campaign.

Checked headless: all 144 pairs load with no unit moved by the
reachability fix-up and none off the map, and the mercenary walk
(31 screens) passes. Not checked: whether the starts play well (too close to
a base, dull ground, a long walk), which needs playing.

### Garrisons and civilians on contracts (built 2026-12-07)

Some ordinary contracts now have other people on the map (a quarter each:
nobody, a garrison, civilians, both; never on a licence fight or the rival's).
Each world lists its `Garrison` and `Civilians` in `merc.fit` (`v` marks a
vehicle). They stand at a third point of the start pair, a walk of 1,100 to
1,700 units from the enemy (and at least 1,100 in a straight line) and at
least 800 from the player's start; 141 of the 144 pairs have room for one, and
a pair without gets nobody.

What the engine made of the plan:

- **Civilians are not on a neutral team.** The win condition
  (`CDestroyAllEnemyUnits`) counts every unit that is not on the player's
  team, so neutrals on team 2 would have to die for the job to end. Both kinds
  are on the player's team under commander 2, exactly as the stock missions
  field allies and ambulances: the enemy shoots them, the player cannot order
  them, and the job does not count them.
- **The stock brain never attacks first.** `dredattack01`, which contract
  enemies use, only answers fire: in a trace the enemy lance stood 250 units
  from the player's for two minutes. A garrison with it would be scenery.
- **A garrison that engages on sight is gone before the player arrives** (both
  its vehicles destroyed within a minute in a trace). So its own brain,
  `merc_garrison`, waits for a second, secondary objective: "Link up with the
  garrison" (reach its marker; a tenth of the pay). From then on it attacks any
  enemy it or its side can see, wherever that is on the map.
- Civilians are unarmed vehicles with the stock brain: they stay where they are.
  The engine does not pick unarmed units as targets (`TARGET_PRIORITY_MOVER`
  adds `CONTACT_CRITERIA_ARMED`), so only stray fire hurts them.
- **Contract enemies now attack on sight** (2026-12-07). Their brain is
  `merc_enemy` (the mission builder's guard brain): it goes for any armed
  enemy within 150 m and still answers fire from farther off.
- **A brain's radius is in metres, a map's positions are in units of a fifth
  of a metre** (`GameObject::distanceFrom` multiplies by `metersPerWorldUnit`,
  0.2). The first try gave the enemy a radius of 350, which is 1,750 units:
  with the player far away it walked 850 units to the waiting garrison and
  destroyed it. Hence 150 m (750 units) and the 1,100 unit gap above.

Checked headless: every pair loads with bystanders (no unit moved or off the
map); with the player far away nobody moves and the garrison is untouched;
with the player 500 units from the enemy the enemy attacks first and the job
is won with the garrison never involved; with the player at the garrison the
link-up completes, the garrison joins the fight, and the civilians are still
alive at the end. Not built: a reward or penalty tied to who survives, and the
rival as a third party.

### A lived-in map: civilians with something to say (experiment, 2026-12-07)

The idea from the playtest notes: a world that feels lived in, with civilians
"just messing around" who talk to you when you walk up, as the townsfolk of a
handheld role-playing game do. Built as an experiment on ordinary contracts
(never a licence fight or the rival's):

- **Where.** The survey tool now also writes each map's civilian spots to
  `mercstarts.txt` (`NumSpots`, `SpotN`): open ground (eight cells each way)
  beside the map's sites and nav markers, at least 600 units apart, the bigger
  sites first, at least 900 units from any turret, up to ten a map (the nine
  contract maps have 1 to 10; mc2_17 has one).
- **Who and how many.** `mercRollCrowds` picks one to three spots and puts one
  to three of the world's civilian vehicles at each, from its own random
  stream (the fight and the bystanders roll as before). Spots within 1,250 units
  of the enemy, or within 700 of the player's start or the bystanders' point,
  stay empty (so no local speaks before the lance has moved).
- **Doing what.** Each vehicle gets one of three things to do: stay parked,
  drive a small circuit (`merc_civ_rounds`), or shuttle to a point 200 units
  north and back (`merc_civ_shuttle`). The brains are static files, so their
  routes are set from where the vehicle starts. `merc/make_content.py` writes
  them, and `merc_enemy`, from the mission builder's brain code.
- **Talking.** Each world lists eight locals in `merc.fit` (`LocalN =
  "Name|line"`). One per crowd says their line in the comms window when any of
  the player's units comes within 300 units: a hidden objective
  (`HiddenTrigger`, `MoveAnyUnitToArea`, a `DisplayTextMessage` action), so
  nothing shows in the objective list and nobody speaks twice on one job.
- **Allies and civilians are told apart**, by name, colour and behaviour
  rather than by a separate side in the engine. Each world names a
  `GarrisonCommander` and a `CivilianLeader`. The briefing and the link-up
  objective use the commander's name ("Link up with Lieutenant Imre
  Sandoval") and the commander speaks when the lance arrives; the leader
  speaks for civilians caught at the bystanders' point when there is no
  garrison there. Garrison units stay orange; every civilian is now grey.
  Both are still team 0 under commander 2: a third commander for civilians
  was not tried, because the engine gives it nothing to do that the colour
  and the brains do not already.

Checked headless (Linux desktop GL): in traces on mc2_03 and mc2_05 the line
fires with the lance beside the crowd, the circuit and shuttle vehicles move
and the parked one stays; all 144 start pairs load clean with rolled crowds (1 to 3 groups each, 682 civilian vehicles in all, none moved or off the map, no script errors), and the UI walk passes.

What it is not, yet: the lines are text only and each is said once (walking up
again gets nothing); civilians do not react to the fight (they neither flee
nor stop); nothing marks a crowd on the map except its grey vehicles; and the
lines are not tied to the place (a clinic line can be said beside a fuel
depot). Whether it reads as "lived in" needs a person playing it
(`planning/HARDWARE-TESTS.md`).

### Five kinds of job, and rain (built 2026-12-07)

Until now every contract was the same job: destroy the lance where it stands.
A contract now rolls one of five (its own random stream, so the lance, the pay
and the bystanders roll as they did), and `mercSettleJob` makes it playable
on the ground the contract got, or turns it back into an assault:

| Job | What is asked | What it needs | How the engine does it |
|---|---|---|---|
| Assault | Destroy the lance | nothing | `DestroyAllEnemyUnits`, as before |
| Bounty | Kill the lance's leader; the escorts are a bonus | a start pair | `DestroySpecificEnemyUnit` on the first enemy unit (a veteran), found by where it starts |
| Defend | Raiders march on the garrison: destroy them, lost if the whole garrison is | a start pair with a bystanders' point, a garrison on the world | the raiders' brain marches after 80 s; the failure conditions are one `DeadOrFledSpecificEnemyUnit` per garrison unit |
| Sweep | Visit two or three nav points; the lance comes for you once you reach one (or after five minutes) | two of the map's civilian spots 900 or more from the start | a primary `MoveAnyUnitToArea` per point, no marker on the enemy |
| Demolition | Destroy a building the lance guards; the lance is a bonus | a surveyed building 250 to 1,200 from the enemy and 1,200 or more from the player | `DestroySpecificStructure`, found by its position |

About two rolls in ten are an assault and two each of the others; a licence
fight and the rival's fight stay what they were. One job in five is fought in
rain (the settings of the two stock missions that have it); the briefing says
so. Night is left alone: the sky is a number in the mission file, but the
light is baked into the terrain, so a night sky over a day map looks wrong.

Three things the engine decided:

- **One brain serves every contract.** A brain is a file, and a contract
  cannot write one per job. `merc_raider` reads where to march and when from
  the pilot's memory cells, which the mission file sets per unit. The engine
  stops reading a pilot's cells at the first integer cell written the way the
  stock missions write it (`f Value`, which the integer reader does not find),
  so a contract writes its integer cells as `l Value` and every cell is read.
- **"Destroy" counts a friend as captured.** `DestroySpecificEnemyUnit` is
  done when the unit is dead or on the player's team, so used on the garrison
  it failed the job in the first frame. `DeadOrFledSpecificEnemyUnit` has no
  such clause.
- **The mission ends with its primary objectives.** At first that meant a
  bounty ended the moment the leader died (see "After the first play" below:
  every contract now ends at the drop zone). A sweep's nav points are primary,
  so a lance that kills the raiders early still walks the rest.

Demolition targets come from the survey: `scripts/map_poi.py` writes each
map's buildings of thirteen kinds to `mercstarts.txt` (ammo dumps, fuel tanks,
generators, factories, sensor towers, headquarters and the like: kinds the
stock missions themselves have the player destroy, so they are known to take
damage). Pipes, dropships and turrets are left out.

Checked headless: a bounty ends in a win when the leader dies; a defence is
lost when the raiders (who marched at 50 s) finish the garrison with the
player standing still; a sweep's raiders march on the first nav point when it
is reached and the job stays open for the other points; a demolition loads
with its building found. All 144 start pairs of the nine maps were run with a
job each (bounty, defend, sweep, demolition in turn): all loaded clean, no
objective decided in the first frames. Bounty fits every pair, defend 35 of
36 tried, sweep 32 of 36, demolition 11 of 36 (few pairs have such a building
near the enemy), so demolitions are the rarest job on the board.

Not done: escort (the engine does not target unarmed units, so a convoy is in
no danger; it needs armed escorts worth attacking, or a change to targeting),
extraction with the dropship pickup, salvage recovery. Nobody has destroyed a
demolition target in play yet, and the balance of a defence (how long the
garrison lasts, whether 50 s is enough to get there) needs a person
(`planning/HARDWARE-TESTS.md`).

### After the first play of the jobs (2026-12-07)

Two jobs were played on the Quest: a defence (lost at 71 s on the first try,
the garrison gone 21 s after the raiders marched; won on the second) and a
bounty (over at 41 s). No error in the log. What came back, and what changed:

- **A job ended the moment its target died, with no chance to look round.**
  Every contract now has a last primary objective, "Return to the drop zone":
  a unit within 400 of where the lance started, open only once every other
  primary objective is done (`AllPreviousPrimaryObjectivesMustBeComplete`),
  as the stock missions end at a dust-off point. Until the lance walks back
  the map is its own, and a bonus can be earned after the job, not only
  before it. A lance that never left the drop zone ends the job where it
  stands.
- **The garrison stood right next to the enemy.** The survey put it a walk of
  1,100 to 1,700 from the enemy; now 2,000 to 3,200, and 1,800 or more in a
  straight line. All 144 pairs still have a place for it. The raiders of a
  defence wait 80 s, not 50.
- **Night is hard to read; rain is fine.** A contract never changed the light:
  the dark comes from the map (mc2_05 is lit as night, and was one job in
  three on the first world). A world now lists its `NightMaps`, and a night
  map that is rolled is kept one time in four, a day map of the world taken
  otherwise. Rain stays at one job in five.
- **Hard to tell what is what.** An objective's marker is a number (primary)
  or a letter on the minimap; nothing is drawn in the world. Now marked: the
  drop zone, the defenders of a demolition (they stand apart from the
  building), and every place someone will speak (a hidden objective, so it
  has a letter on the map but no line in the list). Not marked: a bounty's
  escorts (they stand on the job's own marker) and a sweep's raiders (nobody
  knows where they are).
- **The minimap's view outline was garbled on the tabletop.** The outline is
  the game camera's screen corners on the ground, and on the tabletop that
  camera looks straight down from high up at a wide angle, which says nothing
  of what is on the table. In tabletop mode the minimap now draws the square
  round the terrain the table shows. Built, not seen in a headset yet.

### Order

1. No new tool: unused corners of the maps, night and weather, more job types
   (matches "job variety first" from the playtest).
2. NPCs in generated contracts.
3. The object packet tool, for mission buildings only, with a spike first:
   add one and remove one on a stock map and see what movement does.

## Approach: phases

Each phase can ship and be judged alone. Sizes: S is a few PRs, M is a feature of
weeks, L is a large one. They are rough and depend on the spikes.

| # | Phase | Delivers | Engine risk | Size |
|---|---|---|---|---|
| 0 | Spikes | Numbers and yes/no answers below | None | S |
| 1 | **Star map and contracts** | First playable: jump between worlds, take generated jobs on stock maps | Low | M |
| 2 | **Consequences** | Lasting damage, repair bills, wages, faction standing, the Nemesis-style rival | Low | M |
| 3 | Jumpship and shops | Jumpship hub screen and modules, dropship capacity, pickup, shop stock per world, hiring, arena ladder | Low | M |
| 4 | Authored story | Arcs as priority contracts on the board, built with the campaign pipeline; branching on named outcomes. Comes after phase 2, before phase 3 (2026-12-06) | Medium | M |
| 5 | Eras | Era data, tech table, start selection | Low | M, plus writing |
| 6 | Big zones | 240 vertex support, map builder, stitched maps, zone travel | **High** | L |
| 7 | In-world extras | Walk-in buildings, pause dialog, patrols, moving fronts, dynasty | Medium | M each |

### Phase 0: spikes

1. **Load time.** It is unmeasured (`planning/QUALITY-ROADMAP.md:217`). Time mission
   to mission on desktop and on the Pi. This decides how often the player can bear a
   zone change, and so much of the design.
2. **Map builder.** Can `MOVE_buildData` run as a command-line tool in `data_tools/`,
   and does the remaster's editor save a format this tree loads?
4. **One stitched 240 map**, loaded and played with stock AI. Measure RAM and frame
   time on llvmpipe, then the Pi.
5. **Generated FIT.** Hand-write one stock map's alternate FIT, load it from the
   config directory, and see what breaks.

### Phase 1: the first playable slice

The smallest thing that answers "is this fun?":

- Star map screen with about three worlds, each using stock maps of its look, and
  each with a faction.
- Contract board with three generated contracts and two templates.
- Reuses the mech bay, lab, salvage and pilot screens, unchanged.
- Entry through the existing New Campaign dialog, using a `campaign*.fit` with a
  sandbox flag, so no new main menu art or button is needed.
- New code in new GL-free files (`world graph`, `contract generator`, `standing`),
  which are all unit-testable by the rules in `.claude/rules/testing-conventions.md`.

Data files, illustrative only:

```
[Planet3]
st Name = "Carver V"
f MapX = 412.0
f MapY = 88.0
st Faction = "Liao"
st Era = "3062"
st Maps = "mc2_03,mc2_11,mc2_17"
st ShopFile = "shop_carver"
l JumpCost = 15000
l RequiredLicence = 1
```

In VR, the star map could be a holotable, which fits the tabletop direction in
`planning/future-features/VR-TABLETOP.md`.

## Affected areas

- **Game (`code/`):** nearly all of it: new screens, world state, contracts, save
  keys. Narrow fixes to pilots and mission outcomes.
- **Engine (`mclib/`):** nothing until phase 6, except the path bound fix. Then map
  size, collision, object tables.
- **Renderer (GL and GLES):** no changes expected before phase 6. New screens go
  through existing UI code. Bigger maps need checking on both, and new star map art
  has to obey the shader and texture rules.
- **Platform (`GameOS/`):** none expected. Generated files use the existing config
  directory.
- **Data and tools:** new FIT and CSV files; the map builder and stitcher in
  `data_tools/`.
- **Build and CI:** new `.cpp` files on the strict warnings list; a smoke mission
  that plays a generated contract.

## Verification

- Unit tests (doctest) for the world graph, generator, economy, standing and save
  keys: same seed gives the same contracts, and old saves still load.
- Existing five-mission smoke stays green: the stock campaign must not change.
- New smoke: start sandbox, take a generated contract, finish, confirm the save.
  This depends on the UI smoke work in `planning/future-features/UI-SMOKE.md`.
- For big maps: ASan + UBSan on a long route across a 240 map, which also shows
  whether units refuse moves past `MAX_GLOBAL_PATH`; `scripts/bench.sh` on the Pi
  before anything ships, on request.
- "Is it fun" cannot be automated. Play the phase 1 slice before committing to
  later phases.

## Risks

- **Content, not code, is the real limit.** Writing, map tuning and balance are what
  make this good. A generator with no story is a chore; hence rivals early, and
  authored arcs in phase 4.
- **Balance.** The stock economy assumes a fixed path through 24 missions. Open play
  will break it, and that needs repeated tuning.
- **Pi.** Long loads and dense maps hurt most here. The mode has to stay playable on
  the project's first platform, which favours short zones and sparse maps.
- **Scope creep.** This could absorb the project. The phase 1 gate exists to stop it.
- **Rights.** BattleTech's names and universe belong to their holders, and the game
  data is under the Microsoft EULA's non-commercial terms. This stays a free fan
  project with a clear disclaimer, Omnitech stays out of the packages, and the
  Pokemon link is only inspiration. No formal fan-work policy turned up in a quick
  search, so this is a working assumption and not legal advice.

## What the first slice built and found

Built (2026-11-04): worlds in `merc/data/campaign/merc.fit`, pure rules in
`code/merccontract.cpp`, game glue in `code/mercmode.cpp` and small hooks in the
logistics code. It departs from the plan above in a few ways:

- **The star map is the mission selection screen**, with an operation file per world:
  worlds and contracts are its buttons, and Next on a world makes the jump. No new
  screen was needed.
- **Generated missions go in the save directory**, named `merc_c<slot>_<map>`, which
  also names the stock mission whose terrain they load.
- **`mc2_gencon.abl` already existed:** a generic script Microsoft shipped for this
  sort of mission. With the `dredattack01` brain, contracts need no new scripts.
- **No spawn sidecar is needed:** enemies start at the mission's own enemy start point
  farthest from the player, and `Mission::init` moves any the player could not walk to.
- **Damage is a repair bill, not carried damage**, to test the loop first. In phase 2.

Measured: a mission start took 2 to 8 s in total including game startup, on llvmpipe
in WSL, with other work running. That is noisy, and the Pi is still to be measured.

To try it, from a game directory with `merc/data` copied over its `data/`: New
Campaign, then "Mercenary Company (test)". Only 3 worlds and 1 job type (destroy the
lance) so far. To be judged by playing: pay and prices, lance sizes, and whether
contracts on the same maps get repetitive.

**First playtest (2026-12-06, Quest 3).** Nicholas played six contracts across the
worlds, all won, with no error in `mc2.log`. His verdict: the mode "works pretty
well", naming the star map and the jumps. So the phase 1 gate ("is this fun?") is
passed. His answers on the four open points (2026-12-07), and what follows:

| Point | Answer | What follows |
|---|---|---|
| Repetition | Contracts felt repetitive quickly | **The first thing to fix.** One job type on reused maps wears thin within six contracts, as the survey warned of MW5. More job types come before more economy |
| Money | Not noticed | The economy has no bite yet: nothing forces a choice. Upkeep per jump and pay against salvage are what would make it matter, second in line |
| Difficulty | About right | Leave lance sizes and the fixed tiers as they are for now |
| The rival | Seen and liked | Worth building on: the fight log quoted in briefings, and a rival who shows up on more than one contract type |

So the order after the slice is: job variety (defend, raid a building, escort,
extract with the dropship pickup), then the economy rules, then more of the rival.
Story arcs as priority contracts also work against repetition.

## Decisions

- **Tone: Pokemon-like first** (2026-11-04). Pilots get injured rather than die, and
  a lost mech can be bought back. Harsh rules can become a difficulty option later.
- **Progress: gated by licences** (2026-11-04). Three worlds in the first slice, with
  a champion fight unlocking the next.
- **Home base: a jumpship, with a dropship to deploy and pick up** (2026-11-29).
  Base building is upgrading the ship's modules between missions, not building
  inside missions. See "Home base: the jumpship, and the dropship that lands".
- **Story: arcs as priority contracts on the board** (2026-12-06), built with the
  campaign pipeline, beside the generated jobs.
- **Difficulty: a fixed tier per world, no scaling to the company** (2026-12-06).

## Open questions

1. **How much story writing is wanted, and by whom?** It sets the size of phase 4.
   For now: minimal text drafted by the agent, for Nicholas to edit.
2. **Is Pi playability a hard requirement for big zones?** If only desktop has to
   run them, phase 6 gets a lot easier.
3. **Which era second?** I would pick the Clan Invasion, since the chassis exist.
4. **Fate of the stock campaign in this mode?** Carver V could appear as a world that
   starts the stock story, which is a nice touch but ties story state to the sandbox.
   For now: separate.

## Sources

- Era dates: [Sarna: BattleTech eras](https://www.sarna.net/wiki/Eras),
  [BattleTech Eras (Catalyst)](https://bg.battletech.com/?p=1354)
- MC2 setting: [Sarna: MechCommander 2](https://www.sarna.net/wiki/MechCommander_2)
- BattleTech (2018) reception: [PCGamesN](https://www.pcgamesn.com/battletech/battletech-pc-review),
  [GeekWire](https://www.geekwire.com/2018/review-harebraineds-battletech-old-school-license-suggests/)
- MechWarrior 5 design: [PC Gamer hands-on](https://pcgamer.com/mechwarrior-5-mercenaries-hands-on-the-series-goes-back-to-its-roots),
  [Sarna: Conflict Zones](https://www.sarna.net/wiki/Conflict_Zone)
- Rights: [Sarna copyright policy](https://cfw.sarna.net/wiki/Policy:Copyrights),
  [Catalyst statement on online communities](https://bg.battletech.com/news/statement-regarding-online-battletech-communities)
- Other games named above are from general knowledge, not checked for this study.
