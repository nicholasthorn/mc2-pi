// gosFileStream's open modes, as GameOS/include/toolos.hpp describes them.
#include "doctest.h"

#include "gameos.hpp"
#include "toolos.hpp"
#include "fileio.hpp"

#include <cstdio>
#include <string>

namespace {

constexpr const char* kFile = "gos_file_stream_test.tmp";

void put(gosEnum_FileWriteStatus how, const std::string& text)
{
    gosFileStream stream(kFile, how);
    CHECK(stream.Write(text.data(), static_cast<DWORD>(text.size())) == text.size());
}

std::string contents()
{
    std::string out;
    if (FILE* f = std::fopen(kFile, "rb")) {
        for (int c = std::fgetc(f); c != EOF; c = std::fgetc(f))
            out.push_back(static_cast<char>(c));
        std::fclose(f);
    }
    return out;
}

}  // namespace

TEST_SUITE_BEGIN("GosFileStream");

TEST_CASE("READWRITE makes the file, and clears one that exists") {
    std::remove(kFile);
    put(READWRITE, "a longer first text");
    CHECK(contents() == "a longer first text");
    put(READWRITE, "short");
    CHECK(contents() == "short");
    std::remove(kFile);
}

TEST_CASE("READWRITE and APPEND can read back what they wrote") {
    for (const gosEnum_FileWriteStatus how : {READWRITE, APPEND}) {
        std::remove(kFile);
        gosFileStream stream(kFile, how);
        CHECK(stream.Write("text", 4) == 4);
        stream.Seek(0, FROMSTART);
        char back[4] = {};
        CHECK(stream.Read(back, 4) == 4);
        CHECK(std::string(back, 4) == "text");
    }
    std::remove(kFile);
}

TEST_CASE("APPEND keeps what is there") {
    std::remove(kFile);
    put(APPEND, "one ");
    put(APPEND, "two");
    CHECK(contents() == "one two");
    std::remove(kFile);
}

TEST_SUITE_END();
