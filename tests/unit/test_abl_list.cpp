#include "doctest.h"
#include "abl_list.h"

using namespace mc2::abl;

namespace { const long I = static_cast<long>(sizeof(int)); }

TEST_SUITE("AblList") {

TEST_CASE("a script's array takes what it holds of a list") {
    CHECK(listEntries(15 * I, 19) == 15);
    CHECK(listEntries(19 * I, 19) == 19);
    CHECK(listEntries(40 * I, 19) == 19);
    CHECK(listEntries(I, 19) == 1);
    CHECK(listEntries(3, 19) == 0);         // less than one entry
}

TEST_CASE("an array of unknown size takes the whole list, as before") {
    CHECK(listEntries(0, 19) == 19);
    CHECK(listEntries(-4, 19) == 19);
    CHECK(listEntries(60, 0) == 0);         // a unit with no movers
    CHECK(listEntries(0, 0) == 0);
}

TEST_CASE("a fill of 19 entries stays inside a 15-entry array") {
    // the 2001 scripts' tacOrderParams, with guards where entries 15 to 18 would land
    int block[19];
    for (int i = 0; i < 19; i++) block[i] = 100 + i;
    fillBounded<19>(block, 15 * I, [](int* list) {
        CHECK(list[3] == 103);              // the function sees the script's values
        CHECK(list[17] == 0);               // and zeros past the script's array
        list[0] = 7;
        list[13] = 8;
        list[17] = 9;
        list[18] = 10;
    });
    CHECK(block[0] == 7);
    CHECK(block[13] == 8);
    CHECK(block[1] == 101);                 // what the function left alone is kept
    CHECK(block[14] == 114);
    for (int i = 15; i < 19; i++) CHECK(block[i] == 100 + i);
}

TEST_CASE("an array that holds the whole list gets all of it") {
    int block[20];
    for (int i = 0; i < 20; i++) block[i] = -1;
    fillBounded<19>(block, 20 * I, [](int* list) { list[17] = 9; list[18] = 10; });
    CHECK(block[17] == 9);
    CHECK(block[18] == 10);
    CHECK(block[16] == -1);
    CHECK(block[19] == -1);
}

TEST_CASE("a counted list is clipped to the script's array, and so is its count") {
    // getContacts with 45 contacts into the 30-entry IntList some stock brains declare
    int block[34];
    for (int i = 0; i < 34; i++) block[i] = -7;
    long wanted = 0;
    const long given = fillCounted<200>(block, 30 * I, [](int* list) {
        for (int i = 0; i < 45; i++) list[i] = 1000 + i;
        return 45L;
    }, &wanted);
    CHECK(given == 30);
    CHECK(wanted == 45);
    CHECK(block[0] == 1000);
    CHECK(block[29] == 1029);
    for (int i = 30; i < 34; i++) CHECK(block[i] == -7);
}

TEST_CASE("a counted list that fits is given whole, and the rest of the array is left") {
    int block[30];
    for (int i = 0; i < 30; i++) block[i] = -7;
    const long given = fillCounted<200>(block, 30 * I, [](int* list) { list[0] = 5; list[1] = 6; return 2L; });
    CHECK(given == 2);
    CHECK(block[0] == 5);
    CHECK(block[1] == 6);
    CHECK(block[2] == -7);
}

TEST_CASE("a count of nothing writes nothing; a count past the full list is cut to it") {
    int block[4] = {-7, -7, -7, -7};
    CHECK(fillCounted<8>(block, 4 * I, [](int*) { return 0L; }) == 0);
    CHECK(fillCounted<8>(block, 4 * I, [](int*) { return -1L; }) == -1);
    CHECK(block[0] == -7);
    int whole[8] = {};
    long wanted = 0;
    CHECK(fillCounted<8>(whole, 0, [](int* list) { list[0] = 1; return 99L; }, &wanted) == 8);   // size unknown
    CHECK(wanted == 99);
    CHECK(whole[0] == 1);
}

}
