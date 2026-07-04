#include "TestRunner.h"

#include "../include/RelationEngine.h"

#include <cmath>

namespace
{
	constexpr double kTolerance = 1e-6;

	bool approx(double a, double b, double eps = kTolerance)
	{
		return std::fabs(a - b) <= eps;
	}

	bool approxVec(const CCVector3d& a, const CCVector3d& b, double eps = kTolerance)
	{
		return approx(a.x, b.x, eps) && approx(a.y, b.y, eps) && approx(a.z, b.z, eps);
	}

	//! Axis-aligned-free rectangle builder: corners = center +/- u*halfU +/- v*halfV with
	//! v = normal x u. Winding order is irrelevant for the engine (orientation-free).
	PlanarSurface makeRect(const CCVector3d& center, CCVector3d normal, CCVector3d u,
	                       double halfU, double halfV, const std::string& name = {})
	{
		normal.normalize();
		u.normalize();
		const CCVector3d v = normal.cross(u);

		PlanarSurface surface;
		surface.normal = normal;
		surface.d = normal.dot(center);
		surface.sourceName = name;
		surface.boundary = {
			center - u * halfU - v * halfV,
			center + u * halfU - v * halfV,
			center + u * halfU + v * halfV,
			center - u * halfU + v * halfV,
		};
		return surface;
	}

	RelationParams defaultParams()
	{
		return RelationParams{}; // gate 0.05, parallel 2 deg, coplanar 0.02, min edge 0.01
	}

	//! 4x4 floor in the z=0 plane, centered at the origin.
	PlanarSurface makeFloor()
	{
		return makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0, "floor");
	}

	//! R5 cube-corner fixtures: floor (z=0, full [-2,2]) meets wallSide (y=0 plane, x in
	//! [-1,1]) and wallOther (x=0 plane, y in [-1,1]) at the origin. All three normals are
	//! mutually orthogonal, so |det| = 1 -- always passes the corner degeneracy gate.
	PlanarSurface makeWallSide(double zMin = 0.0, double zMax = 2.0)
	{
		const double zCenter = (zMin + zMax) / 2.0;
		const double zHalf = (zMax - zMin) / 2.0;
		return makeRect(CCVector3d(0, 0, zCenter), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, zHalf, "wallSide");
	}

	PlanarSurface makeWallOther(double yMin, double yMax, double zMin = 0.0, double zMax = 2.0)
	{
		const double yCenter = (yMin + yMax) / 2.0;
		const double yHalf = (yMax - yMin) / 2.0;
		const double zCenter = (zMin + zMax) / 2.0;
		const double zHalf = (zMax - zMin) / 2.0;
		return makeRect(CCVector3d(0, yCenter, zCenter), CCVector3d(1, 0, 0), CCVector3d(0, 1, 0), yHalf, zHalf, "wallOther");
	}

	//! Finds the relation for the pair (a,b) (by boundary/name-independent surface index) in a
	//! `computeRelations()` result -- tests pass surfaces in a known order, so indices are
	//! simply the position in that input vector.
	const PlaneRelation* findRelation(const std::vector<PlaneRelation>& relations, int a, int b)
	{
		const int lo = std::min(a, b);
		const int hi = std::max(a, b);
		for (const PlaneRelation& r : relations)
		{
			if (r.indexA == lo && r.indexB == hi)
			{
				return &r;
			}
		}
		return nullptr;
	}
}

// Spec test case 4 (written first on purpose): the intersection line runs through the
// *interior* of the floor polygon -- every floor vertex is far away from the line, only the
// boundary-edge crossings see it. Guards against the vertex-distance shortcut.
TEST_CASE(RelationEngine_LineThroughPolygonInterior_ChordEdge)
{
	// Floor spans x,y in [-2,2]; wall lies in the x=0 plane and spans y,z in [-1,1].
	// Intersection line = y-axis; floor chord y in [-2,2], wall chord y in [-1,1].
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wall =
	    makeRect(CCVector3d(0, 0, 0), CCVector3d(1, 0, 0), CCVector3d(0, 1, 0), 1.0, 1.0, "wall");

	const PlaneRelation relation = RelationEngine::computePairRelation(floor, wall, defaultParams());

	CHECK(relation.type == RelationType::Intersecting, "crossing planes classify as intersecting");
	CHECK(relation.hasEdge, "line through the polygon interior must produce an edge");
	CHECK(approx(relation.edgeLength, 2.0), "edge length = chord length, got " << relation.edgeLength);
	const bool startLow = approxVec(relation.edgeStart, CCVector3d(0, -1, 0)) &&
	                      approxVec(relation.edgeEnd, CCVector3d(0, 1, 0));
	const bool startHigh = approxVec(relation.edgeStart, CCVector3d(0, 1, 0)) &&
	                       approxVec(relation.edgeEnd, CCVector3d(0, -1, 0));
	CHECK(startLow || startHigh, "edge endpoints must be (0,-1,0)/(0,1,0)");
}

// Spec test case 3 (positive/negative pair): the wall ends 1 m above the floor, so the wall
// polygon misses the theoretical intersection line by 1 m. The proximity gate decides.
TEST_CASE(RelationEngine_ProximityGate_PositiveNegativePair)
{
	const PlanarSurface floor = makeFloor();
	// Wall in the y=0 plane, x in [-1,1], z in [1,3] -- 1 m above the floor.
	const PlanarSurface wall =
	    makeRect(CCVector3d(0, 0, 2), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wall");

	// Negative: default gate (0.05) < 1 m -- no edge; relation stays listed as intersecting.
	// Run through computeRelations so the bounding-box prefilter path is covered too.
	{
		std::vector<PlaneRelation> relations =
		    RelationEngine::computeRelations({ floor, wall }, defaultParams());
		CHECK(relations.size() == 1, "one pair expected");
		CHECK(relations[0].type == RelationType::Intersecting, "still classified intersecting");
		CHECK(!relations[0].hasEdge, "gate 0.05 must reject a 1 m gap");
	}

	// Positive: gate 1.1 > 1 m -- edge appears, spanning the wall's projection x in [-1,1].
	{
		RelationParams params = defaultParams();
		params.proximityGate = 1.1;
		std::vector<PlaneRelation> relations =
		    RelationEngine::computeRelations({ floor, wall }, params);
		CHECK(relations.size() == 1, "one pair expected");
		CHECK(relations[0].hasEdge, "gate 1.1 must accept a 1 m gap");
		CHECK(approx(relations[0].edgeLength, 2.0),
		      "edge spans the wall projection, got " << relations[0].edgeLength);
	}
}

// Spec test case 1: orthogonal wall/floor with real contact.
TEST_CASE(RelationEngine_OrthogonalContact_SingleEdge)
{
	const PlanarSurface floor = makeFloor();
	// Wall in the y=0 plane, x in [-1,1], z in [0,2]: bottom edge lies on the floor plane.
	const PlanarSurface wall =
	    makeRect(CCVector3d(0, 0, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wall");

	const PlaneRelation relation = RelationEngine::computePairRelation(floor, wall, defaultParams());

	CHECK(relation.type == RelationType::Intersecting, "wall/floor intersect");
	CHECK(approx(relation.angleDeg, 90.0), "angle 90 deg, got " << relation.angleDeg);
	CHECK(relation.orthogonal, "orthogonal flag set");
	CHECK(relation.hasEdge, "contact must produce an edge");
	CHECK(approx(relation.edgeLength, 2.0), "length = contact width, got " << relation.edgeLength);
}

// Spec test case 2: same planes, but disjoint along the intersection line.
TEST_CASE(RelationEngine_DisjointIntervals_NoEdge)
{
	const PlanarSurface floor = makeFloor();
	// Wall shifted to x in [3,5]: its interval on the line no longer overlaps the floor's.
	const PlanarSurface wall =
	    makeRect(CCVector3d(4, 0, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wall");

	const PlaneRelation relation = RelationEngine::computePairRelation(floor, wall, defaultParams());

	CHECK(relation.type == RelationType::Intersecting, "still classified intersecting");
	CHECK(!relation.hasEdge, "disjoint intervals must not produce an edge");
}

// Spec test case 5: parallel planes at distance 0.5.
TEST_CASE(RelationEngine_Parallel_DistanceReported)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface ceiling =
	    makeRect(CCVector3d(0, 0, 0.5), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);

	const PlaneRelation relation = RelationEngine::computePairRelation(floor, ceiling, defaultParams());

	CHECK(relation.type == RelationType::Parallel, "distance 0.5 > coplanar tolerance");
	CHECK(approx(relation.distance, 0.5), "qFacets distance formula, got " << relation.distance);
	CHECK(!relation.hasEdge, "parallel pairs never get edges");
}

// Spec test case 6: coplanar within tolerance (offset 0.01 < 0.02).
TEST_CASE(RelationEngine_Coplanar_WithinTolerance)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface nearlyFloor =
	    makeRect(CCVector3d(0, 0, 0.01), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);

	const PlaneRelation relation =
	    RelationEngine::computePairRelation(floor, nearlyFloor, defaultParams());

	CHECK(relation.type == RelationType::Coplanar, "offset 0.01 is within the 0.02 tolerance");
}

// Spec test case 7: 60 deg pair; flipping one normal must not change the result.
TEST_CASE(RelationEngine_OrientationFree_FlippedNormal)
{
	const PlanarSurface floor = makeFloor();
	const double sin60 = std::sin(60.0 * 3.14159265358979323846 / 180.0);
	const double cos60 = std::cos(60.0 * 3.14159265358979323846 / 180.0);
	PlanarSurface slope = makeRect(CCVector3d(0, 0, 0), CCVector3d(sin60, 0, cos60),
	                               CCVector3d(0, 1, 0), 1.5, 1.5);

	const PlaneRelation original = RelationEngine::computePairRelation(floor, slope, defaultParams());

	// Flip the normal (and the plane constant with it -- same geometric plane).
	slope.normal = -slope.normal;
	slope.d = -slope.d;
	const PlaneRelation flipped = RelationEngine::computePairRelation(floor, slope, defaultParams());

	CHECK(approx(original.angleDeg, 60.0, 1e-9), "angle 60 deg, got " << original.angleDeg);
	CHECK(approx(original.angleDeg, flipped.angleDeg), "angle must be orientation-free");
	CHECK(original.type == flipped.type, "type must be orientation-free");
	CHECK(original.hasEdge && flipped.hasEdge, "both runs must find the edge");
	CHECK(approx(original.edgeLength, flipped.edgeLength), "edge length must be orientation-free");
	// The line direction flips with the normal, so the endpoints may swap -- compare as a set.
	const bool sameOrder = approxVec(original.edgeStart, flipped.edgeStart) &&
	                       approxVec(original.edgeEnd, flipped.edgeEnd);
	const bool swapped = approxVec(original.edgeStart, flipped.edgeEnd) &&
	                     approxVec(original.edgeEnd, flipped.edgeStart);
	CHECK(sameOrder || swapped, "edge endpoints must match as a set");
}

// Spec test case 8: nearly parallel (1 deg < 2 deg tolerance) -- no numerically fragile edge.
TEST_CASE(RelationEngine_FastParallel_NoFragileEdge)
{
	const PlanarSurface floor = makeFloor();
	const double sin1 = std::sin(1.0 * 3.14159265358979323846 / 180.0);
	const double cos1 = std::cos(1.0 * 3.14159265358979323846 / 180.0);
	const PlanarSurface tilted = makeRect(CCVector3d(0, 0, 1), CCVector3d(sin1, 0, cos1),
	                                      CCVector3d(0, 1, 0), 2.0, 2.0);

	const PlaneRelation relation = RelationEngine::computePairRelation(floor, tilted, defaultParams());

	CHECK(relation.type == RelationType::Parallel, "1 deg falls under the parallel tolerance");
	CHECK(!relation.hasEdge, "near-parallel pairs must not get an edge");
}

// Spec test case 9: non-convex L-shaped boundary; the line crosses both arms with a gap in
// the notch. M1 semantics: interval = convex hull of all crossing parameters.
TEST_CASE(RelationEngine_NonConvexBoundary_ConvexHullInterval)
{
	// L-shape in the z=0 plane: (0,0) (3,0) (3,1) (1,1) (1,3) (0,3).
	PlanarSurface lShape;
	lShape.normal = CCVector3d(0, 0, 1);
	lShape.d = 0.0;
	lShape.boundary = {
		CCVector3d(0, 0, 0), CCVector3d(3, 0, 0), CCVector3d(3, 1, 0),
		CCVector3d(1, 1, 0), CCVector3d(1, 3, 0), CCVector3d(0, 3, 0),
	};

	// Wall on the plane x + y = 2.5: its line with z=0 crosses the bottom arm and the left
	// arm of the L, passing outside the polygon through the notch in between.
	const CCVector3d wallNormal(1.0 / std::sqrt(2.0), 1.0 / std::sqrt(2.0), 0.0);
	const PlanarSurface wall = makeRect(CCVector3d(1.25, 1.25, 0), wallNormal,
	                                    CCVector3d(-1.0 / std::sqrt(2.0), 1.0 / std::sqrt(2.0), 0.0),
	                                    3.0, 1.0);

	const PlaneRelation relation = RelationEngine::computePairRelation(lShape, wall, defaultParams());

	CHECK(relation.hasEdge, "line through both arms must produce an edge");
	// Convex hull of the crossing parameters spans (2.5,0,0) .. (0,2.5,0).
	const double expectedLength = 2.5 * std::sqrt(2.0);
	CHECK(approx(relation.edgeLength, expectedLength),
	      "edge = convex hull of the parameter range, got " << relation.edgeLength);
	const bool matches =
	    (approxVec(relation.edgeStart, CCVector3d(2.5, 0, 0)) &&
	     approxVec(relation.edgeEnd, CCVector3d(0, 2.5, 0))) ||
	    (approxVec(relation.edgeStart, CCVector3d(0, 2.5, 0)) &&
	     approxVec(relation.edgeEnd, CCVector3d(2.5, 0, 0)));
	CHECK(matches, "edge endpoints must span the outer crossings");
}

// --- R5: corner points + edge extension --------------------------------------------------

// E1: cube corner, full contact -- three mutually orthogonal squares meeting exactly at the
// origin. Exactly one corner, edgeCount 3, no extension anywhere (two of the three edges
// already contain the corner as an *interior* point, the third has it exactly at one end).
TEST_CASE(RelationEngine_CubeCorner_FullContact_SingleCornerNoExtension)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0);

	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floor, wallSide, wallOther }, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, defaultParams());

	CHECK(corners.size() == 1, "exactly one corner expected, got " << corners.size());
	CHECK(approxVec(corners[0].position, CCVector3d(0, 0, 0)), "corner at the origin");
	CHECK(corners[0].edgeCount == 3, "all three pairs have real contact, got " << corners[0].edgeCount);

	const PlaneRelation* floorWallSide = findRelation(relations, 0, 1);
	const PlaneRelation* floorWallOther = findRelation(relations, 0, 2);
	const PlaneRelation* wallWall = findRelation(relations, 1, 2);
	CHECK(floorWallSide && floorWallSide->hasEdge && !floorWallSide->extendedStart && !floorWallSide->extendedEnd,
	      "floor-wallSide edge must stay exactly as clipped");
	CHECK(floorWallOther && floorWallOther->hasEdge && !floorWallOther->extendedStart && !floorWallOther->extendedEnd,
	      "floor-wallOther edge must stay exactly as clipped");
	CHECK(wallWall && wallWall->hasEdge && !wallWall->extendedStart && !wallWall->extendedEnd,
	      "wallSide-wallOther edge must stay exactly as clipped (corner exactly at its end)");
	CHECK(approx(floorWallSide->edgeLength, floorWallSide->clippedLength), "no extension: length == clippedLength");
	CHECK(approx(floorWallOther->edgeLength, floorWallOther->clippedLength), "no extension: length == clippedLength");
	CHECK(approx(wallWall->edgeLength, wallWall->clippedLength), "no extension: length == clippedLength");
}

// E2: incomplete wall -- wallOther is shortened along its own edge direction (y in [0.2,1]
// instead of [-1,1]), so the floor-wallOther edge stops 0.2 short of the corner. The corner is
// still accepted (topological gate: floor-wallSide and floor-wallOther both have edges) and the
// affected edge is extended to reach it; the unaffected floor-wallSide edge is untouched.
TEST_CASE(RelationEngine_IncompleteWall_CornerAcceptedAndEdgeExtended)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(0.2, 1.0);

	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floor, wallSide, wallOther }, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, defaultParams());

	CHECK(corners.size() == 1, "corner must still be accepted, got " << corners.size());
	CHECK(approxVec(corners[0].position, CCVector3d(0, 0, 0)), "corner at the origin");
	CHECK(corners[0].edgeCount == 2, "only floor-wallSide and floor-wallOther have contact, got " << corners[0].edgeCount);

	const PlaneRelation* floorWallOther = findRelation(relations, 0, 2);
	CHECK(floorWallOther && floorWallOther->hasEdge, "floor-wallOther must have an edge");
	CHECK(approx(floorWallOther->clippedLength, 0.8), "pre-extension length 0.8, got " << floorWallOther->clippedLength);
	CHECK(approx(floorWallOther->edgeLength, 1.0), "extended to reach the corner, got " << floorWallOther->edgeLength);
	CHECK(floorWallOther->extendedStart != floorWallOther->extendedEnd, "exactly one end must be extended");
	const bool reachesCorner = approxVec(floorWallOther->edgeStart, CCVector3d(0, 0, 0)) ||
	                           approxVec(floorWallOther->edgeEnd, CCVector3d(0, 0, 0));
	CHECK(reachesCorner, "one endpoint must now be exactly the corner");

	const PlaneRelation* floorWallSide = findRelation(relations, 0, 1);
	CHECK(floorWallSide && !floorWallSide->extendedStart && !floorWallSide->extendedEnd,
	      "floor-wallSide already contains the corner as an interior point -- must stay untouched");
	CHECK(approx(floorWallSide->edgeLength, floorWallSide->clippedLength), "floor-wallSide length unchanged");
}

// E3: degenerate triple -- three planes sharing one common intersection line (the z-axis,
// "book pages" opened at different angles). All three normals are coplanar (zero z-component),
// so |det| == 0 even though all three pairs individually have real edges (edgeCount would be 3
// if the topological gate were checked alone) -- no unique corner exists.
TEST_CASE(RelationEngine_DegenerateTriple_CommonLine_NoCorner)
{
	PlanarSurface planeY0 = makeRect(CCVector3d(0, 0, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0);
	PlanarSurface planeX0 = makeRect(CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), CCVector3d(0, 1, 0), 1.0, 1.0);
	PlanarSurface planeXY = makeRect(CCVector3d(0, 0, 1), CCVector3d(1, -1, 0), CCVector3d(1, 1, 0), 1.0, 1.0);

	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ planeY0, planeX0, planeXY }, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ planeY0, planeX0, planeXY }, relations, defaultParams());

	CHECK(corners.empty(), "coplanar normals (common line) must fail the determinant gate, got " << corners.size());
}

// E4: two parallel planes (A,B) plus a querende plane C that touches both (edges A-C and B-C
// exist, satisfying the topological gate on its own) -- the determinant gate must still reject,
// since two of the three normals are parallel (linearly dependent rows).
TEST_CASE(RelationEngine_ParallelPairInTriple_DetGateRejectsDespiteEdges)
{
	const PlanarSurface floorA = makeFloor();
	const PlanarSurface ceilingB =
	    makeRect(CCVector3d(0, 0, 5), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);
	// Tall wall spanning z in [-0.5, 5.5]: reaches both A (z=0) and B (z=5) with real contact.
	const PlanarSurface wallC = makeWallSide(-0.5, 5.5);

	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floorA, ceilingB, wallC }, defaultParams());
	const PlaneRelation* ac = findRelation(relations, 0, 2);
	const PlaneRelation* bc = findRelation(relations, 1, 2);
	CHECK(ac && ac->hasEdge, "A-C must have real contact (topological gate precondition)");
	CHECK(bc && bc->hasEdge, "B-C must have real contact (topological gate precondition)");

	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ floorA, ceilingB, wallC }, relations, defaultParams());
	CHECK(corners.empty(), "parallel A/B must fail the determinant gate despite 2 real edges, got " << corners.size());
}

// E5: only one real edge in the triple (the third surface is far away, its pairings have no
// edge) -- the topological gate (>= 2 edges) must reject, independent of the determinant.
TEST_CASE(RelationEngine_OnlyOneRealEdge_TopologicalGateRejects)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	// Small square far away, orientation unrelated to floor/wallSide (not parallel to either).
	const CCVector3d farNormal(1.0 / std::sqrt(3.0), 1.0 / std::sqrt(3.0), 1.0 / std::sqrt(3.0));
	const PlanarSurface farAway = makeRect(CCVector3d(50, 50, 50), farNormal, CCVector3d(1, -1, 0), 1.0, 1.0);

	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floor, wallSide, farAway }, defaultParams());
	const PlaneRelation* floorWallSide = findRelation(relations, 0, 1);
	CHECK(floorWallSide && floorWallSide->hasEdge, "floor-wallSide must have real contact");

	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ floor, wallSide, farAway }, relations, defaultParams());
	CHECK(corners.empty(), "only 1 of 3 pairs has an edge -- topological gate must reject, got " << corners.size());
}

// E6: MaxCornerDistance positive/negative pair. wallOther is shortened so the floor-wallOther
// edge's near end sits 1.05 units from the corner -- rejected at the default threshold (1.0),
// accepted once the threshold is raised past 1.05.
TEST_CASE(RelationEngine_MaxCornerDistance_PositiveNegativePair)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(1.05, 2.0);

	{
		std::vector<PlaneRelation> relations =
		    RelationEngine::computeRelations({ floor, wallSide, wallOther }, defaultParams());
		const std::vector<CornerPoint> corners =
		    RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, defaultParams());
		CHECK(corners.empty(), "default maxCornerDistance (1.0) must reject a 1.05 gap, got " << corners.size());
	}
	{
		RelationParams params = defaultParams();
		params.maxCornerDistance = 1.1;
		std::vector<PlaneRelation> relations =
		    RelationEngine::computeRelations({ floor, wallSide, wallOther }, params);
		const std::vector<CornerPoint> corners =
		    RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, params);
		CHECK(corners.size() == 1, "raised threshold (1.1) must accept the 1.05 gap");
	}
}

// E7: a wall-wall edge that is shared by two triples (floor+walls at the bottom, ceiling+walls
// at the top) -- both ends of the wallSide-wallOther edge are short of their respective corner
// and must be extended independently, one at each end.
TEST_CASE(RelationEngine_SharedWallWallEdge_ExtendedAtBothEnds)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface ceiling =
	    makeRect(CCVector3d(0, 0, 2), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);
	const PlanarSurface wallSide = makeWallSide(-0.5, 2.5);
	// wallOther only spans z in [0.3,1.7] -- short of both the floor corner (z=0) and the
	// ceiling corner (z=2), so it never touches floor or ceiling directly.
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0, 0.3, 1.7);

	std::vector<PlanarSurface> surfaces = { floor, ceiling, wallSide, wallOther };
	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, relations, defaultParams());

	CHECK(corners.size() == 2, "bottom (floor,wallSide,wallOther) and top (ceiling,wallSide,wallOther), got " << corners.size());

	const PlaneRelation* wallWall = findRelation(relations, 2, 3);
	CHECK(wallWall && wallWall->hasEdge, "wallSide-wallOther must have an edge");
	CHECK(approx(wallWall->clippedLength, 1.4), "pre-extension length 1.4, got " << wallWall->clippedLength);
	CHECK(wallWall->extendedStart && wallWall->extendedEnd, "both ends must be extended (two independent corners)");
	CHECK(approx(wallWall->edgeLength, 2.0), "extended to span the full floor-to-ceiling height, got " << wallWall->edgeLength);
	const bool spansFloorToCeiling =
	    (approxVec(wallWall->edgeStart, CCVector3d(0, 0, 0)) && approxVec(wallWall->edgeEnd, CCVector3d(0, 0, 2))) ||
	    (approxVec(wallWall->edgeStart, CCVector3d(0, 0, 2)) && approxVec(wallWall->edgeEnd, CCVector3d(0, 0, 0)));
	CHECK(spansFloorToCeiling, "endpoints must be exactly the two corners");

	// The floor-wallSide / ceiling-wallSide edges already contain their corner as an interior
	// point (wallSide spans the full height) -- must remain untouched.
	const PlaneRelation* floorWallSide = findRelation(relations, 0, 2);
	const PlaneRelation* ceilingWallSide = findRelation(relations, 1, 2);
	CHECK(floorWallSide && !floorWallSide->extendedStart && !floorWallSide->extendedEnd, "floor-wallSide untouched");
	CHECK(ceilingWallSide && !ceilingWallSide->extendedStart && !ceilingWallSide->extendedEnd, "ceiling-wallSide untouched");
}

// E8: corner point strictly interior to an edge's interval -- must never shorten it. Reuses the
// cube-corner fixture, where the floor-wallSide and floor-wallOther edges already contain the
// corner as an interior point (t = 1 out of length 2), and asserts that explicitly.
TEST_CASE(RelationEngine_CornerInsideInterval_NeverShortens)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0);

	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floor, wallSide, wallOther }, defaultParams());
	RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, defaultParams());

	const PlaneRelation* floorWallSide = findRelation(relations, 0, 1);
	const PlaneRelation* floorWallOther = findRelation(relations, 0, 2);
	CHECK(floorWallSide && approx(floorWallSide->edgeLength, 2.0) && !floorWallSide->extendedStart && !floorWallSide->extendedEnd,
	      "interior corner must not change floor-wallSide's length");
	CHECK(floorWallOther && approx(floorWallOther->edgeLength, 2.0) && !floorWallOther->extendedStart && !floorWallOther->extendedEnd,
	      "interior corner must not change floor-wallOther's length");
}

// E9: extendEdges = false -- corners are still computed, but edges stay exactly as M1-clipped.
TEST_CASE(RelationEngine_ExtendEdgesDisabled_EdgesStayClipped)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(0.2, 1.0);

	RelationParams params = defaultParams();
	params.extendEdges = false;
	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floor, wallSide, wallOther }, params);
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, params);

	CHECK(corners.size() == 1, "corners must still be computed with the flag off");

	const PlaneRelation* floorWallOther = findRelation(relations, 0, 2);
	CHECK(floorWallOther && approx(floorWallOther->edgeLength, 0.8), "edge stays at the M1-clipped length, got " << floorWallOther->edgeLength);
	CHECK(!floorWallOther->extendedStart && !floorWallOther->extendedEnd, "no extension flags set when the flag is off");
	CHECK(approx(floorWallOther->edgeLength, floorWallOther->clippedLength), "length == clippedLength when disabled");
}

// --- R7: shadowing gate for corner candidates beyond a nearer corner --------------------

// S1: practice-finding reproduction. Pair (floor,wallOtherShort) has a real edge (y in
// [0.2,1.0] on the y-axis). Triple (floor,wallSide,wallOtherShort) produces corner P1 at the
// origin (t=-0.2, beyond the start end). A second triple (floor,wallOtherShort,wallShadow)
// produces candidate P2 at (0,-0.05,0) (t=-0.25), further beyond the *same* end -- both pass
// gates 1-3 (orthogonal normals, >=2 real edges each, well within maxCornerDistance). Gate 4
// must reject P2 (farther from the interval than P1) and keep P1; the edge must extend exactly
// to P1.
TEST_CASE(RelationEngine_R7_FartherShadowedCandidate_Rejected_NearerAccepted)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOtherShort = makeWallOther(0.2, 1.0);
	// Same shape as wallSide, shifted to the y=-0.05 plane.
	const PlanarSurface wallShadow =
	    makeRect(CCVector3d(0, -0.05, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wallShadow");

	std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOtherShort, wallShadow };
	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, relations, defaultParams());

	CHECK(corners.size() == 1, "the farther candidate must be shadowed away, got " << corners.size());
	CHECK(approxVec(corners[0].position, CCVector3d(0, 0, 0)), "surviving corner must be the nearer one (origin)");

	const PlaneRelation* floorWallOther = findRelation(relations, 0, 2);
	CHECK(floorWallOther && floorWallOther->hasEdge, "floor-wallOtherShort must have an edge");
	CHECK(approx(floorWallOther->clippedLength, 0.8), "pre-extension length 0.8, got " << floorWallOther->clippedLength);
	CHECK(approx(floorWallOther->edgeLength, 1.0), "must extend exactly to the nearer corner, got " << floorWallOther->edgeLength);
	const bool reachesNearerCorner = approxVec(floorWallOther->edgeStart, CCVector3d(0, 0, 0)) ||
	                                approxVec(floorWallOther->edgeEnd, CCVector3d(0, 0, 0));
	CHECK(reachesNearerCorner, "extended endpoint must be exactly the accepted (nearer) corner");
}

// S2: regression of the E7 pattern -- candidates beyond *both* ends of the same edge (bottom
// and top corners) must both be accepted; shadowing acts per end, not across the whole line.
TEST_CASE(RelationEngine_R7_CandidatesBeyondBothEnds_ShadowingActsPerEndOnly)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface ceiling =
	    makeRect(CCVector3d(0, 0, 2), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);
	const PlanarSurface wallSide = makeWallSide(-0.5, 2.5);
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0, 0.3, 1.7);

	std::vector<PlanarSurface> surfaces = { floor, ceiling, wallSide, wallOther };
	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, relations, defaultParams());

	CHECK(corners.size() == 2, "bottom and top corners must both survive gate 4, got " << corners.size());

	const PlaneRelation* wallWall = findRelation(relations, 2, 3);
	CHECK(wallWall && wallWall->extendedStart && wallWall->extendedEnd, "both ends must still be extended");
	CHECK(approx(wallWall->edgeLength, 2.0), "must span floor to ceiling, got " << wallWall->edgeLength);
}

// S3: regression of the E8 pattern -- a T-junction candidate (interior of the clipped
// interval, case a) and a candidate strictly beyond one end (case b) on the *same* edge line
// must both be accepted; case (a) is immune to shadowing regardless of other candidates.
TEST_CASE(RelationEngine_R7_IntervalInteriorAndBeyondEnd_BothAccepted)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0); // full contact, cube-corner (E1/E8)
	// Same shape as wallOther, but its own plane is x=1.5 instead of x=0 -- forms a second
	// corner on the floor-wallSide line (the x-axis), beyond its x=1 end.
	const PlanarSurface wallFar =
	    makeRect(CCVector3d(1.5, 0, 1), CCVector3d(1, 0, 0), CCVector3d(0, 1, 0), 1.0, 1.0, "wallFar");

	std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOther, wallFar };
	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, relations, defaultParams());

	CHECK(corners.size() == 2, "T-junction corner (origin) and beyond-end corner (1.5,0,0) must both survive, got " << corners.size());

	bool foundOrigin = false;
	bool foundFar = false;
	for (const CornerPoint& c : corners)
	{
		if (approxVec(c.position, CCVector3d(0, 0, 0)))
			foundOrigin = true;
		if (approxVec(c.position, CCVector3d(1.5, 0, 0)))
			foundFar = true;
	}
	CHECK(foundOrigin, "T-junction corner at the origin must survive (case a is immune to shadowing)");
	CHECK(foundFar, "beyond-end corner at (1.5,0,0) must survive (sole candidate for that end)");

	const PlaneRelation* floorWallSide = findRelation(relations, 0, 1);
	CHECK(floorWallSide && (floorWallSide->extendedStart != floorWallSide->extendedEnd),
	      "floor-wallSide must extend at exactly one end, toward the far corner");
	CHECK(floorWallSide && approx(floorWallSide->edgeLength, 2.5),
	      "extended from x in [-1,1] to include x=1.5, got " << (floorWallSide ? floorWallSide->edgeLength : -1.0));
}

// S4: AND rule -- a candidate admissible on one of its triple's real edges (interior/case a)
// but shadowed on the *other* real edge (a nearer competitor beyond the same end) must still be
// rejected overall.
TEST_CASE(RelationEngine_R7_AndRule_ShadowedOnOneLineRejectsDespiteOtherLine)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();                        // y=0 plane
	const PlanarSurface wallOtherShort = makeWallOther(0.2, 1.0);         // x=0 plane, y in [0.2,1.0]
	// Same shape as wallSide, shifted to the y=0.1 plane -- forms a corner nearer to
	// wallOtherShort's clipped interval than the origin.
	const PlanarSurface wallNear =
	    makeRect(CCVector3d(0, 0.1, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wallNear");

	std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOtherShort, wallNear };
	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, defaultParams());
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, relations, defaultParams());

	// Origin candidate (floor,wallSide,wallOtherShort): interior/admissible on floor-wallSide,
	// but shadowed on floor-wallOtherShort by (0,0.1,0) -- must be rejected overall (AND).
	bool foundOrigin = false;
	bool foundNear = false;
	for (const CornerPoint& c : corners)
	{
		if (approxVec(c.position, CCVector3d(0, 0, 0)))
			foundOrigin = true;
		if (approxVec(c.position, CCVector3d(0, 0.1, 0)))
			foundNear = true;
	}
	CHECK(!foundOrigin, "origin must be rejected: admissible on one line is not enough under the AND rule");
	CHECK(foundNear, "the nearer competitor (0,0.1,0) must be accepted");
}

// S5: extendEdges = false -- gate 4 still filters the corner set (acceptance is geometric
// truth, independent of the extension option), even though edges stay unextended.
TEST_CASE(RelationEngine_R7_ExtendEdgesDisabled_GateStillFilters)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOtherShort = makeWallOther(0.2, 1.0);
	const PlanarSurface wallShadow =
	    makeRect(CCVector3d(0, -0.05, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wallShadow");

	RelationParams params = defaultParams();
	params.extendEdges = false;
	std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOtherShort, wallShadow };
	std::vector<PlaneRelation> relations = RelationEngine::computeRelations(surfaces, params);
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, relations, params);

	CHECK(corners.size() == 1, "gate 4 must still reject the farther candidate with extension off, got " << corners.size());
	CHECK(approxVec(corners[0].position, CCVector3d(0, 0, 0)), "surviving corner must still be the nearer one");

	const PlaneRelation* floorWallOther = findRelation(relations, 0, 2);
	CHECK(floorWallOther && approx(floorWallOther->edgeLength, 0.8), "edge must stay at the M1-clipped length, got " << floorWallOther->edgeLength);
	CHECK(!floorWallOther->extendedStart && !floorWallOther->extendedEnd, "no extension flags with the flag off");
}

// Negative-proof companion (R5): tighten maxCornerDistance below the E2 gap (0.2) so the
// otherwise-accepted incomplete-wall corner is rejected -- proves the test actually exercises
// the distance gate rather than always passing.
TEST_CASE(RelationEngine_R5NegativeProof_TightMaxCornerDistanceRejects)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(0.2, 1.0);

	RelationParams params = defaultParams();
	params.maxCornerDistance = 0.1; // < the 0.2 gap in the E2 fixture
	std::vector<PlaneRelation> relations =
	    RelationEngine::computeRelations({ floor, wallSide, wallOther }, params);
	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints({ floor, wallSide, wallOther }, relations, params);

	CHECK(corners.empty(), "maxCornerDistance=0.1 must reject the 0.2 gap (negative proof)");
}

// --- R9a: computeForcedEdge() (interactive click-move-click mode) -----------------------

// FE1: M1 test-case-1 geometry (wall/floor with real contact). The forced interval (union of
// both boundaries' projections) must be a superset of the M1-clipped interval of the same pair.
TEST_CASE(RelationEngine_ForcedEdge_ContainsClippedM1Interval)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wall =
	    makeRect(CCVector3d(0, 0, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wall");

	const PlaneRelation clipped = RelationEngine::computePairRelation(floor, wall, defaultParams());
	CHECK(clipped.hasEdge, "sanity: M1 clipping must still find the real contact");

	const ForcedEdgeResult forced = RelationEngine::computeForcedEdge(floor, wall, defaultParams());
	CHECK(forced.reason == ForcedEdgeReason::Success, "orthogonal pair must succeed");
	CHECK(forced.relation.hasEdge, "forced result must carry an edge");
	CHECK(forced.relation.forced, "forced flag must be set");
	CHECK(forced.relation.edgeLength >= clipped.edgeLength - kTolerance,
	      "forced interval must be >= the M1-clipped interval, got " << forced.relation.edgeLength
	                                                                  << " vs " << clipped.edgeLength);
	// Endpoints of the clipped interval must lie within [forced.edgeStart, forced.edgeEnd]
	// (superset check via distance-to-segment == 0).
	const double tClippedStart = (clipped.edgeStart - forced.relation.edgeStart).dot(forced.relation.edgeDirection);
	const double tClippedEnd = (clipped.edgeEnd - forced.relation.edgeStart).dot(forced.relation.edgeDirection);
	CHECK(tClippedStart >= -kTolerance && tClippedStart <= forced.relation.edgeLength + kTolerance,
	      "clipped start must fall inside the forced interval");
	CHECK(tClippedEnd >= -kTolerance && tClippedEnd <= forced.relation.edgeLength + kTolerance,
	      "clipped end must fall inside the forced interval");
}

// FE2: two intersecting planes whose polygons are far apart (M1: no edge, disjoint intervals).
// The forced edge must exist and span both projection ranges, including the gap.
TEST_CASE(RelationEngine_ForcedEdge_SpansGapBetweenDisjointPolygons)
{
	const PlanarSurface floor = makeFloor(); // x in [-2,2]
	// Wall shifted to x in [3,5] (same fixture as RelationEngine_DisjointIntervals_NoEdge).
	const PlanarSurface wall =
	    makeRect(CCVector3d(4, 0, 1), CCVector3d(0, 1, 0), CCVector3d(1, 0, 0), 1.0, 1.0, "wall");

	const PlaneRelation clipped = RelationEngine::computePairRelation(floor, wall, defaultParams());
	CHECK(!clipped.hasEdge, "sanity: M1 must find no edge for disjoint intervals");

	const ForcedEdgeResult forced = RelationEngine::computeForcedEdge(floor, wall, defaultParams());
	CHECK(forced.reason == ForcedEdgeReason::Success, "non-parallel pair must still succeed despite the gap");
	CHECK(forced.relation.hasEdge, "forced result must carry an edge spanning the gap");
	CHECK(approx(forced.relation.edgeLength, 7.0),
	      "must span floor's x in [-2,2] through wall's x in [3,5], got " << forced.relation.edgeLength);
}

// FE3: parallel pair -- no result, distinguishable reason "Parallel".
TEST_CASE(RelationEngine_ForcedEdge_ParallelPair_ReasonParallel)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface ceiling =
	    makeRect(CCVector3d(0, 0, 0.5), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);

	const ForcedEdgeResult forced = RelationEngine::computeForcedEdge(floor, ceiling, defaultParams());
	CHECK(forced.reason == ForcedEdgeReason::Parallel, "parallel pair must report reason Parallel");
	CHECK(!forced.relation.hasEdge, "no edge for a parallel pair");
}

// FE4: negative-proof companion. Tightening the parallel-angle tolerance below the actual
// (~1 deg) angle of a near-parallel pair must flip the outcome from Success to Parallel --
// proves the test exercises the real angle gate rather than always succeeding.
TEST_CASE(RelationEngine_ForcedEdge_NegativeProof_TightAngleToleranceRejects)
{
	const PlanarSurface floor = makeFloor();
	const double sin1 = std::sin(1.0 * 3.14159265358979323846 / 180.0);
	const double cos1 = std::cos(1.0 * 3.14159265358979323846 / 180.0);
	const PlanarSurface tilted = makeRect(CCVector3d(0, 0, 1), CCVector3d(sin1, 0, cos1),
	                                      CCVector3d(0, 1, 0), 2.0, 2.0);

	// Default tolerance (2 deg) accepts the 1 deg angle as parallel already -- this IS the
	// baseline behaviour we want to prove is tolerance-driven, not a fixed rejection.
	{
		const ForcedEdgeResult forced = RelationEngine::computeForcedEdge(floor, tilted, defaultParams());
		CHECK(forced.reason == ForcedEdgeReason::Parallel, "1 deg falls under the default 2 deg tolerance");
	}
	// Tightening the tolerance to 0.5 deg must flip the outcome to Success.
	{
		RelationParams params = defaultParams();
		params.parallelAngleToleranceDeg = 0.5;
		const ForcedEdgeResult forced = RelationEngine::computeForcedEdge(floor, tilted, params);
		CHECK(forced.reason == ForcedEdgeReason::Success,
		      "tightened tolerance (0.5 deg) must no longer classify the 1 deg pair as parallel");
	}
}

// --- R9h: corner detection from an externally-provided edge set (B7) --------------------
//
// V8 finding (see session-handoff.md): computeCornerPoints() was ALREADY separable before
// this task -- it only ever reads indexA/indexB/hasEdge/edgeStart/edgeEnd/edgeDirection/
// edgeLength off whatever `relations` vector it's given (via a (i,j)-keyed lookup built from
// that same vector), never assuming it was produced by computeRelations() itself or that it
// covers every pair. These tests exercise that pre-existing capability directly, plus the one
// genuinely new engine feature (computeRelations()'s excludePairs parameter).

// R9h test 1: pure "manual-only" edge set -- no computeRelations() call at all, every edge
// comes from computeForcedEdge() (the same call the interactive Pick-Pair mode uses).
TEST_CASE(RelationEngine_R9h_ManualEdgeSet_CornerWithoutPairFinder)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0);
	const std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOther };

	std::vector<PlaneRelation> manualRelations;
	const std::pair<int, int> pairs[3] = { { 0, 1 }, { 0, 2 }, { 1, 2 } };
	for (const std::pair<int, int>& pair : pairs)
	{
		const ForcedEdgeResult forced =
		    RelationEngine::computeForcedEdge(surfaces[pair.first], surfaces[pair.second], defaultParams());
		CHECK(forced.reason == ForcedEdgeReason::Success, "all three cube-corner pairs must intersect");
		PlaneRelation relation = forced.relation;
		relation.indexA = pair.first;
		relation.indexB = pair.second;
		manualRelations.push_back(relation);
	}

	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, manualRelations, defaultParams());
	CHECK(corners.size() == 1, "exactly one corner from a purely manual edge set, got " << corners.size());
	CHECK(approxVec(corners[0].position, CCVector3d(0, 0, 0)), "corner at the origin");
	CHECK(corners[0].edgeCount == 3, "all three manual edges are real contact, got " << corners[0].edgeCount);
}

// R9h test 2: excludePairs must remove the pair entirely (no relation entry at all, not just
// hasEdge == false) -- this is the mechanism "Compute Relations" uses to avoid a duplicate
// auto edge for a pair already covered by an interactive edge.
TEST_CASE(RelationEngine_R9h_ExcludePairs_NoDuplicateForManualPair)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0);
	const std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOther };

	const std::vector<PlaneRelation> baseline = RelationEngine::computeRelations(surfaces, defaultParams());
	CHECK(findRelation(baseline, 0, 1) != nullptr, "sanity: pair (0,1) is present without exclusion");

	const std::vector<PlaneRelation> excluded =
	    RelationEngine::computeRelations(surfaces, defaultParams(), { { 0, 1 } });
	CHECK(findRelation(excluded, 0, 1) == nullptr, "excluded pair must not appear at all");
	CHECK(findRelation(excluded, 0, 2) != nullptr, "unrelated pair (0,2) must be unaffected");
	CHECK(findRelation(excluded, 1, 2) != nullptr, "unrelated pair (1,2) must be unaffected");
	CHECK(excluded.size() == baseline.size() - 1, "exactly one relation fewer than the unfiltered run");
}

// R9h test 3: union of auto + manual relations finds a corner that neither set would find
// alone. wallOther sits far from the floor/wallSide contact zone, so computeRelations() finds
// no edge for either pair involving it (checked below) -- the topological gate (>=2 real
// edges per triple) would then never pass. Only after excluding the wallSide/wallOther pair
// from the auto pass and supplying a manual (computeForcedEdge) edge for it instead does the
// corner appear.
TEST_CASE(RelationEngine_R9h_UnionAutoAndManual_CornerBeyondAutoGate)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(5.0, 7.0); // far from the origin
	const std::vector<PlanarSurface> surfaces = { floor, wallSide, wallOther };

	std::vector<PlaneRelation> autoOnly = RelationEngine::computeRelations(surfaces, defaultParams());
	const PlaneRelation* autoFloorWallOther = findRelation(autoOnly, 0, 2);
	const PlaneRelation* autoWallWall = findRelation(autoOnly, 1, 2);
	CHECK(autoFloorWallOther && !autoFloorWallOther->hasEdge, "sanity: floor/wallOther has no auto edge");
	CHECK(autoWallWall && !autoWallWall->hasEdge, "sanity: wallSide/wallOther has no auto edge either");
	const std::vector<CornerPoint> cornersAutoOnly =
	    RelationEngine::computeCornerPoints(surfaces, autoOnly, defaultParams());
	CHECK(cornersAutoOnly.empty(), "topology gate must fail with only the floor/wallSide auto edge");

	std::vector<PlaneRelation> unionRelations =
	    RelationEngine::computeRelations(surfaces, defaultParams(), { { 1, 2 } });
	const ForcedEdgeResult forcedWallWall = RelationEngine::computeForcedEdge(wallSide, wallOther, defaultParams());
	CHECK(forcedWallWall.reason == ForcedEdgeReason::Success, "wallSide/wallOther are not parallel");
	PlaneRelation manualWallWall = forcedWallWall.relation;
	manualWallWall.indexA = 1;
	manualWallWall.indexB = 2;
	unionRelations.push_back(manualWallWall);

	const std::vector<CornerPoint> corners =
	    RelationEngine::computeCornerPoints(surfaces, unionRelations, defaultParams());
	CHECK(corners.size() == 1, "corner appears once the manual pair fills the topology gate, got " << corners.size());
	CHECK(approxVec(corners[0].position, CCVector3d(0, 0, 0)), "corner at the origin");
	CHECK(corners[0].edgeCount == 2, "exactly the auto + manual edge, got " << corners[0].edgeCount);
}

// R9h test 4: a manual pair that is quasi-parallel must not silently produce a usable
// relation -- computeForcedEdge() reports Parallel, and the caller must not feed
// forced.relation into computeCornerPoints() when reason != Success (forced.relation.hasEdge
// is false in that case, so even a caller that did so wouldn't cause a spurious edge/corner).
TEST_CASE(RelationEngine_R9h_ManualPair_QuasiParallel_NoUsableRelation)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface ceiling =
	    makeRect(CCVector3d(0, 0, 0.5), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 2.0);

	const ForcedEdgeResult forced = RelationEngine::computeForcedEdge(floor, ceiling, defaultParams());
	CHECK(forced.reason == ForcedEdgeReason::Parallel, "quasi-parallel manual pair must report reason Parallel");
	CHECK(!forced.relation.hasEdge, "no usable edge for computeCornerPoints() to consume");
}
