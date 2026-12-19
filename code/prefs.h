//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef PREFS_H
#define PREFS_H

#ifndef MCLIB_H
#include"mclib.h"
#endif

#include"game_rules.h"
#include"more_options.h"

#include<string>


class CPrefs {
public:
	CPrefs();
	int load( const char* pFileName = "options");
	int save();
	int applyPrefs(bool bApplyResolution = 1);

	void setNewName( const char* pNewName );
	void setNewUnit( const char* pNewUnit );
	void setNewIP( const char* pNewIP );

	// the settings the MORE OPTIONS window edits
	mc2::more_options::Settings moreOptions() const;
	void setMoreOptions( const mc2::more_options::Settings& settings );

	// The rules a new campaign or a single mission starts from: stock, then
	// each mod's data/config/game_rules.cfg, then the player's own GameRules
	// keys in options.cfg (code/game_rules_start.h).
	mc2::rules::GameRules gameRules;

public:
	long DigitalMasterVolume;
	long MusicVolume;
	long sfxVolume;
	long RadioVolume;
	long BettyVolume;

	bool useShadows;
	bool useWaterInterestTexture;
	bool useHighObjectDetail;

	long GameDifficulty;
	bool useUnlimitedAmmo;

	long renderer;
	//long resolution;
    int resolutionX;
    int resolutionY;
    int displayNumber = 0;

	bool fullScreen;
	long gammaLevel;
	bool useLeftRightMouseProfile; // if false, use old style commands
	long baseColor;
	long highlightColor;
	long faction;
	char insigniaFile[256];
	// the game the main menu's MODS list chose: mods/<id>/, "" for the base
	// game; read again at start by gos_ModsInit (QUEST-ONE-APP.md)
	char activeMod[64];
	// the campaign the next run's start menu is to start, once: the picker's
	// choice for a game that needed a restart (OPTIONS-AND-PICKER.md)
	char startOnBoot[128];
	char unitName[10][256];
	char playerName[10][256];
	char ipAddresses[10][24];

	bool	pilotVideos;
	bool	useNonWeaponEffects;
	bool	useLocalShadows;
	bool	asyncMouse;
	bool	vrTabletop;	// the Quest's tabletop view (gos_SetVRTabletop)
	long	fogPos;		// view distance, percent
	// The MORE OPTIONS window's (more_options.h), under the remaster's keys.
	float	scrollSpeedMult;	// times the mission camera's own speed
	float	zoomSpeedMult;
	long	vsync;		// 0 off, else on
	mc2::render_options::Options graphics;	// the remaster's graphics options, under its keys
	long	groundCover;	// GroundCover: 0 off, 1 low, 2 high (ground_cover::Level)
	char	bitDepth; // 0 == 16, 1 == 32

	bool	saveTranscripts;
	bool	tutorials;

private:
	// options.cfg's GameRules lines as last read or written: which keys the
	// player wrote, so save() keeps them; and stock with the mods' defaults,
	// the baseline save() compares against.
	std::string rulesCfgText;
	mc2::rules::GameRules modRuleDefaults;

public:
	// the rules with none of the player's: what DEFAULTS goes back to
	const mc2::rules::GameRules& defaultRules() const { return modRuleDefaults; }
#if 0
	long FilterState;
	long TERRAIN_TXM_SIZE;
	long ObjectTextureSize;
	bool	useRealLOS;
	float doubleClickThreshold;
	long dragThreshold;
	DWORD BaseVertexColor;		//This color is applied to all vertices in game as Brightness correction.
#endif
};

extern CPrefs prefs;
#endif /*PREFS_H*/
