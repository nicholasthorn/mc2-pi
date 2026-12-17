#ifndef OPTIONSAREA_H
#define OPTIONSAREA_H
/*************************************************************************************************\
OptionsArea.h			: Interface for the OptionsArea component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

//*************************************************************************************************
#ifndef LOGISTICSSCREEN_H
#include"logisticsscreen.h"
#endif

#ifndef SIMPLECAMERA_H
#include"simplecamera.h"
#endif

#include"alistbox.h"
#include"attributemeter.h"
#include"game_rules.h"
#include"more_options.h"

class aButton;

class CPrefs;

// options screen tab button ids (mcl_options.fit); also pressed by -uismoke
#define MSB_TAB0 200
#define MSB_TAB1 201
#define MSB_TAB2 202
#define MSB_TAB3 203

class OptionsXScreen : public LogisticsScreen
{
public:
	
	OptionsXScreen();
	virtual ~OptionsXScreen();
	
	void init(FitIniFile* file, bool campaign);
	bool isDone();
	virtual void render();
	virtual void update();
	virtual int			handleMessage( unsigned long, unsigned long );

	void updateOptions(); // put into inventory

	bool				bDone;


private:
	friend class UiSmokeDriver;	// -uismoke reads which screen is up

	int indexOfButtonWithID(int id);

	LogisticsScreen*		tabAreas[4];
	int						curTab;
	bool			bShowWarning;


};

class ScrollX : public aObject
{
public:

	ScrollX();
	long	init(aButton* pLeft, aButton* pRight, aButton* pTab );
	virtual void	update();

	virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	void			SetScrollMax(float newMax);
	void			SetScrollPos(float newPos);
	float			GetScrollMax(void){return scrollMax;};
	float			GetScrollPos(void){return scrollPos;};
    // sebi unused
	//long			SetSrollInc( long newInc ){ scrollInc = (float)newInc; } // amount you move for one arrow click
	//long			SetScrollPage(long newInc){ pageInc = (float)newInc;} // amount you move if you click on the bar itself
	void			ScrollUp(void);
	void			ScrollPageUp(void);
	void			ScrollDown(void);
	void			ScrollPageDown(void);
	void			SetScroll( long newScrollPos );	
	void			Enable( bool enable );

private:

	void ResizeAreas();

	 
	aButton*		buttons[3];
	float			scrollMax;
	float			scrollPos;
	float			scrollInc;
	float			pageInc;

	long			lastX;

};

class OptionsGraphics : public LogisticsScreen
{

public:

    typedef struct 
    {
    	int xRes;
    	int yRes;
    	int bitDepth;
    } ResModes;

    OptionsGraphics();
	virtual ~OptionsGraphics();

	void init(long xOffset, long yOffset);
	virtual void render();
	virtual void update();
	virtual void begin();
	virtual void end();
	void reset( const CPrefs& newPrefs);

	virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	// MORE OPTIONS (moreoptionsscreen.h); false without its button
	bool openMoreOptions();

private:
	aDropList		resolutionList;
	aDropList		cardList;
	bool			bExpanded;

    ResModes        *resolutionModes;
    char            **resolutionModesStr;
    int             numResolutionModes;

	// MORE OPTIONS, a button the layout does not have, and what its window
	// edits: kept with the other settings here when the options are accepted
	aAnimButton		moreButton;
	bool			hasMoreButton;
	mc2::more_options::Settings	moreOptions;

};

class OptionsAudio : public LogisticsScreen
{
	public:
		void init(long xOffset, long yOffset);
		virtual void render();
		virtual void update();
		virtual void begin();
		virtual void end();
		void reset(const CPrefs& newPrefs);

		virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	private:

		ScrollX		scrollBars[5];

};

class OptionsHotKeys : public LogisticsScreen
{

public:
		void init(long xOffset, long yOffset);
		virtual void render();
		virtual void update();
		virtual void begin();
		virtual void end();
		void reset(bool bUseOld);

		virtual int		handleMessage( unsigned long message, unsigned long fromWho );

private:

	static void makeKeyString( long hotKey, char* buffer );
	static int makeInputKeyString( long& hotKey, char* buffer );


	aListBox		hotKeyList;
	bool			bShowDlg;
	long			curHotKey;
};

class OptionsGamePlay : public LogisticsScreen
{
public:
	OptionsGamePlay();
	virtual ~OptionsGamePlay();

	void init(long xOffset, long yOffset, bool campaign);
	virtual void render();
	virtual void update();
	virtual void begin();
	virtual void end();
	void reset(const CPrefs& newPrefs);

	virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	void resetCamera();

	// GAME RULES (gamerulesscreen.h); false where it is not offered: in a
	// mission, whose rules are fixed, and in multiplayer, which plays stock
	bool openRules();

	private:

	SimpleCamera	camera;

	// GAME RULES, a button the layout does not have, and the rules it edits:
	// kept with the other settings here when the options are accepted
	aAnimButton		rulesButton;
	bool			bRulesOffered;
	bool			bCampaignRules;		// the campaign's or solo mission's, not prefs'
	mc2::rules::GameRules	rules;
};

class HotKeyListItem : public aListItem
{
public:

	static void init();
	virtual void render();
	virtual void update();
	
	void setDescription( const char* pText );
	void setKey( const char* pText );

	HotKeyListItem( );
	~HotKeyListItem();

	void	setHotKey( long lNew ){ hotKey = lNew; }
	void	setCommand( long lCommand ) { command = lCommand; }

	long	getCommand() const { return command; }
	long	getHotKey() const { return hotKey; }

private:

	aText		description;
	aText		text;
	aAnimGroup	animations[3];
	aRect		rects[2];
	long		hotKey;
	long		command;

	static		HotKeyListItem* s_item;
	
};





//*************************************************************************************************
#endif  // end of file ( OptionsArea.h )
