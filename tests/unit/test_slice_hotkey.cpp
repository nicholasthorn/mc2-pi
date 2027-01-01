// tests/unit/test_slice_hotkey.cpp
//
// MissionInterfaceManager::setHotKey (code/missiongui.cpp), compiled from a
// source slice: an order's waypoint row follows its key. Ported from the
// Vulkan remaster (e05e63cb3), which compares without Shift, Ctrl and Alt;
// here the row is found by its order, so Ctrl+J does not move the waypoint row
// of J, and neither does another order that has J for a moment.

#include "doctest.h"

namespace
{

#define CTRL	0x10000000
#define SHIFT	0x01000000
#define ALT		0x00100000
#define WAYPT	0x20000000
#define gosASSERT(x) static_cast<void>(0)

enum gosEnum_KeyIndex { KEY_J = 0x4A, KEY_K = 0x4B, KEY_L = 0x4C };
enum { JUMP, JUMP_WAYPOINT, OTHER, MAX_COMMAND };

struct MissionInterfaceManager
{
	using COMMAND = int (MissionInterfaceManager::*)();
	int jump() { return 0; }
	int other() { return 0; }
	struct Command { long key; COMMAND function; };
	static Command commands[MAX_COMMAND];
	int setHotKey( int whichCommand, gosEnum_KeyIndex newKey, bool bShift, bool bControl, bool bAlt );
};
MissionInterfaceManager::Command MissionInterfaceManager::commands[MAX_COMMAND];

#include "set_hot_key.inc"

MissionInterfaceManager withKeys(long jump, long other)
{
	MissionInterfaceManager::commands[JUMP].key = jump;
	MissionInterfaceManager::commands[JUMP_WAYPOINT].key = jump | WAYPT;
	MissionInterfaceManager::commands[OTHER].key = other;
	MissionInterfaceManager::commands[JUMP].function = &MissionInterfaceManager::jump;
	MissionInterfaceManager::commands[JUMP_WAYPOINT].function = &MissionInterfaceManager::jump;
	MissionInterfaceManager::commands[OTHER].function = &MissionInterfaceManager::other;
	return {};
}

} // namespace

TEST_CASE("hot keys: the waypoint row follows its order's key, with or without Ctrl")
{
	MissionInterfaceManager gui = withKeys(KEY_J, KEY_L);
	gui.setHotKey(JUMP, KEY_K, false, true, false);
	CHECK(gui.commands[JUMP].key == (KEY_K | CTRL));
	CHECK(gui.commands[JUMP_WAYPOINT].key == (KEY_K | CTRL | WAYPT));
	// again, from a key with Ctrl
	gui.setHotKey(JUMP, KEY_J, false, false, false);
	CHECK(gui.commands[JUMP].key == KEY_J);
	CHECK(gui.commands[JUMP_WAYPOINT].key == (KEY_J | WAYPT));
}

TEST_CASE("hot keys: another order on the same letter with Ctrl leaves the waypoint row alone")
{
	MissionInterfaceManager gui = withKeys(KEY_J, KEY_J | CTRL);
	gui.setHotKey(OTHER, KEY_L, false, false, false);
	CHECK(gui.commands[OTHER].key == KEY_L);
	CHECK(gui.commands[JUMP_WAYPOINT].key == (KEY_J | WAYPT));
}

TEST_CASE("hot keys: two orders that change places keep their own waypoint rows")
{
	MissionInterfaceManager gui = withKeys(KEY_J, KEY_L);
	gui.setHotKey(OTHER, KEY_J, false, false, false);	// both are on J now
	gui.setHotKey(OTHER, KEY_K, false, false, false);
	CHECK(gui.commands[JUMP_WAYPOINT].key == (KEY_J | WAYPT));
	gui.setHotKey(JUMP, KEY_L, false, false, false);
	CHECK(gui.commands[JUMP_WAYPOINT].key == (KEY_L | WAYPT));
}
