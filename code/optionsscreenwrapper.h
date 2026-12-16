#ifndef OPTIONSSCREENWRAPPER_H
#define OPTIONSSCREENWRAPPER_H
/*************************************************************************************************\
OptionsScreenWrapper.h			: Interface for the OptionsScreenWrapper component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

//*************************************************************************************************

/**************************************************************************************************
CLASS DESCRIPTION
OptionsScreenWrapper:
**************************************************************************************************/

#include"asystem.h"
#include"alistbox.h"


class OptionsXScreen;

class OptionsScreenWrapper
{
	public:
		enum status_type
		{
			opt_INACTIVE, 
			opt_ACTIVE, 
			opt_DONE
		};

		OptionsScreenWrapper();
		~OptionsScreenWrapper();

		void init();
		void destroy();

		status_type update();
		void render();

		// campaign: opened from a campaign or a single mission, between
		// missions, whose game rules it then edits, not the player's defaults
		void begin( bool campaign = false );
		void end();
		bool isDone() { return (!isActive); }

	private:
		friend class UiSmokeDriver;	// -uismoke reads which screen is up

		OptionsXScreen*		pOptionsScreen;
		bool		isActive;

};





//*************************************************************************************************
#endif  // end of file ( OptionsScreenWrapper.h )
