#define LOGISTICSMISSIONINFO_CPP
/*************************************************************************************************\
LogisticsMissionInfo.cpp			: Implementation of the LogisticsMissionInfo component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/
#include"mclib.h"

#include"logisticsmissioninfo.h"

#ifndef FITINIFILE_H
#include"inifile.h"
#endif

#include"logisticserrors.h"
#include"multplyr.h"
#include"movesavebounds.h"
#include<algorithm>

extern char missionName[1024];

LogisticsMissionInfo::LogisticsMissionInfo()
{
	currentMission = -1;
	currentStage = 0;
	lastMission = 0;
	lastStage = 0;
	groups = 0;
	currentMissionName = missionName;
	groupCount = 0;
	CBills = 0;
	if ( currentMissionName.Length() < 2 )
		currentMissionName = "m0101";

	bMultiplayer = 0;
//	maxTeams = maxPlayers = 2;
}

// A group, or NULL when there is none at that stage.
LogisticsMissionInfo::MissionGroup* LogisticsMissionInfo::groupAt( long stage ) const
{
	if ( !groups || stage < 0 || stage >= groupCount )
		return nullptr;
	return &groups[stage];
}

// A mission of a group, or NULL when there is none at that slot.
LogisticsMissionInfo::MissionInfo* LogisticsMissionInfo::infoAt( long stage, long mission ) const
{
	MissionGroup* pGroup = groupAt( stage );
	if ( !pGroup || mission < 0 || mission >= pGroup->infos.Count() )
		return nullptr;
	return pGroup->infos[mission];
}

// The group being played, or NULL when there is none: no campaign loaded, a
// refused campaign file, or a finished campaign (currentStage == groupCount).
LogisticsMissionInfo::MissionGroup* LogisticsMissionInfo::currentGroup() const
{
	return groupAt( currentStage );
}

// The mission being played, or NULL before one is chosen (currentMission -1)
// or when there is no current group.
LogisticsMissionInfo::MissionInfo* LogisticsMissionInfo::currentInfo() const
{
	return infoAt( currentStage, currentMission );
}

LogisticsMissionInfo::~LogisticsMissionInfo()
{
	clear();
}

void LogisticsMissionInfo::clear()
{
	// every new campaign, single mission or multiplayer game sets its own
	rules = mc2::rules::GameRules{};
	weaponSupply = {};

	if ( groups )
	{
		for ( int i = 0; i < groupCount; i++ )
		{
			for ( MISSION_LIST::EIterator iter = groups[i].infos.Begin(); 
			!iter.IsDone(); iter++ )
			{
				delete (*iter);
			}
		}

		delete [] groups;
	}

	for ( FILE_LIST::EIterator iter = additionalPurchaseFiles.Begin();
	!iter.IsDone(); iter++ )
	{
		delete[] *iter;
	}

	additionalPurchaseFiles.Clear();



	lastMissionName = "";
	currentMission = -1;
	currentStage = 0;
	groups = 0;
	currentMissionName = missionName;
	groupCount = 0;
	CBills = 0;

}


long LogisticsMissionInfo::init( FitIniFile& file )
{

	clear();

	bMultiplayer = 0;
	campaignName= file.getFilename();
	// read the number of mission groups
	file.seekBlock("Campaign" );

	char resultName[256];
	resultName[0] = 0;
	long lName = 0;

	long result = file.readIdLong( "NameID", lName );
	if ( result == NO_ERR )
	{
		cLoadString( lName, resultName, 255 );
	}
	else
	{
		result = file.readIdString( "CampaignName", resultName, 255 );
		Assert( result == NO_ERR, 0, "couldn't find the missionName" );
		if ( result != NO_ERR )
			return -1;
	}

	campaignDisplayName = resultName;


	result = file.readIdLong( "GroupCount", groupCount );
	// a damaged file: a huge count would not allocate
	const bool tooManyGroups = result == NO_ERR && groupCount > 0 && !savedListCountValid( groupCount );
	if ( tooManyGroups )
		PAUSE(( "Campaign has %ld groups, more than %ld. Not loading", groupCount, MAX_SAVED_LIST_COUNT ));
	if ( result != NO_ERR || groupCount < 1 || tooManyGroups )
	{
		// no group to play: the accessors would index an empty groups array
		if ( !tooManyGroups )
			Assert( 0, 0, "No group count in campaign file" );
		groupCount = 0;
		return -1;
	}

	result = file.readIdLong( "CBills", CBills );

	char tmp[256];
	if ( NO_ERR == file.readIdString( "FinalVideo", tmp, 255 ) )
	{
		finalVideoName = tmp;
	}

	
	// create storage for 'em
	groups = new MissionGroup[groupCount];

	currentStage = 0;

	char blockName[32];

	for ( int i = 0; i < groupCount; i++ )
	{
		groups[i].numberToBeCompleted = -1; // initialize

		sprintf( blockName, "Group%d", i );
		if ( NO_ERR != file.seekBlock( blockName ) )
		{
			Assert( 0, i, "couldn't find this group in the campaign file" );
			continue;
		}

		file.readIdLong( "NumberToComplete", groups[i].numberToBeCompleted );
		file.readIdLong( "Tune", groups[i].logisticsTuneId);

		if ( NO_ERR != file.readIdString( "ABLScript", tmp, 255 ) )
		{
			//Perfectly valid to have no ABL brain for this group!
			groups[i].ablBrainName = "NONE";
		}
		else
		{
			groups[i].ablBrainName = tmp;
		}

		if ( NO_ERR != file.readIdString( "Video", tmp, 255 ) )
		{
			char errorStr[256];
			sprintf( errorStr, "couldn't find the video for operation %d", i );
			Assert( 0, 0, errorStr );
			
		}
		groups[i].videoFileName = tmp;
		groups[i].videoShown = 0;

		if ( NO_ERR == file.readIdString( "PreVideo", tmp, 255 ) )
		{
			groups[i].bigVideoName = tmp;
			groups[i].bigVideoShown = 0;
		}

		if ( NO_ERR != file.readIdString( "OperationFile", tmp, 255  )
			|| !strlen( tmp ) )
		{
			strcpy( tmp, "mcl_cm_opplayer.fit" );			
		}
		groups[i].operationFileName = tmp;

		long missionCount = 0;
		// read the number of missions in the group
		file.readIdLong( "MissionCount", missionCount );
		if ( !savedListCountValid( missionCount ) )
		{
			PAUSE(( "Operation %d has %ld missions, outside 0..%ld. Loading none", i, missionCount, MAX_SAVED_LIST_COUNT ));
			missionCount = 0;
		}

		for ( int j = 0; j < missionCount; j++ )
		{
			MissionInfo* pInfo = new MissionInfo;

			sprintf( blockName, "Group%dMission%d", i, j );
			if ( NO_ERR == file.seekBlock( blockName ) )
			{
				char fileName[1024];
				if ( NO_ERR != file.readIdString( "FileName", fileName, 1023 ) )
				{				
					Assert( 0, j, "couldn't find a mission file name in the campaign file" );
					continue;
				}

				groups[i].infos.Append( pInfo );

				EString path = missionPath;
				path += fileName;
				path += ".fit";
				
				pInfo->fileName = fileName;
				
				pInfo->completed = 0;
			
				
				FitIniFile missionFile;
				
				if ( NO_ERR != missionFile.open( (char*)(const char*)path ) )
				{
					char errorStr[256];
					snprintf(errorStr,sizeof(errorStr), "couldn't open file %s", fileName );
					Assert( 0, 0, errorStr );
					continue;
				}

				readMissionInfo( missionFile, pInfo );

				char videoFileName[255];
				if ( NO_ERR == file.readIdString( "VideoOverride", videoFileName, 255 ) )
					pInfo->videoName = videoFileName; 

				file.readIdBoolean( "Mandatory", pInfo->mandatory );				

				file.readIdBoolean( "CompletePrevious", pInfo->completePrevious );
				
				long result = file.readIdString( "PurchaseFile", fileName, 1023 );
				if ((NO_ERR != result) || (0 == strcmp("", fileName)))
				{
					strcpy(fileName, "purchase_All");
				}

				file.readIdBoolean( "Hidden", pInfo->hidden );

				if ( NO_ERR != file.readIdBoolean( "PlayLogistics", pInfo->playLogistics ) )
					pInfo->playLogistics = true;

				
				if ( NO_ERR != file.readIdBoolean( "PlaySalvage", pInfo->playSalvage ) )
					pInfo->playSalvage = true;

				
				if ( NO_ERR != file.readIdBoolean( "PlayPilotPromotion", pInfo->playPilotPromotion ) )
					pInfo->playPilotPromotion = true;

	
				if ( NO_ERR != file.readIdBoolean( "PlayPurchasing", pInfo->playPurchasing ) )
					pInfo->playPurchasing = true;

				if ( NO_ERR != file.readIdBoolean( "PlaySelection", pInfo->playMissionSelection ) )
				{
					pInfo->playMissionSelection = false;
				}

				pInfo->purchaseFileName = missionPath;
				pInfo->purchaseFileName += fileName;
				pInfo->purchaseFileName += ".fit";
			}
		}

	}

	return 0;
}

void LogisticsMissionInfo::readMissionInfo( FitIniFile& file, LogisticsMissionInfo::MissionInfo* pInfo )
{

	long result = file.seekBlock( "MissionSettings" );
	Assert( result == NO_ERR, 0, "Coudln't find the mission settings block in the mission file" );

	char missionName[256];
	missionName[0] = 0;
	bool bRes = 0;

	result = file.readIdBoolean( "MissionNameUseResourceString", bRes );
	//Assert( result == NO_ERR, 0, "couldn't find the MissionNameUseResourceString" );
	if ( bRes )
	{
		unsigned long lRes;
		result = file.readIdULong( "MissionNameResourceStringID", lRes );
		Assert( result == NO_ERR, 0, "couldn't find the MissionNameResourceStringID" );
		cLoadString( lRes, missionName, 255 );
	}
	else
	{
		result = file.readIdString( "MissionName", missionName, 255 );
		Assert( result == NO_ERR, 0, "couldn't find the missionName" );
	}
	
	pInfo->missionDescriptiveName = missionName;

	char blurb[4096];
	
	result = file.readIdString( "Blurb2", blurb, 4095 );
	Assert( result == NO_ERR, 0, "couldn't find the mission blurb" );

	bool tmpBool = false;
	result = file.readIdBoolean("Blurb2UseResourceString", tmpBool);
	if (NO_ERR == result && tmpBool )
	{
		unsigned long tmpInt = 0;
		result = file.readIdULong("Blurb2ResourceStringID", tmpInt);
		if (NO_ERR == result)
		{
			cLoadString( tmpInt, blurb, 2047 );
		}
	}

	pInfo->description = blurb;
	
	result = file.readIdLong( "ResourcePoints", pInfo->resourcePoints );
	result = file.readIdLong("AdditionalCBills", pInfo->additionalCBills );
	float fTmp;
	result = file.readIdFloat( "DropWeightLimit", fTmp );
	if ( result != NO_ERR )
		pInfo->dropWeight = 300;
	else
		pInfo->dropWeight = fTmp;

	
	if ( NO_ERR != file.readIdBoolean( "AirStrikesEnabledDefault", pInfo->enableAirStrike) )
		pInfo->enableAirStrike = 1;

	if ( NO_ERR != file.readIdBoolean( "MineLayersEnabledDefault", pInfo->enableMineLayer) )
		pInfo->enableMineLayer = 1;

	if ( NO_ERR != file.readIdBoolean("ScoutCoptersEnabledDefault", pInfo->enableScoutCopter) )
		pInfo->enableScoutCopter = 1;

	if ( NO_ERR != file.readIdBoolean("SalvageCraftEnabledDefault", pInfo->enableSalavageCraft) )
		pInfo->enableSalavageCraft = 1;


	if ( NO_ERR != file.readIdBoolean( "SensorProbesEnabledDefault", pInfo->enableSensorStrike) )
		pInfo->enableSensorStrike = true;

	if ( NO_ERR != file.readIdBoolean( "RepairVehicleEnabledDefault", pInfo->enableRepairTruck ) )
		pInfo->enableRepairTruck = true;

	if ( NO_ERR != file.readIdBoolean("ArtilleryPieceEnabledDefault", pInfo->enableArtilleryPiece) )
		pInfo->enableArtilleryPiece = 0;

	// wolfman-MC2X's own support units; on unless the mission says otherwise
	for ( int i = 0; i < mc2xsupport::kSwitchCount; i++ )
	{
		if ( NO_ERR != file.readIdBoolean( mc2xsupport::switchKey( (mc2xsupport::Switch)i ), pInfo->enableMC2XSupport[i] ) )
			pInfo->enableMC2XSupport[i] = true;
	}
}

long LogisticsMissionInfo::load( FitIniFile& file )
{
	// read the campaign file name
	char path[1024];
	char fileName[64] = "";
	long result = file.seekBlock( "General" );
	Assert( result == NO_ERR, 0, "couldn't find general block in campaign file" );

	result = file.readIdString( "CampaignFile", fileName, 63);


	FitIniFile campaignFile;
	if ( NO_ERR != campaignFile.open( fileName ) )
	{
		char errorStr[256];
		sprintf( errorStr, "couldn't find file %s", fileName );
		return -1;
	}

	campaignName = fileName;
	
	// initialize this with campaign info
	if ( NO_ERR != init( campaignFile ) )
	{
		Assert( 0, 0, "couldn't initialize the campaign" );
		return -1;
	}
	currentMission = 0;

	// set the current mission group
	file.readIdLong( "Group", currentStage );

	currentStage = std::clamp( currentStage, 0L, (std::max)( groupCount-1, 0L ) );

	// set completed missions
	long count = 0;
	file.readIdLong( "CompletedMissions", count );

	char header[32];

	MissionGroup* pGroup = &groups[currentStage];

	file.readIdBoolean( "BigMoviePlayed", pGroup->bigVideoShown);

	long numberCompleted = 0;

	for ( int i = 0; i < count; i++ )
	{
		long cnt = 0;
		sprintf( header, "Mission%d", i );
		if ( NO_ERR != file.readIdLong( header, cnt ) )
			break;
		if ( cnt < 0 || cnt >= (long)pGroup->infos.Count() )
			continue;	// a damaged save, or a campaign that has changed since

		MissionInfo* pInfo = pGroup->infos[(unsigned long)cnt];

		pInfo->completed = 1;
		numberCompleted ++;

	}

	if ( numberCompleted >= pGroup->numberToBeCompleted  ) // unhide necessary missions
	{
		MISSION_LIST::EIterator iter = pGroup->infos.Begin();
		while( !iter.IsDone() )
		{
			if ( (*iter)->hidden ) // use the hidden video file name for this
			{
				if ( (*iter)->videoName.Length() )
				{
					pGroup->videoFileName = (*iter)->videoName;
					pGroup->videoShown = 0;
				}
			}
			(*iter)->hidden = 0;
			iter++;
		}
	}
		
	

	// The mission that was picked when the game was saved; else the one at the
	// completed count, else the first still open (remaster c73db5d08)
	char savedMission[1024] = "";
	file.readIdString( "MissionFileName", savedMission, 1023 );

	bool picked = setNextMission( savedMission ) == 0;
	if ( !picked && count >= 0 && count < pGroup->infos.Count() )
		picked = setNextMission( pGroup->infos[count]->fileName ) == 0;
	for ( long i = 0; !picked && i < pGroup->infos.Count(); i++ )
	{
		if ( !pGroup->infos[i]->hidden )
			picked = setNextMission( pGroup->infos[i]->fileName ) == 0;
	}

	// reset rp: after the pick, which pays the mission's AdditionalCBills
	file.readIdLong( "CBills", CBills );


	char tmpPlayerName[64];
	file.readIdString( "PlayerName", tmpPlayerName, 63 );
	playerName = tmpPlayerName;

	if ( NO_ERR == file.seekBlock( "AdditionalPurchaseFiles" ) )
	{
		int i = 0;
		while( true )
		{
			sprintf( header, "File%d", i );
			char tmp[256];

			if ( NO_ERR == file.readIdString( header, tmp, 255 ) )
			{
				char* pfName = new char[strlen( tmp )+1 ];
				strcpy( pfName, tmp );
				additionalPurchaseFiles.Append( pfName );
				i++;
			}
			else
				break;
		}
			
		
	}

	// an older save has no block, and plays under the stock rules
	rules = mc2::rules::loadRules( file );
	weaponSupply.load( file );
	
	return 0;

}
void LogisticsMissionInfo::save( FitIniFile& file )
{
	// save the campaign file name
	file.writeIdString( "CampaignFile", campaignName );
	file.writeIdString( "CampaignName", campaignDisplayName );

	// save the player name
	if ( playerName.Length() )
		file.writeIdString( "PlayerName", playerName );
	else
		file.writeIdString( "PlayerName", "" );

	// save the rp
	file.writeIdLong( "CBills", CBills );

	// save the current mission group
	file.writeIdLong( "Group", currentStage );
	int count = 0;
	char header[32];

	if ( currentStage < groupCount )
	{

		// save the missions completed thus far in the mission group
		MissionGroup* pGroup = &groups[currentStage];

		file.writeIdBoolean( "BigMoviePlayed", pGroup->bigVideoShown);

		// write out the name of the mission, for ease of filling dialog
		MissionInfo* pInfo = pGroup->infos[currentMission];
		file.writeIdString( "MissionName", pInfo->missionDescriptiveName );
		file.writeIdString( "MissionFileName", pInfo->fileName );

		int curMission = 0;
		for ( MISSION_LIST::EIterator iter = pGroup->infos.Begin(); !iter.IsDone(); iter++, curMission++ )
		{
			if ( (*iter)->completed )
			{
				sprintf( header, "Mission%d", count );
				file.writeIdLong( header, curMission );
				count++;
			}
		}
	}

	file.writeIdLong( "CompletedMissions", count );


	file.writeBlock( "AdditionalPurchaseFiles" );
	int i = 0;
	for ( FILE_LIST::EIterator fIter = additionalPurchaseFiles.Begin(); !fIter.IsDone(); fIter++ )
	{
		sprintf( header, "File%d", i );

		file.writeIdString( header, (*fIter) );
		i++;
	}

	// only a campaign with a rule that is not stock gains the block, so a
	// default campaign saves as it always has
	mc2::rules::saveRules( file, rules );
	weaponSupply.save( file );




}

long LogisticsMissionInfo::getAvailableMissions( const char** missions, int& numberOfEm )
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
	{
		numberOfEm = 0;
		return 0;
	}

	int count = 0;
	int maxOut = numberOfEm;

	MISSION_LIST::EIterator iter = pGroup->infos.Begin();
	while( !iter.IsDone() )
	{
		if ( !(*iter)->completed && !(*iter)->hidden )
		{
			if ( count < maxOut )
			{
				missions[count] = (*iter)->fileName;
			}

			count++;

		}
		iter++;
	}

	numberOfEm = count;

	if ( count > maxOut )
	{
		return NEED_BIGGER_ARRAY;
	}

	return 0;
}

long LogisticsMissionInfo::getCurrentMissions( const char** missions, int& numberOfEm )
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
	{
		numberOfEm = 0;
		return 0;
	}

	int count = 0;
	int maxOut = numberOfEm;

	MISSION_LIST::EIterator iter = pGroup->infos.Begin();
	while( !iter.IsDone() )
	{
		if ( !(*iter)->hidden )
		{
			if ( count < maxOut )
			{
				missions[count] = (*iter)->fileName;
			}

			count++;
		}

		iter++;
	}

	numberOfEm = count;

	if ( count > maxOut )
	{
		return NEED_BIGGER_ARRAY;
	}

	return 0;
}
long LogisticsMissionInfo::setNextMission( const char* missionName )
{
	if ( !missionName || !strlen( missionName ) )
		return -1;
	if ( bMultiplayer )
	{
			EString path = missionPath;
			path += missionName;
			path += ".fit";

			currentMission = 0;
			currentStage = 0;
			MissionInfo* pInfo = groups[0].infos[0];
				
			pInfo->fileName = missionName;
			pInfo->completed = 0;
			pInfo->playPurchasing = true;

			currentMissionName = missionName;
			
				
			FitIniFile missionFile;
			
			if ( NO_ERR != missionFile.open( (char*)(const char*)path ) )
			{
				char errorStr[256];
				snprintf(errorStr,sizeof(errorStr), "couldn't open file %s", missionName );
				Assert( 0, 0, errorStr );
				return -1;
			}

			readMissionInfo( missionFile, pInfo );
	
//			result = missionFile.readIdLong( "MaximumNumberOfTeams", maxTeams );
//			result = missionFile.readIdLong( "MaximumNumberOfPlayers", maxPlayers );
			
			MC2Player* pPlayerInfo =MPlayer->getPlayerInfo( MPlayer->commanderID );;
			if ( pPlayerInfo )
			{
				pInfo->resourcePoints = MPlayer->missionSettings.resourcePoints;
				pInfo->additionalCBills = pPlayerInfo->cBills;
				// need to put dropweight in here as sooon as we have it
				
			}

			pInfo->dropWeight = MPlayer->missionSettings.dropWeight;
			missionFile.close();	

			CBills = pInfo->additionalCBills;

			pInfo->enableAirStrike = MPlayer->missionSettings.airStrike;
			pInfo->enableArtilleryPiece = MPlayer->missionSettings.guardTower;
			pInfo->enableRepairTruck = MPlayer->missionSettings.repairVehicle;
			pInfo->enableSensorStrike = MPlayer->missionSettings.sensorProbe;
			pInfo->enableScoutCopter = MPlayer->missionSettings.scoutCopter;
			pInfo->enableMineLayer = MPlayer->missionSettings.mineLayer;
			pInfo->enableSalavageCraft = MPlayer->missionSettings.recoveryTeam;
	}
	else
	{
		MissionGroup* pGroup = currentGroup();
		if ( !pGroup )
			return INVALID_MISSION;

		int count = 0;
		bool bFound = 0;

		MISSION_LIST::EIterator iter = pGroup->infos.Begin();
		while( !iter.IsDone() )
		{
			if ( !(*iter)->hidden && ( S_stricmp( (*iter)->fileName, missionName ) == 0 ) )
			{
				bFound = 1;
			
				if ( (*iter)->completed )
				{
					return MISSION_ALREADY_DONE;
				}
				else
				{
					if ( currentMission != -1 )
					{
						MissionInfo* pInfo = pGroup->infos[currentMission];
						if ( !(pInfo)->completed )
							CBills -= pInfo->additionalCBills;
					}
		
					currentMission = count;
					currentMissionName = (*iter)->fileName;
					currentMissionName.Remove( EString(".fit") );
					CBills += (*iter)->additionalCBills;
				}

				break;
			}
			count++;
			iter++;
		}

		if ( !bFound )
			return INVALID_MISSION;
	}

	

	return 0;

}

void LogisticsMissionInfo::setSingleMission( const char* missionFileName )
{
	clear();
	bMultiplayer = true;
	groups = new MissionGroup[1];

	currentStage = 0;

	MissionInfo* pInfo = new MissionInfo();	// () zeroes the flags not set below
	groups[0].infos.Append( pInfo );

	groups[0].operationFileName = "MCL_CM_Op1_1.fit";
	groups[0].ablBrainName = "";
	groups[0].bigVideoName = "";
	groups[0].bigVideoShown = true;
	groups[0].logisticsTuneId = 0;
	groups[0].numberToBeCompleted = 1;
	groups[0].videoFileName = "";

	groupCount = 1;


	
	EString path = missionPath;
	path += missionFileName;
	path += ".fit";

	currentMission = 0;
	currentStage = 0;
		
	pInfo->fileName = missionName;
	pInfo->completed = 0;
	pInfo->playMissionSelection = 0;
	pInfo->playPurchasing = true;
	// was never set: skipLogistics() read an uninitialised bool (UBSan), and
	// single missions only showed logistics because it was usually non-zero
	pInfo->playLogistics = true;
	pInfo->playSalvage = 0;
	pInfo->playPilotPromotion = 0;

	currentMissionName = missionFileName;
	
		
	FitIniFile missionFile;
	
	if ( NO_ERR != missionFile.open( (char*)(const char*)path ) )
	{
		char errorStr[256];
		snprintf(errorStr,sizeof(errorStr), "couldn't open file %s", missionName );
		Assert( 0, 0, errorStr );
		return;
	}


	readMissionInfo( missionFile, pInfo );

	// readMissionInfo read both, or gave the drop weight a campaign mission gets
	if ( !pInfo->additionalCBills )
		pInfo->additionalCBills = 1200 * pInfo->dropWeight + 100000;
	CBills = pInfo->additionalCBills;
	
}

long LogisticsMissionInfo::getCurrentMissionId( )
{
	long missionId = 0;
	for (long i=0;i<=lastStage;i++)
	{
		MissionGroup* pGroup = &groups[i];

		if (i == lastStage)
		{
			missionId += lastMission;
		}
		else
		{
			long count = 0;
			MISSION_LIST::EIterator iter = pGroup->infos.Begin();
			while( !iter.IsDone() )
			{
				count++;
				iter++;
			}

			missionId += count;
		}
	}

	return missionId;
}

void LogisticsMissionInfo::setMissionComplete( )
{
	if ( currentStage >= groupCount )
	{
		return;
	}

	//Needed to tell pilots which mission they just completed.
	lastStage = currentStage;
	lastMission = currentMission;
	lastMissionName = currentMissionName;

	MissionGroup* pGroup = &groups[currentStage];
	if ( pGroup && currentMission > -1 )
	{
		CBills += pGroup->infos[currentMission]->additionalCBills;
	}
	int count = 0;
	int numberCompleted = 0;
	bool bAllMandatoryCompleted = 1;
	int nextAvailableMission = -1;

	// figure out whether to go to the next stage orn not
	MISSION_LIST::EIterator iter = pGroup->infos.Begin();
	while( !iter.IsDone() )
	{
		if ( currentMission == count )
		{
			(*iter)->completed = 1;
		}
		if ( (*iter)->completed )
		{
			numberCompleted ++;
		}
		else 
		{
			if ( nextAvailableMission == -1 )
				nextAvailableMission = count;

			if ( (*iter)->mandatory )
				bAllMandatoryCompleted = 0;
		}
				
		count++;
		iter++;
	}

	if ( numberCompleted >= pGroup->numberToBeCompleted  )
	{
		if ( bAllMandatoryCompleted )
		{
			currentStage++;
			currentMission = 0;
		}
		else 
		{
			MISSION_LIST::EIterator iter = pGroup->infos.Begin();
			while( !iter.IsDone() )
			{
				if ( (*iter)->hidden ) // use the hidden video file name for this
				{
					if ( (*iter)->videoName.Length() )
					{
						pGroup->videoFileName = (*iter)->videoName;
						pGroup->videoShown = 0;
					}
				}
				(*iter)->hidden = 0;
				iter++;
			}
			currentMission = nextAvailableMission;
		}
	}
	else
	{
		gosASSERT( nextAvailableMission != -1 );
		currentMission = nextAvailableMission;
	}

	if ( currentStage < groupCount )
	{
		// a hidden mission cannot be chosen: one that can, if there is one
		MissionGroup& next = groups[currentStage];
		if ( next.infos[currentMission]->hidden )
		{
			long index = 0;
			for ( MISSION_LIST::EIterator open = next.infos.Begin(); !open.IsDone(); open++, index++ )
			{
				if ( !(*open)->hidden && !(*open)->completed )
				{
					currentMission = index;
					break;
				}
			}
		}
		currentMissionName = next.infos[currentMission]->fileName;
	}
}

LogisticsMissionInfo::MissionInfo::~MissionInfo()
{
}

const EString& LogisticsMissionInfo::getCurrentPurchaseFile() const
{
	MissionInfo* pInfo = currentInfo();
	static const EString empty;
	if ( !pInfo )
		return empty;

	return pInfo->purchaseFileName;
}

long LogisticsMissionInfo::getCurrentDropWeight() const
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return 10000;

	return pInfo->dropWeight;
}

const char* LogisticsMissionInfo::getCurrentOperationFile() const
{
	MissionGroup* pGroup = currentGroup();

	if ( pGroup )
		return pGroup->operationFileName;

	return NULL;
	
}

const char* LogisticsMissionInfo::getCurrentVideo() const
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
		return NULL;

	MissionInfo* pInfo = currentInfo();
	if ( pInfo && pInfo->videoName.Length() )
		return pInfo->videoName;
	return pGroup->videoFileName;	
}

long LogisticsMissionInfo::getCurrentLogisticsTuneId()
{
	//sebi: ORIG BUG FIX: when campaign is finished currentStage is increased and finally reaches groupCount
	// (currentGroup() is then NULL)
	MissionGroup* pGroup = currentGroup();

	if ( pGroup )
		return pGroup->logisticsTuneId;	

	return -1;
}

const char*	LogisticsMissionInfo::getCurrentMissionDescription() const
{
	MissionInfo* pInfo = currentInfo();

	if ( pInfo )
		return pInfo->description;	

	return NULL;
}

bool LogisticsMissionInfo::getMissionAvailable( const char* missionName )
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
		return false;

	for ( int i = 0; i < pGroup->infos.Count(); i++ )
	{
		if ( pGroup->infos[i]->fileName.Compare( missionName ) == 0 )
		{
			return !pGroup->infos[i]->completed;
		}
	}
	return false;
}

const char* LogisticsMissionInfo::getCurrentMissionFriendlyName() const
{
	MissionInfo* pInfo = currentInfo();

	if ( pInfo )
		return pInfo->missionDescriptiveName;	

	return NULL;

}

const char* LogisticsMissionInfo::getCurrentABLScriptName() const
{
	MissionGroup* pGroup = currentGroup();

	if ( pGroup )
		return pGroup->ablBrainName;

	return NULL;
}

const char* LogisticsMissionInfo::getMissionFriendlyName( const char* missionName ) const
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
		return nullptr;

	for ( int i = 0; i < pGroup->infos.Count(); i++ )
	{
		if ( pGroup->infos[i]->fileName.Compare( missionName ) == 0 )
		{
			return pGroup->infos[i]->missionDescriptiveName;
		}
	}
	return NULL;
}

int		LogisticsMissionInfo::getCurrentRP() const
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return 0;
	return pInfo->resourcePoints;

}

const char*			LogisticsMissionInfo::getCurrentBigVideo() const
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
		return nullptr;

	if ( pGroup->bigVideoShown )
		return NULL;

	pGroup->bigVideoShown = true;
	return pGroup->bigVideoName;
		
}
const char*			LogisticsMissionInfo::getFinalVideo() const
{
	return finalVideoName;
}

bool LogisticsMissionInfo::isLastMission() const
{
	if ( currentStage < 0 || currentStage != groupCount - 1 || currentMission < 0 )
		return false;

	// the current mission counted as done, as setMissionComplete does
	const MissionGroup* pGroup = &groups[currentStage];
	int count = 0;
	int numberCompleted = 0;
	bool bAllMandatoryCompleted = true;
	for ( MISSION_LIST::EConstIterator iter = pGroup->infos.Begin(); !iter.IsDone(); iter++, count++ )
	{
		if ( (*iter)->completed || count == currentMission )
			numberCompleted++;
		else if ( (*iter)->mandatory )
			bAllMandatoryCompleted = false;
	}
	return numberCompleted >= pGroup->numberToBeCompleted && bAllMandatoryCompleted;
}

bool LogisticsMissionInfo::campaignOver() const
{
	return currentStage == groupCount;
}

void		LogisticsMissionInfo::setMultiplayer()
{
	clear();
	bMultiplayer = true;
	groups = new MissionGroup[1];

	currentStage = 0;

	MissionInfo* pInfo = new MissionInfo;
	groups[0].infos.Append( pInfo );

	currentMission = 0;
	groupCount = 1;


			

}
void		LogisticsMissionInfo::setPurchaseFile( const char* fileName )
{
	gosASSERT( bMultiplayer) ;

	MissionInfo* pInfo = groups[0].infos[0];

	pInfo->purchaseFileName = missionPath;
	pInfo->purchaseFileName += fileName;
	pInfo->purchaseFileName += ".fit";
}

int			LogisticsMissionInfo::getAdditionalPurachaseFiles( const char** list, long& maxCount )
{
	if ( maxCount >=  additionalPurchaseFiles.Count() )
	{
		long i = 0;
		
		for ( FILE_LIST::EIterator iter = additionalPurchaseFiles.Begin(); !iter.IsDone(); iter++ )
		{
			list[i++] = *iter;	
		}
	}

	maxCount = additionalPurchaseFiles.Count();

	return additionalPurchaseFiles.Count();
}
// The purchase files of the missions already played: every mission of the groups
// before the current one (a save only records the current group's completed
// missions), and the completed ones of the current group.
int					LogisticsMissionInfo::getPlayedPurchaseFiles( const char** list, int maxCount ) const
{
	int count = 0;
	for ( long i = 0; i <= currentStage && i < groupCount; i++ )
	{
		for ( MISSION_LIST::EIterator iter = groups[i].infos.Begin(); !iter.IsDone(); iter++ )
		{
			if ( ( i < currentStage || (*iter)->completed ) && count < maxCount )
				list[count++] = (*iter)->purchaseFileName;
		}
	}

	return count;
}

void				LogisticsMissionInfo::addBonusPurchaseFile( const char* fileName )
{
	if ( !fileName )
		return;

	char* pNewFile = new char[strlen( fileName )+1];
	strcpy( pNewFile, fileName ); 

 	additionalPurchaseFiles.Append( pNewFile );
}

bool	LogisticsMissionInfo::skipLogistics()
{
	if ( MPlayer )
		return 0;

	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return !pInfo->playLogistics;

}
bool	LogisticsMissionInfo::skipPilotReview()
{
	// need to subtract a mission, since we already set this one complete if we
	// got here
	MissionInfo* pInfo = getPreviousMission();
	if ( !pInfo )
		return 0;
	return !pInfo->playPilotPromotion;
	

}
bool	LogisticsMissionInfo::skipSalvageScreen()
{
	// need to subtract a mission, since we already set this one complete if we
	// got here
	MissionInfo* pInfo = getPreviousMission();
	if ( !pInfo )
		return 0;
	
	return !pInfo->playSalvage;

}
bool	LogisticsMissionInfo::skipPurchasing()
{
	if ( MPlayer )
		return 0;

	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return !pInfo->playPurchasing;
}

// The mission just completed, as setMissionComplete recorded it, or NULL
// before one is. Completing a mission can move currentMission back to an
// earlier open slot, or on to the next group, so it was guessed wrong from
// the current slot (Vulkan remaster af81230e8).
LogisticsMissionInfo::MissionInfo* LogisticsMissionInfo::getPreviousMission()
{
	if ( !lastMissionName.Length() )
		return NULL;
	return infoAt( lastStage, lastMission );
}

bool LogisticsMissionInfo::isSingleMission() const
{
	if ( groupCount == 1 )
	{
		if ( groups[0].infos.Count() == 1 )
			return 1;
	}

	return 0;
}

bool LogisticsMissionInfo::	showChooseMission()
{
	if ( MPlayer )
		return 0;

	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->playMissionSelection;

}

bool	LogisticsMissionInfo::canHaveSalavageCraft()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableSalavageCraft;

}

bool LogisticsMissionInfo::canHaveMC2XSupport( int missionSwitch )
{
	if ( missionSwitch < 0 || missionSwitch >= mc2xsupport::kSwitchCount )
		return false;
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableMC2XSupport[missionSwitch];
}

bool LogisticsMissionInfo::canHaveRepairTruck()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableRepairTruck;
}
bool	LogisticsMissionInfo::canHaveScoutCopter()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableScoutCopter;
}
bool	LogisticsMissionInfo::canHaveArtilleryPiece()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableArtilleryPiece;
}
bool	LogisticsMissionInfo::canHaveAirStrike()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableAirStrike;
}
bool	LogisticsMissionInfo::canHaveSensorStrike()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableSensorStrike;
}
bool	LogisticsMissionInfo::canHaveMineLayer()
{
	MissionInfo* pInfo = currentInfo();
	if ( !pInfo )
		return false;
	return pInfo->enableMineLayer;
}

bool LogisticsMissionInfo::getVideoShown()
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
		return false;
	return pGroup->videoShown;

}

void LogisticsMissionInfo::setVideoShown()
{
	MissionGroup* pGroup = currentGroup();
	if ( !pGroup )
		return;
	pGroup->videoShown = true;

}






//*************************************************************************************************
// end of file ( LogisticsMissionInfo.cpp )
