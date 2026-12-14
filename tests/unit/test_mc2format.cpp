// Tests for mclib/mc2format.h, the std::format-shaped formatter used where <format> is missing.
// Literal expectations run everywhere; where the standard library has <format>, every case is also
// compared with std::vformat, which is the specification the shim follows.
#include "doctest.h"

#include "mclib/mc2format.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <ostream>    // doctest streams the string_view messages (MSVC needs it named)
#include <string>

#if __has_include(<version>)
#include <version>
#endif
#if defined(__cpp_lib_format)
#include <format>
#define MC2_TEST_HAS_STD_FORMAT 1
#endif

namespace {

template <class T>
std::string run(std::string_view f, const T& v) {
    std::string out;
    const auto store = mc2::fmt::makeArgs(v);
    CHECK_MESSAGE(mc2::fmt::vformat_to(out, f, store.list()), f);
    return out;
}

template <class T>
void same(std::string_view f, const T& v, std::string_view expect) {
    CHECK_MESSAGE(run(f, v) == expect, f);
#ifdef MC2_TEST_HAS_STD_FORMAT
    CHECK_MESSAGE(run(f, v) == std::vformat(f, std::make_format_args(v)), f);
#endif
}

}  // namespace

TEST_SUITE("mc2format") {

TEST_CASE("literal text and escapes") {
    CHECK(mc2::fmt::format("plain") == "plain");
    CHECK(mc2::fmt::format("{{}} {{x}}") == "{} {x}");
    CHECK(mc2::fmt::format("a{}b{}c", 1, "two") == "a1btwoc");
}

TEST_CASE("integers") {
    same("{}", 0, "0");
    same("{}", -42, "-42");
    same("{}", 42L, "42");
    same("{}", std::numeric_limits<int64_t>::min(), "-9223372036854775808");
    same("{}", std::numeric_limits<uint64_t>::max(), "18446744073709551615");
    same("{:x}", 255, "ff");
    same("{:X}", 255, "FF");
    same("{:#x}", 255, "0xff");
    same("{:#X}", 255, "0XFF");
    same("{:08x}", 0xbeefu, "0000beef");
    same("{:b}", 5, "101");
    same("{:c}", 65, "A");
    same("{:>3c}", 66u, "  B");
    same("{:#b}", 5, "0b101");
    same("{:o}", 8, "10");
    same("{:#o}", 8, "010");
    same("{:#o}", 0, "0");
    same("{:5}", 42, "   42");
    same("{:<5}", 42, "42   ");
    same("{:^5}", 42, " 42  ");
    same("{:*>6}", -7, "****-7");
    same("{:05}", -7, "-0007");
    same("{:+}", 7, "+7");
    same("{: }", 7, " 7");
    same("{:+05}", 7, "+0007");
    same("{:#010x}", 255, "0x000000ff");
    same("{:<05}", 7, "7    ");   // an explicit alignment wins over '0'
    same("{}", static_cast<signed char>(-3), "-3");
    same("{}", static_cast<unsigned char>(200), "200");
}

TEST_CASE("char and bool") {
    same("{}", 'A', "A");
    same("{:3}", 'A', "A  ");
    same("{:>3}", 'A', "  A");
    same("{:d}", 'A', "65");
    same("{:x}", 'A', "41");
    same("{}", true, "true");
    same("{}", false, "false");
    same("{:6}", true, "true  ");
    same("{:d}", true, "1");
}

TEST_CASE("floating point as printf's %f, %e, %g") {
    same("{:.0f}", 2.5, "2");        // round half to even, on the exact binary value, as printf
    same("{:.0f}", 3.5, "4");
    same("{:.0f}", -0.2, "-0");
    same("{:.2f}", 0.125, "0.12");
    same("{:.1f}", 59.94, "59.9");
    same("{:f}", 1.0, "1.000000");
    same("{:.3e}", 12345.678, "1.235e+04");
    same("{:E}", 0.5, "5.000000E-01");
    same("{:g}", 0.0001, "0.0001");
    same("{:g}", 1e-5, "1e-05");
    same("{:G}", 1e20, "1E+20");
    same("{:8.2f}", 3.14159, "    3.14");
    same("{:<8.2f}", 3.14159, "3.14    ");
    same("{:08.2f}", -3.14159, "-0003.14");
    same("{:+.1f}", 2.0, "+2.0");
    same("{:.2f}", 3.14159f, "3.14");
    // The same numbers through snprintf: the smoke markers depend on this byte for byte.
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.0f %.2f %.1f", 1234.5, 0.005, 99.95);
    CHECK(mc2::fmt::format("{:.0f} {:.2f} {:.1f}", 1234.5, 0.005, 99.95) == buf);
}

TEST_CASE("floating point default and special values") {
    same("{}", 0.1, "0.1");
    same("{}", 1.0, "1");
    same("{}", 1e100, "1e+100");
    same("{}", -0.0, "-0");
    same("{:.3}", 3.14159, "3.14");
    same("{:a}", 1.0, "1p+0");
    same("{:A}", 3.0, "1.8P+1");
    same("{}", std::numeric_limits<double>::infinity(), "inf");
    same("{}", -std::numeric_limits<double>::infinity(), "-inf");
    same("{:F}", std::numeric_limits<double>::infinity(), "INF");
    same("{}", std::numeric_limits<double>::quiet_NaN(), "nan");
    same("{:06}", std::numeric_limits<double>::infinity(), "   inf");   // '0' does not pad inf
}

TEST_CASE("strings") {
    const char* cs = "mech";
    char arr[16] = "atlas";
    std::string s = "madcat";
    std::string_view sv = "owens";
    same("{}", cs, "mech");
    same("{}", s, "madcat");
    same("{}", sv, "owens");
    same("{:8}", sv, "owens   ");
    same("{:>8}", sv, "   owens");
    same("{:^9}", sv, "  owens  ");
    same("{:.3}", sv, "owe");
    same("{:-^7.2}", sv, "--ow---");
    same("{:s}", s, "madcat");
    CHECK(mc2::fmt::format("{}", arr) == "atlas");   // a char array prints up to its NUL
    const char* none = nullptr;
    CHECK(mc2::fmt::format("[{}]", none) == "[(null)]");
}

TEST_CASE("pointers") {
    same("{}", static_cast<const void*>(nullptr), "0x0");
    const void* p = reinterpret_cast<const void*>(static_cast<uintptr_t>(0x1234abcd));
    same("{}", p, "0x1234abcd");
    same("{:>12}", p, "  0x1234abcd");
    CHECK(mc2::fmt::format("{}", nullptr) == "0x0");
}

TEST_CASE("runtime format strings: errors are reported, not thrown") {
    std::string out;
    const auto one = mc2::fmt::makeArgs(1);
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{} {}", one.list()));   // too few arguments
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "x", one.list()));       // too many
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{", one.list()));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "}", one.list()));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{0}", one.list()));     // manual indexing is not supported
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:.2}", one.list()));   // no precision for integers
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:s}", one.list()));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:{}}", one.list()));   // no nested width
    const auto str = mc2::fmt::makeArgs("x");
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:+}", str.list()));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:d}", str.list()));
    const auto dbl = mc2::fmt::makeArgs(1.0);
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:x}", dbl.list()));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:.5000f}", dbl.list()));
    out.clear();
    CHECK(mc2::fmt::vformat_to(out, "{:.700f}", dbl.list()));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:.701f}", dbl.list()));   // above what formatDouble holds
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:+c}", one.list()));       // no sign on a character
    const auto ptr = mc2::fmt::makeArgs(static_cast<const void*>(nullptr));
    out.clear();
    CHECK_FALSE(mc2::fmt::vformat_to(out, "{:08}", ptr.list()));       // C++20 has no '0' for pointers
}

TEST_CASE("the compile-time check agrees with the runtime one") {
    // detail::walk is what the consteval constructor runs: spot-check that it accepts and rejects
    // the same strings as above when given the argument kinds.
    static constexpr mc2::fmt::ArgKind intOnly[] = {mc2::fmt::ArgKind::Int};
    auto ok = [&](std::string_view f) {
        return mc2::fmt::detail::walk(f, intOnly, [](std::string_view) {},
                                      [](size_t, const mc2::fmt::Spec&) { return true; });
    };
    CHECK(ok("{}"));
    CHECK(ok("{:08x}"));
    CHECK_FALSE(ok("{:.2f}"));
    CHECK_FALSE(ok("{} {}"));
    static_assert(mc2::fmt::detail::walk("{:>5}", intOnly, [](std::string_view) {},
                                         [](size_t, const mc2::fmt::Spec&) { return true; }));
}

TEST_CASE("to_buf and print") {
    char small[6];
    CHECK(mc2::fmt::to_buf(small, "{}-{}", 1234, 5678) == 9);   // the full length, as snprintf
    CHECK(std::string(small) == "1234-");
    char big[32];
    CHECK(mc2::fmt::to_buf(big, "{:.1f}", 2.25) == 3);
    CHECK(std::string(big) == "2.2");
    CHECK(mc2::fmt::to_buf_n(big, 0, "{}", 7) == 1);
    CHECK(std::string(mc2::fmt::safe(static_cast<const char*>(nullptr))) == "(null)");
    CHECK(mc2::fmt::as_i32(static_cast<int64_t>(5)) == 5);

    const char* name = "test_mc2format_print.tmp";
    std::FILE* f = std::fopen(name, "w+b");
    REQUIRE(f);
    CHECK(mc2::fmt::print(f, "[TAG] {} {:.2f}\n", "x", 1.5) == 13);
    std::rewind(f);
    char back[32] = {};
    CHECK(std::fread(back, 1, sizeof(back) - 1, f) == 13);
    std::fclose(f);
    std::remove(name);
    CHECK(std::string(back) == "[TAG] x 1.50\n");
}

}  // TEST_SUITE
