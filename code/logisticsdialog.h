#ifndef LOGISTICSDIALOG_H
#define LOGISTICSDIALOG_H
/*************************************************************************************************\
LogisticsDialog.h			: Interface for the LogisticsDialog component.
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

#ifndef ALISTBOX_H
#include"alistbox.h"
#endif

#include"gos_mods.h"
#include<vector>

//*************************************************************************************************

/**************************************************************************************************
CLASS DESCRIPTION
LogisticsDialog:
**************************************************************************************************/
class LogisticsDialog: public LogisticsScreen
{
public:

		virtual void		render();
		virtual void		update();

		void begin();
		void end();

		bool				isDone() { return bDone; }

		void	setFont( int newFontResID );

		LogisticsDialog();




protected:

		// with a front end larger than 800x600 (MechCommander Omnitech's), a
		// dialog laid out for 800x600 (every stock one) moves to the middle
		// of the screen each time it begins: the OK dialogs also show in a
		// mission, at the mission's resolution. Call at the end of init with
		// the dialog's layout file and a widget it keeps outside the
		// LogisticsScreen arrays, if any.
		void	centreOnFrontEnd( FitIniFile& file, aObject* extra = NULL );

		aAnimation	enterAnim;
		aAnimation	exitAnim;
		bool		bDone;
		int								oldFont;

private:

		void		centreOnScreen();

		bool		bCentre;
		long		centreX, centreY;	// how far it has been moved
		aObject*	centreExtra;

};

class LogisticsOKDialog : public LogisticsDialog
{
	public:

		static LogisticsOKDialog* instance(){ return s_instance; }


		LogisticsOKDialog();
		

		virtual int			handleMessage( unsigned long, unsigned long );

		static int init( FitIniFile& file );

		void				setText( int textID, int CancelButton, int OKButton );
		void				setText( const char* mainText );



	private:

		LogisticsOKDialog( const LogisticsOKDialog& src );
		virtual ~LogisticsOKDialog();
		LogisticsOKDialog& operator=( const LogisticsOKDialog& ogisticsDialog );


		static LogisticsOKDialog*		s_instance;

	 friend void endDialogs();
};

class LogisticsOneButtonDialog : public LogisticsDialog
{
	public:

		static LogisticsOneButtonDialog* instance(){ return s_instance; }


		LogisticsOneButtonDialog();
		

		virtual int			handleMessage( unsigned long, unsigned long );

		static int init( FitIniFile& file );

		void				setText( int textID, int CancelButton, int OKButton );
		void				setText( const char* mainText );



	protected:

		LogisticsOneButtonDialog( const LogisticsOneButtonDialog& src );
		virtual ~LogisticsOneButtonDialog();
		LogisticsOneButtonDialog& operator=( const LogisticsOneButtonDialog& ogisticsDialog );


		static LogisticsOneButtonDialog*		s_instance;

	 friend void endDialogs();
};

class LogisticsLegalDialog : public LogisticsOneButtonDialog
{
public:
	 
	// cppcheck-suppress duplInheritedMember ; one singleton per dialog class: both dialogs exist at once
	static LogisticsLegalDialog* instance(){ return s_instance; }
	static int init( FitIniFile& file );

	LogisticsLegalDialog(){}

private:

	LogisticsLegalDialog( const LogisticsLegalDialog& src );
	virtual ~LogisticsLegalDialog(){}
	LogisticsLegalDialog& operator=( const LogisticsLegalDialog& ogisticsDialog );

	// cppcheck-suppress duplInheritedMember ; one singleton per dialog class: both dialogs exist at once
	static LogisticsLegalDialog*		s_instance;

	 friend void endDialogs();

};



class LogisticsSaveDialog : public LogisticsDialog
{
	public:

		static LogisticsSaveDialog* instance(){ return s_instance; }


		LogisticsSaveDialog();

		virtual void begin();
		virtual void beginLoad(bool bSkipSaveScan = false);
		void		 beginCampaign();
		// the main menu's MODS: the games in mods/ and stock, one picked to
		// play (getFileName(): its id, "-" for stock; QUEST-ONE-APP.md)
		void		 beginMods();

		virtual void end();
		virtual void update();
		virtual void render();
		
		static int init( FitIniFile& file );
		virtual int			handleMessage( unsigned long, unsigned long );

		const EString& getFileName( ){ return selectedName; }



	private:

		LogisticsSaveDialog( const LogisticsSaveDialog& src );
		virtual ~LogisticsSaveDialog();
		LogisticsSaveDialog& operator=( const LogisticsSaveDialog& ogisticsDialog );

		static LogisticsSaveDialog*		s_instance;

		aListBox	gameListBox;

		EString		selectedName;

		void	initDialog(const char* path, bool bCampaign);
		void	updateCampaignMissionInfo();
		void	setMission( const char* path );
		void	readCampaignNameFromFile(const char* fileName, char* resultName, long len );
		bool	isCorrectVersionSaveGame( char *fileName );



		bool	bPromptOverwrite;
		bool	bDeletePrompt;
		bool	bLoad;
		bool	bCampaign;
		bool	bMods;
		std::vector<gosModEntry> modEntries;
		bool	modPlayable();
		void	selectGame( int item );
		void	updateModInfo();

		void updateMissionInfo();
		aLocalizedListItem templateItem;
		

	 friend void endDialogs();
	 friend class UiSmokeDriver;	// -uismoke reads its prompts and picks a save

};

class LogisticsVariantDialog : public LogisticsDialog
{
public:

		LogisticsVariantDialog();
		~LogisticsVariantDialog();
		static LogisticsVariantDialog* instance(){ return s_instance; }

		virtual void begin();
		void	beginTranscript();
		virtual void end();
		virtual void update();
		virtual void render();
		
		int init( FitIniFile& file );
		virtual int			handleMessage( unsigned long, unsigned long );

		const EString& getFileName( ){ return selectedName; }



protected:

		static LogisticsVariantDialog*		s_instance;
		aListBox	gameListBox;
		EString		selectedName;

		bool	bPromptOverwrite;
		bool	bDeletePrompt;
		bool	bTranscript;


		void	initVariantList();
		void	initTranscript();


		aAnimTextListItem templateItem;

	 friend void endDialogs();
};

class LogisticsAcceptVariantDialog : public LogisticsVariantDialog
{
public:
		LogisticsAcceptVariantDialog();
		~LogisticsAcceptVariantDialog();
		virtual void begin();
		virtual void end();
		virtual void update();
		virtual void render();
		
		int init( FitIniFile& file );
		virtual int			handleMessage( unsigned long, unsigned long );
 
private:

	// no selectedName of its own: the base's handleMessage fills
	// LogisticsVariantDialog::selectedName, and update() deletes that variant
	bool		bNameUsedPrompt;

};

class LogisticsMapInfoDialog : public LogisticsDialog
{
public:
		LogisticsMapInfoDialog();
		~LogisticsMapInfoDialog();
		virtual void end();

		void setMap( const char* pFileName );
		
		int init( );
		virtual int			handleMessage( unsigned long, unsigned long );
 
private:

		

};





//*************************************************************************************************
#endif  // end of file ( LogisticsDialog.h )
