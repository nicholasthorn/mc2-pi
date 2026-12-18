#include "platform_crashdump.h"

#ifdef PLATFORM_WINDOWS

#include <windows.h>
#include <dbghelp.h>

#include <cstdio>

namespace {

using WriteDumpFn = BOOL (WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
        PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

WriteDumpFn g_write_dump = nullptr;
char g_path[MAX_PATH] = "";

}

bool platform_crashdump_prepare(std::string_view path)
{
    if(path.size() >= sizeof(g_path))
        return false;
    snprintf(g_path, sizeof(g_path), "%.*s", static_cast<int>(path.size()), path.data());
    if(HMODULE dbghelp = LoadLibraryA("dbghelp.dll"))
        g_write_dump = reinterpret_cast<WriteDumpFn>(reinterpret_cast<void*>(GetProcAddress(dbghelp, "MiniDumpWriteDump")));
    return g_write_dump != nullptr;
}

bool platform_crashdump_write(void* exceptionPointers)
{
    if(!g_write_dump || !g_path[0])
        return false;
    HANDLE file = CreateFileA(g_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(file == INVALID_HANDLE_VALUE)
        return false;
    MINIDUMP_EXCEPTION_INFORMATION exception = {};
    exception.ThreadId = GetCurrentThreadId();
    exception.ExceptionPointers = static_cast<EXCEPTION_POINTERS*>(exceptionPointers);
    exception.ClientPointers = FALSE;
    // the threads' stacks and the memory they point at: a few MB
    const MINIDUMP_TYPE type = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory |
            MiniDumpScanMemory | MiniDumpWithThreadInfo);
    const bool written = g_write_dump(GetCurrentProcess(), GetCurrentProcessId(), file, type, &exception, nullptr,
            nullptr) != FALSE;
    CloseHandle(file);
    return written;
}

const char* platform_crashdump_path()
{
    return g_path;
}

#else

bool platform_crashdump_prepare(std::string_view)
{
    return false;
}

bool platform_crashdump_write(void*)
{
    return false;
}

const char* platform_crashdump_path()
{
    return "";
}

#endif
