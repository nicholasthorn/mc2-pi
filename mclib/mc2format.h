// mc2format.h -- std::format-shaped formatting without <format>.
//
// WHAT: mc2::fmt::format / format_to / to_buf / print take a "{}" format string checked at compile time,
// as std::format does, and produce what std::format produces for the subset below. The names and the
// call shape are those of mc2-vulkan-remastered's mclib/mc2format.h, so its logging (mc2log.h) and
// formatting call sites port across unchanged.
// WHY not std::format: Raspberry Pi OS Bookworm's GCC 12 has no <format> (GCC 13 has). Why not {fmt}: a
// new dependency on every platform (apt, Windows 3rdparty.zip, Android, the Pi) for a few hundred lines.
// When every compiler we ship with has <format>, this header becomes a thin wrapper over it and the call
// sites stay as they are; tests/unit/test_mc2format.cpp compares the two wherever <format> exists.
//
// Supported: automatic indexing only ("{}", not "{0}"); "{{" and "}}"; and the standard spec
//     [[fill]align][sign]['#']['0'][width]['.' precision][type]
// with literal width and precision (no nested "{}"; precision at most 700). Argument kinds and their types:
//     integers (not bool, not char)  none c d x X o b B          '#' adds 0x / 0X / 0b / 0B / 0
//     char                           none c, or an integer type (as unsigned char)
//     bool                           none s, or an integer type
//     float, double, long double     none f F e E g G a A       ('#' not supported)
//     strings (const char*, char[N], std::string, std::string_view)   none s, precision truncates
//     const void*, void*, nullptr    none p
// A null const char* prints "(null)", as glibc's printf does (std::format leaves it undefined).
// Anything else (enums, other pointers, user types) does not compile: convert it at the call site.
//
// HEADER-ONLY: mclib is linked by standalone tools that do not link GameOS.
#pragma once

#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>

namespace mc2::fmt {

// ---- arguments -------------------------------------------------------------------------------------

enum class ArgKind : uint8_t { None, Int, UInt, Double, Str, Char, Bool, Ptr };

template <class T>
consteval ArgKind kindOf() {
    using U = std::remove_cvref_t<T>;
    if constexpr (std::same_as<U, bool>) return ArgKind::Bool;
    else if constexpr (std::same_as<U, char>) return ArgKind::Char;
    else if constexpr (std::signed_integral<U>) return ArgKind::Int;
    else if constexpr (std::unsigned_integral<U>) return ArgKind::UInt;
    else if constexpr (std::floating_point<U>) return ArgKind::Double;
    else if constexpr (std::same_as<U, std::nullptr_t> || std::same_as<U, void*> || std::same_as<U, const void*>)
        return ArgKind::Ptr;
    else if constexpr (std::convertible_to<const U&, std::string_view>) return ArgKind::Str;
    else return ArgKind::None;
}

// One argument, by value (strings by view: they live on the caller's stack for the call).
using Arg = std::variant<long long, unsigned long long, double, std::string_view, char, bool, const void*>;

template <class T>
Arg makeArg(const T& v) noexcept {
    constexpr ArgKind k = kindOf<T>();
    static_assert(k != ArgKind::None,
                  "mc2::fmt: unsupported argument type (convert enums and pointers at the call site)");
    if constexpr (k == ArgKind::Int) return Arg(std::in_place_type<long long>, v);
    else if constexpr (k == ArgKind::UInt) return Arg(std::in_place_type<unsigned long long>, v);
    else if constexpr (k == ArgKind::Double) return Arg(std::in_place_type<double>, v);
    else if constexpr (k == ArgKind::Char) return Arg(std::in_place_type<char>, v);
    else if constexpr (k == ArgKind::Bool) return Arg(std::in_place_type<bool>, v);
    else if constexpr (k == ArgKind::Ptr) return Arg(std::in_place_type<const void*>, static_cast<const void*>(v));
    else if constexpr (std::is_pointer_v<std::decay_t<T>>) {
        const char* p = v;
        return Arg(std::in_place_type<std::string_view>, p ? std::string_view(p) : std::string_view("(null)"));
    } else return Arg(std::in_place_type<std::string_view>, std::string_view(v));
}

inline ArgKind kindOf(const Arg& a) noexcept {
    return std::visit([](const auto& x) { return kindOf<decltype(x)>(); }, a);
}

// The arguments of one call.
using ArgList = std::span<const Arg>;

template <size_t N>
struct ArgStore {
    std::array<Arg, N> a;
    ArgList list() const noexcept { return ArgList(a.data(), N); }
};
template <class... A>
ArgStore<sizeof...(A)> makeArgs(const A&... v) noexcept {
    return ArgStore<sizeof...(A)>{{makeArg(v)...}};
}

// ---- the format string grammar (shared by the compile-time check and the formatter) ---------------

struct Spec {
    char fill = ' ';
    char align = 0;      // '<', '>', '^', or 0 for the kind's default
    char sign = 0;       // '+', '-', ' ', or 0
    bool alt = false;    // '#'
    bool zero = false;   // '0'
    int width = 0;
    int prec = -1;
    char pres = 0;       // the presentation type: 'd', 'x', 'f', ... or 0
};

namespace detail {

constexpr bool isAlign(char c) { return c == '<' || c == '>' || c == '^'; }
constexpr bool isDigit(char c) { return c >= '0' && c <= '9'; }
// The most digits formatDouble's buffer holds after the point; a larger precision does not compile.
inline constexpr int kMaxPrecision = 700;

// Parses the text between ':' and '}'; nothing on a syntax error.
constexpr std::optional<Spec> parseSpec(std::string_view s) {
    Spec o;
    size_t i = 0;
    if (s.size() >= 2 && isAlign(s[1]) && s[0] != '{' && s[0] != '}') {
        o.fill = s[0];
        o.align = s[1];
        i = 2;
    } else if (!s.empty() && isAlign(s[0])) {
        o.align = s[0];
        i = 1;
    }
    if (i < s.size() && (s[i] == '+' || s[i] == '-' || s[i] == ' ')) o.sign = s[i++];
    if (i < s.size() && s[i] == '#') { o.alt = true; ++i; }
    if (i < s.size() && s[i] == '0') { o.zero = true; ++i; }
    while (i < s.size() && isDigit(s[i])) {
        o.width = o.width * 10 + (s[i++] - '0');
        if (o.width > 4096) return std::nullopt;
    }
    if (i < s.size() && s[i] == '.') {
        ++i;
        if (i >= s.size() || !isDigit(s[i])) return std::nullopt;
        o.prec = 0;
        while (i < s.size() && isDigit(s[i])) {
            o.prec = o.prec * 10 + (s[i++] - '0');
            if (o.prec > kMaxPrecision) return std::nullopt;
        }
    }
    if (i < s.size()) o.pres = s[i++];
    if (i != s.size()) return std::nullopt;
    return o;
}

constexpr bool isIntPres(char t) {
    return t == 'd' || t == 'x' || t == 'X' || t == 'o' || t == 'b' || t == 'B';
}

// Whether a parsed spec suits an argument kind (what std::format rejects at compile time).
constexpr bool specFits(const Spec& s, ArgKind k) {
    switch (k) {
    case ArgKind::Int:
    case ArgKind::UInt:
        if (s.pres == 'c') return s.prec < 0 && !s.sign && !s.alt && !s.zero;
        return s.prec < 0 && (s.pres == 0 || isIntPres(s.pres));
    case ArgKind::Char:
        if (s.pres == 0 || s.pres == 'c') return s.prec < 0 && !s.sign && !s.alt && !s.zero;
        return s.prec < 0 && isIntPres(s.pres);
    case ArgKind::Bool:
        if (s.pres == 0 || s.pres == 's') return s.prec < 0 && !s.sign && !s.alt && !s.zero;
        return s.prec < 0 && isIntPres(s.pres);
    case ArgKind::Double:
        return !s.alt && (s.pres == 0 || s.pres == 'f' || s.pres == 'F' || s.pres == 'e' || s.pres == 'E' ||
                          s.pres == 'g' || s.pres == 'G' || s.pres == 'a' || s.pres == 'A');
    case ArgKind::Str:
        return !s.sign && !s.alt && !s.zero && (s.pres == 0 || s.pres == 's');
    case ArgKind::Ptr:
        return s.prec < 0 && !s.sign && !s.alt && !s.zero && (s.pres == 0 || s.pres == 'p');
    case ArgKind::None:
        break;
    }
    return false;
}

// Walks a format string: literal text goes to emitText, each replacement field to emitField with its
// argument index and spec. False on a malformed string, a count that does not match kinds, or a spec
// that does not fit its argument's kind.
template <class Text, class Field>
constexpr bool walk(std::string_view f, std::span<const ArgKind> kinds, Text&& emitText, Field&& emitField) {
    size_t next = 0;
    size_t i = 0;
    while (i < f.size()) {
        const char c = f[i];
        if (c == '}') {
            if (i + 1 < f.size() && f[i + 1] == '}') { emitText(std::string_view("}")); i += 2; continue; }
            return false;
        }
        if (c != '{') {
            size_t j = i;
            while (j < f.size() && f[j] != '{' && f[j] != '}') ++j;
            emitText(f.substr(i, j - i));
            i = j;
            continue;
        }
        if (i + 1 < f.size() && f[i + 1] == '{') { emitText(std::string_view("{")); i += 2; continue; }
        const size_t close = f.find('}', i + 1);
        if (close == std::string_view::npos) return false;
        const std::string_view field = f.substr(i + 1, close - i - 1);
        if (field.find('{') != std::string_view::npos) return false;   // nested fields not supported
        Spec spec;
        if (!field.empty()) {
            if (field[0] != ':') return false;                         // "{0}": no manual indexing
            const std::optional<Spec> parsed = parseSpec(field.substr(1));
            if (!parsed) return false;
            spec = *parsed;
        }
        if (next >= kinds.size() || !specFits(spec, kinds[next])) return false;
        if (!emitField(next, spec)) return false;
        ++next;
        i = close + 1;
    }
    return next == kinds.size();
}

inline void formatStringError(const char*) {}   // not constexpr: reaching it in a consteval call fails to compile

}  // namespace detail

// The compile-time-checked format string, as std::format_string: a literal whose placeholders match
// the arguments' number and kinds. The check runs in the constructor, so a mistake is a compile error.
template <class... A>
struct basic_format_string {
    std::string_view str;
    template <class S>
        requires std::convertible_to<const S&, std::string_view>
    consteval basic_format_string(const S& s) : str(s) {
        constexpr std::array<ArgKind, sizeof...(A)> kinds = {kindOf<A>()...};
        if (!detail::walk(str, kinds, [](std::string_view) {}, [](size_t, const Spec&) { return true; }))
            detail::formatStringError("mc2::fmt: the format string does not match its arguments");
    }
    constexpr std::string_view get() const noexcept { return str; }
};
template <class... A>
using format_string = basic_format_string<std::type_identity_t<A>...>;

// ---- the formatter ---------------------------------------------------------------------------------

namespace detail {

inline void pad(std::string& out, const Spec& s, std::string_view prefix, std::string_view body, char defAlign) {
    const size_t len = prefix.size() + body.size();
    const size_t w = s.width > 0 ? static_cast<size_t>(s.width) : 0;
    if (len >= w) { out.append(prefix); out.append(body); return; }
    const size_t fill = w - len;
    if (s.zero && !s.align) {   // '0': zeros between the sign or prefix and the digits
        out.append(prefix);
        out.append(fill, '0');
        out.append(body);
        return;
    }
    const char a = s.align ? s.align : defAlign;
    const size_t before = a == '>' ? fill : a == '^' ? fill / 2 : 0;
    out.append(before, s.fill);
    out.append(prefix);
    out.append(body);
    out.append(fill - before, s.fill);
}

inline void upper(char* b, char* e) {
    for (; b != e; ++b)
        if (*b >= 'a' && *b <= 'z') *b = static_cast<char>(*b - 'a' + 'A');
}

inline void formatInt(std::string& out, const Spec& s, bool neg, unsigned long long mag) {
    int base = 10;
    std::string_view pre;
    if (s.pres == 'x') { base = 16; pre = "0x"; }
    else if (s.pres == 'X') { base = 16; pre = "0X"; }
    else if (s.pres == 'b') { base = 2; pre = "0b"; }
    else if (s.pres == 'B') { base = 2; pre = "0B"; }
    else if (s.pres == 'o') { base = 8; pre = mag ? "0" : ""; }
    char digits[72];
    char* end = std::to_chars(digits, digits + sizeof(digits), mag, base).ptr;
    if (s.pres == 'X') upper(digits, end);
    char prefix[4];
    size_t pn = 0;
    if (neg) prefix[pn++] = '-';
    else if (s.sign == '+' || s.sign == ' ') prefix[pn++] = s.sign;
    if (s.alt)
        for (char c : pre) prefix[pn++] = c;
    pad(out, s, std::string_view(prefix, pn), std::string_view(digits, static_cast<size_t>(end - digits)), '>');
}

inline bool formatDouble(std::string& out, const Spec& s, double v) {
    if (s.prec > kMaxPrecision) return false;   // parseSpec refuses it already
    char buf[1100];
    char* const last = buf + sizeof(buf);
    const char p = s.pres;
    const int prec = s.prec < 0 ? 6 : s.prec;
    std::to_chars_result r{};
    if (p == 'f' || p == 'F') r = std::to_chars(buf, last, v, std::chars_format::fixed, prec);
    else if (p == 'e' || p == 'E') r = std::to_chars(buf, last, v, std::chars_format::scientific, prec);
    else if (p == 'g' || p == 'G') r = std::to_chars(buf, last, v, std::chars_format::general, prec);
    else if (p == 'a' || p == 'A')
        r = s.prec < 0 ? std::to_chars(buf, last, v, std::chars_format::hex)
                       : std::to_chars(buf, last, v, std::chars_format::hex, s.prec);
    else
        r = s.prec < 0 ? std::to_chars(buf, last, v) : std::to_chars(buf, last, v, std::chars_format::general, s.prec);
    if (r.ec != std::errc()) return false;
    if (p == 'F' || p == 'E' || p == 'G' || p == 'A') upper(buf, r.ptr);
    std::string_view body(buf, static_cast<size_t>(r.ptr - buf));
    char sign[1];
    size_t sn = 0;
    if (!body.empty() && body[0] == '-') { sign[sn++] = '-'; body.remove_prefix(1); }
    else if (s.sign == '+' || s.sign == ' ') sign[sn++] = s.sign;
    Spec t = s;
    if (t.zero && (body == "inf" || body == "INF" || body == "nan" || body == "NAN")) t.zero = false;
    pad(out, t, std::string_view(sign, sn), body, '>');
    return true;
}

inline bool formatOne(std::string& out, const Spec& s, const Arg& a) {
    return std::visit(
        [&](const auto& x) -> bool {
            using X = std::remove_cvref_t<decltype(x)>;
            if constexpr (std::same_as<X, long long> || std::same_as<X, unsigned long long>) {
                if (s.pres == 'c') {   // the value as a character (std::format rejects one out of range)
                    const char ch = static_cast<char>(x);
                    pad(out, s, {}, std::string_view(&ch, 1), '<');
                    return true;
                }
            }
            if constexpr (std::same_as<X, long long>) {
                const unsigned long long ux = static_cast<unsigned long long>(x);
                formatInt(out, s, x < 0, x < 0 ? 0ull - ux : ux);
            } else if constexpr (std::same_as<X, unsigned long long>) {
                formatInt(out, s, false, x);
            } else if constexpr (std::same_as<X, char>) {
                if (s.pres == 0 || s.pres == 'c') pad(out, s, {}, std::string_view(&x, 1), '<');
                else formatInt(out, s, false, static_cast<unsigned char>(x));   // as unsigned char (P2909, a C++20 DR)
            } else if constexpr (std::same_as<X, bool>) {
                if (s.pres == 0 || s.pres == 's') pad(out, s, {}, x ? "true" : "false", '<');
                else formatInt(out, s, false, x ? 1u : 0u);
            } else if constexpr (std::same_as<X, double>) {
                return formatDouble(out, s, x);
            } else if constexpr (std::same_as<X, std::string_view>) {
                std::string_view v = x;
                if (s.prec >= 0 && v.size() > static_cast<size_t>(s.prec)) v = v.substr(0, static_cast<size_t>(s.prec));
                pad(out, s, {}, v, '<');
            } else {   // const void*
                char digits[24];
                char* end = std::to_chars(digits, digits + sizeof(digits), reinterpret_cast<uintptr_t>(x), 16).ptr;
                pad(out, s, "0x", std::string_view(digits, static_cast<size_t>(end - digits)), '>');
            }
            return true;
        },
        a);
}

}  // namespace detail

// Appends the formatted text to out. Never throws (beyond std::string's own allocation failure).
// A format string that is malformed or does not fit its arguments (possible only for runtime strings)
// returns false; out then holds the text up to the bad field.
inline bool vformat_to(std::string& out, std::string_view f, ArgList args) {
    std::array<ArgKind, 64> kinds{};
    if (args.size() > kinds.size()) return false;
    for (size_t i = 0; i < args.size(); ++i) kinds[i] = kindOf(args[i]);
    return detail::walk(f, std::span<const ArgKind>(kinds.data(), args.size()),
                        [&](std::string_view t) { out.append(t); },
                        [&](size_t n, const Spec& s) { return detail::formatOne(out, s, args[n]); });
}

template <class... A>
void format_to(std::string& out, format_string<A...> f, const A&... a) {
    const auto store = makeArgs(a...);
    vformat_to(out, f.get(), store.list());
}

template <class... A>
std::string format(format_string<A...> f, const A&... a) {
    std::string out;
    format_to(out, f, a...);
    return out;
}

// ---- printf-shaped helpers (the remaster's mc2format.h API) -----------------------------------------

// printf("%s", nullptr) prints "(null)"; spelled out at the call site for readers used to std::format.
template <class P>
    requires std::convertible_to<P, const char*>
inline const char* safe(P s) noexcept {
    const char* p = s;
    return p ? p : "(null)";
}

// The varargs meaning of an integer conversion, for a mechanical printf conversion that keeps the bytes.
template <class T> concept PrintfInteger = std::integral<T> || std::is_enum_v<T>;
template <PrintfInteger T> constexpr int32_t as_i32(T v) noexcept { return static_cast<int32_t>(v); }
template <PrintfInteger T> constexpr uint32_t as_u32(T v) noexcept { return static_cast<uint32_t>(v); }
template <PrintfInteger T> constexpr long as_long(T v) noexcept { return static_cast<long>(v); }
template <PrintfInteger T> constexpr unsigned long as_ulong(T v) noexcept { return static_cast<unsigned long>(v); }
template <PrintfInteger T> constexpr int64_t as_i64(T v) noexcept { return static_cast<int64_t>(v); }
template <PrintfInteger T> constexpr uint64_t as_u64(T v) noexcept { return static_cast<uint64_t>(v); }
template <PrintfInteger T> constexpr size_t as_size(T v) noexcept { return static_cast<size_t>(v); }
template <PrintfInteger T> constexpr char as_char(T v) noexcept { return static_cast<char>(v); }
template <class T> inline const void* as_ptr(T* p) noexcept { return static_cast<const void*>(p); }

inline constexpr int kFormatError = -1;   // what snprintf returns when it cannot format

// snprintf: at most cap-1 characters and a NUL (nothing at all when cap is 0); returns the length the
// full output would have had, or kFormatError when formatting fails.
template <class... A>
int to_buf_n(char* buf, size_t cap, format_string<A...> f, const A&... a) noexcept {
    try {
        std::string s;
        const auto store = makeArgs(a...);
        if (!vformat_to(s, f.get(), store.list())) {
            if (cap) buf[0] = '\0';
            return kFormatError;
        }
        if (cap) {
            const size_t n = s.size() < cap - 1 ? s.size() : cap - 1;
            std::memcpy(buf, s.data(), n);
            buf[n] = '\0';
        }
        return static_cast<int>(s.size());
    } catch (...) {
        if (cap) buf[0] = '\0';
        return kFormatError;
    }
}

// sprintf into an array: the bound is the array's extent, so it cannot be wrong.
template <size_t N, class... A>
int to_buf(char (&buf)[N], format_string<A...> f, const A&... a) noexcept {
    return to_buf_n(buf, N, f, a...);
}

// printf to a stream as one fwrite; nothing is added to the text. Returns what printf returns.
template <class... A>
int print(std::FILE* file, format_string<A...> f, const A&... a) noexcept {
    try {
        std::string s;
        const auto store = makeArgs(a...);
        if (!vformat_to(s, f.get(), store.list())) return kFormatError;
        return std::fwrite(s.data(), 1, s.size(), file) == s.size() ? static_cast<int>(s.size()) : kFormatError;
    } catch (...) {
        return kFormatError;
    }
}
template <class... A> int print_err(format_string<A...> f, const A&... a) noexcept { return print(stderr, f, a...); }
template <class... A> int print_out(format_string<A...> f, const A&... a) noexcept { return print(stdout, f, a...); }

}  // namespace mc2::fmt
