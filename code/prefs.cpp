//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"platform_io.h" // for _chmod()

#include"prefs.h"
#include"game_rules_start.h"
#include"groundcover.h"
#include"gos_mods.h"
#include"utils/mc2log.h"
#include<string>
#include<string_view>
#include<utility>
#include<vector>
#include"utils/vr_eye.h"
#include"gamesound.h"
#include"missiongui.h"

#include"soundsys.h"
#include"../resource.h"

extern SoundSystem *sndSystem;

extern long DigitalMasterVolume;
extern long MusicVolume;
extern long sfxVolume;
extern long RadioVolume;
extern long BettyVolume;
extern bool useShadows;
extern bool useLocalShadows;
extern bool useWaterInterestTexture;

extern bool useUnlimitedAmmo;
extern long GameDifficulty;
extern long renderer;
extern long resolutionX;
extern long resolutionY;
extern long displayNumber;
extern long gammaLevel;
extern bool useLeftRightMouseProfile;
extern bool useNonWeaponEffects;
extern bool useHighObjectDetail;

extern long GameVisibleVertices;

extern volatile bool mc2UseAsyncMouse;		//Should mouse draw and update in separate thread?


extern DWORD gEnableDetailTexture;

CPrefs::CPrefs() {
	this->DigitalMasterVolume = 255;
	this->MusicVolume = 64;
	this->sfxVolume = 64;
	this->RadioVolume = 64;
	this->BettyVolume = 64;

	this->useShadows = true;
	this->useWaterInterestTexture = true;
	this->useHighObjectDetail = true;

	this->GameDifficulty = 0;
	this->useUnlimitedAmmo = true;

	this->renderer = 0;
    this->resolutionX = 800;
    this->resolutionY = 600;
    bitDepth = 32;

	this->gammaLevel = 0;
	this->useLeftRightMouseProfile = true; // if false, use old style commands
	for ( int i = 0; i < 10; i++ )
		playerName[i][0] = 0;

	for (int i = 0; i < 10; i++ )
		ipAddresses[i][0] = 0;


	baseColor = 0xffff7e00;
	highlightColor = 0xffff7e00;
	faction = 0;
	insigniaFile[0] = 0;
	activeMod[0] = 0;
	startOnBoot[0] = 0;
	for (int i = 0; i < 10; i++ )
		unitName[i][0] = 0;

	// same defaults load() falls back to
	pilotVideos = true;
	this->useLocalShadows = true;
	this->useNonWeaponEffects = false;
	asyncMouse = false;
	setMoreOptions( mc2::more_options::Settings() );
	saveTranscripts = false;
	tutorials = true;

#if 0
	FilterState = gos_FilterNone;
	TERRAIN_TXM_SIZE = 64;
	ObjectTextureSize = 128;
	useRealLOS = true;
	doubleClickThreshold = 0.2f;
	dragThreshold = 10;
	BaseVertexColor = 0x00000000;		//This color is applied to all vertices in game as Brightness correction.
#endif
}

// VR: the window is only the interface's panel, so its size is the panel's
// sharpness (vr_eye::fitInterfaceResolution says why). False until the VR session
// exists, which starts with the renderer: applyPrefs checks again once it has made
// that, after the first load. Later loads (the options screen) are caught here,
// before they can be applied or saved back. Only a real session: desktop runs on
// the VR paths (MC2_VR_PATHS) compare at their own size.
static bool fitResolutionToVR (CPrefs& loaded)
{
	if (!gos_VRHeadset())
		return false;
	const int savedX = loaded.resolutionX;
	const int savedY = loaded.resolutionY;
	if (!vr_eye::fitInterfaceResolution(loaded.resolutionX, loaded.resolutionY))
		return false;
	printf("[VR] saved resolution %dx%d: the interface runs at %dx%d\n", savedX, savedY, loaded.resolutionX, loaded.resolutionY);
	return true;
}

// A phone or tablet: a 4:3 resolution would be stretched across its wide
// screen, so missions run at the screen's shape (gos_PhoneResolution: 768
// high, the least the wide HUD layouts need). False until the window exists;
// applyPrefs checks again once it has made it. Later loads (the options
// screen) are caught here, as for VR.
static bool fitResolutionToScreen (CPrefs& loaded)
{
	int width = 0, height = 0;
	if (!gos_PhoneResolution(&width, &height))
		return false;
	if (loaded.resolutionX == width && loaded.resolutionY == height)
		return false;
	printf("[SCREEN] saved resolution %dx%d: missions run at %dx%d, the screen's shape\n",
		(int)loaded.resolutionX, (int)loaded.resolutionY, width, height);
	loaded.resolutionX = width;
	loaded.resolutionY = height;
	return true;
}

// Each mod's data/config/game_rules.cfg, lowest priority first.
static std::vector<mc2::rules::ModRulesFile> modRulesFiles()
{
	std::vector<mc2::rules::ModRulesFile> files;
	for ( auto& [mod, text] : gos_ModLayerTexts( "data/config/game_rules.cfg" ) )
		files.push_back( { std::move( mod ), std::move( text ) } );
	return files;
}

// options.cfg's whole text, for its GameRules keys; "" when it cannot be read
static std::string readRulesCfgText( std::string_view path )
{
	std::string text;
	File file;
	if ( file.open( std::string( path ).c_str() ) != NO_ERR )
		return text;
	text.resize( file.fileSize() );
	if ( !text.empty() && file.read( reinterpret_cast<MemoryPtr>( text.data() ), static_cast<long>( text.size() ) ) != static_cast<long>( text.size() ) )
		text.clear();
	return text;
}

// The graphics options (render_options.h), every row of the table under its
// own key; a key the file lacks keeps the build's default.
static void readGraphics( FitIniFile& file, mc2::render_options::Options& graphics )
{
	graphics = mc2::render_options::defaultsForThisBuild();
	for ( const mc2::render_options::Def& d : mc2::render_options::table() )
	{
		const std::string key( d.key );
		const mc2::render_options::Kind kind = d.kind();
		bool b = false;
		long l = 0;
		float f = 0.0f;
		if ( kind == mc2::render_options::Kind::Bool )
		{
			if ( file.readIdBoolean( key.c_str(), b ) == NO_ERR )
				mc2::render_options::set( graphics, d, b ? 1.0 : 0.0 );
		}
		else if ( kind == mc2::render_options::Kind::Choice )
		{
			if ( file.readIdLong( key.c_str(), l ) == NO_ERR )
				mc2::render_options::set( graphics, d, static_cast<double>( l ) );
		}
		else if ( file.readIdFloat( key.c_str(), f ) == NO_ERR )
			mc2::render_options::set( graphics, d, f );
	}
}

static void writeGraphics( FitIniFile& file, const mc2::render_options::Options& graphics )
{
	for ( const mc2::render_options::Def& d : mc2::render_options::table() )
	{
		const std::string key( d.key );
		const double value = mc2::render_options::get( graphics, d );
		const mc2::render_options::Kind kind = d.kind();
		if ( kind == mc2::render_options::Kind::Bool )
			file.writeIdBoolean( key.c_str(), value != 0.0 );
		else if ( kind == mc2::render_options::Kind::Choice )
			file.writeIdLong( key.c_str(), static_cast<long>( value ) );
		else
			file.writeIdFloat( key.c_str(), static_cast<float>( value ) );
	}
}

int CPrefs::load( const char* pFileName ) {
	long result = 0;

	FullPathFileName prefsPathname;
	prefsPathname.init("./",pFileName,".cfg");
	FitIniFilePtr prefsFile = new FitIniFile;

#ifdef _DEBUG
	long prefsOpenResult = 
#endif
	prefsFile->open(prefsPathname);

	gosASSERT (prefsOpenResult == NO_ERR);
	{
#ifdef _DEBUG
		long prefsBlockResult = 
#endif
			prefsFile->seekBlock("MechCommander2");
		gosASSERT(prefsBlockResult == NO_ERR);
		{
			// store volume settings in global variable since soundsystem 
			// does not exist yet.  These will be set in SoundSystem::init()
			result = prefsFile->readIdLong("DigitalMasterVolume",DigitalMasterVolume);
			if (result != NO_ERR)
				DigitalMasterVolume = 255;

			result = prefsFile->readIdLong("MusicVolume",MusicVolume);
			if (result != NO_ERR)
				MusicVolume = 64;

			result = prefsFile->readIdLong("RadioVolume",RadioVolume);
			if (result != NO_ERR)
				RadioVolume = 64;

			result = prefsFile->readIdLong("SFXVolume",sfxVolume);
			if (result != NO_ERR)
				sfxVolume = 64;

			result = prefsFile->readIdLong("BettyVolume",BettyVolume);
			if (result != NO_ERR)
				BettyVolume = 64;

			result = prefsFile->readIdBoolean( "Shadows", useShadows);
			if (result != NO_ERR)
				useShadows = true;

			result = prefsFile->readIdBoolean( "DetailTexture", useWaterInterestTexture);
			if (result != NO_ERR)
				useWaterInterestTexture = true;

			result = prefsFile->readIdBoolean( "HighObjectDetail", useHighObjectDetail );
			if ( result != NO_ERR )
				useHighObjectDetail = true;

			result = prefsFile->readIdLong("Difficulty",GameDifficulty);
			if (result != NO_ERR)
				GameDifficulty = 1;

			result = prefsFile->readIdBoolean("UnlimitedAmmo",useUnlimitedAmmo);
			if (result != NO_ERR)
				useUnlimitedAmmo = true;

			result = prefsFile->readIdLong("Rasterizer",renderer);
			if (result != NO_ERR)
				renderer = 0;

			if ((renderer < 0) || (renderer > 3))
				renderer = 0;

			//Force use of video card which is above min spec.
			// Used ONLY if they are using a below minSpec Primary with an above minSpec secondary.
			if ((renderer >= 0) && (renderer < 3) && 
				(gos_GetMachineInformation(gos_Info_GetDeviceLocalMemory, renderer) +
				gos_GetMachineInformation(gos_Info_GetDeviceAGPMemory, renderer)) < 6291456)
			{
				long testRender = 0;
				while (testRender < 3)
				{
					if ((gos_GetMachineInformation(gos_Info_GetDeviceLocalMemory, testRender) +
						gos_GetMachineInformation(gos_Info_GetDeviceAGPMemory, testRender)) >= 6291456)
						break;

					testRender++;
				}

				if (testRender == 3)
				{
					//No video card in the machine above MinSpec.  Just set it to the first one.
					renderer = 0;
				}
			}
				
			result = prefsFile->readIdInt("ResolutionX",resolutionX);
			if (result != NO_ERR)
				resolutionX = 800;

			result = prefsFile->readIdInt("ResolutionY",resolutionY);
			if (result != NO_ERR)
				resolutionY = 600;

			result = prefsFile->readIdBoolean("FullScreen",fullScreen);
			if (result != NO_ERR)
				fullScreen = false;

			result = prefsFile->readIdInt("DisplayNumber", displayNumber);
			if (result != NO_ERR)
				displayNumber = 0;

			result = prefsFile->readIdLong("Brightness",gammaLevel);
			if (result != NO_ERR)
				gammaLevel = 0;

			result = prefsFile->readIdBoolean( "useLeftRightMouseProfile", useLeftRightMouseProfile );
			if ( result != NO_ERR )
				useLeftRightMouseProfile = true;

			char blockName[64];
			for ( int i = 0; i < 10; i++ )
			{	
				sprintf( blockName, "PlayerName%d", i );
				result = prefsFile->readIdString( blockName, &playerName[i][0], 255 );

				if ( result != NO_ERR && i == 0 )
				{
					result = prefsFile->readIdString( "PlayerName", &playerName[0][0], 255 );
					result = prefsFile->readIdString( "UnitName", &unitName[0][0], 255 );
					break;
				}

				sprintf( blockName, "IPAddress%d", i );
				result = prefsFile->readIdString( blockName, &ipAddresses[i][0], sizeof(ipAddresses[i]) );


				sprintf( blockName, "UnitName%d", i );
				result = prefsFile->readIdString( blockName, &unitName[i][0], 255 );

			}

		
			result = prefsFile->readIdLong( "BaseColor", baseColor );
			if ( result != NO_ERR )	
				baseColor = 0xffff7e00;
			result = prefsFile->readIdLong( "Highlightcolor", highlightColor );
			if ( result != NO_ERR )	
				highlightColor = 0xffff7e00;
			
			result = prefsFile->readIdLong( "faction", faction );
			result = prefsFile->readIdString( "InsigniaFile", insigniaFile, 255 );
			if ( prefsFile->readIdString( "ActiveMod", activeMod, sizeof(activeMod) - 1 ) != NO_ERR )
				activeMod[0] = 0;
			if ( prefsFile->readIdString( "StartOnBoot", startOnBoot, sizeof(startOnBoot) - 1 ) != NO_ERR )
				startOnBoot[0] = 0;

			result = prefsFile->readIdBoolean( "PilotVideos",	pilotVideos );
			if ( result != NO_ERR )
			{
				pilotVideos = true;
			}
			result = prefsFile->readIdBoolean( "UseLocalShadows",	useLocalShadows );
			if ( result != NO_ERR )
			{
				useLocalShadows = true;
			}
			result = prefsFile->readIdBoolean( "UseNonWeaponEffects",	useNonWeaponEffects );
			if ( result != NO_ERR )
			{
				useNonWeaponEffects = 0;
			}
			result = prefsFile->readIdBoolean( "AsyncMouse",	asyncMouse );
			if ( result != NO_ERR )
				asyncMouse = 0;
			//not saved yet: as the headset was started (MC2_XR_TABLE=1)
			result = prefsFile->readIdBoolean( "VRTabletop",	vrTabletop );
			if ( result != NO_ERR )
				vrTabletop = gos_VRTabletopByDefault();

			result = prefsFile->readIdLong( "FogPos",	fogPos );
			if ( result != NO_ERR )
			{
				fogPos = 50;
			}
			const mc2::more_options::Settings standard;
			const auto readSpeed = [&prefsFile]( const char* key, float& speed, float missing )
			{
				speed = prefsFile->readIdFloat( key, speed ) == NO_ERR ? mc2::more_options::speedFromFile( speed ) : missing;
			};
			readSpeed( "ScrollSpeedMult", scrollSpeedMult, standard.scrollSpeed );
			readSpeed( "ZoomSpeedMult", zoomSpeedMult, standard.zoomSpeed );
			if ( prefsFile->readIdLong( "VSync", vsync ) != NO_ERR )
				vsync = standard.vsync;
			readGraphics( *prefsFile, graphics );
			if ( prefsFile->readIdLong( "GroundCover", groundCover ) != NO_ERR ||
				 groundCover < ground_cover::Off || groundCover > ground_cover::High )
				groundCover = ground_cover::defaultLevel();
			result = prefsFile->readIdChar( "BitDepth",	bitDepth );
			if ( result != NO_ERR )
				bitDepth = 32;

			if (bitDepth && (renderer == 3))
				bitDepth = 16;

			result = prefsFile->readIdBoolean( "SaveTranscripts", saveTranscripts );
			result = prefsFile->readIdBoolean( "Tutorials", tutorials );
			if ( result != NO_ERR )
				tutorials = true;

		}

	}
#ifndef VIEWER
	MissionInterfaceManager::loadHotKeys( *prefsFile);
#endif
	prefsFile->close();
	
	delete prefsFile;
	prefsFile = NULL;

	if (!fitResolutionToVR(*this))
		fitResolutionToScreen(*this);

	// the mod layers are fixed for the run: what the mods set, and their bad
	// lines, are reported once, however often the options screen reloads
	static bool rulesReported = false;
	std::vector<std::string> report;
	const std::vector<mc2::rules::ModRulesFile> mods = modRulesFiles();
	modRuleDefaults = mc2::rules::startRules( mods, "", rulesReported ? nullptr : &report );
	rulesReported = true;
	for ( const std::string& line : report )
		MC2_LOG( Io, Info, "[MOD] rules: {}", line );
	rulesCfgText = readRulesCfgText( static_cast<const char*>( prefsPathname ) );
	gameRules = mc2::rules::startRules( mods, rulesCfgText );

	return 0;
}

int CPrefs::save() {
	// a walk through the screens for a test leaves the player's options alone
	if ( gos_GetUiSmokeWalk() )
		return NO_ERR;

	char backupPath[256];
	char originalPath[256];
	
	strcpy( originalPath, "options.cfg" );
	strcpy( backupPath, originalPath );
	strcat( backupPath,".old" );
	_chmod(originalPath, _S_IWRITE);
	_chmod(backupPath, _S_IWRITE);
	remove(backupPath);
	rename(originalPath, backupPath);
	//MoveFileEx(originalPath, backupPath, MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);

	FitIniFilePtr prefsFile = new FitIniFile;
	int result = prefsFile->create( (char*)originalPath );
	if (result != NO_ERR)
	{
		gosASSERT( false );
		return -1;
	}

	{
#ifdef _DEBUG
		long prefsBlockResult = 
#endif
		prefsFile->writeBlock("MechCommander2");
		gosASSERT(prefsBlockResult == strlen("\r\n[") + strlen("MechCommander2") + strlen("]\r\n"));
		{
			result = prefsFile->writeIdLong("DigitalMasterVolume",DigitalMasterVolume);
			result = prefsFile->writeIdLong("MusicVolume",MusicVolume);
			result = prefsFile->writeIdLong("RadioVolume",RadioVolume);
			result = prefsFile->writeIdLong("SFXVolume",sfxVolume);
			result = prefsFile->writeIdLong("BettyVolume",BettyVolume);

			result = prefsFile->writeIdBoolean( "Shadows", useShadows );
			result = prefsFile->writeIdBoolean( "DetailTexture", useWaterInterestTexture );
			result = prefsFile->writeIdBoolean( "HighObjectDetail", useHighObjectDetail );

			result = prefsFile->writeIdLong("Difficulty",GameDifficulty);
			result = prefsFile->writeIdBoolean("UnlimitedAmmo",useUnlimitedAmmo);

			result = prefsFile->writeIdLong("Rasterizer",renderer);
			result = prefsFile->writeIdLong("ResolutionX",resolutionX);
			result = prefsFile->writeIdLong("ResolutionY",resolutionY);
			result = prefsFile->writeIdBoolean("FullScreen",fullScreen);
			result = prefsFile->writeIdLong("DisplayNumber",displayNumber);
			result = prefsFile->writeIdLong("Brightness",gammaLevel);
			result = prefsFile->writeIdBoolean( "useLeftRightMouseProfile", useLeftRightMouseProfile );
			char blockName[64];
			for ( int i = 0; i < 10; i++ )
			{	
				
				sprintf( blockName, "PlayerName%d", i );
				result = prefsFile->writeIdString( blockName, &playerName[i][0] );

				sprintf( blockName, "UnitName%d", i );
				result = prefsFile->writeIdString( blockName, &unitName[i][0] );

				sprintf( blockName, "IPAddress%d", i );
				result = prefsFile->writeIdString( blockName, &ipAddresses[i][0] );

			}

			result = prefsFile->writeIdLong( "BaseColor", baseColor );
			result = prefsFile->writeIdLong( "Highlightcolor", highlightColor );
			result = prefsFile->writeIdLong( "faction", faction );
			result = prefsFile->writeIdString( "InsigniaFile", insigniaFile );
			result = prefsFile->writeIdString( "ActiveMod", activeMod );
			if ( startOnBoot[0] )
				result = prefsFile->writeIdString( "StartOnBoot", startOnBoot );

			result = prefsFile->writeIdBoolean( "PilotVideos",	pilotVideos );
			result = prefsFile->writeIdBoolean( "UseLocalShadows",	useLocalShadows );
			result = prefsFile->writeIdBoolean( "UseNonWeaponEffects",	useNonWeaponEffects );
			result = prefsFile->writeIdBoolean( "AsyncMouse",	asyncMouse );
			result = prefsFile->writeIdBoolean( "VRTabletop",	vrTabletop );
			result = prefsFile->writeIdLong( "FogPos",	fogPos );
			prefsFile->writeIdFloat( "ScrollSpeedMult", scrollSpeedMult );
			prefsFile->writeIdFloat( "ZoomSpeedMult", zoomSpeedMult );
			prefsFile->writeIdLong( "VSync", vsync );
			writeGraphics( *prefsFile, graphics );
			prefsFile->writeIdLong( "GroundCover", groundCover );
			result = prefsFile->writeIdChar( "BitDepth",	bitDepth );

			result = prefsFile->writeIdBoolean( "SaveTranscripts", saveTranscripts );
			result = prefsFile->writeIdBoolean( "Tutorials", tutorials );

			// the player's game rules: only the keys that differ from the
			// mods' defaults, or that the file already held; what is written
			// is what the file holds next time
			std::string written;
			for ( const mc2::rules::CfgEntry& e : mc2::rules::cfgEntriesToSave( gameRules, modRuleDefaults, rulesCfgText ) )
			{
				written += e.key + " = " + e.text + "\n";
				if ( e.type == 'b' )
					prefsFile->writeIdBoolean( e.key.c_str(), e.text == "TRUE" );
				else
					prefsFile->writeIdLong( e.key.c_str(), atol( e.text.c_str() ) );
			}
			rulesCfgText = written;

		}
	}
#ifndef VIEWER	
	MissionInterfaceManager::saveHotKeys( *prefsFile);
#endif
	prefsFile->close();
	
	
	delete prefsFile;
	prefsFile = NULL;

	return 0;
}

int CPrefs::applyPrefs(bool applyRes) {
	if (soundSystem) {
		/*soundSystem doesn't seem to do anything*/
		soundSystem->setDigitalMasterVolume(this->DigitalMasterVolume);
		soundSystem->setSFXVolume(this->sfxVolume);
		soundSystem->setRadioVolume(this->RadioVolume);
		soundSystem->setMusicVolume(this->MusicVolume);
		soundSystem->setBettyVolume(this->BettyVolume);
	}

	if (sndSystem) {
		sndSystem->setDigitalMasterVolume(this->DigitalMasterVolume);
		sndSystem->setSFXVolume(this->sfxVolume);
		sndSystem->setRadioVolume(this->RadioVolume);
		sndSystem->setMusicVolume(this->MusicVolume);
		sndSystem->setBettyVolume(this->BettyVolume);
	}

	::useShadows = this->useShadows;
	::useLocalShadows = this->useLocalShadows;
	::useWaterInterestTexture = this->useWaterInterestTexture;

	::GameDifficulty = this->GameDifficulty;
	::useUnlimitedAmmo = this->useUnlimitedAmmo;

	::renderer = this->renderer;
	//::resolution = this->resolution;
	::resolutionX = this->resolutionX;
	::resolutionY = this->resolutionY;
	::displayNumber = this->displayNumber;
	::gammaLevel = this->gammaLevel;
	mc2UseAsyncMouse = this->asyncMouse;
	//the Quest: the battle on a table in the room, or all round (nothing
	//elsewhere, nor before the headset's session exists)
	gos_SetVRTabletop( this->vrTabletop );
	::useLeftRightMouseProfile = this->useLeftRightMouseProfile;
	::useNonWeaponEffects = this->useNonWeaponEffects;
	::useHighObjectDetail = this->useHighObjectDetail;
	ground_cover::setLevel( groundCover );

	gos_SetVSync( vsync != 0 );
	mc2::render_options::setCurrent( graphics );

	int bitDepth = this->bitDepth;

	//Play with the fog distance.
	float fogPercent = float(fogPos) / 100.0f;
	Camera::MaxClipDistance = 3000.0f + (2000.0f * fogPercent);
	Camera::MinHazeDistance	= 2000.0f + (2000.0f * fogPercent);

	::GameVisibleVertices = 30 + (30 * fogPercent);

	if (land)
	{
		land->resetVisibleVertices(::GameVisibleVertices);
		land->update();
	}

	if ( applyRes )
	{
		long localRenderer = renderer;
		if ((renderer != 0) && (renderer != 3))
			localRenderer = 0;

		bool localFullScreen = fullScreen;
		bool localWindow = !fullScreen;
		if (Environment.fullScreen && fullScreen)
			localFullScreen = false;

        HGOSWINDOW win = gos_GetWindow();
        if(!win)
            win = gos_CreateWindow(this->resolutionX, this->resolutionY, bitDepth, this->displayNumber);
        if(!win) {
            SPEW(("[INIT]", "Failed to create window\n"));
            return -1;
        }


        if(!gos_GetRenderer()) {
            if(false == gos_CreateRenderer(win, this->resolutionX, this->resolutionY)) {
                SPEW(("[INIT]", "Failed to create renderer\n"));
                return -1;
            }
        }

        // the VR session has just started, or the phone's window has just
        // been made: the first load could not know
        if (fitResolutionToVR(*this) || fitResolutionToScreen(*this))
        {
            ::resolutionX = this->resolutionX;
            ::resolutionY = this->resolutionY;
        }
        // ...and the saved tabletop view and vertical sync, which the calls
        // above made before the session
        gos_SetVRTabletop( this->vrTabletop );
        gos_SetVSync( vsync != 0 );

        if (renderer == 3)
            gos_SetScreenMode(this->resolutionX, this->resolutionY, bitDepth,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
        else
            gos_SetScreenMode(this->resolutionX, this->resolutionY, bitDepth,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);

        if(!gos_CreateAudio())
        {   // not an error
            SPEW(("AUDIO", "Failed to create audio\n"));
        }

        /*
		switch (resolution)
		{
			case 0:			//640by480
				if ((gos_GetMachineInformation( gos_Info_ValidMode, renderer, 640, 480, bitDepth) == 0) && (bitDepth == 32))
					bitDepth = 16;

				if (renderer == 3)
					gos_SetScreenMode(640,480,bitDepth,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
				else
					gos_SetScreenMode(640,480,bitDepth,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);
				break;

			case 1:			//800by600
				if ((gos_GetMachineInformation( gos_Info_ValidMode, renderer, 800, 600, bitDepth) == 0) && (bitDepth == 32))
					bitDepth = 16;

				if (renderer == 3)
					gos_SetScreenMode(800,600,bitDepth,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
				else
					gos_SetScreenMode(800,600,bitDepth,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);
				break;

			case 2:			//1024by768
				if ((gos_GetMachineInformation( gos_Info_ValidMode, renderer, 1024, 768, bitDepth) == 0) && (bitDepth == 32))
					bitDepth = 16;

				if (renderer == 3)
					gos_SetScreenMode(1024,768,bitDepth,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
				else
					gos_SetScreenMode(1024,768,bitDepth,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);
				break;

			case 3:			//1280by1024
				if ((gos_GetMachineInformation( gos_Info_ValidMode, renderer, 1280, 1024, bitDepth) == 0) && (bitDepth == 32))
					bitDepth = 16;

				if (renderer == 3)
					gos_SetScreenMode(1280,1024,bitDepth,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
				else
					gos_SetScreenMode(1280,1024,bitDepth,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);
				break;

			case 4:			//1600by1200
				if ((gos_GetMachineInformation( gos_Info_ValidMode, renderer, 1600, 1200, bitDepth) == 0) && (bitDepth == 32))
					bitDepth = 16;

				if (renderer == 3)
					gos_SetScreenMode(1600,1200,16,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
				else
					gos_SetScreenMode(1600,1200,16,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);
				break;
		}
        */
	}

	return 0;
}

mc2::more_options::Settings CPrefs::moreOptions() const
{
	return { .viewDistance = fogPos, .scrollSpeed = scrollSpeedMult, .zoomSpeed = zoomSpeedMult, .fullScreen = fullScreen,
		.vsync = vsync, .monitor = displayNumber, .tabletop = vrTabletop, .graphics = graphics, .groundCover = groundCover };
}

void CPrefs::setMoreOptions( const mc2::more_options::Settings& settings )
{
	fogPos = settings.viewDistance;
	scrollSpeedMult = settings.scrollSpeed;
	zoomSpeedMult = settings.zoomSpeed;
	fullScreen = settings.fullScreen;
	vsync = settings.vsync;
	displayNumber = settings.monitor;
	vrTabletop = settings.tabletop;
	graphics = settings.graphics;
	groundCover = settings.groundCover;
}

void CPrefs::setNewName( const char* pNewName )
{
	if ( !pNewName )
		return;
	// check and see if this name is already in here
    int i = 0;
	for ( ; i < 10; i++ )
	{
		if ( !S_stricmp( pNewName, playerName[i] ) )
		{
			// found the same one so now we just shuffle
			for ( int j = i; j < 9; j++ )
			{
				strcpy( playerName[j], playerName[j+1] );
			}

			memmove( playerName[1], playerName[0], sizeof( char ) * 9 * 256 );
			strcpy( playerName[0], pNewName );

			break;
		}
		else if ( !strlen( playerName[i] ) )
		{
			// found the last one...

			memmove( playerName[1], playerName[0], sizeof( char ) * 9 * 256 );
			strcpy( playerName[0], pNewName );

			break;
		}
	}

	if ( i == 10 )
	{
		memmove( playerName[1], playerName[0], sizeof( char ) * 9 * 256 );
		strcpy( playerName[0], pNewName );
	}
}

void CPrefs::setNewIP( const char* pNewIP )
{
	if ( !pNewIP )
		return;
	// check and see if this name is already in here
	int i = 0;
	for ( ; i < 10; i++ )
	{
		if ( !S_stricmp( pNewIP, ipAddresses[i] ) )
		{
			// found the same one so now we just shuffle
			for ( int j = i; j < 9; j++ )
			{
				strcpy( ipAddresses[j], ipAddresses[j+1] );
			}

			memmove( ipAddresses[1], ipAddresses[0], sizeof( char ) * 9 * 24 );
			strcpy( ipAddresses[0], pNewIP );

			break;
		}
		else if ( !strlen( ipAddresses[i] ) )
		{
			// found the last one...

			memmove( ipAddresses[1], ipAddresses[0], sizeof( char ) * 9 * 24 );
			strcpy( ipAddresses[0], pNewIP );

			break;
		}
	}

	// a full list: the oldest goes, as setNewName does
	if ( i == 10 )
	{
		memmove( ipAddresses[1], ipAddresses[0], sizeof( char ) * 9 * 24 );
		strcpy( ipAddresses[0], pNewIP );
	}
}

void CPrefs::setNewUnit( const char* pNewUnit )
{
	if ( !pNewUnit )
		return;
// check and see if this name is already in here
    int i = 0;
	for ( ; i < 10; i++ )
	{
		if ( !S_stricmp( pNewUnit, unitName[i] ) )
		{
			// found the same one so now we just shuffle
			for ( int j = i; j < 9; j++ )
			{
				strcpy( unitName[j], unitName[j+1] );
			}

			memmove( unitName[1], unitName[0], sizeof( char ) * 9 * 256 );
			strcpy( unitName[0], pNewUnit );

			break;
		}
		else if ( !strlen( unitName[i] ) )
		{
			// found the last one...

			memmove( unitName[1], unitName[0], sizeof( char ) * 9 * 256 );
			strcpy( unitName[0], pNewUnit );

			break;
		}
	}

	if ( i == 10 )
	{
		memmove( unitName[1], unitName[0], sizeof( char ) * 9 * 256 );
		strcpy( unitName[0], pNewUnit );
	}
}



