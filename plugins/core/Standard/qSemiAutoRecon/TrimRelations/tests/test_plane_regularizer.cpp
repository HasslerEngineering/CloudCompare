#include "TestRunner.h"

#include "../include/PlaneRegularizer.h"

#include <cmath>

namespace
{
	constexpr double kTolerance = 1e-6;
	constexpr double kPi = 3.14159265358979323846;

	bool approx(double a, double b, double eps = kTolerance)
	{
		return std::fabs(a - b) <= eps;
	}

	bool approxVec(const CCVector3d& a, const CCVector3d& b, double eps = 1e-4)
	{
		return approx(a.x, b.x, eps) && approx(a.y, b.y, eps) && approx(a.z, b.z, eps);
	}

	double degToRad(double deg)
	{
		return deg * kPi / 180.0;
	}

	//! Unit normal tilted `tiltDeg` away from +Z, azimuth-wise toward +X (i.e. leaning toward the
	//! X axis) -- used to build near-horizontal fixtures.
	CCVector3d tiltedFromZ(double tiltDeg)
	{
		const double rad = degToRad(tiltDeg);
		CCVector3d n(std::sin(rad), 0.0, std::cos(rad));
		n.normalize();
		return n;
	}

	//! Unit vertical-wall normal at azimuth `azimuthDegValue` (measured the same way
	//! PlaneRegularizer.cpp's azimuthDeg() does: atan2 in the world X/Y plane), additionally
	//! tilted `extraTiltDeg` out of that plane toward +Z -- used to build near-vertical fixtures,
	//! including the combined tilt+azimuth case.
	CCVector3d verticalAt(double azimuthDegValue, double extraTiltDeg = 0.0)
	{
		const double azRad = degToRad(azimuthDegValue);
		const CCVector3d horizontalPart(std::cos(azRad), std::sin(azRad), 0.0);
		const double tiltRad = degToRad(extraTiltDeg);
		CCVector3d n = horizontalPart * std::cos(tiltRad) + CCVector3d(0, 0, 1) * std::sin(tiltRad);
		n.normalize();
		return n;
	}

	RegularizerPlaneInfo makePlane(int id, const CCVector3d& normal, double area = 1.0,
	                               const CCVector3d& centroid = CCVector3d(0, 0, 0))
	{
		RegularizerPlaneInfo info;
		info.id = id;
		info.normal = normal;
		info.centroid = centroid;
		info.area = area;
		return info;
	}

	const RegularizerSnapProposal* findProposal(const std::vector<RegularizerSnapProposal>& proposals, int id)
	{
		for (const RegularizerSnapProposal& p : proposals)
		{
			if (p.id == id)
			{
				return &p;
			}
		}
		return nullptr;
	}
}

TEST_CASE(Horizontal_WithinTolerance_SnapsToExactZ)
{
	const CCVector3d n = tiltedFromZ(0.5);
	const std::vector<RegularizerPlaneInfo> planes = { makePlane(0, n) };

	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);

	const RegularizerSnapProposal* p = findProposal(proposals, 0);
	CHECK(p != nullptr, "expected a proposal for the near-horizontal plane");
	CHECK(p->kind == RegularizerSnapKind::Horizontal, "0.5 deg off Z should classify as Horizontal");
	CHECK(approxVec(p->newNormal, CCVector3d(0, 0, 1)), "horizontal snap should land exactly on +Z");
	CHECK(approx(p->deviationDeg, 0.5, 1e-3), "deviation should be the original 0.5 deg tilt");
}

TEST_CASE(Horizontal_OutsideTolerance_NoProposal)
{
	const CCVector3d n = tiltedFromZ(5.0);
	const std::vector<RegularizerPlaneInfo> planes = { makePlane(0, n) };

	// 5 deg off Z, with a 1 deg tolerance: fails the horizontal gate (5 > 1) AND the vertical gate
	// (90-5=85 > 1) -- real skew, no proposal at all.
	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);
	CHECK(findProposal(proposals, 0) == nullptr, "a plane outside every tolerance must not appear at all");
}

TEST_CASE(Vertical_WithinTolerance_TipsIntoHorizontalPlane)
{
	// A lone vertical wall (its own singleton family) tilted 0.5 deg off true-vertical.
	const CCVector3d n = verticalAt(0.0, 0.5);
	const std::vector<RegularizerPlaneInfo> planes = { makePlane(0, n) };

	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);

	const RegularizerSnapProposal* p = findProposal(proposals, 0);
	CHECK(p != nullptr, "expected a proposal for the near-vertical plane");
	CHECK(p->kind == RegularizerSnapKind::Vertical, "0.5 deg off vertical should classify as Vertical");
	CHECK(approxVec(p->newNormal, CCVector3d(1, 0, 0)), "vertical snap should tip exactly into the XY plane");
	CHECK(p->isFamilyLeader, "a singleton family's only member is trivially its own leader");
	CHECK(p->familyLeaderId == 0, "singleton family's leader id is its own id");
}

TEST_CASE(AzimuthFamily_Modulo90Grouping_And_D5Leader)
{
	// Wall A (largest area) sets the family grid at azimuth 0. Wall B (smaller area) sits 0.3 deg
	// off the 90 deg grid relative to A (azimuth 89.7 -- mod 90 distance to 0 is 0.3) and joins A's
	// family. Wall C is far from both (azimuth 45 deg) and forms its own singleton family.
	const CCVector3d normalA = verticalAt(0.0);
	const CCVector3d normalB = verticalAt(89.7);
	const CCVector3d normalC = verticalAt(45.0);

	const std::vector<RegularizerPlaneInfo> planes = {
		makePlane(0, normalA, /*area=*/10.0),
		makePlane(1, normalB, /*area=*/5.0),
		makePlane(2, normalC, /*area=*/1.0),
	};

	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);
	CHECK(proposals.size() == 3, "all three vertical planes are within the vertical tolerance");

	const RegularizerSnapProposal* a = findProposal(proposals, 0);
	const RegularizerSnapProposal* b = findProposal(proposals, 1);
	const RegularizerSnapProposal* c = findProposal(proposals, 2);
	CHECK(a && b && c, "expected all three proposals to be present");

	// D5: the largest-area plane (A) leads -- untouched, never itself azimuth-rotated.
	CHECK(a->isFamilyLeader, "largest-area plane (A) must lead its family");
	CHECK(approxVec(a->newNormal, normalA), "the leader's own normal must not be azimuth-rotated");
	CHECK(approx(a->deviationDeg, 0.0, 1e-6), "an already-exact leader has zero deviation");

	// B joins A's family (azimuth 90 relative to A's 0 grid) and snaps onto it.
	CHECK(!b->isFamilyLeader, "B must follow A, not lead its own family");
	CHECK(b->familyLeaderId == a->id, "B's family leader must be A");
	CHECK(approxVec(b->newNormal, CCVector3d(0, 1, 0)), "B should snap onto the 90 deg grid line relative to A");

	// C is too far from A's grid (45 deg, tolerance 1 deg) -- its own singleton family.
	CHECK(c->isFamilyLeader, "C is out of tolerance of A's family, so it leads its own");
	CHECK(c->familyLeaderId == c->id, "C's family leader is itself");
	CHECK(approxVec(c->newNormal, normalC), "C's own (already exact) normal is unchanged");
}

TEST_CASE(CombinedTiltAndAzimuth_SnapsOntoFamilyGridExactlyVertical)
{
	// Wall A leads a family at azimuth 0 (large area, already exact). Wall D combines BOTH a
	// small out-of-plane tilt (0.3 deg) AND an azimuth offset from the 90 deg grid line (89.5,
	// i.e. 0.5 deg short) -- the "kippen + drehen" combined case.
	const CCVector3d normalA = verticalAt(0.0);
	const CCVector3d normalD = verticalAt(89.5, /*extraTiltDeg=*/0.3);

	const std::vector<RegularizerPlaneInfo> planes = {
		makePlane(0, normalA, /*area=*/10.0),
		makePlane(1, normalD, /*area=*/1.0),
	};

	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);
	const RegularizerSnapProposal* d = findProposal(proposals, 1);
	CHECK(d != nullptr, "expected a proposal for the combined tilt+azimuth plane");
	CHECK(d->kind == RegularizerSnapKind::Vertical, "still classifies as Vertical (tilt alone is within tolerance)");
	CHECK(!d->isFamilyLeader, "D follows A's family");
	// Both the 0.3 deg out-of-plane tilt AND the 0.5 deg azimuth offset are removed by the single
	// combined snap -- the result is EXACTLY horizontal-in-azimuth-plane at the 90 deg grid line,
	// not merely tilt-corrected.
	CHECK(approxVec(d->newNormal, CCVector3d(0, 1, 0)), "combined snap must land exactly on the family grid");
	CHECK(d->deviationDeg > 0.1, "the combined deviation should reflect both removed components");
}

TEST_CASE(ExactlyAtTolerance_Boundary_IsIncluded)
{
	const CCVector3d n = tiltedFromZ(1.0); // exactly at the tolerance boundary
	const std::vector<RegularizerPlaneInfo> planes = { makePlane(0, n) };

	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);
	CHECK(findProposal(proposals, 0) != nullptr, "a deviation exactly AT the tolerance must still be a candidate (inclusive <=)");
}

TEST_CASE(OutsideEveryTolerance_ProducesNoProposal)
{
	// 30 deg off Z (also 60 deg off vertical) -- genuine building skew, nowhere near either gate.
	const CCVector3d n = tiltedFromZ(30.0);
	const std::vector<RegularizerPlaneInfo> planes = { makePlane(0, n) };

	const std::vector<RegularizerSnapProposal> proposals = PlaneRegularizer::computeProposals(planes, 1.0);
	CHECK(proposals.empty(), "a plane outside both tolerances must produce zero proposals");
}

TEST_CASE(RotateBoundaryToNormal_KeepsCentroidInvariant)
{
	const CCVector3d centroid(3.0, -2.0, 1.5);
	const CCVector3d oldNormal(0, 0, 1);
	const CCVector3d newNormal(0.05, 0.0, 0.998749); // ~2.86 deg tilt

	// Symmetric quad around the centroid -- its own vertex average IS the centroid.
	const std::vector<CCVector3d> boundary = {
		centroid + CCVector3d(1, 0, 0),
		centroid + CCVector3d(0, 1, 0),
		centroid + CCVector3d(-1, 0, 0),
		centroid + CCVector3d(0, -1, 0),
	};

	const std::vector<CCVector3d> rotated =
	    PlaneRegularizer::rotateBoundaryToNormal(boundary, centroid, oldNormal, newNormal);
	CHECK(rotated.size() == boundary.size(), "rotation must not change the vertex count");

	CCVector3d sum(0, 0, 0);
	for (const CCVector3d& p : rotated)
	{
		sum += p;
	}
	const CCVector3d rotatedCentroid = sum / static_cast<double>(rotated.size());
	CHECK(approxVec(rotatedCentroid, centroid, 1e-6), "the polygon's own centroid must stay exactly in place");

	// Distance of each vertex from the centroid must also be preserved (rotation is rigid).
	for (size_t i = 0; i < boundary.size(); ++i)
	{
		const double before = (boundary[i] - centroid).norm();
		const double after = (rotated[i] - centroid).norm();
		CHECK(approx(before, after, 1e-9), "rotation must preserve distance to the pivot");
	}
}

TEST_CASE(RotateBoundaryToNormal_AlreadyAligned_IsNoOp)
{
	const CCVector3d centroid(0, 0, 0);
	const CCVector3d normal(0, 0, 1);
	const std::vector<CCVector3d> boundary = { CCVector3d(1, 0, 0), CCVector3d(0, 1, 0), CCVector3d(-1, -1, 0) };

	const std::vector<CCVector3d> rotated = PlaneRegularizer::rotateBoundaryToNormal(boundary, centroid, normal, normal);
	for (size_t i = 0; i < boundary.size(); ++i)
	{
		CHECK(approxVec(rotated[i], boundary[i], 1e-12), "identical old/new normal must leave the boundary untouched");
	}
}

TEST_CASE(ComputePolygonAreaAndCentroid_UnitSquare)
{
	const std::vector<CCVector3d> square = {
		CCVector3d(0, 0, 0), CCVector3d(2, 0, 0), CCVector3d(2, 2, 0), CCVector3d(0, 2, 0)
	};
	double area = 0.0;
	CCVector3d centroid;
	PlaneRegularizer::computePolygonAreaAndCentroid(square, area, centroid);
	CHECK(approx(area, 4.0, 1e-9), "a 2x2 square has area 4");
	CHECK(approxVec(centroid, CCVector3d(1, 1, 0), 1e-9), "vertex-average centroid of this square is its center");
}
