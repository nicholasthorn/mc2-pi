// Shared surface of the controlgui.cpp translation units (controlgui.cpp, controlgui_{chat,init,objectives,render,update,vehicle}.cpp).
//
// controlgui.cpp keeps the construction, the ControlButton methods and the small accessors; the rest of ControlGui is split by
// responsibility (planning/future-features/FILE-SPLITS.md).
#ifndef CONTROLGUI_INTERNAL_H
#define CONTROLGUI_INTERNAL_H

#include"controlgui.h"
#include"formation.h"
#include"mc2xsupport.h"
#include"mc2xhud.h"
#include"mc2xunits.h"
#include"team.h"
#include"gamesound.h"
#include"comndr.h"

#ifndef MULTPLYR_H
#include"multplyr.h"
#endif


#ifndef GAMETACMAP_H
#include"gametacmap.h"
#endif

#ifndef LOGISTICSDATA_H
#include"logisticsdata.h"
#endif

#ifndef PAUSEWINDOW_H
#include"pausewindow.h"
#endif

#include"objective.h"
#include"mission.h"
#include"infowindow.h"
#include"hud_layout.h"

#include"txmmgr.h"

#include "../resource.h"
#include"malloc.h"

#include"chatwindow.h"
#include<vector>

// Globals defined in controlgui.cpp (or elsewhere in the game) that the split pieces share.
bool shownButtonAt( const ControlButton* buttons, int count, float mouseX, float mouseY );
void releaseButtonSet( ControlButton*& buttons, ButtonData*& data, int count, bool freeTextures );
extern long helpTextHeaderID;
extern long helpTextID;
extern bool neverEndingStory;
extern bool useLeftRightMouseProfile;
extern bool drawGUIOn;				//Used to shut off GUI for Screen Shots and Movie Mode
extern bool paintingMyVtol;
#define TEXT_SKIP 5.f * Environment.screenHeight/600.f
#define CHAT_DISPLAY_TIME 30
int __cdecl sortStats( const void* pPlayer1, const void* pPlayer2 );

// wolfman-MC2X's exchange and spy map buttons, in mc2xCommandButtons' order
static const int kMC2XCommands[] = { mc2xhud::kToResourcePoints, mc2xhud::kToCBills, mc2xhud::kSpyMap,
	mc2xhud::kRechargeIndicator, mc2xhud::kDropshipFire, mc2xhud::kRechargeMode, mc2xhud::kReloadMode,
	mc2xhud::kPickUp, mc2xhud::kDropOff, mc2xhud::kExitUnit, mc2xhud::kHideId, mc2xhud::kUnhideId };
static const int kMC2XCommandCount = sizeof( kMC2XCommands ) / sizeof( kMC2XCommands[0] );

#endif // CONTROLGUI_INTERNAL_H
