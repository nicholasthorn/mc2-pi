"""Writes merc/data: the star map art, its operation files, the campaign file
and the warrior brains of its contracts (merc_garrison.abl is kept by hand).
Run with Pillow when they change; the output is committed (argv: repo root)."""
import math
import pathlib
import random
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(pathlib.Path(sys.argv[1]) / "scripts"))
import build_mission as bm  # noqa: E402

ROOT = pathlib.Path(sys.argv[1]) / "merc" / "data"
(ROOT / "art").mkdir(parents=True, exist_ok=True)
(ROOT / "campaign").mkdir(parents=True, exist_ok=True)

WORLDS = [
    dict(name="Carver V", commander="Lieutenant Imre Sandoval", leader="Mayor Odette Karras",
         locals=[
             "Old Benno|Third lance through here this month. The last one still owes me for the fuel.",
             "Dr. Ama Reyes|If you must fight, fight away from the clinic. I have no beds left.",
             "Tomas the hauler|Road is fine as far as the ridge. After that it is pirates and potholes.",
             "Mirri|Is that a real BattleMech? My brother says they fall over if you push them.",
             "Foreman Dask|We are pulling the last of the harvest out today. Give us an hour.",
             "Sister Calla|We pray for whoever wins. It saves time.",
             "Jax the scrapper|Anything you knock down out there, I get first look at.",
             "Constable Ruiz|Six deputies and one rifle that works. You are the law today.",
         ],
         x=48, y=196, color=(120, 200, 120), faction="the Chaos March",
         desc="A battered frontier world, and a good place to start.",
         champ="Sergeant Major Kell", shop="Purchase03", req=0, cost=0, tier=1,
         maps="mc2_02,mc2_03,mc2_05", night="mc2_05", enemies="48:Raven,46:Wolfhound,16:Hunchback,45:Werewolf",
         champs="16:Hunchback,874:Bushwacker,18:Catapult",
         garrison="v123:Vedette,v118:Harasser,v145:ArmoredCar",
         civilians="v219:Ambulance,v150:CargoTruck,v148:FuelTruck,v181:Jeep,v238:TroopTransport"),
    dict(name="Galatea", commander="Captain Rhea Montano", leader="Guildmaster Soren Pike",
         locals=[
             "Agent Lowell|Unsigned and looking for work? No? Pity. Take my card anyway.",
             "Sgt. Okafor, retired|Twenty years in the cockpit. Watch your heat and never trust a quiet ridge.",
             "Dispatcher Wen|Guild traffic control. Keep your lance off the freight road and we stay friends.",
             "Pell the bookmaker|I have you at three to one. Do not make me look clever.",
             "Nadia of the Lucky Seventh|We lost the bidding on this job. Try not to enjoy it too much.",
             "Mechanic Ortiz|Bring it back in one piece and I charge half. Nobody ever does.",
             "Recruit Harlan|First week on Galatea. Is it always like this?",
             "Old Mother Tiber|Mercenaries. You all look the same from down here, and you all pay late.",
         ],
         x=128, y=112, color=(120, 170, 255), faction="the Mercenary Guild",
         desc="The old hiring hall of the Inner Sphere, where better money means better enemies.",
         champ="Captain Oriel Voss", shop="Purchase12", req=1, cost=20000, tier=2,
         maps="mc2_09,mc2_11,mc2_12", enemies="874:Bushwacker,18:Catapult,47:Hollander,50:Jaegermech,15:Uller",
         champs="58:Zeus,18:Catapult,50:Jaegermech,52:Madcat",
         garrison="v123:Vedette,v121:Partisan,45:Werewolf,48:Raven",
         civilians="v219:Ambulance,v150:CargoTruck,v148:FuelTruck,v181:Jeep,v238:TroopTransport"),
    dict(name="Outreach", commander="Major Dietrich Aoki", leader="Proctor Lena Ashby",
         locals=[
             "Range Officer Sato|This is a live range. The Dragoons are scoring you whether you like it or not.",
             "Cadet Brandt|We were told to observe and not get in the way. Observing, sir.",
             "Quartermaster Iwu|Every round fired out there comes off a ledger. Today it is yours.",
             "Tech Sergeant Maro|The gait is off on your lead machine. Left actuator. You are welcome.",
             "Instructor Dahl|I have failed better pilots than you for less. Carry on.",
             "Hauler Pim|Parts run for the proving ground. If I am late, they will blame you.",
             "Elder Thane|Three generations of us have watched lances go up this road. Few come back proud.",
             "Medic Lund|Standing by. I would rather stay bored, if it is all the same to you.",
         ],
         x=208, y=40, color=(255, 190, 110), faction="the Dragoons",
         desc="Home of the best mercenaries alive, and they will test you.",
         champ="Colonel Hask", shop="Purchase22", req=2, cost=40000, tier=3,
         maps="mc2_17,mc2_19,mc2_22", enemies="58:Zeus,49:Highlander,52:Madcat,54:Vulture,51:Atlas",
         champs="51:Atlas,49:Highlander,52:Madcat,875:Bloodasp",
         garrison="v121:Partisan,16:Hunchback,874:Bushwacker,18:Catapult",
         civilians="v219:Ambulance,v150:CargoTruck,v148:FuelTruck,v181:Jeep,v238:TroopTransport"),
]

# ---- art: 256x256 with the same stars every run
random.seed(3062)
img = Image.new("RGB", (256, 256), (4, 6, 16))
px = img.load()
for y in range(256):
    for x in range(256):
        d = abs((x - 128) + (y - 128)) / 128.0
        glow = max(0.0, 1.0 - d) ** 2 * (0.7 + 0.3 * math.sin(x * 0.07) * math.cos(y * 0.09))
        px[x, y] = (int(4 + 34 * glow), int(6 + 14 * glow), int(16 + 44 * glow))
draw = ImageDraw.Draw(img)
for _ in range(420):
    x, y, b = random.randrange(256), random.randrange(256), random.randrange(70, 235)
    draw.point((x, y), fill=(b, b, min(255, b + 20)))
for a, b in zip(WORLDS, WORLDS[1:]):
    draw.line((a["x"], a["y"], b["x"], b["y"]), fill=(70, 95, 130), width=1)
font = ImageFont.load_default()
for w in WORLDS:
    x, y = w["x"], w["y"]
    draw.ellipse((x - 6, y - 6, x + 6, y + 6), fill=w["color"], outline=(255, 255, 255))
    tw = draw.textlength(w["name"], font=font)
    tx = max(2, min(254 - tw, x - tw / 2))
    draw.text((tx, y + 16), w["name"], fill=(225, 230, 240), font=font)

# uncompressed top-left-origin 32-bit TGA, as the stock mcl_cm_op files are
pixels = bytearray()
for y in range(256):
    for x in range(256):
        r, g, b = img.getpixel((x, y))
        pixels += bytes((b, g, r, 255))
header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, 256, 256, 32, 0x28)
(ROOT / "art" / "mcl_merc_starmap.tga").write_bytes(header + bytes(pixels))


# ---- operation files: one view per world, its three contracts around it
def button(i, x, y, comment, rgb):
    c = "0xff%02X%02X%02X" % rgb
    dim = "0x47%02X%02X%02X" % rgb
    return f"""[Button{i}] // {comment}

l ID = XXX
l XLocation = {x}
l YLocation = {y}
l Width = 34
l Height = 39

l HelpCaption = 0
l HelpDesc = 0

st FileName = "mcl_cm_5.tga"

l UWidth = 51
l VHeight = 59

l UNormal = 51
l VNormal = 0

l UPressed = 0
l VPressed = 0

l UHighlight = 51
l VHighlight = 0

l UDisabled = 51
l VDisabled = 0

b AnimateBmp = 1
b AnimateText = 1

l NormalAnimationTimeStamps = 2
b NormalAnimationLoops = FALSE
f NormalTime0 = 0.0
l NormalColor0 = {c}
f NormalTime1 = 7.0
l NormalColor1 = {c}

l PressedAnimationTimeStamps = 2
b PressedAnimationLoops = FALSE
f PressedTime0 = 0.0
l PressedColor0 = {dim}
f PressedTime1 = 0.5
l PressedColor1 = {c}

l HighlightAnimationTimeStamps = 3
b HighlightAnimationLoops = TRUE
f HighlightTime0 = 0.0
l HighlightColor0 = {dim}
f HighlightTime1 = 0.3
l HighlightColor1 = {c}
f HighlightTime2 = 0.6
l HighlightColor2 = {dim}

l DisabledAnimationTimeStamps = 2
b DisabledAnimationLoops = FALSE
f DisabledTime0 = 0.0
l DisabledColor0 = 0xff546380
f DisabledTime1 = 0.5
l DisabledColor1 = 0xff546380

"""


CONTRACT = (255, 60, 40)
WORLD = (90, 200, 255)
for n, here in enumerate(WORLDS):
    # around the world, clear of the jump line, and inside the 256 square
    spots = [(here["x"] - 40, here["y"] - 44), (here["x"] + 8, here["y"] - 56), (here["x"] + 24, here["y"] - 14)]
    if here["x"] > 180:
        spots = [(here["x"] - 66, here["y"] - 26), (here["x"] - 56, here["y"] + 18), (here["x"] - 14, here["y"] + 26)]
    out = 'FITini\n\nb ChildCoordinatesAreRelative = 1\n\n'
    out += "[Buttons]\nl Buttoncount = 6\n\n"
    for i, (x, y) in enumerate(spots):
        out += button(i, max(0, min(222, x)), max(0, min(190, y)), f"contract {i}", CONTRACT)
    for i, w in enumerate(WORLDS):
        out += button(3 + i, w["x"] - 17, w["y"] - 20, "jump to " + w["name"], WORLD)
    out += '[Statics]\nl Staticcount = 1\n\n[Static0]\nl XLocation = 0\nl YLocation = 0\nl Width = 256\nl Height = 256\n'
    out += 'l UNormal = 0\nl VNormal = 0\nl UWidth = 256\nl VHeight = 256\nst FileName = "mcl_merc_starmap.tga"\n\n'
    out += "[Texts]\nl Textcount = 1\n\n[Text0]\nl XLocation = 4\nl YLocation = 230\nl Width = 248\nl Height = 22\n"
    out += "l Color = 0xffff0000\nb outline = FALSE\nl Font = 27656 // use agencyfb11\nl TextID = 27654\nl Alignment = 3\n\nFitEnd\n"
    (ROOT / "art" / f"mcl_merc_op{n}.fit").write_text(out, newline="\n")

# ---- the campaign
out = """FITini

// The mercenary mode's worlds: planning/future-features/OPEN-WORLD.md.
// Enemies and Champions are ObjectNumber:CSV name, as in a mission's [PartN].
// Garrison and Civilians (v: a vehicle) turn up on some jobs, on your side but not yours to order.
// GarrisonCommander and CivilianLeader speak for them; the Locals ("Name|line") are met
// around the map and say their line when your lance comes by.

[Campaign]

st CampaignName = "Mercenary Company (test)"
l GroupCount = 1
l CBills = 260000
st FinalVideo = ""

[Group0]

l NumberToComplete = 1
l MissionCount = 0
st OperationFile = "mcl_merc_op0"
st Video = "STANDIN"
l Tune = 22

[Merc]

"""
out += f"l NumWorlds = {len(WORLDS)}\nl StartWorld = 0\nl Seed = 3062\n"
out += 'st RivalName = "Tessa Vane"\nst RivalUnit = "the Black Lanterns"\n'
out += 'st RivalMechs = "46:Wolfhound,16:Hunchback,58:Zeus,52:Madcat"\n\n'
for n, w in enumerate(WORLDS):
    out += f"""[MercWorld{n}]

st Name = "{w['name']}"
st Faction = "{w['faction']}"
st Description = "{w['desc']}"
st ChampionName = "{w['champ']}"
st Shop = "{w['shop']}"
st OperationFile = "mcl_merc_op{n}"
st Maps = "{w['maps']}"
st NightMaps = "{w.get('night', '')}"
st Enemies = "{w['enemies']}"
st Champions = "{w['champs']}"
st Garrison = "{w['garrison']}"
st Civilians = "{w['civilians']}"
st GarrisonCommander = "{w['commander']}"
st CivilianLeader = "{w['leader']}"
l NumLocals = {len(w['locals'])}
{chr(10).join('st Local%d = "%s"' % (k, l) for k, l in enumerate(w['locals']))}
l RequiredLicences = {w['req']}
l JumpCost = {w['cost']}
l Tier = {w['tier']}

"""
out += "FITend\n"
(ROOT / "campaign" / "merc.fit").write_text(out, newline="\n")

# ---- warrior brains
# A brain measures in metres and a map in fifths of a metre. The distances the
# rest keeps from these: NPC_GAP and SPOT_CLEAR in scripts/map_poi.py,
# MERC_CROWD_FROM_ENEMY in code/merccontract.h.
ENEMY_REACH = 150       # metres: 750 map units
CIVILIAN_ROUTE = 200    # map units a civilian drives from where it stands, at most
BRAINS = ROOT / "missions" / "warriors"
BRAINS.mkdir(parents=True, exist_ok=True)
(BRAINS / "merc_enemy.abl").write_text(
    "// The enemy lance of a mercenary contract (code/merccontract.cpp), written by\n"
    "// merc/make_content.py. The stock dredattack01 only answers fire; this one\n"
    "// comes at you. %d m is %d map units.\n" % (ENEMY_REACH, ENEMY_REACH * 5)
    + bm.render_guard("merc_enemy", radius=ENEMY_REACH), newline="\n")


# The cells a contract hands merc_raider (kRaid... in code/merccontract.cpp).
RAID_TARGET_X, RAID_TARGET_Y, RAID_DELAY, RAID_FIRST_GOAL, RAID_LAST_GOAL = 30, 31, 32, 33, 34
RAID_REACH = 800        # metres it goes for an enemy once it marches, as render_wave in build_mission.py


def raider_brain(name):
    """The enemy of a job where the fight comes to the player: one file for
    every contract, told where to go and when through its memory cells."""
    return """// %(name)s: the enemy lance of a mercenary contract that comes to the fight
// (code/merccontract.cpp), written by merc/make_content.py. It holds its
// start as merc_enemy does until it is time to march: after the seconds in
// cell %(delay)d, or as soon as one of the objectives from cell %(first)d to cell %(last)d is
// done (-1 for none). Then it marches on the point in cells %(tx)d and %(ty)d, going
// for any enemy within %(reach)d m, and holds there. The contract writes the cells.
fsm %(name)s;
	var
		static WorldPosition		startPosition;
		static WorldPosition		raidTarget;
		static PatrolState		attackPatrolState;
		static PatrolPath			attackPatrolPath;
		static boolean			released;
		static real				marchTime;
		static real				nextGoalCheck;
		static integer			firstGoal;
		static integer			lastGoal;
		static integer			AttackStateHandle;
		static integer			numFunctionalWeapons;
		static integer[20]		weaponList;

function init;
	code
		getObjectPosition(-1, startPosition);
		raidTarget[0] = getRealMemory(%(tx)d);
		raidTarget[1] = getRealMemory(%(ty)d);
		raidTarget[2] = 0.0;
		marchTime = getRealMemory(%(delay)d);
		firstGoal = round(getRealMemory(%(first)d));
		lastGoal = round(getRealMemory(%(last)d));
		setTargetPriority(0, TARGET_PRIORITY_CURTARGET, -1, %(engage)d, %(crit)s);
		setTargetPriority(1, TARGET_PRIORITY_MOVER, 0, %(hold)d, %(crit)s);
		setTargetPriority(2, TARGET_PRIORITY_NONE, 0, 0, 0);
		AttackStateHandle = getStateHandle("attack");
		released = false;
		nextGoalCheck = 0.0;
%(patrol)s		attackPatrolPath[0, 0] = raidTarget[0];
		attackPatrolPath[0, 1] = raidTarget[1];
endfunction;

function update : integer;
%(vars)s		if (not released) then
			if (getTime > marchTime) then
				released = true;
			endif;
			// the objectives once a second: each check can walk every unit on the map
			if ((firstGoal >= 0) and (getTime > nextGoalCheck)) then
				nextGoalCheck = getTime + 1.0;
				for goal = firstGoal to lastGoal do
					if (checkObjectiveStatus(goal) == 1) then
						released = true;
					endif;
				endfor;
			endif;
			if (released) then
				setTargetPriority(1, TARGET_PRIORITY_MOVER, 0, %(reach)d, %(crit)s);
				trans moveIn;
			endif;
		endif;
%(events)s		return(0);
endfunction;

%(common)s
state moveIn;
	code
		update;
		corePatrol(attackPatrolState, attackPatrolPath, AttackStateHandle);
		resetOrders(1);
		trans holdTarget;
endstate;

state holdTarget;
	code
		update;
		coreGuard(raidTarget, -1, AttackStateHandle);
		resetOrders(1);
endstate;

state start;
	code
		update;
		coreGuard(startPosition, -1, AttackStateHandle);
		resetOrders(1);
endstate;

endfsm.
""" % {"name": name, "tx": RAID_TARGET_X, "ty": RAID_TARGET_Y, "delay": RAID_DELAY,
       "first": RAID_FIRST_GOAL, "last": RAID_LAST_GOAL, "reach": RAID_REACH,
       "hold": ENEMY_REACH, "engage": int(ENEMY_REACH * 1.5), "crit": bm.CRITERIA,
       "vars": bm.update_vars("\t\tinteger\t\tgoal;\n"),
       "events": bm.PILOT_EVENTS, "common": bm.COMMON,
       "patrol": bm._patrol("attackPatrolState", 1)}


(BRAINS / "merc_raider.abl").write_text(raider_brain("merc_raider"), newline="\n")


def civilian_brain(name, what, kind, points):
    """A civilian driving a route set from where it starts, ignoring contacts:
    the file is the same on every map."""
    assert all(abs(x) <= CIVILIAN_ROUTE and abs(y) <= CIVILIAN_ROUTE for x, y in points)

    def at(axis, offset):
        return "startPosition[%d]" % axis + (" %s %.1f" % ("+" if offset > 0 else "-", abs(offset)) if offset else "")
    path = "".join("\t\twayPath[%d, 0] = %s;\n\t\twayPath[%d, 1] = %s;\n" % (k, at(0, x), k, at(1, y))
                   for k, (x, y) in enumerate(points))
    return """// %(name)s: a civilian of a mercenary contract's crowd (code/merccontract.cpp),
// written by merc/make_content.py. %(what)s
// The points are set from where it starts, so one file serves every map; the
// survey keeps open ground round a civilian spot (SPOT_CLEAR, scripts/map_poi.py).
fsm %(name)s;
	var
		static WorldPosition		startPosition;
		static PatrolState		wayState;
		static PatrolPath			wayPath;

function init;
	code
		getObjectPosition(-1, startPosition);
%(patrol)s%(path)sendfunction;

state start;
	code
		corePatrol(wayState, wayPath, -1);
endstate;

endfsm.
""" % {"name": name, "what": what, "patrol": bm._patrol("wayState", len(points), kind, 1000), "path": path}


(BRAINS / "merc_civ_rounds.abl").write_text(civilian_brain(
    "merc_civ_rounds", "Drives a small circuit round where it started.",
    "PATROL_TYPE_LOOPING", [(0, 0), (100, 0), (100, 100), (0, 100)]), newline="\n")
(BRAINS / "merc_civ_shuttle.abl").write_text(civilian_brain(
    "merc_civ_shuttle", "Drives back and forth between where it started and a point north of it.",
    "PATROL_TYPE_LINEAR", [(0, 0), (0, -CIVILIAN_ROUTE)]), newline="\n")
print("wrote", sorted(p.name for p in ROOT.rglob("*") if p.is_file()))
