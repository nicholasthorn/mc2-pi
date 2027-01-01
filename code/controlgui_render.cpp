// ControlGui: ControlGui::render.
// Declared in the class headers; shared names in controlgui_internal.h.
#include "controlgui_internal.h"

void ControlGui::render( bool bPaused )
{
	if (drawGUIOn)
	{
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha );
		gos_SetRenderState( gos_State_Specular,FALSE );
		gos_SetRenderState( gos_State_AlphaTest, TRUE );
				
		gos_SetRenderState( gos_State_Filter, gos_FilterNone );
		gos_SetRenderState( gos_State_ZWrite, 0 );
		gos_SetRenderState( gos_State_ZCompare, 0 );

		for ( int i = 0; i < rectCount; i++ )
		{
			drawRect( rectInfos[i].rect, rectInfos[i].color );
		}

		if ( getButton( TACMAP_TAB )->state & ControlButton::PRESSED )
			tacMap.render();
		else if ( getButton( VEHICLE_TAB )->state & ControlButton::PRESSED )
			renderVehicleTab();
		else
			renderInfoTab();

		for (int i = 0; i < staticCount; i++ )
		{
			staticInfos[i].render();
		}

		forceGroupBar.render();



		renderHelpText();
		
		gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_OneZero );
		
		for (int i = 0; i < LAST_COMMAND; ++i )
			buttons[i].render();

		if ( formationButtons )
		{
			for ( int i = 0; i < formation::kButtonCount; ++i )
				formationButtons[i].render();
		}
		if ( mc2xCommandButtons )
		{
			for ( int i = 0; i < kMC2XCommandCount; ++i )
				mc2xCommandButtons[i].render();
		}

		// want to draw the tab on top last
		for (int i = TACMAP_TAB; i < TACMAP_TAB + 3; i++ )
		{
			if ( (getButton( i )->state) & ControlButton::PRESSED )
			{
				buttons[i].render();
			}
		}

		// MC2X's second support tab; the first looks raised while it is shown
		if ( support2Tab && support2Tab->state != ControlButton::HIDDEN )
		{
			if ( support2Tab->state == ControlButton::PRESSED )
			{
				ControlButton* tab = getButton( VEHICLE_TAB );
				ControlButton::makeUVs( tab->location, ControlButton::ENABLED, *tab->data );
				tab->render();
				ControlButton::makeUVs( tab->location, tab->state, *tab->data );
			}
			support2Tab->render();
		}

		getButton( LAYMINES )->render();
		renderSpeedButton();


		RenderObjectives();
	}

	if ( moviePlaying && bMovie)
	{
		for ( int i = 0; i < videoInfoCount; i++ )
			videoInfos[i].render();
		bMovie->render();
	}

	if (drawGUIOn)
	{
		// draw the mission timer if we have one
		if ( mission->m_timeLimit > 0 )
		{
	
			float fTime = (float)mission->m_timeLimit - scenarioTime;	
			int time = (int)fTime;
	
			if ( time > 30 && time <= 120 && !twoMinWarningPlayed )
			{
				twoMinWarningPlayed = true;
				soundSystem->playBettySample( BETTY_TWO_MIN_LEFT );
			}
			else if ( time <= 30 && !thirtySecondWarningPlayed )
			{
				twoMinWarningPlayed = true;		// a save loaded this late plays one warning
				thirtySecondWarningPlayed = true;
				soundSystem->playBettySample( BETTY_THIRTY_LEFT );
			}
			else if ( time < 0)
			{
				time = 0;
			}
		
			char buffer[32];
			unsigned long minutes = time/60;
			unsigned long seconds = time%60;
			sprintf( buffer, "%03lu : %02lu", minutes, seconds );
	
			unsigned long color = timerRect.color;
			if ( minutes < 5 )
			{
				color = 0xffc61c00;
				if ( minutes < 2 )
				{
					if ( seconds % 2 )
					{
						color = 0;
					}
				}
			}
	
			
			long width = timerFont.width( buffer );
			drawShadowText( color, 0x00000000, timerFont.getTempHandle(), 
				timerRect.rect.left - width, timerRect.rect.top, true,
				buffer, 0, guiFont.getSize() );
	
			for (long i = 0; i < timerInfoCount; i++ )
				timerInfos[i].render();
		}
	
		if ( bPaused )
			pauseWnd->render();
	
	
		if ((!MPlayer && (Team::home->objectives.Count() != 0) && (Team::home->objectives.Status() != OS_UNDETERMINED))
			|| mission->terminationCounterStarted)
		{
			if ( !resultsTime )
				resultsTime = .001f;
			renderStatusInfo = 1;
		}
	
		renderResults();
		renderChatText();
	
		//l XLocation = 80
		//l YLocation = 505
		//l Width = 41
		//l Height = 34
		//l Color = 0xff000000
		//b outline = FALSE
		
		// flash the rp tab if we just got kudos
		if ( LogisticsData::instance->rpJustAdded )
		{
			tabFlashTime += frameLength;
			if ( tabFlashTime > .5 )
			{
				tabFlashTime = 0;
			}
			else if ( tabFlashTime >  .25 )
			{
				float scaleX = Environment.screenWidth <= 1024 ? Environment.screenWidth : 1024;
				float scaleY = Environment.screenHeight <= 768 ? Environment.screenHeight : 768;
				GUI_RECT rect = { (long)(51 * scaleX/640.f + ControlGui::hiResOffsetX), (long)(317 * scaleY/480.f + ControlGui::hiResOffsetY),
								(long)(74 *scaleX/640.f + ControlGui::hiResOffsetX), (long)(337 * scaleY/480.f  + ControlGui::hiResOffsetY)};
				drawRect( rect, 0xff000000 );
			}
		}
	}
}
