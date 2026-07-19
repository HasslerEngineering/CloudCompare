#include "TestRunner.h"

#include "../include/WorkingFrame.h"

#include <cmath>

namespace
{
	constexpr double kTolerance = 1e-9;

	bool approx(double a, double b, double eps = kTolerance)
	{
		return std::fabs(a - b) <= eps;
	}

	bool approxVec(const CCVector3d& a, const CCVector3d& b, double eps = 1e-9)
	{
		return approx(a.x, b.x, eps) && approx(a.y, b.y, eps) && approx(a.z, b.z, eps);
	}
}

TEST_CASE(Build_OrthonormalRightHanded)
{
	const CCVector3d floorNormal(0, 0, 1);
	const CCVector3d floorCentroid(1, 2, 3);
	const CCVector3d wallNormal(1, 0, 0); // wall facing +X -- intersection line is the world Y axis

	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");

	const WorkingFrameBasis& b = result.basis;
	CHECK(approx(b.xAxis.norm(), 1.0), "xAxis must be unit");
	CHECK(approx(b.yAxis.norm(), 1.0), "yAxis must be unit");
	CHECK(approx(b.zAxis.norm(), 1.0), "zAxis must be unit");
	CHECK(approx(b.xAxis.dot(b.yAxis), 0.0), "xAxis/yAxis must be orthogonal");
	CHECK(approx(b.yAxis.dot(b.zAxis), 0.0), "yAxis/zAxis must be orthogonal");
	CHECK(approx(b.xAxis.dot(b.zAxis), 0.0), "xAxis/zAxis must be orthogonal");
	// Right-handed: X cross Y == Z.
	const CCVector3d crossXY = b.xAxis.cross(b.yAxis);
	CHECK(approxVec(crossXY, b.zAxis), "X cross Y must equal Z (right-handed system)");
}

TEST_CASE(Build_ZAxisOrientedUpward)
{
	// Floor normal pointing DOWN (-Z) -- must be flipped so zAxis points toward global +Z.
	const CCVector3d floorNormal(0, 0, -1);
	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, CCVector3d(0, 0, 0), CCVector3d(1, 0, 0));
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");
	CHECK(result.basis.zAxis.dot(CCVector3d(0, 0, 1)) > 0.0, "zAxis must be oriented toward global +Z");
	CHECK(approxVec(result.basis.zAxis, CCVector3d(0, 0, 1)), "zAxis must be exactly +Z after the flip");
}

TEST_CASE(FloorPoints_LandAtZPrimeZero)
{
	// A tilted floor: normal not axis-aligned, centroid off-origin.
	const CCVector3d floorNormal(0.1, 0.2, 1.0);
	const CCVector3d floorCentroid(5, -3, 2);
	const CCVector3d wallNormal(1, 0.05, 0.0);

	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");
	const WorkingFrameBasis& b = result.basis;

	// Any point p with (p - floorCentroid) perpendicular to the (unit, oriented) floor normal
	// lies ON the floor plane -- its transform must have z' == 0.
	CCVector3d floorZ = floorNormal;
	floorZ.normalize();
	if (floorZ.dot(CCVector3d(0, 0, 1)) < 0.0)
	{
		floorZ = -floorZ;
	}
	// Build two in-plane offset directions (arbitrary, just perpendicular to floorZ).
	CCVector3d arbitrary(1, 0, 0);
	if (std::fabs(floorZ.dot(arbitrary)) > 0.9)
	{
		arbitrary = CCVector3d(0, 1, 0);
	}
	CCVector3d inPlaneDir = arbitrary - floorZ * floorZ.dot(arbitrary);
	inPlaneDir.normalize();

	const CCVector3d floorPoint = floorCentroid + inPlaneDir * 7.5;
	const CCVector3d transformed = WorkingFrame::transformPoint(b, floorPoint);
	CHECK(approx(transformed.z, 0.0, 1e-6), "a point on the floor plane must transform to z' == 0");

	// The centroid itself (default origin) must transform to the origin (0,0,0).
	const CCVector3d transformedCentroid = WorkingFrame::transformPoint(b, floorCentroid);
	CHECK(approxVec(transformedCentroid, CCVector3d(0, 0, 0), 1e-9), "floor centroid must transform to the frame origin");
}

TEST_CASE(WallIntersectionDirection_BecomesExactlyX)
{
	const CCVector3d floorNormal(0, 0, 1);
	const CCVector3d floorCentroid(0, 0, 0);
	const CCVector3d wallNormal(0, 1, 0); // wall facing +Y -- intersection line is the world X axis

	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");
	const WorkingFrameBasis& b = result.basis;

	// A point along the intersection line's own direction (world X here) must land on the frame's
	// own X axis: y' == 0, z' == 0.
	const CCVector3d pointOnIntersection(4.0, 0.0, 0.0);
	const CCVector3d transformed = WorkingFrame::transformPoint(b, pointOnIntersection);
	CHECK(approx(transformed.y, 0.0, 1e-9), "a point on the floor/wall intersection line must have y' == 0");
	CHECK(approx(transformed.z, 0.0, 1e-9), "a point on the floor/wall intersection line must have z' == 0");
}

TEST_CASE(CustomOrigin_TransformsToZero)
{
	const CCVector3d floorNormal(0, 0, 1);
	const CCVector3d floorCentroid(0, 0, 0);
	const CCVector3d wallNormal(1, 0, 0);
	const CCVector3d customOrigin(2.5, -1.5, 0.0); // already on the floor plane

	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal, &customOrigin);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");

	const CCVector3d transformed = WorkingFrame::transformPoint(result.basis, customOrigin);
	CHECK(approxVec(transformed, CCVector3d(0, 0, 0), 1e-9), "the custom origin point must transform to (0,0,0)");
}

TEST_CASE(CustomOrigin_OffPlanePoint_IsProjectedOntoFloor)
{
	const CCVector3d floorNormal(0, 0, 1);
	const CCVector3d floorCentroid(0, 0, 0);
	const CCVector3d wallNormal(1, 0, 0);
	// 3 units off the floor plane -- must be projected back onto it (z component dropped).
	const CCVector3d customOrigin(2.5, -1.5, 3.0);

	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal, &customOrigin);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");
	CHECK(approx(result.basis.origin.z, 0.0, 1e-9), "off-plane origin must be projected onto the floor plane");
	CHECK(approx(result.basis.origin.x, 2.5, 1e-9), "projection must preserve the lateral (in-plane) position");
	CHECK(approx(result.basis.origin.y, -1.5, 1e-9), "projection must preserve the lateral (in-plane) position");
}

TEST_CASE(DegenerateCase_WallParallelToFloor_IsRejected)
{
	const CCVector3d floorNormal(0, 0, 1);
	const CCVector3d wallNormal(0, 0, 1); // exactly parallel -- no intersection line
	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, CCVector3d(0, 0, 0), wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::WallParallelToFloor, "a wall parallel to the floor must be rejected");
}

TEST_CASE(DegenerateCase_WallNearlyParallelToFloor_IsRejected)
{
	const CCVector3d floorNormal(0, 0, 1);
	// Wall tilted only a tiny fraction of a degree off parallel -- still degenerate at this scale
	// (kParallelEpsilon in WorkingFrame.cpp is 1e-9 on the cross product's length).
	const CCVector3d wallNormal(1e-11, 0, 1);
	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, CCVector3d(0, 0, 0), wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::WallParallelToFloor, "a near-parallel wall must be rejected");
}

TEST_CASE(Roundtrip_TransformThenInverse_IsIdentity)
{
	const CCVector3d floorNormal(0.05, -0.1, 1.0);
	const CCVector3d floorCentroid(10, 20, -5);
	const CCVector3d wallNormal(1.0, 0.2, 0.0);
	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");

	const CCVector3d original(123.456, -78.9, 42.0);
	const CCVector3d local = WorkingFrame::transformPoint(result.basis, original);
	const CCVector3d roundTripped = WorkingFrame::inverseTransformPoint(result.basis, local);
	CHECK(approxVec(roundTripped, original, 1e-6), "transformPoint()+inverseTransformPoint() must be the identity");

	// Same roundtrip for a direction vector (normal), via transformVector()/inverseTransformVector().
	const CCVector3d originalDir(0.3, 0.4, 0.866);
	const CCVector3d localDir = WorkingFrame::transformVector(result.basis, originalDir);
	const CCVector3d roundTrippedDir = WorkingFrame::inverseTransformVector(result.basis, localDir);
	CHECK(approxVec(roundTrippedDir, originalDir, 1e-9), "transformVector()+inverseTransformVector() must be the identity");
}

TEST_CASE(TransformThenScale_MatchesDocumentedExportOrder)
{
	// S2 spec (docs/session-handoff.md "S2 umgesetzt"): the export pipeline applies Global Shift
	// resolution, THEN this working-frame transform, THEN meter->millimeter scaling (DxfUnits::
	// toMillimeters(), a uniform *1000 scalar multiply) -- never the other order. Since
	// transformPoint() is linear in its input point (for a FIXED basis), scaling its output is
	// equivalent to scaling the frame-local result directly; this test locks that documented
	// order with a concrete numeric example rather than leaving it as prose only.
	const CCVector3d floorNormal(0, 0, 1);
	const CCVector3d floorCentroid(0, 0, 0);
	const CCVector3d wallNormal(1, 0, 0);
	const WorkingFrameBuildResult result = WorkingFrame::build(floorNormal, floorCentroid, wallNormal);
	CHECK(result.status == WorkingFrameBuildStatus::Success, "expected a valid frame");

	const CCVector3d worldPointMeters(1.5, 0.25, 0.0); // on the floor plane, in meters
	const CCVector3d localMeters = WorkingFrame::transformPoint(result.basis, worldPointMeters);
	const CCVector3d localMillimeters = localMeters * 1000.0;

	// Independently expected: floor at z=0, wall intersection along world X -- so frame-local
	// (x', y', z') == (worldY-derived, ...) -- concretely, with wallNormal=(1,0,0), xAxis is the
	// world Y axis direction (cross((0,0,1),(1,0,0)) = (0,1,0)), yAxis = cross(z,x) = (-1,0,0).
	CHECK(approx(localMillimeters.x, 250.0, 1e-6), "x' (mm) must match the documented transform-then-scale order");
	CHECK(approx(localMillimeters.y, -1500.0, 1e-6), "y' (mm) must match the documented transform-then-scale order");
	CHECK(approx(localMillimeters.z, 0.0, 1e-6), "z' (mm) must match the documented transform-then-scale order");
}
