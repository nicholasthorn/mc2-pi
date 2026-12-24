//---------------------------------------------------------------------------
// movobj.cpp: MechCommander Omnitech object types past object2.pak.
//---------------------------------------------------------------------------

#include"mclib.h"
#include"dobjtype.h"
#include"movobj.h"
#include"fit_bytes.h"
#include"gos_mods.h"

#include<memory>
#include<string>
#include<vector>

static FitIniFilePtr MovObjFile = NULL;
static bool MovObjOpened = false;

// A mod's types beside another table's: data/objects/movobj_add.fit, in
// movobj.fit's format, read from every mod layer that has one. movobj.fit is
// one file, so the highest layer's hides the rest: a mod that only adds a
// few types (our train cars, mods/trains) lists them here and leaves
// Omnitech's table, or the absence of one, as it is. Looked at only for a
// number movobj.fit does not have.
struct MovObjAddOn {
	std::string		text;		// table reads from it
	FitIniFile		table;
};
// Never destroyed: the tables are closed by closeMovObjFile, and one still
// open when the program ends (logistics looks types up with no mission's
// object types to close them) is not to close after the engine's heaps.
template <typename T> union NeverDestroyed {
	T value;
	NeverDestroyed (void) : value() {}
	~NeverDestroyed (void) {}
};
static NeverDestroyed<std::vector<std::unique_ptr<MovObjAddOn>>> MovObjAddOnStore;
static auto& MovObjAddOns = MovObjAddOnStore.value;		// highest layer first
static bool MovObjAddOnsOpened = false;

static const std::vector<std::unique_ptr<MovObjAddOn>>& movObjAddOns (void) {

	if (!MovObjAddOnsOpened) {
		MovObjAddOnsOpened = true;
		auto texts = gos_ModLayerTexts("data/objects/movobj_add.fit");		// lowest first
		for (auto it = texts.rbegin(); it != texts.rend(); ++it) {
			[[maybe_unused]] auto& [mod, text] = *it;
			auto addOn = std::make_unique<MovObjAddOn>();
			addOn->text = std::move(text);
			if (mc2::save::openFitBytes(addOn->table, addOn->text.data(), addOn->text.size()) == NO_ERR)
				MovObjAddOns.push_back(std::move(addOn));
		}
	}
	return(MovObjAddOns);
}

// The entry for objTypeNum in one table; typeClass is only set on a complete
// entry.
static bool findInTable (FitIniFile& table, long objTypeNum, long& typeClass, char* name, long nameSize) {

	char block[32];
	sprintf(block, "%ld", objTypeNum);
	long entryClass = 0;
	if ((table.seekBlock(block) != NO_ERR) ||
		(table.readIdLong("ObjectTypeNum", entryClass) != NO_ERR) ||
		(table.readIdString("CSVname", name, nameSize - 1) != NO_ERR) || !name[0])
		return(false);
	S_strlwr(name);
	typeClass = entryClass;
	return(true);
}

static FitIniFilePtr movObjFile (void) {

	if (!MovObjOpened) {
		MovObjOpened = true;
		FullPathFileName movObjName;
		movObjName.init(objectPath, "movobj", ".fit");
		if (fileExists(movObjName)) {
			MovObjFile = new FitIniFile;
			if (MovObjFile->open(movObjName) != NO_ERR) {
				delete MovObjFile;
				MovObjFile = NULL;
			}
		}
	}
	return(MovObjFile);
}

void closeMovObjFile (void) {

	if (MovObjFile) {
		MovObjFile->close();
		delete MovObjFile;
		MovObjFile = NULL;
	}
	MovObjOpened = false;
	MovObjAddOns.clear();		// closes each table
	MovObjAddOnsOpened = false;
}

bool findMovObjType (long objTypeNum, long& typeClass, char* name, long nameSize) {

	FitIniFilePtr movObj = movObjFile();
	if (movObj && findInTable(*movObj, objTypeNum, typeClass, name, nameSize))
		return(true);
	for (const auto& addOn : movObjAddOns())
		if (findInTable(addOn->table, objTypeNum, typeClass, name, nameSize))
			return(true);
	return(false);
}

// Mission and logistics used to seek the pak directly, so Omnitech vehicles
// spawned without their profile and were missing from logistics (and each
// seek logged a STOP).
long openTypeProfile (long objTypeNum, FitIniFile& profile, PacketFile* pak) {

	if ((objTypeNum >= 0) && (objTypeNum < pak->getNumPackets())) {
		if (pak->seekPacket(objTypeNum) != NO_ERR)
			return(-1);
		return(profile.open(pak, pak->getPacketSize()));
	}
	long typeClass = 0;
	char name[64];
	if (!findMovObjType(objTypeNum, typeClass, name, sizeof(name)) || (typeClass == BATTLEMECH_TYPE))
		return(-1);
	FullPathFileName fitName;
	fitName.init(objectPath, name, ".fit");
	return(profile.open((const char*)fitName));
}
