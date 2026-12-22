// ControlGui: the mission results, objectives and player status screens.
// Declared in the class headers; shared names in controlgui_internal.h.
#include "controlgui_internal.h"


void ControlGui::startObjectives( bool bStart )
{
	if ( !renderObjectives )
		objectiveTime = 0.f;
	else if ( renderStatusInfo )		// reset timer, if we are in results land
		objectiveTime = objectiveMoveInfo[OBJECTVE_MOVE_COUNT-1].time;
	
	renderObjectives = bStart; 

	if ( MPlayer )
	{
		MPlayer->calcPlayerRanks();

		bool scoreShown[MAX_MC_PLAYERS]; // keep track of whose shown the score
		memset( scoreShown, 0, sizeof( bool ) * MAX_MC_PLAYERS );

		long playerCount = 0;
		const MC2Player* players = MPlayer->getPlayers(playerCount);
		
		const MC2Player* sorted[MAX_MC_PLAYERS];
		for ( int j = 0; j < playerCount; j++ )
		{
			sorted[j] = &players[j];
		}
		// cppcheck-suppress uninitvar ; only the first playerCount entries are set, and qsort reads only those
		qsort( sorted, playerCount, sizeof( MC2Player* ), sortStats );

		mpStats[0].setData( NULL, 1 ); // this is the header...
		for ( int i = 1; i < MAX_MC_PLAYERS+1; i++ )
		{
			if ( i-1 < playerCount )
			{
				mpStats[i].setData( sorted[i-1], !scoreShown[sorted[i-1]->team] );
				scoreShown[sorted[i-1]->team] = true;
				mpStats[i].showGUIWindow( true );
			}
			else
				mpStats[i].showGUIWindow( 0 );
		}
	}
};

void ControlGui::renderResults()
{
	if ( renderStatusInfo )
	{
		if ( infoWnd ) // kill info wnd stuff
			infoWnd->setUnit( NULL );

		resultsTime += frameLength;
		float t0, t1, p0, p1;
		t1 = p1 = t0 = p0 = 0.f;
		float delta = 0.f;
		
		// figure out where we are in animation
		for ( int j = 0; j < RESULTS_MOVE_COUNT - 1; j++ )
		{
			if ( missionResultsMoveInfo[j].time <= resultsTime && missionResultsMoveInfo[j+1].time > resultsTime )
			{
				t0 = missionResultsMoveInfo[j].time;
				t1 = missionResultsMoveInfo[j + 1].time;
				p0 = (missionResultsMoveInfo[j].position)	* ((float)Environment.screenWidth)/640.f;
				p1 = (missionResultsMoveInfo[j + 1].position) * ((float)Environment.screenWidth)/640.f;
				break;
			}
		}
		
		// if not done yet
		if ( t1 )
		{

			float dT = resultsTime - t0;
			float currentPosition = p0 + dT * ( (p1 - p0)/(t1 -t0) );
			delta = currentPosition - missionStatusInfos[0].location[0].y;
		}
		else
		{
			delta = missionResultsMoveInfo[OBJECTVE_MOVE_COUNT - 1].position - missionStatusInfos[0].location[0].y;
			// grey down the screen
			GUI_RECT rect = { 0, 0, Environment.screenWidth, Environment.screenHeight };
			drawEmptyRect( rect, 0x44000000 );
			if ( resultsTime < missionResultsMoveInfo[OBJECTVE_MOVE_COUNT - 1].time + .25 )
				startObjectives( 1 );
		}


		for ( int i = 0; i < missionStatusInfoCount; i++ )
		{
			missionStatusInfos[i].move( 0, delta );
			missionStatusInfos[i].render();
		}

		missionStatusRect.rect.top += delta;
		missionStatusRect.rect.bottom += delta;
			

		char text[256];
		if ( Team::home->objectives.Status() == OS_SUCCESSFUL ) 
			cLoadString( IDS_MISSION_SUCCESS, text, 256 );
		else
			cLoadString( IDS_MISSION_FAILED, text, 256 );

		if ( MPlayer )
		{

			if ( MPlayer->playerInfo[MPlayer->commanderID].winner  )
				cLoadString( IDS_MISSION_SUCCESS, text, 256 );
			else
				cLoadString( IDS_MISSION_FAILED, text, 256 );

		}

		gos_TextDrawBackground( missionStatusRect.rect.left, missionStatusRect.rect.top, missionStatusRect.rect.right,
			missionStatusRect.rect.bottom, 0xff000000 );

		missionResultsFont.render( text, missionStatusRect.rect.left, missionStatusRect.rect.top, 
			missionStatusRect.rect.right - missionStatusRect.rect.left,
			missionStatusRect.rect.bottom - missionStatusRect.rect.top,
			missionStatusRect.color,
			0, 3 );

		float fadeTime = objectiveTime - objectiveMoveInfo[OBJECTVE_MOVE_COUNT - 1].time - 3.0f 
			- Team::home->objectives.Count();
		
		if ( !neverEndingStory && (fadeTime > 0.f) )
		{
			long color = interpolateColor( 0x00000000, 0xff000000, fadeTime/1.0f );
			GUI_RECT rect = { 0,0, Environment.screenWidth, Environment.screenHeight };
			drawRect( rect, color );
		}


	}
}

bool playedObjectiveClick[100];
void ControlGui::RenderObjectives()
{
	// make sure we need to do it.
	if ( renderObjectives || renderStatusInfo )
	{
		if ( renderStatusInfo )
		{
			if ( resultsTime < .24f ) // don't start objectives until mission results is done
			{
				memset(playedObjectiveClick,0,sizeof(bool) * 100);
				return;
			}
		}
	
		objectiveTime += frameLength;

		float t0, t1, p0, p1;

		t1 = p1 = t0 = p0 = 0.f;
		float delta = 0.f;
		
		// figure out where we are in animation
		for ( int j = 0; j < OBJECTVE_MOVE_COUNT - 1; j++ )
		{
			if ( objectiveMoveInfo[j].time <= objectiveTime && objectiveMoveInfo[j+1].time > objectiveTime )
			{
				t0 = objectiveMoveInfo[j].time;
				t1 = objectiveMoveInfo[j + 1].time;
				p0 = (objectiveMoveInfo[j].position)	* ((float)Environment.screenWidth)/640.f;
				p1 = (objectiveMoveInfo[j + 1].position) * ((float)Environment.screenWidth)/640.f;
				break;
			}
		}
		
		// if not done yet
		if ( t1 )
		{

			float dT = objectiveTime - t0;
			float currentPosition = p0 + dT * ( (p1 - p0)/(t1 -t0) );
			delta = currentPosition - objectiveInfos[0].location[0].x;
		}
		else
		{
			delta = objectiveMoveInfo[OBJECTVE_MOVE_COUNT - 1].position - objectiveInfos[0].location[0].x;
		}

		// draw little edge pieces
		for ( int i = 0; i < objectiveInfoCount - 3; i++ )
		{
			objectiveInfos[i].move( delta, 0 );
			objectiveInfos[i].render();
		}

		if ( delta )
		{
			OBJECTIVEHEADERLEFT += delta;
			OBJECTIVESLEFT += delta;
		}

		if ( MPlayer && MPlayer->missionSettings.missionType != MISSION_TYPE_OTHER )
		{
			renderPlayerStatus(delta);
			return;
		}


		// draw "Primary"
		char buffer[256];
		cLoadString( IDS_PRIMARY, buffer, 245 );
		drawShadowText( 0xffffffff, 0xff000000, guiFont.getTempHandle(), OBJECTIVEHEADERLEFT, OBJECTIVESTOP, 1, buffer, 0,
			guiFont.getSize() );

		// draw primary objectives
		unsigned long pos = OBJECTIVESTOP;
		pos+= OBJECTIVESSKIP;

		float objectiveCount = -objectiveMoveInfo[OBJECTVE_MOVE_COUNT-1].time;
		int sum = 0;
		int objectiveNum = 0;
		for ( EList< CObjective*, CObjective* >::EIterator iter =  Team::home->objectives.Begin();
			!iter.IsDone(); iter++ )
		{
			if ( ((*iter)->IsActive()) && (!(*iter)->IsHiddenTrigger()) && (1 == (*iter)->Priority()) )
			{
				bool bTotal =  renderStatusInfo && objectiveCount < objectiveTime;  // drawing one per second
				renderObjective( (*iter), OBJECTIVESLEFT, pos, bTotal );
				if ( (*iter)->Status(Team::home->objectives) == OS_SUCCESSFUL && bTotal )
				{
					sum += LogisticsData::objectivePayout( (*iter)->ResourcePoints() );
					if (!playedObjectiveClick[objectiveNum])
					{
						playedObjectiveClick[objectiveNum] = true;
						soundSystem->playDigitalSample(LOG_KILLMARKER);
					}
				}

				pos += OBJECTIVESSKIP;
				objectiveCount += 1.f;
				objectiveNum++;
			}
		}

		pos -= OBJECTIVESSKIP;

		// draw "Secondary"
		cLoadString( IDS_SECONDARY, buffer, 245 );
		pos += OBJEECTIVESHEADERSKIP;
		drawShadowText( 0xffffffff, 0xff000000, guiFont.getTempHandle(), OBJECTIVEHEADERLEFT, pos, 1, buffer, 0,
			guiFont.getSize() );

		// draw secondary objectives
		for (EList< CObjective*, CObjective* >::EIterator iter =  Team::home->objectives.Begin();
			!iter.IsDone(); iter++ )
		{
			if ( ((*iter)->IsActive()) && (!(*iter)->IsHiddenTrigger()) && (!(1 == (*iter)->Priority())) )
			{
				pos += OBJECTIVESSKIP;
				bool bTotal =  renderStatusInfo && objectiveCount < objectiveTime;  // drawing one per second
				renderObjective( (*iter), OBJECTIVESLEFT, pos, bTotal );
				if ( (*iter)->Status(Team::home->objectives) == OS_SUCCESSFUL  && bTotal )
				{
					sum += LogisticsData::objectivePayout( (*iter)->ResourcePoints() );
					if (!playedObjectiveClick[objectiveNum])
					{
						playedObjectiveClick[objectiveNum] = true;
						soundSystem->playDigitalSample(LOG_KILLMARKER);
					}
				}

				objectiveCount += 1.f;
				objectiveNum++;
			}
		}

		if ( renderStatusInfo ) // draw the total
		{
			pos += OBJECTIVESSKIP;

			char total[256];
			char total2[256];
			cLoadString( IDS_TOTAL, total2, 255 );
			snprintf(total,sizeof(total), total2, sum );
			unsigned long width = guiFont.width( total );
			drawShadowText( 0xffffffff, 0xff000000, guiFont.getTempHandle(), OBJECTIVESTOTALRIGHT - width, pos, 0, total,
				0, guiFont.getSize() );

		}

	}
}

void ControlGui::renderPlayerStatus(float xDelta)
{

	bool scoreShown[MAX_MC_PLAYERS]; // keep track of whose shown the score
	memset( scoreShown, 0, sizeof( bool ) * MAX_MC_PLAYERS );


	MPlayer->calcPlayerRanks();
	long playerCount = 0;
	const MC2Player* players = MPlayer->getPlayers(playerCount);
	
	const MC2Player* sorted[MAX_MC_PLAYERS];
	for ( int j = 0; j < playerCount; j++ )
	{
		sorted[j] = &players[j];
	}
	// cppcheck-suppress uninitvar ; only the first playerCount entries are set, and qsort reads only those
	qsort( sorted, playerCount, sizeof( MC2Player* ), sortStats );

	mpStats[0].setData( NULL, 1 ); // this is the header...
	for ( int i = 1; i < MAX_MC_PLAYERS+1; i++ )
	{
		if ( i-1 < playerCount )
		{
			mpStats[i].setData( sorted[i-1], !scoreShown[sorted[i-1]->team] );
			scoreShown[sorted[i-1]->team] = true;
			mpStats[i].showGUIWindow( true );
		}
		else
			mpStats[i].showGUIWindow( 0 );
	}

	GUI_RECT rect = { (long)(mpStats[0].left()-5+xDelta), (long)(mpStats[0].top()-5), 
		(long)(mpStats[0].right()+5+xDelta), (long)(mpStats[0].bottom()+5)};
	
	for (int i = 1; i < 9; i++ )
	{
		if ( mpStats[i].isShowing() )
			rect.bottom += mpStats[0].height() + 4;
	}

	drawRect( rect, 0x7f000000 );

	for (int i = 0; i < 9; i++ )
	{
		mpStats[i].render( xDelta, ((i) * (mpStats[0].height() + 4) ));
	}


/*	long xLocs[4] = {	mpStats[0].getPlayerHeadingX(),
						mpStats[0].getRankingX(),
						mpStats[0].getKillsX(),
						mpStats[0].getLossesX()
					};
	long textIDs[4] = { IDS_MP_STATS_PLAYER_NAME,
						IDS_MP_STATS_SCORE,
						IDS_MP_STATS_KILLS,
						IDS_MP_STATS_LOSSES
						};

	char text[256];
	for ( i = 0; i < 4; i++ )
	{
		cLoadString( textIDs[i], text, 255 );

		drawShadowText( 0xffffffff, 0xff000000, missionResultsFont.getTempHandle(), 
			xLocs[i] + OBJECTIVEHEADERLEFT, OBJECTIVESTOP, 1, text, 0, 1 );
	}*/


}

void ControlGui::renderObjective( CObjective* pObjective, long xPos, long yPos, bool bDrawTotal )
{
	// draw description
	long color = pObjective->Status(Team::home->objectives) == OS_FAILED ?  0xffc61c00 : 
	( pObjective->Status(Team::home->objectives) == OS_SUCCESSFUL ? 0xff41c700 : 0xffffc600 );

	gosASSERT(pObjective->IsActive());
	if (pObjective->ActivateOnFlag() && (20.0/*seconds*//*arbitrary*/ > (mission->actualTime - pObjective->ActivationTime())))
	{
		/* flash the objective text */
		int tempI = (int)(2.0/*Hz*//*flash frequency*/ * (mission->actualTime - pObjective->ActivationTime()));
		int parity = (tempI % 2);
		if (0 == parity)
		{
			color = 0xffffffff;
		}
	}

	drawShadowText( color, 0xff000000, guiFont.getTempHandle(), xPos, yPos, 1, pObjective->LocalizedDescription(), 0,
		guiFont.getSize() );
	if ( bDrawTotal )
	{
		/*these used to be declared as unsigned, but mixing signed and unsigned values
		in arithmetic expressions can be bad news if any intermediate result is negative */
		long width, height;
		long descWidth;
		long dotWidth;
		
		char total[64];
		int amount = pObjective->Status(Team::home->objectives) == OS_SUCCESSFUL ? LogisticsData::objectivePayout( pObjective->ResourcePoints() ) : 0;
		sprintf( total, "%d", amount );
		width = guiFont.width( total );
		
		// draw total
		drawShadowText( 0xffffffff, 0xff000000, guiFont.getTempHandle(), OBJECTIVESTOTALRIGHT - width, yPos, 0, total, 0, 
			guiFont.getSize() );

		// draw .............
		DWORD tmpULong1, tmpULong2;
		gos_TextStringLength( &tmpULong1, &tmpULong2, pObjective->LocalizedDescription() );
		descWidth = (int)tmpULong1;
		height = (int)tmpULong2;
		gos_TextStringLength( &tmpULong1, &tmpULong2, "...................." );
		dotWidth = (int)tmpULong1;
		height = (int)tmpULong2;
		gosASSERT(0 < dotWidth);
		float dotRealWidth = (((float)dotWidth)/20.f);

		float totalLength = (OBJECTIVESTOTALRIGHT - width - xPos - descWidth);
		// a zero font metric would divide by zero (gosASSERT is compiled out)
		long numberOfDots = (dotRealWidth > 0.f) ? (long)(((float)totalLength)/dotRealWidth) : 3;

		if (3 > numberOfDots)
		{
			numberOfDots = 3;
		}
		
		// heap, not _alloca: the count comes from font metrics and is unbounded
		char* dots = new char[numberOfDots+1];
        int i;
		for (i = 0; i < numberOfDots - 2; i++ )
			dots[i] = '.';
		
		dots[i] = 0;

		float dotFinalLength = dotRealWidth * (float)(numberOfDots - 2);

		drawShadowText( color, 0xff000000, guiFont.getTempHandle(), OBJECTIVESTOTALRIGHT - width - dotFinalLength, yPos, 0, dots, 
			0, guiFont.getSize() );
		delete [] dots;
	}

	// draw little boxes and check marks
	float height = objectiveInfos[objectiveInfoCount-3].location[2].y - objectiveInfos[objectiveInfoCount-3].location[0].y;

	objectiveInfos[objectiveInfoCount-3].location[0].y =yPos + OBJECTIVEBOXSKIP;
	objectiveInfos[objectiveInfoCount-3].location[3].y =yPos + OBJECTIVEBOXSKIP;
	objectiveInfos[objectiveInfoCount-3].location[1].y =yPos + OBJECTIVEBOXSKIP + height;
	objectiveInfos[objectiveInfoCount-3].location[2].y =yPos + OBJECTIVEBOXSKIP + height;
	int x = objectiveInfos[objectiveInfoCount-3].location[0].x;
	objectiveInfos[objectiveInfoCount-3].setLocation( x, yPos + OBJECTIVEBOXSKIP );
	objectiveInfos[objectiveInfoCount-3].render();

	if ( pObjective->Status(Team::home->objectives) == OS_FAILED )
	{
		float height = objectiveInfos[objectiveInfoCount-1].location[2].y - objectiveInfos[objectiveInfoCount-1].location[0].y;
		objectiveInfos[objectiveInfoCount-1].location[0].y =yPos + OBJECTIVECHECKSKIP;
		objectiveInfos[objectiveInfoCount-1].location[3].y =yPos + OBJECTIVECHECKSKIP;
		objectiveInfos[objectiveInfoCount-1].location[1].y =yPos + OBJECTIVECHECKSKIP + height;
		objectiveInfos[objectiveInfoCount-1].location[2].y =yPos + OBJECTIVECHECKSKIP + height;
		int x = objectiveInfos[objectiveInfoCount-1].location[0].x;

		objectiveInfos[objectiveInfoCount-1].setLocation( x, yPos + OBJECTIVECHECKSKIP );
		objectiveInfos[objectiveInfoCount-1].render();

	}
	else if ( pObjective->Status(Team::home->objectives) == OS_SUCCESSFUL )
	{
		float height = objectiveInfos[objectiveInfoCount-2].location[2].y - objectiveInfos[objectiveInfoCount-2].location[0].y;
		objectiveInfos[objectiveInfoCount-2].location[0].y =yPos + OBJECTIVECHECKSKIP;
		objectiveInfos[objectiveInfoCount-2].location[3].y =yPos + OBJECTIVECHECKSKIP;
		objectiveInfos[objectiveInfoCount-2].location[1].y =yPos + OBJECTIVECHECKSKIP + height;
		objectiveInfos[objectiveInfoCount-2].location[2].y =yPos + OBJECTIVECHECKSKIP + height;
		int x = objectiveInfos[objectiveInfoCount-2].location[0].x;

		objectiveInfos[objectiveInfoCount-2].setLocation( x, yPos + OBJECTIVECHECKSKIP );
		objectiveInfos[objectiveInfoCount-2].render();
	}		
}
