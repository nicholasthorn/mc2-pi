#include "platform_filestamp.h"

#include <cstdint>

#ifdef PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace {

// times: whatever the system counts in, as long as it is the same every time
std::string stampOf(int64_t size, int64_t written, int64_t changed)
{
    return std::to_string(size) + ' ' + std::to_string(written) + ' ' + std::to_string(changed);
}

#ifndef PLATFORM_WINDOWS
int64_t nanoseconds(const timespec& time)
{
    return static_cast<int64_t>(time.tv_sec) * 1000000000 + time.tv_nsec;
}
#endif

}

std::string gos_FileStamp(const std::filesystem::path& path)
{
#ifdef PLATFORM_WINDOWS
    // stat's st_ctime is when the file was created there
    const HANDLE file = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};
    FILE_BASIC_INFO times = {};
    FILE_STANDARD_INFO size = {};
    const bool read = GetFileInformationByHandleEx(file, FileBasicInfo, &times, sizeof(times)) &&
                      GetFileInformationByHandleEx(file, FileStandardInfo, &size, sizeof(size));
    CloseHandle(file);
    if (!read || size.Directory)
        return {};
    return stampOf(size.EndOfFile.QuadPart, times.LastWriteTime.QuadPart, times.ChangeTime.QuadPart);
#else
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || (st.st_mode & S_IFMT) != S_IFREG)
        return {};
#ifdef __APPLE__
    return stampOf(st.st_size, nanoseconds(st.st_mtimespec), nanoseconds(st.st_ctimespec));
#else
    return stampOf(st.st_size, nanoseconds(st.st_mtim), nanoseconds(st.st_ctim));
#endif
#endif
}
