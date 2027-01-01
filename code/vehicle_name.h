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

#include "utils/pe_strings.h"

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

// The id that name is loaded by where the game shows it from an id: the
// label under the pointer and the sensor contact's label ask the string
// loader each frame. The table's own id when the name came from the table;
// for a type's own words an id registered for them (addRuntimeString), so
// the loader has an answer; -1, "no name", when there is nothing to show. A
// type with no DescIndex used to keep -1 here whatever its DisplayName, and
// a contact label asked the loader for string 4294967295 every frame.
inline long vehicleNameId(long descIndex, bool fromTable, std::string_view shownName) {
    if (fromTable)
        return descIndex;
    const uint32_t id = addRuntimeString(std::string(shownName).c_str(), "vehicle");
    return id ? static_cast<long>(id) : -1;
}

// The same for a vehicle read back from a save, which carries the id and the
// name. A table id is as good as it was. An id registered at run time is not:
// it is this run's count of such names, another run's may be another text or
// none. So it is asked for again by the name, as is the -1 of a save made
// before vehicleNameId.
inline long restoredVehicleNameId(long savedId, std::string_view savedName) {
    if (savedId >= 0 && savedId < static_cast<long>(kRuntimeStringBase))
        return savedId;
    return vehicleNameId(savedId, false, savedName);
}

// What a sensor contact good enough to be named is labelled with: its name,
// or its weight class (what a poorer contact shows) when it has no name.
inline long sensorContactLabelId(long nameId, long weightClassId) {
    return nameId >= 0 ? nameId : weightClassId;
}

}  // namespace mc2
