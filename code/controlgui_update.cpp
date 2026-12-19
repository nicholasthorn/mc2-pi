// ControlGui: ControlGui::update, and the button click / stop handlers.
// Declared in the class headers; shared names in controlgui_internal.h.
#include "controlgui_internal.h"

void ControlGui::update( bool bPaused, bool bLOS )
{
	mouseInVehicleStopButton = 0;
	bool bMouseInButton = 0;

	showServerMissing();

	if ( bPaused )
		pauseWnd->update();

	if (moviePlaying && bMovie)
	{
		bool result = bMovie->update();
		if (result)
		{
			moviePlaying = false;
			delete bMovie;
			bMovie = NULL;
		}
	}

	//Just update the movie.  DO not update anything else if in movieMode!!
	if (eye && eye->inMovieMode)
		return;

	if ( idToUnPress != -1 )
	{
		getButton( idToUnPress )->press( false );
	}
	
	float mouseX = userInput->getMouseX();
	float mouseY = userInput->getMouseY();

	
	// also going to initialize buttons here
	for ( int i = LAST_COMMAND - 1; i > -1; i-- )
	{		
		if ( buttons[i].location[0].x <= mouseX && mouseX <= buttons[i].location[2].x
				&& mouseY >= buttons[i].location[0].y && mouseY <= buttons[i].location[1].y  )
		{
				
			if ( buttons[i].state != ControlButton::HIDDEN )
			{
				helpTextHeaderID = buttonData[i].helpTextHeader;
				helpTextID = buttonData[i].helpTextID;
				bMouseInButton = true;
				long lastX = mouseX - userInput->getMouseXDelta();
				long lastY = mouseY - userInput->getMouseYDelta();

				if ( buttons[i].location[0].x > lastX || lastX > buttons[i].location[2].x
				|| lastY < buttons[i].location[0].y || lastY > buttons[i].location[1].y )
				{
					soundSystem->playDigitalSample( LOG_HIGHLIGHTBUTTONS );
				}
			}
			
			if ( userInput->leftMouseReleased() && !userInput->isLeftDrag()
				&& !userInput->wasLeftDrag() )
			{
				{
					handleClick( buttons[i].ID );
				}
			}
		}
	}	
	
	if ((buttonToPress != -1) && getButton(buttonToPress))
	{
		getButton(buttonToPress)->press(true);
		buttonToPress = -1;
	}
	
	// update all the attack ranges
	Team* pTeam = Team::home;
	long bMover = 0;
	bool bJump = 1;

	// if no mover is selected, disable range buttons
	for (int i = DEFAULT_RANGE; i < STOP_COMMAND; i++ )
	{
		buttons[i].disable( false );
	}

	bool bMineLayer = 1;
	bool bSalvage = 1;
	bool bRepair = 1;
	bool bGuardTower = 1;
	bool bPressGuardTower = 1;

	Mover* pSelectedMover = 0;
	int holdPositionCount = 0;
	
	for (int i = 0; i < pTeam->getRosterSize(); ++i )
	{
		Mover* pMover = (Mover*)pTeam->getMover( i );
		
		if ( pMover->isSelected() && pMover->getCommander()->getId() == Commander::home->getId() )
		{
		//	if ( !isSelectingebject() )
			{
				bMineLayer &= ( (pMover->isMineLayer()) ? 1 : 0 );
				bSalvage &=  ( pMover->isRecover() ? 1 : 0 );
				bRepair &=  ( pMover->isRefit() && pMover->getRefitPoints() ? 1 : 0 );
				bGuardTower &= ( pMover->maxMoveSpeed ? 0 : 1 );
				if ( bGuardTower )
					bPressGuardTower &= pMover->suppressionFire;
				
				if ( pMover->getPilot()->getNumTacOrdersQueued ()  ) 
					getButton( STOP_COMMAND )->disable( false );
				switch( pMover->attackRange )
				{
				case FIRERANGE_SHORT:
					getButton( SHORT_RANGE )->press( true );
					break;
				case FIRERANGE_LONG:
					getButton( LONG_RANGE )->press( true );
					break;
				case FIRERANGE_MEDIUM:
					getButton( MED_RANGE )->press( true );
					break;
				case FIRERANGE_OPTIMAL:
					getButton( DEFAULT_RANGE )->press( true );
					break;
				case FIRERANGE_CURRENT:
					holdPositionCount++;
					break;
				}

				bJump &= pMover->canJump();
				pSelectedMover = pMover;
				bMover ++;

			}

		}
	}

	if ( !holdPositionCount )
	{
		getButton( CUR_RANGE )->press( 0 );
	}
	else if ( holdPositionCount != bMover )
	{
		getButton( CUR_RANGE )->makeAmbiguous( true );
	}
	else 
		getButton( CUR_RANGE )->press( 1 );
		

	int rangeCount = 0;
	for (int i = 0; i < 4; i++ )
	{
		if ( getButton( DEFAULT_RANGE + i )->state & ControlButton::PRESSED )
		{
			rangeCount ++;
		}
	}

	if ( rangeCount > 1 )
	{
		for (int i = 0; i < 4; i++ )
		{
			if ( getButton( DEFAULT_RANGE + i )->state & ControlButton::PRESSED )
			{
				getButton( DEFAULT_RANGE + i )->makeAmbiguous( true );
			}
		}
	}


	// if no mover is selected, disable range buttons
	if ( !bMover )
	{
		for (int i = DEFAULT_RANGE; i < STOP_COMMAND; i++ )
			buttons[i].disable( true );
	}
	else
	{
		getButton( STOP_COMMAND )->disable( false );
	
	}

	
	if ( bMover && bMineLayer )
	{
		if ( !bMouseInButton )
			setRolloverHelpText( IDS_MINELAYER_HELP );
		getButton( LAYMINES )->disable( 0 );
		getButton( SALVAGE )->hide( 1 );
		getButton( REPAIR )->hide( 1 );
		getButton( GUARDTOWER )->hide( 1 );
	}	
	else if ( bMover && bSalvage )
	{
		if ( !bMouseInButton )
			setRolloverHelpText( IDS_RECOVER_HELP );
		getButton( SALVAGE )->disable( 0 );
		getButton( SALVAGE )->press( 1 );
		getButton( LAYMINES )->hide( 1 );
		getButton( REPAIR )->hide( 1 );
		getButton( GUARDTOWER )->hide( 1 );
		wasLayingMines = 0;
	}
	else if ( bMover && bRepair )
	{
		if ( !bMouseInButton )
			setRolloverHelpText( IDS_REPAIR_HELP );
		getButton( REPAIR )->disable( 0 );
		getButton( REPAIR )->press( 1 );
		getButton( LAYMINES )->hide( 1 );
		getButton( SALVAGE )->hide( 1 );
		getButton( GUARDTOWER )->hide( 1 );
		wasLayingMines = 0;
	}
	else if ( bMover && bGuardTower )
	{
		getButton( REPAIR )->hide( 1 );
		getButton( LAYMINES )->hide( 1 );
		getButton( SALVAGE )->hide( 1 );
		getButton( GUARDTOWER )->hide( 0 );
		if ( bPressGuardTower )
			getButton( GUARDTOWER )->press( 1 );
		else
			getButton( GUARDTOWER )->press ( 0 );

	}
	else
	{
		getButton( LAYMINES )->hide( 1 );
		getButton( REPAIR )->hide( 1 );
		getButton( SALVAGE )->hide( 1 );
		getButton( GUARDTOWER )->hide( 1 );
		wasLayingMines = 0;
	}

	// MC2X's Formation button takes the same place, for any other units
	updateFormationButtons( bMover && !bMineLayer && !bSalvage && !bRepair && !bGuardTower, mouseX, mouseY );
	updateSpeedButton( !( bMover && ( bMineLayer || bSalvage || bRepair || bGuardTower ) ), mouseX, mouseY );
	updateMC2XCommands( bPaused, mouseX, mouseY );
	
	if ( bMover && bJump )
		getButton( JUMP_COMMAND )->disable( false );
	else
		getButton( JUMP_COMMAND )->disable( true );

	// upate all the orders	
	if ( curOrder != WALK && bMover && !isSelectingInfoObject())
	{
		if ( curOrder == JUMP )
			getButton( JUMP_COMMAND )->press( true );
		else if ( curOrder == GUARD )
			getButton( GUARD_COMMAND )->press( true );
		else if ( curOrder == RUN )
			getButton( RUN_COMMAND )->press( true );
	}

	if ( fireFromCurrentPos && bMover )
		getButton( FIRE_FROM_CURRENT_POS )->press( true );
	else
		getButton( FIRE_FROM_CURRENT_POS )->press( false );

	bool bMouseInsideTacArea = 0;

	if ( rectInfos[0].rect.left <= userInput->getMouseX()
		&& rectInfos[0].rect.right >= userInput->getMouseX()
		&& rectInfos[0].rect.top <= userInput->getMouseY()
		&& rectInfos[0].rect.bottom >= userInput->getMouseY() )
	{
		bMouseInsideTacArea = true; 
	}
	
	if ( getButton( TACMAP_TAB )->state & ControlButton::PRESSED )
	{
		tacMap.update();
		if ( bMouseInsideTacArea )
		{
			helpTextHeaderID = IDS_TACMAP;
			helpTextID = IDS_TACMAP_DESC;
		}
	}
	else if ( getButton( INFO_TAB )->state & ControlButton::PRESSED )
	{
		infoWnd->update();
		if ( bMouseInsideTacArea )
		{
			helpTextHeaderID = IDS_INFOTAB;
			helpTextID = IDS_INFOTAB_DESC;
		}
	}
	else if ( bMouseInsideTacArea )
	{
		helpTextHeaderID = IDS_VEHICLE_TAB;
		helpTextID = IDS_VEHICLE_TAB_DESC;
	}

	updateVehicleTab( mouseX, mouseY, bLOS );



	if ( renderObjectives )
		getButton( OBJECTIVES_COMMAND )->press( true );
	else 
		getButton( OBJECTIVES_COMMAND )->press( false );

	forceGroupBar.update();

	getButton( DEFAULT_RANGE )->hide(true);
	getButton( SHORT_RANGE )->hide(true);
	getButton( MED_RANGE )->hide(true);
	getButton( LONG_RANGE )->hide(true);

}

void ControlGui::handleClick( int ID )
{
	if ( getButton( ID )->state & ControlButton::HIDDEN )
		return;

	if ( !getButton( ID )->isEnabled() )
	{
		// need to play sound here
		soundSystem->playDigitalSample(INVALID_GUI);
		return;
	}


	int i;
	int sound = LOG_SELECT;
	
	switch( ID )
	{

	case SAVE_COMMAND:
		mission->missionInterface->togglePause();
		break;
	case SHORT_RANGE:
		setRange( FIRERANGE_SHORT );
		idToUnPress = ID;
		getButton( ID )->press( true );
		break;
	case MED_RANGE:
		setRange( FIRERANGE_MEDIUM );
		idToUnPress = ID;
		getButton( ID )->press( true );
		break;
	case LONG_RANGE:
		setRange( FIRERANGE_LONG );
		idToUnPress = ID;
		getButton( ID )->press( true );
		break;
	case CUR_RANGE:
		toggleHoldPosition();
		break;
	case DEFAULT_RANGE:
		setRange( FIRERANGE_OPTIMAL );
		idToUnPress = ID;
		getButton( ID )->press( true );
		break;
	case JUMP_COMMAND:
		toggleJump();
		break;
	case RUN_COMMAND:
		toggleDefaultSpeed();
		break;
	case GUARD_COMMAND:
		toggleGuard();
		break;
	case STOP_COMMAND:
		idToUnPress = ID;
		getButton( ID )->press( true );
		doStop();
		break;
	case FIRE_FROM_CURRENT_POS:
		toggleFireFromCurrentPos();
		break;
	case TACMAP_TAB:
	case INFO_TAB:
	case VEHICLE_TAB:
		for ( i = TACMAP_TAB; i < TACMAP_TAB + 3; i ++ )
		{
			getButton( i )->press( false );
		}
		getButton( ID )->press( true );
		
		if ( ID == VEHICLE_TAB )
			LogisticsData::instance->rpJustAdded = 0;
		supportPage = 1;	// MC2X's second support tab sets 2 after this
		break;
	case OBJECTIVES_COMMAND:
		if ( !renderObjectives )
		{
			startObjectives( 1 );
			getButton( ID )->press( true );
		}
		else
			renderObjectives = 0;

		sound = LOG_CLICKONBUTTON;
		break;

	case LAYMINES:
	case REPAIR:
	case SALVAGE:
		getButton( ID )->toggle();
		break;
	case GUARDTOWER:
	{
		getButton( ID )->toggle();
		bool bPress = getButton( ID )->state == ControlButton::PRESSED ? 1 : 0;
		for (long i = 0; i < Team::home->getRosterSize(); i++)
		{
			Mover* pMover = (Mover*)Team::home->getMover( i );
			if ( pMover->isSelected() && pMover->isGuardTower() && pMover->getCommander()->getId() == Commander::home->getId())
			{
				pMover->suppressionFire = bPress;
				if (!bPress && MPlayer && !MPlayer->isServer())
				{
					//We send a TAC_ORDER_WAIT which will clear the suppression fire message.
					TacticalOrder tacOrder;
					tacOrder.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_WAIT);

					MPlayer->sendPlayerOrder(&tacOrder, false, 1, &pMover);
				}
			}
		}
	}


		break;
	case INFO_COMMAND:
		for ( i = JUMP_COMMAND; i < INFO_COMMAND; i++ )
			{
				getButton( i )->press( false );
			}
		getButton( ID )->toggle();
		break;
	default:
		sound = -1;
		break;

	}

	soundSystem->playDigitalSample( sound );
}

void ControlGui::doStop()
{
	TacticalOrder tacOrder;
	tacOrder.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_STOP );
	soundSystem->playDigitalSample(BUTTON5);

	Team* pTeam = Team::home;
	
	for (long i = 0; i < pTeam->getRosterSize(); i++)
	{
		Mover* pMover = (Mover*)pTeam->getMover( i );
		if ( pMover->isSelected() && pMover->getCommander()->getId() == Commander::home->getId() )
		{
			tacOrder.attackParams.range = (FireRangeType)pMover->attackRange;
			tacOrder.pack(NULL, NULL);

			//---------------------------------------------------------------------
			// Helper function--perhaps this should just be a part of the mover and
			// group handleTacticalOrder() functions?
			if (MPlayer && !MPlayer->isServer())
				MPlayer->sendPlayerOrder(&tacOrder, false, 1, &pMover);
			else
				pMover->handleTacticalOrder(tacOrder);
		}
	}

	if ( getMines() )
		getButton( LAYMINES )->press( 0 );

	if ( addingArtillery || addingVehicle || addingSalvage )
	{
		handleVehicleClick( STOP_VEHICLE );
		LogisticsData::instance->rpJustAdded = 0;
	}

	if ( getFireFromCurrentPos() )
		toggleFireFromCurrentPos();
		
	setDefaultSpeed();
}

void ControlGui::toggleFireFromCurrentPos()
{
	fireFromCurrentPos = !fireFromCurrentPos;
}
