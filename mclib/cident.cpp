//---------------------------------------------------------------------------
//
// cident.cpp - This file contains some misc string classes
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//---------------------------------------------------------------------------
// Include files

#ifndef CIDENT_H
#include"cident.h"
#endif

#include"heap.h"
#include"paths.h"
#include<ctype.h>

#include"platform_windows.h"

// sebi
//#ifndef _MBCS
#include<gameos.hpp>
//#else
//#include<assert.h>
//#define gosASSERT assert
//#define gos_Malloc malloc
//#define gos_Free free
//#endif
#include "platform_str.h"

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
//								FullPathFileName
//---------------------------------------------------------------------------
FullPathFileName::~FullPathFileName (void)
{
	destroy();
}

//---------------------------------------------------------------------------
void FullPathFileName::destroy (void)
{
	if (fullName)
		free(fullName);

	fullName = NULL;
}

//---------------------------------------------------------------------------
void FullPathFileName::init (const char * dir_path, const char * name, const char * ext, bool do_not_make_lower)
{
	destroy();

	long total_length = strlen(dir_path);
	total_length += strlen(name);
	if (ext)
		total_length += strlen(ext);
	total_length++;


	fullName = (char *)malloc(total_length);
	if (!fullName)
	{
		STOP(("FullPathFileName: out of memory"));
		return;
	}
	fullName[0] = 0;

	if ( strstr( name, dir_path ) != name )
		strcpy(fullName,dir_path);
	strcat(fullName,name);

	// don't append if its already there (a name shorter than the extension
	// cannot end with it: comparing its tail read before the buffer,
	// remaster 3b8fa9ae4)
	if (ext)
	{
		const size_t nameLength = strlen( fullName );
		const size_t extLength = strlen( ext );
		if (nameLength < extLength || S_stricmp( fullName + nameLength - extLength, ext ) != 0)
			strcat(fullName,ext);
	}

    if(!do_not_make_lower)
	    CharLower(foldedPart(fullName));
}

void FullPathFileName::changeExt (const char *from, const char *to)
{
	if (strlen(from) != strlen(to))
		return;

	char *ext = strstr(fullName,from);
	if (ext)
	{
		for (unsigned long i=0;i<strlen(to);i++)
			ext[i] = to[i];
	}
}
//---------------------------------------------------------------------------
//
// Edit Log
//
// $Log$
//
//---------------------------------------------------------------------------
