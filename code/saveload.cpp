//******************************************************************************************
//	saveload.cpp - This file contains the mission Save Load class code
//		Missions are what scenarios were in MechCommander 1.
//
//	MechCommander 2
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//----------------------------------------------------------------------------------
// Include Files
#ifndef MCLIB_H
#include"mclib.h"
#endif

#include"mc2xart.h"

#ifndef MISSION_H
#include"mission.h"
#endif

#ifndef MOVEMGR_H
#include"movemgr.h"
#endif

#ifndef GAMESOUND_H
#include"gamesound.h"
#endif

#ifndef SOUNDS_H
#include"sounds.h"
#endif

#ifndef COLLSN_H
#include"collsn.h"
#endif

#ifndef CMPONENT_H
#include"cmponent.h"
#endif

#ifndef OBJMGR_H
#include"objmgr.h"
#endif

#ifndef MOVER_H
#include"mover.h"
#endif

#ifndef MECH_H
#include"mech.h"
#endif

#ifndef GVEHICL_H
#include"gvehicl.h"
#endif

#ifndef CONTACT_H
#include"contact.h"
#endif

#ifndef TEAM_H
#include"team.h"
#endif

#ifndef COMNDR_H
#include"comndr.h"
#endif

#ifndef GROUP_H
#include"group.h"
#endif

#ifndef GAMECAM_H
#include"gamecam.h"
#endif

#ifndef MULTPLYR_H
#include"multplyr.h"
#endif

#ifndef WEAPONFX_H
#include"weaponfx.h"
#endif

#ifndef WEATHER_H
#include"weather.h"
#endif

#ifndef GATE_H
#include"gate.h"
#endif

#ifndef LOGISTICSDATA_H
#include"logisticsdata.h"
#endif

#ifndef LOGISTICSPILOT_H
#include"logisticspilot.h"
#endif

#ifndef GAMELOG_H
#include"gamelog.h"
#endif

#ifndef CELLIP_H
#include"cellip.h"
#endif

#ifndef LOADSCREEN_H
#include"loadscreen.h"
#endif

#include "../resource.h"
#include<gameos.hpp>
#include"mc2xunits.h"
#include"mission_script_files.h"
#include"brain_library.h"
#include"game_rules_save.h"
#include"gamesystem.h"
#include"movesavebounds.h"
#include"savecheck.h"
#include"statelog.h"
#include"benchdirector.h"
#include"utils/mc2log.h"
#include"train.h"
#include<algorithm>
#include<optional>
#include<vector>
#ifndef LINUX_BUILD
#include<ddraw.h>
#else
struct DDSURFACEDESC2 {
};
#endif

//----------------------------------------------------------------------------------------------------
// Globals
extern float loadProgress;

void MouseTimerInit();
void MouseTimerKill();
void ProgressTimer(	RECT& WinRect,DDSURFACEDESC2& mouseSurfaceDesc );

extern volatile bool mc2IsInDisplayBackBuffer;
extern volatile bool mc2UseAsyncMouse;
extern volatile bool mc2IsInMouseTimer;
extern void (*AsynFunc)(RECT& WinRect,DDSURFACEDESC2& mouseSurfaceDesc );

#define USE_ABL_LOAD

void initABL (void);
void closeABL (void);



extern bool CantTouchThis;
extern bool invulnerableON;
extern bool GeneralAlarm;
extern bool neverEndingStory;
extern GameObjectPtr DebugGameObject[];
extern bool force64MB;			   
extern bool force32Mb;			   
extern float InfluenceRadius;	   
extern float InfluenceTime;		   

extern long GameVisibleVertices;

void GetBlockedDoorCells (int moveLevel, int door, char* openCells);
void PlaceStationaryMovers (MoveMap* map);
void PlaceMovers (void);

extern GameObjectFootPrint* tempSpecialAreaFootPrints;
extern long tempNumSpecialAreas;
extern GameLog* CombatLog;

bool IsGateDisabled (int objectWID);
bool IsGateOpen (int objectWID);

DWORD elfHash (char *name);

extern char versionStamp[];
//----------------------------------------------------------------------------------------------------
// Save.
void Part::Save (FitIniFilePtr file, long partNum)
{
	char partId[1024];
	sprintf(partId,"Part%d", (int)partNum+1);

	file->writeBlock(partId);

	file->writeIdLong("ObjectWID",objectWID);
	file->writeIdULong("ObjectNumber", objNumber);
	file->writeIdULong("BaseColor",baseColor);
	file->writeIdULong("HighlightColor1",highlightColor1);
	file->writeIdULong("HighlightColor2",highlightColor2);
	file->writeIdLong("Active",active);
	file->writeIdLong("Exists",exists);
	file->writeIdBoolean("Destroyed",destroyed);
	file->writeIdFloat("PositionX",position.x);
	file->writeIdFloat("PositionY",position.y);
	file->writeIdFloat("PositionZ",position.z);
	file->writeIdFloat("Velocity",velocity);
	file->writeIdFloat("Rotation",rotation);
	file->writeIdLong("GestureId",gestureId);
	file->writeIdChar("Alignment",alignment);
	file->writeIdChar("TeamId",teamId);
	file->writeIdLong("CommanderId",commanderID);
	file->writeIdLong("SquadId",squadId);
	file->writeIdChar("MyIcon",myIcon);
	file->writeIdULong("ControlType",controlType);
	file->writeIdULong("ControlDataType",controlDataType);
	file->writeIdString("ObjectProfile",profileName);
	file->writeIdULong("Pilot",pilot);
	file->writeIdBoolean("Captureable",captureable);
	file->writeIdULong("VariantNum",variantNum);
}

// What the scripts have set and done that the records below do not hold.
// The random numbers' state is in neither, on purpose: a loaded battle rolls
// new ones ("Kept as shipped", planning/PROGRESS.md).
static mc2::save::ScriptState currentScriptState (void)
{
	mc2::save::ScriptState state;
	state.invulnerable = invulnerableON;
	const LogisticsData *campaign = LogisticsData::instance;
	state.salvageCraft = campaign->salvageCraftOverride;
	state.repairTruck = campaign->repairTruckOverride;
	state.artilleryPiece = campaign->artilleryPieceOverride;
	state.deployer = campaign->deployerOverride;
	state.generalAlarm = GeneralAlarm;
	for (long i = 0; i < MAX_GLOBAL_MISSION_VALUES; i++)
		if (globalMissionValues[i] != 0.0f)
			state.values.push_back({i, globalMissionValues[i]});
	for (long i = 0; i < ObjectManager->getNumMovers(); i++)
		if (ObjectManager->getMover(i)->salvaged)
			state.salvaged.push_back(ObjectManager->getMover(i)->getHandle());
	for (long i = 0; i < MAX_TIMERS; i++)
		if (timerManager->getTimer(i)->getCurrentTime() > 0.0f)
			state.timers.push_back({i, timerManager->getTimer(i)->getCurrentTime()});
	if (Mover::triggerAreaMgr)
		state.triggers = Mover::triggerAreaMgr->areas();
	state.ordersDone = ABLi_getOrdersDone();
	return state;
}

// The scripts' settings and timers, as the save has them.
static void applyScriptSettings (const mc2::save::ScriptState &state)
{
	invulnerableON = state.invulnerable;
	LogisticsData *campaign = LogisticsData::instance;
	campaign->salvageCraftOverride = state.salvageCraft;
	campaign->repairTruckOverride = state.repairTruck;
	campaign->artilleryPieceOverride = state.artilleryPiece;
	campaign->deployerOverride = state.deployer;
	if (state.generalAlarm)
	{
		GeneralAlarm = *state.generalAlarm;
		for (long i = 0; i < MAX_GLOBAL_MISSION_VALUES; i++)
			globalMissionValues[i] = 0.0f;
		for (const mc2::save::ScriptState::Value &value : state.values)
			if (value.number < MAX_GLOBAL_MISSION_VALUES)
				globalMissionValues[value.number] = value.value;
	}
	timerManager->init();
	for (const mc2::save::ScriptState::Timer &timer : state.timers)
		if (TimerPtr running = timerManager->getTimer(timer.number))
			running->setTimer(timer.left);
}

void Mission::save (const char *saveFileName)
{
	//Check for sufficient hard Drive space on drive game is running from
	char currentPath[1024];
	gos_GetCurrentPath( currentPath, 1023 );
	__int64 driveSpace = gos_GetDriveFreeSpace(currentPath);
	if (driveSpace < (5 * 1024 * 1024))
	{
		soundSystem->playDigitalSample(INVALID_GUI);
		return;
	}

	// wolfman-MC2X's airlift is not saved: its cargo goes down first
	mc2xunits::putDownAll();

	// nor are the paths not worked out yet: a unit waiting for one would
	// forget its order
	if (PathManager)
		PathManager->finishQueue();

	userInput->mouseOff();

	DWORD oldXLoc = LoadScreen::xProgressLoc;
	DWORD oldYLoc = LoadScreen::yProgressLoc;

	LoadScreen::xProgressLoc = 0;
	LoadScreen::yProgressLoc = 0;

	bool turnOffAsyncMouse = mc2UseAsyncMouse;
	if ( !mc2UseAsyncMouse )
		MouseTimerInit();
	mc2UseAsyncMouse = true;			
	AsynFunc = ProgressTimer;

	//Get the campaign name for the campaign we are currently playing.
	EString campaignName = LogisticsData::instance->getCampaignName();
	const char *cmpName = campaignName.Data();

	//Open the Save File.
	// Assume path is correct when we get here.
	PacketFile saveFile;
	long result = saveFile.create((char *)saveFileName);

	loadProgress = 1.0f;

	//A thousand packets ought to get it!!
	saveFile.reserve(20000);
	DWORD currentPacket = 0;

	saveFile.writePacket(currentPacket,(MemoryPtr)versionStamp,strlen(versionStamp)+1,STORAGE_TYPE_RAW);
	currentPacket++;

	saveFile.writePacket(currentPacket,(MemoryPtr)cmpName,strlen(cmpName)+1, STORAGE_TYPE_RAW);
	currentPacket++;

	loadProgress = 3.0f;

	//Mission Settings
	// Create a temp fit file and shove it into Packet 0.
	// COmpress the Wee-wee out of it!!
	char tmpString[2048];
	sprintf(tmpString,"%u",timeGetTime());

	FullPathFileName tmpName;
	tmpName.init(savePath,tmpString,".fti");

	FitIniFile tempFile;
	result = tempFile.create(tmpName);

	if (eye)
		eye->save( &tempFile );

	loadProgress = 5.0f;

	if (land)
		land->save( &tempFile );

	loadProgress = 25.0f;

	tempFile.writeBlock( "MissionSettings" );
	tempFile.writeIdString( "MissionName"						, missionFileName);
	tempFile.writeIdFloat( "TimeLimit"							, m_timeLimit );
	const long unspentPoints = missionInterface ? missionInterface->getControlGui()->supportCostPending() : 0;
	tempFile.writeIdLong( "ResourcePoints"						, LogisticsData::instance->getResourcePoints() + unspentPoints );
	tempFile.writeIdUChar( "scenarioTuneNum"					, missionTuneNum );
	tempFile.writeIdLong( "Music"								, soundSystem->getCurrentMusicId() );

	tempFile.writeIdLong("OperationId"							, operationId);
	tempFile.writeIdLong("MissionId"							, missionId);
	tempFile.writeIdLong("ABLScriptHandle"						, missionBrain->getRealId());
	tempFile.writeIdBoolean("Active"							, active);
	tempFile.writeIdFloat("ActualTime"							, actualTime);
	tempFile.writeIdFloat("RunningTime"							, runningTime);
	tempFile.writeIdFloat("ScenarioTime"						, scenarioTime);
	tempFile.writeIdFloat("HeldTime"							, heldTime);
	tempFile.writeIdFloat("DropZoneX"							, dropZone.x);
	tempFile.writeIdFloat("DropZoneY"							, dropZone.y);
	tempFile.writeIdFloat("DropZoneZ"							, dropZone.z);

	tempFile.writeBlock("Parts");
	tempFile.writeIdULong("NumParts",numParts);

	//Must save all of the part data.  Not sure if its ever used after INIT!  Better safe then sorry.
	for (long i=0;i<numParts;i++)
		parts[i].Save(&tempFile,i);

	loadProgress = 35.0f;

	//Save Support Palette data at least from here.
	// VTOL current State, IF Needed.
	// Karnov current State, IF Needed.
	missionInterface->Save( &tempFile );

	loadProgress = 40.0f;

	if (weather)
		weather->save( &tempFile );

	loadProgress = 43.0f;

	tempFile.writeBlock("TheSky");
	tempFile.writeIdLong("SkyNumber"							, theSkyNumber);
	
	Team::home->objectives.Save( &tempFile );

	loadProgress = 50.0f;

	tempFile.writeBlock( "Script" );
	tempFile.writeIdString( "ScenarioScript"					, missionScriptName );

	mc2::save::writeScriptState(tempFile, currentScriptState());

	// the trains and where their cars are; nothing for a mission without one
	mc2::train::save(tempFile);

	tempFile.close();

	File dmyFile;
	result = dmyFile.open(tmpName);
	DWORD fileSz = dmyFile.fileSize();
	MemoryPtr tmpRAM = (MemoryPtr)malloc(fileSz);
	dmyFile.read(tmpRAM,fileSz);

	saveFile.writePacket(currentPacket,tmpRAM,fileSz,STORAGE_TYPE_ZLIB);
	currentPacket++;

	dmyFile.close();
	DeleteFile(tmpName);
	free(tmpRAM);
	//---------------------------

	//Terrain - NOT needed, the terrain does not change.
//	land->save( &saveFile, currentPacket, true );
//	currentPacket++;
	//---------------------------

	//Move Data - Needed, changes ALOT
	currentPacket += MOVE_saveData( &saveFile, currentPacket );
	//---------------------------

	loadProgress = 75.0f;

	//ABL
	sprintf(tmpString,"%u",timeGetTime());

	tmpName.init(savePath,tmpString,".abl");

	ABLFile ablFile;
	ablFile.create(tmpName);

	ABLi_saveEnvironment( &ablFile );

	ablFile.close();

	//Create a dummy file to stick in the packet file
	result = dmyFile.open(tmpName);
	fileSz = dmyFile.fileSize();
	tmpRAM = (MemoryPtr)malloc(fileSz);
	dmyFile.read(tmpRAM,fileSz);

	saveFile.writePacket(currentPacket,tmpRAM,fileSz,STORAGE_TYPE_ZLIB);
	currentPacket++;

	dmyFile.close();
	DeleteFile(tmpName);
	free(tmpRAM);
	//---------------------------

	loadProgress = 80.0f;

	//MechWarrior Manager
	// Save Number of Warriors.
	// Call Save for each Warrior on list.
	currentPacket = MechWarrior::Save( &saveFile, currentPacket );

	loadProgress = 85.0f;

	//Team Manager
	// Save Number of Teams
	// Save which number is HOME
	// Call Save for each team.
	currentPacket = Team::Save( &saveFile, currentPacket );

	//Object Manager
	// Save numbers of objects in all object lists in game
	// Save ClassID of objects IN the list.
	// For each object in each list:
	//		If NULL, save a magic Number to tell me this entry is NULL.
	//		If NOT NULL, 
	// 			Call Save DOWN the heirarchy.
	//
	currentPacket = ObjectManager->Save( &saveFile, currentPacket );

	loadProgress = 95.0f;

	//Commander Manager
	// Save Number of Commanders.
	// Save which number is HOME.
	// Call save for each commander.
	currentPacket = Commander::Save( &saveFile, currentPacket );

	//Logistics Manager
	// Save the Logistics Data
	FitIniFile tmpSaveFile;
	tmpSaveFile.create(tmpName);

	LogisticsData::instance->save(tmpSaveFile);
	// the brain library this mission runs, read first when it loads
	mc2::rules::saveBrainLibrary(tmpSaveFile, mc2::brainpolicy::libraryName(ABL_MissionBrainLibrary()));

	tmpSaveFile.close();

	loadProgress = 99.0f;

	//Create a dummy file to stick in the packet file
	result = dmyFile.open(tmpName);
	fileSz = dmyFile.fileSize();
	tmpRAM = (MemoryPtr)malloc(fileSz);
	dmyFile.read(tmpRAM,fileSz);

	saveFile.writePacket(currentPacket,tmpRAM,fileSz,STORAGE_TYPE_ZLIB);
	currentPacket++;

	dmyFile.close();

	DeleteFile(tmpName);
	free(tmpRAM);
	//---------------------------

	//-------------------------------------------------------------------------------------------
	// Save the CurrentMission number in logistics cause Heidi don't save it with logisticsData.
	long currentMissionNum = LogisticsData::instance->getCurrentMissionNum();
	saveFile.writePacket(currentPacket,(MemoryPtr)&currentMissionNum,4,STORAGE_TYPE_RAW);
	currentPacket++;

	//-------------------------------------------------------------------------------------------
	saveFile.writePacket(currentPacket,(MemoryPtr)"END",4,STORAGE_TYPE_RAW);
	currentPacket++;

	saveFile.close();

	//YIKES!!  We could be checking the if before the null and executing after!!  Block the thread!
	//Wait for thread to finish.
	while (mc2IsInMouseTimer)
		;

	//ONLY set the mouse BLT data at the end of each update.  NO MORE FLICKERING THEN!!!
	// BLOCK THREAD WHILE THIS IS HAPPENING
	mc2IsInDisplayBackBuffer = true;

	AsynFunc = NULL;
	mc2UseAsyncMouse = turnOffAsyncMouse;
	if ( !mc2UseAsyncMouse)
		MouseTimerKill();

	mc2IsInDisplayBackBuffer = false;

	LoadScreen::xProgressLoc = oldXLoc;
	LoadScreen::yProgressLoc = oldYLoc;

	userInput->mouseOn();
}

//----------------------------------------------------------------------------------------------------
// Load.
void Part::Load (FitIniFilePtr file, long partNum)
{
	char partId[1024];
	sprintf(partId,"Part%d", (int)partNum);

	long result = file->seekBlock(partId);
	if (result != NO_ERR)
		STOP(("Part Number %d missing from In-Mission Save",partNum));

	result = file->readIdInt("ObjectWID", objectWID);
	if (result != NO_ERR)
		STOP(("Part %d ObjectWID missing from In-Mission Save",partNum));

	result = file->readIdULong("ObjectNumber", objNumber);
	if (result != NO_ERR)
		STOP(("Part %d ObjectNumber missing from In-Mission Save",partNum));

	result = file->readIdULong("BaseColor",baseColor);
	if (result != NO_ERR)
		STOP(("Part %d BaseColor missing from In-Mission Save",partNum));

	result = file->readIdULong("HighlightColor1",highlightColor1);
	if (result != NO_ERR)
		STOP(("Part %d HighlightColor1 missing from In-Mission Save",partNum));

	result = file->readIdULong("HighlightColor2",highlightColor2);
	if (result != NO_ERR)
		STOP(("Part %d HighlightColor2 missing from In-Mission Save",partNum));

	result = file->readIdLong("Active",active);
	if (result != NO_ERR)
		STOP(("Part %d Active missing from In-Mission Save",partNum));

	result = file->readIdLong("Exists",exists);
	if (result != NO_ERR)
		STOP(("Part %d Exists missing from In-Mission Save",partNum));

	result = file->readIdBoolean("Destroyed",destroyed);
	if (result != NO_ERR)
		STOP(("Part %d Destroyed missing from In-Mission Save",partNum));

	result = file->readIdFloat("PositionX",position.x);
	if (result != NO_ERR)
		STOP(("Part %d PositionX missing from In-Mission Save",partNum));

	result = file->readIdFloat("PositionY",position.y);
	if (result != NO_ERR)
		STOP(("Part %d PositionY missing from In-Mission Save",partNum));

	result = file->readIdFloat("PositionZ",position.z);
	if (result != NO_ERR)
		STOP(("Part %d PositionZ missing from In-Mission Save",partNum));

	result = file->readIdFloat("Velocity",velocity);
	if (result != NO_ERR)
		STOP(("Part %d Velocity missing from In-Mission Save",partNum));

	result = file->readIdFloat("Rotation",rotation);
	if (result != NO_ERR)
		STOP(("Part %d Rotation missing from In-Mission Save",partNum));

	result = file->readIdULong("GestureId",gestureId);
	if (result != NO_ERR)
		STOP(("Part %d Rotation missing from In-Mission Save",partNum));

	result = file->readIdChar("Alignment",alignment);
	if (result != NO_ERR)
		STOP(("Part %d Alignment missing from In-Mission Save",partNum));

	result = file->readIdChar("TeamId",teamId);
	if (result != NO_ERR)
		STOP(("Part %d TeamId missing from In-Mission Save",partNum));

	result = file->readIdLong("CommanderId",commanderID);
	if (result != NO_ERR)
		STOP(("Part %d CommanderId missing from In-Mission Save",partNum));

	result = file->readIdInt("SquadId",squadId);
	if (result != NO_ERR)
		STOP(("Part %d SquadId missing from In-Mission Save",partNum));

	result = file->readIdChar("MyIcon",myIcon);
	if (result != NO_ERR)
		STOP(("Part %d MyIcon missing from In-Mission Save",partNum));

	result = file->readIdULong("ControlType",controlType);
	if (result != NO_ERR)
		STOP(("Part %d ControlType missing from In-Mission Save",partNum));

	result = file->readIdULong("ControlDataType",controlDataType);
	if (result != NO_ERR)
		STOP(("Part %d ControlDataType missing from In-Mission Save",partNum));

	result = file->readIdString("ProfileName",profileName,8);
	if (result != NO_ERR)
		STOP(("Part %d ProfileName missing from In-Mission Save",partNum));

	result = file->readIdULong("Pilot",pilot);
	if (result != NO_ERR)
		STOP(("Part %d Pilot missing from In-Mission Save",partNum));

	result = file->readIdBoolean("Captureable",captureable);
	if (result != NO_ERR)
		STOP(("Part %d Captureable missing from In-Mission Save",partNum));

	result = file->readIdULong("VariantNum",variantNum);
	if (result != NO_ERR)
		STOP(("Part %d VeriantNum missing from In-Mission Save",partNum));

}

// What an in-mission save says of itself, read before anything is torn down.
struct SaveHeader
{
	std::optional<mc2::rules::SavedCampaign> campaign;
	std::optional<mc2::brainpolicy::Library> brains;
	mc2::save::MissionSettings settings;
};

// What a save needs of this install, asked while the running mission is intact.
static mc2::save::Install saveNeeds (PacketFile &objectTypes)
{
	mc2::save::Install install;
	install.hasMission = [] (std::string_view name)
	{
		FullPathFileName mapName;
		mapName.init(missionPath, std::string(name).c_str(), ".pak");
		PacketFile map;
		return (map.open(mapName) == NO_ERR) && (map.getNumPackets() > 0);
	};
	// (a script is opened by its lower-case name: ablFileOpenCB)
	install.hasScript = [] (std::string_view path)
	{
		return fileExists(std::string(path).c_str()) != 0;
	};
	install.hasObjectType = [&objectTypes] (long type)
	{
		return ObjectTypeManager::canLoad(type, objectTypes);
	};
	return install;
}

// Opens an in-mission save. Returns why this install cannot load it, empty when it can.
static std::string openSave (PacketFile &file, std::string_view fileName, SaveHeader &header)
{
	if (file.open(std::string(fileName).c_str()) != NO_ERR)
		return "it cannot be opened";

	// (an empty file opens, with no packets, and seeking in it is a STOP)
	char version[1024] = {0};
	if ((file.getNumPackets() > 0) && (file.seekPacket(0) == NO_ERR) &&
		(file.getPacketSize() > 0) && (file.getPacketSize() < static_cast<long>(sizeof(version))))
		file.readPacket(0,(MemoryPtr)version);
	if (strcmp(version,versionStamp) != 0)
		return "it is from another version of the game";

	// The brains are rebuilt from the library they ran (code/brain_library.h):
	// a save whose library this install cannot run is refused, as a wrong
	// version is. A save from before the record takes the library its
	// campaign's AI rule picks now.
	header.campaign = mc2::rules::savedCampaign(file);
	if (!header.campaign)
		return "it is damaged: its campaign data cannot be read";
	if (!header.campaign->brainLibrary.empty() && !MPlayer)
	{
		const auto &name = header.campaign->brainLibrary;
		header.brains = mc2::brainpolicy::libraryNamed(name.c_str());
		const std::string why = header.brains ? ABL_BrainLibraryUnavailable(*header.brains) : std::string("this build does not have it");
		if (!why.empty())
			return "its AI brains (" + name + ") cannot be loaded: " + why;
	}

	// the rest of the save, as the load will read it (code/savecheck.h)
	FullPathFileName typesName;
	typesName.init(objectPath, "object2", ".pak");
	PacketFile objectTypes;
	if (objectTypes.open(typesName) != NO_ERR)
		return "this install has no object types";
	return mc2::save::checkSave(file, saveNeeds(objectTypes), header.settings);
}

std::string Mission::saveRefused (std::string_view fileName, std::string_view ofMission)
{
	PacketFile file;
	SaveHeader header;
	const std::string refused = openSave(file, fileName, header);
	if (refused.empty() && (S_stricmp(header.settings.missionName.c_str(), std::string(ofMission).c_str()) != 0))
		return ("it is of mission " + header.settings.missionName + ", not ").append(ofMission);
	return refused;
}

// The packet a save is at. The load reads its packets from memory: by then the
// running mission is gone, so a disk too full for a scratch file must not
// matter (remaster fba933efa checks the scratch files first instead).
static std::vector<char> packetBytes (PacketFile &save)
{
	std::vector<char> bytes(static_cast<size_t>(std::max(save.getPacketSize(), 0)));
	if (!bytes.empty())
		save.readPacket(save.getCurrentPacket(), reinterpret_cast<MemoryPtr>(bytes.data()));
	return bytes;
}

bool Mission::load (const char *loadFileName)
{
	PacketFile loadFile;
	SaveHeader header;
	const std::string refused = openSave(loadFile, loadFileName, header);
	if (!refused.empty())
	{
		MC2_EVENT_NOVER_OUT(Smoke, "RESTORE", "{} not loaded: {}", loadFileName, refused);
		return false;
	}

	userInput->mouseOff();
	loadProgress = 0.0f;

	DWORD oldXLoc = LoadScreen::xProgressLoc;
	DWORD oldYLoc = LoadScreen::yProgressLoc;

	LoadScreen::xProgressLoc = 0;
	LoadScreen::yProgressLoc = 0;

	bool turnOffAsyncMouse = mc2UseAsyncMouse;
	if ( !mc2UseAsyncMouse )
		MouseTimerInit();
	mc2UseAsyncMouse = true;			
	AsynFunc = ProgressTimer;

	long result = NO_ERR;
	DWORD currentPacket = 2;		//the version and the campaign's name are read

	const std::string missionBefore = missionFileName;

	// the old mission's voice line
	if ( soundSystem )
		soundSystem->stopSupportSample();

	//Used to call this before the version check.  Wow.
	destroy();

	loadProgress = 1.0f;

	// The saved campaign's AI rule, as the remaster reads it: it picks the
	// brains of a save from before the library was recorded. All its rules
	// are published once its logistics data loads; only the AI rule changes
	// here, so the snapshot is not logged until then.
	{
		mc2::rules::GameRules rules = mc2::rules::current();
		rules.ai = MPlayer ? 0 : header.campaign->rules.ai;
		mc2::rules::publish(rules);
	}

	//-------------------------------------------
	//Relationships saved with TEAMs!
				
	resetPerMission();

	//-----------------------
	// Init the ABL system...
	initABL();
	if (header.brains)
		ABL_SetMissionBrainLibrary(*header.brains);

	initBareMinimum();
	loadProgress = 4.0f;
	initTGLForMission();
	
	gameSystem = loadGameSystem();

	//---------------------------------------------------------------------------------
	// OK, load up the in_mission Save mission data
	if (loadFile.seekPacket(currentPacket) != NO_ERR)
		STOP(("Mission Data missing from IN-Mission Save"));

	duration = 60;
	
	std::vector<char> missionText = packetBytes(loadFile);
	currentPacket++;
	FitIniFile missionFile;
	result = mc2::save::openFitBytes(missionFile, missionText.data(), missionText.size());
	if (result != NO_ERR)
		STOP(("Mission Data missing from IN-Mission Save 2"));

	//--------------------------------
	// The mission settings, which openSave has read.
	const mc2::save::MissionSettings &settings = header.settings;
	strncpy(missionFileName, settings.missionName.c_str(), sizeof(missionFileName) - 1);
	missionFileName[sizeof(missionFileName) - 1] = 0;
	strncpy(missionScriptName, settings.scriptName.c_str(), sizeof(missionScriptName) - 1);
	missionScriptName[sizeof(missionScriptName) - 1] = 0;

	//the one quick save may be of another mission of the campaign
	if (S_stricmp(missionBefore.c_str(), missionFileName) != 0)
		resetScriptSettings();
	neverEndingStory = false;		//a cheat, not the mission's
	if (settings.scripts)
		applyScriptSettings(*settings.scripts);

	m_timeLimit = settings.timeLimit;
	missionTuneNum = settings.tuneNum;
	operationId = settings.operationId;
	missionId = settings.missionId;
	missionScriptHandle = settings.scriptHandle;
	active = settings.active;
	actualTime = settings.actualTime;
	runningTime = settings.runningTime;
	scenarioTime = settings.scenarioTime;
	heldTime = settings.heldTime;
	actionHeld = false;
	dropZone = glm::vec3(settings.dropZone[0], settings.dropZone[1], settings.dropZone[2]);

	readSky(missionFile);

#ifndef USE_ABL_LOAD
	//Start the scenario script the old fashion way for now.
	//----------------------
	// Load ABL Libraries...
	long numErrors, numLinesProcessed;
	FullPathFileName libraryFileName;
	libraryFileName.init(missionPath, "orders", ".abx");
	long err = ABLi_loadLibrary(libraryFileName, &numErrors, &numLinesProcessed);
	gosASSERT(err == NO_ERR);

	libraryFileName.init(missionPath, "miscfunc", ".abx");
	err = ABLi_loadLibrary(libraryFileName, &numErrors, &numLinesProcessed);

	char coreBrainFile[128];	// or wolfman-MC2X's mc2xcore.abx (a loaded game did not find it)
	stockOrMC2XFileName(missionPath, "corebrain.abx", coreBrainFile, sizeof(coreBrainFile));
	libraryFileName.init(missionPath, coreBrainFile, "");
	err = ABLi_loadLibrary(libraryFileName, &numErrors, &numLinesProcessed);

	const std::string brainFileName = mc2::missionScriptPath(missionScriptName);
	
	missionScriptHandle = ABLi_preProcess(brainFileName.c_str(), &numErrors, &numLinesProcessed);
	gosASSERT(missionScriptHandle >= 0);
	
	missionBrain = new ABLModule;
	gosASSERT(missionBrain != NULL);
		
	missionBrain->init(missionScriptHandle);

	missionBrain->setName("Mission");
	//MissionBrain->setStep(TRUE);

	missionBrainParams = new ABLParam;
	gosASSERT(missionBrainParams != NULL);

	missionBrainCallback = missionBrain->findFunction("handlemessage", TRUE);
#endif

	//-----------------------------
	// Init Trigger Area Manager...
	Mover::triggerAreaMgr = new TriggerAreaManager;
	if (Mover::triggerAreaMgr == NULL)
		STOP(("Mission.Load: unable to init triggerAreaMgr "));
	// The scripts' areas, and which have been entered: they were lost, so a
	// mission waiting for one waited for ever (remaster 90298b5a9)
	if (settings.scripts)
		Mover::triggerAreaMgr->restore(settings.scripts->triggers);

	//-----------------------------------------
	// Startup the Crater Manager.
	craterManager = (CraterManagerPtr)malloc(sizeof(CraterManager));
	gosASSERT(craterManager != NULL);
		
	result = craterManager->init(1000,"feet");
	gosASSERT(result == NO_ERR);
	
	//-----------------------------------------------------------------
	// Start the object system next.	
	ObjectManager = new GameObjectManager;
	if (!ObjectManager)
		Fatal(0, " Mission.init: unable to create ObjectManager ");
	ObjectManager->init("object2");
	gosASSERT(result == NO_ERR);

	//-----------------------------------------------------------------
	// Start the collision detection system. -- Doesn't need objects?
	ObjectManager->initCollisionSystem(&missionFile);

	//------------------------------------------------------------
	// Start the Terrain System
	FullPathFileName terrainFileName;
	terrainFileName.init( missionPath, missionFileName, ".pak" ); 

	PacketFile pakFile;
	result = pakFile.open( terrainFileName );
	gosASSERT( result == NO_ERR );

	land = new Terrain;
	gosASSERT(land != NULL);

	loadProgress = 15.0f;

	long terrainInitResult = land->init(&pakFile, 0, GameVisibleVertices, loadProgress, 15.0 );

	if (terrainInitResult != NO_ERR)
	{
		STOP(("Could not load terrain.  Probably size was wrong!"));
	}

	loadProgress = 35.0f;

	land->load( &missionFile );

	loadProgress = 38.0f;

	//----------------------------------------------------
	// Start GameMap for Movement System
	Assert(SimpleMovePathRange > 20, SimpleMovePathRange, " Simple MovePath Range too small ");
	MOVE_init(SimpleMovePathRange);
	if (loadFile.seekPacket(currentPacket) == NO_ERR)
	{
		if (loadFile.getPacketSize() != 0)
		{
			currentPacket += MOVE_readData(&loadFile, currentPacket);
			if (GlobalMoveMap[0]->badLoad) {
				// STOP only logs; the half-loaded move map would crash later
				STOP((" Mission.Load: old version of move data In-Mission Save Obsolete."));
				fprintf(stderr, "Mission.Load: cannot load the movement data of this save, exiting\n");
				exit(EXIT_FAILURE);
			}

			GameMap->placeMoversCallback = PlaceMovers;
			GlobalMoveMap[0]->isGateDisabledCallback = IsGateDisabled;
			GlobalMoveMap[1]->isGateDisabledCallback = IsGateDisabled;
			GlobalMoveMap[2]->isGateDisabledCallback = IsGateDisabled;
			GlobalMoveMap[0]->isGateOpenCallback = IsGateOpen;
			GlobalMoveMap[1]->isGateOpenCallback = IsGateOpen;
			GlobalMoveMap[2]->isGateOpenCallback = IsGateOpen;
		}
		else
			STOP(("Mission has no movement Data.  QuickSaved Map"));
	}

	PathFindMap[SECTOR_PATHMAP]->blockedDoorCallback = GetBlockedDoorCells;
	PathFindMap[SECTOR_PATHMAP]->placeStationaryMoversCallback = PlaceStationaryMovers;
	PathFindMap[SIMPLE_PATHMAP]->placeStationaryMoversCallback = PlaceStationaryMovers;
	PathFindMap[SECTOR_PATHMAP]->forestCost = gameSystem.forestMoveCost;
	PathFindMap[SIMPLE_PATHMAP]->forestCost = gameSystem.forestMoveCost;
	PathManager = new MovePathManager;

	loadProgress = 40.0f;

	//----------------------
	// Load ABL Libraries...
	// ASS U ME that these are loaded when I call ABLi_Load
	
	//---------------------------
	// Load the mission script...
	if (loadFile.seekPacket(currentPacket) != NO_ERR)
		STOP(("ABL SaveData missing from IN-Mission Save"));

	std::vector<char> scriptState = packetBytes(loadFile);
	currentPacket++;
	File *scriptFile = new File;		//ablFile's: its close deletes it
	if (scriptFile->open(scriptState.data(), static_cast<int>(scriptState.size())) != NO_ERR)
		STOP(("ABL SaveData missing from IN-Mission Save 2"));

	ABLFile ablFile;
	ablFile.set(scriptFile);

#ifdef USE_ABL_LOAD
	ABLi_loadEnvironment(&ablFile,true);
	if (settings.scripts)
		for (const ABLOrdersDone &done : settings.scripts->ordersDone)
			ABLi_setOrdersDone(done);
#endif
		
	ablFile.close();
	std::vector<char>().swap(scriptState);

#ifdef USE_ABL_LOAD
	missionBrain = ABLi_getModule(missionScriptHandle);
	if (!missionBrain)
		STOP(("Could not find mission brain in In-Mission Save"));

	missionBrain->setName("Mission");

	missionBrainParams = new ABLParam;
	gosASSERT(missionBrainParams != NULL);

	missionBrainCallback = missionBrain->findFunction("handlemessage", TRUE);
#endif

	loadProgress = 42.0f;

	//-------------------------------------------
	// Load all MechWarriors for this mission...
	MechWarrior::setup();

	currentPacket = MechWarrior::Load( &loadFile, currentPacket );

	loadProgress = 45.0f;

	//-----------------------------------------------------------------
  	// All systems are GO if we reach this point.  Now we need to
	// parse the scenario file for the Objects we need for this scenario
	// We then create each object and place it in the world at the 
	// position we read in with the frame we read in.
	result = missionFile.seekBlock("Parts");
	gosASSERT(result == NO_ERR);
		
	result = missionFile.readIdULong("NumParts",numParts);
	gosASSERT(result == NO_ERR);
	// the count sizes the parts malloc below: a damaged save loads no parts
	if (!savedListCountValid((long)numParts))
	{
		PAUSE(("Save has %lu mission parts, more than %ld. Loading none",numParts,MAX_SAVED_LIST_COUNT));
		numParts = 0;
	}

	//--------------------------------------------------------------------------------
	// IMPORTANT NOTE: mission parts should always start with Part 1.
	// Part 0 is reserved as a "NULL" id for routines that reference the mission
	// parts. AI routines, Brain keywords, etc. use PART ID 0 as an "object not found"
	// error code. DO NOT USE PART 0!!!!!!! Start with Part 1...

	loadProgress = 50.0f;

	if (numParts)
	{
		//-----------------------------------------------------
		// Since we leave part 0 unused, malloc numParts + 1...
		parts = (PartPtr)malloc(sizeof(Part) * (numParts + 1));
		gosASSERT(parts != NULL);
		
		memset(parts,0,sizeof(Part) * (numParts + 1));

		int i;

		for (i = 1; i < numParts + 1; i++)
		{
			char partName[12];
			sprintf(partName,"Part%d", i);
			
			//------------------------------------------------------------------
			// Find the object to load
			result = missionFile.seekBlock(partName);
			gosASSERT(result == NO_ERR);

			//------------------------------------------------------------------
			// Find out what kind of object this is.
			result = missionFile.readIdULong("ObjectNumber",parts[i].objNumber);
			gosASSERT(result == NO_ERR);

			//-------------------------------------------------
			// Read in the data needed to control the object...
			result = missionFile.readIdULong("ControlType", parts[i].controlType);
			gosASSERT(result == NO_ERR);

			result = missionFile.readIdULong("ControlDataType", parts[i].controlDataType);
			gosASSERT(result == NO_ERR);

			result = missionFile.readIdString("ObjectProfile", parts[i].profileName, 9);
			gosASSERT(result == NO_ERR);
				
			result = missionFile.readIdULong("ObjectVariant", parts[i].variantNum);
			if (result != NO_ERR)
				parts[i].variantNum = 0;		//FOR NOW!!!!!!!!!!!!!!!!
												//MAKE a REAL error when Heidi fixes editor.
												//-fs 12/7/99

			result = missionFile.readIdULong("Pilot", parts[i].pilot);
			gosASSERT(result == NO_ERR);
			
			//------------------------------------------------------------------
			// Read the object's position, initial velocity and rotation.
			result = missionFile.readIdFloat("PositionX",parts[i].position.x);
			gosASSERT(result == NO_ERR);
				
			result = missionFile.readIdFloat("PositionY",parts[i].position.y);
			gosASSERT(result == NO_ERR);
				
			parts[i].position.z = -1.0;

			result = missionFile.readIdFloat("Rotation",parts[i].rotation);
			gosASSERT(result == NO_ERR);
				
			result = missionFile.readIdChar("TeamId",parts[i].teamId);
			gosASSERT(result == NO_ERR);

			char cmdId = 0;
			result = missionFile.readIdChar("CommanderId", cmdId);
			if (result != NO_ERR)
			{
				result = missionFile.readIdLong("CommanderId", parts[i].commanderID);
				gosASSERT(result == NO_ERR);
			}
			else
			{
				parts[i].commanderID = cmdId;
			}

			parts[i].gestureId = 2; // this has never changed
	
			result = missionFile.readIdULong("BaseColor",parts[i].baseColor);
			if (result != NO_ERR)
				parts[i].baseColor = 0xffffffff;
				
			result = missionFile.readIdULong("HighlightColor1",parts[i].highlightColor1);
			if (result != NO_ERR)
				parts[i].highlightColor1 = 0xffffffff;
				
			result = missionFile.readIdULong("HighlightColor2",parts[i].highlightColor2);
			if (result != NO_ERR)
				parts[i].highlightColor2 = 0xffffffff;
				
  			parts[i].velocity = 0;
			
			result = missionFile.readIdLong("Active",parts[i].active);
			gosASSERT(result == NO_ERR);

			result = missionFile.readIdLong("Exists",parts[i].exists);
			gosASSERT(result == NO_ERR);

			float fDamage = 0.0f;
			result = missionFile.readIdFloat("Damage",fDamage);
			if (result == NO_ERR) {
				if (fDamage >= 1.0) {
					parts[i].destroyed = true;
				};
			}

			result = missionFile.readIdChar("MyIcon", parts[i].myIcon);
			gosASSERT(result == NO_ERR);

			result = missionFile.readIdBoolean("Captureable", parts[i].captureable);
			if (result != NO_ERR)
				parts[i].captureable = FALSE;
		}
	}

	loadProgress = 55.0f;

	//----------------------------------------
	//Team Manager
	// Load Number of Teams
	// Load which number is HOME
	// Call Load for each team.
	currentPacket = Team::Load( &loadFile, currentPacket );

	//-----------------------------------
	// Setup the Sensor System Manager...
	SensorManager = new SensorSystemManager;
	Assert(SensorManager != NULL, 0, " Unable to init sensor system manager ");
	result = SensorManager->init(true);
	Assert(result == NO_ERR, result, " could not start Sensor System Manager ");

	//-----------------------------------------
	//Object Manager
	// Save numbers of objects in all object lists in game
	// Save ClassID of objects IN the list.
	// For each object in each list:
	//		If NULL, save a magic Number to tell me this entry is NULL.
	//		If NOT NULL, 
	// 			Call Save DOWN the heirarchy.
	//
	currentPacket = ObjectManager->Load( &loadFile, currentPacket );

	ObjectManager->buildMoverLists();

	// which units changed sides, for the objectives that count beaten enemies
	if (settings.scripts)
		for (long i = 0; i < ObjectManager->getNumMovers(); i++)
		{
			MoverPtr mover = ObjectManager->getMover(i);
			mover->salvaged = std::ranges::find(settings.scripts->salvaged, mover->getHandle()) != settings.scripts->salvaged.end();
		}

	// the trains, now that their cars are back
	mc2::train::load(missionFile, true);

	//----------------------------------------------
	// Read in the Objectives.  Safe to have none.
	{
		numObjectives = 0; // this refers to the number of *old* objectives
		objectives = 0;

		warning1 = FALSE;
		warning2 = FALSE;

		Team::home->objectives.Clear();
		Team::home->objectives.Read(&missionFile);

		Team::home->numPrimaryObjectives = 0;
		CObjectives::EIterator it = Team::home->objectives.Begin();
		while (!it.IsDone())
		{
			if (1 == (*it)->Priority())
			{
				Team::home->numPrimaryObjectives += 1;
			}

			it++;
		}
	}

	//----------------------------
	// Read in Nav Markers
	// Not needed?  I saved EVERY Objective including the NavMarkers!

	//----------------------------
	//Commander Manager
	// Save Number of Commanders.
	// Save which number is HOME.
	// Call save for each commander.
	currentPacket = Commander::Load( &loadFile, currentPacket );

	//---------------------------------------------------------------------------------
	// If we're not playing multiplayer, make sure all home commander movers have their
	// localMoverId set to 0, so the iface can at least check if a mover is player
	// controlled...
	//
	// Should already be done but no harm in doing again?
	if (!MPlayer)
		Commander::home->setLocalMoverId(0);

	//-----------------------------------------------------
	// This tracks time since scenario started in seconds.
	// ALREADY LOADED above.

	//----------------------------
	// Create and load the Weather
	loadProgress = 92.f;
	weather = new Weather;
	weather->init(&missionFile);
	
	loadProgress = 95.0;
 	//---------------------------------------------------------------
	// Start the Camera and Lists
	eye = new GameCamera;
	eye->init();
	gosASSERT(eye != NULL);

	result = eye->init(&missionFile);
	gosASSERT(result == NO_ERR);

	loadProgress = 96.0;

	//----------------------------------------------------------------------------
	// Start the Mission GUI

	//MUST set this back to NULL to insure that the new gosHandle gets loaded for it!!
	// ITS been flushed up top.  NO leakage!
	PilotIcon::s_pilotTextureHandle = 0;

	missionInterface = new MissionInterfaceManager;
	gosASSERT(missionInterface != NULL);
	
	missionInterface->initTacMap( &pakFile, 2 );
	
	FullPathFileName missionScreenName;
	missionScreenName.init(artPath,"missionScrn",".fit");
	
	FitIniFile missionLoader;
	result = missionLoader.open(missionScreenName);
	gosASSERT(result == NO_ERR);
	
	missionInterface->init(&missionLoader);
	missionInterface->initMechs();
	missionInterface->Load(&missionFile);
	missionLoader.close();
	
	//----------------------------------------------------------------------------
	userInput->setMouseCursor(mState_NORMAL);

	loadProgress = 98.0;
	
	MechWarrior::initGoalManager(200);

	if (tempSpecialAreaFootPrints) 
	{
		free(tempSpecialAreaFootPrints);
		tempSpecialAreaFootPrints = NULL;
		tempNumSpecialAreas = 0;
	}

	Mover::initOptimalCells(32);

	if (CombatLog)
		MechWarrior::logPilots(CombatLog);

	missionFile.close();

	// The check walks the save by a description of its own (code/savecheck.cpp).
	// Should a reader here change without it, say so (scripts/smoke.sh fails).
	if (static_cast<long>(currentPacket) != settings.campaignPacket)
		MC2_EVENT_NOVER_OUT(Smoke, "RESTORE", "{} read to packet {}, but checked to {}", missionFileName, currentPacket, settings.campaignPacket);

	if (loadFile.seekPacket(currentPacket) != NO_ERR)
		STOP(("Logistics Data missing from IN-Mission Save"));

	std::vector<char> logisticsText = packetBytes(loadFile);
	currentPacket++;
	FitIniFile logisticsFile;
	result = mc2::save::openFitBytes(logisticsFile, logisticsText.data(), logisticsText.size());
	if (result != NO_ERR)
		STOP(("Logistics Data missing from IN-Mission Save 2"));

	LogisticsData::instance->load(logisticsFile);
	LogisticsData::instance->setResourcePoints(settings.resourcePoints);
	// the saved campaign's rules, read just now: the snapshot taken at this
	// mission's start was the campaign the player had before loading
	LogisticsData::publishRules();

	logisticsFile.close();

	//-------------------------------------------------------------------------------------------
	// Load the CurrentMission number in logistics cause Heidi don't save it with logisticsData.
	long currentMissionNum = 0;
	loadFile.readPacket(currentPacket,(MemoryPtr)&currentMissionNum);

	LogisticsData::instance->setCurrentMissionNum(currentMissionNum);
	currentPacket++;
	//-------------------------------------------------------------------------------------------
	loadFile.close();

	// activate() looks at the first unit, from the opening angle
	const glm::vec3 savedPosition = eye->getPosition();
	const float savedTilt = eye->getProjectionAngle();
	const float savedRotation = eye->getCameraRotation();
	eye->activate();
	eye->setPosition(savedPosition, false);
	eye->tiltValue(savedTilt);
	eye->setCameraRotation(savedRotation, savedRotation);
	eye->update();
	loadProgress = 100.f;

	DebugGameObject[0] = DebugGameObject[1] = DebugGameObject[2] = NULL;

	//YIKES!!  We could be checking the if before the null and executing after!!  Block the thread!
	//Wait for thread to finish.
	while (mc2IsInMouseTimer)
		;

	//ONLY set the mouse BLT data at the end of each update.  NO MORE FLICKERING THEN!!!
	// BLOCK THREAD WHILE THIS IS HAPPENING
	mc2IsInDisplayBackBuffer = true;

	AsynFunc = NULL;
	mc2UseAsyncMouse = turnOffAsyncMouse;
	if ( !mc2UseAsyncMouse)
		MouseTimerKill();

	mc2IsInDisplayBackBuffer = false;

	LoadScreen::xProgressLoc = oldXLoc;
	LoadScreen::yProgressLoc = oldYLoc;

	userInput->mouseOn();

	//Reset so the LastTimeGetTime is RIGHT NOW!!!
	//  So quickLoad works!!
	DWORD currentTimeGetTime = timeGetTime();
	LastTimeGetTime = currentTimeGetTime;
	Mission::resetSimTick();

	// Contacts are not saved. Without them, units and turrets drop or change
	// their targets before the next scan. Line of sight is from the models'
	// weapon nodes, so the models are put in place first.
	ObjectManager->updateAppearancesOnly(false, true, false);
	SensorManager->scanAll();

	// The script that started the music does not start it again. A game resumed
	// after Android closed it has none playing.
	if (settings.music >= 0)
		soundSystem->playDigitalMusic(settings.music);

	BenchDirector::missionLoaded();
	mc2::statelog::write("loaded");
	MC2_EVENT_NOVER_OUT(Smoke, "RESTORE", "{} loaded", missionFileName);
	return true;
}

//----------------------------------------------------------------------------------------------------

