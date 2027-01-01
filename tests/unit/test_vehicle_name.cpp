// The name a ground vehicle type shows (code/vehicle_name.h).
#include "doctest.h"

#include "vehicle_name.h"

#include <string>

TEST_SUITE("VehicleName")
{
    TEST_CASE("the string table's name wins")
    {
        CHECK(mc2::vehicleTypeName(true, "Harasser", "Locomotive", "harasser") == "Harasser");
        CHECK(mc2::vehicleTypeName(true, "Harasser", "", "harasser") == "Harasser");
    }

    TEST_CASE("a type with no string gives its own words")
    {
        CHECK(mc2::vehicleTypeName(false, "", "Locomotive", "trainengine") == "Locomotive");
        // also when its DescIndex is one the table cannot answer
        CHECK(mc2::vehicleTypeName(true, "", "Locomotive", "trainengine") == "Locomotive");
    }

    TEST_CASE("as before: a DescIndex with no string shows the type's name")
    {
        CHECK(mc2::vehicleTypeName(true, "", "", "lrmcarrier") == "lrmcarrier");
        CHECK(mc2::vehicleTypeName(true, "", "", "") == "");
    }

    TEST_CASE("as before: no DescIndex and no words, no name")
    {
        CHECK_FALSE(mc2::vehicleTypeName(false, "", "", "trainengine").has_value());
    }

    // The label under the pointer and a sensor contact's label load the name
    // by id each frame. A train car (mods/trains: DisplayName, no DescIndex)
    // kept -1 there, and a played run of m1_0401 on the Quest logged
    // "Requested string id: 4294967295 not found" 143,478 times.
    TEST_CASE("a name from the table keeps the table's id")
    {
        CHECK(mc2::vehicleNameId(30862, true, "Harasser") == 30862);
    }

    TEST_CASE("a type's own words get an id the string loader answers")
    {
        const long id = mc2::vehicleNameId(-1, false, "Boxcar");
        REQUIRE(id >= static_cast<long>(kRuntimeStringBase));
        CHECK(std::string(findRuntimeString(static_cast<uint32_t>(id))) == "Boxcar");
        // every car of the type, and the next mission, share it
        CHECK(mc2::vehicleNameId(-1, false, "Boxcar") == id);
        CHECK(mc2::vehicleNameId(-1, false, "Tanker") != id);
        // a DescIndex the table could not answer is not kept either
        CHECK(mc2::vehicleNameId(41234, false, "Boxcar") == id);
    }

    TEST_CASE("no name, no id")
    {
        CHECK(mc2::vehicleNameId(-1, false, "") == -1);
    }

    TEST_CASE("a save's table id is kept, any other is asked for again by the name")
    {
        CHECK(mc2::restoredVehicleNameId(30862, "Harasser") == 30862);
        const long boxcar = mc2::vehicleNameId(-1, false, "Boxcar");
        // a save made before the fix
        CHECK(mc2::restoredVehicleNameId(-1, "Boxcar") == boxcar);
        // another run's id: here it could be another text, or none
        CHECK(mc2::restoredVehicleNameId(static_cast<long>(kRuntimeStringBase) + 9000, "Boxcar") == boxcar);
        CHECK(mc2::restoredVehicleNameId(mc2::vehicleNameId(-1, false, "Tanker"), "Boxcar") == boxcar);
        // a vehicle that never had a name still has none
        CHECK(mc2::restoredVehicleNameId(-1, "") == -1);
    }

    TEST_CASE("a named sensor contact shows its name, a nameless one its weight class")
    {
        CHECK(mc2::sensorContactLabelId(30862, 100) == 30862);
        CHECK(mc2::sensorContactLabelId(static_cast<long>(kRuntimeStringBase) + 3, 100) == static_cast<long>(kRuntimeStringBase) + 3);
        CHECK(mc2::sensorContactLabelId(-1, 100) == 100);
    }
}
