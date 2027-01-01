// tests/unit/test_mlr_meshchecks.cpp
//
// An effect's shape from a mod's file (mclib/mlr/meshchecks.h): its faces
// must stay inside its vertices and its index list.

#include "doctest.h"

#include "mlr/meshchecks.h"

TEST_SUITE("MlrMeshChecks")
{

TEST_CASE("an index past the vertices is the first vertex")
{
	unsigned short indices[] = { 0, 3, 4, 65535, 2 };
	CHECK(mlr_mesh::boundIndices(indices, 4) == 5);
	CHECK(indices[1] == 3);
	CHECK(indices[2] == 0);
	CHECK(indices[3] == 0);
	CHECK(indices[4] == 2);
	CHECK(mlr_mesh::boundIndices(indices, 0) == 0);
	CHECK(mlr_mesh::boundIndices({}, 4) == 0);
}

TEST_CASE("the polygons end at the first that is not whole")
{
	const unsigned char lengths[] = { 3, 4, 3 };
	CHECK(mlr_mesh::wholePolygons(lengths, 10) == 3);
	CHECK(mlr_mesh::wholePolygons(lengths, 11) == 3);
	CHECK(mlr_mesh::wholePolygons(lengths, 9) == 2);
	CHECK(mlr_mesh::wholePolygons(lengths, 2) == 0);
	const unsigned char flat[] = { 3, 2, 3 };
	CHECK(mlr_mesh::wholePolygons(flat, 100) == 1);
	CHECK(mlr_mesh::wholePolygons({}, 100) == 0);
}

} // TEST_SUITE("MlrMeshChecks")
