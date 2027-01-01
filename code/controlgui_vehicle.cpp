// ControlGui: the support vehicle tab, help and info tabs, vehicle commands; MC2X support vehicles and unit commands,
// and the formation buttons.
// Declared in the class headers; shared names in controlgui_internal.h.
#include "controlgui_internal.h"
#include "game_speed.h"
#include "sim_speed.h"
#include "mclib/mc2format.h"

#include <cstring>

// a unit of the player's that is selected
static bool mc2xSelected( Mover* pMover )
{
	return pMover->isSelected() && pMover->getCommander()->getId() == Commander::home->getId();
}

// the player's selected units, by what MC2X's buttons need to know
static mc2xhud::Selection mc2xSelection( Mover** first )
{
	mc2xhud::Selection s;
	*first = 0;
	for ( long i = 0; i < Team::home->getRosterSize(); i++ )
	{
		Mover* pMover = (Mover*)Team::home->getMover( i );
		if ( !mc2xSelected( pMover ) )
			continue;
		if ( !*first )
			*first = pMover;
		const long type = pMover->getTypeHandle();
		const bool supply = mc2xsupport::isSupplyCarrier( type );
		s.units++;
		s.dropships += mc2xsupport::isSpheroidDropship( type ) ? 1 : 0;
		s.transports += ( mc2xunits::capacity( pMover ) > 0.f ) ? 1 : 0;
		s.carrying += ( mc2xunits::carried( pMover ) > 0 ) ? 1 : 0;
		s.supply += supply ? 1 : 0;
		s.repair += ( pMover->isRefit() && !supply ) ? 1 : 0;
		s.hidden += mc2xunits::idHidden( pMover ) ? 1 : 0;
	}
	return s;
}

void ControlGui::updateVehicleTab(int mouseX, int mouseY, bool bLOS )
{
	for ( int i = LAST_VEHICLE - 1; i > -1 ; i-- )
	{
		if ( !stockVehicleShown( i ) )
			continue;
		if ( getButton( VEHICLE_TAB )->state & ControlButton::PRESSED )
		{
			if ( vehicleButtons[i].state & ControlButton::PRESSED )
			{
				setRolloverHelpText( IDS_AIRSTRIKE_HELP_NO_LOS + 2 * (i) );
				if ( i == 0 && bLOS )
				{
					setRolloverHelpText( IDS_AIRSTRIKE_HELP );
				}
			}

			if ( vehicleButtons[i].location[0].x <= mouseX && mouseX <= vehicleButtons[i].location[2].x
					&& mouseY >= vehicleButtons[i].location[0].y && mouseY <= vehicleButtons[i].location[1].y  )
			{
				helpTextHeaderID = vehicleData[i].helpTextHeader;
				helpTextID = vehicleData[i].helpTextID;
				
				if ( vehicleButtons[i].ID == STOP_VEHICLE )
				{
					mouseInVehicleStopButton = true;
				}

				if ( userInput->leftMouseReleased() && !userInput->isLeftDrag()
					&& !userInput->wasLeftDrag() 
					&& !(vehicleButtons[i].state & ControlButton::PRESSED) )
				{
					{
						handleVehicleClick( vehicleButtons[i].ID );
					}
				}
		
				long lastX = mouseX - userInput->getMouseXDelta();
				long lastY = mouseY - userInput->getMouseYDelta();
				if (  vehicleButtons[i].location[0].x >= lastX || lastX >= vehicleButtons[i].location[2].x
					|| lastY <= vehicleButtons[i].location[0].y || lastY >= vehicleButtons[i].location[1].y  )
					soundSystem->playDigitalSample( LOG_HIGHLIGHTBUTTONS );
			}
		}

		if ( vehicleButtons[i].ID != STOP_VEHICLE )
		{
			if ( vehicleCosts[i] > LogisticsData::instance->getResourcePoints()
				&& (!addingVehicle && !( vehicleButtons[i].state & ControlButton::PRESSED ) ) )
			{
				vehicleButtons[i].disable( true );
			}
			else if ( supportBusy() && !( vehicleButtons[i].state & ControlButton::PRESSED ) )
				vehicleButtons[i].disable( true );
			else
				vehicleButtons[i].disable( false );
		}
		else
			vehicleButtons[i].disable( false );
	}

	long maxUnits = MAX_ICONS;
	if ( MPlayer )
	{
		long playerCount;
		MPlayer->getPlayers( playerCount );
		if (playerCount)
			maxUnits = (MAX_MULTIPLAYER_MECHS_IN_LOGISTICS/playerCount) + 4;
		else
			maxUnits = 0;

		if ( maxUnits > MAX_ICONS )
			maxUnits = MAX_ICONS;

	}
	
	if ( forceGroupBar.getIconCount() >= maxUnits )
	{
		getButton( REPAIR_VEHICLE )->disable( true );
		getButton( PEGASUS_SCOUT )->disable( true );
		getButton( RECOVERY_TEAM )->disable( true );
		getButton( MINELAYER )->disable( true );
		getButton( GUARD_TOWER )->disable( true );
	}

	if ( LogisticsData::instance && !LogisticsData::instance->gotPilotsLeft() )
		getButton( RECOVERY_TEAM )->disable( true );


	if ( LogisticsData::instance ) // turn off things that aren't allowed in mplayer
	{
		bool disableAll = (MPlayer && MPlayer->allUnitsDestroyed[MPlayer->commanderID]);
		if (disableAll) {
			getButton( 	LARGE_AIRSTRIKE )->disable( true );
			getButton( 	GUARD_TOWER )->disable( true );
			getButton( 	SENSOR_PROBE )->disable( true );
			getButton( 	REPAIR_VEHICLE )->disable( true );
			getButton( 	PEGASUS_SCOUT )->disable( true );
			getButton( 	MINELAYER )->disable( true );
			getButton( 	RECOVERY_TEAM )->disable( true );  
			}
		else {
			if ( !LogisticsData::instance->canHaveAirStrike()   )
				getButton( 	LARGE_AIRSTRIKE )->disable( true );
			if ( !LogisticsData::instance->canHaveArtilleryPiece() )
				getButton( 	GUARD_TOWER )->disable( true );
			if ( !LogisticsData::instance->canHaveSensorStrike() )
				getButton( 	SENSOR_PROBE )->disable( true );
			if ( !LogisticsData::instance->canHaveRepairTruck() )
				getButton( 	REPAIR_VEHICLE )->disable( true );
			if ( !LogisticsData::instance->canHaveScoutCopter() )
				getButton( 	PEGASUS_SCOUT )->disable( true );
			if ( !LogisticsData::instance->canHaveMineLayer() )
				getButton( 	MINELAYER )->disable( true );
			if ( !LogisticsData::instance->canHaveSalavageCraft() )
				getButton( 	RECOVERY_TEAM )->disable( true );  
		}
	}

	updateMC2XSupport( (float)mouseX, (float)mouseY );
}
void ControlGui::renderVehicleTab()
{
	long cost = -1;
	char buffer[256];

	LogisticsData::instance->rpJustAdded = 0;

	for ( int i = 0; i < LAST_VEHICLE; i++ )
	{
		if ( !stockVehicleShown( i ) )
			continue;
		vehicleButtons[i].render();

		long color = vehicleButtons[i].isEnabled() ?  0xff005392 : 0xff7f7f7f;

		if ( vehicleButtons[i].state & ControlButton::PRESSED )
		{
			ControlButton::makeUVs( vehicleButtons[i].location, ControlButton::ENABLED, *vehicleButtons[i].data );	
			cost = vehicleCosts[i];
			GUI_RECT rect = { (long)vehicleButtons[i].location[0].x, (long)vehicleButtons[i].location[0].y,
				(long)vehicleButtons[i].location[2].x, (long)vehicleButtons[i].location[2].y };
			vehicleButtons[i].render();
			drawEmptyRect( rect, 0xffffffff, 0xffffffff );
			color = 0xffffffff;
		}

		if ( vehicleCosts[i] )
		{
			// need to draw cost under the button
			long left = float2long(vehicleButtons[i].location[0].x);
			long top = float2long(vehicleButtons[i].location[2].y + TEXT_SKIP);
			long right = float2long(vehicleButtons[i].location[2].x);
			long bottom = float2long(vehicleButtons[i].location[2].y + 30 + TEXT_SKIP);

			sprintf( buffer, "%ld", vehicleCosts[i] );
			vehicleFont.render( buffer, left, top, right - left, bottom - top, color, 0, 2 );
		}
	}

	renderMC2XSupport();

	long left = RPLEFT;
	long top = RPTOP;

	// draw in RP
	char originalStr[256];

	cLoadString( IDS_RP, originalStr, 256 );
	snprintf(buffer,sizeof(buffer), originalStr, (long)LogisticsData::instance->getResourcePoints() );

	//We are there.  Start flashing.
	/// TUTORIAL!!!
	if (rpNumFlashes)
	{
		rpFlashTime += frameLength;
		if ( rpFlashTime > .5f )
		{
			rpFlashTime = 0.0f;
			rpNumFlashes--;
		}
		else if ( rpFlashTime > .25f )
		{
			vehicleFont.render( buffer, left, top, 0, 0, 0xff5c96c2, 0, 0 );
		}
	}
	else
	{
		vehicleFont.render( buffer, left, top, 0, 0, 0xff5c96c2, 0, 0 );
	}



}

void ControlGui::handleVehicleClick( int ID )
{
	if ( getButton( ID )->state & ControlButton::HIDDEN )
		return;

	if ( getButton( ID )->state & ControlButton::DISABLED ) // ignore disabled button
	{	
		// need to play sound here
		soundSystem->playDigitalSample(INVALID_GUI);
		return;
	}

	// nor once the host has been asked: it may have said yes, and taken the points
	if ((ID == STOP_VEHICLE) && (MissionInterfaceManager::instance()->isVtolBusy( Commander::home->getId() ) || (MPlayer && MPlayer->supportRequestPending())))
	{
		//You cannot stop it once the VTOL is in flight, no matter what the button looks like.
		soundSystem->playDigitalSample(INVALID_GUI);
		return;
	}
	
	int oldID = -1;
	for ( int i = 0; i < LAST_VEHICLE; i++ )
	{
		if ( vehicleButtons[i].state & ControlButton::PRESSED )
			oldID = vehicleButtons[i].ID;
		if ( vehicleButtons[i].ID != ID )
			vehicleButtons[i].disable( 1 );
		else 
		{
			vehicleButtons[i].press( 1 );
			if ( ID != STOP_VEHICLE )
			{
				int cost = vehicleCosts[i];
				LogisticsData::instance->decrementResourcePoints( cost );
				if (MPlayer) {
					glm::vec3 pos;
					MPlayer->sendReinforcement(-cost, 0, "noname", MPlayer->commanderID, pos, 6);
				}

			}
		}


	}

	soundSystem->playDigitalSample( LOG_SELECT );


	switch ( ID )
	{
		case LARGE_AIRSTRIKE:
		case SENSOR_PROBE:
			addingArtillery = true;
			getButton( INFO_COMMAND )->press( 0 );
			break;

		case REPAIR_VEHICLE:
		case PEGASUS_SCOUT:
		case MINELAYER:
		case GUARD_TOWER:
			addingVehicle = true;
			getButton( INFO_COMMAND )->press( 0 );
			break;
		case RECOVERY_TEAM:
			addingSalvage = true;
			getButton( INFO_COMMAND )->press( 0 );
			break;
		case STOP_VEHICLE:
			addingArtillery = addingVehicle = addingSalvage = false;
			// an MC2X unit not yet on its way: its points back
			if ( mc2xPendingBlock >= 0 )
			{
				LogisticsData::instance->addResourcePoints( mc2xsupport::costForBlock( mc2xPendingBlock ) );
				mc2xPendingBlock = -1;
			}
			for (int i = 0; i < LAST_VEHICLE - 1; i++ )
			{
				if ( vehicleCosts[i] <= LogisticsData::instance->getResourcePoints() )
				{
					vehicleButtons[i].disable( 0 );
					vehicleButtons[i].press( 0 );
				}
			}

			
			if ( oldID != -1 )
			{
				int cost = vehicleCosts[oldID - LARGE_AIRSTRIKE];
				LogisticsData::instance->addResourcePoints( cost );

				if ( MPlayer )
				{
					MPlayer->refundResources( cost );

					if (!MPlayer->isHost())
					{
						MPlayer->sendPlayerUpdate( 0, 5, MPlayer->commanderID );
					}

				}
			}
			
			idToUnPress = ID;
			
			break;
		default:
		//	gosASSERT( 0 );
			break;
	}
}

void ControlGui::unPressAllVehicleButtons()
{
	for ( int i = LARGE_AIRSTRIKE; i < MAX_VEHICLE; i++ )
	{
		getButton( i )->press( 0 );
	}

	addingArtillery = 0;
	addingVehicle = 0;
	addingSalvage = 0;
	mc2xPendingBlock = -1;
}

bool ControlGui::supportBusy()
{
	return addingArtillery || addingVehicle || addingSalvage || MissionInterfaceManager::instance()->isVtolBusy( Commander::home->getId() );
}

// What the support the player has bought and not yet placed cost: a loaded game
// does not go on with the placing, so a save counts these points as unspent.
long ControlGui::supportCostPending()
{
	if ( !( addingArtillery || addingVehicle || addingSalvage ) || MissionInterfaceManager::instance()->isVtolBusy( Commander::home->getId() ) )
		return 0;

	if ( mc2xPendingBlock >= 0 )
		return mc2xsupport::costForBlock( mc2xPendingBlock );

	for ( int i = 0; i < LAST_VEHICLE; i++ )
	{
		if ( ( vehicleButtons[i].ID != STOP_VEHICLE ) && ( vehicleButtons[i].state & ControlButton::PRESSED ) )
			return vehicleCosts[i];
	}
	return 0;
}

void ControlGui::disableAllVehicleButtons()
{
	for ( int i = LARGE_AIRSTRIKE; i < MAX_VEHICLE - 1; i++ )
	{
		getButton( i )->disable( 1 );
	}

//	addingArtillery = 0;
//	addingVehicle = 0;

}

const char* ControlGui::getVehicleName( long& ID)
{
	if ( const mc2xsupport::Unit* unit = mc2xsupport::unitForBlock( mc2xPendingBlock ) )
	{
		ID = unit->objectNumber;
		return unit->pilot;
	}

	for ( int i = GUARD_TOWER; i <= RECOVERY_TEAM; i++ )
	{
		if ( getButton( i )->state & ControlButton::PRESSED )
		{
			if ( i == GUARD_TOWER)
			{
				ID = vehicleIDs[4];
				return vehiclePilots[4];
			}
			ID = vehicleIDs[i - REPAIR_VEHICLE];
			return vehiclePilots[i - REPAIR_VEHICLE];
		}
	}

//	char s[1024];
//	sprintf(s, "getvehiclename: ID = %d", ID);
//	PAUSE((s));
	return 0;
}

long ControlGui::supportCost( long vehicleTypeID )
{
	switch ( vehicleTypeID )
	{
		case 182:	return vehicleCosts[REPAIR_VEHICLE - LARGE_AIRSTRIKE];
		case 393:	return vehicleCosts[PEGASUS_SCOUT - LARGE_AIRSTRIKE];
		case 120:	return vehicleCosts[MINELAYER - LARGE_AIRSTRIKE];
		case 147:	return vehicleCosts[RECOVERY_TEAM - LARGE_AIRSTRIKE];
		case 415:	return vehicleCosts[GUARD_TOWER - LARGE_AIRSTRIKE];
	}
	return -1;
}

long ControlGui::strikeCost( long strikeType )
{
	if ( strikeType == ARTILLERY_LARGE )
		return vehicleCosts[LARGE_AIRSTRIKE - LARGE_AIRSTRIKE];
	if ( strikeType == ARTILLERY_SENSOR )
		return vehicleCosts[SENSOR_PROBE - LARGE_AIRSTRIKE];
	return -1;	// the interface has no button for any other
}

const char* ControlGui::getVehicleNameFromID (long ID) {

	for (long i = 0; i < 5; i++)
		if (vehicleIDs[i] == ID)
			return(vehiclePilots[i]);
	if ( const mc2xsupport::Unit* unit = mc2xsupport::unitForObject( ID ) )
		return unit->pilot;
	return(NULL);
}

bool ControlGui::getMines()
{
	if ( getButton( LAYMINES )->state & ControlButton::PRESSED )
		return 1;

	return 0;
}
		
bool ControlGui::getSalvage()
{
	if ( getButton( SALVAGE )->state & ControlButton::PRESSED )
		return 1;

	return 0;
}
bool ControlGui::getRepair()
{
	if ( getButton( REPAIR )->state & ControlButton::PRESSED )
		return 1;

	return 0;
}

bool ControlGui::getGuardTower()
{
	if ( getButton( GUARDTOWER )->state & ControlButton::PRESSED )
		return 1;
	if ( dropshipFireArmed )	// MC2X's dropships: the same fire at a point
		return 1;

	return 0;
}


void ControlGui::renderHelpText()
{
	if ( helpTextID )
	{
		char buffer[1024];
		cLoadString( helpTextID, buffer, 1024 );

		DWORD width, height;
		width = helpFont.width( buffer );
		height = helpFont.height( buffer, width );

		gos_TextStringLength( &width, &height, buffer );
		gos_TextSetRegion( HELPAREA_LEFT, HELPAREA_BOTTOM - 3 * height, Environment.screenWidth, Environment.screenHeight );
		drawShadowText( 0xffffffff, 0xff000000, helpFont.getTempHandle(),
			HELPAREA_LEFT, HELPAREA_BOTTOM - height, true, buffer, false, 
			helpFont.getSize() );

		if ( helpTextHeaderID )
		{
			cLoadString( helpTextHeaderID, buffer, 1024 );
			long yPos = HELPAREA_BOTTOM - height;
			drawShadowText( 0xffffffff, 0xff000000, helpFont.getTempHandle(),
				HELPAREA_LEFT, yPos - height, 1, buffer, true, helpFont.getSize() );
		}
	}
}

void ControlGui::renderInfoTab()
{
	if ( getButton( INFO_TAB )->state & ControlButton::PRESSED )
	{
		infoWnd->render();


	}
}

bool ControlGui::isSelectingInfoObject()
{
	if ( getButton( INFO_COMMAND )->state & ControlButton::PRESSED )
		return true;

	return false;
}

void ControlGui::setInfoWndMover( Mover* pMover )
{
	infoWnd->setUnit( pMover );
	if ( isSelectingInfoObject() )
	{
		handleClick( INFO_TAB ); // fake click
		// unpress the info button
		gosEnum_KeyIndex key;
		bool bC, bA, bS;
		MissionInterfaceManager::instance()->getHotKey( INFO_COMMAND_INDEX, key, bS, bC, bA );
		if ( gos_GetKeyStatus( key )!= KEY_HELD )
			getButton( INFO_COMMAND )->press( 0 );
	}
}


void ControlGui::setVehicleCommand( bool bSet )
{
	if ( (getButton( REPAIR )->isEnabled()) )
		getButton( REPAIR )->press( bSet );
	else if ( (getButton( SALVAGE )->isEnabled()) )
		getButton( SALVAGE )->press( bSet );
	else if ( (getButton( LAYMINES )->isEnabled()) )
		getButton( LAYMINES )->press( bSet );
	else 
	{
		Team* pTeam = Team::home;
		if ( pTeam )
		{
			for ( int i = 0; i < pTeam->getRosterSize(); ++i )
			{
				Mover* pMover = (Mover*)pTeam->getMover( i );
				if ( pMover->getCommander()->getId() != Commander::home->getId() )
					continue;
				bool bGuardTower = ( pMover->maxMoveSpeed ? 0 : 1 );
				if ( bGuardTower )
				{
					pMover->suppressionFire = bSet;

					if (!bSet && MPlayer && !MPlayer->isServer())
					{
						//We send a TAC_ORDER_WAIT which will clear the suppression fire message.
						// Otherwise, this is handled when we doGuardTower if pressed.
						TacticalOrder tacOrder;
						tacOrder.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_WAIT);

						MPlayer->sendPlayerOrder(&tacOrder, false, 1, &pMover);
					}
				}
			}
		}
	}
}
bool ControlGui::getVehicleCommand( )
{
	if (	(getButton( REPAIR )->state & ControlButton::PRESSED)
		||	(getButton( SALVAGE )->state & ControlButton::PRESSED)
		||	(getButton( LAYMINES )->state & ControlButton::PRESSED)
		||  (getButton( GUARDTOWER )->state & ControlButton::PRESSED))
			return true;

	return false;
}

// a shown button of buttons[0..count) under the mouse
bool shownButtonAt( const ControlButton* buttons, int count, float mouseX, float mouseY )
{
	if ( !buttons )
		return false;
	for ( int i = 0; i < count; i++ )
	{
		const ControlButton& button = buttons[i];
		if ( button.state != ControlButton::HIDDEN
			&& button.location[0].x <= mouseX && mouseX <= button.location[2].x
			&& button.location[0].y <= mouseY && mouseY <= button.location[1].y )
			return true;
	}
	return false;
}

// the left button let go as a click, not at the end of a drag
static bool leftClicked()
{
	return userInput->leftMouseReleased() && !userInput->isLeftDrag() && !userInput->wasLeftDrag();
}

// frees one of MC2X's extra button sets; their textures too, unless the HUD
// is being destroyed (as stock's buttons are)
void releaseButtonSet( ControlButton*& buttons, ButtonData*& data, int count, bool freeTextures )
{
	if ( data && freeTextures )
	{
		for ( int i = 0; i < count; i++ )
			mcTextureManager->removeTexture( mcTextureManager->get_gosTextureHandle( data[i].textureHandle ) );
	}
	delete [] buttons;
	buttons = 0;
	delete [] data;
	data = 0;
}

// count buttons from the layout's <block><fileIndex[i]> blocks, hidden, each
// with its block number for an ID
static void loadButtonSet( FitIniFile& buttonFile, int count, ControlButton*& buttons, ButtonData*& data,
	const char* block, const int* fileIndex )
{
	// value-initialised: zeroes, as the stock buttons' memset gives
	buttons = new ControlButton[count]();
	data = new ButtonData[count]();
	ControlButton::initButtons( buttonFile, count, buttons, data, block, 0, fileIndex );
	for ( int i = 0; i < count; i++ )
	{
		buttons[i].ID = fileIndex[i];
		buttons[i].hide( 1 );
	}
}

// the same, from blocks firstIndex to firstIndex + count - 1
static void loadButtonSet( FitIniFile& buttonFile, int count, ControlButton*& buttons, ButtonData*& data,
	const char* block, int firstIndex )
{
	std::vector<int> fileIndex( count );
	for ( int i = 0; i < count; i++ )
		fileIndex[i] = firstIndex + i;
	loadButtonSet( buttonFile, count, buttons, data, block, fileIndex.data() );
}

// wolfman-MC2X's formation buttons (formation.h), from its layout's Button24
// to Button43; other layouts have none
void ControlGui::initFormationButtons( FitIniFile& buttonFile, bool mc2xHud )
{
	releaseButtonSet( formationButtons, formationData, formation::kButtonCount, true );
	if ( !mc2xHud )
	{
		formationMenuOpen = false;
		formationKind = formation::kNone;
		return;
	}

	loadButtonSet( buttonFile, formation::kButtonCount, formationButtons, formationData, "Button", formation::kFirstPaletteButton );
}

// Shows the Formation button when bShow (units selected, none with a button of
// their own), the palette while it is open and the indicator of the current
// formation, and handles their clicks.
void ControlGui::updateFormationButtons( bool bShow, float mouseX, float mouseY )
{
	if ( !formationButtons )
		return;
	if ( !bShow )
		formationMenuOpen = false;

	const int indicator = formation::indicatorButton( (formation::Kind)formationKind );
	for ( int i = 0; i < formation::kButtonCount; i++ )
	{
		ControlButton& button = formationButtons[i];
		const formation::Kind kind = formation::kindForButton( button.ID );
		bool visible;
		if ( button.ID == formation::kFormationButton )
			visible = bShow;
		else if ( kind != formation::kNotAFormation )
			visible = bShow && formationMenuOpen;
		else
			visible = bShow && ( button.ID == indicator );
		button.hide( !visible );
		if ( !visible )
			continue;

		if ( button.ID == formation::kFormationButton )
			button.press( formationMenuOpen );
		else if ( kind != formation::kNotAFormation )
			button.press( kind == formationKind );

		if ( shownButtonAt( &button, 1, mouseX, mouseY ) )
		{
			helpTextHeaderID = button.data->helpTextHeader;
			helpTextID = button.data->helpTextID;
			if ( leftClicked() )
			{
				if ( button.ID == formation::kFormationButton )
				{
					formationMenuOpen = !formationMenuOpen;
					soundSystem->playDigitalSample( LOG_SELECT );
				}
				else if ( kind != formation::kNotAFormation )
				{
					formationKind = kind;
					formationMenuOpen = false;
					soundSystem->playDigitalSample( LOG_SELECT );
				}
			}
		}
	}
}

// Game speed's button takes the minelayer's square and frame, on the art's
// row below it: the stock atlases the layouts from 800 up use have an empty
// frame there (normal, pressed, disabled); the 640 layout's has another
// button, so that layout has no speed button (its keys still work).
void ControlGui::initSpeedButton()
{
	const ControlButton& mines = buttons[LAYMINES];
	const ButtonData& art = *mines.data;
	speedButtonArt = !S_stricmp( art.fileName, "MCUI_High3" ) || !S_stricmp( art.fileName, "MCUI_Med2" );

	speedButtonData.ID = -1;
	speedButtonData.helpTextHeader = IDS_GAME_SPEED;
	speedButtonData.helpTextID = IDS_GAME_SPEED_DESC;
	speedButtonData.textID = 0;
	memcpy( speedButtonData.fileName, art.fileName, sizeof( speedButtonData.fileName ) );
	for ( int s = 0; s < 4; s++ )
	{
		speedButtonData.stateCoords[s][0] = art.stateCoords[s][0];
		speedButtonData.stateCoords[s][1] = art.stateCoords[s][1] + art.textureHeight;
	}
	speedButtonData.textureWidth = art.textureWidth;
	speedButtonData.textureHeight = art.textureHeight;
	speedButtonData.fileWidth = art.fileWidth;
	speedButtonData.fileHeight = art.fileHeight;
	speedButtonData.textureHandle = art.textureHandle;
	speedButtonData.textureRotated = art.textureRotated;

	speedButton.ID = -1;
	speedButton.data = &speedButtonData;
	for ( int v = 0; v < 4; v++ )
		speedButton.location[v] = mines.location[v];
	speedButton.state = ControlButton::HIDDEN;
}

// Shown when bSquareFree (no unit with a button of its own there is
// selected) and MC2X's Formation button is not there either. A click is
// faster, a right click or Shift and a click slower, round from 4x to 0.5x
// and back (the remaster's cycle); 0.25x is on the keys.
void ControlGui::updateSpeedButton( bool bSquareFree, float mouseX, float mouseY )
{
	bool shown = speedButtonArt && bSquareFree;
	for ( int i = 0; shown && formationButtons && i < formation::kButtonCount; i++ )
		shown = ( formationButtons[i].state == ControlButton::HIDDEN );
	if ( !shown )
	{
		speedButton.state = ControlButton::HIDDEN;
		return;
	}

	const bool multiplayer = ( MPlayer != NULL );
	const float speed = Mission::simSpeed();
	speedButton.state = multiplayer ? ControlButton::DISABLED
		: ( speed != 1.0f ? ControlButton::PRESSED : ControlButton::ENABLED );
	ControlButton::makeUVs( speedButton.location, speedButton.state, speedButtonData );

	if ( !shownButtonAt( &speedButton, 1, mouseX, mouseY ) )
		return;
	helpTextHeaderID = IDS_GAME_SPEED;
	helpTextID = multiplayer ? IDS_GAME_SPEED_MP : IDS_GAME_SPEED_DESC;

	const bool rightClicked = userInput->rightMouseReleased() && !userInput->isRightDrag() && !userInput->wasRightDrag();
	if ( !leftClicked() && !rightClicked )
		return;
	if ( multiplayer )
	{
		soundSystem->playDigitalSample( INVALID_GUI );
		setGameSpeed( speed );
		return;
	}
	const bool down = rightClicked || userInput->shift();
	setGameSpeed( mc2::sim::speedCycle( speed, down, false ) );
	soundSystem->playDigitalSample( LOG_SELECT );
}

// the frame, and the speed on it in the bar's colours
void ControlGui::renderSpeedButton()
{
	if ( speedButton.state == ControlButton::HIDDEN )
		return;
	speedButton.render();

	char label[16];
	mc2::sim::speedLabel( Mission::simSpeed(), label );
	const unsigned long colours[] = { 0xff5c96c2, 0xffffffff, 0xff6b6b6b };
	const unsigned long colour = colours[speedButton.state < 3 ? speedButton.state : 0];
	const long height = guiFont.height();
	guiFont.render( label, speedButton.location[0].x,
		( speedButton.location[0].y + speedButton.location[2].y ) / 2 - height / 2 + 1,
		speedButton.location[2].x - speedButton.location[0].x,
		speedButton.location[2].y - speedButton.location[0].y,
		colour, 0, 2 );
}

void ControlGui::setGameSpeed( float speed )
{
	char format[64];
	char text[64];
	if ( MPlayer )
	{
		cLoadString( IDS_GAME_SPEED_MP, text, sizeof( text ) );
	}
	else
	{
		Mission::setSimSpeed( speed );
		char label[16];
		mc2::sim::speedLabel( Mission::simSpeed(), label );
		cLoadString( IDS_GAME_SPEED_SET, format, sizeof( format ) );
		snprintf( text, sizeof( text ), format, label );
	}
	setForceGroupText( text );
}

int ControlGui::getVehicleCount()
{
	const mc2xsupport::Unit* unit = mc2xsupport::unitForBlock( mc2xPendingBlock );
	return unit ? unit->count : 1;
}

// stock's support buttons stay off MC2X's second support tab, but for Cancel
bool ControlGui::stockVehicleShown( int i )
{
	return !mc2xSupportButtons || ( supportPage == 1 ) || ( vehicleButtons[i].ID == STOP_VEHICLE );
}

// wolfman-MC2X's own support units (mc2xsupport.h), from its layout's
// [Vehicle7] to [Vehicle20], and its second support tab (Button49); other
// layouts have none. Stock's seven take MC2X's prices with its layout.
void ControlGui::initMC2XSupport( FitIniFile& buttonFile, bool mc2xHud )
{
	// stock's prices, kept from before the first layout loaded
	static long stockCosts[LAST_VEHICLE];
	static bool stockCostsSaved = false;
	if ( !stockCostsSaved )
	{
		memcpy( stockCosts, vehicleCosts, sizeof( stockCosts ) );
		stockCostsSaved = true;
	}
	for ( int i = 0; i < LAST_VEHICLE; i++ )
		vehicleCosts[i] = mc2xHud ? mc2xsupport::costForBlock( mc2xVehicleButton( i ) ) : stockCosts[i];

	releaseButtonSet( mc2xSupportButtons, mc2xSupportData, mc2xsupport::kUnitCount, true );
	releaseButtonSet( support2Tab, support2TabData, 1, true );
	supportPage = 1;
	if ( !mc2xHud )
	{
		mc2xPendingBlock = -1;
		return;
	}

	loadButtonSet( buttonFile, mc2xsupport::kUnitCount, mc2xSupportButtons, mc2xSupportData, "Vehicle", mc2xsupport::kFirstUnit );
	loadButtonSet( buttonFile, 1, support2Tab, support2TabData, "Button", 49 );
}

// The second support tab, and MC2X's units on the support tab shown: which
// can be bought, and a click on one, which is then delivered as stock's
// support vehicles are (getVehicleName).
void ControlGui::updateMC2XSupport( float mouseX, float mouseY )
{
	if ( !mc2xSupportButtons )
		return;

	// MC2X has no multiplayer, and these units no network messages
	if ( MPlayer )
	{
		supportPage = 1;
		support2Tab->hide( 1 );
		for ( int i = 0; i < mc2xsupport::kUnitCount; i++ )
			mc2xSupportButtons[i].hide( 1 );
		return;
	}

	const bool vehicleTab = ( getButton( VEHICLE_TAB )->state & ControlButton::PRESSED ) != 0;
	support2Tab->hide( 0 );
	support2Tab->press( vehicleTab && ( supportPage == 2 ) );
	const bool released = leftClicked();
	if ( shownButtonAt( support2Tab, 1, mouseX, mouseY ) )
	{
		helpTextHeaderID = support2TabData->helpTextHeader;
		helpTextID = support2TabData->helpTextID;
		if ( released )
		{
			handleClick( VEHICLE_TAB );
			supportPage = 2;
		}
	}

	const long resourcePoints = LogisticsData::instance->getResourcePoints();
	const bool busy = supportBusy();
	for ( int i = 0; i < mc2xsupport::kUnitCount; i++ )
	{
		ControlButton& button = mc2xSupportButtons[i];
		const int block = mc2xsupport::kFirstUnit + i;
		const mc2xsupport::Unit* unit = mc2xsupport::unitForBlock( block );
		const bool shown = vehicleTab && ( mc2xsupport::pageForBlock( block ) == supportPage );
		button.hide( !shown );
		if ( !shown )
			continue;

		if ( block == mc2xPendingBlock )
		{
			button.disable( 0 );
			button.press( 1 );
		}
		else
		{
			if ( button.state == ControlButton::PRESSED )
				button.press( 0 );
			const bool off = busy || ( unit->cost > resourcePoints )
				|| !LogisticsData::instance->canHaveMC2XSupport( unit->missionSwitch )
				|| ( forceGroupBar.getIconCount() + unit->count > MAX_ICONS );
			button.disable( off );
		}

		if ( shownButtonAt( &button, 1, mouseX, mouseY ) )
		{
			helpTextHeaderID = mc2xSupportData[i].helpTextHeader;
			helpTextID = mc2xSupportData[i].helpTextID;
			if ( released && ( button.state == ControlButton::ENABLED ) )
			{
				LogisticsData::instance->decrementResourcePoints( unit->cost );
				mc2xPendingBlock = block;
				addingVehicle = true;
				getButton( INFO_COMMAND )->press( 0 );
				for ( int v = 0; v < LAST_VEHICLE; v++ )
				{
					if ( vehicleButtons[v].ID != STOP_VEHICLE )
						vehicleButtons[v].disable( 1 );
				}
				button.press( 1 );
				soundSystem->playDigitalSample( LOG_SELECT );
			}
		}
	}
}

// wolfman-MC2X's exchange and spy map buttons (mc2xhud.h), from its layout;
// other layouts have none
void ControlGui::initMC2XCommands( FitIniFile& buttonFile, bool mc2xHud )
{
	releaseButtonSet( mc2xCommandButtons, mc2xCommandData, kMC2XCommandCount, true );
	if ( mc2xHud )
		loadButtonSet( buttonFile, kMC2XCommandCount, mc2xCommandButtons, mc2xCommandData, "Button", kMC2XCommands );
}

// The exchanges between the mission's C-Bills and resource points, and the
// spy map: every unit on the tac map for a minute of game time.
void ControlGui::updateMC2XCommands( bool bPaused, float mouseX, float mouseY )
{
	if ( spyMapTime > 0.f && !bPaused )
		spyMapTime -= frameLength;
	tacMap.setSpyView( spyMapTime > 0.f );

	if ( !mc2xCommandButtons )
		return;

	// MC2X has no multiplayer
	const bool shown = !MPlayer && LogisticsData::instance;
	const long cBills = shown ? LogisticsData::instance->getCBills() : 0;
	const long resourcePoints = shown ? LogisticsData::instance->getResourcePoints() : 0;
	const bool released = leftClicked();
	Mover* first = 0;
	const mc2xhud::Selection selection = shown ? mc2xSelection( &first ) : mc2xhud::Selection();
	// an empty selection while hidden, which shows none of these
	const bool dropshipFire = mc2xhud::shows( mc2xhud::kDropshipFire, selection );
	const bool supplyModes = mc2xhud::shows( mc2xhud::kRechargeMode, selection );
	const bool rechargeIndicator = mc2xhud::shows( mc2xhud::kRechargeIndicator, selection );
	if ( !dropshipFire )
		dropshipFireArmed = false;
	if ( !mc2xhud::shows( mc2xhud::kPickUp, selection ) )
		pickUpArmed = false;
	// stock's buttons in the places these take (Reload shows with Recharge)
	getButton( CUR_RANGE )->hide( dropshipFire );
	getButton( FIRE_FROM_CURRENT_POS )->hide( supplyModes );
	if ( supplyModes )
		getButton( REPAIR )->hide( 1 );
	// and MC2X's own Formation button and indicator, which share them
	if ( formationButtons && ( supplyModes || rechargeIndicator ) )
	{
		formationMenuOpen = false;
		for ( int f = 0; f < formation::kButtonCount; f++ )
			formationButtons[f].hide( 1 );
	}

	for ( int i = 0; i < kMC2XCommandCount; i++ )
	{
		ControlButton& button = mc2xCommandButtons[i];
		const bool forSelection = mc2xhud::isSelectionButton( button.ID );
		const bool buttonShown = shown && ( !forSelection || mc2xhud::shows( button.ID, selection ) );
		button.hide( !buttonShown );
		if ( !buttonShown )
			continue;

		if ( forSelection )
		{
			bool pressed = false;
			if ( button.ID == mc2xhud::kDropshipFire )
				pressed = dropshipFireArmed;
			else if ( button.ID == mc2xhud::kPickUp )
				pressed = pickUpArmed;
			else if ( button.ID == mc2xhud::kRechargeMode )
				pressed = mc2xunits::supplyMode( first ) == mc2xunits::kRecharge;
			else if ( button.ID == mc2xhud::kReloadMode )
				pressed = mc2xunits::supplyMode( first ) == mc2xunits::kReload;
			else if ( button.ID == mc2xhud::kRechargeIndicator )
				pressed = mc2xunits::rechargeInReach( first );
			button.disable( 0 );
			button.press( pressed );
		}
		else
		{
			const bool spyRunning = ( button.ID == mc2xhud::kSpyMap ) && ( spyMapTime > 0.f );
			if ( spyRunning )
			{
				button.disable( 0 );
				button.press( 1 );
			}
			else
			{
				if ( button.state == ControlButton::PRESSED )
					button.press( 0 );
				button.disable( !mc2xhud::canUse( button.ID, cBills, resourcePoints ) );
			}
		}

		if ( !shownButtonAt( &button, 1, mouseX, mouseY ) )
			continue;
		helpTextHeaderID = mc2xCommandData[i].helpTextHeader;
		helpTextID = mc2xCommandData[i].helpTextID;
		if ( released && forSelection && ( button.ID != mc2xhud::kRechargeIndicator ) )
		{
			handleMC2XUnitCommand( button.ID );
			soundSystem->playDigitalSample( LOG_SELECT );
			continue;
		}
		if ( !released || ( button.state != ControlButton::ENABLED ) )
			continue;

		const long toResourcePoints = mc2xhud::exchange( button.ID, cBills, resourcePoints );
		if ( toResourcePoints > 0 )
		{
			LogisticsData::instance->decrementCBills( toResourcePoints );
			LogisticsData::instance->addResourcePoints( toResourcePoints );
		}
		else if ( toResourcePoints < 0 )
		{
			LogisticsData::instance->decrementResourcePoints( -toResourcePoints );
			LogisticsData::instance->addCBills( -toResourcePoints );
		}
		else if ( button.ID == mc2xhud::kSpyMap )
		{
			LogisticsData::instance->decrementCBills( mc2xhud::kSpyMapCost );
			spyMapTime = mc2xhud::kSpyMapSeconds;
			handleClick( TACMAP_TAB );
		}
		soundSystem->playDigitalSample( LOG_SELECT );
	}
}

// MC2X's buttons for the selected units (mc2xhud.h, mc2xunits.h)
void ControlGui::handleMC2XUnitCommand( int button )
{
	if ( button == mc2xhud::kDropshipFire )
	{
		dropshipFireArmed = !dropshipFireArmed;
		return;
	}
	if ( button == mc2xhud::kPickUp )
	{
		pickUpArmed = !pickUpArmed;
		return;
	}

	// the supply modes toggle: on for all, or off when all have it
	Mover* first = 0;
	for ( long i = 0; !first && ( i < Team::home->getRosterSize() ); i++ )
	{
		Mover* pMover = (Mover*)Team::home->getMover( i );
		if ( mc2xSelected( pMover ) )
			first = pMover;
	}
	int mode = mc2xunits::kSupplyOff;
	if ( button == mc2xhud::kRechargeMode )
		mode = ( mc2xunits::supplyMode( first ) == mc2xunits::kRecharge ) ? mc2xunits::kSupplyOff : mc2xunits::kRecharge;
	else if ( button == mc2xhud::kReloadMode )
		mode = ( mc2xunits::supplyMode( first ) == mc2xunits::kReload ) ? mc2xunits::kSupplyOff : mc2xunits::kReload;

	for ( long i = 0; i < Team::home->getRosterSize(); i++ )
	{
		Mover* pMover = (Mover*)Team::home->getMover( i );
		if ( !mc2xSelected( pMover ) )
			continue;
		switch ( button )
		{
			case mc2xhud::kRechargeMode:
			case mc2xhud::kReloadMode:
				mc2xunits::setSupplyMode( pMover, mode );
				break;
			case mc2xhud::kHideId:
				mc2xunits::setIdHidden( pMover, true );
				break;
			case mc2xhud::kUnhideId:
				mc2xunits::setIdHidden( pMover, false );
				break;
			case mc2xhud::kDropOff:
				mc2xunits::dropOff( pMover );
				break;
			case mc2xhud::kExitUnit:	// shown for one unit only
				mc2xunits::exitUnit( pMover );
				break;
		}
	}
}

void ControlGui::endPickUp( Mover* target )
{
	pickUpArmed = false;
	Mover* first = 0;
	const mc2xhud::Selection selection = mc2xSelection( &first );
	if ( !first || !mc2xhud::shows( mc2xhud::kPickUp, selection ) || !mc2xunits::pickUp( first, target ) )
	{
		soundSystem->playDigitalSample( INVALID_GUI );
		return;
	}
	soundSystem->playDigitalSample( LOG_SELECT );
}

// as renderVehicleTab draws stock's: the one chosen framed, prices below
void ControlGui::renderMC2XSupport()
{
	if ( !mc2xSupportButtons )
		return;

	char buffer[32];
	for ( int i = 0; i < mc2xsupport::kUnitCount; i++ )
	{
		ControlButton& button = mc2xSupportButtons[i];
		if ( button.state == ControlButton::HIDDEN )
			continue;
		button.render();

		long color = button.isEnabled() ? 0xff005392 : 0xff7f7f7f;
		if ( button.state == ControlButton::PRESSED )
		{
			ControlButton::makeUVs( button.location, ControlButton::ENABLED, *button.data );
			GUI_RECT rect = { (long)button.location[0].x, (long)button.location[0].y,
				(long)button.location[2].x, (long)button.location[2].y };
			button.render();
			ControlButton::makeUVs( button.location, button.state, *button.data );
			drawEmptyRect( rect, 0xffffffff, 0xffffffff );
			color = 0xffffffff;
		}

		const mc2xsupport::Unit* unit = mc2xsupport::unitForBlock( mc2xsupport::kFirstUnit + i );
		long left = float2long( button.location[0].x );
		long top = float2long( button.location[2].y + TEXT_SKIP );
		long right = float2long( button.location[2].x );
		long bottom = float2long( button.location[2].y + 30 + TEXT_SKIP );
		mc2::fmt::to_buf( buffer, "{}", unit->cost );
		vehicleFont.render( buffer, left, top, right - left, bottom - top, color, 0, 2 );
	}
}
