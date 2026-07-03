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
