//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//----------------------------------------------------------------------------
// Global Fast File Code.
//

#include"heap.h"
#include"fastfile.h"
#include<ctype.h>
#include"platform_str.h"

long ffLastError = 0;

#define NO_ERR		0
//-----------------------------------------------------------------------------------
bool FastFileInit (const char *fname)
{
	if (numFastFiles == maxFastFiles)
	{
		ffLastError = -1;
		return FALSE;
	}

	//-----------------------------------------------------------------------------
	//-- Open this fast file, add it to the list O pointers and return TRUE if OK!
	fastFiles[numFastFiles] = new FastFile;
	long result = fastFiles[numFastFiles]->open(fname);
	// 2: Cancel on the missing-file dialog. ExitGameOS has been asked for, so
	// this is a quiet exit, not an error to report.
	if (result != NO_ERR && result != 2)
	{
		ffLastError = result;
		delete fastFiles[numFastFiles];
		fastFiles[numFastFiles] = NULL;
		return FALSE;
	}

	numFastFiles++;

	return TRUE;
}

//-----------------------------------------------------------------------------------
void FastFileFini (void)
{
	if (fastFiles)
	{
		long currentFastFile = 0;
		while (currentFastFile < maxFastFiles)
		{
			if (fastFiles[currentFastFile])
			{
				fastFiles[currentFastFile]->close();
	
				delete fastFiles[currentFastFile];
				fastFiles[currentFastFile] = NULL;
			}
	
			currentFastFile++;
		}
	}

	free(fastFiles);
	fastFiles = NULL;
	numFastFiles= 0;
}

//-----------------------------------------------------------------------------------
FastFile *FastFileFind (const char *fname, long &fastFileHandle)
{
	if (fastFiles)
	{
		DWORD thisHash = elfHash(fname);
		long currentFastFile = 0;
		long tempHandle = -1;
		while (currentFastFile < numFastFiles)
		{
			tempHandle = fastFiles[currentFastFile]->openFast(thisHash,fname);
			if (tempHandle != -1)
			{
				fastFileHandle = tempHandle;
				return fastFiles[currentFastFile];
			}

			currentFastFile++;
		}

		// Entries are lower case with '/' (FastFile::open normalises them),
		// as File::open asks for them; fileExists and other callers pass a
		// data file's own spelling, so retry with that spelling folded
		// (remaster 261297676).
		char folded[1024];
		size_t i = 0;
		bool changed = false;
		for (; (i < sizeof(folded) - 1) && fname[i]; i++)
		{
			char c = fname[i];
			if (c == '\\')
				c = '/';
			else if ((c >= 'A') && (c <= 'Z'))
				c = static_cast<char>(c - 'A' + 'a');
			changed |= (c != fname[i]);
			folded[i] = c;
		}
		folded[i] = 0;
		if (changed && !fname[i])
			return FastFileFind(folded, fastFileHandle);

// sebi: our .fst files now all have forward slashes
#if 0
        // sebi NB!
        // if we are here file was not found, try with backslashes
        char* fname2 = _strdup(fname);
        int len = (int)strlen(fname2);
        for(int i=0;i<len;++i) {
            if(fname2[i]=='/')
                fname2[i] = '\\';
        }

		thisHash = elfHash(fname2);
		currentFastFile = 0;
		tempHandle = -1;
		while (currentFastFile < numFastFiles)
		{
			tempHandle = fastFiles[currentFastFile]->openFast(thisHash,fname2);
			if (tempHandle != -1)
			{
				fastFileHandle = tempHandle;
				return fastFiles[currentFastFile];
			}

			currentFastFile++;
		}
#endif

	}


	return NULL;
}

//------------------------------------------------------------------
DWORD elfHash (const char *name)
{
    unsigned long   h = 0, g;
    while ( *name )
    {
        h = ( h << 4 ) + *name++;
        if ( (g = h & 0xF0000000) )
            h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

//-----------------------------------------------------------------------------------




