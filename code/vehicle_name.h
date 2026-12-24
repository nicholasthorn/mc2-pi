// code/vehicle_name.h
//
// The name a ground vehicle type shows (under the pointer, in the unit
// panel). Stock types give a string table number, DescIndex. A mod's own
// type has no string in anyone's table, so it may give the words themselves:
//
//   [General]
//   st DisplayName = "Locomotive"
//
// The table's string wins where there is one, so a translated table still
// names a type that gives both.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace mc2 {

// tableName: the string table's text for the type's DescIndex, or empty when
// the type gives no DescIndex or the table has no string that fits. Returns
// nothing for a type that shows no name: no DescIndex and no DisplayName, as
// the 2001 game has it.
inline std::optional<std::string> vehicleTypeName(bool hasDescIndex, std::string_view tableName,
                                                  std::string_view displayName, std::string_view typeName) {
    if (!tableName.empty())
        return std::string(tableName);
    if (!displayName.empty())
        return std::string(displayName);
    // a DescIndex the table cannot answer: the type's own name (wolfman-MC2X)
    if (hasDescIndex)
        return std::string(typeName);
    return std::nullopt;
}

}  // namespace mc2
