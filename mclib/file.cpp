//---------------------------------------------------------------------------
//
// file.cpp - This file contains the class functions for File
//
//				The File class simply calls the Windows file functions.
//				It is purely a wrapper.
//
//				The mmFile Class is a wrapper for the Win32 Memory Mapped
//				file functionality.  It is used exactly the same as above class.
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//---------------------------------------------------------------------------
// Include files
#ifndef FILE_H
#include"file.h"
#endif

#ifndef HEAP_H
#include"heap.h"
#endif

#ifndef FFILE_H
#include"ffile.h"
#endif

#ifndef PACKET_H
#include"packet.h"
#endif

#ifndef FASTFILE_H
#include"fastfile.h"
#endif

#ifndef UTILITIES_H
#include"utilities.h"
#endif

#include"paths.h"

#include<string.h>
#include"platform_io.h"
#include<ctype.h>
#include<errno.h>
#include<cstdlib> // std::abs sebi

#include "platform_windows.h"

//#ifndef _MBCS
#include<gameos.hpp>
#include"gos_mods.h"
//#else
//#include<assert.h>
//#define gosASSERT assert
//#define gos_Malloc malloc
//#define gos_Free free
//#endif

#include "platform_str.h"
#include<utils/load_timer.h>
#include<utils/str_bounded.h>
#include<algorithm>
#include<utility>

//-----------------
// Static Variables
unsigned long File::lastError = NO_ERR;
bool		  File::logFileTraffic = FALSE;

FilePtr fileTrafficLog = NULL;
char CDInstallPath[1024] = {0};
void EnterWindowMode();
void EnterFullScreenMode();
void __stdcall ExitGameOS();

extern char FileMissingString[];
extern char CDMissingString[];
extern char MissingTitleString[];

#undef INVALID_HANDLE_VALUE
#define INVALID_HANDLE_VALUE	-1
#define CLOSED_HANDLE_VALUE	-2
//---------------------------------------------------------------------------
void createTrafficLog (void)
{
	if (fileTrafficLog && fileTrafficLog->isOpen())
		return;

	fileTrafficLog = new File;
	fileTrafficLog->create("filetraffic.log");
}

//---------------------------------------------------------------------------
// Global Functions

// File::open folds '\\' to '/' and, unless told not to, lowercases the name
// (but not a save's folder: foldedPart)
static std::string foldedName (std::string_view fName, Spelling spelling)
{
	std::string folded(fName);
	std::replace(folded.begin(),folded.end(),'\\','/');
	if (spelling == Spelling::Folded)
		S_strlwr(foldedPart(folded.data()));
	return folded;
}

// Linux opens a folder too, which findFile does not take for a file
static long openToRead (std::string_view path)
{
	long handle = _open(std::string(path).c_str(),_O_RDONLY | _O_BINARY);
	struct _stat st;
	if ((handle != INVALID_HANDLE_VALUE) && (_fstat(handle,&st) != -1) && ((st.st_mode & S_IFMT) == S_IFDIR))
	{
		_close(handle);
		handle = INVALID_HANDLE_VALUE;
		errno = EISDIR;
	}
	return handle;
}

static int timedRead (int handle, void* buffer, unsigned int length)
{
	load_timer::Scope reading(load_timer::Work::Read);
	const int result = _read(handle,buffer,length);
	reading.bytes(result);
	return result;
}

FoundFile findFile (std::string_view fName, Spelling spelling)
{
	load_timer::Scope finding(load_timer::Work::Find);
	const std::string name = foldedName(fName,spelling);
	mod_layers::Found read = gos_FindReadPath(name);
	// _stat, not std::filesystem: a name no code page holds must not throw on Windows
	struct _stat st;
	if ((read.layer > 0) || ((_stat(read.path.c_str(),&st) != -1) && ((st.st_mode & S_IFMT) != S_IFDIR)))
		return { FILE_RANK_GAME_FOLDER + read.layer, std::move(read.path) };
	long fastFileHandle = -1;
	if (FastFileFind(name.c_str(),fastFileHandle))
		return { 1, {} };
	return {};
}

long fileRank (std::string_view fName)
{
	return findFile(fName).rank;
}

//---------------------------------------------------------------------------
long fileExists (const char* fName, long destination_mask)
{
	return findFile(fName).location() & destination_mask;
}

bool fileExists (std::string_view fName, Spelling spelling)
{
	return findFile(fName,spelling).rank > 0;
}

//---------------------------------------------------------------------------
long fileExistsOnCD (const char* fName)
{
	//Just add the CD path here and see if its there.
	char bigPath[2048];
	strcpy(bigPath,CDInstallPath);
	strcat(bigPath,fName);

	struct _stat st;
	if (_stat(bigPath,&st) != -1)
	{
		return 1;
	}

	return 0;
}

//---------------------------------------------------------------------------
//	class File member functions
//---------------------------------------------------------------------------
File::File (void)
{
	fileName = NULL;
	fileMode = NOMODE;
	handle = INVALID_HANDLE_VALUE;
	length = 0;
	logicalPosition = 0;
	bufferResult = 0;

	parent = NULL;
	parentOffset = 0;
	physicalLength = 0;

    maxChildren = 0;
	childList = NULL;
	numChildren = 0;

	inRAM = FALSE;
	fileImage = NULL;

	fastFile = NULL;
	fastFileHandle = -1;

	lineImage = NULL;
	linePosition = -1;
	linesFromDisk = false;
}
			
//---------------------------------------------------------------------------
inline void File::setup (void)
{
	logicalPosition = 0;
	
	//----------------------------------------------------------------------
	//This is only called from an open with a filename, not a file pointer.
	// ie. It assumes we are the parent.
	if (isOpen())
		length = fileSize();
	else
		length = 0;

	parent = NULL;
	parentOffset = 0;
	physicalLength = length;
	
	childList = NULL;
	numChildren = 0;
}

//---------------------------------------------------------------------------
File::~File (void)
{
	close();
}

//---------------------------------------------------------------------------
// readLine and readLineEx took a whole buffer from the disk for every line, then
// moved back to the line's end: hundreds of thousands of reads in a mission load
// from loose files (MISSION-PRELOAD.md). They now copy from an image of the file,
// read once. linePosition stands for the handle's position meanwhile, and
// syncHandle puts the handle there before anything else uses it.
bool File::openLineImage (void)
{
	if (lineImage)
		return true;

	const unsigned long maxLineImage = 16ul << 20;
	const unsigned long size = getLength();
	if (linesFromDisk || parent || (fileMode != READ) || (size == 0) || (size > maxLineImage))
		return false;

	const long position = _lseek(handle,0,SEEK_CUR);
	MemoryPtr image = (MemoryPtr)malloc(size);
	if (image && (position >= 0) && (_lseek(handle,0,SEEK_SET) == 0) && (timedRead(handle,image,size) == (long)size))
	{
		lineImage = image;
		linePosition = position;
		return true;
	}
	free(image);
	linesFromDisk = true;
	if (position >= 0)
		_lseek(handle,position,SEEK_SET);
	return false;
}

void File::closeLineImage (void)
{
	free(lineImage);
	lineImage = NULL;
	linePosition = -1;
	linesFromDisk = false;
}

void File::syncHandle (void)
{
	if (linePosition >= 0)
		_lseek(handle,linePosition,SEEK_SET);
	linePosition = -1;
}

long File::readForLine (MemoryPtr buffer, long maxLength)
{
	if (!openLineImage())
		return readFromDisk(buffer,maxLength);

	if (linePosition < 0)
		linePosition = _lseek(handle,0,SEEK_CUR);
	const long left = (long)getLength() - linePosition;
	const long count = (left < maxLength) ? left : maxLength;
	if (count <= 0)
		return 0;
	memcpy(buffer,lineImage + linePosition,count);
	linePosition += count;
	return count;
}

int File::readFromDisk (void* buffer, unsigned int bytes)
{
	syncHandle();
	return timedRead(handle,buffer,bytes);
}

//---------------------------------------------------------------------------
bool File::eof (void)
{
	return (logicalPosition >= getLength());
}

//---------------------------------------------------------------------------
// A failed open keeps its name (close() frees it); a second open on the
// same object, such as a retry under another name, would leak it.
void File::releaseStaleName (void)
{
	if ((parent == NULL) && (fileName != NULL) && !isOpen())
	{
		free(fileName);
		fileName = NULL;
	}
}

//---------------------------------------------------------------------------
long File::open (const char* fName, FileMode _mode, long numChild, bool doNotLower)
{
	gosASSERT( !isOpen() );
	releaseStaleName();
	//-------------------------------------------------------------
	long fNameLength = strlen(fName);
	
	fileName = (char *)malloc(fNameLength+1);
	gosASSERT(fileName != NULL);

#ifdef LINUX_BUILD
	//sebi: additional path convertion for paths stored in 
	// configuration files (.ini, .fit, etc.)
	for(int i=0;i<fNameLength;++i) {
		if(fName[i] == '\\') {
			fileName[i] = '/';
		} else {
			fileName[i] = fName[i];
		}
	}
	fileName[fNameLength] = '\0';
#else
	strncpy(fileName,fName,fNameLength+1);
#endif

	fileMode = _mode;
	//_fmode = _O_BINARY;

    if(!doNotLower)
	    S_strlwr(foldedPart(fileName));

	if (fileMode == CREATE)
	{
		// sebi: changed _creat to this, because otherwise non binary file is created which is wrong
		handle = _open(fileName, _O_CREAT | _O_TRUNC | _O_BINARY | _O_RDWR, _S_IREAD | _S_IWRITE);
		if (handle == INVALID_HANDLE_VALUE)
		{
			lastError = errno;
			return lastError;
		}
	}
	else
	{
		// sebi: add this check because we do not use fileMode and for some reason assume that it is read only
		gosASSERT(fileMode == READ);
		//----------------------------------------------------------------
		//-- First, see if file is in normal place.  Useful for patches!!
		//-- An active mod's copy comes before the game folder's (gos_mods.h).
		{
			load_timer::Scope finding(load_timer::Work::Find);
			handle = openToRead(gos_ResolveReadPath(fileName));
		}

		//------------------------------------------
		//-- Next, see if file is in fastFile.
		if (handle == INVALID_HANDLE_VALUE)
		{
			lastError = errno;

			{
				load_timer::Scope finding(load_timer::Work::Find);
				fastFile = FastFileFind(fileName,fastFileHandle);
			}
			if (!fastFile)
			{
                if(!Environment.checkCDForFiles)
                    return 2;

				//Not in main installed directory and not in fastfile.  Look on CD.

				char actualPath[2048];
				copyBounded(actualPath,CDInstallPath);
				appendBounded(actualPath,fileName);
				handle = openToRead(actualPath);
				if (handle == INVALID_HANDLE_VALUE)
				{
					bool openFailed = false;
					bool alreadyFullScreen = (Environment.fullScreen != 0);
					while (handle == INVALID_HANDLE_VALUE)
					{
						openFailed = true;

						//OK, check to see if the CD is actually present.
						// Do this by checking for tgl.fst on the CD Path.
						// If its there, the CD is present BUT the file is missing.
						// MANY files in MechCommander 2 are LEGALLY missing!
						// Tell it to the art staff.
						if (fileExistsOnCD("tgl.fst")) { //File exists. CD is in drive.  Return 2 to indicate file not found.
							return 2;
                        } else {
                            SPEW(("[FILE]", "Test file: tgl.fst is not found at CD Install Path (%s), assming no CD present",
                                CDInstallPath));
                        }

						EnterWindowMode();
		
						char data[2048];
						snprintf(data,sizeof(data),FileMissingString,fileName,CDMissingString);
						DWORD result1 = MessageBox(NULL,data,MissingTitleString,MB_OKCANCEL | MB_ICONWARNING);
						if (result1 == IDCANCEL)
						{
							ExitGameOS();
							return (2);		//File not found.  Never returns though!
						}
						// no dialog was shown (Linux has none), so nobody can fix this and press OK
						if (result1 != IDOK)
						{
							if (alreadyFullScreen)
								EnterFullScreenMode();
							return (2);
						}
		
						handle = openToRead(actualPath);
					}
		
					if (openFailed && (Environment.fullScreen == 0) && alreadyFullScreen)
						EnterFullScreenMode();
				}
				else
				{
					if (logFileTraffic && (handle != INVALID_HANDLE_VALUE))
					{
						if (!fileTrafficLog)
						{
							createTrafficLog();
						}

						char msg[300];
						sprintf(msg,"CFHandle  Length: %010lu    File: %s",fileSize(),fileName);
						fileTrafficLog->writeLine(msg);
					}

					setup();

					//------------------------------------------------------------
					// NEW FUNCTIONALITY!!!
					// 
					// Each file may have a number of files open as children which
					// use the parent's handle for reads and writes.  This would
					// allow us to open a packet file and read a packet as a fitIni
					// or allow us to write a packet as a fit ini and so forth.
					//
					// It also allows us to use the packet file extensions as tree
					// files to avoid the ten thousand file syndrome.
					//
					// There is now an open which takes a FilePtr and a size.
					maxChildren = numChild;
					childList = (FilePtr *)malloc(sizeof(FilePtr) * maxChildren);

					if (!childList)
					{
						return(NO_RAM_FOR_CHILD_LIST);
					}

					numChildren = 0;
					for (long i=0;i<(long)maxChildren;i++)
					{
						childList[i] = NULL;
					}	

					return (NO_ERR);
				}
			}

			if (logFileTraffic)
			{
				if (!fileTrafficLog)
				{
					createTrafficLog();
				}
	
				char msg[300];
				sprintf(msg,"FASTF     Length: %010lu    File: %s",fileSize(),fileName);
				fileTrafficLog->writeLine(msg);
			}

			//---------------------------------------------------------------------
			//-- FastFiles are all compressed.  Must read in entire chunk into RAM
			//-- Then close fastfile!!!!!
			// An entry claiming more than any game file holds is a broken or
			// hostile archive: refuse it before allocating, and release the
			// archive entry, which close() would skip with no image
			// (remaster abbc6afc8).
			const unsigned long kMaxInRamImage = 1ul << 30;
			if (fileSize() > kMaxInRamImage)
			{
				fastFile->closeFast(fastFileHandle);
				fastFile = nullptr;
				fastFileHandle = -1;
				close();
				return FILE_NOT_OPEN;
			}

			inRAM = TRUE;

			fileImage = (unsigned char *)malloc(fileSize());
			if (fileImage)
			{
				// no data must not look like a file (readFast has logged it)
				if (fastFile->readFast(fastFileHandle,fileImage,fileSize()) == 0 && fileSize() > 0)
				{
					close();
					return READ_PAST_EOF_ERR;
				}

				physicalLength = getLength();
				//------------------------------------
				//-- Image is in RAM.  Shut the file.
				//fastFile->closeFast(fastFileHandle);
				//fastFile = NULL;
				//fastFileHandle = -1;

				logicalPosition = 0;
			}

			return NO_ERR;
		}
		else
		{
			if (logFileTraffic && (handle != INVALID_HANDLE_VALUE))
			{
				if (!fileTrafficLog)
				{
					createTrafficLog();
				}
	
				char msg[300];
				sprintf(msg,"CFHandle  Length: %010lu    File: %s",fileSize(),fileName);
				fileTrafficLog->writeLine(msg);
			}

			setup();
	
			//------------------------------------------------------------
			// NEW FUNCTIONALITY!!!
			// 
			// Each file may have a number of files open as children which
			// use the parent's handle for reads and writes.  This would
			// allow us to open a packet file and read a packet as a fitIni
			// or allow us to write a packet as a fit ini and so forth.
			//
			// It also allows us to use the packet file extensions as tree
			// files to avoid the ten thousand file syndrome.
			//
			// There is now an open which takes a FilePtr and a size.
			maxChildren = numChild;
			childList = (FilePtr *)malloc(sizeof(FilePtr) * maxChildren);
			
			if (!childList)
			{
				return(NO_RAM_FOR_CHILD_LIST);
			}
		
			numChildren = 0;
			for (long i=0;i<(long)maxChildren;i++)
			{
				childList[i] = NULL;
			}	
	
			return (NO_ERR);
		}
	}
	
	return(NO_ERR);
}
		
//---------------------------------------------------------------------------
long File::open (FilePtr _parent, unsigned long fileSize, long numChild)
{
	if (_parent && (_parent->fastFile == NULL))
	{
		parent = _parent;
		if (parent->getFileMode() != READ)
		{
			return(CANT_WRITE_TO_CHILD);
		}
		
		physicalLength = fileSize;
		parentOffset = parent->getLogicalPosition();
		logicalPosition = 0;

		//-------------------------------------------------------------
		fileName = parent->getFilename();
		fileMode = parent->getFileMode();
		
		handle = parent->getFileHandle();
		
		if (logFileTraffic)
		{
			if (!fileTrafficLog)
			{
				createTrafficLog();
			}
		
			char msg[300];
			sprintf(msg,"CHILD     Length: %010lu    File: %s",fileSize,_parent->getFilename());
			fileTrafficLog->writeLine(msg);
		}

		long result = parent->addChild(this);
		if (result != NO_ERR)
			return(result);

		//------------------------------------------------------------
		// NEW FUNCTIONALITY!!!
		// 
		// Each file may have a number of files open as children which
		// use the parent's handle for reads and writes.  This would
		// allow us to open a packet file and read a packet as a fitIni
		// or allow us to write a packet as a fit ini and so forth.
		//
		// It also allows us to use the packet file extensions as tree
		// files to avoid the ten thousand file syndrome.
		//
		// There is now an open which takes a FilePtr and a size.
		// 
		// IF a numChild parameter is passed in as -1, we want this file in RAM!!
		// This means NO CHILDREN!!!!!!!!!!!!!
		if (numChild != -1)
		{
			maxChildren = numChild;
			childList = (FilePtr *)malloc(sizeof(FilePtr) * maxChildren);
			
			gosASSERT(childList != NULL);

			numChildren = 0;
			for (long i=0;i<(long)maxChildren;i++)
			{
				childList[i] = NULL;
			}	
		}
		else
		{
			maxChildren = 0;
			inRAM = TRUE;
			unsigned long result = 0;

			fileImage = (MemoryPtr)malloc(fileSize);
			if (!fileImage)
				inRAM = FALSE;

			if (_parent->getFileClass() == PACKETFILE)
			{
				result = ((PacketFilePtr)_parent)->readPacket(((PacketFilePtr)_parent)->getCurrentPacket(),fileImage);
			}
			else
			{
				result = readFromDisk(fileImage,fileSize);
				if (result != fileSize)
					lastError = errno;
			}
		}
	}
	else
	{
		return(PARENT_NULL);
	}
	
	return(NO_ERR);
}

long File::open(const char* buffer, int bufferLength )
{
	if ( buffer && bufferLength > 0 )
	{	
		fileImage = (unsigned char*)buffer;
		physicalLength = bufferLength;
		logicalPosition = 0;
		fileMode = RDWRITE;
		inRAM = true;
	}
	else// fail on NULL
	{
		return FILE_NOT_OPEN;
	}

	return NO_ERR;


}

//---------------------------------------------------------------------------
long File::create (const char* fName)
{
	return (open(fName,CREATE));
}

long File::createWithCase(const char* fName )
{
	gosASSERT( !isOpen() );
	releaseStaleName();
	//-------------------------------------------------------------
	long fNameLength = strlen(fName);
	
	fileName = (char *)malloc(fNameLength+1);
	gosASSERT(fileName != NULL);
		
	strncpy(fileName,fName,fNameLength+1);
	fileMode = CREATE;
	//_fmode = _O_BINARY;

	handle = _creat(fileName,_S_IWRITE);
	if (handle == INVALID_HANDLE_VALUE)
	{
		lastError = errno;
		return lastError;
	}

	return 0;
}
//---------------------------------------------------------------------------
long File::addChild (FilePtr child)
{
	// it reads through our handle, and moves it
	syncHandle();
	closeLineImage();
	linesFromDisk = true;

	if (maxChildren)
	{
		for (long i=0;i < (long)maxChildren;i++)
		{
			if (childList[i] == NULL)
			{
				childList[i] = child;
				return NO_ERR;
			}
		}
	}

	return(TOO_MANY_CHILDREN);
}

//---------------------------------------------------------------------------
void File::removeChild (FilePtr child)
{
	if (maxChildren)
	{
		if (childList)
		{
			for (long i=0;i < (long)maxChildren;i++)
			{
				if (childList[i] == child)
				{
					childList[i] = NULL;
					break;
				}
			}
		}
	}
}

//---------------------------------------------------------------------------
void File::close (void)
{
	//------------------------------------------------------------------------
	// First, close us if we are the parent.  Otherwise, just NULL the handle
	// DO NOT CALL CLOSE IF WE ARE A CHILD!!
	//
	// The actual stored filename is also in the parent.  Everyone else just has
	// pointer and, as such, only the parent frees the memory.

	bool bFast = false;

	if ((parent == NULL) && (fileName != NULL))
	{
		free(fileName);
	}

	fileName = NULL;
	length = 0;
	closeLineImage();

	if (isOpen())
	{
		if ((parent == NULL) && (handle != CLOSED_HANDLE_VALUE) && (-1 != handle))
			_close((int)handle);
			
		handle = CLOSED_HANDLE_VALUE;

		if (fastFile)
		{
   			fastFile->closeFast(fastFileHandle);
			bFast = true; // save that it was a fast file
		}

		fastFile = NULL;			//DO NOT DELETE THE FASTFILE!!!!!!!!!!!!!
		fastFileHandle = -1;
	}
	
	//---------------------------------------------------------------------
	// Check if we have any children and close them.  This will set their
	// handle to NULL and their filename to NULL.  It will also close any
	// of THEIR children.
	if (maxChildren)
	{
		if (childList)
		{
			for (long i=0;i<(long)maxChildren;i++)
			{
				if (childList[i])
					childList[i]->close();
			}
		}

		if (childList)
			free(childList);
	}
	
	if (parent != NULL)
		parent->removeChild(this);

	childList = NULL;
	numChildren = 0;

	if (inRAM && (bFast || parent)) // don't want to delete memFiles
	{
		if (fileImage)
			free(fileImage);
		fileImage = NULL;
		inRAM = FALSE;
	}

	// Forget the parent once out of its list: closing again after the
	// parent was destroyed must not touch it (remaster b2c53f243).
	parent = nullptr;
}

//---------------------------------------------------------------------------
void File::deleteFile (void)
{
	//--------------------------------------------------------------
	// Must be the ultimate parent to delete this file.  Close will
	// make sure all of the children close themselves.
	if (isOpen() && (parent == NULL))
		close();
}

//---------------------------------------------------------------------------
long File::seek (long pos, long from)
{
	// Relative to this file: it was a global shared by every File, so a
	// SEEK_CUR on a RAM image moved from wherever any file last seeked
	// (remaster 3b8fa9ae4).
	long newPosition = logicalPosition;
	switch (from)
	{
		case SEEK_SET:
			if (pos > (long)getLength())
			{
				return READ_PAST_EOF_ERR;
			}
			break;

		case SEEK_END:
			if ((std::abs(pos) > (long)getLength()) || (pos > 0))
			{
				return READ_PAST_EOF_ERR;
			}
			break;

		case SEEK_CUR:
			if (pos+logicalPosition > getLength())
			{
				return READ_PAST_EOF_ERR;
			}
			break;
	}

	if (inRAM && fileImage)
	{
		if (parent)
		{
			switch (from)
			{
				case SEEK_SET:
					newPosition = pos;
					break;

				case SEEK_END:
					newPosition = getLength()+parentOffset;
					newPosition += pos;
					break;

				case SEEK_CUR:
					newPosition += pos;
					break;
			}
		}
		else
		{
			switch (from)
			{
				case SEEK_SET:
					newPosition = pos;
					break;

				case SEEK_END:
					newPosition = getLength() + pos;
					break;

				case SEEK_CUR:
					newPosition += pos;
					break;
			}
		}

		if (newPosition == -1)
		{
			return (INVALID_SEEK_ERR);
		}

		logicalPosition = newPosition;

	}
	else if (fastFile)
	{
		newPosition = fastFile->seekFast(fastFileHandle,pos,from);
		logicalPosition = newPosition;
	}
	else
	{
		if (parent)
		{
			switch (from)
			{
				case SEEK_SET:
					_lseek(handle,pos+parentOffset,SEEK_SET);
					newPosition = pos;
					break;

				case SEEK_END:
					_lseek(handle,getLength()+parentOffset,SEEK_SET);
					_lseek(handle,pos,SEEK_CUR);
					newPosition = getLength() + pos;
					break;

				case SEEK_CUR:
					_lseek(handle,pos,SEEK_CUR);
					newPosition = logicalPosition + pos;
					break;
			}
		}
		else
		{
			const long target = pos + ((from == SEEK_CUR) ? linePosition : ((from == SEEK_END) ? (long)getLength() : 0));
			if ((linePosition >= 0) && (target >= 0))
				newPosition = linePosition = target;
			else
			{
				syncHandle();
				newPosition = _lseek(handle,pos,from);
			}
		}

		if (newPosition == -1)
		{
			return (INVALID_SEEK_ERR);
		}

		logicalPosition = newPosition;
	}

	return (NO_ERR);
}

//---------------------------------------------------------------------------
long File::read (unsigned long pos, MemoryPtr buffer, long length)
{
	long result = 0;

	if (inRAM && fileImage)
	{
		// bounded by the image, as read(buffer, length) is (remaster a770b3298)
		const unsigned long size = getLength();
		if ((pos >= size) || (length <= 0))
			return(0);
		if (static_cast<unsigned long>(length) > size - pos)
			length = static_cast<long>(size - pos);
		char *readAddress = ((char *)fileImage)+pos;
		memcpy((char *)buffer,readAddress,length);
		return(length);
	}
	else if (fastFile)
	{
		if (logicalPosition != pos)
			fastFile->seekFast(fastFileHandle,pos);

		result = fastFile->readFast(fastFileHandle,buffer,length);
	}
	else
	{
		if (isOpen())
		{
			if (logicalPosition != pos)
				seek(pos);

			result = readFromDisk(buffer,length);
			if (result != length)
				lastError = errno;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
		
	return(result);
}

//---------------------------------------------------------------------------
unsigned char File::readByte (void)
{
	unsigned char value = 0;
	long result = 0;

	if (inRAM && fileImage)
	{
		if (read(reinterpret_cast<MemoryPtr>(&value),sizeof(value)) != static_cast<long>(sizeof(value)))
			value = 0;	// bounded by the image: a value cut by its end reads 0 (remaster a770b3298)
	}
	else if (fastFile)
	{
		result = fastFile->readFast(fastFileHandle,(char *)&value,sizeof(value));
		logicalPosition += sizeof(value);
	}
	else
	{
		if (isOpen())
		{
			result = readFromDisk((&value),sizeof(value));
			logicalPosition += sizeof(value);
			
			if (result != sizeof(value))
				lastError = errno;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}

	return value;
}

//---------------------------------------------------------------------------
short File::readWord (void)
{
	short value = 0;
	long result =0;

	if (inRAM && fileImage)
	{
		if (read(reinterpret_cast<MemoryPtr>(&value),sizeof(value)) != static_cast<long>(sizeof(value)))
			value = 0;	// bounded by the image: a value cut by its end reads 0 (remaster a770b3298)
	}
	else if (fastFile)
	{
		result = fastFile->readFast(fastFileHandle,(char *)&value,sizeof(value));
		logicalPosition += sizeof(value);
	}
	else
	{
		if (isOpen())
		{
			result = readFromDisk((&value),sizeof(value));
			logicalPosition += sizeof(value);
			
			if (result != sizeof(value))
				lastError = errno;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}

	return value;
}

//---------------------------------------------------------------------------
short File::readShort (void)
{
	return (readWord());
}

//---------------------------------------------------------------------------
int File::readInt(void)
{
	int value = 0;
	int result = 0;

	if (inRAM && fileImage)	
	{
		if (read(reinterpret_cast<MemoryPtr>(&value),sizeof(value)) != static_cast<long>(sizeof(value)))
			value = 0;	// bounded by the image: a value cut by its end reads 0 (remaster a770b3298)
	}
	else if (fastFile)
	{
		result = fastFile->readFast(fastFileHandle,(char *)&value,sizeof(value));
		logicalPosition += sizeof(value);
	}
	else
	{
		if (isOpen())
		{
			result = readFromDisk((void*)(&value),sizeof(value));
			logicalPosition += sizeof(value);

			if (result != sizeof(value))
				lastError = errno;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	
	return value;
}

//---------------------------------------------------------------------------
long File::readLong (void)
{
    //gosASSERT(0 && "readLong: Most probably this function should not be called!!!");
    return readInt();
#if 0
	long value = 0;
	unsigned long result = 0;

	if (inRAM && fileImage)	
	{
		read((MemoryPtr)&value,sizeof(value));	// bounded by the image; zero past it
	}
	else if (fastFile)
	{
		result = fastFile->readFast(fastFileHandle,(char *)&value,sizeof(value));
		logicalPosition += sizeof(value);
	}
	else
	{
		if (isOpen())
		{
			result = readFromDisk((void*)(&value),sizeof(value));
			logicalPosition += sizeof(value);

			if (result != sizeof(value))
				lastError = errno;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}

	return value;
#endif
}

bool isNAN(float *pFloat)
{
	/* We're assuming ansi/ieee 754 floating point representation. See http://www.research.microsoft.com/~hollasch/cgindex/coding/ieeefloat.html. */
	BYTE *byteArray = (BYTE *)pFloat;
	if ((0x7f == (0x7f & byteArray[3])) && (0x80 == (0x80 & byteArray[2]))) {
		if (0x80 == (0x80 & byteArray[3])) {
			/* if the mantissa is a 1 followed by all zeros in this case then it is technically
			"Indeterminate" rather than an NaN, but we'll just count it as a NaN here. */
			return true;
		} else {
			return true;
		}
	}
	return false;
}

float File::readFloat( void )
{
	float value = 0;
	unsigned long result = 0;

	if (inRAM && fileImage)	
	{
		if (read(reinterpret_cast<MemoryPtr>(&value),sizeof(value)) != static_cast<long>(sizeof(value)))
			value = 0;	// bounded by the image: a value cut by its end reads 0 (remaster a770b3298)
	}
	else if (fastFile)
	{
		result = fastFile->readFast(fastFileHandle,(char *)&value,sizeof(value));
		logicalPosition += sizeof(value);
	}
	else
	{
		if (isOpen())
		{
			result = readFromDisk((&value),sizeof(value));
			logicalPosition += sizeof(value);

			if (result != sizeof(value))
				lastError = errno;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}

	if (isNAN(&value)) {
		gosASSERT(false);
		value = 1.0/*arbitrary value that seems safe*/;
	}
	return value;
}

//---------------------------------------------------------------------------
long File::readString (MemoryPtr buffer)
{
	long last = 0;

	if (isOpen())
	{
		for(;;)
		{
			byte ch = readByte();

			buffer[last] = ch;

			if (ch)
				++last;
			else
				break;
		}
	}
	else
	{
		lastError = FILE_NOT_OPEN;
	}

	return last;
}

//---------------------------------------------------------------------------
long File::read (MemoryPtr buffer, long length)
{
	long result = 0;
	
	if (inRAM && fileImage)
	{
		// stop at the end: a short or broken file (one wolfman-MC2X model is
		// 25 bytes shorter than its loader reads) must not read past the
		// image; the rest of the buffer is zeroed, as no data
		const unsigned long size = getLength();
		const unsigned long avail = (logicalPosition < size) ? size - logicalPosition : 0;
		if (length < 0)
			length = 0;
		const long count = ((unsigned long)length > avail) ? (long)avail : length;
		if (count > 0)
			memcpy((char *)buffer,(char *)fileImage+logicalPosition,count);
		memset((char *)buffer+count,0,length-count);
		logicalPosition += count;
		return(count);
	}
	else if (fastFile)
	{
		result = fastFile->readFast(fastFileHandle,buffer,length);
		logicalPosition += result;
	}
	else
	{
		if (isOpen())
		{
			result = readFromDisk(buffer,length);
			if (result != length)
				lastError = errno;
			else
				logicalPosition += result;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	
	return result;
}

//---------------------------------------------------------------------------
long File::readRAW (DWORD* &buffer)
{
	long result = 0;
	
	if (fastFile && fastFile->isLZCompressed())
	{
		long lzSizeNeeded = fastFile->lzSizeFast(fastFileHandle);
		buffer = (DWORD*)malloc(lzSizeNeeded);

		result = fastFile->readFastRAW(fastFileHandle,buffer,lzSizeNeeded);
		logicalPosition += result;
	}
	
	return result;
}

//---------------------------------------------------------------------------
long File::readLine (MemoryPtr buffer, long maxLength)
{
	long i = 0;
	
	if (inRAM && fileImage)
	{
		if (isOpen())
		{
			unsigned char *readAddress = (unsigned char *)fileImage+logicalPosition;

            //sebi support linux created files
			while ((i<maxLength) && ((i+logicalPosition) < fileSize()) && readAddress[i]!='\r' && readAddress[i]!='\n' )
				i++;

			memcpy( buffer, readAddress, i );

			buffer[i++]=0;

			logicalPosition+=i;

			if ( logicalPosition > fileSize() )
				return READ_PAST_EOF_ERR;

			// skip the LF of a CRLF, if the file goes on that far: only after
			// a CR that ended the line, or an LF file's empty lines vanish
			// (disk reads keep them; remaster f4114cd19, 8e9de8563)
			if( (i - 1 < maxLength) && logicalPosition < fileSize() && readAddress[i - 1]=='\r' && readAddress[i]=='\n' )
				logicalPosition+=1;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else if (fastFile)
	{
		long bytesread;
		bytesread = fastFile->readFast(fastFileHandle,buffer,maxLength);

		if (maxLength > bytesread)
			maxLength = bytesread;

        //sebi support linux created files
		while ((i<maxLength) && (buffer[i]!='\r') && (buffer[i]!='\n'))
			i++;

        int skipChar = 0;
        // skip next \n;
        if(i<maxLength && buffer[i]=='\r')
            skipChar = 1;

		buffer[i++]=0;
		logicalPosition += i;

		//if( buffer[i]=='\n' )
		//	logicalPosition+=1;
        logicalPosition+=skipChar;

		fastFile->seekFast(fastFileHandle,logicalPosition);
	}
	else
	{
		if (isOpen())
		{
			long bytesread;
			bytesread = readForLine(buffer,maxLength);
			if( maxLength > bytesread )
				maxLength=bytesread;

            //sebi support linux created files
			while( i<maxLength && buffer[i]!='\r' && buffer[i]!='\n')
				i++;

#if 1
            int skipChar = 0;
            // skip next \n;
            if(i<maxLength && buffer[i]=='\r')
                skipChar = 1;
#endif

			buffer[i++]=0;

			logicalPosition+=i;

			//if( buffer[i]=='\n' )
			//	logicalPosition+=1;
#if 1
			logicalPosition+=skipChar;
#endif


			seek(logicalPosition);
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	return i;
}

//---------------------------------------------------------------------------
long File::readLineEx (MemoryPtr buffer, long maxLength)
{
	long i = 0;

	// Callers pass their whole buffer (the ABL scanner's sourceBuffer): keep
	// two bytes for the newline it includes and the terminator.
	if (maxLength <= 1)
		return 0;
	maxLength -= 2;

	if (inRAM && fileImage)
	{
		if (isOpen())
		{
			unsigned char *readAddress = (unsigned char *)fileImage+logicalPosition;

			// Stop at the end of the image too: a last line with no newline
			// read on past it.
			while( i<maxLength && (i+logicalPosition) < fileSize() && readAddress[i]!='\n' )
				i++;

			if ((i+logicalPosition) < fileSize())
				i++;									//Include Newline
			memcpy( buffer, readAddress, i );

			buffer[i++]=0;

			logicalPosition+=(i-1);
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else if (fastFile)
	{
		long bytesread;
		bytesread = fastFile->readFast(fastFileHandle,buffer,maxLength);

		if (maxLength > bytesread)
			maxLength = bytesread;

		while ((i<maxLength) && (buffer[i]!='\n'))
			i++;

		i++;					//Include Newline
		buffer[i++]=0;
		logicalPosition += (i-1);

		fastFile->seekFast(fastFileHandle,logicalPosition);
	}
	else
	{
		if (isOpen())
		{
			long bytesread = readForLine(buffer,maxLength);
			if( maxLength > bytesread )
				maxLength=bytesread;

			while( i<maxLength && buffer[i]!='\n' )
				i++;

			i++;
			buffer[i++]=0;

			logicalPosition+= (i-1);

			seek(logicalPosition);
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	return i;
}

//---------------------------------------------------------------------------
long File::write (unsigned long pos, MemoryPtr buffer, long bytes)
{
	unsigned long result = 0;

	if (parent == NULL)	
	{
		if (isOpen())
		{
			if (logicalPosition != pos)
				seek(pos);

			if ( inRAM )
			{
				if ( logicalPosition + bytes > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, buffer, bytes );
				result = bytes;

			}
			else
			{
				result = _write(handle,buffer,bytes);
				if (result != length)
					lastError = errno;
			}
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}
	
	return(result);
}

//---------------------------------------------------------------------------
long File::writeByte (byte value)
{
	long result = 0;

	if (parent == NULL)
	{
		if (isOpen())	
		{
			if ( inRAM )
			{
				if ( logicalPosition + sizeof(byte) > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, &value, sizeof( byte ) );
				result = sizeof( byte );				
			}
			else
				result = _write(handle,(&value),sizeof(value));
			if (result == sizeof(value))
			{
				logicalPosition += sizeof(value);
				result = NO_ERR;
			}
			else
			{
				result = BAD_WRITE_ERR;
			}
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}
	
	return(result);
}

//---------------------------------------------------------------------------
long File::writeWord (short value)
{
	unsigned long result = 0;
	
	if (parent == NULL)
	{
		if (isOpen())
		{
			if ( inRAM )
			{
				if ( logicalPosition + sizeof( short ) > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, &value, sizeof( short ) );
				result = sizeof( value );				
			}
			else
				result = _write(handle,(&value),sizeof(value));

			if (result == sizeof(value))
			{
				logicalPosition += sizeof(value);
				result = NO_ERR;
			}
			else
			{
				result = BAD_WRITE_ERR;
			}
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}

	return(result);
}

//---------------------------------------------------------------------------
long File::writeShort (short value)
{
	long result = writeWord(value);
	return(result);
}

//---------------------------------------------------------------------------
long File::writeLong (long value)
{
    gosASSERT(0 && "writeLong: Most probably this function should not be called!!!");

	unsigned long result = 0;
	
	if (parent == NULL)
	{
		if (isOpen())
		{
			if ( inRAM )
			{
				if ( logicalPosition + sizeof( value ) > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, &value, sizeof( value ) );
				result = sizeof( value );				
			}
			else
				result = _write(handle,(&value),sizeof(value));

			if (result == sizeof(value))
			{
				logicalPosition += sizeof(value);
				result = NO_ERR;	
			}
			else
			{
				result = BAD_WRITE_ERR;
			}
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}

	return(result);
}

long File::writeInt (int value)
{
	unsigned long result = 0;
	
	if (parent == NULL)
	{
		if (isOpen())
		{
			if ( inRAM )
			{
				if ( logicalPosition + sizeof( value ) > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, &value, sizeof( value ) );
				result = sizeof( value );				
			}
			else
				result = _write(handle,(&value),sizeof(value));

			if (result == sizeof(value))
			{
				logicalPosition += sizeof(value);
				result = NO_ERR;	
			}
			else
			{
				result = BAD_WRITE_ERR;
			}
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}

	return(result);
}

//---------------------------------------------------------------------------
long File::writeFloat (float value)
{
	unsigned long result = 0;

	gosASSERT(!isNAN(&value));
	if (parent == NULL)
	{
		if (isOpen())
		{
			if ( inRAM )
			{
				if ( logicalPosition + sizeof( value ) > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, &value, sizeof( value ) );
				result = sizeof( value );				
			}
			else
				result = _write(handle,(&value),sizeof(float));

			if (result == sizeof(float))
			{
				logicalPosition += sizeof(float);
				result = NO_ERR;	
			}
			else
			{
				result = BAD_WRITE_ERR;
			}
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}

	return(result);
}

//---------------------------------------------------------------------------

long File::writeString (const char *buffer)
{
	long result = -1;
	
	if (parent == NULL)
	{
		if (isOpen())
		{
			const char *ch = buffer;

			for(; *ch; ++ch)
				writeByte((byte)* ch);
			
			return ch - buffer;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}
	
	return(result);
}

//---------------------------------------------------------------------------
long File::writeLine (char *buffer)
{
	long result = -1;
	
	if (parent == NULL)
	{
		if (isOpen())
		{
			char *ch = buffer;

			for(; *ch; ++ch)
				writeByte((byte)* ch);

			writeByte('\r');
			writeByte('\n');
			
			return ch - buffer;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}
	
	return(result);
}

//---------------------------------------------------------------------------
long File::write(MemoryPtr buffer, size_t bytes)
{
	long result = 0;
	
	if (parent == NULL)
	{
		if (isOpen())
		{
			if ( inRAM )
			{
				if ( logicalPosition + bytes > physicalLength )
					return BAD_WRITE_ERR;
				memcpy( fileImage + logicalPosition, buffer, bytes );
				result = bytes;
			}
			else
			{
				result = _write(handle,buffer,bytes);
				if (result != bytes)
				{
					lastError = errno;
					return result;
				}
			}

			logicalPosition += result;
		}
		else
		{
			lastError = FILE_NOT_OPEN;
		}
	}
	else
	{
		lastError = CANT_WRITE_TO_CHILD;
	}
	
	return result;
}

//---------------------------------------------------------------------------
bool File::isOpen (void)
{
	return ((handle != CLOSED_HANDLE_VALUE && handle != -1) || (fileImage != NULL));
}

//---------------------------------------------------------------------------
MemoryPtr File::getMemoryView (void)
{
	// A memory file or an FST entry (read whole into RAM on open): not a
	// disk file or a child image
	if (inRAM && fileImage && (parent == NULL) &&
		((handle == CLOSED_HANDLE_VALUE) || (handle == -1)))
		return(fileImage + logicalPosition);
	return(NULL);
}

//---------------------------------------------------------------------------
char* File::getFilename (void)
{
	return (fileName);
}

//---------------------------------------------------------------------------
time_t File::getFileMTime (void)
{
	time_t mTime = 0;	// was returned uninitialised when the file is not open

	if (isOpen())
	{
		struct _stat st;
		_fstat(handle,&st);
		mTime = st.st_mtime;

		//Time\Date Stamp is WAY out of line.
		// Return January 1, 1970
		if (mTime == -1)
			mTime = 0;
	}

	return mTime;
}

//---------------------------------------------------------------------------
unsigned long File::getLength (void)
{
	if (fastFile && (length == 0))
	{
		length = fastFile->sizeFast(fastFileHandle);
	}
	else if ((length == 0) && (parent || inRAM))
	{
		length = physicalLength;
	}
	else if (isOpen() && ((length == 0) || ((fileMode > READ) && !inRAM)))
	{
		/* _fstat() was being used to get the length of the file, but it was wrong. It was
		   not giving the *logical* size, which is what we want. */
		length = _filelength(handle);
	}

	return length;
}

//---------------------------------------------------------------------------
unsigned long File::fileSize (void)
{
	return getLength();
}

//---------------------------------------------------------------------------
unsigned long File::getNumLines (void)
{
	unsigned long currentPos = logicalPosition;
	unsigned long numLines = 0;

	seek(0);
	for (unsigned long i=0;i<getLength();i++)
	{
		unsigned char check1 = readByte();
		if (check1 == '\n')
			numLines++;
	}	
	
	seek(currentPos);

	return numLines;
}

//---------------------------------------------------------------------------
void File::seekEnd (void)
{
	seek(0,SEEK_END);
}

//---------------------------------------------------------------------------
void File::skip (long bytesToSkip)
{
	if (bytesToSkip)
	{
		seek(logicalPosition+bytesToSkip);
	}
}
//---------------------------------------------------------------------------

