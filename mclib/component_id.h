// mclib/component_id.h
//
// The master ID that starts each compbase row. It indexes the string table
// (name base + id, abbreviation base + id, 1000 apart), so a missing,
// non-numeric or out-of-range field rejects the row rather than reading
// another range or atoi(NULL). Pure logic, for the unit tests.
// Back-ported from the remaster's parseMasterId (9fddd55ec, 42c2ceab1).

#ifndef COMPONENT_ID_H
#define COMPONENT_ID_H

#include <cstdlib>
#include <optional>

inline constexpr long MAX_MASTER_COMPONENT_ID = 999;

inline std::optional<long> parseMasterComponentId(const char* field)
{
	if (!field || !*field)
		return std::nullopt;
	char* end = nullptr;
	const long id = std::strtol(field, &end, 10);
	if (end == field || id < 0 || id > MAX_MASTER_COMPONENT_ID)
		return std::nullopt;
	return id;
}

#endif
