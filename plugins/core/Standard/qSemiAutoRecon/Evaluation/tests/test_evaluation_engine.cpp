#include "TestRunner.h"

#include "../include/EvaluationEngine.h"

#include <cmath>

namespace
{
	constexpr double kEps = 1e-9;

	bool approx(double a, double b, double eps = kEps)
	{
		return std::fabs(a - b) <= eps;
	}

	//! 4x4 square in the z=0 plane, centered at the origin, normal +Z -- same fixture shape as
	//! RelationEngine's own tests (makeFloor()), kept local since Evaluation stays decoupled from
	//! TrimRelations' test sources.
	std::vector<CCVector3d> makeSquareBoundary()
	{
		return {
			CCVector3d(-2, -2, 0),
			CCVector3d(2, -2, 0),
			CCVector3d(2, 2, 0),
			CCVector3d(-2, 2, 0),
		};
	}

	EvaluationCandidatePoint makeCandidate(double x, double y, double z, std::size_t id)
	{
		EvaluationCandidatePoint candidate;
		candidate.position = CCVector3d(x, y, z);
		candidate.candidateId = id;
		return candidate;
	}
}

// Case 1: a simple grid of points, some inside/outside the contour, all within the distance
// threshold -- exercises the contour gate in isolation and checks count/mean/rms/max exactly.
TEST_CASE(EvaluationEngine_EvaluateFacet_ContourInsideOutside_ExactMetrics)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0; // plane z = 0

	std::vector<EvaluationCandidatePoint> candidates = {
		makeCandidate(0, 0, 0.10, 0),  // inside contour, z=0.10
		makeCandidate(1, 1, -0.20, 1), // inside contour, z=-0.20
		makeCandidate(5, 0, 0.05, 2),  // OUTSIDE contour -- must be excluded
		makeCandidate(0, 5, 0.05, 3),  // OUTSIDE contour -- must be excluded
	};

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);

	CHECK(result.metrics.count == 2, "only the two in-contour points should be in scope");
	CHECK(result.pointResults.size() == 2, "pointResults size must match metrics.count");

	// mean = (0.10 + (-0.20)) / 2 = -0.05
	CHECK(approx(result.metrics.mean, -0.05), "signed mean must average the two signed distances");
	// rms = sqrt((0.10^2 + 0.20^2) / 2) = sqrt(0.05/2) = sqrt(0.025)
	CHECK(approx(result.metrics.rms, std::sqrt(0.025)), "rms must be sqrt(mean of squares)");
	// max absolute = 0.20
	CHECK(approx(result.metrics.maxAbsolute, 0.20), "max must be the largest ABSOLUTE distance");
}

// Case 2: distance threshold excludes an otherwise in-contour point.
TEST_CASE(EvaluationEngine_EvaluateFacet_DistanceThreshold_ExcludesFarPoint)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0;

	std::vector<EvaluationCandidatePoint> candidates = {
		makeCandidate(0, 0, 0.05, 0),  // within threshold
		makeCandidate(0.5, 0.5, 2.0, 1), // in-contour laterally, but far above the plane
	};

	EvaluationParams params;
	params.maxDistance = 0.5; // excludes the z=2.0 point (|distance| = 2.0 > 0.5)
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);

	CHECK(result.metrics.count == 1, "the far point must be excluded by the distance gate");
	CHECK(result.pointResults.size() == 1, "pointResults must mirror metrics.count");
	CHECK(result.pointResults[0].candidateId == 0, "the surviving point must be candidate 0");
	CHECK(approx(result.metrics.mean, 0.05), "mean must equal the single surviving signed distance");
}

// Case 3: "kein Punkt im Scope" -- no candidate at all. Metrics must be zero/empty, no crash.
TEST_CASE(EvaluationEngine_EvaluateFacet_NoCandidates_EmptyMetricsNoCrash)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0;

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result =
		EvaluationEngine::evaluateFacet(normal, d, boundary, /*candidates=*/{}, params);

	CHECK(result.metrics.count == 0, "no candidates -> count must be 0");
	CHECK(result.pointResults.empty(), "no candidates -> pointResults must be empty");
	CHECK(approx(result.metrics.rms, 0.0), "empty-scope RMS convention is 0, not NaN");
	CHECK(approx(result.metrics.mean, 0.0), "empty-scope mean convention is 0, not NaN");
	CHECK(approx(result.metrics.maxAbsolute, 0.0), "empty-scope max convention is 0, not NaN");
}

// Case 4: "kein Punkt im Scope" via total exclusion -- candidates exist, but every single one
// fails the contour test (all far outside). Must behave identically to the empty-input case.
TEST_CASE(EvaluationEngine_EvaluateFacet_AllCandidatesOutsideContour_EmptyMetricsNoCrash)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0;

	std::vector<EvaluationCandidatePoint> candidates = {
		makeCandidate(10, 10, 0, 0),
		makeCandidate(-10, 10, 0, 1),
		makeCandidate(10, -10, 0, 2),
	};

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);

	CHECK(result.metrics.count == 0, "every candidate is outside the contour -> count must be 0");
	CHECK(result.pointResults.empty(), "every candidate excluded -> pointResults must be empty");
}

// Case 5: degenerate facet boundary (fewer than 3 points) must yield an empty result, not a
// crash -- mirrors E1a's own degenerate-input convention (isPointInsideConvexPolygon() returns
// false for a degenerate polygon, so every candidate is excluded here too).
TEST_CASE(EvaluationEngine_EvaluateFacet_DegenerateBoundary_EmptyResultNoCrash)
{
	const std::vector<CCVector3d> boundary = { CCVector3d(0, 0, 0), CCVector3d(1, 0, 0) }; // only 2 points
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0;

	std::vector<EvaluationCandidatePoint> candidates = { makeCandidate(0, 0, 0, 0) };

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);

	CHECK(result.metrics.count == 0, "degenerate boundary -> no point can be judged inside");
	CHECK(result.pointResults.empty(), "degenerate boundary -> pointResults must be empty");
}

// Case 6: degenerate facet normal (zero vector) must yield an empty result, not a crash/div-by-zero
// (this function normalizes its own copy of the normal defensively, see EvaluationEngine.cpp).
TEST_CASE(EvaluationEngine_EvaluateFacet_DegenerateNormal_EmptyResultNoCrash)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d zeroNormal(0, 0, 0);

	std::vector<EvaluationCandidatePoint> candidates = { makeCandidate(0, 0, 0, 0) };

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(zeroNormal, 0.0, boundary, candidates, params);

	CHECK(result.metrics.count == 0, "zero-length facet normal -> empty result, no crash");
	CHECK(result.pointResults.empty(), "zero-length facet normal -> pointResults must be empty");
}

// Case 7: maxDistance == 0 excludes every non-exact-zero-distance point (documented degenerate
// param convention -- 0 excludes everything except points exactly on the plane).
TEST_CASE(EvaluationEngine_EvaluateFacet_ZeroMaxDistance_ExcludesNonZeroDistancePoints)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0;

	std::vector<EvaluationCandidatePoint> candidates = {
		makeCandidate(0, 0, 0.0, 0),   // exactly on the plane -> |distance| == 0, passes
		makeCandidate(0, 0, 0.001, 1), // tiny but nonzero -> excluded
	};

	EvaluationParams params;
	params.maxDistance = 0.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);

	CHECK(result.metrics.count == 1, "only the exactly-on-plane point should survive maxDistance == 0");
	CHECK(result.pointResults[0].candidateId == 0, "surviving candidate must be the exact-zero one");
}

// Case 8: tilted plane -- confirms the analytic signed-distance formula (not just the axis-aligned
// z=0 fixture used elsewhere) matches hand-computed values, and that sign follows the normal.
TEST_CASE(EvaluationEngine_EvaluateFacet_TiltedPlane_SignedDistanceMatchesAnalyticFormula)
{
	// Plane x = 1 (normal +X, d = 1), boundary a 4x4 square in that plane (y/z in [-2,2]).
	const std::vector<CCVector3d> boundary = {
		CCVector3d(1, -2, -2),
		CCVector3d(1, 2, -2),
		CCVector3d(1, 2, 2),
		CCVector3d(1, -2, 2),
	};
	const CCVector3d normal(1, 0, 0);
	const double d = 1.0;

	std::vector<EvaluationCandidatePoint> candidates = {
		makeCandidate(1.3, 0, 0, 0),  // signed distance = +0.3
		makeCandidate(0.7, 1, 1, 1),  // signed distance = -0.3
	};

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);

	CHECK(result.metrics.count == 2, "both points lie laterally inside the tilted facet");
	// Find each candidate's own result (order follows insertion, but check explicitly by id).
	double distanceForId0 = 0.0;
	double distanceForId1 = 0.0;
	for (const EvaluationPointResult& pointResult : result.pointResults)
	{
		if (pointResult.candidateId == 0)
		{
			distanceForId0 = pointResult.signedDistance;
		}
		else if (pointResult.candidateId == 1)
		{
			distanceForId1 = pointResult.signedDistance;
		}
	}
	CHECK(approx(distanceForId0, 0.3), "signed distance for candidate 0 must be +0.3");
	CHECK(approx(distanceForId1, -0.3), "signed distance for candidate 1 must be -0.3");
}
