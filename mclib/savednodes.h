// mclib/savednodes.h -- a model's weapon nodes in a save's fixed-size record.
//
// The record has room for N nodes; a model has as many as its type says, or
// none.
#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <type_traits>

namespace mc2::save {

// The first N nodes, and 0 for those the model does not have.
template <class T, std::size_t N>
void saveNodes(T (&record)[N], std::span<const std::type_identity_t<T>> nodes)
{
	std::fill(std::ranges::copy(nodes.first(std::min(nodes.size(), N)), record).out, record + N, T{});
}

// Those the record and the model both have; the others are left as they are.
template <class T, std::size_t N>
void loadNodes(std::span<std::type_identity_t<T>> nodes, const T (&record)[N])
{
	std::copy_n(record, std::min(nodes.size(), N), nodes.begin());
}

} // namespace mc2::save
