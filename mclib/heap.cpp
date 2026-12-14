//---------------------------------------------------------------------------
//
// Heap.cpp -- This file contains the definition for the Base HEAP
//		 			Manager Class.  The Base HEAP manager creates,
//		 			manages and destroys block of memory using Win32
//		 			Virtual memory calls.h
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//---------------------------------------------------------------------------
// Include Files
#ifndef HEAP_H
#include"heap.h"
#endif

#include"platform_windows.h"

#include<gameos.hpp>


#include <cstdint> // uintptr_t
#include <cstdlib> // malloc, calloc, free

//---------------------------------------------------------------------------
// Class HeapManager Member Functions
HeapManager::~HeapManager (void)
{
	destroy();
}
		
//---------------------------------------------------------------------------
void HeapManager::destroy (void)
{
	// The block from commitHeap; the old VirtualFree(MEM_RELEASE) freed it here too.
	std::free(heap);

	init();
}
		
//---------------------------------------------------------------------------
HeapManager::HeapManager (void)
{
	init();
}
		
//---------------------------------------------------------------------------
void HeapManager::init (void)
{
	heap = NULL;
	memReserved = FALSE;
	totalSize = 0;
	committedSize = 0;
	nxt = NULL;
	whoMadeMe = 0;
}
		
//---------------------------------------------------------------------------
HeapManager::operator MemoryPtr (void)
{
	return getHeapPtr();
}
		
//---------------------------------------------------------------------------
MemoryPtr HeapManager::getHeapPtr (void)
{
	if (memReserved && totalSize && committedSize && heap)
		return heap;

	return NULL;
}

//---------------------------------------------------------------------------
// One zero-filled block from the C runtime (heap slice 3, HEAP-TO-CRT.md).
// The users (MapData, the vertex and shape managers, craters, the bit flags)
// take it whole and carve it themselves. createHeap only records the size,
// as the old address-space reservation did; commitHeap allocates it, zeroed
// as committed pages were, at its exact size.
long HeapManager::createHeap (unsigned long memSize)
{
	if (memSize == 0)
		return COULDNT_CREATE;

	memReserved = TRUE;
	totalSize = memSize;
	return NO_ERR;
}

//---------------------------------------------------------------------------
long HeapManager::commitHeap (unsigned long commitSize)
{
	if (commitSize == 0)
		commitSize = totalSize;
	
	if (commitSize > totalSize)
		return ALLOC_TOO_BIG;

	if (commitSize < totalSize)
		return COULDNT_COMMIT;

	// Nothing reserved (createHeap(0) failed) or already committed: as the
	// old code, with no memory left to commit.
	if (!memReserved || committedSize)
		return OUT_OF_MEMORY;

	heap = static_cast<MemoryPtr>(std::calloc(1, totalSize));
	if (!heap)
		return COULDNT_COMMIT;

	committedSize = totalSize;

	// Who called this, for owner(). GCC/Clang only; MSVC has no portable form.
#ifndef PLATFORM_WINDOWS
	whoMadeMe = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
#endif

	return NO_ERR;
}


//---------------------------------------------------------------------------
//
// Edit Log
//
//---------------------------------------------------------------------------

