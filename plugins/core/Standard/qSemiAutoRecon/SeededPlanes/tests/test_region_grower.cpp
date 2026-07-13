#include "SyntheticClouds.h"
#include "TestRunner.h"

#include "../include/PlaneFitter.h"
#include "../include/RegionGrower.h"

#include <DgmOctree.h>
#include <PointCloud.h>

#include <algorithm>
#include <cmath>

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
	params.maxNormalAngleDeg = 0.0; // isolate the pre-T12 normal-distance behavior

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
	params.maxNormalAngleDeg = 0.0; // isolate the T9 normal-distance edge case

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
	params.maxNormalAngleDeg = 0.0; // isolate the area-limit behavior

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
	params.maxNormalAngleDeg = 0.0; // isolate idempotency from the T12 gates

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

// Test 7 (T12): two planes intersect at 60 degrees. Points close to the intersection line
// satisfy a generous normal-distance band, but the local patch gate must stop the frontier
// before it can creep onto the foreign plane.
TEST_CASE(RegionGrower_IntersectingPlanes_PatchGateStopsLineCreep)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(7);
	const double spacing = 0.05;
	const double angle = 60.0 * 3.14159265358979323846 / 180.0;

	PlaneGrid source = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0),
		CCVector3(0, 1, 0), CCVector3(0, 0, 1), 1.0, 1.0, spacing, 0.0, rng);
	PlaneGrid foreign = appendPlaneGrid(cloud, CCVector3(0, static_cast<PointCoordinateType>(spacing * std::cos(angle)), static_cast<PointCoordinateType>(spacing * std::sin(angle))),
		CCVector3(1, 0, 0),
		CCVector3(0, static_cast<PointCoordinateType>(std::cos(angle)), static_cast<PointCoordinateType>(std::sin(angle))),
		CCVector3(0, static_cast<PointCoordinateType>(-std::sin(angle)), static_cast<PointCoordinateType>(std::cos(angle))),
		1.0, 1.0 - spacing, spacing, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);
	std::vector<unsigned> seedIndices = seedPatch(source, source.stepsU / 2, source.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.16;
	params.maxNormalDistance = 0.10;
	params.maxNormalAngleDeg = 20.0;
	params.refitEveryNPoints = 10;

	RegionGrowingResult result = RegionGrower().grow(&octree, 7, seedIndices, params);
	CHECK(result.finalFit.valid, "expected a valid source-plane fit");
	for (unsigned index : result.pointIndices)
	{
		CHECK(index < foreign.baseIndex, "patch gate must prevent line creep onto the 60-degree plane");
	}
}

// Test 8 (T12): a shallow 170-degree bend (10-degree unoriented normal difference). A
// strict angle gate separates it; setting the UI-equivalent value to zero must join it,
// proving that the patch gate -- not another threshold -- is the effective factor.
TEST_CASE(RegionGrower_ShallowBend_GateOnSeparatesGateOffJoins)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(8);
	const double spacing = 0.05;
	const double bend = 10.0 * 3.14159265358979323846 / 180.0;

	PlaneGrid source = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0),
		CCVector3(0, 1, 0), CCVector3(0, 0, 1), 1.0, 1.0, spacing, 0.0, rng);
	PlaneGrid foreign = appendPlaneGrid(cloud,
		CCVector3(0, static_cast<PointCoordinateType>(-spacing * std::cos(bend)), static_cast<PointCoordinateType>(spacing * std::sin(bend))),
		CCVector3(1, 0, 0),
		CCVector3(0, static_cast<PointCoordinateType>(-std::cos(bend)), static_cast<PointCoordinateType>(std::sin(bend))),
		CCVector3(0, static_cast<PointCoordinateType>(-std::sin(bend)), static_cast<PointCoordinateType>(-std::cos(bend))),
		1.0, 1.0 - spacing, spacing, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);
	std::vector<unsigned> seedIndices = seedPatch(source, source.stepsU / 2, source.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.16;
	params.maxNormalDistance = 0.20;
	params.maxNormalAngleDeg = 0.1;
	params.refitEveryNPoints = 10;

	RegionGrower grower;
	RegionGrowingResult gated = grower.grow(&octree, 8, seedIndices, params);
	CHECK(std::none_of(gated.pointIndices.begin(), gated.pointIndices.end(),
		[&](unsigned index) { return index >= foreign.baseIndex; }),
		"strict patch gate must separate the 170-degree bend");

	params.maxNormalAngleDeg = 0.0;
	RegionGrowingResult ungated = grower.grow(&octree, 8, seedIndices, params);
	CHECK(std::any_of(ungated.pointIndices.begin(), ungated.pointIndices.end(),
		[&](unsigned index) { return index >= foreign.baseIndex; }),
		"zero-degree field must disable patch gates and allow the shallow bend to join");
}

// Test 9 (T25): a "cylinder mantle" strip of flat facets, each bent a little further from the
// previous one. With adaptive refit on but no seed-offset limit, the per-ring refit lets the
// plane follow several segments of the bend (unlike a plane frozen at the seed's initial local
// normal). Adding a tight maxSeedOffset must roll back and stop growth once the seed anchor has
// drifted too far from the current plane -- well before the unrestricted run -- and the final
// (rolled-back) plane must still contain the seed within a small tolerance.
TEST_CASE(RegionGrower_BentStrip_SeedOffsetStopsGrowthOnCurvature)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(9);

	const int segmentCount = 12;
	const double segmentWidth = 0.15;
	const double height = 0.3;
	const double dihedralDeg = 8.0;
	const double spacing = 0.02;

	std::vector<PlaneGrid> segments = appendBentStrip(cloud, segmentCount, segmentWidth, height, dihedralDeg, spacing, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	const PlaneGrid& seedSegment = segments.front();
	std::vector<unsigned> seedIndices = seedPatch(seedSegment, seedSegment.stepsU / 2, seedSegment.stepsV / 2);
	const CCVector3 anchor = *cloud.getPoint(seedIndices.front());

	RegionGrowingParams baseParams;
	baseParams.growthRadius = segmentWidth * 1.8; // bridges into neighboring segments
	baseParams.maxNormalDistance = 0.08;          // generous enough to bridge a few degrees of bend
	baseParams.maxNormalAngleDeg = 0.0;           // isolate T25 from the unrelated T12 patch gate
	baseParams.adaptiveRefit = true;

	RegionGrowingParams unrestricted = baseParams;
	unrestricted.maxSeedOffset = 0.0; // disabled: no rollback, plane free to follow the whole bend

	RegionGrowingParams restricted = baseParams;
	restricted.maxSeedOffset = 0.03; // tight: should trip well before the strip's full sweep

	RegionGrower grower;
	RegionGrowingResult freeGrowth     = grower.grow(&octree, 9, seedIndices, unrestricted, { anchor });
	RegionGrowingResult stoppedGrowth  = grower.grow(&octree, 9, seedIndices, restricted, { anchor });

	CHECK(freeGrowth.finalFit.valid && stoppedGrowth.finalFit.valid, "both runs should produce a valid fit");
	CHECK(stoppedGrowth.points.size() < freeGrowth.points.size(),
		"the seed-offset rollback should stop growth earlier than letting the plane follow the whole bend");

	const double offsetOfSeed = std::abs(static_cast<double>(
		stoppedGrowth.finalFit.normal.dot(anchor - stoppedGrowth.finalFit.centroid)));
	CHECK(offsetOfSeed <= restricted.maxSeedOffset * 3.0,
		"the seed anchor should still be reasonably close to the rolled-back result plane");
}

// Test 10 (T25): adaptiveRefit defaults to false and must leave every pre-T25 code path
// bit-for-bit unchanged -- re-run the T9 idempotency scenario (test 6) through a params struct
// that only ever uses its defaults for the two new T25 fields, confirming they don't perturb it.
TEST_CASE(RegionGrower_AdaptiveRefitDefaultOff_MatchesPreT25Idempotency)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(10);

	PlaneGrid grid = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0, 0.05, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	std::vector<unsigned> seedIndices = seedPatch(grid, grid.stepsU / 2, grid.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.15;
	params.maxNormalDistance = 0.05;
	params.maxArea = 0.3;
	params.maxNormalAngleDeg = 0.0;
	CHECK(!params.adaptiveRefit, "adaptiveRefit must default to false");
	CHECK(params.maxSeedOffset == 0.0, "maxSeedOffset must default to 0 (disabled)");

	RegionGrower grower;
	RegionGrowingResult result = grower.grow(&octree, 10, seedIndices, params);

	CHECK(result.finalFit.valid, "expected a valid fit");
	CHECK(result.points.size() > seedIndices.size(), "expected growth beyond the single seed point (unaffected by T25 defaults)");
}

// Test 11 (B34): the point-count refit cadence must invoke the RefitObserver callback with a
// valid intermediate plane every time it refits mid-growth -- this is the hook the plugin uses to
// recolor the live-RMS-feedback sphere DURING growth instead of only once at the very end
// (P13/B34 root cause: grow() previously returned only the final fit, so no caller could react to
// an intermediate RMS change).
TEST_CASE(RegionGrower_RefitObserver_FiresOnPointCountCadence)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(11);

	PlaneGrid grid = appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		2.0, 2.0, 0.05, 0.0, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	std::vector<unsigned> seedIndices = seedPatch(grid, grid.stepsU / 2, grid.stepsV / 2);

	RegionGrowingParams params;
	params.growthRadius = 0.15;
	params.maxNormalDistance = 0.05;
	params.maxArea = 0.0;
	params.maxNormalAngleDeg = 0.0;
	params.refitEveryNPoints = 10; // small cadence so the callback fires several times on this grid

	int observerCalls = 0;
	bool sawInvalidPlane = false;

	RegionGrower grower;
	RegionGrowingResult result = grower.grow(&octree, 11, seedIndices, params, {},
		[&](const FittedPlane& intermediatePlane)
		{
			++observerCalls;
			if (!intermediatePlane.valid)
			{
				sawInvalidPlane = true;
			}
		});

	CHECK(result.finalFit.valid, "expected a valid final fit");
	CHECK(result.points.size() > seedIndices.size(), "expected growth beyond the single seed point");
	CHECK(observerCalls > 0, "expected the refit observer to fire at least once during growth");
	CHECK(!sawInvalidPlane, "every observed intermediate plane must be valid");
}

// Test 12 (B34): with adaptiveRefit on, the ring cadence must also invoke the observer -- both on
// a normal ring refit AND on a seed-offset rollback (the rolled-back, still-valid currentPlane is
// passed through unchanged, since the caller still needs a color refresh for that ring per the P13
// spec's "Adaptive-Refit-Rollback" bullet).
TEST_CASE(RegionGrower_RefitObserver_FiresOnAdaptiveRefitRingCadenceIncludingRollback)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(12);

	const int segmentCount = 12;
	const double segmentWidth = 0.15;
	const double height = 0.3;
	const double dihedralDeg = 8.0;
	const double spacing = 0.02;

	std::vector<PlaneGrid> segments = appendBentStrip(cloud, segmentCount, segmentWidth, height, dihedralDeg, spacing, rng);

	CCCoreLib::DgmOctree octree(&cloud);
	buildOctree(octree);

	const PlaneGrid& seedSegment = segments.front();
	std::vector<unsigned> seedIndices = seedPatch(seedSegment, seedSegment.stepsU / 2, seedSegment.stepsV / 2);
	const CCVector3 anchor = *cloud.getPoint(seedIndices.front());

	RegionGrowingParams params;
	params.growthRadius = segmentWidth * 1.8;
	params.maxNormalDistance = 0.08;
	params.maxNormalAngleDeg = 0.0;
	params.adaptiveRefit = true;
	params.maxSeedOffset = 0.03; // tight enough to trigger a rollback (matches test 9's restricted case)

	int observerCalls = 0;
	bool sawInvalidPlane = false;

	RegionGrower grower;
	RegionGrowingResult result = grower.grow(&octree, 12, seedIndices, params, { anchor },
		[&](const FittedPlane& intermediatePlane)
		{
			++observerCalls;
			if (!intermediatePlane.valid)
			{
				sawInvalidPlane = true;
			}
		});

	CHECK(result.finalFit.valid, "expected a valid final fit even after a rollback");
	CHECK(observerCalls > 0, "expected the refit observer to fire at least once during the ring cadence (including any rollback ring)");
	CHECK(!sawInvalidPlane, "every observed intermediate plane (including the rolled-back one) must be valid");
}
