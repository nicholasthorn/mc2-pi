#include "platform_crashdump.h"

#ifdef PLATFORM_WINDOWS

#include <windows.h>
#include <dbghelp.h>

#include <cstdio>
#include <string>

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

// Every thread's stack and the memory they point at (a few MB), with the
// exception when there is one.
static bool write_dump(const char* path, void* exceptionPointers)
{
    if(!g_write_dump || !path[0])
        return false;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(file == INVALID_HANDLE_VALUE)
        return false;
    MINIDUMP_EXCEPTION_INFORMATION exception = {};
    exception.ThreadId = GetCurrentThreadId();
    exception.ExceptionPointers = static_cast<EXCEPTION_POINTERS*>(exceptionPointers);
    exception.ClientPointers = FALSE;
    const MINIDUMP_TYPE type = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory |
            MiniDumpScanMemory | MiniDumpWithThreadInfo);
    const bool written = g_write_dump(GetCurrentProcess(), GetCurrentProcessId(), file, type,
            exceptionPointers ? &exception : nullptr, nullptr, nullptr) != FALSE;
    CloseHandle(file);
    return written;
}

bool platform_crashdump_write(void* exceptionPointers)
{
    return write_dump(g_path, exceptionPointers);
}

bool platform_crashdump_stall(std::string_view path)
{
    return write_dump(std::string(path).c_str(), nullptr);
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

bool platform_crashdump_stall(std::string_view)
{
    return false;
}

const char* platform_crashdump_path()
{
    return "";
}

#endif
