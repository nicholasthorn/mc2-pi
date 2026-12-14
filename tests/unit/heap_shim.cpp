// tests/unit/heap_shim.cpp
//
// HeapManager + GameOS-global shim so REAL engine TUs (mclib/file.cpp,
// inifile.cpp, packet.cpp, ffile.cpp, ...) link into mc2_tests WITHOUT
// mclib/heap.cpp and WITHOUT the GameOS runtime. Ported from
// mc2-opengl-remastered tests/unit.
//
// Why not link heap.cpp? It pulls in the GameOS heap and debugging runtime.
//
// Why is this legitimate? The engine allocates with malloc / free (the named
// heaps are gone, HEAP-TO-CRT.md); only HeapManager is left in heap.h, and
// this TU supplies its symbols as bookkeeping.
// heap.cpp is deliberately NOT in the target, so there is exactly one
// definition of each symbol (no ODR violation). Game behavior is untouched:
// this file is linked ONLY by tests/unit/mc2_tests.
//
// Rules for extending:
//   * Only define symbols the linker actually demands.
//   * Never add engine-behavior logic here; if a TU needs real behavior,
//     link the real TU instead.

#include "heap.h"
#include "ffile.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

//---------------------------------------------------------------------------
// HeapManager -- bookkeeping only; no VirtualAlloc, no committed region.
//---------------------------------------------------------------------------
HeapManager::HeapManager (void)
{
	init();
}

HeapManager::~HeapManager (void)
{
	destroy();
}

void HeapManager::init (void)
{
	heap = NULL;
	memReserved = false;
	totalSize = 0;
	committedSize = 0;
}

void HeapManager::destroy (void)
{
	heap = NULL;
	memReserved = false;
	totalSize = 0;
	committedSize = 0;
}

long HeapManager::createHeap (unsigned long memSize)
{
	totalSize = memSize;
	return NO_ERR;
}

long HeapManager::commitHeap (unsigned long commitSize)
{
	committedSize = commitSize ? commitSize : totalSize;
	return NO_ERR;
}

MemoryPtr HeapManager::getHeapPtr (void)
{
	return heap;
}

HeapManager::operator MemoryPtr (void)
{
	return heap;
}

//---------------------------------------------------------------------------
// Globals the file stack expects the engine to own.
//---------------------------------------------------------------------------

// Environment: file.cpp reads Environment.checkCDForFiles on the FST-miss
// path. Zero-initialized => no CD probing, exactly what tests want.
// (Engine definition lives in GameOS/gameos/gameos.cpp, which drags the
// whole platform layer -- stubbed instead.)
gosEnvironment Environment = {};

// Set by the fuzz harnesses (fuzz/fuzz_support.cpp): a STOP or fatal exit
// is how the game turns down bad data, so there it is a rejected input, not
// a crash. The hook does not return (it throws). NULL everywhere else.
void (*mc2TestStopHook) (const char *message) = NULL;

// STOP()/Fatal()/Assert() funnel (engine definition: gameos_debugging.cpp).
// In tests a STOP is an unconditional hard failure: print and abort so the
// test runner reports the crash instead of corrupting silently.
int __cdecl InternalFunctionStop (const char *Message, ...)
{
	char text[512];
	va_list args;
	va_start(args, Message);
	vsnprintf(text, sizeof(text), Message, args);
	va_end(args);
	if (mc2TestStopHook)
		mc2TestStopHook(text);
	fprintf(stderr, "\n[mc2_tests heap_shim] STOP: %s\n", text);
	fflush(stderr);
	abort();
}

int __cdecl InternalFunctionStop (const char *Message, const char *value)
{
	if (mc2TestStopHook)
		mc2TestStopHook(Message);
	fprintf(stderr, "\n[mc2_tests heap_shim] STOP: %s %s\n", Message, value);
	fflush(stderr);
	abort();
}

// Fatal() funnel (engine definition: gameos_debugging.cpp).
void __cdecl gos_FatalExit (const char *message)
{
	if (mc2TestStopHook)
		mc2TestStopHook(message ? message : "");
	fprintf(stderr, "\n[mc2_tests heap_shim] FATAL: %s\n", message ? message : "");
	fflush(stderr);
	abort();
}

// PAUSE() funnel (inifile.cpp) -- non-fatal in the engine (dialog + continue);
// in tests just log and keep going. Returning 0 skips ENTER_DEBUGGER.
int __cdecl InternalFunctionPause (const char *Message, ...)
{
	// a fuzz target PAUSEs on most inputs; printing each slows it to a crawl
	if (mc2TestStopHook)
		return 0;
	fprintf(stderr, "\n[mc2_tests heap_shim] PAUSE: ");
	va_list args;
	va_start(args, Message);
	vfprintf(stderr, Message, args);
	va_end(args);
	fprintf(stderr, "\n");
	fflush(stderr);
	return 0;
}

// Window-mode flips: File::open's CD-missing dialog path and ffile.cpp flip
// the display mode before/after showing a message box. No display in tests.
void EnterWindowMode (void) {}
void EnterFullScreenMode (void) {}
void ExitGameOS (void) {}

// FST archive registry (ffile.h). Every executable defines these itself
// (code/mechcmd2.cpp, data_tools/*.cpp); the tests are one more.
FastFile **fastFiles = NULL;
long numFastFiles = 0;
long maxFastFiles = 0;

// GameOS heap stack (Stuff and gosFX push their heap around allocations).
// Tests allocate from the CRT, so the stack only has to balance.
void __stdcall gos_PushCurrentHeap (HGOSHEAP) {}
void __stdcall gos_PopCurrentHeap (void) {}
HGOSHEAP __stdcall gos_GetCurrentHeap (void) { return NULL; }

// gosFX's heap handle, set by gosFX::InitializeClasses (gosfx.cpp, not linked)
namespace gosFX { HGOSHEAP Heap = NULL; }

// Named heaps (Stuff::MemoryBlock creates one per pool). Tests allocate from
// the CRT; new(heap) T[] is an array new, as in GameOS/gameos/gameos.cpp.
HGOSHEAP ParentClientHeap = NULL;
HGOSHEAP __stdcall gos_CreateMemoryHeap (const char*, DWORD, HGOSHEAP) { return NULL; }
void* __cdecl operator new[] (size_t size, HGOSHEAP) { return ::operator new[](size); }

// Statistics and debugger menu registration (stuff.cpp, the Stuff matrix and
// rotation class init, gosFX, MLR): no debugger in tests.
void __stdcall AddStatistic (const char*, const char*, gosType, void*, DWORD) {}
void __stdcall AddDebuggerMenuItem (const char*, bool (__stdcall*)(), void (__stdcall*)(),
	bool (__stdcall*)(), DWORD (__stdcall*)(const char*, DWORD)) {}

// Resource strings (mclib/utilities.h cLoadString): no resource library is
// loaded in the tests, so every id reads as an empty string.
HSTRRES gosResourceHandle = nullptr;
const char* __stdcall gos_GetResourceString (HSTRRES, DWORD) { return ""; }

// Game globals code/logisticsmissioninfo.cpp reads (the game executable
// defines them in code/mechcmd2.cpp and code/multplyr.cpp).
char missionName[1024] = {};
class MultiPlayer;
MultiPlayer* MPlayer = nullptr;
