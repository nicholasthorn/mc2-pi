//---------------------------------------------------------------------------
//
// Heap.h -- This file contains the definition for the Base HEAP
//		 			Manager Class.  The Base HEAP manager creates,
//					manages and destroys block of memory using Win32
//					virtual memory calls.
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef HEAP_H
#define HEAP_H

// Only HeapManager is left: one zero-filled calloc block that MapData, the
// vertex and shape pools, craters and the bit flags carve themselves. The
// named heaps (UserHeap) and HeapList are gone; the engine allocates with
// malloc / free (planning/future-features/HEAP-TO-CRT.md).


//---------------------------------------------------------------------------
// Include Files
#ifndef DSTD_H
#include"dstd.h"
#endif

#ifndef DHEAP_H
#include"dheap.h"
#endif

#include<memory.h>

#include"gameos.hpp"
//---------------------------------------------------------------------------
// Macro Definitions
#ifndef NO_ERR
#define NO_ERR	0
#endif

#define OUT_OF_MEMORY	0xBADD0001
#define ALLOC_TOO_BIG	0xBADD0007
#define COULDNT_COMMIT	0xBADD0008
#define COULDNT_CREATE	0xBADD0009

#ifdef _DEBUG
#define allocatedBlockSize 12
#else
#define allocatedBlockSize 8
#endif

//---------------------------------------------------------------------------
// Class Definitions
class HeapManager
{
	//Data Members
	//-------------
	protected:

		MemoryPtr				heap;
		bool					memReserved;
		unsigned long   		totalSize;
		unsigned long   		committedSize;

//		BOOL	VMQuery (PVOID pvAddress, PVMQUERY pVMQ);
//		LPCTSTR GetMemStorageText (DWORD dwStorage);
//		LPTSTR	GetProtectText (DWORD dwProtect, LPTSTR szBuf, BOOL fShowFlags);
//		void	ConstructRgnInfoLine (PVMQUERY pVMQ, LPTSTR szLine, int nMaxLen);
//		void	ConstructBlkInfoLine (PVMQUERY pVMQ, LPTSTR szLine, int nMaxLen);

	//Member Functions
	//-----------------
	public:

		void init (void);
		HeapManager (void);
		
		void destroy (void);
		virtual ~HeapManager (void);

		long createHeap (unsigned long memSize);
		long commitHeap (unsigned long commitSize = 0);
		
		MemoryPtr getHeapPtr (void);
		operator MemoryPtr (void);

		unsigned long tSize (void)
		{
			return committedSize;
		}

};

//---------------------------------------------------------------------------
#endif

//---------------------------------------------------------------------------
//
// Edit Log
//
//---------------------------------------------------------------------------

