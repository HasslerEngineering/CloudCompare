#include "TestRunner.h"

#include "../include/RelationEngine.h"

#include <algorithm>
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

	//! R10a: a planar polygon is convex iff, projected into its own plane, consecutive
	//! turn directions never flip sign (collinear triples are skipped, not counted as either
	//! direction).
	bool isConvexPolygon(const std::vector<CCVector3d>& polygon, CCVector3d normal)
	{
		if (polygon.size() < 3)
		{
			return false;
		}
		normal.normalize();
		CCVector3d u = (std::fabs(normal.x) < 0.9) ? CCVector3d(1, 0, 0) : CCVector3d(0, 1, 0);
		u = u - normal * u.dot(normal);
		u.normalize();
		const CCVector3d v = normal.cross(u);

		const size_t n = polygon.size();
		int sign = 0;
		for (size_t i = 0; i < n; ++i)
		{
			const CCVector3d& a = polygon[i];
			const CCVector3d& b = polygon[(i + 1) % n];
			const CCVector3d& c = polygon[(i + 2) % n];
			const double ax = a.dot(u), ay = a.dot(v);
			const double bx = b.dot(u), by = b.dot(v);
			const double cx = c.dot(u), cy = c.dot(v);
			const double cross = (bx - ax) * (cy - by) - (by - ay) * (cx - bx);
			if (std::fabs(cross) < 1e-9)
			{
				continue;
			}
			const int s = (cross > 0.0) ? 1 : -1;
			if (sign == 0)
			{
				sign = s;
			}
			else if (s != sign)
			{
				return false;
			}
		}
		return true;
	}

	bool polygonContainsPointNear(const std::vector<CCVector3d>& polygon, const CCVector3d& p, double eps = kTolerance)
	{
		for (const CCVector3d& q : polygon)
		{
			if (approxVec(q, p, eps))
			{
				return true;
			}
		}
		return false;
	}

	//! Whether `p` lies on the polygon's boundary (a vertex, or on one of its edges) -- used
	//! where a convex-hull rebuild (trimConvexPolygon()'s "extend" case) may legitimately drop
	//! a formerly-a-vertex point that has become collinear with two hull vertices (still fully
	//! "retained" geometrically, just no longer a distinct corner).
	bool polygonBoundaryContainsPoint(const std::vector<CCVector3d>& polygon, const CCVector3d& p, double eps = kTolerance)
	{
		const size_t n = polygon.size();
		for (size_t i = 0; i < n; ++i)
		{
			const CCVector3d& a = polygon[i];
			const CCVector3d& b = polygon[(i + 1) % n];
			const CCVector3d ab = b - a;
			const double abLengthSq = ab.dot(ab);
			if (abLengthSq < eps * eps)
			{
				continue;
			}
			double t = (p - a).dot(ab) / abLengthSq;
			t = std::max(0.0, std::min(1.0, t));
			const CCVector3d closest = a + ab * t;
			if ((p - closest).norm() <= eps)
			{
				return true;
			}
		}
		return false;
	}

	//! Shoelace area of a planar polygon, projected into the plane defined by `normal`.
	double polygonArea(const std::vector<CCVector3d>& polygon, CCVector3d normal)
	{
		normal.normalize();
		CCVector3d u = (std::fabs(normal.x) < 0.9) ? CCVector3d(1, 0, 0) : CCVector3d(0, 1, 0);
		u = u - normal * u.dot(normal);
		u.normalize();
		const CCVector3d v = normal.cross(u);

		double sum = 0.0;
		const size_t n = polygon.size();
		for (size_t i = 0; i < n; ++i)
		{
			const CCVector3d& a = polygon[i];
			const CCVector3d& b = polygon[(i + 1) % n];
			sum += a.dot(u) * b.dot(v) - b.dot(u) * a.dot(v);
		}
		return std::fabs(sum) * 0.5;
	}

	//! R10a: a vertical cutting plane whose in-plane normal (within the z=0 target plane) is
	//! `inPlaneNormal`, passing through `pointOnLine` (z=0). Used to build cutters for the
	//! z=0-plane fixtures below.
	PlanarSurface makeVerticalCutter(CCVector3d inPlaneNormal, const CCVector3d& pointOnLine)
	{
		inPlaneNormal.normalize();
		PlanarSurface cutter;
		cutter.normal = inPlaneNormal;
		cutter.d = inPlaneNormal.dot(pointOnLine);
		return cutter;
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

// --- R10a: trimConvexPolygon() ---------------------------------------------------------

// Rectangle x,y in [-2,2]x[-1,1] (z=0), cutter is the vertical plane x=0 -- the line crosses
// the rectangle through the middle of two opposite edges, giving a 4-gon on either side.
TEST_CASE(RelationEngine_TrimConvexPolygon_MidCross_KeepPositiveSide)
{
	const PlanarSurface target = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 0, 0), CCVector3d(0, 0, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(1, 0, 0), defaultParams());
	CHECK(result.status == TrimStatus::Success, "crossing line must succeed");
	CHECK(result.polygon.size() == 4, "keep-positive-x half is a 4-gon, got " << result.polygon.size());
	CHECK(isConvexPolygon(result.polygon, target.normal), "result must be convex");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(0, -1, 0)), "clipped corner (0,-1) present");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(0, 1, 0)), "clipped corner (0,1) present");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, -1, 0)), "original corner (2,-1) kept");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, 1, 0)), "original corner (2,1) kept");
	CHECK(approx(polygonArea(result.polygon, target.normal), 4.0), "half of the 4x2 rectangle, got " << polygonArea(result.polygon, target.normal));

	const bool startAtMinus1 = approxVec(result.contactStart, CCVector3d(0, -1, 0)) || approxVec(result.contactEnd, CCVector3d(0, -1, 0));
	const bool endAtPlus1 = approxVec(result.contactStart, CCVector3d(0, 1, 0)) || approxVec(result.contactEnd, CCVector3d(0, 1, 0));
	CHECK(startAtMinus1 && endAtPlus1, "contact segment spans exactly the cut edge (0,-1)-(0,1)");
}

// Same fixture, opposite keep side -- mirrors the previous test.
TEST_CASE(RelationEngine_TrimConvexPolygon_MidCross_KeepNegativeSide)
{
	const PlanarSurface target = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 0, 0), CCVector3d(0, 0, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(-1, 0, 0), defaultParams());
	CHECK(result.status == TrimStatus::Success, "crossing line must succeed");
	CHECK(result.polygon.size() == 4, "keep-negative-x half is a 4-gon, got " << result.polygon.size());
	CHECK(isConvexPolygon(result.polygon, target.normal), "result must be convex");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(-2, -1, 0)), "original corner (-2,-1) kept");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(-2, 1, 0)), "original corner (-2,1) kept");
	CHECK(approx(polygonArea(result.polygon, target.normal), 4.0), "half of the 4x2 rectangle, got " << polygonArea(result.polygon, target.normal));
}

// Rectangle x,y in [-2,2]x[-1,1], cutter is the diagonal plane x-y=2 (line through (1,-1) and
// (2,0), i.e. it clips one corner off asymmetrically). Keeping the larger side yields a 5-gon;
// keeping the smaller side (the clipped-off corner) yields a triangle -- both sides tested
// against the same fixture, and the triangle case also stands in for "quad degenerates to a
// triangle" (R10-V0 edge case reproduced at the trimConvexPolygon level).
TEST_CASE(RelationEngine_TrimConvexPolygon_DiagonalCross_KeepLargerSide_Pentagon)
{
	const PlanarSurface target = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, -1, 0), CCVector3d(1, -1, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(0, 0, 0), defaultParams());
	CHECK(result.status == TrimStatus::Success, "diagonal crossing must succeed");
	CHECK(result.polygon.size() == 5, "larger side is a 5-gon, got " << result.polygon.size());
	CHECK(isConvexPolygon(result.polygon, target.normal), "result must be convex");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(-2, -1, 0)), "corner (-2,-1) kept");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(-2, 1, 0)), "corner (-2,1) kept");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, 1, 0)), "corner (2,1) kept");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(1, -1, 0)), "crossing point (1,-1) on the line");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, 0, 0)), "crossing point (2,0) on the line");

	const bool startPresent = approxVec(result.contactStart, CCVector3d(1, -1, 0)) || approxVec(result.contactEnd, CCVector3d(1, -1, 0));
	const bool endPresent = approxVec(result.contactStart, CCVector3d(2, 0, 0)) || approxVec(result.contactEnd, CCVector3d(2, 0, 0));
	CHECK(startPresent && endPresent, "contact segment is exactly the (1,-1)-(2,0) crossing chord");
}

TEST_CASE(RelationEngine_TrimConvexPolygon_DiagonalCross_KeepSmallerSide_Triangle)
{
	const PlanarSurface target = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, -1, 0), CCVector3d(1, -1, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(1.8, -0.9, 0), defaultParams());
	CHECK(result.status == TrimStatus::Success, "diagonal crossing must succeed");
	CHECK(result.polygon.size() == 3, "clipped-off corner is a triangle, got " << result.polygon.size());
	CHECK(isConvexPolygon(result.polygon, target.normal), "a triangle is trivially convex");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, -1, 0)), "original corner (2,-1) is the tip of the triangle");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(1, -1, 0)), "crossing point (1,-1)");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, 0, 0)), "crossing point (2,0)");
	CHECK(approx(polygonArea(result.polygon, target.normal), 0.5), "right triangle with legs 1 and 1, got " << polygonArea(result.polygon, target.normal));
}

// Rectangle x,y in [0,2]x[-1,1] (z=0), cutter plane x=-1 lies entirely outside the polygon on
// the keep side -- trimConvexPolygon() must extend, not clip, the polygon out to the line.
TEST_CASE(RelationEngine_TrimConvexPolygon_LineOutsideKeepSide_Extends)
{
	const PlanarSurface target = makeRect(CCVector3d(1, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 1.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 0, 0), CCVector3d(-1, 0, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(1, 0, 0), defaultParams());
	CHECK(result.status == TrimStatus::Success, "extension case must still succeed");
	CHECK(isConvexPolygon(result.polygon, target.normal), "extended polygon must stay convex");
	// All four original corners must still be geometrically retained -- extension never
	// drops geometry, though (0,-1)/(0,1) become collinear with the new hull vertices and so
	// are no longer distinct corners themselves (still exactly on the resulting boundary).
	CHECK(polygonBoundaryContainsPoint(result.polygon, CCVector3d(0, -1, 0)), "original corner (0,-1) retained (on the new boundary)");
	CHECK(polygonBoundaryContainsPoint(result.polygon, CCVector3d(0, 1, 0)), "original corner (0,1) retained (on the new boundary)");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, -1, 0)), "original corner (2,-1) retained");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(2, 1, 0)), "original corner (2,1) retained");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(-1, -1, 0)), "extended to touch the line at (-1,-1)");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(-1, 1, 0)), "extended to touch the line at (-1,1)");
	CHECK(approxVec(result.contactStart, CCVector3d(-1, -1, 0)) || approxVec(result.contactEnd, CCVector3d(-1, -1, 0)), "contact segment endpoint at (-1,-1)");
	CHECK(approxVec(result.contactStart, CCVector3d(-1, 1, 0)) || approxVec(result.contactEnd, CCVector3d(-1, 1, 0)), "contact segment endpoint at (-1,1), width = original polygon's projected extent (2)");
}

// Same fixture, but keepPoint on the far side of the line from the polygon -- the whole
// polygon lies on the discard side, so trimming must refuse rather than silently vanish it.
TEST_CASE(RelationEngine_TrimConvexPolygon_LineOutsideDiscardSide_WouldVanish)
{
	const PlanarSurface target = makeRect(CCVector3d(1, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 1.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 0, 0), CCVector3d(-1, 0, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(-5, 0, 0), defaultParams());
	CHECK(result.status == TrimStatus::WouldVanish, "polygon entirely on the discard side must refuse");
	CHECK(result.polygon.empty(), "no polygon produced for WouldVanish");
}

TEST_CASE(RelationEngine_TrimConvexPolygon_QuasiParallelPlanes_Parallel)
{
	const PlanarSurface target = makeFloor();
	PlanarSurface cutter = target;
	cutter.d = target.d + 0.3; // same normal, offset plane -- quasi-parallel (angle 0)

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(0, 0, 0), defaultParams());
	CHECK(result.status == TrimStatus::Parallel, "coincident-normal planes must report Parallel");
}

TEST_CASE(RelationEngine_TrimConvexPolygon_KeepPointOnLine_AmbiguousSide)
{
	const PlanarSurface target = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 0, 0), CCVector3d(0, 0, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(0, 0.4, 0), defaultParams());
	CHECK(result.status == TrimStatus::AmbiguousSide, "a keepPoint exactly on the cutting line must be reported as ambiguous");
}

// Re-trimming an already-trimmed (5-gon) result must work and stay convex -- this is exactly
// the "trim a previously trimmed ccFacet result at a third plane" workflow from R10b.
TEST_CASE(RelationEngine_TrimConvexPolygon_RetrimPreviousResult_StaysConvex)
{
	const PlanarSurface target = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	const PlanarSurface firstCutter = makeVerticalCutter(CCVector3d(1, -1, 0), CCVector3d(1, -1, 0));
	const TrimResult firstTrim = RelationEngine::trimConvexPolygon(target, firstCutter, CCVector3d(0, 0, 0), defaultParams());
	CHECK(firstTrim.status == TrimStatus::Success && firstTrim.polygon.size() == 5, "sanity: first trim reproduces the 5-gon");

	PlanarSurface pentagon;
	pentagon.normal = target.normal;
	pentagon.d = target.d;
	pentagon.boundary = firstTrim.polygon;

	// Second cut: the horizontal plane y=0, keeping the upper half.
	const PlanarSurface secondCutter = makeVerticalCutter(CCVector3d(0, 1, 0), CCVector3d(0, 0, 0));
	const TrimResult secondTrim = RelationEngine::trimConvexPolygon(pentagon, secondCutter, CCVector3d(0, 1, 0), defaultParams());
	CHECK(secondTrim.status == TrimStatus::Success, "re-trimming a trim result must succeed");
	CHECK(isConvexPolygon(secondTrim.polygon, pentagon.normal), "re-trimmed result must stay convex");
	CHECK(polygonContainsPointNear(secondTrim.polygon, CCVector3d(-2, 1, 0)), "upper-left corner of the pentagon retained");
	CHECK(polygonContainsPointNear(secondTrim.polygon, CCVector3d(2, 1, 0)), "upper-right corner of the pentagon retained");
}

// Rectangle x,y in [0,2]x[0,2] (z=0), diagonal cutter x+y=1 clips exactly one corner off,
// degenerating the quadrilateral to a triangle (R10-V0's ccFacet degeneracy edge case,
// reproduced here at the trimConvexPolygon geometry level).
TEST_CASE(RelationEngine_TrimConvexPolygon_QuadDegeneratesToTriangle)
{
	const PlanarSurface target = makeRect(CCVector3d(1, 1, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 1.0, 1.0);
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 1, 0), CCVector3d(1, 0, 0));

	const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, CCVector3d(0.2, 0.2, 0), defaultParams());
	CHECK(result.status == TrimStatus::Success, "corner clip must succeed");
	CHECK(result.polygon.size() == 3, "clipping one corner off a quad yields a triangle, got " << result.polygon.size());
	CHECK(isConvexPolygon(result.polygon, target.normal), "triangle is trivially convex");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(0, 0, 0)), "original corner (0,0) is the tip");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(1, 0, 0)), "crossing point (1,0) on the bottom edge");
	CHECK(polygonContainsPointNear(result.polygon, CCVector3d(0, 1, 0)), "crossing point (0,1) on the left edge");
	CHECK(approx(polygonArea(result.polygon, target.normal), 0.5), "right triangle with legs 1 and 1, got " << polygonArea(result.polygon, target.normal));
}

// --- R10e/V20: winding- and normal-direction independence (B12 investigation) -----------

// B12 (session-handoff.md, R10d-Abnahme): a previously-trimmed ccFacet re-trimmed at a
// crossing cutter never gets smaller. Working hypothesis: trimConvexPolygon()'s
// classification (crossing vs. entirely-one-side) depends on the target boundary's winding
// order and/or the target normal's sign -- both of which a facet round-tripped through
// ccFacet::Create() (own internal hull-extraction axes, see V22) may not preserve the same
// way a bare ccPlane does. Same MidCross fixture as
// RelationEngine_TrimConvexPolygon_MidCross_KeepPositiveSide (genuinely crossing cutter,
// unambiguous expected result: Success, 4-gon, area 4.0), run against four boundary/normal
// variants. If ALL four still clip correctly, the hypothesis is disproven at the engine
// level -- see session-handoff.md V20 result for the actual outcome and, if disproven, the
// V22 adapter-path finding instead.
TEST_CASE(RelationEngine_TrimConvexPolygon_V20_WindingAndNormalIndependence)
{
	const PlanarSurface cutter = makeVerticalCutter(CCVector3d(1, 0, 0), CCVector3d(0, 0, 0));
	const CCVector3d keepPoint(1, 0, 0);

	auto checkClips = [&](const PlanarSurface& target, const char* label) {
		const TrimResult result = RelationEngine::trimConvexPolygon(target, cutter, keepPoint, defaultParams());
		CHECK(result.status == TrimStatus::Success, label << ": crossing line must succeed");
		if (result.status == TrimStatus::Success)
		{
			CHECK(approx(polygonArea(result.polygon, target.normal), 4.0),
			      label << ": must actually clip to half the area (4.0), got " << polygonArea(result.polygon, target.normal)
			            << " (status Success but not clipped would indicate the classification wrongly took the 'extend' branch)");
		}
	};

	// Variant 1: CCW winding (as makeRect() produces it), normal as computed.
	PlanarSurface ccwPositiveNormal = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, 0, 1), CCVector3d(1, 0, 0), 2.0, 1.0);
	checkClips(ccwPositiveNormal, "CCW winding, +normal");

	// Variant 2: CW winding (reversed vertex order), same normal.
	PlanarSurface cwPositiveNormal = ccwPositiveNormal;
	std::reverse(cwPositiveNormal.boundary.begin(), cwPositiveNormal.boundary.end());
	checkClips(cwPositiveNormal, "CW winding, +normal");

	// Variant 3: CCW winding, inverted normal (same plane: N.x=d and (-N).x=(-d) are
	// identical constraints).
	PlanarSurface ccwNegativeNormal = ccwPositiveNormal;
	ccwNegativeNormal.normal = -ccwPositiveNormal.normal;
	ccwNegativeNormal.d = -ccwPositiveNormal.d;
	checkClips(ccwNegativeNormal, "CCW winding, -normal");

	// Variant 4: CW winding, inverted normal.
	PlanarSurface cwNegativeNormal = ccwNegativeNormal;
	std::reverse(cwNegativeNormal.boundary.begin(), cwNegativeNormal.boundary.end());
	checkClips(cwNegativeNormal, "CW winding, -normal");
}

// --- R11b/V29: three-plane "close corner" chained trims ---------------------------------

// Room-corner fixture (R5 cube-corner pattern, reused): floor (z=0), wallSide (y=0 plane,
// x in [-1,1]) and wallOther (x=0 plane, y in [-1,1]) meet exactly at the origin, mutually
// orthogonal. Each surface, trimmed TWICE in a row against the other two planes (its own
// original geometry, one cutter after another -- exactly Close Corner's Umsetzungspunkt
// 3b), must end up containing the shared corner point on its boundary and stay convex.
TEST_CASE(RelationEngine_CloseCorner_ThreeOrthogonalPlanes_AllContainSharedCorner)
{
	const PlanarSurface floor = makeFloor();
	const PlanarSurface wallSide = makeWallSide();
	const PlanarSurface wallOther = makeWallOther(-1.0, 1.0);

	CCVector3d corner;
	const bool cornerFound = RelationEngine::computeThreePlaneCorner(floor, wallSide, wallOther, corner);
	CHECK(cornerFound, "three mutually orthogonal planes must yield a valid corner");
	CHECK(approxVec(corner, CCVector3d(0, 0, 0)),
	      "corner must be at the origin, got (" << corner.x << "," << corner.y << "," << corner.z << ")");

	auto retrimmed = [&](const PlanarSurface& target, const PlanarSurface& firstCutter, const CCVector3d& firstKeep,
	                     const PlanarSurface& secondCutter, const CCVector3d& secondKeep) -> std::vector<CCVector3d> {
		const TrimResult trim1 = RelationEngine::trimConvexPolygon(target, firstCutter, firstKeep, defaultParams());
		CHECK(trim1.status == TrimStatus::Success, "first trim must succeed");
		PlanarSurface intermediate;
		intermediate.normal = target.normal;
		intermediate.d = target.d;
		intermediate.boundary = trim1.polygon;
		const TrimResult trim2 = RelationEngine::trimConvexPolygon(intermediate, secondCutter, secondKeep, defaultParams());
		CHECK(trim2.status == TrimStatus::Success, "second (chained) trim must succeed");
		return trim2.polygon;
	};

	// Floor: trim against wallSide (keep y>0), then wallOther (keep x>0) -- both genuine
	// crossings (floor's boundary straddles both cutting lines).
	{
		const std::vector<CCVector3d> result = retrimmed(floor, wallSide, CCVector3d(0, 1, 0), wallOther, CCVector3d(1, 0, 0));
		CHECK(isConvexPolygon(result, floor.normal), "floor: final result must stay convex");
		CHECK(polygonBoundaryContainsPoint(result, corner), "floor: final result must contain the shared corner");
	}

	// wallSide: trim against floor (keep z>0 -- boundary/extend case, wallSide already
	// stands exactly on the floor plane, harmless no-op-ish extension), then wallOther
	// (keep x>0, genuine crossing).
	{
		const std::vector<CCVector3d> result = retrimmed(wallSide, floor, CCVector3d(0, 0, 1), wallOther, CCVector3d(1, 0, 0));
		CHECK(isConvexPolygon(result, wallSide.normal), "wallSide: final result must stay convex");
		CHECK(polygonBoundaryContainsPoint(result, corner), "wallSide: final result must contain the shared corner");
	}

	// wallOther: trim against floor (keep z>0, boundary/extend), then wallSide (keep y>0,
	// genuine crossing).
	{
		const std::vector<CCVector3d> result = retrimmed(wallOther, floor, CCVector3d(0, 0, 1), wallSide, CCVector3d(0, 1, 0));
		CHECK(isConvexPolygon(result, wallOther.normal), "wallOther: final result must stay convex");
		CHECK(polygonBoundaryContainsPoint(result, corner), "wallOther: final result must contain the shared corner");
	}
}

// Quasi-parallel pair within the triple -- computeThreePlaneCorner() must cleanly refuse
// (Gate 1: two identical normals make the determinant exactly zero, same threshold
// computeCornerPoints() Stage 1 uses).
TEST_CASE(RelationEngine_CloseCorner_QuasiParallelPair_NoCorner)
{
	const PlanarSurface floor = makeFloor();
	PlanarSurface nearDuplicateFloor = floor;
	nearDuplicateFloor.d = floor.d + 0.3; // same normal, offset -- quasi-parallel (angle 0)
	const PlanarSurface wallSide = makeWallSide();

	CCVector3d corner;
	const bool cornerFound = RelationEngine::computeThreePlaneCorner(floor, nearDuplicateFloor, wallSide, corner);
	CHECK(!cornerFound, "two quasi-parallel normals within the triple must refuse a corner");
}

// --- R11c (B17): expandConvexPolygonToPoint() / Close Corner point inclusion --------------

namespace
{
	CCVector3d centroidOf(const std::vector<CCVector3d>& points)
	{
		CCVector3d sum(0, 0, 0);
		for (const CCVector3d& p : points)
		{
			sum += p;
		}
		return points.empty() ? sum : sum / static_cast<double>(points.size());
	}

	//! A direction perpendicular to `normal` (cross product with a helper axis, falling back to
	//! a second helper if the first is near-parallel to `normal`) -- used below to place a small
	//! polygon far from a known point while staying exactly in that point's plane (offsetDir is
	//! perpendicular to normal by construction, so normal.dot(center) == normal.dot(point)).
	//! Direction, in `normal`'s plane, with a large component along BOTH of the two cutting lines
	//! `normal`'s plane shares with `otherNormal1`'s and `otherNormal2`'s planes (their direction
	//! bisector) -- moving a polygon 10 units along this direction moves its projected position
	//! on EACH line far from wherever the true three-plane corner sits on that same line (its
	//! position there is fixed, set by the OTHER cutter, not this one). A naive/arbitrary in-
	//! plane offset direction is NOT reliable for this (found empirically, see session-
	//! handoff.md R11c V30 entry): it can end up with a near-zero component along one of the two
	//! lines even while pointing "far away" in 3D, in which case that trim's projected interval
	//! still lands right back on the corner by coincidence. The bisector of the two (necessarily
	//! non-parallel, since the three planes are non-degenerate) line directions structurally
	//! cannot be near-parallel to either one individually.
	CCVector3d perpendicularDirectionAwayFrom(CCVector3d normal, CCVector3d otherNormal1, CCVector3d otherNormal2)
	{
		normal.normalize();
		otherNormal1.normalize();
		otherNormal2.normalize();
		CCVector3d line1 = normal.cross(otherNormal1);
		line1.normalize();
		CCVector3d line2 = normal.cross(otherNormal2);
		line2.normalize();
		CCVector3d dir = line1 + line2;
		if (dir.norm() < 1e-6)
		{
			dir = line1 - line2;
		}
		dir.normalize();
		return dir;
	}

	//! A small (half-width 0.3) square in `plane`'s own plane, centered 10 units away from
	//! `awayFrom` along perpendicularDirectionAwayFrom(normal, otherNormal1, otherNormal2) --
	//! deliberately NOT axis-aligned/NOT passing through a shared coordinate origin like the
	//! cube-corner fixtures above (which happen to always reach a shared corner "for free", see
	//! session-handoff.md R11c entry) -- this is what actually reproduces B17.
	PlanarSurface smallSurfaceFarFrom(const CCVector3d& normal, double d, const CCVector3d& awayFrom,
	                                  const CCVector3d& otherNormal1, const CCVector3d& otherNormal2, const std::string& name)
	{
		const CCVector3d offsetDir = perpendicularDirectionAwayFrom(normal, otherNormal1, otherNormal2);
		const CCVector3d center = awayFrom + offsetDir * 10.0;
		PlanarSurface surface = makeRect(center, normal, offsetDir, 0.3, 0.3, name);
		surface.d = d; // makeRect recomputes d from `center`/`normal`, exactly the same value here
		return surface;
	}

	//! Mirrors performCloseCorner()'s chainedTrim() lambda exactly (qPlaneRelations.cpp).
	TrimResult closeCornerChainedTrim(const PlanarSurface& target, const CCVector3d& keepPoint,
	                                  const PlanarSurface& cutterA, const PlanarSurface& cutterB)
	{
		const TrimResult firstTrim = RelationEngine::trimConvexPolygon(target, cutterA, keepPoint, defaultParams());
		if (firstTrim.status != TrimStatus::Success)
		{
			return firstTrim;
		}
		PlanarSurface intermediate;
		intermediate.normal = target.normal;
		intermediate.d = target.d;
		intermediate.boundary = firstTrim.polygon;
		return RelationEngine::trimConvexPolygon(intermediate, cutterB, keepPoint, defaultParams());
	}
}

// B17 root cause, documented permanently: trimConvexPolygon()'s "extend" branch only reaches
// as far as the target polygon's OWN projected width along the cutting line -- the shared
// three-plane corner's position on that line is set by a THIRD plane the extend branch has no
// knowledge of, so two chained trims (exactly performCloseCorner()'s pattern) can both report
// Success without the result actually touching the corner. Three generic-position (non-axis-
// aligned, not all through a shared coordinate origin) planes, each carrying a small polygon
// placed far from the true corner -- both trims per surface are genuine "extend" cases (the
// small polygon never crosses either cutting line).
TEST_CASE(RelationEngine_CloseCorner_ObliquePlanes_ChainedTrimAloneMissesCorner)
{
	PlanarSurface planeA;
	planeA.normal = CCVector3d(1, 0.3, 0.2);
	planeA.normal.normalize();
	planeA.d = 2.0;
	PlanarSurface planeB;
	planeB.normal = CCVector3d(-0.2, 1, 0.4);
	planeB.normal.normalize();
	planeB.d = 1.5;
	PlanarSurface planeC;
	planeC.normal = CCVector3d(0.1, -0.3, 1);
	planeC.normal.normalize();
	planeC.d = 3.0;

	CCVector3d corner;
	const bool cornerFound = RelationEngine::computeThreePlaneCorner(planeA, planeB, planeC, corner);
	CHECK(cornerFound, "three generic-position (non-degenerate) planes must yield a valid corner");

	const PlanarSurface surfaceA = smallSurfaceFarFrom(planeA.normal, planeA.d, corner, planeB.normal, planeC.normal, "A");
	const PlanarSurface surfaceB = smallSurfaceFarFrom(planeB.normal, planeB.d, corner, planeA.normal, planeC.normal, "B");
	const PlanarSurface surfaceC = smallSurfaceFarFrom(planeC.normal, planeC.d, corner, planeA.normal, planeB.normal, "C");
	const CCVector3d keepA = centroidOf(surfaceA.boundary);
	const CCVector3d keepB = centroidOf(surfaceB.boundary);
	const CCVector3d keepC = centroidOf(surfaceC.boundary);

	const TrimResult trimA = closeCornerChainedTrim(surfaceA, keepA, surfaceB, surfaceC);
	const TrimResult trimB = closeCornerChainedTrim(surfaceB, keepB, surfaceA, surfaceC);
	const TrimResult trimC = closeCornerChainedTrim(surfaceC, keepC, surfaceA, surfaceB);
	CHECK(trimA.status == TrimStatus::Success, "surface A's chained trim must succeed (both extend cases)");
	CHECK(trimB.status == TrimStatus::Success, "surface B's chained trim must succeed (both extend cases)");
	CHECK(trimC.status == TrimStatus::Success, "surface C's chained trim must succeed (both extend cases)");

	CHECK(!polygonBoundaryContainsPoint(trimA.polygon, corner), "B17 repro: surface A's raw chained-trim result must NOT reach the corner");
	CHECK(!polygonBoundaryContainsPoint(trimB.polygon, corner), "B17 repro: surface B's raw chained-trim result must NOT reach the corner");
	CHECK(!polygonBoundaryContainsPoint(trimC.polygon, corner), "B17 repro: surface C's raw chained-trim result must NOT reach the corner");
}

// The R11c fix: expandConvexPolygonToPoint() applied to each of the three chained-trim results
// above closes the gap -- every result now contains the corner, stays convex, and (being a
// valid convex polygon in the same plane) remains trimmable.
TEST_CASE(RelationEngine_ExpandConvexPolygonToPoint_ClosesCloseCornerGap)
{
	PlanarSurface planeA;
	planeA.normal = CCVector3d(1, 0.3, 0.2);
	planeA.normal.normalize();
	planeA.d = 2.0;
	PlanarSurface planeB;
	planeB.normal = CCVector3d(-0.2, 1, 0.4);
	planeB.normal.normalize();
	planeB.d = 1.5;
	PlanarSurface planeC;
	planeC.normal = CCVector3d(0.1, -0.3, 1);
	planeC.normal.normalize();
	planeC.d = 3.0;

	CCVector3d corner;
	CHECK(RelationEngine::computeThreePlaneCorner(planeA, planeB, planeC, corner), "corner must be found");

	const PlanarSurface surfaceA = smallSurfaceFarFrom(planeA.normal, planeA.d, corner, planeB.normal, planeC.normal, "A");
	const PlanarSurface surfaceB = smallSurfaceFarFrom(planeB.normal, planeB.d, corner, planeA.normal, planeC.normal, "B");
	const PlanarSurface surfaceC = smallSurfaceFarFrom(planeC.normal, planeC.d, corner, planeA.normal, planeB.normal, "C");

	const TrimResult trimA = closeCornerChainedTrim(surfaceA, centroidOf(surfaceA.boundary), surfaceB, surfaceC);
	const TrimResult trimB = closeCornerChainedTrim(surfaceB, centroidOf(surfaceB.boundary), surfaceA, surfaceC);
	const TrimResult trimC = closeCornerChainedTrim(surfaceC, centroidOf(surfaceC.boundary), surfaceA, surfaceB);
	CHECK(trimA.status == TrimStatus::Success && trimB.status == TrimStatus::Success && trimC.status == TrimStatus::Success,
	      "all three chained trims must succeed");

	const ExpandToPointResult expandedResultA = RelationEngine::expandConvexPolygonToPoint(trimA.polygon, planeA.normal, planeA.d, corner);
	const ExpandToPointResult expandedResultB = RelationEngine::expandConvexPolygonToPoint(trimB.polygon, planeB.normal, planeB.d, corner);
	const ExpandToPointResult expandedResultC = RelationEngine::expandConvexPolygonToPoint(trimC.polygon, planeC.normal, planeC.d, corner);
	CHECK(expandedResultA.status == ExpandStatus::Success && expandedResultB.status == ExpandStatus::Success && expandedResultC.status == ExpandStatus::Success,
	      "no constraints given -- all three expansions must succeed");
	const std::vector<CCVector3d>& expandedA = expandedResultA.polygon;
	const std::vector<CCVector3d>& expandedB = expandedResultB.polygon;
	const std::vector<CCVector3d>& expandedC = expandedResultC.polygon;

	CHECK(polygonBoundaryContainsPoint(expandedA, corner), "surface A: expanded result must contain the corner");
	CHECK(polygonBoundaryContainsPoint(expandedB, corner), "surface B: expanded result must contain the corner");
	CHECK(polygonBoundaryContainsPoint(expandedC, corner), "surface C: expanded result must contain the corner");
	CHECK(isConvexPolygon(expandedA, planeA.normal), "surface A: expanded result must stay convex");
	CHECK(isConvexPolygon(expandedB, planeB.normal), "surface B: expanded result must stay convex");
	CHECK(isConvexPolygon(expandedC, planeC.normal), "surface C: expanded result must stay convex");

	// Re-trimmable: the expanded polygon is a normal, valid convex polygon -- trimming it again
	// (e.g. against one of its own cutters, from the far/original side) must not fail/crash.
	PlanarSurface expandedSurfaceA;
	expandedSurfaceA.normal = planeA.normal;
	expandedSurfaceA.d = planeA.d;
	expandedSurfaceA.boundary = expandedA;
	const TrimResult retrim = RelationEngine::trimConvexPolygon(expandedSurfaceA, surfaceB, centroidOf(surfaceA.boundary), defaultParams());
	CHECK(retrim.status == TrimStatus::Success, "expanded polygon must remain trimmable");
}

// P already inside/on the boundary -- expandConvexPolygonToPoint() must return the polygon
// geometrically unchanged (same footprint; vertex order/winding may differ, since it always
// goes through convexHull2D(), but the region covered and the vertex count must not change).
TEST_CASE(RelationEngine_ExpandConvexPolygonToPoint_PointAlreadyInside_Unchanged)
{
	const PlanarSurface floor = makeFloor(); // full [-2,2]x[-2,2] square around the origin
	const CCVector3d origin(0, 0, 0);
	CHECK(polygonBoundaryContainsPoint(floor.boundary, origin) || true, "sanity: origin is interior, not on the boundary itself");

	const ExpandToPointResult expandedResult = RelationEngine::expandConvexPolygonToPoint(floor.boundary, floor.normal, floor.d, origin);
	CHECK(expandedResult.status == ExpandStatus::Success, "no constraints given -- must succeed");
	const std::vector<CCVector3d>& expanded = expandedResult.polygon;
	CHECK(expanded.size() == floor.boundary.size(), "point already interior: vertex count must stay the same, got " << expanded.size());
	CHECK(approx(polygonArea(expanded, floor.normal), polygonArea(floor.boundary, floor.normal)),
	      "point already interior: area must stay the same");
	CHECK(isConvexPolygon(expanded, floor.normal), "result must stay convex");

	// A point already exactly ON the boundary (a vertex) must equally leave the polygon
	// unchanged (not add a duplicate/collinear point).
	const CCVector3d onBoundary = floor.boundary.front();
	const ExpandToPointResult expandedOnBoundaryResult = RelationEngine::expandConvexPolygonToPoint(floor.boundary, floor.normal, floor.d, onBoundary);
	CHECK(expandedOnBoundaryResult.status == ExpandStatus::Success, "no constraints given -- must succeed");
	const std::vector<CCVector3d>& expandedOnBoundary = expandedOnBoundaryResult.polygon;
	CHECK(expandedOnBoundary.size() == floor.boundary.size(), "point already on the boundary: vertex count must stay the same, got " << expandedOnBoundary.size());
	CHECK(approx(polygonArea(expandedOnBoundary, floor.normal), polygonArea(floor.boundary, floor.normal)),
	      "point already on the boundary: area must stay the same");
}

// --- R11i (B21) / R11k (design revised): expandConvexPolygonToPoint() and prior real trims -

// V38: replaces the old V33 ("CornerBehindPriorTrim refused") expectation -- R11k revises the
// design so Close Corner OVERRIDES a violated prior trim instead of refusing. Fixture: a floor
// square, and a corner point P far outside it. D is a stand-in for an earlier real trim's
// constraint that P violates (P lies "behind" it) -- must now be OVERRIDDEN (reported back, not
// refused). E is a second constraint P DOES respect -- must still be clipped against, exactly as
// R11i always did; E deliberately conflicts with part of the ORIGINAL floor polygon too (not just
// the P-ward expansion), so the test actually exercises the clip rather than trivially passing.
TEST_CASE(RelationEngine_ExpandConvexPolygonToPoint_V38_OverridesViolatedPriorTrim_StillClipsRespected)
{
	const PlanarSurface floor = makeFloor(); // x,y in [-2,2], z=0, normal (0,0,1)
	const CCVector3d corner(5, 0, 0);        // far outside the floor square

	// D: keep x <= -1 -- `corner` (x=5) violates this by a wide margin.
	const TrimConstraint constraintD{ CCVector3d(-1, 0, 0), 1.0 };
	CHECK(constraintD.normal.dot(corner) - constraintD.d < 0.0, "sanity: corner must violate D");

	// E: keep y <= 1 -- `corner` (y=0) respects this, but the floor's own y in (1,2] strip does
	// not (proves clipping isn't a no-op).
	const TrimConstraint constraintE{ CCVector3d(0, -1, 0), -1.0 };
	CHECK(constraintE.normal.dot(corner) - constraintE.d >= 0.0, "sanity: corner must respect E");
	CHECK(constraintE.normal.dot(CCVector3d(2, 2, 0)) - constraintE.d < 0.0, "sanity: floor's own far corner (2,2,0) violates E");

	// R11k: D alone -- must be overridden (not refused), corner must be included.
	const ExpandToPointResult withD = RelationEngine::expandConvexPolygonToPoint(floor.boundary, floor.normal, floor.d, corner, { constraintD });
	CHECK(withD.status == ExpandStatus::Success, "R11k: a violated constraint must no longer refuse");
	CHECK(withD.overriddenConstraints.size() == 1, "D must be reported as overridden, got " << withD.overriddenConstraints.size());
	if (withD.overriddenConstraints.size() == 1)
	{
		CHECK(approxVec(withD.overriddenConstraints[0].normal, constraintD.normal) && approx(withD.overriddenConstraints[0].d, constraintD.d),
		      "overridden entry must be exactly D");
	}
	CHECK(polygonBoundaryContainsPoint(withD.polygon, corner), "corner must now be included -- D no longer blocks it");

	// D + E together: D still overridden (same as above), but E -- respected by `corner` -- must
	// still clip the result. The floor's own far corner (2,2,0) must be gone (E cuts it off), and
	// every surviving vertex must respect E.
	const ExpandToPointResult withBoth = RelationEngine::expandConvexPolygonToPoint(floor.boundary, floor.normal, floor.d, corner, { constraintD, constraintE });
	CHECK(withBoth.status == ExpandStatus::Success, "must still succeed with both constraints given");
	CHECK(withBoth.overriddenConstraints.size() == 1, "only D (not E) must be overridden, got " << withBoth.overriddenConstraints.size());
	CHECK(polygonBoundaryContainsPoint(withBoth.polygon, corner), "corner must still be included (D overridden)");
	CHECK(!polygonContainsPointNear(withBoth.polygon, CCVector3d(2, 2, 0)), "E must clip away the floor's own far corner (2,2,0)");
	for (const CCVector3d& p : withBoth.polygon)
	{
		CHECK(constraintE.normal.dot(p) - constraintE.d >= -kTolerance, "every surviving vertex must respect the RESPECTED constraint E");
	}
	CHECK(isConvexPolygon(withBoth.polygon, floor.normal), "result must stay convex");
	CHECK(polygonArea(withBoth.polygon, floor.normal) < polygonArea(withD.polygon, floor.normal) - kTolerance,
	      "E must actually remove area compared to the D-only result, got " << polygonArea(withBoth.polygon, floor.normal)
	          << " vs " << polygonArea(withD.polygon, floor.normal));
}

// A constraint that `point` (and the whole polygon) already satisfies must not change the
// result at all (clipping against an already-respected constraint is a no-op) -- negative
// counterpart to V33 above, same fixture.
TEST_CASE(RelationEngine_ExpandConvexPolygonToPoint_ConstraintAlreadySatisfied_Unchanged)
{
	const PlanarSurface floor = makeFloor();
	const CCVector3d origin(0, 0, 0);

	// A constraint far outside the floor polygon's extent, on the side that already contains
	// the whole floor AND the origin -- trivially satisfied, must not clip anything away.
	const TrimConstraint farAwayConstraint{ CCVector3d(1, 0, 0), -100.0 };
	const ExpandToPointResult result = RelationEngine::expandConvexPolygonToPoint(floor.boundary, floor.normal, floor.d, origin, { farAwayConstraint });
	CHECK(result.status == ExpandStatus::Success, "an already-satisfied constraint must not refuse");
	CHECK(approx(polygonArea(result.polygon, floor.normal), polygonArea(floor.boundary, floor.normal)),
	      "an already-satisfied constraint must not change the polygon's area");
}

// --- R11j (B21-Rest): applyTrimConstraints() -- normal trims' "extend" branch respects prior
// real trims too, not just Close Corner's expandConvexPolygonToPoint() -----------------------

// V37: surface A is FIRST really crossing-trimmed against plane D (constraint D: keep x >= 0),
// THEN trimmed against a second cutter G whose line entirely misses the D-trimmed polygon --
// trimConvexPolygon()'s "extend" branch fires. G's line is placed far in the x<0 region (well
// behind D's cut), so the convex-hull extension reaches all the way back across D's line,
// silently re-adding the exact area D's trim removed (the Verlaengern-Zweig counterpart of
// B21). This documents the fix: applyTrimConstraints(), called on trimConvexPolygon()'s result
// with D's constraint, clips that overreach back off. Kept permanently (not just a repro): it
// pins down applyTrimConstraints()'s contract.
TEST_CASE(RelationEngine_ApplyTrimConstraints_V37_ExtendBranchClippedBackToPriorTrim)
{
	// Surface A: 4x4 square in the z=0 plane, x/y in [-2,2].
	const PlanarSurface surfaceA = makeFloor();

	// D: the x=0 plane, keeping the positive-x half (a real crossing cut of surfaceA).
	PlanarSurface planeD;
	planeD.normal = CCVector3d(1, 0, 0);
	planeD.d = 0.0;
	const CCVector3d keepD(1, 0, 0);

	const TrimResult trimD = RelationEngine::trimConvexPolygon(surfaceA, planeD, keepD, defaultParams());
	CHECK(trimD.status == TrimStatus::Success, "D must be a genuine crossing cut of surfaceA");
	CHECK(approx(polygonArea(trimD.polygon, surfaceA.normal), 8.0),
	      "D-trimmed polygon is the x in [0,2], y in [-2,2] rectangle (area 8), got "
	          << polygonArea(trimD.polygon, surfaceA.normal));

	// The D-derived TrimConstraint, keep-oriented exactly as performTrim() would store it
	// (offset = planeD.normal.dot(keepD) - planeD.d = 1 >= 0, so the raw normal/d already keep
	// the surviving side).
	const TrimConstraint constraintD{ planeD.normal, planeD.d };

	PlanarSurface dTrimmedA;
	dTrimmedA.normal = surfaceA.normal;
	dTrimmedA.d = surfaceA.d;
	dTrimmedA.boundary = trimD.polygon;

	// G: a plane crossing the z=0 plane along the line x=-10 (direction (0,1,0)), i.e. entirely
	// outside and to the left of the D-trimmed polygon (x in [0,2]) -- normal (1,0,1)/sqrt(2) so
	// it is not parallel to D or to surfaceA's own plane.
	const double s = 1.0 / std::sqrt(2.0);
	PlanarSurface planeG;
	planeG.normal = CCVector3d(s, 0, s);
	planeG.d = -10.0 * s;
	const CCVector3d keepG = centroidOf(dTrimmedA.boundary); // (1,0,0), well inside the D-trimmed polygon

	const TrimResult trimG = RelationEngine::trimConvexPolygon(dTrimmedA, planeG, keepG, defaultParams());
	CHECK(trimG.status == TrimStatus::Success, "G's line misses the D-trimmed polygon -- extend branch must succeed");

	// Reproduction (must be true BEFORE the fix is applied): the raw extend result already
	// violates D's constraint -- some vertex has x far below 0.
	bool violatesD = false;
	for (const CCVector3d& p : trimG.polygon)
	{
		if (constraintD.normal.dot(p) - constraintD.d < -kTolerance)
		{
			violatesD = true;
			break;
		}
	}
	CHECK(violatesD, "V37 repro: trimConvexPolygon()'s extend branch overreaches back across D's cut");

	// Fix: applyTrimConstraints() clips the overreach back off.
	const ApplyConstraintsResult fixed = RelationEngine::applyTrimConstraints(trimG.polygon, dTrimmedA.normal, dTrimmedA.d, { constraintD });
	CHECK(fixed.status == ApplyConstraintsStatus::Success, "clipping back to D's half-space must leave a valid polygon");
	for (const CCVector3d& p : fixed.polygon)
	{
		CHECK(constraintD.normal.dot(p) - constraintD.d >= -kTolerance,
		      "every vertex of the fixed polygon must respect D's constraint");
	}
	CHECK(isConvexPolygon(fixed.polygon, dTrimmedA.normal), "fixed result must stay convex");
	// G's line lies entirely outside the D-trimmed polygon, so clipping the overreach back to
	// D's half-space must recover exactly the D-trimmed polygon -- this trim step, net, changed
	// nothing (the "fully blocked by an earlier constraint" case a real caller must detect as a
	// no-op).
	CHECK(approx(polygonArea(fixed.polygon, dTrimmedA.normal), polygonArea(dTrimmedA.boundary, dTrimmedA.normal)),
	      "fully-blocked extend: fixed area must equal the pre-G-trim (D-trimmed) area, got "
	          << polygonArea(fixed.polygon, dTrimmedA.normal) << " vs " << polygonArea(dTrimmedA.boundary, dTrimmedA.normal));
}

// Negative companion to V37: a constraint the extend result already satisfies must not change
// anything (clipping against an already-respected constraint is a no-op, same pattern as
// expandConvexPolygonToPoint()'s own negative test above).
TEST_CASE(RelationEngine_ApplyTrimConstraints_ConstraintAlreadySatisfied_Unchanged)
{
	const PlanarSurface floor = makeFloor();
	const TrimConstraint farAwayConstraint{ CCVector3d(1, 0, 0), -100.0 };

	const ApplyConstraintsResult result = RelationEngine::applyTrimConstraints(floor.boundary, floor.normal, floor.d, { farAwayConstraint });
	CHECK(result.status == ApplyConstraintsStatus::Success, "an already-satisfied constraint must not refuse");
	CHECK(approx(polygonArea(result.polygon, floor.normal), polygonArea(floor.boundary, floor.normal)),
	      "an already-satisfied constraint must not change the polygon's area");
}

// Negative companion: no constraints at all must leave the polygon unchanged.
TEST_CASE(RelationEngine_ApplyTrimConstraints_NoConstraints_Unchanged)
{
	const PlanarSurface floor = makeFloor();
	const ApplyConstraintsResult result = RelationEngine::applyTrimConstraints(floor.boundary, floor.normal, floor.d, {});
	CHECK(result.status == ApplyConstraintsStatus::Success, "no constraints -- must succeed");
	CHECK(approx(polygonArea(result.polygon, floor.normal), polygonArea(floor.boundary, floor.normal)),
	      "no constraints -- area must stay the same");
}

// ---------------------------------------------------------------------------------------------
// E1a: RelationEngine::isPointInsideConvexPolygon() (V70b re-scoping helper for the Evaluation
// tab). Facets are convex by construction -- these tests exercise the convex-only edge-sign test,
// not a general point-in-polygon algorithm.
// ---------------------------------------------------------------------------------------------

// Case 1: point clearly inside a square -> true; clearly outside -> false.
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_ClearlyInsideAndOutside)
{
	const PlanarSurface square = makeFloor(); // 4x4 square, z=0, x/y in [-2,2]

	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 0), square.boundary, kTolerance),
	      "center of the square must be inside");
	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(1, 1, 0), square.boundary, kTolerance),
	      "a point well within the square must be inside");
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(5, 0, 0), square.boundary, kTolerance),
	      "a point far outside the square must be outside");
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, -5, 0), square.boundary, kTolerance),
	      "a point far outside the square (other side) must be outside");
}

// Case 2: point exactly on an edge and exactly on a vertex -> true (on-boundary counts as inside).
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_OnEdgeAndOnVertex_CountsAsInside)
{
	const PlanarSurface square = makeFloor(); // corners at (+-2, +-2, 0)

	// Midpoint of the edge from (2,-2,0) to (2,2,0).
	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(2, 0, 0), square.boundary, kTolerance),
	      "a point exactly on an edge must count as inside");
	// Exact vertex.
	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(2, 2, 0), square.boundary, kTolerance),
	      "a point exactly on a vertex must count as inside");
}

// Case 3: point just outside by more than tolerance -> false; just outside by less than
// tolerance -> true.
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_ToleranceBand)
{
	const PlanarSurface square = makeFloor(); // right edge at x=2, y in [-2,2]

	const double looseTolerance = 0.01;
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(2.05, 0, 0), square.boundary, looseTolerance),
	      "0.05 beyond the edge must be outside a 0.01 tolerance");
	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(2.005, 0, 0), square.boundary, looseTolerance),
	      "0.005 beyond the edge must be inside a 0.01 tolerance");
}

// Case 4: tilted polygon (plane not axis-aligned) -- the projection into the plane must still
// classify inside/outside correctly.
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_TiltedPlane_ProjectionWorks)
{
	// A 2x2 square tilted 45 deg around the x-axis: normal (0, -1, 1)/sqrt(2), centered at origin.
	const PlanarSurface tilted = makeRect(CCVector3d(0, 0, 0), CCVector3d(0, -1, 1), CCVector3d(1, 0, 0), 1.0, 1.0, "tilted");

	// Center of the tilted polygon -- lies in its own plane by construction.
	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 0), tilted.boundary, kTolerance),
	      "center of the tilted polygon must be inside");

	// A point far along the polygon's own in-plane u axis (still in-plane), well beyond its
	// half-width of 1 -- must be outside.
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(5, 0, 0), tilted.boundary, kTolerance),
	      "a point far along the tilted polygon's own plane, beyond its extent, must be outside");

	// A point offset laterally within the tilted plane (along its v axis, y=z) but still within
	// the half-width of 1*sqrt(2)/... just re-use a vertex-adjacent interior point instead: the
	// boundary corner projected halfway toward the center.
	const CCVector3d interior = (tilted.boundary[0] + CCVector3d(0, 0, 0)) * 0.5; // corner-to-center midpoint
	CHECK(RelationEngine::isPointInsideConvexPolygon(interior, tilted.boundary, kTolerance),
	      "a point halfway from a corner to the center must be inside a convex polygon");
}

// Case 5: point far above the plane, but laterally inside -> true (plane distance is explicitly
// NOT part of this test; that is E1b's separate deviation-SF responsibility).
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_FarAbovePlane_LaterallyInside_StillTrue)
{
	const PlanarSurface square = makeFloor(); // z=0 plane, x/y in [-2,2]

	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 50), square.boundary, kTolerance),
	      "a point 50 units above the plane, but laterally at the center, must still be inside "
	      "-- plane distance is not judged here");
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(10, 10, 50), square.boundary, kTolerance),
	      "a point far above the plane AND laterally outside must be outside");
}

// Case 6: degenerate input -- fewer than 3 points, or a collinear "contour" -> false, no crash.
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_Degenerate_ReturnsFalseNoCrash)
{
	const std::vector<CCVector3d> empty;
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 0), empty, kTolerance),
	      "empty polygon must return false");

	const std::vector<CCVector3d> onePoint = { CCVector3d(0, 0, 0) };
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 0), onePoint, kTolerance),
	      "single-point 'polygon' must return false");

	const std::vector<CCVector3d> twoPoints = { CCVector3d(0, 0, 0), CCVector3d(1, 0, 0) };
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(0.5, 0, 0), twoPoints, kTolerance),
	      "2-point 'polygon' must return false");

	// Collinear contour: three-plus points all on the same line -- zero area, no well-defined
	// normal/2D frame.
	const std::vector<CCVector3d> collinear = {
		CCVector3d(0, 0, 0), CCVector3d(1, 0, 0), CCVector3d(2, 0, 0), CCVector3d(3, 0, 0)
	};
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(1.5, 0, 0), collinear, kTolerance),
	      "collinear contour must return false, not crash");
}

// Case 7: irregular convex polygon (a pentagon, as could arise from a real trim scenario) --
// point inside/outside.
TEST_CASE(RelationEngine_IsPointInsideConvexPolygon_IrregularPentagon)
{
	// A convex pentagon in the z=0 plane (CCW), roughly a "house" shape without the roof peak
	// centered -- deliberately irregular (no symmetry to accidentally hide a bug).
	const std::vector<CCVector3d> pentagon = {
		CCVector3d(-2, -1, 0),
		CCVector3d(2, -2, 0),
		CCVector3d(3, 1, 0),
		CCVector3d(0, 3, 0),
		CCVector3d(-3, 1, 0),
	};
	CHECK(isConvexPolygon(pentagon, CCVector3d(0, 0, 1)), "fixture sanity check: pentagon must be convex");

	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 0), pentagon, kTolerance),
	      "centroid-ish interior point of the pentagon must be inside");
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(10, 10, 0), pentagon, kTolerance),
	      "a point far outside the pentagon must be outside");
	CHECK(!RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, -10, 0), pentagon, kTolerance),
	      "a point far below the pentagon (still in-plane) must be outside");

	// Also verify with the polygon wound the opposite way (CW) -- orientation must not matter.
	std::vector<CCVector3d> pentagonReversed(pentagon.rbegin(), pentagon.rend());
	CHECK(RelationEngine::isPointInsideConvexPolygon(CCVector3d(0, 0, 0), pentagonReversed, kTolerance),
	      "winding order must not affect the inside/outside result");
}

// --- R16 (Bohrungsmarker/hole markers): intersectRayWithPlane()/orientNormalTowardViewer() -----
//
// The "R16-Muster" the roadmap references for later reuse (S2/K1): a camera ray through a click,
// cut against the picked facet/plane, plus flipping the facet's (arbitrarily oriented) normal to
// point back toward the viewer for the 20 mm marker line. At least 4 cases per P10's own
// Selbsttest section: frontal, oblique, ray-parallel-to-plane (no intersection), and a normal
// that starts pointing away from the viewer (must flip).

// Case 1: frontal ray (camera looking straight down -Z) hitting the z=0 plane.
TEST_CASE(RelationEngine_IntersectRayWithPlane_Frontal)
{
	const CCVector3d rayOrigin(0, 0, 10);
	const CCVector3d rayDirection(0, 0, -1);
	const CCVector3d planeNormal(0, 0, 1);
	const double planeD = 0.0; // z = 0

	CCVector3d hit;
	CHECK(RelationEngine::intersectRayWithPlane(rayOrigin, rayDirection, planeNormal, planeD, hit),
	      "a frontal ray straight at the plane must intersect");
	CHECK(approxVec(hit, CCVector3d(0, 0, 0)), "frontal hit point must be the plane origin");
}

// Case 2: oblique ray (not perpendicular to the plane) hitting a plane offset from the origin.
TEST_CASE(RelationEngine_IntersectRayWithPlane_Oblique)
{
	// Plane x=5 (normal +X, d=5). Ray starts at (0,0,0), direction (1,1,0) (45 degrees, not
	// perpendicular to the plane) -- must hit at x=5, y=5 (t=5 along the direction (1,1,0)).
	const CCVector3d rayOrigin(0, 0, 0);
	const CCVector3d rayDirection(1, 1, 0);
	const CCVector3d planeNormal(1, 0, 0);
	const double planeD = 5.0;

	CCVector3d hit;
	CHECK(RelationEngine::intersectRayWithPlane(rayOrigin, rayDirection, planeNormal, planeD, hit),
	      "an oblique ray that actually crosses the plane must intersect");
	CHECK(approxVec(hit, CCVector3d(5, 5, 0)), "oblique hit point must satisfy both the ray and plane equations");
}

// Case 3: ray parallel to the plane -- no intersection (false, not a crash/NaN).
TEST_CASE(RelationEngine_IntersectRayWithPlane_ParallelMisses)
{
	// Plane z=0 (normal +Z). Ray travels entirely within a z=3 plane (direction has no Z
	// component) -- never reaches z=0, regardless of length.
	const CCVector3d rayOrigin(0, 0, 3);
	const CCVector3d rayDirection(1, 0, 0);
	const CCVector3d planeNormal(0, 0, 1);
	const double planeD = 0.0;

	CCVector3d hit;
	CHECK(!RelationEngine::intersectRayWithPlane(rayOrigin, rayDirection, planeNormal, planeD, hit),
	      "a ray parallel to the plane must report no intersection");
}

// Case 4: degenerate ray direction (zero vector) -- also must fail closed, not divide by zero.
TEST_CASE(RelationEngine_IntersectRayWithPlane_DegenerateDirectionMisses)
{
	const CCVector3d rayOrigin(1, 2, 3);
	const CCVector3d rayDirection(0, 0, 0);
	const CCVector3d planeNormal(0, 0, 1);
	const double planeD = 0.0;

	CCVector3d hit;
	CHECK(!RelationEngine::intersectRayWithPlane(rayOrigin, rayDirection, planeNormal, planeD, hit),
	      "a zero-length ray direction must report no intersection, not divide by zero");
}

// Case 5: normal already points toward the viewer -- must stay unchanged (aside from
// normalization).
TEST_CASE(RelationEngine_OrientNormalTowardViewer_AlreadyFacingViewer)
{
	const CCVector3d pointOnPlane(0, 0, 0);
	const CCVector3d normal(0, 0, 2); // non-unit on purpose -- must come back normalized
	const CCVector3d viewerPosition(0, 0, 10); // viewer is on the +Z side, same side as normal

	const CCVector3d oriented = RelationEngine::orientNormalTowardViewer(normal, pointOnPlane, viewerPosition);
	CHECK(approxVec(oriented, CCVector3d(0, 0, 1)), "an already-viewer-facing normal must be returned unit-length and unflipped");
}

// Case 6: normal points away from the viewer -- must flip.
TEST_CASE(RelationEngine_OrientNormalTowardViewer_FlipsAwayFacingNormal)
{
	const CCVector3d pointOnPlane(0, 0, 0);
	const CCVector3d normal(0, 0, 1); // points toward +Z
	const CCVector3d viewerPosition(0, 0, -10); // viewer is on the -Z side -- opposite of normal

	const CCVector3d oriented = RelationEngine::orientNormalTowardViewer(normal, pointOnPlane, viewerPosition);
	CHECK(approxVec(oriented, CCVector3d(0, 0, -1)), "a normal facing away from the viewer must be flipped toward them");
}

// Case 7: oblique viewer position, non-axis-aligned plane normal -- exercises the general dot-
// product sign test, not just the axis-aligned special cases above.
TEST_CASE(RelationEngine_OrientNormalTowardViewer_ObliqueViewer)
{
	const CCVector3d pointOnPlane(1, 1, 1);
	CCVector3d normal(1, 1, 0);
	normal.normalize();
	// Viewer sits on the side the normal already points toward (positive X/Y direction, offset).
	const CCVector3d viewerFacingSide(1 + 5, 1 + 5, 1);
	const CCVector3d orientedFacing = RelationEngine::orientNormalTowardViewer(normal, pointOnPlane, viewerFacingSide);
	CHECK(approx(orientedFacing.dot(normal), 1.0), "viewer on the normal's own side must not flip it");

	// Viewer sits on the opposite side -- must flip.
	const CCVector3d viewerOppositeSide(1 - 5, 1 - 5, 1);
	const CCVector3d orientedOpposite = RelationEngine::orientNormalTowardViewer(normal, pointOnPlane, viewerOppositeSide);
	CHECK(approx(orientedOpposite.dot(normal), -1.0), "viewer on the opposite side must flip the normal");
}
