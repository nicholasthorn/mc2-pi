#pragma once
// A game function that fills a list a script passed by reference: how much
// of the list the script's own array can take. ABL hands the function a bare
// pointer; ABLi_lastPointerSize() gives the array's bytes. The 2001 scripts
// pass getTacOrder a 15-entry array and the function fills 19, which wrote
// past the array's block on every call. Pure: no engine headers.

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace mc2::abl {

// Entries of a list of `needed` that an array of listBytes holds. No size
// (0, a script variable ABL could not name) means the whole list, as the
// game did before.
inline long listEntries(long listBytes, long needed) {
    if (listBytes <= 0) return needed;
    return std::min(needed, listBytes / static_cast<long>(sizeof(int)));
}

// Runs fill on a full list of N entries that starts as the script's array
// does, then gives the array back what it holds: the function sees the list
// it expects, and the script's array is never written past its end.
template <std::size_t N, class Fill>
void fillBounded(int* scriptList, long listBytes, Fill fill) {
    int full[N] = {};
    const std::size_t held = static_cast<std::size_t>(listEntries(listBytes, static_cast<long>(N)));
    std::memcpy(full, scriptList, held * sizeof(int));
    fill(full);
    std::memcpy(scriptList, full, held * sizeof(int));
}

// The same for a function that writes a fresh list and returns its length
// (contacts, attackers, weapons): N is the most it can write. The script gets
// the entries its array holds and their number as the count, so it never
// walks past what it was given. *wanted, when asked for, is the function's
// own count. A count below one is passed on and nothing is written.
template <std::size_t N, class Fill>
long fillCounted(int* scriptList, long listBytes, Fill fill, long* wanted = nullptr) {
    int full[N] = {};
    const long count = fill(full);
    if (wanted) *wanted = count;
    if (count <= 0) return count;
    const long given = listEntries(listBytes, std::min(count, static_cast<long>(N)));
    std::memcpy(scriptList, full, static_cast<std::size_t>(given) * sizeof(int));
    return given;
}

}  // namespace mc2::abl
