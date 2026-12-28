#ifndef MAINMENU_H
#define MAINMENU_H
/*************************************************************************************************\
MainMenu.h			: Interface for the MainMenu component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#ifndef LOGISTICSSCREEN_H
#include"logisticsscreen.h"
#endif

#ifndef AANIM_H
#include"aanim.h"
#endif

#ifndef MPLOADMAP_H
#include"mploadmap.h"
#endif

#ifndef MC2movie_H
#include"mc2movie.h"
#endif
#include"game_picker.h"
#include<optional>
#include<string>
#include<string_view>


class OptionsScreenWrapper;
class Mechlopedia;

// main menu button ids (mcl_mm.fit); also pressed by -uismoke
#define MM_MSG_NEW_CAMPAIGN 90
#define MM_MSG_SAVE			92
#define MM_MSG_LOAD			91
#define MM_MSG_MULTIPLAYER	93
#define MM_MSG_RETURN_TO_GAME 94
#define MM_MSG_OPTIONS		95
#define MM_MSG_ENCYCLOPEDIA	96
#define MM_MSG_EXIT			97
#define MM_MSG_SINGLE_MISSION	98
#define MM_MSG_LEGAL		99
//*************************************************************************************************

/**************************************************************************************************
CLASS DESCRIPTION
MainMenu:
**************************************************************************************************/
class SplashIntro : public LogisticsScreen
{
public:

	SplashIntro(){}
	virtual ~SplashIntro(){}

	void init();

};


class MainMenu: public LogisticsScreen
{
	public:

		MainMenu();
		virtual ~MainMenu();


		int init( FitIniFile& file );

		virtual void begin();
		virtual void end();
		virtual void update();
		virtual void render();

		void setHostLeftDlg( const char* playerName );

		void setDrawBackground( bool bDrawBackground );
		void skipIntro();

		virtual int	handleMessage( unsigned long, unsigned long );
		

		static	bool	bDrawMechlopedia;

		// the campaign the next start menu starts, in place of its intro;
		// takeStartOnBoot, once at startup, gets it from options.cfg
		static	std::string	bootCampaign;
		static	void	takeStartOnBoot();

	private:
		void	closeSaveDialog();
		void	refuseSave( std::string_view name, std::string_view why );
		friend class UiSmokeDriver;	// -uismoke reads which screen is up

		MainMenu& operator=( const MainMenu& ainMenu );
		MainMenu( const MainMenu& src );



		bool	bDrawBackground;

		LogisticsScreen	background;

		bool	promptToQuit;
		bool	bOptions;
		bool	bSave;
		bool	bLoad;
		bool	bLoadSingle;
		bool	bLoadCampaign;
		bool	bModsOffered;	// mods/ holds a game: Return to Game is MODS at the start menu
		void	openGamePicker();
		void	play( const mc2::game_picker::Choice& choice );
		void	restartInto( const mc2::game_picker::Choice& choice );
		std::optional<mc2::game_picker::Choice>	picked;	// for the next update()
		bool	promptToDisconnect;
		bool	bLegal;

		long	tuneId;			//What music should I play here!
		bool	musicStarted;	//Should I restart the tune?

		long	endResult;

		aAnimation	beginAnim;
		aAnimation	endAnim;

		OptionsScreenWrapper*	optionsScreenWrapper;
		Mechlopedia*			mechlopedia;
		SplashIntro				intro;
		bool					introOver;
		MPLoadMap				singleLoadDlg;
		bool					bHostLeftDlg;

		MC2MoviePtr			introMovie;
			
		

};


//*************************************************************************************************
#endif  // end of file ( MainMenu.h )
