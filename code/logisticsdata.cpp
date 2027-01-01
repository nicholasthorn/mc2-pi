#define LOGISTICSDATA_CPP
/*************************************************************************************************\
LogisticsData.cpp			: Implementation of the LogisticsData component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#include"logisticsdata.h"
#include"campaignstart.h"
#include"file.h"
#include"logisticserrors.h"
#include"cmponent.h"
#include"paths.h"
#include"warrior.h"
#include"../resource.h"
#include"malloc.h"
#include"logisticsmissioninfo.h"
#include"logisticsscreen.h"
#include"packet.h"
#include"movobj.h"
#include"typename.h"
#include"gamesound.h"
#include"prefs.h"
#include"missionresults.h"
#include<zlib.h>
#include"mc2xart.h"
#include"logistics_files.h"
#include"utils/mc2log.h"
#include"economy_rules.h"
#include"missionoutcome.h"
#include"campaignsavecheck.h"
#include"weapon_supply.h"
#include"movesavebounds.h"
#include<algorithm>

#ifndef VIEWER
#include"multplyr.h"
#include"chatwindow.h"
// wolfman-MC2X campaign globals, saved with the campaign
#include"campaignglobals.h"
#else
	bool MissionResults::FirstTimeResults = false;
#endif

extern CPrefs prefs;

//----------------------------------------------------------------------
// WARNING!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
//PLEASE CHANGE THIS IF THE SAVEGAME FILE FORMAT CHANGES!!!!!!!!!!!!!
long SaveGameVersionNumber = 10004;
//----------------------------------------------------------------------

LogisticsData* LogisticsData::instance = NULL;

//*************************************************************************************************
LogisticsData::LogisticsData()
{
	gosASSERT( !instance );
	instance = this;
	resourcePoints = 0;

	currentlyModifiedMech = 0;
	oldVariant = 0;
	missionInfo = 0;
	rpJustAdded = false;
	salvageCraftOverride = -1;
	repairTruckOverride = -1;
	artilleryPieceOverride = -1;
	deployerOverride = -1;

	bNewMechs = bNewWeapons = bNewPilots = 0;
}

LogisticsData::~LogisticsData()
{
	for( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
	{
		delete( *iter );
	}

	for ( VEHICLE_LIST::EIterator vIter = vehicles.Begin(); !vIter.IsDone(); vIter++ )
	{
		delete (*vIter );
	}

	for ( MECH_LIST::EIterator mIter = inventory.Begin(); !mIter.IsDone(); mIter++ )
	{
		delete (*mIter);
	}

	variants.Clear();
	vehicles.Clear();

	delete missionInfo;
	missionInfo = NULL;

#ifndef VIEWER
	ChatWindow::static_destroy();
#endif
}

//*************************************************************************************************
void LogisticsData::init()
{
	if ( components.Count() ) // already been initialized
	{
		return;
	}
	
	initComponents();
	initPilots();
	initVariants();

	missionInfo = new LogisticsMissionInfo;

	FitIniFile file;
	if ( NO_ERR != file.open( "data" PATH_SEPARATOR "campaign" PATH_SEPARATOR "campaign.fit" ) )
	{
		Assert( 0, 0, "coudln't find the campaign file\n" );
	}
	missionInfo->init( file );
	missionInfo->setRules( prefs.gameRules );

	// temporary, just so we can test
	int count = 32;
	const char* missionNames[32];
	missionInfo->getAvailableMissions( missionNames, count );

	// a campaign file with no group gives no mission, and missionNames[0] is unset
	if ( count > 0 )
		setCurrentMission( missionNames[0] );
}

//*************************************************************************************************
void LogisticsData::initComponents()
{
	char componentPath[1024];
	MasterComponent::tableFileName( componentPath, sizeof( componentPath ) );

	
	File componentFile;
#ifdef _DEBUG
	int result = 
#endif
		componentFile.open( componentPath );
	gosASSERT( result == NO_ERR );

	BYTE* data = new BYTE[componentFile.getLength()];

	componentFile.read( data, componentFile.getLength() );


	File dataFile;
	dataFile.open( (char*)data, componentFile.getLength() );

	componentFile.close();
	
	BYTE line[1024];
	char* pLine = (char*)line;

	// skip the first line
	dataFile.readLine(line, sizeof(line) - 1);	// readLine terminates past maxLength

	int		Ammo[512];
	memset( Ammo, 0, sizeof ( int ) * 512 );


	LogisticsComponent tmpComp;
	int counter = 0;
	while(true)
	{
		int result = dataFile.readLine( line, 1023 );

		if ( result < 2 || result == 0xBADF0008 || result > 1024  )
			break;

		components.Append( tmpComp );

		LogisticsComponent& tmp = components.GetTail();

		if ( -1 == tmp.init( pLine ) ) // failure
		{
			Ammo[counter] = (long)tmp.getRecycleTime();
			components.DeleteTail();
		}

		counter++;
	}
	
	// fix up ammo
	for ( COMPONENT_LIST::EIterator iter = components.Begin(); !iter.IsDone(); iter++ )
	{
		if ((*iter).getAmmo() )
		{
			(*iter).setAmmo( Ammo[(*iter).getAmmo()] );
		}
	}

	delete [] data;
	data = NULL;
}

//*************************************************************************************************
void LogisticsData::initPilots()
{

	pilots.Clear();

	char pilotPath[512];
	pilotListFileName( pilotPath, sizeof( pilotPath ) );

	int id = 1;

	for ( const std::string& pilotName : mc2::pilotNames( pilotPath ) )
	{
		LogisticsPilot tmpPilot;
		pilots.Append( tmpPilot );
		LogisticsPilot& pilot = pilots.GetTail();
		pilot.id = id;

		if ( -1 == pilot.init( pilotName.c_str() ) )
			pilots.DeleteTail();

		id++;

	}
}

// folder + stockFile, or MC2X's name for it (mc2xart.h)
static void dataFilePath( char* path, size_t pathSize, const char* folder, const char* stockFile )
{
	char name[128];
	stockOrMC2XFileName( folder, stockFile, name, sizeof( name ) );
	snprintf( path, pathSize, "%s%s", folder, name );
}

void LogisticsData::inventoryFileName( char* path, size_t pathSize )
{
	dataFilePath( path, pathSize, artPath, "buildings.csv" );
}

void LogisticsData::pilotListFileName( char* path, size_t pathSize )
{
	dataFilePath( path, pathSize, objectPath, "pilots.csv" );
}

void LogisticsData::initVariants()
{
	char variantPath[512];
	inventoryFileName( variantPath, sizeof( variantPath ) );


	CSVFile variantFile;
	variantFile.open( variantPath );

	FullPathFileName pakPath;
	pakPath.init( objectPath, "Object2", ".pak" );

	PacketFile pakFile;
	
	if ( NO_ERR !=pakFile.open( pakPath ) )
	{
		char errorStr[256];
		sprintf( errorStr, "couldn't open file %s", (const char*)pakPath );
		Assert( 0, 0, errorStr );
	}


	int chassisID = 0;

	char tmpStr[256];

	int i = 1;
	while( true )
	{
		long fitID;

		int retVal = variantFile.readString( i, 4, tmpStr, 256 );
		
		if ( retVal != 0 )
			break;

		if ( S_stricmp( tmpStr, "VEHICLE" ) == 0 )
		{
			float scale;
			variantFile.readFloat( i, 11, scale );
			if ( scale )
			{
				variantFile.readLong( i, 5, fitID );
				addVehicle( fitID, pakFile, scale);
			}
			i++;
			continue;
		}
		if ( S_stricmp( tmpStr, "MECH" ) != 0 )
		{
		
			float scale;
			if ( NO_ERR == variantFile.readFloat( i, 11, scale ) && scale )
			{
				variantFile.readLong( i, 5, fitID );
				addBuilding( fitID, pakFile, scale );
			}
			
			i++;
			continue;

		}
		
		float scale;
		if ( NO_ERR != variantFile.readFloat( i, 11, scale ))
			scale = 1.0;

		variantFile.readLong( i, 5, fitID );

		variantFile.readString( i, 1, tmpStr, 256 );
		const std::string sheet = mc2::mechSheetPath( tmpStr );

		CSVFile mechFile;
		if ( NO_ERR != mechFile.open( sheet.c_str() ) )
		{
			char error[256];
			snprintf(error,sizeof(error), "couldn't open file %s", sheet.c_str() );
			Assert( 0, 0, error );
			return;
		}

		LogisticsChassis* chassis = new LogisticsChassis();
		chassis->init( &mechFile, chassisID++ );
		chassis->setFitID(fitID);
		chassis->setScale( scale );
		long groupID = 0;
		if ( NO_ERR == variantFile.readLong( i, 2, groupID ) )
			chassis->setGroupID( groupID );

		int row = 23;
		char buffer[256];
		int varCount = 0;
		while( NO_ERR == mechFile.readString( row, 2, buffer, 256 ) )
		{
			LogisticsVariant* pVariant = new LogisticsVariant;
			
			if ( 0 == pVariant->init( &mechFile, chassis, varCount++ ) )
				variants.Append( pVariant );
			else
				delete pVariant;

			row += 97;
		}

		i++;

	}
}

void LogisticsData::addVehicle( long fitID, PacketFile& objectFile, float scale )
{
	// the pak packet, or the Omnitech type's loose .fit
	FitIniFile file;
	if ( NO_ERR != openTypeProfile( fitID, file, &objectFile ) )
		return;

	{
		LogisticsVehicle* pVehicle = new LogisticsVehicle;

		pVehicle->init( file );
		pVehicle->setScale( scale );
		vehicles.Append( pVehicle );
	}
}


//*************************************************************************************************
void LogisticsData::RegisterFunctions()
{
	

}

//*************************************************************************************************
void LogisticsData::UnRegisterFunctions()
{

}


int LogisticsData::getAvailableComponents( LogisticsComponent** pComps, int& maxCount )
{
	int retVal = 0;
	
	int i = 0;
	for ( COMPONENT_LIST::EIterator iter = components.Begin(); 
		!iter.IsDone(); iter++ )
		{
			if ( (*iter).isAvailable()  )
			{
				if ( i < maxCount )
					pComps[i]	= &(*iter);	
				else 
					retVal = NEED_BIGGER_ARRAY;
				++i;

				
			}
		}

	maxCount = i;

	return retVal; 

}
int	LogisticsData::getAllComponents( LogisticsComponent** pComps, int& maxCount )
{
	int retVal = 0;
	
	int i = 0;
	for ( COMPONENT_LIST::EIterator iter = components.Begin(); 
		!iter.IsDone(); iter++ )
		{
			if ( i < maxCount )
					pComps[i]	= &(*iter);	
				else 
					retVal = NEED_BIGGER_ARRAY;
				++i;
		}

	maxCount = std::min<int>( i, maxCount );	// what the array has

	return retVal; 
}




int LogisticsData::getPurchasableMechs( LogisticsVariant** array, int& count )
{
	long retVal = 0;
	long arraySize = count;

	count = 0;
	for( VARIANT_LIST::EIterator iter = instance->variants.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->isAvailable() )
		{
			if ( count >= arraySize )
			{
				retVal =  NEED_BIGGER_ARRAY; // keep counting
			}
			else
			{
				array[count] = (*iter);
			}

			(count)++;	
		}
	}

	count = std::min<int>( count, arraySize );	// what the array has
	return retVal;

}




int LogisticsData::purchaseMech( LogisticsVariant* pVariant )
{
	if ( !pVariant )
		return -1;

	int RP = pVariant->getCost();

	if ( missionInfo->getCBills() - RP >= 0 )
	{
		int count = instance->createInstanceID( pVariant );
		LogisticsMech* pMech = new LogisticsMech( pVariant, count );
		instance->inventory.Append( pMech );
		missionInfo->decrementCBills( pVariant->getCost() );
		return 0;
	}

	return NOT_ENOUGH_RESOURCE_POINTS;
}

int LogisticsData::canPurchaseMech( LogisticsVariant* pVar )
{
	if ( !pVar )
		return INVALID_ID;

	int RP = pVar->getCost();

	if ( missionInfo->getCBills() - RP >= 0 )
	{
		return 0;
	}

	return NOT_ENOUGH_RESOURCE_POINTS;

}



int LogisticsData::sellMech( LogisticsMech* pVar )
{
	if ( !pVar )
		return -1;

	for ( MECH_LIST::EIterator iter = instance->inventory.End(); !iter.IsDone(); iter-- )
	{
		if ( (*iter)->getForceGroup() )
			continue;
		if ( (*iter)->getVariant() == pVar->getVariant() )
		{
			int cost = ((*iter))->getCost();
			(*iter)->setPilot( NULL );
			delete *iter;
			instance->inventory.Delete( iter );

			missionInfo->incrementCBills( cost );
			return 0;
		}
	}

	return -1;
}

int LogisticsData::removeVariant( const char* varName )
{
	if ( !varName )
		return -1;

	LogisticsVariant* pVar = 0;

	if ( currentlyModifiedMech->getName() == varName || oldVariant->getName() == varName )
		return -1;

    VARIANT_LIST::EIterator vIter = variants.Begin();
	for ( ; !vIter.IsDone(); vIter++ )
	{
		if ( (*vIter)->getName().Compare( varName, 0 ) == 0 )
		{
			pVar = (*vIter );
			break;
		}
	}

	if ( !pVar )
	{
		return INVALID_VARIANT;
	}

    
	for (MECH_LIST::EIterator iter = instance->inventory.End(); !iter.IsDone(); iter-- )
	{
		if ( (*iter)->getVariant() == pVar )
		{
			return VARIANT_IN_USE;
		}
	}

	delete pVar;
	variants.Delete( vIter );

	return 0;
}



int LogisticsData::createInstanceID( LogisticsVariant* pVar )
{
	int count = -1;
	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( pVar->getVariantID() == (*iter)->getVariantID() ) 
		{
			int tmp = (*iter)->getInstanceID();
			if ( tmp > count )
				count = tmp;
		}
	}
	return count + 1;
}

LogisticsVariant* LogisticsData::getVariant( int ID )
{
	for ( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getID() == (ID & 0x00ffffff) )
		{
			return *iter;
		}
	}

	if ( instance->currentlyModifiedMech && ID == instance->currentlyModifiedMech->getID() )
		return instance->currentlyModifiedMech->getVariant();

	return NULL;
}

LogisticsMech*	LogisticsData::getMech( int ID )
{
	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getID() == ID )
			return (*iter );
	}

	return NULL;
}




int LogisticsData::addMechToForceGroup( LogisticsMech* pMech, int slot )
{
	if ( !pMech )
		return -1;

	if ( slot > 12 )
		return -1;

	if ( pMech && !pMech->getForceGroup() )
	{
		pMech->setForceGroup( slot );
		return 0;
	}
	else // find another of the same variant
	{

		LogisticsMech* pNewMech = getMechWithoutForceGroup( pMech );
		if ( pNewMech )
		{
			pNewMech->setForceGroup( slot );
			return 0;
		}
	}
	return -1;
}

int		LogisticsData::removeMechFromForceGroup( int slot )
{
	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getForceGroup() == slot )
		{
			(*iter)->setForceGroup( 0 );
			(*iter)->setPilot( 0 );
			return 0;
		}
	}

	return -1;

}

LogisticsMech*		LogisticsData::getMechWithoutForceGroup( LogisticsMech* pMech )
{
	if ( !pMech->getForceGroup() )
		return pMech;

	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
		{
			if ( (*iter)->getVariant() == pMech->getVariant() && !(*iter)->getForceGroup() )
			{
				return (*iter);
				
			}
		}
	
	return NULL;
}
int LogisticsData::removeMechFromForceGroup( LogisticsMech* pMech, bool bRemovePilot )
{
	if ( !pMech )
		return -1;

	if ( pMech && pMech->getForceGroup() )
	{
		pMech->setForceGroup( 0 );
		// no mechs in inventory have pilots
		if ( bRemovePilot )
			pMech->setPilot( 0 );
		return 0;
	}

	// find similar one
	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getVariant() == pMech->getVariant() && (*iter)->getForceGroup() )
		{
			(*iter)->setForceGroup( 0 );

			if ( bRemovePilot )
				pMech->setPilot( 0 );

			return 0;
		}
	}
	return -1;
}

LogisticsPilot* LogisticsData::getFirstAvailablePilot()
{
	for ( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone(); iter++  )
	{
		 bool bIsUsed = false;
		 for ( MECH_LIST::EIterator mIter = inventory.Begin(); !mIter.IsDone(); mIter++ )
		 {
			LogisticsPilot* pPilot = (*mIter)->getPilot();
			if ( pPilot && pPilot->getID() == (*iter).getID() )
			{
				bIsUsed = true;
				break;
			}
		 }
		 if ( !bIsUsed )
		 {
			 return &(*iter);
		 }
	}

	return NULL;

}



// GetAvailableMissions( char** missionNames, long& count )
int LogisticsData::getAvailableMissions( const char** missionNames, long& count )
{
	int numberOfEm = 0;

	// first figure out how many there are
	missionInfo->getAvailableMissions( 0, numberOfEm );

	// next make sure the array is big enough
	if ( count < numberOfEm )
		return NEED_BIGGER_ARRAY;

	missionInfo->getAvailableMissions( missionNames, numberOfEm );
	count= numberOfEm;
	
	return 0;



}

int LogisticsData::getCurrentMissions( const char** missionNames, long& count )
{
	int numberOfEm = 0;

	// first figure out how many there are
	missionInfo->getCurrentMissions( 0, numberOfEm );

	// next make sure the array is big enough
	if ( count < numberOfEm )
		return NEED_BIGGER_ARRAY;

	numberOfEm = count;

	missionInfo->getCurrentMissions( missionNames, numberOfEm );
	count= numberOfEm;
	
	return 0;



}

bool LogisticsData::getMissionAvailable( const char* missionName )
{
	return missionInfo->getMissionAvailable( missionName );
}


// SetCurrentMission( char* missionName )
int LogisticsData::setCurrentMission( const char* missionName )
{
	long result = missionInfo->setNextMission( missionName );

	if ( result == NO_ERR )
	{
		// if we made it this far
		updateAvailability();

		resourcePoints = missionInfo->getCurrentRP();

		removeDeadWeight();
	}


	

	return result;
}

void LogisticsData::removeDeadWeight()
{
	int maxDropWeight = getMaxDropWeight();
	int curDropWeight = getCurrentDropWeight();

	int i = 12;
	while ( curDropWeight > maxDropWeight )
	{
		LogisticsData::removeMechFromForceGroup( i );
		i--;

		curDropWeight = getCurrentDropWeight();

		if ( i == 0 )
			break;
	}
}

int		LogisticsData::setCurrentMission( const EString& missionName )
{
	return setCurrentMission( (const char*)missionName );
}


void	LogisticsData::getForceGroup( EList<LogisticsMech*, LogisticsMech*>& newList )
{
	int count = 0;

	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( count > 11 )
			break;

		if ( (*iter)->getForceGroup() )
		{
			newList.Append( (*iter) );
			count++;
		}
	}
}

void	LogisticsData::getInventory( EList<LogisticsMech*, LogisticsMech*>& newList )
{
	for ( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{

		newList.Append( (*iter) );
	}
}


LogisticsMech*	LogisticsData::addMechToInventory( LogisticsVariant* pVar, LogisticsPilot* pPilot, int ForceGroup,
										  bool bSubtractPts)
{
	if ( pVar )
	{
		int count = instance->createInstanceID( pVar );
		LogisticsMech* pMech = new LogisticsMech( pVar, count );
		inventory.Append( pMech );
		pMech->setForceGroup( ForceGroup );
		if ( pPilot && !pPilot->isDead() )
			pMech->setPilot( pPilot );
		if ( ForceGroup > -1 && ForceGroup < 13 )
			pMech->setForceGroup( ForceGroup );
		if ( bSubtractPts )
			missionInfo->decrementCBills( pMech->getCost() );
		return pMech;
	}
	return NULL;
}
void	LogisticsData::addMechToInventory( LogisticsVariant* pVar, int addToForceGroup, 
										  LogisticsPilot* pPilot,
										  unsigned long baseColor,
										  unsigned long highlight1,
										  unsigned long highlight2 )
{
	if ( pVar )
	{
		int count = instance->createInstanceID( pVar );
		LogisticsMech* pMech = new LogisticsMech( pVar, count );
		inventory.Append( pMech );
		if ( addToForceGroup > -1 && addToForceGroup < 13 )
			pMech->setForceGroup( addToForceGroup );
		if ( pPilot && !pPilot->isDead() )
			pMech->setPilot( pPilot );
		pMech->setColors( baseColor, highlight1, highlight2 );
		return;
	}
	else
	{
		gosASSERT(!"couldn't add the mech to the inventory" );
	}
}

LogisticsVariant* LogisticsData::getVariant( const char* pCSVFileName, int VariantNum )
{
	EString lowerCase = pCSVFileName;
	lowerCase.MakeLower();
	for( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
	{
		if ( -1 !=( (*iter)->getFileName().Find( lowerCase, -1 ) )
			&& (((*iter)->getVariantID()>>16)&0xff) == VariantNum )
		{
			return *iter;
		}
	}

	return NULL;
}

LogisticsVariant* LogisticsData::getDesignerVariant( const char* chassisFileName, int fileID )
{
	for( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->isDesignerMech() && (*iter)->getFileID() == fileID
			&& (*iter)->getFileName().Compare( chassisFileName, 0 ) == 0 )
		{
			return *iter;
		}
	}

	return NULL;
}

void LogisticsData::removeMechsInForceGroup()
{
	if ( !inventory.Count() )
		return;
	for ( MECH_LIST::EIterator iter = inventory.End(); !iter.IsDone();  )
	{
		if ( (*iter)->getForceGroup() )
		{
			MECH_LIST::EIterator tmpIter = iter;
			iter--;
			delete *tmpIter;
			inventory.Delete( tmpIter );
		}
		else
			iter--;
	}
}

const char*	LogisticsData::getBestPilot( long mechWeight )
{
	if ( !pilots.Count() )
		initPilots();

	// cppcheck-suppress allocaCalled ; one pointer per pilot in the roster (tens), not in a loop
	LogisticsPilot** pPilots = (LogisticsPilot**)_alloca( pilots.Count() * sizeof( LogisticsPilot*) );
	memset( pPilots, 0, pilots.Count() * sizeof( LogisticsPilot*) );

	int counter = 0;
#ifndef VIEWER
	for ( PILOT_LIST::EIterator iter = pilots.Begin();
		!iter.IsDone(); iter++ )
		{
			const char *nameCheck = (*iter).getName();
			if ( (*iter).isAvailable() && (MPlayer || !MechWarrior::warriorInUse((char *)nameCheck)) )
				pPilots[counter++] = &(*iter);
		}
#endif

	long count = counter;

	for ( int i = 1; i < count; ++i )
	{
		LogisticsPilot* cur = pPilots[i];
		for ( int j = 0; j < i; ++j )
		{
			if ( comparePilots( cur, pPilots[j], mechWeight ) > 0 && j != i )
			{
				pPilots[i] = pPilots[j];
				pPilots[j] = cur;
				break;
			}
		}
	}

	for (int i = 0; i < count; i++ )
	{
		if ( pPilots[i]->isAvailable() && !pPilots[i]->isUsed() )
		{
			pPilots[i]->setUsed( 1 );
			return pPilots[i]->getFileName();
		}
	}

	gosASSERT( !"We're out of pilots, shouldn't be here" );

	// No free pilot was collected, so pPilots[0] is NULL (or past the end of an
	// empty roster). Callers strcpy the name, so reuse a roster pilot, as below.
	if ( !count )
	{
		if ( !pilots.Count() )
			Fatal( 0, " LogisticsData.getBestPilot: no pilots in the roster " );
		// prefer a living, purchased pilot, even one already flying
		PILOT_LIST::EIterator best = pilots.Begin();
		for ( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone(); iter++ )
		{
			if ( (*iter).isAvailable() )
			{
				best = iter;
				break;
			}
		}
		(*best).setUsed( true );
		return (*best).getFileName();
	}
	
	pPilots[0]->setUsed( true );
	return pPilots[0]->getFileName();


}

bool		LogisticsData::gotPilotsLeft()
{
	if ( !pilots.Count() )
		initPilots();

	// cppcheck-suppress allocaCalled ; one pointer per pilot in the roster (tens), not in a loop
	LogisticsPilot** pPilots = (LogisticsPilot**)_alloca( pilots.Count() * sizeof( LogisticsPilot*) );
	memset( pPilots, 0, pilots.Count() * sizeof( LogisticsPilot*) );

	int counter = 0;

	#ifndef VIEWER

	for ( PILOT_LIST::EIterator iter = pilots.Begin();
		!iter.IsDone(); iter++ )
		{
			const char *nameCheck = (*iter).getName();
			if ( (*iter).isAvailable() && ( MPlayer || !MechWarrior::warriorInUse((char *)nameCheck)) )
				pPilots[counter++] = &(*iter);
		}

	#endif
	long count = counter;

	for ( int i = 0; i < count; i++ )
	{
		if ( pPilots[i]->isAvailable() && !pPilots[i]->isUsed() )
		{
			return 1;
		}
	}

	return 0;

}

int LogisticsData::comparePilots( LogisticsPilot* p1, LogisticsPilot* p2, long weight )
{
	if ( p1->isUsed() )
		return -1;
	else if ( p2->isUsed() )
		return 1;
	
		for ( MECH_LIST::EIterator mIter = instance->inventory.Begin(); !mIter.IsDone(); mIter++ )
		 {
			LogisticsPilot* pPilot = (*mIter)->getPilot();
			if ( pPilot )
			{
				if ( pPilot->getID() == p1->getID()  )
					return -1;
				else if ( pPilot->getID() == p2->getID() )
					return 1;
			}
		 }



	if ( p1->getRank() > p2->getRank() )
		return 1;
	
	else if ( p2->getRank() > p1->getRank() )	// was p2 < p1, the test above again
		return -1;

	// need to check specialty skill text for weight, not really done yet

	else if ( p2->getGunnery() > p1->getGunnery() )
		return -1;

	else if ( p1->getGunnery() > p2->getGunnery() )
		return 1;

	else if ( p1->getPiloting() > p2->getPiloting() )
		return 1;

	else if ( p2->getPiloting() > p1->getPiloting() )
		return -1;

	return 0;


}

long	LogisticsData::save( FitIniFile& file )
{
		
	int variantCount = 0;
	// save the player created variants
	for ( VARIANT_LIST::EIterator vIter = variants.Begin();
		!vIter.IsDone();  vIter++ )
		{
			if ( !(*vIter)->isDesignerMech() )
			{
				(*vIter)->save( file, variantCount );
				variantCount++;
			}
		}

	file.writeBlock( "Version" );
	file.writeIdLong( "VersionNumber", SaveGameVersionNumber);

	file.writeBlock( "General" );	
	
	file.writeIdLong( "VariantCount", variantCount );
	file.writeIdLong( "PilotCount", pilots.Count() );
	file.writeIdLong( "InventoryCount", inventory.Count() );
	file.writeIdBoolean( "FirstTimeResults", MissionResults::FirstTimeResults);

	// save the campaign info
	missionInfo->save( file );

	int pilotCount = 0;
	// save the pilots
	for ( PILOT_LIST::EIterator pIter = pilots.Begin();
		!pIter.IsDone(); pIter++ )
		{
			(*pIter).save( file, pilotCount++ );
		}

	// pilots an Omnitech mission hired (hirePilot); stock saves have none
	if ( hiredPilots.Count() )
	{
		file.writeBlock( "HiredPilots" );
		file.writeIdLong( "Count", hiredPilots.Count() );
		int hiredCount = 0;
		for ( EList< EString, const EString& >::EIterator hIter = hiredPilots.Begin();
			!hIter.IsDone(); hIter++ )
		{
			char key[32];
			sprintf( key, "Pilot%d", hiredCount++ );
			file.writeIdString( key, *hIter );
		}
	}

	int mechCount = 0;
	// save the inventory
	for ( MECH_LIST::EIterator mIter = inventory.Begin();
		!mIter.IsDone(); mIter++ )
		{
			(*mIter)->save( file, mechCount++ );
		}

#ifndef VIEWER
	campaignglobals::save( file );
#endif

	return 0;
}

void LogisticsData::clearVariants()
{
	for ( VARIANT_LIST::EIterator iter = variants.End(); !iter.IsDone();  )
	{
		if ( !(*iter)->isDesignerMech() )
		{
			VARIANT_LIST::EIterator tmpIter = iter;
			iter --;
			delete *tmpIter;
			variants.Delete( tmpIter );
	
		}
		else
			iter--;
	}
		
}

std::string LogisticsData::saveRefused( FitIniFile& file )
{
	return mc2::save::campaignSaveRefused( file, SaveGameVersionNumber, [this]( std::string_view chassis )
	{
		const std::string name( chassis );
		// as loadVariant looks for it
		for ( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
		{
			if ( (*iter)->getFileName().Compare( name.c_str(), 0 ) == 0 )
				return true;
		}
		return false;
	}, [this]( std::string_view variant )
	{
		const std::string name( variant );
		// as loadMech looks for it, once the load has cleared the player's own
		for ( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
		{
			if ( (*iter)->isDesignerMech() && ( (*iter)->getName().Compare( name.c_str(), 0 ) == 0 ) )
				return true;
		}
		return false;
	} );
}

long	LogisticsData::load( FitIniFile& file )
{
#ifndef VIEWER
	campaignglobals::load( file );
#endif
	clearInventory();
	resourcePoints = 0;
	pilots.Clear();
	hiredPilots.Clear();
	initPilots();
	clearVariants();

	if ( !missionInfo )
		missionInfo = new LogisticsMissionInfo;

	missionInfo->load( file );

	long result = file.seekBlock( "Version" );
	if (result != NO_ERR)
	{
		PAUSE(("SaveGame has no version number.  Not Loading"));
		return -1;
	}

	long testVersionNum = 0;
	result = file.readIdLong( "VersionNumber", testVersionNum);
	if (result != NO_ERR)
	{
		PAUSE(("SaveGame has no version number.  Not Loading"));
		return -1;
	}

	if (testVersionNum != SaveGameVersionNumber)
	{
		PAUSE(("SaveGame is not Version %d.  It was Version %d which is not valid!",SaveGameVersionNumber,testVersionNum));
		return -1;
	}

	file.seekBlock( "General" );	
	
	long variantCount, pilotCount, inventoryCount;
	variantCount = pilotCount = inventoryCount = 0;

	file.readIdLong( "VariantCount", variantCount );
	file.readIdLong( "PilotCount", pilotCount );
	file.readIdLong( "InventoryCount", inventoryCount );
	// each count drives a loop below: a damaged save's count is cut to the range
	if ( !savedListCountValid( variantCount ) )
	{
		PAUSE(("SaveGame has %ld variants, outside 0..%ld",variantCount,MAX_SAVED_LIST_COUNT));
		variantCount = variantCount < 0 ? 0 : MAX_SAVED_LIST_COUNT;
	}
	if ( !savedListCountValid( pilotCount ) )
	{
		PAUSE(("SaveGame has %ld pilots, outside 0..%ld",pilotCount,MAX_SAVED_LIST_COUNT));
		pilotCount = pilotCount < 0 ? 0 : MAX_SAVED_LIST_COUNT;
	}
	if ( !savedListCountValid( inventoryCount ) )
	{
		PAUSE(("SaveGame has %ld mechs, outside 0..%ld",inventoryCount,MAX_SAVED_LIST_COUNT));
		inventoryCount = inventoryCount < 0 ? 0 : MAX_SAVED_LIST_COUNT;
	}
	file.readIdBoolean( "FirstTimeResults", MissionResults::FirstTimeResults);

	char tmp[64];

	// load variants
	for ( int i = 0; i < variantCount; i++ )
	{
		sprintf( tmp, "Variant%d", i );
		// a count larger than the blocks present stops at the last one,
		// rather than reading the block before it again
		if ( NO_ERR != file.seekBlock( tmp ) )
		{
			PAUSE(("SaveGame has no %s of %ld",tmp,variantCount));
			break;
		}
		result = loadVariant( file );
		if ( result != NO_ERR )
		{
			gosASSERT( 0 );
			return -1;
		}
	}

	// load pilots
	for (int i = 0; i < pilotCount; i++ )
	{
		sprintf( tmp, "Pilot%d", i );
		if ( NO_ERR != file.seekBlock( tmp ) )
		{
			PAUSE(("SaveGame has no %s of %ld",tmp,pilotCount));
			break;
		}

		file.readIdString( "FileName", tmp, sizeof(tmp) - 1 );

		// pilot should already exist
		for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
		{
			if ( (*pIter).getFileName().Compare( tmp, 0 ) == 0 )
			{
				(*pIter).load( file );
			}

			(*pIter).setAvailable( true );
		}
	}

	// load inventory
	int count = 0;
	for (int i = 0; i < inventoryCount; i++ )
	{
		sprintf( tmp, "Inventory%d", i ) ;
		if ( NO_ERR != file.seekBlock( tmp ) )
		{
			PAUSE(("SaveGame has no %s of %ld",tmp,inventoryCount));
			break;
		}

		loadMech( file, count );
	}

	if ( NO_ERR == file.seekBlock( "HiredPilots" ) )
	{
		long hiredCount = 0;
		file.readIdLong( "Count", hiredCount );
		for ( long i = 0; i < hiredCount && i < 255; i++ )
		{
			char key[32];
			char pilotName[255];
			sprintf( key, "Pilot%ld", i );
			if ( NO_ERR == file.readIdString( key, pilotName, 254 ) )
				hirePilot( pilotName );
		}
	}

	updateAvailability();


	//Start finding the Leaks

	return 0;
}

long LogisticsData::loadVariant( FitIniFile& file )
{
	char tmp[256];
	
	file.readIdString( "Chassis", tmp, 255 );

	const LogisticsChassis* pChassis  = NULL;
	// go out and find that chassis
	for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone(); vIter++ )
	{
		if ( (*vIter)->getFileName().Compare(  tmp, 0 ) == 0 )
		{
			pChassis = (*vIter)->getChassis();
		}
	}

	if ( !pChassis ) // we can always try and make it ourseleves, but it should have been loaded by now
	{
		gosASSERT( 0 );
		return INVALID_FILE_NAME;
	}

	// create the variant, add to the list
	file.readIdString( "VariantName", tmp, 255 );
	LogisticsVariant* pVariant = new LogisticsVariant( pChassis, 0 );	

	variants.Append( pVariant );
	
	pVariant->setName( tmp );

	long componentCount = 0;
	long x = 0;
	long y = 0;
	long location = 0;
	long id = 0;

	char tmp2[256];
	
	// read number of components
	file.readIdLong( "ComponentCount", componentCount );

	// add those components
	for ( int i = 0; i < componentCount; i++ )
	{
		sprintf( tmp, "Component%d", i );
		file.readIdLong(tmp, id );
		
		strcpy( tmp2, tmp );
		strcat( tmp2, "x" );
		file.readIdLong( tmp2, x );

		strcpy( tmp2, tmp );
		strcat( tmp2, "y" );
		file.readIdLong( tmp2, y );

		strcpy( tmp2, tmp );
		strcat( tmp2, "Location" );
		file.readIdLong( tmp2, location );

		pVariant->addComponent( id, x, y );
	}

	return 0;
}

long LogisticsData::loadMech( FitIniFile& file, int& count )
{
	char tmp[256];
	file.readIdString( "Variant", tmp, 255 );
	for ( VARIANT_LIST::EIterator mIter = variants.Begin(); !mIter.IsDone(); mIter++ )
	{
		if ( (*mIter)->getName().Compare( tmp, 0 ) == 0 )
		{
			
			LogisticsMech* pMech = new LogisticsMech( (*mIter), count );
			file.readIdString( "Pilot", tmp, 255 );
			inventory.Append( pMech );

			for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
			{
				if ( (*pIter).getFileName().Compare( tmp, 0  ) == 0 )
				{
					pMech->setPilot( &(*pIter ) );
					count++;
					if ( count > -1 && count < 13 )
						pMech->setForceGroup( count );
					break;
				}
			}

			// it could have had no pilot
			return 0;
		}
	}

	return -1; // failed in finding the variant
}



// Moves the campaign on past a mission that was won: the next one, the pay, and the roster rebuilt
// from the 'Mechs that came through. Salvage and promotions are the player's, on the screens after.
void	LogisticsData::settleMission( const mc2::MissionOutcome& outcome )
{
#ifndef VIEWER
	if ( !outcome.won )
		return;

	missionInfo->setMissionComplete();
	const long missionJustPlayed = missionInfo->getCurrentMissionId();	// the one just completed, whatever its name says
	missionInfo->weaponSupply.bought.clear();	// a finished mission sells again (WEAPON-SUPPLY.md)

	rpJustAdded = 0;

	// first set all pilots as not just dead
	for ( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone();
		iter++ )
		{
			(*iter).setUsed( 0 );
		}

	for ( const mc2::ObjectiveOutcome& objective : outcome.objectives )
	{
		if ( objective.successful )
		{
			addCBills( objectivePayout( objective.resourcePoints ) );
		}
	}

	int ForceGroupCount = 1;

	for ( const mc2::UnitOutcome& unit : outcome.units )
	{
		const char* pilotName = unit.pilot.name.c_str();
		LogisticsMech* pMech = getMech( unit.name.c_str(), pilotName );
		LogisticsPilot* pPilot = getPilot( pilotName );

		// the very design it went out with: another can have the same name
		LogisticsVariant* pVariant = pMech ? pMech->getVariant() : nullptr;
		if ( !pVariant || ( pVariant->getName().Compare( unit.variant.c_str(), 0 ) != 0 ) )
			pVariant = getVariant( unit.variant.c_str() );

		if ( pMech )
			removeMechFromInventory( pMech->getName(), pilotName );

		if ( !unit.lost )
		{
			if ( !pVariant && !pMech )	// recovered during the mission
			{
				Assert( 0, 0, "couldn't find the variant of a salvaged mech" );
			}
			else
			{
				addMechToInventory( pVariant, ForceGroupCount++, pPilot, unit.baseColor, unit.highlight1, unit.highlight2 );
				if ( pPilot )
					pPilot->setUsed( true );
			}
		}

		if ( pPilot )
			pPilot->update( unit.pilot, missionJustPlayed );
	}
#endif
}

void	LogisticsData::showKills( const mc2::MissionOutcome& outcome )
{
	for ( const mc2::UnitOutcome& unit : outcome.units )
	{
		if ( LogisticsPilot* pPilot = getPilot( unit.pilot.name.c_str() ) )
			pPilot->showKills( unit.pilot.kills );
	}
}

LogisticsMech*  LogisticsData::getMech( const char* MechName, const char* pilotName )
{
	for( MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getName().Compare( MechName, 0 ) == 0 )
		{
			if ( !pilotName )
			{
				if ( !(*iter)->getPilot() )
					return (*iter);
			}

			else
			{
				if ( (*iter)->getPilot() && (*iter)->getPilot()->getName().Compare( pilotName, 0 ) == 0 )
					return (*iter);
			}
		}
	}

	return NULL;
}

void LogisticsData::removeMechFromInventory( const char* mechName, const char* pilotName )
{
	LogisticsMech* pMech = getMech( mechName, pilotName );

	gosASSERT( pMech );

	if ( pMech )
	{
		inventory.Delete( inventory.Find(pMech) );
		delete pMech;
	}
}

LogisticsPilot*	LogisticsData::getPilot( const char* pilotName )
{
	// look for available ones first
	for( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter).isAvailable() )
		{
			if ( (*iter).getName().Compare( pilotName, 0 ) == 0 )
			{
				return &(*iter);
			}
		}
	}
	
	for( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter).getName().Compare( pilotName, 0 ) == 0 )
		{
			return &(*iter);
		}
	}

	return NULL;
}

LogisticsPilot*	LogisticsData::getPilotByFile( const char* pilotFileName )
{
	for( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter).getFileName().Compare( pilotFileName, 0 ) == 0 )
			return &(*iter);
	}

	return NULL;
}

LogisticsVariant* LogisticsData::getVariant( const char* mechName )
{
	for ( VARIANT_LIST::EIterator iter = variants.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getName().Compare( mechName, 0 ) == 0 )
			return (*iter);
	}

	return NULL;
}

// MechCommander Omnitech's data, told by the front-end layouts made for it (no
// stock layout makes the front end larger).
static bool omnitechData()
{
	return LogisticsScreen::frontEndWidth() != 800;
}

// Whether a purchase file's list (255 ids) has this component. A mod's
// component can have any id.
static bool isOffered( const bool* available, long id )
{
	return (id >= 0) && (id < 255) && available[id];
}

// Whether a purchase file's "MechN" line sells this variant of its chassis.
// Stock sells every variant whose components are all available (available:
// the file's list, or NULL for what is available now). MechCommander Omnitech
// sells just one, whatever it holds: variant 0, or the one a "MechVariantN"
// line names. Its campaigns count on that (Clan Wars' first mission sold
// nothing by stock's rule, and could not be launched). A design the player
// saved has an id of its own and is always on sale, or it would drop out of the
// shop at the next mission.
static bool variantOnSale( LogisticsVariant* pVariant, long wantedVariant, const bool* available )
{
	if ( omnitechData() )
		return !pVariant->isDesignerMech() || (long)( pVariant->getID() >> 16 ) == wantedVariant;

	long componentCount = 255;
	long componentArray[256];
	pVariant->getComponents( componentCount, componentArray );
	for ( int i = 0; i < componentCount; i++ )
	{
		bool bAvailable = available ? isOffered( available, componentArray[i] )
			: LogisticsData::instance->getComponent( componentArray[i] )->isAvailable();
		if ( !bAvailable )
			return false;
	}
	return true;
}

// The purchase file's "MechVariantN" for its "MechN" line, or 0.
static long wantedVariant( FitIniFile& file, int mechIndex )
{
	char name[32];
	sprintf( name, "MechVariant%d", mechIndex );
	long variant = 0;
	if ( NO_ERR != file.readIdLong( name, variant ) )
		return 0;
	return variant;
}

long LogisticsData::updateAvailability()
{
	bNewWeapons = 0;
	EString purchaseFileName = missionInfo->getCurrentPurchaseFile();
	purchaseFileName.MakeLower();

	if ( purchaseFileName.Length() < 1 )
	{
		purchaseFileName = missionPath;
		purchaseFileName += "purchase.fit";
	}

	int oldMechAvailableCount= 0;
	int newMechAvailableCount = 0;
	int oldPilotAvailableCount = 0;
	int newPilotAvailableCount= 0;
	for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
	{
		if ( (*pIter).bAvailable )
			oldPilotAvailableCount++;

		(*pIter).setAvailable( 0 );
	}


	// make sure its around and you can open it 
	FitIniFile file;
	if ( NO_ERR != file.open( (char*)(const char*)purchaseFileName ) )
	{
		EString error;
		error.Format( "Couldn't open %s", (char*)(const char*)purchaseFileName );
		PAUSE(( "%s", (const char*)error ));	// a file name from the campaign: never a format
		return NO_PURCHASE_FILE;
	}
	// read in available components
	bool available[255];
	memset( available, 0, sizeof( bool ) * 255 );

	long result = file.seekBlock( "Components" );
	if ( result != NO_ERR )
	{
		Assert( 0, 0, "No components in the purchase file" );
	}

	char tmp[32];
	long component;

	bool bAll = 0;
	file.readIdBoolean( "AllComponents", bAll );
	for ( int i = 0; i < 255; i++ )
	{
		if ( bAll )
			available[i] = 1;
		else
		{
			sprintf( tmp, "Component%d", i );
			if ( NO_ERR != file.readIdLong( tmp, component ) )
				break;

			if ( (component >= 0) && (component < 255) )	// a purchase file can name any id
				available[component] = 1;
		}


	}

	// go through comonent list, and set 'em
	for ( COMPONENT_LIST::EIterator cIter = components.Begin(); !cIter.IsDone(); cIter++ )
	{
		if ( bAll || isOffered( available, (*cIter).getID() ) )
		{
			if ( !(*cIter).isAvailable() )
				bNewWeapons = true;
			(*cIter).setAvailable( 1 );
		}
	}

	const char* pFileNames[512];
	long count = 512;
 	missionInfo->getAdditionalPurachaseFiles( pFileNames, count );


	// reset all variants to unavailable
	for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone(); vIter++ )
	{
		if ( (*vIter)->isAvailable()  && !((*vIter)->getID() >> 16 ))
			oldMechAvailableCount++;
		(*vIter)->setAvailable(0);
	}

	for (int i = 0; i < count; i++ )
	{
		appendAvailability( pFileNames[i], available );
	}

	// go through comonent list, and set 'em
	for (COMPONENT_LIST::EIterator cIter = components.Begin(); !cIter.IsDone(); cIter++ )
	{
		if ( !isOffered( available, (*cIter).getID() ) )
		{
			(*cIter).setAvailable( 0 );
		}
	}



	// go through each variant, and see if it's available
	char chassisFileName[255];

	file.seekBlock( "Mechs" );
	for (int i = 0; i < 255; i++ )
	{
		sprintf( tmp, "Mech%d", i );
		if ( NO_ERR != file.readIdString( tmp, chassisFileName, 254 ) )
			break;
		const long wanted = wantedVariant( file, i );

		// go through each variant, if it has the same chassis, check and see if all of its components are valid
		for (VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone(); vIter++ )
		{
			EString mechName = (*vIter)->getFileName();
			char realName[1024];
			_splitpath( mechName, NULL, NULL, realName, NULL );
			if ( S_stricmp( realName, chassisFileName ) == 0 )
			{
				if ( variantOnSale( *vIter, wanted, available ) )
				{
					(*vIter)->setAvailable( true );

					if (  !((*vIter)->getID() >> 16 ) )
						newMechAvailableCount++;
				}
			}
		}
	}

	if ( newMechAvailableCount != oldMechAvailableCount )
		bNewMechs = true;
	else
		bNewMechs = false;

	// add new pilots
	char pilotName[255];
	file.seekBlock( "Pilots" );
	for (int i = 0; i < 255; i++ )
	{
		sprintf( tmp, "Pilot%d", i );
		if ( NO_ERR != file.readIdString( tmp, pilotName, 254 ) )
			break;

		for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
		{
			if ( (*pIter).getFileName().Compare( pilotName, 0 ) == 0 )
			{
				(*pIter).setAvailable( true );
			}

		}
	}

	// a pilot Omnitech offered once stays, see keepPlayedMissionsPilots
	if ( omnitechData() )
		keepPlayedMissionsPilots();
	reapplyHiredPilots();

	for (PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
	{
		
		if ( (*pIter).bAvailable )
			newPilotAvailableCount++;
	}


	if ( oldPilotAvailableCount != newPilotAvailableCount && newPilotAvailableCount > oldPilotAvailableCount )
		bNewPilots = true;
	else
		bNewPilots = 0;



	return 0;

}

// Exodus and MW2 Mercs name a pilot in one mission's purchase file and not in the
// next ones, so from Exodus' second mission on the pilot list was empty. The other
// Omnitech campaigns repeat their whole roster, so this changes nothing for them.
// Worked out from the played missions, not saved, so a load gets the same list.
void LogisticsData::keepPlayedMissionsPilots()
{
	const char* pFileNames[512];
	int fileCount = missionInfo->getPlayedPurchaseFiles( pFileNames, 512 );

	for ( int f = 0; f < fileCount; f++ )
	{
		FitIniFile file;
		if ( NO_ERR != file.open( pFileNames[f] ) || NO_ERR != file.seekBlock( "Pilots" ) )
			continue;

		char tmp[32];
		char pilotName[255];
		for ( int i = 0; i < 255; i++ )
		{
			sprintf( tmp, "Pilot%d", i );
			if ( NO_ERR != file.readIdString( tmp, pilotName, 254 ) )
				break;

			for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
			{
				if ( (*pIter).getFileName().Compare( pilotName, 0 ) == 0 )
					(*pIter).setAvailable( true );
			}
		}
	}
}

bool LogisticsData::hirePilot( const char* pilotFileName )
{
	if ( !pilotFileName || !pilotFileName[0] )
		return false;

	bool found = false;
	for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
	{
		if ( (*pIter).getFileName().Compare( pilotFileName, 0 ) == 0 )
		{
			(*pIter).setAvailable( true );
			found = true;
		}
	}
	if ( !found )
		return false;

	for ( EList< EString, const EString& >::EIterator hIter = hiredPilots.Begin(); !hIter.IsDone(); hIter++ )
	{
		if ( (*hIter).Compare( pilotFileName, 0 ) == 0 )
			return true;
	}
	hiredPilots.Append( EString( pilotFileName ) );
	return true;
}

// updateAvailability makes the pilots the purchase files name available; a
// hired pilot stays whatever they say
void LogisticsData::reapplyHiredPilots()
{
	for ( EList< EString, const EString& >::EIterator hIter = hiredPilots.Begin(); !hIter.IsDone(); hIter++ )
	{
		for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
		{
			if ( (*pIter).getFileName().Compare( *hIter, 0 ) == 0 )
				(*pIter).setAvailable( true );
		}
	}
}

void LogisticsData::appendAvailability(const char* pFileName, bool* availableArray )
{
	FitIniFile file;
	if ( NO_ERR != file.open( pFileName ) )
	{
		return;
	}
	long result = file.seekBlock( "Components" );
	if ( result == NO_ERR )
	{

		char tmp[32];
		long component;

		bool bAll = 0;
		file.readIdBoolean( "AllComponents", bAll );
		for ( int i = 0; i < 255; i++ )
		{
			{
				sprintf( tmp, "Component%d", i );
				if ( NO_ERR != file.readIdLong( tmp, component ) )
					break;

				// an unknown id (mod or stale purchase data) is skipped
				LogisticsComponent* pComp = ((component >= 0) && (component < 255)) ? getComponent( component ) : NULL;
				if ( !pComp )
					continue;

				availableArray[component] = true;

				if ( !pComp->isAvailable() )
					bNewWeapons = true;
				pComp->setAvailable( true );
			}
		}
	}

	// add new pilots
	char pilotName[255];
	char tmp[256];
	file.seekBlock( "Pilots" );
	for ( int i = 0; i < 255; i++ )
	{
		sprintf( tmp, "Pilot%d", i );
		if ( NO_ERR != file.readIdString( tmp, pilotName, 254 ) )
			break;

		for ( PILOT_LIST::EIterator pIter = pilots.Begin(); !pIter.IsDone(); pIter++ )
		{
			if ( (*pIter).getFileName().Compare( pilotName, 0 ) == 0 )
			{
				(*pIter).setAvailable( true );
				bNewPilots = true;
				
			}

		}
	}

	file.seekBlock( "Mechs" );
	int newAvailableCount = 0;
	char chassisFileName[256];
	for (int i = 0; i < 255; i++ )
	{
		sprintf( tmp, "Mech%d", i );
		if ( NO_ERR != file.readIdString( tmp, chassisFileName, 255 ) )
			break;
		const long wanted = wantedVariant( file, i );

		// go through each variant, if it has the same chassis, check and see if all of its components are valid
		for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone(); vIter++ )
		{
			EString mechName = (*vIter)->getFileName();
			char realName[255];
			_splitpath( mechName, NULL, NULL, realName, NULL );
			if ( S_stricmp( realName, chassisFileName ) == 0 )
			{
				const bool bOnSale = variantOnSale( *vIter, wanted, NULL );
				if ( bOnSale )
				{
					(*vIter)->setAvailable( true );
					newAvailableCount++;
				}

				// stock looks at the chassis' first variant only
				if ( bOnSale || !omnitechData() )
					break;
			}
		}
	}
}

const EString& LogisticsData::getCurrentMission() const
{
	return missionInfo->getCurrentMission(); 
}

const EString& LogisticsData::getLastMission() const
{
	return missionInfo->getLastMission(); 
}

const char * LogisticsData::getCurrentABLScript() const
{
	return missionInfo->getCurrentABLScriptName();
}

long LogisticsData::getCurrentMissionTune()
{
	return missionInfo->getCurrentLogisticsTuneId();
}

long LogisticsData::getCurrentMissionId()
{
	return missionInfo->getCurrentMissionId();
}

void LogisticsData::clearInventory()
{
	for (MECH_LIST::EIterator iter = inventory.Begin(); !iter.IsDone(); iter++ )
	{
		(*iter)->setPilot( NULL );
		delete *iter;
	}

	inventory.Clear();
}

int	LogisticsData::getPilotCount()
{
	return pilots.Count();
}
int	LogisticsData::getPilots( LogisticsPilot** pArray, long& count )
{
	if ( count < pilots.Count() )
	 {
		return NEED_BIGGER_ARRAY;
	 }	 

	 count= 0;

	 for ( PILOT_LIST::EIterator iter = instance->pilots.Begin(); !iter.IsDone(); iter++  )
	 {
		 pArray[count++] = &(*iter);
	 }

	 return 0;
}

int LogisticsData::getMaxDropWeight() const
{
	return  missionInfo->getCurrentDropWeight();
}

int LogisticsData::getCurrentDropWeight() const
{
	long retVal = 0;
	for ( MECH_LIST::EIterator iter = instance->inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getForceGroup() )
		{
			retVal += (*iter)->getMaxWeight();
		}

	}

	return retVal;

}

bool	LogisticsData::canAddMechToForceGroup( LogisticsMech* pMech )
{
	if ( !pMech )
		return 0;

	int maxUnits = 12;

#ifndef VIEWER
	if ( MPlayer )
	{
		long playerCount;
		MPlayer->getPlayers( playerCount );
		maxUnits = MAX_MULTIPLAYER_MECHS_IN_LOGISTICS/playerCount;

		if ( maxUnits > 12 )
			maxUnits = 12;
	}
#endif

	int fgCount = 0;
	
	for ( MECH_LIST::EIterator iter = instance->inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getForceGroup() )
			{
				fgCount ++;
			}


	}

	if ( fgCount >= maxUnits )
		return 0;


	return (pMech->getMaxWeight() + getCurrentDropWeight() <= getMaxDropWeight() ) ? 1 : 0;
}


int LogisticsData::getVariantsInInventory( LogisticsVariant* pVar, bool bIncludeForceGroup )
{
	long retVal = 0;
	for ( MECH_LIST::EIterator iter = instance->inventory.Begin(); !iter.IsDone(); iter++ )
	{
		if ( (*iter)->getVariant() == pVar )
		{
			if ( !(*iter)->getForceGroup() || bIncludeForceGroup )
			{
				retVal ++;
			}
		}

	}

	return retVal;

}

int		LogisticsData::getChassisVariants( const LogisticsChassis* pChassis, 
										  LogisticsVariant** pVar, 
										  int& maxCount )
{
	int retVal = 0;
	
	int i = 0;
	for ( VARIANT_LIST::EIterator iter = variants.Begin(); 
		!iter.IsDone(); iter++ )
		{
			if ( (*iter)->getChassis() == pChassis  )
			{
				if ( i < maxCount )
					pVar[i]	= (*iter);	
				else 
					retVal = NEED_BIGGER_ARRAY;
				++i;

				
			} 
		}

	maxCount = i;

	return retVal; 
}


int LogisticsData::setMechToModify( LogisticsMech* pMech )
{
	if ( !pMech )
		return -1;

	currentlyModifiedMech = pMech;
	oldVariant = pMech->getVariant();

	LogisticsVariant* pVar = new LogisticsVariant( *oldVariant );
	pMech->setVariant( pVar );

	return 0;
}

void encryptFile (const char *inputFile, const char* outputFile)
{
    PAUSE((""));

	//Now we encrypt this by zlib Compressing the file passed in.
	// Then LZ Compressing the resulting zlib data.
	// Since our LZ compression is pretty much non-standard, that should be enough.
	MemoryPtr rawData = NULL;
	MemoryPtr zlibData = NULL;
	MemoryPtr LZData = NULL;

	File dataFile;
	dataFile.open(inputFile);
	DWORD fileSize = dataFile.fileSize();
	rawData = (MemoryPtr)malloc(fileSize);
	zlibData = (MemoryPtr)malloc(fileSize*2);
	LZData = (MemoryPtr)malloc(fileSize*2);

	dataFile.read(rawData,fileSize);

	unsigned long int zlibSize = fileSize * 2;
	compress2(zlibData,&zlibSize,rawData,fileSize,0);
	size_t lzSize = LZCompress (LZData, zlibData, zlibSize);

	dataFile.close();

	File binFile;
	binFile.create(outputFile);
	binFile.writeInt(lzSize);
	binFile.writeInt(zlibSize);
	binFile.writeInt(fileSize);
	binFile.write(LZData,lzSize);
	binFile.close();

	free(rawData);
	free(zlibData);
	free(LZData);
}

void decryptFile (char *inputFile, char *outputFile)
{
    PAUSE((""));

	//Now we decrypt this by lz deCompressing the zlib file created.
	// Then zlib deCompressing the resulting zlib data into the raw File again.
	// Since our LZ compression is pretty much non-standard, that should be enough.
	MemoryPtr rawData = NULL;
	MemoryPtr zlibData = NULL;
	MemoryPtr LZData = NULL;

	File dataFile;
	long result = dataFile.open(inputFile);
	if (result == NO_ERR) 
	{
		long lzSize = dataFile.readInt();
		long zlibSize = dataFile.readInt();
		long fileSize = dataFile.readInt();
	
		rawData = (MemoryPtr)malloc(fileSize);
		zlibData = (MemoryPtr)malloc(zlibSize);
		LZData = (MemoryPtr)malloc(lzSize);
	
		dataFile.read(LZData,lzSize);
	
		unsigned long testSize = fileSize;
		// bounded by the buffer: the sizes come from the file itself
		size_t test2Size = LZDecomp(zlibData, LZData, lzSize, zlibSize);
		if (test2Size != (size_t)zlibSize)
			STOP(("Didn't Decompress to same size as started with!!"));
	
		uncompress((MemoryPtr)rawData,&testSize,zlibData,zlibSize);
		if (testSize != fileSize) 
			STOP(("Didn't Decompress to correct format"));
	
		dataFile.close();
	
		File binFile;
		binFile.create(outputFile);
		binFile.write(rawData,fileSize);
		binFile.close();
	
		free(rawData);
		free(zlibData);
		free(LZData);
	}
}

// The weapon ids a loadout fits, one per weapon.
static std::vector<long> weaponIds( LogisticsVariant* variant )
{
	std::vector<long> ids;
	if ( !variant )
		return ids;
	long count = variant->getComponentCount();
	std::vector<LogisticsComponent*> components( static_cast<size_t>( std::max( count, 0L ) ) );
	variant->getComponents( count, components.data() );
	for ( long i = 0; i < count; i++ )
		if ( components[i] && components[i]->isWeapon() )
			ids.push_back( components[i]->getID() );
	return ids;
}

// Whether the ledger covers the mech being modified going from its old
// loadout to the weapons fitted, and when commit, takes them from it.
bool LogisticsData::coverWeapons( const std::vector<long>& fitted, bool commit )
{
	const long cap = mc2::rules::weaponSupplyCap( getRules().weaponSupply );
	if ( !cap || !missionInfo )
		return true;
	const auto delta = mc2::rules::weaponDelta( fitted, weaponIds( oldVariant ) );
	const auto sold = [this]( long id ) {
		LogisticsComponent* component = getComponent( static_cast<int>( id ) );
		return component && component->isAvailable();
	};
	if ( !mc2::rules::supplyCovers( missionInfo->weaponSupply, cap, delta, sold ) )
		return false;
	if ( commit )
		missionInfo->weaponSupply.settle( delta );
	return true;
}

bool LogisticsData::settleWeaponSupply( LogisticsVariant* target, bool commit )
{
	return coverWeapons( weaponIds( target ), commit );
}

// Whether the mech lab may fit one more of component.
bool LogisticsData::canAddWeapon( LogisticsComponent* component )
{
	if ( !component || !component->isWeapon() || !currentlyModifiedMech )
		return true;
	std::vector<long> fitted = weaponIds( currentlyModifiedMech->getVariant() );
	fitted.push_back( component->getID() );
	return coverWeapons( fitted, false );
}

// A weapon the campaign does not sell, which the component list still
// shows: a spare of it, or one on the mech being modified.
bool LogisticsData::hasRecoveredWeapon( LogisticsComponent* component )
{
	if ( !getRules().weaponSupply || !component || !component->isWeapon() || !missionInfo )
		return false;
	const long id = component->getID();
	const auto& spare = missionInfo->weaponSupply.spare;
	if ( spare.contains( id ) && spare.at( id ) > 0 )
		return true;
	for ( const long fitted : weaponIds( oldVariant ) )
		if ( fitted == id )
			return true;
	return false;
}

int LogisticsData::acceptMechModifications( const char* name )
{
	// the mech lab checks the weapon supply first, and says why
	if ( !currentlyModifiedMech || !settleWeaponSupply( currentlyModifiedMech->getVariant(), true ) )
		return -1;

	bool bFound = 0;
	if ( oldVariant )
	{
		missionInfo->incrementCBills( oldVariant->getCost() );
	}
	if ( oldVariant && oldVariant->isDesignerMech() )
	{
		bFound = 1;
	}
	else
	{
		for ( MECH_LIST::EIterator iter = inventory.Begin();
			!iter.IsDone(); iter++ )
		{
			if ( (*iter)->getVariant() == oldVariant && (*iter) != currentlyModifiedMech  )
			{
				bFound = 1;
			}
		}
	}

	if ( !bFound )
	{
		VARIANT_LIST::EIterator vIter = variants.Find( oldVariant );
		if ( vIter != VARIANT_LIST::INVALID_ITERATOR
			&& oldVariant->getName().Compare( name ) == 0 )
		{
			variants.Delete( vIter );
			delete oldVariant;
		}
	}

	// now need to get rid of variants with this name....

	//Code added by Frank on  May 3, 2001 @ 9:54pm.
	// If you run this with the compare set to vIter.IsDone, it crashes in Profile
	// based on Sean Bug number 4359.  We traverse past end of list and crash.
	// Doing it by count does not crash and has the added advantage of being easy to debug!
	// I suspect ESI going south again.  Probably a compiler option...

	// 05/04 HKG, actually, if you increment vIter after deleteing it, it still won't work

	// Good Point.  As you can see, it was pretty late when I "fixed" this!
	long numVariants = variants.Count();
	long i=0;
	for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone();  )
	{
		if ( (*vIter)->getName().Compare( name, 0 ) == 0 )
		{
			VARIANT_LIST::EIterator tmpIter = vIter;
			vIter++;
			delete (*tmpIter);
			variants.Delete( tmpIter );
		}
		else
			vIter++;
	}

	currentlyModifiedMech->getVariant()->setName( name );
	variants.Append( currentlyModifiedMech->getVariant() );
	missionInfo->decrementCBills( currentlyModifiedMech->getVariant()->getCost() );

	currentlyModifiedMech = 0;
	oldVariant = 0;


	// temporary, looking for dangling pointers
	for ( MECH_LIST::EIterator iter = inventory.Begin();
		!iter.IsDone(); iter++ )
	{
		if ( (*iter)->getVariant()->getCost() )
		{
			bFound = 1;
		}
	}
 
#ifndef VIEWER

	if ( MPlayer )
	{
		// save the player created variants
		for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone();  vIter++ )
		{
			if ( !(*vIter)->isDesignerMech() )
			{
				FullPathFileName mechFile;
				mechFile.init("data" PATH_SEPARATOR "multiplayer" PATH_SEPARATOR ,(*vIter)->getName(),".var");

				FitIniFile file;
				file.create(mechFile);
				(*vIter)->save( file, 0 );
				file.close();

                const char* filename = (const char*)mechFile;
				encryptFile(filename, filename);
			}
		}
	}

#endif

	return 0;
}
int LogisticsData::acceptMechModificationsUseOldVariant( const char* name )
{
	// the mech lab checks the weapon supply first, and says why; a missing
	// variant (below) must not settle, or every old weapon becomes a spare
	if ( !currentlyModifiedMech || !getVariant( name ) || !settleWeaponSupply( getVariant( name ), true ) )
		return -1;

	if ( oldVariant )
	{
		missionInfo->incrementCBills( oldVariant->getCost() );
	}

	LogisticsVariant* pVar = getVariant( name );

	if ( !pVar )
	{
		Assert( 0, 0, "couldn't find the old variant\n" );
		return -1;	// Assert only logs here; carrying on dereferences NULL
	}

	LogisticsVariant* pOldVar = currentlyModifiedMech->getVariant();
	delete pOldVar;

	currentlyModifiedMech->setVariant( pVar );
	missionInfo->decrementCBills( pVar->getCost() );
	
	currentlyModifiedMech = 0;
	oldVariant = 0;	

	return 0;
}

bool LogisticsData::canReplaceVariant( const char* name )
{
	int nameCount = 0;
	for ( MECH_LIST::EIterator iter = inventory.Begin();
		!iter.IsDone(); iter++ )
		{
			if ( (*iter)->getName().Compare( name, 0 ) == 0 )
			{
				nameCount++;
				if ( (*iter)->getVariant() != oldVariant && (*iter) != currentlyModifiedMech )
				{
					return 0;
				}
			}
		}

		if ( nameCount > 1 )
			return 0;

		for ( VARIANT_LIST::EIterator vIter = variants.Begin();
		!vIter.IsDone(); vIter++ )
		{
			if ( (*vIter)->isDesignerMech() && (*vIter)->getName().Compare( name, 0 ) == 0 )
				return 0;
		}

		return true;
}

bool	LogisticsData::canDeleteVariant( const char* name )
{
	LogisticsVariant* pVariant = getVariant( name );
	if ( !pVariant )
		return 0;
		
	if ( !canReplaceVariant(name) )
		return 0;

	if ( currentlyModifiedMech->getName() == name || oldVariant->getName() == name )
		return 0;

	return 1;

}

int LogisticsData::cancelMechModfications()
{
	if ( !currentlyModifiedMech )
		return -1;

	LogisticsVariant* pCancel = currentlyModifiedMech->getVariant();

	delete pCancel;

	currentlyModifiedMech->setVariant( oldVariant );

	oldVariant = 0;
	currentlyModifiedMech = 0;

	return 0;
}

const char*			LogisticsData::getCurrentOperationFileName()
{
	return missionInfo->getCurrentOperationFile();
}
const char*			LogisticsData::getCurrentVideoFileName()
{
	return missionInfo->getCurrentVideo();
}

const char*			LogisticsData::getCurrentMissionDescription()
{
	return missionInfo->getCurrentMissionDescription();
}


const char*				LogisticsData::getCurrentMissionFriendlyName( )
{
	return missionInfo->getCurrentMissionFriendlyName();
}

const char*				LogisticsData::getMissionFriendlyName( const char* missionName )
{
	return missionInfo->getMissionFriendlyName( missionName );
}

/*long				LogisticsData::getMaxTeams() const
{
/	return missionInfo->getMaxTeams( );
}*/


bool				LogisticsData::startNewCampaign( const char* fileName )
{
	// check the campaign before ending the one being played: a missing file, or
	// a first group with no mission (the mission name below was read unset), is
	// bad data to log, not a crash
	FitIniFile file;

	FullPathFileName path;
	path.init( campaignPath, fileName, ".fit" );
	if ( NO_ERR != file.open( path ) )
	{
		PAUSE(("Campaign %s not found", (const char*)path));
		return false;
	}
	if ( !campaignstart::hasFirstMission( file ) )
	{
		PAUSE(("Campaign %s has no mission in its first group", (const char*)path));
		return false;
	}

#ifndef VIEWER
	if ( MPlayer )
	{
		delete MPlayer;
		MPlayer = NULL;
	}
	campaignglobals::reset();
#endif

	inventory.Clear();
	resourcePoints = 0;
	pilots.Clear();
	hiredPilots.Clear();
	initPilots();

	// its first results screen is explained again, as a first campaign's is
	MissionResults::FirstTimeResults = true;

	// hasFirstMission let it through, but init also wants a campaign name
	if ( missionInfo->init( file ) != NO_ERR )
	{
		PAUSE(("Campaign %s could not be read", (const char*)path));
		return false;
	}
	// a new campaign starts from the player's rules (stock unless options.cfg
	// or a mod says otherwise), and keeps them in its saves
	missionInfo->setRules( prefs.gameRules );

	// temporary, just so we can test
	int count = 32;
	const char* missionNames[32];
	missionInfo->getAvailableMissions( missionNames, count );

	if ( count > 0 )	// a first group can have hidden missions only
		setCurrentMission( missionNames[0] );

	soundSystem->setMusicVolume( prefs.MusicVolume );
	soundSystem->playDigitalMusic(missionInfo->getCurrentLogisticsTuneId());
	return true;
}

void LogisticsData::startMultiPlayer()
{
	inventory.Clear();
	resourcePoints = 0;
	pilots.Clear();
	hiredPilots.Clear();
	initPilots();

	// kill all old designer mechs
	clearVariants();

	// need to initialize multiplayer variants here...
	char findString[512];
	sprintf(findString,"data" PATH_SEPARATOR "multiplayer" PATH_SEPARATOR "*.var");


	// The designs players saved are for the mech lab, which a game with the map's own units
	// (quickstart) does not open. Every build has LINUX_BUILD, so this was a trap on all of them.
#ifndef LINUX_BUILD
	WIN32_FIND_DATA	findResult;
	HANDLE searchHandle = FindFirstFile(findString,&findResult); 
	if (searchHandle != INVALID_HANDLE_VALUE)
	{
		do
		{
			if ((findResult.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			{
				FullPathFileName path;
				path.init("data" PATH_SEPARATOR "multiplayer" PATH_SEPARATOR, findResult.cFileName,"");
				decryptFile(path,"tmp.fit");

				FitIniFile file;
				file.open("tmp.fit");
				file.seekBlock( "Variant0" );

				loadVariant(file);
				file.close();

				DeleteFile("tmp.fit");
			}
		} while (FindNextFile(searchHandle,&findResult) != 0);

		FindClose(searchHandle);
	}
#endif

	missionInfo->setMultiplayer();

#ifndef VIEWER
	if ( !MPlayer )
	{
		MPlayer = new MultiPlayer;
		MPlayer->setup();

		if ( !strlen( &prefs.playerName[0][0] ) )
		{
			cLoadString( IDS_UNNAMED_PLAYER, &prefs.playerName[0][0], 255 );
		}

		ChatWindow::init();
	}
#endif

}
void				LogisticsData::setPurchaseFile( const char* fileName )
{
	missionInfo->setPurchaseFile( fileName );
	if ( MPlayer )
		clearInventory();
	updateAvailability();

}


int					LogisticsData::getCBills() 
{ 
	return missionInfo->getCBills(); 
}
void				LogisticsData::addCBills( int amount )
{ 
	missionInfo->incrementCBills(amount); 
}
void				LogisticsData::decrementCBills( int amount ) 
{ 
	missionInfo->decrementCBills(amount); 
}

int					LogisticsData::getPlayerVariantNames( const char** array, int& count )
{
	int maxCount = count;
	count = 0;

	int retVal = 0;
	for ( VARIANT_LIST::EIterator iter = variants.Begin(); 
		!iter.IsDone(); iter++ )
		{
			if ( !(*iter)->isDesignerMech() )
			{
				if ( count < maxCount )
				{
					array[count] = (*iter)->getName();
				}
				else
				{
					retVal = NEED_BIGGER_ARRAY;
				}
				count++;
			}
		}

		return retVal;
}

int		LogisticsData::getEncyclopediaMechs( const LogisticsVariant** pChassis, int& count )
{
	int retVal = 0;
	int maxCount = count;
	count = 0;
	for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone(); vIter++ )
	{
		if ( (*vIter)->getName().Find( "Prime" ) != -1  && (*vIter)->isDesignerMech() )
		{
			if ( count < maxCount )
				pChassis[count] = (*vIter);
			else 
				retVal = NEED_BIGGER_ARRAY;

			count++;

		}

	}

	count = std::min<int>( count, maxCount );	// what the array has
	return retVal;
}

int	LogisticsData::getHelicopters( const LogisticsVariant** pChassis, int& count )
{
	int retVal = 0;
	int maxCount = count;
	count = 0;
	for ( VARIANT_LIST::EIterator vIter = variants.Begin(); !vIter.IsDone(); vIter++ )
	{
		if ( (((*vIter)->getVariantID() >> 16 & 0xff) == 0) && 
			(*vIter)->getName().Find( "Prime" ) == -1  && (*vIter)->isDesignerMech() )
		{
			if ( count < maxCount )
				pChassis[count] = (*vIter);
			else 
				retVal = NEED_BIGGER_ARRAY;

			count++;

		}

	}

	count = std::min<int>( count, maxCount );	// what the array has
	return retVal;
}


int		LogisticsData::getVehicles( const LogisticsVehicle** pChassis, int& count )
{
	int retVal = 0;
	int maxCount = count;
	count = 0;
	for ( VEHICLE_LIST::EIterator vIter = vehicles.Begin(); !vIter.IsDone(); vIter++ )
	{
			if ( count < maxCount )
				pChassis[count] = (*vIter);
			else 
				retVal = NEED_BIGGER_ARRAY;

			count++;

		

	}

	count = std::min<int>( count, maxCount );	// what the array has
	return retVal;
}


LogisticsVehicle*	LogisticsData::getVehicle( const char* pName )
{
	char tmpStr[256];
	for ( VEHICLE_LIST::EIterator vIter = vehicles.Begin(); !vIter.IsDone(); vIter++ )
	{
		cLoadString( (*vIter)->getNameID(), tmpStr, 255 );
		if ( S_stricmp( tmpStr, pName ) == 0 )
		{
			return *vIter;
		}
	}

	return NULL;
}

int LogisticsData::addBuilding( long fitID, PacketFile& objectFile, float scale )
{
	// the pak packet, or the Omnitech type's loose .fit
	FitIniFile file;
	if ( NO_ERR != openTypeProfile( fitID, file, &objectFile ) )
		return -1;

	{
		Building bldg;

		if ( NO_ERR != file.seekBlock( "ObjectType" ) )
			gosASSERT( 0 );

		file.readIdString( "AppearanceName", bldg.fileName, 63 );
		// no EncyclopediaID (6 of Omnitech's listed buildings): no description
		bldg.encycloID = 0;
		file.readIdLong( "EncyclopediaID", bldg.encycloID );


		bool bIsTurret = 0;

		if ( NO_ERR != file.seekBlock( "BuildingData" ) )
		{
			if ( NO_ERR != file.seekBlock( "GateData" ) )
			{
				if ( NO_ERR != file.seekBlock( "TurretData" ) )
				{
					if ( NO_ERR != file.seekBlock( "General" ) ) // hack for artillery piece
					{
						char errorStr[256];
						sprintf( errorStr, "coudn't find appropriate block in file %s", bldg.fileName );
						Assert( 0, 0, errorStr  );
					}
				}
				else
					bIsTurret = true;
			}
		}
		unsigned long tmp;
		file.readIdLong( "BuildingName", bldg.nameID );
		file.readIdULong( "DmgLevel", tmp );
		bldg.weight = tmp;
		if ( bIsTurret )
		{
			char weaponNameStr[64];
			strcpy( weaponNameStr, "WeaponType" );
			for ( int i = 0; i < 4; i++ )
			{
				
				file.readIdLong( weaponNameStr, bldg.componentIDs[i] );
				sprintf( weaponNameStr, "WeaponType%d", i+1 );
			}
			
		}
		else
		{
			for ( int i = 0; i < 4; i++ )
			{
				bldg.componentIDs[i] = 0;
			}
		}
		
		// name id 0 (20 of Omnitech's listed buildings): the type's own Name,
		// as the hover label has it, so the Mechlopedia lists them
		bldg.nameID = typeNameId( file, bldg.nameID );

		bldg.scale = scale;
		buildings.Append( bldg );

		
	}

	return 0;
}

//*************************************************************************************************
LogisticsComponent* LogisticsData::getComponent( int componentID )
{
	for ( COMPONENT_LIST::EIterator iter = components.Begin();
		!iter.IsDone(); iter++ )
	{
			if ( ((*iter).getID() & 0x000000ff) == (componentID & 0x000000ff) )
				return &(*iter);
	}

	return NULL;
}

//*************************************************************************************************
LogisticsData::Building*			LogisticsData::getBuilding( int nameID )
{
	for ( BUILDING_LIST::EIterator iter = buildings.Begin();
		!iter.IsDone(); iter++ )
		{
			if ( (*iter).nameID == nameID )
				return &(*iter);
		}

	return NULL;
}


//*************************************************************************************************
int					LogisticsData::getBuildings( Building** bdgs, int& count )
{
	int maxCount = count;
	count = 0;
	int retVal = 0;

	for ( BUILDING_LIST::EIterator iter = buildings.Begin();
		!iter.IsDone(); iter++ )
	{
		if ( count < maxCount )
		{
			bdgs[count] = &(*iter);
		}
		else
			retVal = NEED_BIGGER_ARRAY;

		count++;
	}


	count = std::min<int>( count, maxCount );	// what the array has
	return retVal;
	
}

const EString&	LogisticsData::getCampaignName() const
{ 
	return missionInfo->getCampaignName();
}



bool				LogisticsData::campaignOver()
{
	return missionInfo->campaignOver();
}
bool				LogisticsData::isLastMission() const
{
	return missionInfo->isLastMission();
}
const char*			LogisticsData::getCurrentBigVideo() const 
{ 
	return missionInfo->getCurrentBigVideo(); 
}
const char*			LogisticsData::getFinalVideo() const
{ 
	return missionInfo->getFinalVideo();
}

void				LogisticsData::addNewBonusPurchaseFile( const char* pFileName )
{
	missionInfo->addBonusPurchaseFile( pFileName );
}

bool				LogisticsData::skipLogistics()
{
	return missionInfo->skipLogistics();
}
bool				LogisticsData::skipPilotReview()
{
	return missionInfo->skipPilotReview();
}
bool				LogisticsData::skipSalvageScreen()
{
	return missionInfo->skipSalvageScreen();
}
bool				LogisticsData::skipPurchasing()
{
	return missionInfo->skipPurchasing();
}

bool				LogisticsData::showChooseMission()
{
	return missionInfo->showChooseMission();
}

// The rules the mission about to start plays under (code/game_rules.h): the
// campaign's or the single mission's, the player's for a start with no
// logistics, and stock for a networked game, as the wire carries no rules
// and every peer must simulate the same ones. Logged only when they are not
// stock, so a stock run's log is unchanged.
void	LogisticsData::publishRules()
{
	publishRules( instance ? instance->getRules() : prefs.gameRules );
}

void	LogisticsData::publishRules( const mc2::rules::GameRules& rules )
{
	const bool networked = MPlayer != nullptr;
	const mc2::rules::GameRules published = mc2::rules::rulesToPublish( networked, rules );
	mc2::rules::publish( published );
	if ( !( published == mc2::rules::GameRules{} ) )
		MC2_LOG( Io, Info, "[GAME_RULES] snapshot ai={} calledShots={} pilotSkillWeight={} salvage={} cbillMultiplier={} damageScale={} weaponRanges={}",
			published.ai, published.calledShots, published.pilotSkillWeight, published.salvage, published.cbillMultiplier,
			published.damageScale, mc2::rules::rangesAreStock( published.weaponRange ) ? "stock" : "custom" );
	else if ( networked && !( rules == mc2::rules::GameRules{} ) )
		MC2_LOG( Io, Warn, "[GAME_RULES] networked game: the campaign's rules are set aside, every peer plays stock" );
}

// the C-Bill multiplier rule (code/economy_rules.h): exact at 100
int	LogisticsData::objectivePayout( int resourcePoints )
{
	return mc2::rules::payoutScaled( resourcePoints, mc2::rules::current().cbillMultiplier );
}

const mc2::rules::GameRules&	LogisticsData::getRules() const
{
	return missionInfo ? missionInfo->getRules() : prefs.gameRules;
}

void	LogisticsData::setRules( const mc2::rules::GameRules& rules )
{
	if ( missionInfo )
		missionInfo->setRules( rules );
}

void	LogisticsData::setSingleMission( const char* pName )
{
	missionInfo->setSingleMission( pName );
	missionInfo->setRules( prefs.gameRules );
	clearVariants();
	clearInventory();
	// nothing of the last campaign's
#ifndef VIEWER
	campaignglobals::reset();
#endif
	hiredPilots.Clear();
	initPilots(); // reset pilotsb
	updateAvailability();
}

bool	LogisticsData::isSingleMission()
{
	if ( missionInfo )
	{
		return missionInfo->isSingleMission();
	}
	
	return 0;
}

bool LogisticsData::canHaveSalavageCraft()
{
	if ( salvageCraftOverride >= 0 )
		return salvageCraftOverride != 0;

	if ( !missionInfo )
		return true;

	return missionInfo->canHaveSalavageCraft();
}
bool LogisticsData::canHaveRepairTruck()
{
	if ( repairTruckOverride >= 0 )
		return repairTruckOverride != 0;
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveRepairTruck();
}
bool LogisticsData::canHaveScoutCopter()
{
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveScoutCopter();
}
bool LogisticsData::canHaveArtilleryPiece()
{
	if ( artilleryPieceOverride >= 0 )
		return artilleryPieceOverride != 0;
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveArtilleryPiece();
}
bool LogisticsData::canHaveMC2XSupport( int missionSwitch )
{
	if ( ( missionSwitch == mc2xsupport::kDeployer ) && ( deployerOverride >= 0 ) )
		return deployerOverride != 0;
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveMC2XSupport( missionSwitch );
}
bool LogisticsData::canHaveAirStrike()
{
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveAirStrike();
}
bool LogisticsData::canHaveSensorStrike()
{
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveSensorStrike();
}
bool LogisticsData::canHaveMineLayer()
{
	if ( !missionInfo )
		return true;
	return missionInfo->canHaveMineLayer();
}

bool				LogisticsData::getVideoShown()
{
	if ( !missionInfo )
		return true;
	return missionInfo->getVideoShown();
}
void				LogisticsData::setVideoShown()
{
	if ( missionInfo )
		missionInfo->setVideoShown();

}
void	LogisticsData::setPilotUnused( const char* pName )
{
	for ( PILOT_LIST::EIterator iter = pilots.Begin(); !iter.IsDone(); iter++  )
	{
		if ( (*iter).getFileName().Compare( pName, 0 ) == 0 )
		{
			(*iter).setUsed( 0 );
			break;
		}
	}


}

void LogisticsData::setCurrentMissionNum (long cMission)
{
	missionInfo->setCurrentMissionNumber(cMission);
}

long LogisticsData::getCurrentMissionNum (void)
{
	return missionInfo->getCurrentMissionNumber();
}

//*************************************************************************************************
// end of file ( LogisticsData.cpp )
