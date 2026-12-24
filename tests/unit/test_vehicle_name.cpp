// The name a ground vehicle type shows (code/vehicle_name.h).
#include "doctest.h"

#include "vehicle_name.h"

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
}
