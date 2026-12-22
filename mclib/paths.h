//---------------------------------------------------------------------------
//
// Paths.h -- File contains the file path string declarations
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef PATHS_H
#define PATHS_H
//---------------------------------------------------------------------------
// Include Files

//---------------------------------------------------------------------------
// static Globals

extern char savePath[256];
extern char saveTempPath[];
extern char terrainPath[];
extern char palettePath[];
extern char artPath[];
extern char interfacePath[];
extern char	fontPath[];
extern char spritePath[];
extern char soundPath[];
extern char objectPath[];
extern char missionPath[];
extern char cameraPath[];
extern char tilePath[];
extern char tile90Path[];
extern char directXPath[];
extern char warriorPath[];
extern char profilePath[];
extern char moviePath[];
extern char shapesPath[];
extern char CDsoundPath[];
extern char CDspritePath[];
extern char CDmoviePath[];
extern char texturePath[];
extern char tglPath[];
extern char effectsPath[];
extern char campaignPath[];
extern char transcriptsPath[];
//---------------------------------------------------------------------------
// Free Functions

// What of a path may be lowered to find a game file: all of it, but for a
// save the part after savePath. That folder is the player's (their home
// folder), and Linux would not find it in another spelling.
char* foldedPart (char* path);

//---------------------------------------------------------------------------

#ifdef LINUX_BUILD
    #define PATH_SEPARATOR  "/"
    #define PATH_SEPARATOR_AS_CHAR  '/'
#else
    #define PATH_SEPARATOR  "\\"
    #define PATH_SEPARATOR_AS_CHAR  '\\'
#endif

#endif

//---------------------------------------------------------------------------
//
// Edit Log
//
//---------------------------------------------------------------------------

