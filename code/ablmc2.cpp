//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//----------------------------------------------------------------------------------
// Include Files
#include "ablmc2_internal.h"
#include<filesystem>
#include<optional>
#include<string_view>
#include<system_error>
#include"brain_execution_policy.h"
#include"brain_library.h"
#include"ffile.h"
#include"game_rules.h"
#include"gos_mods.h"
#include"mc2xart.h"
#include"utils/mc2log.h"

MoverGroupPtr			CurGroup = NULL;
GameObjectPtr			CurObject = NULL;
long					CurObjectClass = 0;
MechWarriorPtr			CurWarrior = NULL;
GameObjectPtr			CurContact = NULL;
long					CurAlarm;
MoverPtr				moverList[256];
bool					TacOrderOrigin = ORDER_ORIGIN_COMMANDER;
long					CurMultiplayCode = 0;
long					CurMultiplayParam = 0;




//*****************************************************************************

// ABL's system, stack, code and symbol memory all come from malloc.
void* ablMallocCallback (unsigned long memSize) {

	return(malloc(memSize));
}

//-----------------------------------------------------------------------------

void ablFreeCallback (void* memBlock) {

	free(memBlock);
}

//*****************************************************************************

long ablFileCreateCB (void** file, const char* fName) {

	*file = new File;
	if (*file == NULL)
		Fatal(0, " unable to create ABL file");
	if (((FilePtr)*file)->create(fName) != NO_ERR) {
		char s[256];
		snprintf(s,sizeof(s), " ABL.ablFileOpenCB: unable to create file [%s] ", fName);
		Fatal(0, s);
	}
	return(NO_ERR);
}

//-----------------------------------------------------------------------------

// The stock corebrain, the library Magic's replaces.
static const char* const kCoreBrain = "data/missions/corebrain.abx";

// This mission's brain library (code/brain_library.h); none until decided.
static std::optional<mc2::brainpolicy::Library> missionBrainLibrary;

// The stock warrior brains, as keys: the archives' and the loose files'.
static std::vector<std::string> stockWarriorBrains () {

	static const std::string_view kWarriors = "data/missions/warriors/";
	std::vector<std::string> keys;
	auto add = [&keys](std::string_view path) {
		std::string k = mc2::brainpolicy::key(path);
		if (k.starts_with(kWarriors))
			keys.push_back(std::move(k));
	};
	for (long i = 0; fastFiles && i < maxFastFiles; i++) {
		if (!fastFiles[i])
			continue;
		const FILE_HANDLE* files = fastFiles[i]->getFilesInfo();
		for (long j = 0; files && j < fastFiles[i]->getNumFiles(); j++)
			if (files[j].pfe)
				add(files[j].pfe->name);
	}
	// the error_code forms throughout: a folder that cannot be read ends the
	// list; a name Windows cannot convert is skipped
	std::error_code error;
	for (std::filesystem::directory_iterator it("data/missions/warriors", error), end; !error && it != end; it.increment(error)) {
		if (!it->is_regular_file(error))
			continue;
		try { add(it->path().generic_string()); }
		catch (const std::exception&) {}
	}
	return keys;
}

std::string ABL_BrainLibraryUnavailable (mc2::brainpolicy::Library library) {

	if (library == mc2::brainpolicy::Library::Stock)
		return {};
	if (!mc2::brainpolicy::magicCampaign(gos_ActiveModId()))
		return "a mod is active, and keeps its own brains";
	// Magic's library replaces the stock one: none when the mission loads
	// another (MC2X's mc2xcore.abx, by the name the mission asks for) or a mod
	// layer holds it
	char coreBrainFile[128];
	stockOrMC2XFileName(missionPath, "corebrain.abx", coreBrainFile, sizeof(coreBrainFile));
	if ((strcmp(coreBrainFile, "corebrain.abx") != 0) || !fileExists(kCoreBrain) ||
		gos_ResolveReadPath(kCoreBrain) != std::string_view(kCoreBrain))
		return "the stock corebrain is not the one installed";
	if (!fileExists("mods/magic-brain-1.45/mod.json", FILE_ON_DISK) ||
		!fileExists("mods/magic-brain-1.45/data/missions/corebrain.abx", FILE_ON_DISK))
		return "mods/magic-brain-1.45 is not installed";
	const std::string missing = mc2::brainpolicy::firstMissingWarrior(stockWarriorBrains(), [](std::string_view path) {
		return fileExists(std::string(path).c_str(), FILE_ON_DISK) != 0; });
	if (!missing.empty())
		return "mods/magic-brain-1.45 has no " + missing;
	return {};
}

mc2::brainpolicy::Library ABL_MissionBrainLibrary () {

	using mc2::brainpolicy::Library;
	if (!missionBrainLibrary) {
		missionBrainLibrary = Library::Stock;
		if (mc2::brainpolicy::wantsMagic(mc2::rules::current().ai, gos_ActiveModId())) {
			const std::string why = ABL_BrainLibraryUnavailable(Library::Magic);
			if (why.empty()) {
				missionBrainLibrary = Library::Magic;
				MC2_LOG(Io, Info, "[GAME_RULES] AI Magic Enhanced: brains from mods/magic-brain-1.45");
			}
			else
				MC2_LOG(Io, Warn, "[GAME_RULES] AI Magic Enhanced chosen, but {}: the original brains run", why);
		}
	}
	return *missionBrainLibrary;
}

void ABL_SetMissionBrainLibrary (mc2::brainpolicy::Library library) {

	missionBrainLibrary = library;
	MC2_LOG(Io, Info, "[GAME_RULES] loading a save: its brains are {}, whatever the AI rule picked", mc2::brainpolicy::libraryName(library));
}

// The file this mission's library gives for an ABL brain: Magic's under
// mods/magic-brain-1.45 for a stock brain (no mod layer holding the file)
// when the mission runs Magic's library, else "" (the file asked for).
static std::string ruledBrainFile (std::string_view fName) {

	const std::string key = mc2::brainpolicy::key(fName);
	if (!mc2::brainpolicy::profileKey(key) ||
		ABL_MissionBrainLibrary() != mc2::brainpolicy::Library::Magic ||
		gos_ResolveReadPath(key.c_str()) != key)
		return {};
	return mc2::brainpolicy::magicAsset(key, 1, [](std::string_view path) {
		return fileExists(std::string(path).c_str(), FILE_ON_DISK) != 0; });
}

long ablFileOpenCB (void** file, const char* fName) {

	*file = new File;
	if (*file == NULL)
		Fatal(0, " unable to create ABL file");

	//Filenames MUST be all lowercase or Hash won't find 'em!
    char* tmpstr = strdup(fName);
	CharLower(foldedPart(tmpstr));
	const std::string ruled = ruledBrainFile(tmpstr);
	if (((FilePtr)*file)->open(ruled.empty() ? tmpstr : ruled.c_str()) != NO_ERR)
		STOP((" unable to open ABL File %s",fName));
    free(tmpstr);
	return(NO_ERR);
}

//-----------------------------------------------------------------------------

long ablFileCloseCB (void** file) {

	((FilePtr)*file)->close();


	delete (FilePtr)*file;
	*file = NULL;

	return(0);
}

//-----------------------------------------------------------------------------

bool ablFileEofCB (void* file) {

	return(((FilePtr)file)->eof());

}

//-----------------------------------------------------------------------------

long ablFileReadCB (void* file, unsigned char* buffer, long length) {

	return(((FilePtr)file)->read(buffer, length));
}

//-----------------------------------------------------------------------------

int32_t ablFileReadIntCB (void* file) {

	return(((FilePtr)file)->readInt());
}

//-----------------------------------------------------------------------------

long ablFileReadLongCB (void* file) {

	return(((FilePtr)file)->readLong());
}

//-----------------------------------------------------------------------------

long ablFileReadStringCB (void* file, unsigned char* buffer) {

	return(((FilePtr)file)->readString(buffer));
}

//-----------------------------------------------------------------------------

long ablFileReadLineExCB (void* file, unsigned char* buffer, long maxLength) {

	return(((FilePtr)file)->readLineEx(buffer, maxLength));
}

//-----------------------------------------------------------------------------

long ablFileWriteCB (void* file, unsigned char* buffer, long length) {

	return(((FilePtr)file)->write(buffer, length));
}

//-----------------------------------------------------------------------------

long ablFileWriteByteCB (void* file, unsigned char byte) {

	return(((FilePtr)file)->writeByte(byte));
}

//-----------------------------------------------------------------------------

long ablFileWriteIntCB (void* file, int32_t value) {

	return(((FilePtr)file)->writeInt(value));
}

//-----------------------------------------------------------------------------

long ablFileWriteLongCB (void* file, long value) {

	return(((FilePtr)file)->writeLong(value));
}

//-----------------------------------------------------------------------------

long ablFileWriteStringCB (void* file, const char* buffer) {

	return(((FilePtr)file)->writeString(buffer));
}

//*****************************************************************************

void ablDebuggerPrintCallback (const char* s) {

	//ABLDebuggerOut->print(s);
	char msg[1024];
	sprintf(msg, "%s\n", s);
	SPEW((0,msg));
}

//*****************************************************************************

void ablDebugPrintCallback (const char* s) {

	DEBUGWINS_print(s, 0);
}

//*****************************************************************************

void ablSeedRandom (unsigned long seed) {

	gos_srand(seed);
}

//*****************************************************************************

void ablFatalCallback (long code, const char* s) {

	// ABL_Fatal never returns: end here with the script's own message.
	gos_FatalExit(s);
}

//*****************************************************************************


void ablEndlessStateCallback (UserFile* log) {

	if (!CurWarrior || !CurWarrior->getVehicle())	// a mission script
		return;

	char s[256];
	sprintf(s, "Mover = %s (%ld)", CurWarrior->getVehicle()->getName(), CurWarrior->getVehicle()->getPartId());
	log->write(s);
	sprintf(s, "     Status = %d", CurWarrior->getVehicle()->getStatus());
	log->write(s);
	sprintf(s, "     NumWeapons = %d", CurWarrior->getVehicle()->numWeapons);
	log->write(s);
	sprintf(s, "     NumFunctionalWeapons = %d", CurWarrior->getVehicle()->numFunctionalWeapons);
	log->write(s);
	sprintf(s, "     TacOrder = ");
	CurWarrior->getCurTacOrder()->debugString(CurWarrior, &s[16]);
	log->write(s);
	log->write(" ");
	if (LastCoreAttackTarget) {
		snprintf(s,sizeof(s), "Target = %s (%ld)", LastCoreAttackTarget->getName(), LastCoreAttackTarget->getPartId());
		log->write(s);
		glm::vec3 pos;
		pos = LastCoreAttackTarget->getPosition();
		sprintf(s, "Target Position = (%.3f, %.3f, %.3f) [%d, %d]",
			pos.x, pos.y, pos.z,
			LastCoreAttackTarget->cellPositionRow,
			LastCoreAttackTarget->cellPositionCol);
		log->write(s);
		sprintf(s, "     Status = %d", LastCoreAttackTarget->getStatus());
		log->write(s);
		if (LastCoreAttackTarget->isMover()) {
			MoverPtr mover = (MoverPtr)LastCoreAttackTarget;
			sprintf(s, "     NumWeapons = %d", mover->numWeapons);
			log->write(s);
			sprintf(s, "     NumFunctionalWeapons = %d", mover->numFunctionalWeapons);
			log->write(s);
			sprintf(s, "     TacOrder = ");
			mover->getPilot()->getCurTacOrder()->debugString(CurWarrior, &s[16]);
			log->write(s);
		}
		}
	else {
		sprintf(s, "Target = NULL");
		log->write(s);
	}
}

//*****************************************************************************

void initABL (void) {

	missionBrainLibrary.reset();	// the next mission decides its own
	ABLi_init(ABL_RUNTIME_STACK_SIZE,
			  ABL_MAX_CODE_BUFFER_SIZE,
			  ABL_MAX_REGISTERED_MODULES,
			  ABL_MAX_STATIC_VARIABLES,
			  ablMallocCallback,
			  ablMallocCallback,
			  ablMallocCallback,
			  ablMallocCallback,
			  ablFreeCallback,
			  ablFreeCallback,
			  ablFreeCallback,
			  ablFreeCallback,
			  ablFileCreateCB,
			  ablFileOpenCB,
			  ablFileCloseCB,
			  ablFileEofCB,
			  ablFileReadCB,
			  ablFileReadIntCB,
			  ablFileReadLongCB,
			  ablFileReadStringCB,
			  ablFileReadLineExCB,
			  ablFileWriteCB,
			  ablFileWriteByteCB,
			  ablFileWriteIntCB,
			  ablFileWriteLongCB,
			  ablFileWriteStringCB,
			  ablDebuggerPrintCallback,
			  ablFatalCallback,
			  true,
			  false);

	char userDir[1024] = {0};
	if (gos_GetUserDataDirectory(userDir, sizeof(userDir)))
	{
		// a path throws on a name Windows cannot convert: no script logs then
		try
		{
			ABLi_setScriptLogFolder(std::filesystem::path(userDir) / "script-logs");
		}
		catch (const std::system_error &)
		{
			ABLi_setScriptLogFolder({});
		}
	}

	ABLi_setDebugPrintCallback(ablDebugPrintCallback);
	ABLi_setRandomCallbacks(ablSeedRandom, RandomNumber);
	ABLi_setEndlessStateCallback(ablEndlessStateCallback);

	ABLi_addFunction("getid", false, NULL, "i", execGetId);
	ABLi_addFunction("gettime", false, NULL, "r", execGetTime);
	ABLi_addFunction("gettimeleft", false, NULL, "r", execGetTimeLeft);
	ABLi_addFunction("selectobject", false, "i", "i", execSelectObject);
	//ABLi_addFunction("selectunit", false, "i", "i", execSelectUnit);
	ABLi_addFunction("selectwarrior", false, "i", "i", execSelectWarrior);
	ABLi_addFunction("getwarriorstatus", false, "i", "i", execGetWarriorStatus);
	ABLi_addFunction("getcontacts", false, "Iii", "i", execGetContacts);
	ABLi_addFunction("getenemycount", false, "i", "i", execGetEnemyCount);
	ABLi_addFunction("selectcontact", false, "ii", "i", execSelectContact);
	ABLi_addFunction("getcontactid", false, NULL, "i", execGetContactId);
	ABLi_addFunction("iscontact", false, "iii", "i", execIsContact);
	ABLi_addFunction("getcontactstatus", false, "I", "i", execGetContactStatus);
	ABLi_addFunction("getcontactrelativeposition", false, "rr", "i", execGetContactRelativePosition);
	ABLi_addFunction("settarget", false, "ii", NULL, execSetTarget);
	ABLi_addFunction("gettarget", false, "i", "i", execGetTarget);
	ABLi_addFunction("getweaponsready", false, "Ii", "i", execGetWeaponsReady);
	ABLi_addFunction("getweaponslocked", false, "Ii", "i", execGetWeaponsLocked);
	ABLi_addFunction("getweaponsinrange", false, "Ii", "i", execGetWeaponsInRange);
	ABLi_addFunction("getweaponshots", false, "i", "i", execGetWeaponShots);
	ABLi_addFunction("getweaponranges", false, "iR", NULL, execGetWeaponRanges);
	ABLi_addFunction("getobjectposition", false, "iR", NULL, execGetObjectPosition);
	ABLi_addFunction("getintegermemory", false, "i", "i", execGetIntegerMemory);
	ABLi_addFunction("getrealmemory", false, "i", "r", execGetRealMemory);
	ABLi_addFunction("getalarmtriggers", false, "I", "i", execGetAlarmTriggers);
	ABLi_addFunction("getchallenger", false, "i", "i", execGetChallenger);
	ABLi_addFunction("gettimewithoutorders", false, NULL, "r", execGetTimeWithoutOrders);
	ABLi_addFunction("getfireranges", false, "R", NULL, execGetFireRanges);
	ABLi_addFunction("getattackers", false, "Ir", "i", execGetAttackers);
	ABLi_addFunction("getattackerinfo", false, "i", "r", execGetAttackerInfo);
	ABLi_addFunction("setchallenger", false, "ii", "i", execSetChallenger);
	ABLi_addFunction("setintegermemory", false, "ii", NULL, execSetIntegerMemory);
	ABLi_addFunction("setrealmemory", false, "ir", NULL, execSetRealMemory);
	ABLi_addFunction("hasmovegoal", false, NULL, "b", execHasMoveGoal);
	ABLi_addFunction("hasmovepath", false, NULL, "b", execHasMovePath);
	// three arguments, as execSortWeapons pops (no script calls it)
	ABLi_addFunction("sortweapons", false, "Iii", "i", execSortWeapons);
	ABLi_addFunction("getvisualrange", false, "i", "r", execGetVisualRange);
	ABLi_addFunction("getunitmates", false, "iI", "i", execGetUnitMates);
	ABLi_addFunction("gettacorder", false, "irI", "i", execGetTacOrder);
	ABLi_addFunction("getlasttacorder", false, "irI", "i", execGetLastTacOrder);
	ABLi_addFunction("getobjects", false, "iI", "i", execGetObjects);
	ABLi_addFunction("orderwait", false, "rb", "i", execOrderWait);
	ABLi_addFunction("ordermoveto", false, "Rb", "i", execOrderMoveTo);
	ABLi_addFunction("ordermovetoobject", false, "ib", "i", execOrderMoveToObject);
	ABLi_addFunction("ordermovetocontact", false, "b", "i", execOrderMoveToContact);
	ABLi_addFunction("orderpowerdown", false, NULL, "i", execOrderPowerDown);
	ABLi_addFunction("orderpowerup", false, NULL, "i", execOrderPowerUp);
	ABLi_addFunction("orderattackobject", false, "iiiib", "i", execOrderAttackObject);
	ABLi_addFunction("orderattackcontact", false, "iiib", "i", execOrderAttackContact);
	ABLi_addFunction("orderwithdraw", false, NULL, "i", execOrderWithdraw);
	ABLi_addFunction("objectinwithdrawal", false, "i", "i", execObjectInWithdrawal);
	ABLi_addFunction("damageobject", false, "iiirirr", "i", execDamageObject);
	ABLi_addFunction("setattackradius", false, "r", "r", execSetAttackRadius);
	ABLi_addFunction("objectchangesides", false, "ii", NULL, execObjectChangeSides);
	ABLi_addFunction("distancetoobject", false, "ii", "r", execDistanceToObject);
	ABLi_addFunction("distancetoposition", false, "iR", "r", execDistanceToPosition);
	ABLi_addFunction("objectsuicide", false, "i", NULL, execObjectSuicide);
	ABLi_addFunction("setobjecthidden", false, "ib", NULL, execSetObjectHidden);
	ABLi_addFunction("setobjectlift", false, "iri", nullptr, execSetObjectLift);
	ABLi_addFunction("objectcreate", false, "i", "i", execObjectCreate);
	ABLi_addFunction("objectexists", false, "i", "i", execObjectExists);
	ABLi_addFunction("objectstatus", false, "i", "i", execObjectStatus);
	ABLi_addFunction("objectstatuscount", false, "iI", NULL, execObjectStatusCount);
	ABLi_addFunction("objectvisible", false, "ii", "i", execObjectVisible);
	ABLi_addFunction("objectside", false, "i", "i", execObjectTeam);
	ABLi_addFunction("objectcommander", false, "i", "i", execObjectCommander);
	ABLi_addFunction("objectclass", false, "i", "i", execObjectClass);
	ABLi_addFunction("settimer", false, "i*", "i", execSetTimer);
	ABLi_addFunction("checktimer", false, "i", "r", execCheckTimer);
	ABLi_addFunction("endtimer", false, "i", NULL, execEndTimer);
//	ABLi_addFunction("setobjectivetimer", false, "i*", "i", execSetObjectiveTimer);
//	ABLi_addFunction("checkobjectivetimer", false, "i", "r", execCheckObjectiveTimer);
	ABLi_addFunction("setobjectivestatus", false, "ii", "i", execSetObjectiveStatus);
	ABLi_addFunction("checkobjectivestatus", false, "i", "i", execCheckObjectiveStatus);
//	setobjectivetype / checkobjectivetype: registered with the Omnitech commands below
	ABLi_addFunction("playdigitalmusic", false, "i", "i", execPlayDigitalMusic);
	ABLi_addFunction("stopmusic", false, NULL, "i", execStopMusic);
	ABLi_addFunction("playsoundeffect", false, "i", "i", execPlaySoundEffect);
	ABLi_addFunction("playvideo", false, "C", "i", execPlayVideo);
	ABLi_addFunction("setradio", false, "ib", "i", execSetRadio);
	ABLi_addFunction("playspeech", false, "ii", "i", execPlaySpeech);
	ABLi_addFunction("playbetty", false, "i", "i", execPlayBetty);
	ABLi_addFunction("setobjectactive", false, "ib", "i", execSetObjectActive);
	ABLi_addFunction("objecttypeid", false, "i", "i", execObjectTypeID);
	ABLi_addFunction("getterrainobjectpartid", false, "ii", "i", execGetTerrainObjectPartID);
	ABLi_addFunction("objectremove", false, "i", "i", execObjectRemove);
	ABLi_addFunction("inarea", false, "iRri", "b", execInArea);
	ABLi_addFunction("createinfantry", false, "iiRi", "i", execCreateInfantry);
	ABLi_addFunction("getsensorsworking", false, "i", "i", execGetSensorsWorking);
	ABLi_addFunction("getcurrentbrvalue", false, "i", "i", execGetCurrentBRValue);
	ABLi_addFunction("setcurrentbrvalue", false, "ii", NULL, execSetCurrentBRValue);
	ABLi_addFunction("getarmorpts", false, "i", "i", execGetArmorPts);
	ABLi_addFunction("getmaxarmor", false, "i", "i", execGetMaxArmor);
	ABLi_addFunction("getpilotid", false, "i", "i", execGetPilotID);
	ABLi_addFunction("getpilotwounds", false, "i", "r", execGetPilotWounds);
	ABLi_addFunction("setpilotwounds", false, "ii", NULL, execSetPilotWounds);
	ABLi_addFunction("getobjectactive", false, "i", "i", execGetObjectActive);
	ABLi_addFunction("getobjectdamage", false, "i", "i", execGetObjectDamage);
	ABLi_addFunction("getobjectdmgpts", false, "i", "i", execGetObjectDmgPts);
	ABLi_addFunction("getobjectmaxdmg", false, "i", "i", execGetObjectMaxDmg);
	ABLi_addFunction("setobjectdamage", false, "ii", "i", execSetObjectDamage);
	ABLi_addFunction("getglobalvalue", false, "i", "r", execGetGlobalValue);
	ABLi_addFunction("setglobalvalue", false, "i*", NULL, execSetGlobalValue);
	ABLi_addFunction("setobjectivepos", false, "i***", NULL, execSetObjectivePos);
	ABLi_addFunction("setsensorrange", false, "ir", NULL, execSetSensorRange);
	ABLi_addFunction("settonnage", false, "ir", NULL, execSetTonnage);
	ABLi_addFunction("setexplosiondamage", false, "ir", NULL, execSetExplosionDamage);
	ABLi_addFunction("setexplosionradius", false, "ir", NULL, execSetExplosionRadius);
	ABLi_addFunction("setsalvage", false, "iii", "b", execSetSalvage);
	ABLi_addFunction("setsalvagestatus", false, "ib", "b", execSetSalvageStatus);
	ABLi_addFunction("setanimation", false, "iii", NULL, execSetAnimation);
	ABLi_addFunction("setrevealed", false, "i*R", NULL, execSetRevealed);
	ABLi_addFunction("getsalvage", false, "iiII", NULL, execGetSalvage);
	ABLi_addFunction("orderrefit", false, "ii", NULL, execOrderRefit);
	ABLi_addFunction("setcaptured", false, "i", NULL, execSetCaptured);
	ABLi_addFunction("ordercapture", false, "ii", NULL, execOrderCapture);
	ABLi_addFunction("setcapturable", false, "ib", NULL, execSetCapturable);
	ABLi_addFunction("iscaptured", false, "i", "i", execIsCaptured);
	ABLi_addFunction("iscapturable", false, "ii", "b", execIsCapturable);
	ABLi_addFunction("wasevercapturable", false, "i", "b", execWasEverCapturable);
	ABLi_addFunction("setbuildingname", false, "ii", NULL, execSetBuildingName);
	ABLi_addFunction("callstrike", false, "iirrrb", NULL, execCallStrike);
	ABLi_addFunction("callstrikeex", false, "iirrrbr", NULL, execCallStrikeEx);
	ABLi_addFunction("orderloadelementals", false, "i", NULL, execOrderLoadElementals);
	ABLi_addFunction("orderdeployelementals", false, "i", NULL, execOrderDeployElementals);
	ABLi_addFunction("addprisoner", false, "ii", "i", execAddPrisoner);
	ABLi_addFunction("lockgateopen", false, "i", NULL, execLockGateOpen);
	ABLi_addFunction("lockgateclosed", false, "i", NULL, execLockGateClosed);
	ABLi_addFunction("releasegatelock", false, "i", NULL, execReleaseGateLock);
	ABLi_addFunction("isgateopen", false, "i", "b", execIsGateOpen);
	ABLi_addFunction("getrelativepositiontopoint", false, "RrriR", NULL, execGetRelativePositionToPoint);
	ABLi_addFunction("getrelativepositiontoobject", false, "irriR", NULL, execGetRelativePositionToObject);
	ABLi_addFunction("getunitstatus", false, "i", "r", execGetUnitStatus);
	ABLi_addFunction("repair", false, "ir", NULL, execRepair);
	ABLi_addFunction("getfixed", false, "iii", "i", execGetFixed);
	ABLi_addFunction("getrepairstate", false, "i", "i", execGetRepairState);
	ABLi_addFunction("isteamtargeting", false, "iii", "b", execIsTeamTargeting);
	ABLi_addFunction("isteamcapturing", false, "iii", "b", execIsTeamCapturing);
	ABLi_addFunction("sendmessage", false, "ii", NULL, execSendMessage);
	ABLi_addFunction("getmessage", false, "i", "i", execGetMessage);
	ABLi_addFunction("gethometeam", false, NULL, "i", execGetHomeTeam);
//	ABLi_addFunction("getstrikes", false, "ii", "i", execGetStrikes);
//	ABLi_addFunction("setstrikes", false, "iii", NULL, execSetStrikes);
//	ABLi_addFunction("addstrikes", false, "iii", NULL, execAddStrikes);
	ABLi_addFunction("isserver", false, NULL, "b", execIsServer);
	ABLi_addFunction("calcpartid", false, "iiii", "i", execCalcPartID);
	ABLi_addFunction("setdebugstring", false, "iiC", NULL, execSetDebugString);
	ABLi_addFunction("tdebugstring", false, "C", nullptr, execTDebugString);
	ABLi_addFunction("break", false, NULL, NULL, execBreak);
	ABLi_addFunction("pathexists", false, "iiiii", "i", execPathExists);
	ABLi_addFunction("convertcoords", false, "iRI", "i", execConvertCoords);
	ABLi_addFunction("newmoveto", true, "Ri", "i", execCoreMoveTo);
	ABLi_addFunction("newmovetoobject", true, "ii", "i", execCoreMoveToObject);
	// newpower: stock (boolean) or wolfman-MC2X (part id, boolean)
	ABLi_addFunction("newpower", true, "?|b", "i", execNewPower);
	// wolfman-MC2X commands its shipped missions call
	ABLi_addFunction("teleporttopoint", false, "iR", NULL, execTeleportToPoint);
	ABLi_addFunction("setpartid", false, "ii", NULL, execSetPartId);
	ABLi_addFunction("setunitforcegroup", false, "ii", NULL, execSetUnitForceGroup);
	ABLi_addFunction("getcampaignglobalvar", false, "i", "i", execGetCampaignGlobalVar);
	ABLi_addFunction("setcampaignglobalvar", false, "ii", NULL, execSetCampaignGlobalVar);
	ABLi_addFunction("togglerepairtruck", false, NULL, NULL, execToggleRepairTruck);
	ABLi_addFunction("toggleartillerypiece", false, NULL, NULL, execToggleArtilleryPiece);
	ABLi_addFunction("toggledeployer", false, NULL, NULL, execToggleDeployer);
	ABLi_addFunction("setdeployerenabled", false, "b", NULL, execSetDeployerEnabled);
	ABLi_addFunction("autoscan", false, NULL, "b", execAutoScan);
	ABLi_addFunction("automedicalwithinradius", false, "i*", NULL, execAutoMedicalWithinRadius);
	ABLi_addFunction("newattack", true, "ii", "i", execCoreAttack);
	ABLi_addFunction("newcapture", true, "ii", "i", execCoreCapture);
	ABLi_addFunction("newscan", true, "ii", "i", execCoreScan);
	ABLi_addFunction("newcontrol", true, "ii", "i", execCoreControl);
	ABLi_addFunction("coremoveto", true, "Ri", "i", execCoreMoveTo);
	ABLi_addFunction("coremovetoobject", true, "ii", "i", execCoreMoveToObject);
	ABLi_addFunction("corepower", true, "b", "i", execCorePower);
	ABLi_addFunction("coreattack", true, "ii", "i", execCoreAttack);
	ABLi_addFunction("corecapture", true, "ii", "i", execCoreCapture);
	ABLi_addFunction("corescan", true, "ii", "i", execCoreScan);
	ABLi_addFunction("corecontrol", true, "ii", "i", execCoreControl);
	ABLi_addFunction("coreeject", true, NULL, "i", execCoreEject);
	ABLi_addFunction("setpilotstate", false, "i", "i", execSetPilotState);
	ABLi_addFunction("getpilotstate", false, NULL, "i", execGetPilotState);
	ABLi_addFunction("getnextpilotevent", false, "I", "i", execGetNextPilotEvent);
	ABLi_addFunction("settargetpriority", false, "iiiii", "i", execSetTargetPriority);
	ABLi_addFunction("setdebugwindow", false, "ii", "i", execSetDebugWindow);
	
	ABLi_addFunction("setmoviemode", false, NULL, NULL, execSetMovieMode);
	ABLi_addFunction("endmoviemode", false, NULL, NULL, execEndMovieMode);
	ABLi_addFunction("fadetocolor", false, "ir", NULL, execFadeToColor);
	ABLi_addFunction("forcemovieend", false, NULL, "i", execForceMovieEnd);
	
	ABLi_addFunction("getcameraposition", false, "R", NULL, execGetCameraPosition);
	ABLi_addFunction("setcameraposition", false, "R", NULL, execSetCameraPosition);
	ABLi_addFunction("setcameragoalposition", false, "Rr", NULL, execSetCameraGoalPosition);
	ABLi_addFunction("getcameragoalposition", false, "R", NULL, execGetCameraGoalPosition);
	ABLi_addFunction("getcamerarotation", false, "R", NULL, execGetCameraRotation);
	ABLi_addFunction("setcamerarotation", false, "R", NULL, execSetCameraRotation);
	ABLi_addFunction("setcameragoalrotation", false, "Rr", NULL, execSetCameraGoalRotation);
	ABLi_addFunction("getcameragoalrotation", false, "R", NULL, execGetCameraGoalRotation);
	ABLi_addFunction("getcamerazoom", false, NULL, "r", execGetCameraZoom);
	ABLi_addFunction("setcamerazoom", false, "r", NULL, execSetCameraZoom);
	ABLi_addFunction("getcameragoalzoom", false, NULL, "r", execGetCameraGoalZoom);
	ABLi_addFunction("setcameragoalzoom", false, "rr", NULL, execSetCameraGoalZoom);
	ABLi_addFunction("setcameravelocity", false, "R", NULL, execSetCameraVelocity);
	ABLi_addFunction("getcameravelocity", false, "R", NULL, execGetCameraVelocity);
	ABLi_addFunction("setcameragoalvelocity", false, "Rr", NULL, execSetCameraGoalVelocity);
	ABLi_addFunction("getcameragoalvelocity", false, "R", NULL, execGetCameraGoalVelocity);
	ABLi_addFunction("setcameralookobject", false, "i", NULL, execSetCameraLookObject);
	ABLi_addFunction("getcameralookobject", false, NULL, "i", execGetCameraLookObject);
	ABLi_addFunction("getcameraframelength", false, NULL, "r", execGetCameraFrameLength);
	
	ABLi_addFunction("getmissionwon", false, NULL, "b", execGetMissionWon);
	ABLi_addFunction("getmissionlost", false, NULL, "b", execGetMissionLost);
	ABLi_addFunction("getobjectivesuccess", false, NULL, "b", execGetObjectiveSuccess);
	ABLi_addFunction("getobjectivefailed", false, NULL, "b", execGetObjectiveFailed);
	ABLi_addFunction("getenemydestroyed", false, NULL, "b", execGetEnemyDestroyed);
	ABLi_addFunction("getfriendlydestroyed", false, NULL, "b", execGetFriendlyDestroyed);
	ABLi_addFunction("getplayerincombat", false, NULL, "b", execPlayerInCombat);
	ABLi_addFunction("getsensorsactive", false, NULL, "b", execGetSensorsActive);
	ABLi_addFunction("getcurrentmusicid", false, NULL, "i", execGetCurrentMusicId);
	ABLi_addFunction("getmissiontune", false, NULL, "i", execGetMissionTuneId);
	
	ABLi_addFunction("requesthelp", false, "iRrRri", "r", execRequestHelp);
	ABLi_addFunction("requesttarget", false, "Rr", "i", execRequestTarget);
	ABLi_addFunction("requestshelter", false, "*", "i", execRequestShelter);
	ABLi_addFunction("mcprint", false, "?", NULL, execMCPrint);

	ABLi_addFunction("getmissionstatus", false, NULL, "i", execGetMissionStatus);
	ABLi_addFunction("addtriggerarea", false, "iiiiii", "i", execAddTriggerArea);
	ABLi_addFunction("istriggerareahit", false, "i", "b", execIsTriggerAreaHit);
	ABLi_addFunction("resettriggerarea", false, "i", NULL, execResetTriggerArea);
	ABLi_addFunction("removetriggerarea", false, "i", NULL, execRemoveTriggerArea);
	ABLi_addFunction("getweapons", false, "Ii", "i", execGetWeapons);
	ABLi_addFunction("setmovearea", false, "Rr", NULL, execSetMoveArea);
	ABLi_addFunction("getweaponsstatus", false, "I", "i", execGetWeaponsStatus);
	ABLi_addFunction("cleartacorder", false, NULL, NULL, execClearTacOrder);
	ABLi_addFunction("playwave", false, "Ci", "i", execPlayWave);
	ABLi_addFunction("objectteam", false, "i", "i", execObjectTeam);
	ABLi_addFunction("setwillhelp", false, "b", "b", execSetWillHelp);
	ABLi_addFunction("getlastscan", false, NULL, "i", execGetLastScan);
	ABLi_addFunction("getmapinfo", false, "I", NULL, execGetMapInfo);
	
	ABLi_addFunction("getgeneralalarm", false, NULL, "i", execGetGeneralAlarm);
	ABLi_addFunction("setgeneralalarm", false, "i", NULL, execSetGeneralAlarm);

	ABLi_addFunction("isoffmap", false, "R", "b", execIsOffMap);
	ABLi_addFunction("setgoalplanning", false, "b", "b", execSetGoalPlanning);

	ABLi_addFunction("seteject", false, "b", "b", execSetEject);
	ABLi_addFunction("setkeepmoving", false, "b", "b", execSetKeepMoving);

	//Tutorial Functions
	ABLi_addFunction("animationcallout", false, "ibbri", "b", execAnimationCallout);
	ABLi_addFunction("tutorialtext", false, "i", NULL, execTutorialText);
	ABLi_addFunction("guiisaoe", false, NULL, "b", execGUIIsAOEStyle);
	ABLi_addFunction("logisticsscreenid", false, NULL, "i", execLogisticsScreenId);
	ABLi_addFunction("logisticsanimationcallout", false, "ibri", "b", execLogisticsAnimationCallout);
	ABLi_addFunction("logisticsincallout", false, NULL, "b", execLogisticsInCallout);
	ABLi_addFunction("isplayingvoiceover", false, NULL, "b", execIsPlayingVoiceOver);
	ABLi_addFunction("getlogisticstime", false, NULL, "r", execGetLogisticsTime);
	ABLi_addFunction("stopvoiceover", false, NULL, NULL, execStopVoiceOver);
	ABLi_addFunction("incallout", false, NULL, "b", execInCallout);
	ABLi_addFunction("setinvulnerable", false, "b", NULL, execSetInvulnerable);
	ABLi_addFunction("freezegui", false, "b", NULL, execFreezeGUI);

	// MechCommander Omnitech commands used by its base brains
	ABLi_addFunction("gettargetrelativeposition", false, "irr", "i", execGetTargetRelativePosition);
	ABLi_addFunction("getrelativepositiontotarget", false, "iriR", NULL, execGetRelativePositionToTarget);
	ABLi_addFunction("newdistancetoposition", false, "iR", "r", execNewDistanceToPosition);
	ABLi_addFunction("numenemieswithinradius", false, "i*", "i", execNumEnemiesWithinRadius);
	ABLi_addFunction("needsrefit", false, NULL, "b", execNeedsRefit);
	ABLi_addFunction("isrefit", false, NULL, "b", execIsRefit);
	ABLi_addFunction("hasorderfromplayer", false, NULL, "b", execHasOrderFromPlayer);
	ABLi_addFunction("isselected", false, NULL, "b", execIsSelected);
	ABLi_addFunction("scanareacapture", false, "*", "i", execScanAreaCapture);
	ABLi_addFunction("scanarearepair", false, "*", "i", execScanAreaRepair);
	ABLi_addFunction("autorepairwithinradius", false, "i*", NULL, execAutoRepairWithinRadius);
	ABLi_addFunction("addmovertoplayer", false, "iii", NULL, execAddMoverToPlayer);
	ABLi_addFunction("removemoverfromplayer", false, "i", NULL, execRemoveMoverFromPlayer);
	ABLi_addFunction("setbrain", false, "iC", NULL, execSetBrain);
	ABLi_addFunction("settextmsg", false, "iCi", NULL, execSetTextMsg);
	ABLi_addFunction("setlargemsg", false, "iCi", NULL, execSetTextMsg);
	ABLi_addFunction("hirepilot", false, "C", NULL, execHirePilot);
	ABLi_addFunction("addnewpilottoplayer", false, "iCC", NULL, execAddNewPilotToPlayer);
	ABLi_addFunction("addresourcepoints", false, "i", NULL, execAddResourcePoints);
	ABLi_addFunction("addmoney", false, "i", NULL, execAddMoney);
	ABLi_addFunction("setsalvagecraftenabled", false, "b", NULL, execSetSalvageCraftEnabled);
	ABLi_addFunction("togglesalvagecraft", false, NULL, NULL, execToggleSalvageCraft);
	ABLi_addFunction("settxtbuildingname", false, "iC", NULL, execSetTxtBuildingName);
	ABLi_addFunction("setfixedbuildingrp", false, "ii", NULL, execSetFixedBuildingRP);
	ABLi_addFunction("damagemecharmor", false, "i", NULL, execDamageMechArmor);
	ABLi_addFunction("destroymechbodylocation", false, "ii", NULL, execDestroyMechBodyLocation);
	ABLi_addFunction("setmechgesture", false, "ii", NULL, execSetMechGesture);
	ABLi_addFunction("setobjectivetype", false, "ii", "i", execSetObjectiveType);
	ABLi_addFunction("checkobjectivetype", false, "i", "i", execCheckObjectiveType);
	ABLi_addFunction("getcameraaltitude", false, nullptr, "r", execGetCameraAltitude);
	ABLi_addFunction("isvr", false, nullptr, "b", execIsVR);
	ABLi_addFunction("setcinematiccamera", false, "b", nullptr, execSetCinematicCamera);
	ABLi_addFunction("getcamerayaw", false, "RR", "r", execGetCameraYaw);
	ABLi_addFunction("holdaction", false, "b", nullptr, execHoldAction);
	ABLi_addFunction("endmovienow", false, nullptr, nullptr, execEndMovieNow);
	ABLi_addFunction("quickfade", false, "ir", nullptr, execQuickFade);
	ABLi_addFunction("getcuttime", false, nullptr, "r", execGetCutTime);
	ABLi_addFunction("setcutview", false, "b", nullptr, execSetCutView);
	ABLi_addFunction("getobjectivesstatus", false, nullptr, "i", execGetObjectivesStatus);
	ABLi_addFunction("settrainspeed", false, "i*", nullptr, execSetTrainSpeed);
	ABLi_addFunction("gettrainspeed", false, "i", "r", execGetTrainSpeed);
	ABLi_addFunction("gettraincarsalive", false, "i", "i", execGetTrainCarsAlive);

	//static long Godzilla = 120;
	//static long GodzillaList[5] = {10, 20, 30, 40, 50};
	//ABLi_registerInteger("godzilla", &Godzilla);
	//ABLi_registerInteger("godzillalist", &GodzillaList, 5);
}

//*****************************************************************************

void closeABL (void) {

	ABLi_close();
}

//*****************************************************************************


