// Gates/gate_parse.h -- the string-to-slot parser, exposed so tests/unit can drive it with
// arbitrary rows and text instead of mutating the process environment. Internal: callers
// outside Gates/ and tests use gate.h / gate_cold.h.
#pragma once

#include <cstdint>

#include "gate.h"
#include "gate_row.h"

namespace mc2::gate::detail {

// Classification flags (detail::Flag) of a raw environment string; null = unset.
[[nodiscard]] std::uint32_t classify(const char* value) noexcept;

// Parse `value` (null = unset) as row `row`: the slot word without the resolved / pre-main
// bits. kBadBit marks a string that did not parse as the row's kind.
[[nodiscard]] std::uint64_t parseRow(const Row& row, const char* value) noexcept;

// Whether the C++ library has std::from_chars for float. libc++ before LLVM 20 (Apple Clang, the
// Android NDK) has only the integer overloads.
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
inline constexpr bool kFloatFromChars = true;
#else
inline constexpr bool kFloatFromChars = false;
#endif

// [first, last) as a float in std::from_chars' grammar (an optional '-', no leading space, no '+',
// no hex prefix, the whole text), false when it does not parse or is out of range. Uses
// std::from_chars where the library has it, unless useStrtof; strtof held to that grammar otherwise.
[[nodiscard]] bool parseFloatText(const char* first, const char* last, float& out, bool useStrtof = false) noexcept;

}  // namespace mc2::gate::detail
