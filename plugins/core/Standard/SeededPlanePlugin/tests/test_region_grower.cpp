#include "SyntheticClouds.h"
#include "TestRunner.h"

#include "../include/PlaneFitter.h"
#include "../include/RegionGrower.h"

#include <DgmOctree.h>
#include <PointCloud.h>

#include <algorithm>

using namespace test_clouds;

namespace
{
	//! Builds `octree` in place (DgmOctree isn't copyable/movable), aborting the test if it
	//! fails -- a build failure means the test itself is broken, not the code under test.
	void buildOctree(CCCoreLib::DgmOctree& octree)
	{
		const int projectedCount = octree.build();
		CHECK(projectedCount > 0, "octree build must project at least one point");
	}
}

// Test 3: two parallel planes further apart than the normal distance threshold -- growth from a
// seed on the near plane must never cross onto the far one.
TEST_CASE(RegionGrower_ParallelPlanes_StaysOnSeedSide)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(3);

	const double planeSeparation = 0.5;
	PlaneGrid nearPlane = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0, 0.05, 0.0, rng);
	PlaneGrid farPlane = appendPlaneGrid(cloud, CCVector3(0, 0, static_cast<PointCoordinateType>(planeSeparation)),
		CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0, 0.05, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	std::vector<unsigned> seedIndices = seedPatch(nearPlane, nearPlane.stepsU / 2, nearPlane.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.6; // deliberately > planeSeparation: neighbour search *will* reach
	                           // the far plane, so it's the normal-distance check (not the
	                           // search radius) that must keep growth off it.
	params.maxNormalDistance = 0.05; // well below planeSeparation
	params.maxArea = 0.0;

	RegionGrower grower;
	RegionGrowingResult result = grower.grow(&octree, 3, seedIndices, params);

	CHECK(result.finalFit.valid, "expected a valid fit on the near plane");
	CHECK(result.points.size() > seedIndices.size(), "expected growth beyond the single seed point");

	for (unsigned index : result.pointIndices)
	{
		CHECK(index < farPlane.baseIndex, "no point from the far plane should have been absorbed");
	}
}

// Test 4 (T9 acceptance case): a 90-degree wall/floor edge. With a large growth radius and a
// tight max normal distance, growth from a wall seed must not pick up a single floor point.
TEST_CASE(RegionGrower_PerpendicularEdge_NoCrossContamination)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(4);

	const double spacing = 0.1;
	// Wall: the y=0 plane, spanning x in [0,1], z in [spacing,1] (z=0 row omitted so the edge
	// line itself isn't ambiguously "in" both grids).
	PlaneGrid wall = appendPlaneGrid(cloud, CCVector3(0, 0, static_cast<PointCoordinateType>(spacing)),
		CCVector3(1, 0, 0), CCVector3(0, 0, 1), CCVector3(0, 1, 0),
		1.0, 1.0 - spacing, spacing, 0.0, rng);
	// Floor: the z=0 plane, spanning x in [0,1], y in [spacing,1] (y=0 row omitted, same reason).
	PlaneGrid floor = appendPlaneGrid(cloud, CCVector3(0, static_cast<PointCoordinateType>(spacing), 0),
		CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0 - spacing, spacing, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	std::vector<unsigned> seedIndices = seedPatch(wall, wall.stepsU / 2, wall.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.5;       // large: easily spans the gap to the floor grid spatially
	params.maxNormalDistance = 0.02; // tight: well below the wall/floor grid spacing (0.1)
	params.maxArea = 0.0;

	RegionGrower grower;
	RegionGrowingResult result = grower.grow(&octree, 4, seedIndices, params);

	CHECK(result.finalFit.valid, "expected a valid fit on the wall");
	CHECK(result.points.size() > seedIndices.size(), "expected growth beyond the single seed point");

	for (unsigned index : result.pointIndices)
	{
		CHECK(index < floor.baseIndex, "no floor point should have been absorbed across the edge");
	}
}

// Test 5: a hard area limit must stop growth before it covers the whole grid, and the resulting
// projected bounding-box area must not exceed the limit.
TEST_CASE(RegionGrower_AreaLimit_StopsGrowthAndRespectsLimit)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(5);

	PlaneGrid grid = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		2.0, 2.0, 0.05, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	std::vector<unsigned> seedIndices = seedPatch(grid, grid.stepsU / 2, grid.stepsV / 2);

	const double areaLimit = 0.5; // much smaller than the full 2x2 = 4 area of the grid

	RegionGrowingParams params;
	params.growthRadius = 0.2;
	params.maxNormalDistance = 0.05;
	params.maxArea = areaLimit;

	RegionGrower grower;
	RegionGrowingResult result = grower.grow(&octree, 5, seedIndices, params);

	CHECK(result.finalFit.valid, "expected a valid fit");
	CHECK(result.points.size() < grid.pointCount(), "area limit should have stopped growth before covering the whole grid");

	const double finalArea = RegionGrower::projectedBoundingBoxArea(result.finalFit, result.points);
	CHECK(finalArea <= areaLimit + 1.0e-6, "final projected area must not exceed the configured limit");
}

// Test 6 (T9(d) idempotency): running grow() twice from the same original seed indices (as the
// plugin now does on every "Run Fit") must yield an identical point set both times.
TEST_CASE(RegionGrower_RepeatedGrowFromOriginalSeed_IsIdempotent)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(6);

	PlaneGrid grid = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0, 0.05, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	std::vector<unsigned> seedIndices = seedPatch(grid, grid.stepsU / 2, grid.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.15;
	params.maxNormalDistance = 0.05;
	params.maxArea = 0.3;

	RegionGrower grower;
	RegionGrowingResult first  = grower.grow(&octree, 6, seedIndices, params);
	RegionGrowingResult second = grower.grow(&octree, 6, seedIndices, params);

	CHECK(first.finalFit.valid && second.finalFit.valid, "both grow() calls should produce a valid fit");
	CHECK(first.pointIndices.size() == second.pointIndices.size(), "repeated growth from the same seed must yield the same point count");

	std::vector<unsigned> firstSorted = first.pointIndices;
	std::vector<unsigned> secondSorted = second.pointIndices;
	std::sort(firstSorted.begin(), firstSorted.end());
	std::sort(secondSorted.begin(), secondSorted.end());
	CHECK(firstSorted == secondSorted, "repeated growth from the same seed must yield the same point set");
}
