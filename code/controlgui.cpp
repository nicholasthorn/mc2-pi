/*************************************************************************************************\
controlGui.cpp			: Implementation of the controlGui component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#include "controlgui_internal.h"




ControlGui* ControlGui::instance = 0;



ButtonData*	ControlGui::buttonData = NULL;
ButtonData* ControlGui::vehicleData = NULL;

long ControlGui::hiResOffsetX = 0;
long ControlGui::hiResOffsetY = 0;

long ControlGui::OBJECTIVESTOP= 0;
long ControlGui::OBJECTIVESLEFT= 0;
long ControlGui::OBJECTIVESSKIP= 0;
long ControlGui::OBJECTIVESTOTALRIGHT= 0;
long ControlGui::OBJEECTIVESHEADERSKIP= 0;
long ControlGui::OBJECTIVESHEADERTOP= 0;
long ControlGui::OBJECTIVEBOXX= 0;
long ControlGui::OBJECTIVEBOXSKIP= 0;
long ControlGui::OBJECTIVECHECKSKIP= 0;
long ControlGui::OBJECTIVEHEADERLEFT = 0;
long ControlGui::HELPAREA_LEFT = 0;
long ControlGui::HELPAREA_BOTTOM = 0;
long ControlGui::RPLEFT = 0;
long ControlGui::RPTOP = 0;




long ControlGui::vehicleCosts[LAST_VEHICLE] = 
{
	7000, 
	8000,
	2000,
	6000,
	2000,
	4000,
	10000,
	0
};

const char* ControlGui::vehicleNames[5] = {
	"repairTruck",
	"scout",
	"minelayer",
	"pv20600",
	"guardTower"// needs to be recovery

};

long ControlGui::vehicleIDs[5] = 
{
	182,
	393,
	120,
	147,
	415
};

const char* ControlGui::vehiclePilots[5] =
{
	"PMWRepair",
	"PMWScout",
	"PMWMinelayer",
	"PMWRecover",
	"PMWGuardTower"
};


unsigned long ControlGui::WALK =	0;
unsigned long ControlGui::RUN =		0x01;
unsigned long ControlGui::GUARD =	0x02;
unsigned long ControlGui::JUMP =	0x04;

MoveInfo ControlGui::objectiveMoveInfo[OBJECTVE_MOVE_COUNT] = 
{
	0.0f,-640,
	0.0f, 0
};

 MoveInfo ControlGui::missionResultsMoveInfo[RESULTS_MOVE_COUNT] = 
 {

	0.0f, -65,
	0.16f, 0,
	0.24f, -10
};


ControlGui::ControlGui()
{
	gosASSERT( !instance );
	instance = this;
	idToUnPress = -1;
	renderObjectives = 0;
	addingVehicle = 0;
	addingArtillery = 0;
	addingSalvage = 0;
	wasLayingMines = 0;

	bMovie = NULL;
	moviePlaying = 0;

	helpTextHeaderID = 0;
	helpTextID = 0;

	rectInfos = NULL;
	rectCount = 0;	
	staticInfos = 0;
	staticCount = 0;
	buttons = 0;
	buttonData = 0;
	vehicleButtons = 0;
	vehicleData = 0;
	formationButtons = 0;
	formationData = 0;
	formationMenuOpen = false;
	formationKind = formation::kNone;
	speedButtonArt = false;
	speedButton.data = &speedButtonData;
	speedButton.state = ControlButton::HIDDEN;
	mc2xSupportButtons = 0;
	mc2xSupportData = 0;
	support2Tab = 0;
	support2TabData = 0;
	supportPage = 1;
	mc2xPendingBlock = -1;
	mc2xCommandButtons = 0;
	mc2xCommandData = 0;
	spyMapTime = 0.f;
	dropshipFireArmed = false;
	pickUpArmed = false;

	videoInfos = 0;
	videoInfoCount = 0;

	timerInfos = 0;
	timerInfoCount = 0;

	curOrder = 0;
	fireFromCurrentPos = 0;
	mouseInVehicleStopButton = 0;

	pauseWnd = new PauseWindow;

	renderStatusInfo = 0;
	missionStatusInfos = 0;

	objectiveTime = 0.0f;

	infoWnd = 0;
	bChatting = 0;

	if ( !infoWnd )
	{
		infoWnd = new InfoWindow;
	}

	objectiveInfos = 0;

	swapResolutions( Environment.screenWidth, Environment.screenHeight );
	resultsTime = 0;

	twoMinWarningPlayed = false;
	thirtySecondWarningPlayed = false;

	tabFlashTime = 0;

	memset( chatInfos, 0, MAX_CHAT_COUNT * sizeof ( ChatInfo ) );
	lastChatIsForceGroup = false;

	chatEdit.text.SetBufferSize( 512 );
	playerNameEdit.setBufferSize( 16 ); // pre - alloc 

	buttonToPress 	= -1;
	rpNumFlashes 	= 0;
	rpFlashTime		= 0.0f; 
	chatIsTeamOnly = 0;
	bServerWarningShown = 0;

}

ControlGui::~ControlGui()
{
	if ( staticInfos )
		delete [] staticInfos;
	staticInfos = 0;

	if ( videoInfos )
		delete [] videoInfos;

	if ( objectiveInfos )
		delete [] objectiveInfos;

	if ( timerInfos )
		delete [] timerInfos;

	timerInfos = 0;

	if ( rectInfos )
		delete [] rectInfos;
	rectInfos = 0;

	if ( buttonData )
		delete [] buttonData;
	buttonData = 0;

	if ( buttons )
		delete [] buttons;
	buttons = 0;

	if ( infoWnd )
		delete infoWnd;
	infoWnd = 0;

	if ( pauseWnd )
		delete pauseWnd;
	pauseWnd = 0;

	if ( vehicleButtons )
		delete [] vehicleButtons;
	vehicleButtons = 0;

	if ( vehicleData )
		delete [] vehicleData;
	vehicleData = 0;

	releaseButtonSet( formationButtons, formationData, formation::kButtonCount, false );
	releaseButtonSet( mc2xSupportButtons, mc2xSupportData, mc2xsupport::kUnitCount, false );
	releaseButtonSet( support2Tab, support2TabData, 1, false );
	releaseButtonSet( mc2xCommandButtons, mc2xCommandData, kMC2XCommandCount, false );

	if ( missionStatusInfos )
		delete [] missionStatusInfos;

	missionStatusInfos = 0;
	instance = NULL;

	if (bMovie)
	{
		delete bMovie;
		bMovie = NULL;
	}
}

bool ControlGui::pushButton (long buttonId)
{
	buttonToPress = buttonId;

	//I KNOW its hard-coded, OK?
	if ((buttonId >= 12) && (buttonId <= 14))
	{
		//Unpress TacMap if we didn't want to press that.
		if ((buttonId != 12) && getButton(12)->state & ControlButton::PRESSED)
			getButton(12)->press(false);
	
		//Unpress Info Button if we didn't want to press that.
		if ((buttonId != 13) && getButton(13)->state & ControlButton::PRESSED)
			getButton(13)->press(false);
	
		//Unpress VehicleTab if we didn't want to press that.
		if ((buttonId != 14) && getButton(14)->state & ControlButton::PRESSED)
			getButton(14)->press(false);
	}

	return true;
}

bool ControlGui::flashRPTotal (long numFlashes)
{
	rpNumFlashes = numFlashes;
	rpFlashTime = 0.0f;

	return true;
}

bool ControlGui::animateTacMap (int buttonId,float timeToScroll,long numFlashes)
{
	return tacMap.animate(abs(buttonId), numFlashes);
}

bool ControlGui::isOverTacMap()
{
	bool bMouseInsideTacArea = 0;

	if ( rectInfos[0].rect.left <= userInput->getMouseX()
		&& rectInfos[0].rect.right >= userInput->getMouseX()
		&& rectInfos[0].rect.top <= userInput->getMouseY()
		&& rectInfos[0].rect.bottom >= userInput->getMouseY() )
	{
		bMouseInsideTacArea = true; 
	}

	if ( getButton( TACMAP_TAB )->state & ControlButton::PRESSED )
		return true;

	return false;
}

bool ControlGui::inRegion( int mouseX, int mouseY, bool bPaused )
{
	if ( shownButtonAt( formationButtons, formation::kButtonCount, mouseX, mouseY )
		|| shownButtonAt( mc2xSupportButtons, mc2xsupport::kUnitCount, mouseX, mouseY )
		|| shownButtonAt( support2Tab, 1, mouseX, mouseY )
		|| shownButtonAt( mc2xCommandButtons, kMC2XCommandCount, mouseX, mouseY ) )
		return true;

	// asked before the HUD is set up (remaster a41a26bc7); this also keeps the
	// static and rect loops below away from their arrays, which teardown frees
	// without resetting the counts
	if ( !buttons )
		return false;
	for ( int i = 0; i < LAST_COMMAND; i++ )
	{
		if ( (buttons[i].location[0].x)  <= mouseX && 
			 buttons[i].location[3].x >= mouseX && 
			 buttons[i].location[0].y <= mouseY &&
			 buttons[i].location[1].y >= mouseY )
			 return true;
	}
	
	for (int i = 0; i < staticCount; i++ )
	{
		if ( staticInfos[i].isInside( mouseX, mouseY ) )
			return true;
	}

	for (int i = 0; i < rectCount; i++ )
	{
		if ( (rectInfos[i].rect.left)  <= mouseX && 
			 rectInfos[i].rect.right >= mouseX && 
			 rectInfos[i].rect.top <= mouseY &&
			 rectInfos[i].rect.bottom >= mouseY )
			 return true;
	}

	if ( bPaused && pauseWnd && pauseWnd->inRect( mouseX, mouseY ) )
		return true;

	return false;
}

void ControlGui::addMover (MoverPtr mover)
{
	if (mover->getCommanderId() == Commander::home->getId()) 
	{
		if ( turn > 3 )
			mover->removeFromUnitGroup( 1 );

		if ( mover->getObjectType()->getObjectTypeClass() == BATTLEMECH_TYPE )
			forceGroupBar.addMech( mover );
		else //if ( mover->getSpeed() > 0 ) // don't add guard towers
			forceGroupBar.addVehicle( mover );
	}
}

void ControlGui::removeMover (MoverPtr mover) {

	if (mover->getCommanderId() == Commander::home->getId())
		forceGroupBar.removeMover(mover);
}

void ControlGui::initMechs()
{
	forceGroupBar.removeAll();

	Team* pTeam = Team::home;

	if ( !pTeam )
		return;

	for ( int i = 0; i < pTeam->getRosterSize(); ++i )
	{
		Mover* pMover = pTeam->getMover( i );
		if (pMover && pMover->getExists() && pMover->isOnGUI())
		{
			if (pMover->getCommander()->getId() == Commander::home->getId())
			{
				pMover->setSelected( 1 );
		
				addMover(pMover);
			}
		}
	}

	if ( MPlayer )
	{
		mpStats[0].init();

		for ( int i = 0; i < 8; i++ )
		{
			mpStats[i+1] = mpStats[i];
		}
	}
}

bool ControlGui::getRun( )
{
	return (curOrder & RUN) != 0;	// Run and Guard can both be on
}
void ControlGui::toggleJump( )
{
	curOrder ^= JUMP;
	curOrder &= JUMP;
	getButton( JUMP_COMMAND )->press( curOrder & JUMP ? true : false);
	getButton( RUN_COMMAND )->press( curOrder & RUN ? true : false);
	getButton( GUARD_COMMAND )->press( curOrder & GUARD ? true : false);
}
bool ControlGui::getJump( )
{
	return curOrder == JUMP;
}
void ControlGui::toggleDefaultSpeed( )
{
	curOrder ^= RUN;
	curOrder &= ( RUN | GUARD );
	getButton( RUN_COMMAND )->press( curOrder & RUN ? true : false );
	getButton( GUARD_COMMAND )->press( curOrder & GUARD ? true : false );
	getButton( JUMP_COMMAND )->press( curOrder & JUMP ? true : false);

}

void ControlGui::setDefaultSpeed()
{
	curOrder = 0;
	getButton( JUMP_COMMAND )->press( 0 );
	getButton( GUARD_COMMAND )->press( 0 );
	getButton( RUN_COMMAND )->press( 0 );
	getButton( REPAIR )->press( 0 );
	getButton( SALVAGE )->press( 0 );
	getButton( INFO_COMMAND )->press( 0 );
}
bool ControlGui::isDefaultSpeed()
{
	return getWalk();
}
bool ControlGui::getWalk( )
{
	return curOrder == WALK;
}
void ControlGui::toggleGuard( )
{
	curOrder ^= GUARD;
	curOrder &= ( GUARD | RUN ); // can run and guard
	getButton( GUARD_COMMAND )->press( curOrder & GUARD ? true : false );
	getButton( JUMP_COMMAND )->press( curOrder & JUMP ? true : false);
	getButton( RUN_COMMAND )->press( curOrder & RUN ? true : false);
}
bool ControlGui::getGuard( )
{
	return (curOrder & GUARD) != 0;	// Run and Guard can both be on
}

void ControlGui::setRange( int Range )
{
	// apply to all selected mechs
	Team* pTeam = Team::home;
	for ( int i = 0; i < pTeam->getRosterSize(); ++i )
	{
		Mover* pMover = pTeam->getMover( i );
		if ( pMover->isSelected() && pMover->getCommander()->getId() == Commander::home->getId() )
		{
			pMover->attackRange = Range;
			// only want to apply to future order
//			pMover->getPilot()->changeAttackRange( Range );
		}
	}
}

int		ControlGui::getCurrentRange()
{
	int range = -1;
	
	Team* pTeam = Team::home;
	for ( int i = 0; i < pTeam->getRosterSize(); ++i )
	{
		Mover* pMover = pTeam->getMover( i );
		if ( pMover->isSelected() && pMover->getCommander()->getId() == Commander::home->getId() )
		{
			if ( range != -1 && range != pMover->attackRange )
			{
				return FIRERANGE_OPTIMAL;
			}
			else
				range = pMover->attackRange;
		}
	}

	return range;
	
}


void ControlButton::render()
{
	if ( state != HIDDEN )
	{
		unsigned long gosID = mcTextureManager->get_gosTextureHandle( data->textureHandle );
		gos_SetRenderState( gos_State_Texture, gosID ); 
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
		gos_SetRenderState( gos_State_Filter, gos_FilterNone);
		gos_SetRenderState( gos_State_AlphaTest, true);
		gos_SetRenderState( gos_State_TextureAddress, gos_TextureClamp );

		gos_DrawQuads( location, 4 );

		if ( data->textID )
		{
			char buffer[256];
			cLoadString( data->textID, buffer, 256 );
			unsigned long height = data->textFont.height();
			
			data->textFont.render( buffer, location[0].x,
				(location[0].y + location[2].y)/2 - height/2 + 1,
				location[2].x - location[0].x,
				location[2].y - location[0].y,
				data->textColors[state], 0, 2 );
		}
	}
}

void ControlButton::press(bool bPress)
{
	if ( !isEnabled() )
		return;

	state = bPress ? PRESSED : ENABLED;
	ControlButton::makeUVs( location, state, *data );	
	
}

void ControlButton::makeAmbiguous( bool bAmbiguous )
{
	state = bAmbiguous ? AMBIGUOUS : ENABLED;
	ControlButton::makeUVs( location, state, *data );	

}

void ControlButton::disable( bool bDisable )
{
	state = (bDisable ? DISABLED : (state == PRESSED ?  PRESSED : ENABLED));
	ControlButton::makeUVs( location, state, *data );
}

void ControlButton::hide( bool bHide )
{
	if ( !bHide && state != HIDDEN )
		return;
	state = bHide ? HIDDEN : ENABLED;
	if ( state !=  HIDDEN )
		ControlButton::makeUVs( location, state, *data );
}

bool ControlButton::isEnabled()
{
	return state == ENABLED || state == PRESSED || state == AMBIGUOUS;
}

void ControlButton::move( float deltaX, float deltaY )
{
	for ( int i = 0; i < 4;i++ )
	{
		location[i].x += deltaX;
		location[i].y += deltaY;
	}
}



ControlButton*		ControlGui::getButton( int ID )
{
	for( int i = 0; i < LAST_COMMAND; i++ )
	{
		if ( buttons[i].ID == ID )
			return &buttons[i];
	}

	for (int i = 0; i < LAST_VEHICLE; i++ )
	{
		if ( vehicleButtons[i].ID == ID )
			return &vehicleButtons[i];
	}


	return NULL;
}

void ControlButton::makeUVs( gos_VERTEX* vertices, int State, ButtonData& data )
{
		float left = data.stateCoords[State][0];
		float top = data.stateCoords[State][1];

		if ( left == -1 || top == -1 )
		{
			SPEW(( 0, "makeUVs given an Invalid state\n" ));
		}
		
		float width = data.textureWidth;
		float height = data.textureHeight;

		float right = left + width;
		float bottom = top + height;

		if ( data.fileWidth && data.fileHeight ) // will crash if 0
		{

			if ( data.textureRotated )
			{
				vertices[0].u = right/(float)data.fileWidth + (.1f / (float)data.fileWidth);;
				vertices[1].u = left/(float)data.fileWidth + (.1f / (float)data.fileWidth);;
				vertices[2].u = left/(float)data.fileWidth + (.1f / (float)data.fileWidth);
				vertices[3].u = right/(float)data.fileWidth + (.1f / (float)data.fileWidth);

				vertices[0].v = top/(float)data.fileHeight + (.1f / (float)data.fileWidth);;
				vertices[1].v = top/(float)data.fileHeight + (.1f / (float)data.fileWidth);;
				vertices[2].v = bottom/(float)data.fileHeight + (.1f / (float)data.fileHeight);;
				vertices[3].v = bottom/(float)data.fileHeight + (.1f / (float)data.fileHeight);;
			}
			else

			{
				{
					vertices[0].u = vertices[1].u =  left/(float)data.fileWidth + (.1f / (float)data.fileWidth);;
					vertices[2].u = vertices[3].u = right/(float)data.fileWidth + (.1f / (float)data.fileWidth);

					vertices[0].v = vertices[3].v = top/(float)data.fileHeight + (.1f / (float)data.fileWidth);;
					vertices[1].v = vertices[2].v = bottom/(float)data.fileHeight + (.1f / (float)data.fileHeight);
				}
			}
		}
}

void ControlButton::toggle()
{
	if ( state & DISABLED )
		return;
	else if ( state & HIDDEN )
		return;
	if ( state & PRESSED )
		press( 0 );
	else
		press( 1 );
}

void ControlButton::setColor( unsigned long newColor )
{
	for ( int i = 0; i < 4; i++ )
		location[i].argb = newColor;
}

//*************************************************************************************************
// end of file ( controlGui.cpp )
