// ControlGui: button, static and rect initialisation from the .fit files and resolution swap.
// Declared in the class headers; shared names in controlgui_internal.h.
#include "controlgui_internal.h"
// the pilot video window stays on the screen's right edge, wherever the HUD is
static long videoOffsetX = 0;
static long videoStaticShift = 0;

void ControlButton::initButtons( FitIniFile& buttonFile, long buttonCount, ControlButton* Buttons, ButtonData* Data, const char* str, aFont* font, const int* fileIndex )
{
	char path[256];
	for ( int i = 0; i < buttonCount; ++i )
	{
		sprintf( path, "%s%d", str, fileIndex ? fileIndex[i] : i );
		Data[i].textureHandle = 0;

		long result = buttonFile.seekBlock( path );
		if ( result != NO_ERR )
		{
			char errorStr[256];
			sprintf(  errorStr, "couldn't find button %s", path );
			Assert( 0, 0, errorStr );
			continue;
		}

		buttonFile.readIdLong( "ID", Buttons[i].ID );
		buttonFile.readIdString("FileName", Data[i].fileName, 32 );

		buttonFile.readIdLong( "HelpCaption", Data[i].helpTextHeader );
		buttonFile.readIdLong( "HelpDesc", Data[i].helpTextID );
		buttonFile.readIdLong( "TextID", Data[i].textID );
		buttonFile.readIdLong( "TextNormal", Data[i].textColors[0] );
		buttonFile.readIdLong( "TextPressed", Data[i].textColors[1] );
		buttonFile.readIdLong( "TextDisabled", Data[i].textColors[2] );
		buttonFile.readIdLong( "TextHighlight", Data[i].textColors[3] );
		if ( font )
			Data[i].textFont = *font;

		long x, y, width, height;

		buttonFile.readIdLong( "XLocation", x );
		buttonFile.readIdLong( "YLocation", y );
		
		x += ControlGui::hiResOffsetX;
		y += ControlGui::hiResOffsetY;
		
		buttonFile.readIdLong( "Width", width );
		buttonFile.readIdLong( "Height", height );

		buttonFile.readIdLong( "HelpCaption", Data[i].helpTextHeader );
		buttonFile.readIdLong( "HelpDesc", Data[i].helpTextID );

		buttonFile.readIdBoolean( "texturesRotated", Data[i].textureRotated );


		Buttons[i].data = &Data[i];

        // sebi: initialize state so it is not garbage
		Buttons[i].state = ENABLED;
		
		Buttons[i].location[0].x = Buttons[i].location[1].x = x;
		Buttons[i].location[0].y = Buttons[i].location[3].y = y;
		Buttons[i].location[2].x = Buttons[i].location[3].x = x + width;
		Buttons[i].location[1].y = Buttons[i].location[2].y = y + height;

		for ( int j = 0; j < 4; j++ )
		{
			Buttons[i].location[j].argb = 0xffffffff;
			Buttons[i].location[j].frgb = 0;
			Buttons[i].location[j].rhw = .5;
			Buttons[i].location[j].u = 0.f;
			Buttons[i].location[j].v = 0.f;
			Buttons[i].location[j].z = 0.f;
		}
			
		
		if ( 0 == Buttons[i].data->textureHandle )
		{
			char file[256];
			strcpy( file, artPath );
			strcat( file, Buttons[i].data->fileName );
			strcat( file, ".tga" );
			S_strlwr( file );
			int ID = mcTextureManager->loadTexture( file, gos_Texture_Alpha, 0, 0, 0x2 );
			int gosID = mcTextureManager->get_gosTextureHandle( ID );
			TEXTUREPTR textureData;
			gos_LockTexture( gosID, 0, true, 	&textureData );
			gos_UnLockTexture( gosID );

			Buttons[i].data->textureHandle = ID;
			Buttons[i].data->fileWidth = textureData.Width;
			Buttons[i].data->fileHeight = Buttons[i].data->fileWidth;
		}

		if ( NO_ERR != buttonFile.readIdLong( "UNormal", Buttons[i].data->stateCoords[0][0] ) )
			Buttons[i].data->stateCoords[0][0] = -1.f;

		if ( NO_ERR != buttonFile.readIdLong( "VNormal", Buttons[i].data->stateCoords[0][1] ) )
			Buttons[i].data->stateCoords[0][1] = -1.f;


		if ( NO_ERR != buttonFile.readIdLong( "UPressed", Buttons[i].data->stateCoords[1][0] ) )
			Buttons[i].data->stateCoords[1][0] = -1.f;

		if ( NO_ERR != buttonFile.readIdLong( "VPressed", Buttons[i].data->stateCoords[1][1] ) )
			Buttons[i].data->stateCoords[1][1] = -1.f;

		if ( NO_ERR != buttonFile.readIdLong( "UDisabled", Buttons[i].data->stateCoords[2][0] ) )
			Buttons[i].data->stateCoords[2][0] = -1.f;

		if ( NO_ERR != buttonFile.readIdLong( "VDisabled", Buttons[i].data->stateCoords[2][1] ) )
			Buttons[i].data->stateCoords[2][1] = -1.f;

		if ( NO_ERR != buttonFile.readIdLong( "UAmbiguous", Buttons[i].data->stateCoords[3][0] ) )
		{
			if ( NO_ERR != buttonFile.readIdLong( "UHighlight", Buttons[i].data->stateCoords[3][0] ) )
				Buttons[i].data->stateCoords[3][0] = -1.f;
		}

		if ( NO_ERR != buttonFile.readIdLong( "VAmbiguous", Buttons[i].data->stateCoords[3][1] ) )
		{
			if ( NO_ERR != buttonFile.readIdLong( "VHighlight", Buttons[i].data->stateCoords[3][1] ) )
				Buttons[i].data->stateCoords[3][1] = -1.f;
		}

		buttonFile.readIdLong( "UWidth", Buttons[i].data->textureWidth );
		buttonFile.readIdLong( "VHeight", Buttons[i].data->textureHeight );

		Buttons[i].disable( 0 );
		Buttons[i].press( 0 );
	}

}


void ControlGui::initStatics( FitIniFile& file )
{

	if ( infoWnd )
		infoWnd->setUnit( 0 );

	if ( staticInfos )
		delete [] staticInfos;
	staticInfos = NULL;

	if ( objectiveInfos )
		delete [] objectiveInfos;

	objectiveInfos = 0;

	if ( videoInfos )
		delete [] videoInfos;

	videoInfos = 0;

	if ( timerInfos )
		delete [] timerInfos;

	timerInfos = 0;

	if ( missionStatusInfos )
		delete [] missionStatusInfos;

	missionStatusInfos = 0;

	staticCount = 0;

	file.seekBlock( "Statics" );
	file.readIdLong( "staticCount", staticCount );	
	if ( !staticCount )
		return;

	staticInfos = new StaticInfo[staticCount];

	for ( int i = 0; i < staticCount; i++ )
	{
		char buffer[32];
		sprintf( buffer, "Static%d", i );

		staticInfos[i].init( file, buffer ,hiResOffsetX, hiResOffsetY);
	}

	if ( staticCount > 20 )
		staticInfos[20].showGUIWindow( 0 );

	if ( NO_ERR != file.seekBlock( "HelpText" ) )
	{
		Assert( 0, 0, "couldn't find the help text block in the layout file" );
	}

	file.readIdLong( "HelpTextLeft", 	HELPAREA_LEFT );
	file.readIdLong( "HelpTextBottom", 	HELPAREA_BOTTOM );
	
	HELPAREA_LEFT		+= hiResOffsetX;
	HELPAREA_BOTTOM		+= hiResOffsetY;

	if ( NO_ERR != file.seekBlock( "ResourcePoints" ) )
	{
		Assert( 0, 0, "couldn't find the help text block in the layout file" );
	}

	file.readIdLong( "RPTextLeft", 	RPLEFT );
	file.readIdLong( "RPTextTop", 	RPTOP );

	RPLEFT	+= hiResOffsetX; 
	RPTOP 	+= hiResOffsetY; 								 

	//TUTORIAL!!
	rpCallout.rect.left = RPLEFT;
	rpCallout.rect.right = RPLEFT;
	rpCallout.rect.top = RPTOP;
	rpCallout.rect.bottom = RPTOP;

	if ( NO_ERR != file.seekBlock( "Objectives" ) )
	{
		Assert( 0, 0, "couldn't find the objective block in the button layout file" );
	}

	file.readIdLong( "ObjStaticCount", objectiveInfoCount );
	file.readIdLong( "ObjectiveLeft", 	OBJECTIVESLEFT );
	
	file.readIdLong( "ObjectiveSkip", 	OBJECTIVESSKIP );
	file.readIdLong( "SecondObjSkip", 	OBJEECTIVESHEADERSKIP );
	file.readIdLong( "totalRight", 		OBJECTIVESTOTALRIGHT );
	
	file.seekBlock( "PrimaryObjHeader" );
	file.readIdLong( "HeaderLeft", 	OBJECTIVEHEADERLEFT );
	file.readIdLong( "HeaderTop", 	OBJECTIVESTOP );

	objectiveInfos = new StaticInfo[objectiveInfoCount + 3];

	char blockName[64];
    int i = 0;
	for (; i < objectiveInfoCount; i++ )
	{
		sprintf( blockName, "ObjStatic%d", i );
		objectiveInfos[i].init( file, blockName );
	}

	objectiveInfos[i++].init( file, "PrimaryObjBox" );
	file.readIdLong( "objBoxSkip", OBJECTIVEBOXSKIP );
	objectiveInfos[i++].init( file, "PrimaryObjCheck" );
	file.readIdLong( "objBoxSkip", OBJECTIVECHECKSKIP );
	objectiveInfos[i++].init( file, "PrimaryObjX" );

	objectiveInfoCount = i;

	if ( NO_ERR != file.seekBlock( "VideoWindow" ) )
	{
		Assert( 0, 0, "couldn't find th videoWindow block in the button layout file" );
	}
	file.readIdLong( "VideoStaticCount", videoInfoCount );
	file.readIdLong( "left", 	videoRect.left );
	file.readIdLong( "right", 	videoRect.right );
	file.readIdLong( "top", 	videoRect.top );
	file.readIdLong( "bottom", 	videoRect.bottom );
	videoRect.left += videoOffsetX;
	videoRect.right += videoOffsetX;

	file.seekBlock( "VideoTextBox" );
	file.readIdLong( "left", 	videoTextRect.left );
	file.readIdLong( "right", 	videoTextRect.right );
	file.readIdLong( "top", 	videoTextRect.top );
	file.readIdLong( "bottom", 	videoTextRect.bottom );
	// absolute in the file, like the frame around the video
	videoTextRect.left += videoStaticShift;
	videoTextRect.right += videoStaticShift;


	if ( videoInfoCount )
	{
		videoInfos = new StaticInfo[videoInfoCount];
		for ( i = 0; i < videoInfoCount; i++ )
		{
			sprintf( blockName, "VideoStatic%d", i );
			videoInfos[i].init( file, blockName, videoStaticShift );
		}
	}

	file.seekBlock( "MissionTimer" );
	file.readIdLong( "left", 	timerRect.rect.left );
	file.readIdLong( "top", 	timerRect.rect.top );
	file.readIdLong( "color", timerRect.color );
	file.readIdLong( "TimerStaticCount", timerInfoCount );
	timerRect.rect.left += hiResOffsetX;
	timerRect.rect.right += hiResOffsetX;
	timerRect.rect.top += hiResOffsetY;
	timerRect.rect.bottom += hiResOffsetY;

	if ( timerInfoCount )
	{
		timerInfos = new StaticInfo[timerInfoCount];
		for ( i = 0; i < timerInfoCount; i++ )
		{
			sprintf( blockName, "TimerStatic%d", i ); 
			timerInfos[i].init( file, blockName, hiResOffsetX, hiResOffsetY );
		}
	}

	file.seekBlock( "MissionResults" );
	file.readIdLong( "ResultsStaticCount", missionStatusInfoCount );
	if ( missionStatusInfoCount )
	{
		missionStatusInfos = new StaticInfo[missionStatusInfoCount ];
		for ( i = 0; i < missionStatusInfoCount; i++ )
		{
			sprintf( blockName, "ResultsStatic%d", i );
			missionStatusInfos[i].init( file, blockName, videoStaticShift / 2 );

		}
	}

	file.seekBlock( "ResultsTextBox" );
	file.readIdLong( "left", missionStatusRect.rect.left );	
	file.readIdLong( "right", missionStatusRect.rect.right );	
	file.readIdLong( "top", missionStatusRect.rect.top );	
	file.readIdLong( "bottom", missionStatusRect.rect.bottom );	
	file.readIdLong( "ResultsTextColor", missionStatusRect.color );	
	// centred on the layout's width, which may be narrower than the screen
	missionStatusRect.rect.left += videoStaticShift / 2;
	missionStatusRect.rect.right += videoStaticShift / 2;

	file.seekBlock( "ChatPlayerNameRect" );
	long left, top, width, height;
	file.readIdLong( "xlocation", left );
	file.readIdLong( "yLocation", top );
	file.readIdLong( "Width", width );
	file.readIdLong( "Height", height );

	((aObject*)&playerNameEdit)->init( left+2, top, width, height );
	playerNameEdit.setFont( IDS_CHAT_PLAYERNAME_FONT );
	timerFont.init( IDS_OUTLINE_CHAT_FONT );
	int fontHeight = playerNameEdit.getFontObject()->height();
	playerNameEdit.resize( playerNameEdit.width(), fontHeight );
	playerNameEdit.setTextColor( 0xffffffff );

	file.seekBlock( "ChatTextRect" );
	file.readIdLong( "xlocation", left );
	file.readIdLong( "yLocation", top );
	file.readIdLong( "Width", width );
	file.readIdLong( "Height", height );

	((aObject*)&chatEdit)->init( left, top, width, height ); 
	chatEdit.font.init( IDS_OUTLINE_CHAT_FONT );
	chatEdit.setColor( 0xffffffff );
	chatEdit.resize( chatEdit.width(), fontHeight );

	((aObject*)&personalEdit)->init( left, top, width, height );
	personalEdit.setFont( IDS_OUTLINE_CHAT_FONT );
	personalEdit.setTextColor( 0xffffffff );
	personalEdit.resize( personalEdit.width(), fontHeight );

	personalEdit.setColor( 0 );// make tranparent





}

void ControlGui::initRects( FitIniFile& file )
{
	if ( rectInfos )
		delete[] rectInfos;

	rectInfos = 0;
	rectCount = 0;
	
	if ( NO_ERR != file.seekBlock( "Rects" ) )
		return;

	file.readIdLong( "rectCount", rectCount );

	if ( rectCount )
	{
		rectInfos = new RectInfo[rectCount];
		char buffer[32];
		for ( int i = 0; i < rectCount; i++ )
		{
			sprintf( buffer, "Rect%d", i );
			if ( NO_ERR != file.seekBlock( buffer ) )
			{
				Assert( 0, i, "couldn't find the rect block" );
				return;
			}

			file.readIdLong( "left", 	rectInfos[i].rect.left );
			file.readIdLong( "top", 	rectInfos[i].rect.top );
			file.readIdLong( "right", 	rectInfos[i].rect.right );
			file.readIdLong( "bottom", 	rectInfos[i].rect.bottom );
			file.readIdLong( "color", rectInfos[i].color );
			
			rectInfos[i].rect.left		+= hiResOffsetX;
			rectInfos[i].rect.top		+= hiResOffsetY; 
			rectInfos[i].rect.right     += hiResOffsetX; 
			rectInfos[i].rect.bottom    += hiResOffsetY; 
			
		}

		tacMap.setPos( rectInfos[0].rect );
	}
}

void ControlGui::swapResolutions( int resolutionX, int resolutionY )
{
	FitIniFile buttonFile;
	char path[256];

	// a mod need not have every layout: Omnitech has no 1920. wolfman-MC2X
	// names them mc2x_buttonlayout<w> (1024 and up): its 54 command and 22
	// support buttons are read as stock's 20 and 8 (mc2xHud below)
	int layoutWidth = hudLayoutWidth( resolutionX );
	bool mc2xHud = false;
	for ( ;; )
	{
		snprintf( path, sizeof( path ), "%sbuttonlayout%d.fit", artPath, layoutWidth );
		if ( NO_ERR == buttonFile.open( path ) )
		{
			mc2xHud = buttonFile.openedMC2XName();
			break;
		}
		const int smaller = hudLayoutWidth( layoutWidth - 1 );
		if ( smaller == layoutWidth )
		{
			char error[256];
			sprintf( error, "couldn't find the file %s", path );
			Assert( 0, 0, error );
			break;
		}
		layoutWidth = smaller;
	}

	//------------------------------------
	//Get the Resolution Centering Values
	long result = buttonFile.seekBlock("HiresOffsets");
	if (result == NO_ERR)
	{
		result = buttonFile.readIdLong("xOffset",hiResOffsetX);
		if (result != NO_ERR)
			hiResOffsetX = 0;
			
		result = buttonFile.readIdLong("yOffset",hiResOffsetY);
		if (result != NO_ERR)
			hiResOffsetY = 0;
	}
	else
	{
		hiResOffsetX = hiResOffsetY = 0;
	}

	// the file's own offset is what its video window coordinates assume
	videoStaticShift = hudRightEdgeShift( resolutionX, layoutWidth );
	videoOffsetX = hiResOffsetX + videoStaticShift;

	hiResOffsetY = resolutionY - hudBaseHeight( layoutWidth );
	hiResOffsetX = hudOffsetX( resolutionX, layoutWidth, hiResOffsetX );
		
	infoWnd->init( buttonFile );


	if ( NO_ERR != buttonFile.seekBlock( "Fonts" ) )
		Assert( 0, 0, "couldn't find the font block" );


	long fontID;
	buttonFile.readIdLong( "HelpFont", fontID );
	helpFont.init( fontID );

	buttonFile.readIdLong( "ObjectiveFont", fontID );
	guiFont.init( fontID );
	
	buttonFile.readIdLong( "vehicleFont", fontID );
	vehicleFont.init( fontID );

	buttonFile.readIdLong( "MissionResultsFont", fontID );
	missionResultsFont.init( fontID );

	result = buttonFile.seekBlock( "ControlButtons" );
	if ( result != NO_ERR )
	{
		Assert( 0, 0, "Control button block not found" );
	}

	long buttonCount;
	buttonFile.readIdLong( "ButtonCount", buttonCount );
	// MC2X's first 20 are stock's, same numbers; the rest are its own
	if ( mc2xHud && buttonCount > LAST_COMMAND )
		buttonCount = LAST_COMMAND;
	Assert( buttonCount == 20, buttonCount, "wrong number of control buttons" );

	// clean up old texture memeory
	if ( buttonData )
	{
		for ( int i = 0; i < buttonCount; i++ )
		{
			unsigned long gosID = mcTextureManager->get_gosTextureHandle( buttonData[i].textureHandle );
			mcTextureManager->removeTexture( gosID );
		}
	}

	if ( vehicleData )
	{
		for ( int i = 0; i < LAST_VEHICLE; i++ )
		{
			unsigned long gosID = mcTextureManager->get_gosTextureHandle( vehicleData[i].textureHandle );
			mcTextureManager->removeTexture( gosID );
		}
	}

	if ( !buttons )
		buttons = new ControlButton[buttonCount];
	if ( !buttonData )
		buttonData = new ButtonData[buttonCount];
	
	memset( buttonData, 0, buttonCount * sizeof( ButtonData ) );

	ControlButton::initButtons( buttonFile, buttonCount, buttons, buttonData, "Button" );

	//getButton( REPAIR )->setColor( 0 );
	getButton( SALVAGE )->setColor( 0 );
	
	 result = buttonFile.seekBlock( "VehicleButtons" );
	 if ( result != NO_ERR )
	 {
		 Assert( 0, 0, "No Vehicle Buttons" );
	 }

	 buttonFile.readIdLong( "ButtonCount", buttonCount );
	 // MC2X has 22 in its own order: read stock's 8 from where they are
	 int mc2xVehicles[LAST_VEHICLE];
	 if ( mc2xHud )
	 {
		 buttonCount = LAST_VEHICLE;
		 for ( int i = 0; i < LAST_VEHICLE; i++ )
			 mc2xVehicles[i] = mc2xVehicleButton( i );
	 }
	 Assert( buttonCount == 8, buttonCount, "wrong number of vehicle buttons" );

	 if ( !vehicleButtons )
		vehicleButtons = new ControlButton[buttonCount];
	 if ( !vehicleData )
		vehicleData = new ButtonData[buttonCount];
	 memset( vehicleData, 0, buttonCount * sizeof( ButtonData ) );

	ControlButton::initButtons( buttonFile, buttonCount, vehicleButtons, vehicleData, "Vehicle", 0, mc2xHud ? mc2xVehicles : 0 );
	if ( mc2xHud )
	{
		// MC2X numbers its 22 from 100 in its own order: give them stock's ids
		for ( int i = 0; i < LAST_VEHICLE; i++ )
			vehicleButtons[i].ID = LARGE_AIRSTRIKE + i;
	}
	
	initFormationButtons( buttonFile, mc2xHud );
	initSpeedButton();
	initMC2XSupport( buttonFile, mc2xHud );
	initMC2XCommands( buttonFile, mc2xHud );

	getButton( TACMAP_TAB )->press( true );

	initStatics( buttonFile );
	initRects( buttonFile );

	// a mod's layout can have fewer statics: no cover icon then
	StaticInfo* pCoverIcon = staticCount > 20 ? &staticInfos[20] : nullptr;
	forceGroupBar.init( buttonFile, pCoverIcon );

	if ( pCoverIcon )
		pCoverIcon->showGUIWindow( 0 );

	
	pauseWnd->init( buttonFile );
}
