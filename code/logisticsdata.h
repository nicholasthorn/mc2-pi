#ifndef LOGISTICSDATA_H
#define LOGISTICSDATA_H
/*************************************************************************************************\
LogisticsData.h			: Interface for the LogisticsData component.  This thing holds the inventory
							lists and the component lists
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#include"stuff/stuff.hpp"
#include<elist.h>

#include"logisticsmech.h"
#include"logisticscomponent.h"
#include"logisticspilot.h"
#include"game_rules.h"
#include<string>
#include<vector>

class FitIniFile;
class LogisticsMissionInfo;
class PacketFile;

namespace mc2 { struct MissionOutcome; }

class LogisticsData
{

public:

	struct Building;

	LogisticsData();
	LogisticsData(const LogisticsData&) = delete;
	LogisticsData& operator=(const LogisticsData&) = delete;
	~LogisticsData();
	void			init();

	bool			rpJustAdded;

	// MechCommander Omnitech's ABL setsalvagecraftenabled / togglesalvagecraft:
	// -1 = the mission's own setting, 0 / 1 = off / on. Mission::init resets it.
	int				salvageCraftOverride;
	// wolfman-MC2X's togglerepairtruck / toggleartillerypiece, the same way
	int				repairTruckOverride;
	int				artilleryPieceOverride;
	// and its toggledeployer / setdeployerenabled
	int				deployerOverride;

	static LogisticsData*		instance;

	// The object inventory (mechs, vehicles, buildings for logistics and the
	// Mechlopedia): art/buildings.csv, or wolfman-MC2X's art/mc2x_inv.csv
	// (same columns) when only that is there.
	static void inventoryFileName( char* path, size_t pathSize );
	// The pilot roster: objects/pilots.csv, or MC2X's objects/mc2xpilots.csv.
	static void pilotListFileName( char* path, size_t pathSize );

	LogisticsComponent* getComponent( int componentID );
	LogisticsPilot*		getPilot( int pilotID );
	LogisticsPilot*		getPilot( const char* pilotName );
	LogisticsPilot*		getPilotByFile( const char* pilotFileName );
	int					getPilotCount();
	int					getPilots( LogisticsPilot**, long& count );
	const char*			getBestPilot( long mechWeight );
	bool				gotPilotsLeft();

	void				setPilotUnused( const char* pPilot );

	int					getVariantsInInventory( LogisticsVariant* pVar, bool bIncludeForceGroup );
	int					getPlayerVariantNames( const char**, int& count );
	int					getChassisVariants( const LogisticsChassis* pChassis, LogisticsVariant** pVar, int& count );
	
	LogisticsVariant*	getVariant( int ID );
	LogisticsVariant*	getVariant( const char* mechName );
	LogisticsVariant*	getVariant( const char* pCSVFileNaem, int VariantNum );
	// a variant the data has, not one a player made: by its chassis's file and its number there
	LogisticsVariant*	getDesignerVariant( const char* chassisFileName, int fileID );
	int					removeVariant( const char* varName );


	LogisticsMech*		getMech( int ID );
	LogisticsMech*		getMech( const char* MechName, const char* pilotName );
	LogisticsMech*		getMechWithoutForceGroup( LogisticsMech* clone );

	LogisticsMech*		addMechToInventory( LogisticsVariant* pVar, LogisticsPilot* pPilot, int ForceGrup,
											bool bSubtractPts = 0);




	int createInstanceID( LogisticsVariant* pVar );
	LogisticsPilot*		getFirstAvailablePilot();
	void				getForceGroup( EList<LogisticsMech*, LogisticsMech*>& newList );
	void				getInventory( EList<LogisticsMech*, LogisticsMech*>& newList );


	void				removeMechsInForceGroup(); // takes mechs that are in the force group out of the inventory
	void				addMechToInventory( LogisticsVariant* pVar,
											int addToForceGroup, LogisticsPilot*,
											unsigned long color1 = 0xffffffff, 
											unsigned long color2 = 0xffffffff,
											unsigned long color3 = 0xffffffff);
	void				removeMechFromInventory( const char* mechName, const char* pilotName );

	int					addMechToForceGroup( LogisticsMech* pMech, int slot );
	int					removeMechFromForceGroup( LogisticsMech* pMech, bool bRemovePilot );
	int					removeMechFromForceGroup( int slot );

	bool				canAddMechToForceGroup( LogisticsMech* pMech );


	long				save( FitIniFile& file );
	long				load( FitIniFile& file );
	// why load() would give up on this save, which it finds out only once the
	// campaign in play is gone; empty when it would not
	std::string			saveRefused( FitIniFile& file );

	void				setResourcePoints(long rp) {resourcePoints = rp; rpJustAdded = 0;}
	int					getResourcePoints() { return resourcePoints; }
	void				addResourcePoints( int amount ){ resourcePoints+= amount; rpJustAdded = true;}
	void				decrementResourcePoints( int amount ){ resourcePoints -= amount; }

	int					getCBills();
	void				addCBills( int amount );
	void				decrementCBills( int amount );

	int					comparePilots( LogisticsPilot* p1, LogisticsPilot* p2, long weight );
	int					getCurrentDropWeight() const;
	int					getMaxDropWeight() const;

	long				loadMech( FitIniFile& file, int& count );

	void				settleMission( const mc2::MissionOutcome& outcome );
	void				showKills( const mc2::MissionOutcome& outcome );
	long				updateAvailability();

	const EString&		getCurrentMission() const;
	const EString&		getLastMission() const;
	int					setCurrentMission( const EString& missionName );
	void				setSingleMission( const char* pName );
	static void			publishRules();
	static void			publishRules( const mc2::rules::GameRules& rules );
	// an objective's C-Bill payout under the C-Bill multiplier rule, as
	// settleMission credits it and the mission's end screen shows it
	static int			objectivePayout( int resourcePoints );
	// the rules of the campaign or single mission in logistics; the
	// player's when there is none yet
	const mc2::rules::GameRules&	getRules() const;
	void				setRules( const mc2::rules::GameRules& rules );	// the campaign's, or the single mission's
	bool				isSingleMission();
	long				getCurrentMissionTune();
	const char *		getCurrentABLScript() const;
	long 				getCurrentMissionId();

	void				clearInventory();

	int					getPurchasableMechs( LogisticsVariant**, int& count );
	int					canPurchaseMech( LogisticsVariant* pVar );
	int					purchaseMech( LogisticsVariant* pVar );
	int					sellMech( LogisticsMech* pVar );
	int					getEncyclopediaMechs( const LogisticsVariant**, int& count );
	int					getHelicopters( const LogisticsVariant**, int& count );
	
	int					getVehicles( const LogisticsVehicle**, int& count );
	LogisticsVehicle*	getVehicle( const char* pName );


	int					setMechToModify( LogisticsMech* pVariant );
	LogisticsMech*		getMechToModify( ){ return currentlyModifiedMech; }
	int					acceptMechModifications( const char* pNewVariantName );

	// the weapon supply rule (WEAPON-SUPPLY.md)
	bool				canAddWeapon( LogisticsComponent* component );
	bool				hasRecoveredWeapon( LogisticsComponent* component );
	bool				settleWeaponSupply( LogisticsVariant* target, bool commit );
	int					cancelMechModfications();
	bool				canReplaceVariant( const char* name );
	bool				canDeleteVariant( const char* name );

	void				setCurrentMissionNum (long cMission);
	long				getCurrentMissionNum (void);

	int					getAvailableComponents( LogisticsComponent** pComps, int& maxCount );
	int					getAllComponents( LogisticsComponent** pComps, int& maxCount );
	const char*			getCurrentOperationFileName();
	const char*			getCurrentVideoFileName();
	const char*			getCurrentMissionDescription();
	int					getAvailableMissions( const char** missionNames, long& count );
	int					getCurrentMissions( const char** missionNames, long& count );
	bool				getMissionAvailable( const char* missionName );
	const char*			getCurrentMissionFriendlyName( );
	const char*			getMissionFriendlyName( const char* missionName );
	long				getMaxTeams() const;
	long				getMaxPlayers() const;

	int					acceptMechModificationsUseOldVariant( const char* name );

	const EString&		getCampaignName() const;




	int					setCurrentMission( const char* missionName );

	// false, with the game untouched, when the campaign cannot start
	bool				startNewCampaign( const char* fileName = "campaign");
	void				startMultiPlayer();
	void				setPurchaseFile( const char* fileName );

	Building*			getBuilding( int nameID );
	int					getBuildings( Building** bdgs, int& count );

	bool				campaignOver();
	bool				isLastMission() const;
	const char*			getCurrentBigVideo() const;
	const char*			getFinalVideo() const;

	bool				newMechsAvailable() { return bNewMechs; }
	bool				newPilotsAvailable() { return bNewPilots; }
	bool				newWeaponsAvailable() { return bNewWeapons; }

	void				setNewPilotsAcknowledged(){ bNewPilots = 0; }
	void				setNewWeaponsAcknowledged(){ bNewWeapons = 0; }
	void				setNewMechsAcknowledged(){ bNewMechs = 0; }

	void				addNewBonusPurchaseFile( const char* pFileName ); 
	void				appendAvailability(const char* pFileName, bool* availableArray );
	void				keepPlayedMissionsPilots();

	// Omnitech's hirepilot: puts a pilot from pilots.csv on the player's roster
	// for good, through later missions' purchase files and the campaign save.
	// False when no pilot has that file name.
	bool				hirePilot( const char* pilotFileName );

	bool				skipLogistics();
	bool				showChooseMission();
	bool				skipPilotReview();
	bool				skipSalvageScreen();
	bool				skipPurchasing();

	bool				canHaveSalavageCraft();
	bool				canHaveRepairTruck();
	bool				canHaveScoutCopter();
	bool				canHaveArtilleryPiece();
	bool				canHaveAirStrike();
	bool				canHaveSensorStrike();
	bool				canHaveMineLayer();
	// wolfman-MC2X's own support units (mc2xsupport::Switch)
	bool				canHaveMC2XSupport( int missionSwitch );

	bool				getVideoShown();
	void				setVideoShown();




	struct Building
	{
		long nameID;
		long weight;
		long encycloID;
		long componentIDs[4];
		char fileName[64];
		float scale;
	};




private:

	bool		bNewMechs;
	bool		bNewPilots;
	bool		bNewWeapons;

	typedef EList< LogisticsComponent, const LogisticsComponent& >	COMPONENT_LIST;
	typedef EList< LogisticsPilot, const LogisticsPilot& >			PILOT_LIST;
	typedef EList< LogisticsVariant*, LogisticsVariant* >			VARIANT_LIST;
	typedef EList< LogisticsMech*, LogisticsMech* >					MECH_LIST;
	typedef EList< LogisticsVehicle*, LogisticsVehicle* >			VEHICLE_LIST;
	typedef EList< Building, const Building& >						BUILDING_LIST;
	
	VARIANT_LIST									variants;
	MECH_LIST										inventory;
	COMPONENT_LIST									components;
	PILOT_LIST										pilots;
	EList< EString, const EString& >				hiredPilots;	// file names, see hirePilot
	VEHICLE_LIST									vehicles;
	BUILDING_LIST									buildings;
	
	LogisticsMissionInfo*							missionInfo;
	

	LogisticsMech*									currentlyModifiedMech;
	LogisticsVariant*								oldVariant;
	bool										coverWeapons( const std::vector<long>& fitted, bool commit );
	
	
	int												resourcePoints; // C-Bills for buying mechs

	long	loadVariant( FitIniFile& file );


	

	// HELPERS
	void RegisterFunctions();
	void UnRegisterFunctions();

	void initComponents();
	void initPilots();
	void reapplyHiredPilots();
	void initVariants();

	void addVehicle( long fitID, PacketFile& objectFile, float scale );
	int  addBuilding( long fitID, PacketFile& objectFile, float scale );
	void removeDeadWeight();
	void clearVariants();




	

};


//*************************************************************************************************
#endif  // end of file ( LogisticsData.h )
