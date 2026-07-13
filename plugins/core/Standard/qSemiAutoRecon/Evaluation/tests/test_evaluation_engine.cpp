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

// --- E2: shouldReplaceDeviation() -- the per-point SF aggregation decision (P17) ---------------

// Case 9: "kein Wert bisher" (NaN sentinel from EvaluationAdapter's per-run reset) must always be
// replaced, regardless of the new value's magnitude/sign.
TEST_CASE(EvaluationEngine_ShouldReplaceDeviation_NanOld_AlwaysReplaces)
{
	const double nan = std::nan("");
	CHECK(EvaluationEngine::shouldReplaceDeviation(nan, 0.5), "NaN old value must always be replaced");
	CHECK(EvaluationEngine::shouldReplaceDeviation(nan, -0.5), "NaN old value must always be replaced (negative new)");
	CHECK(EvaluationEngine::shouldReplaceDeviation(nan, 0.0), "NaN old value must always be replaced (zero new)");
}

// Case 10: two overlapping facets, a point closer to the SECOND-processed facet -- min-|d| must
// win even though it is not the first writer (this is the actual bug E2 fixes: "last writer wins"
// would keep the FIRST facet's larger-magnitude value here).
TEST_CASE(EvaluationEngine_ShouldReplaceDeviation_CloserNewValue_Replaces)
{
	CHECK(EvaluationEngine::shouldReplaceDeviation(0.20, 0.05), "a strictly closer new value must replace the old one");
	CHECK(EvaluationEngine::shouldReplaceDeviation(-0.20, 0.05), "closer new value replaces regardless of old sign");
}

// Case 11: a farther new value must NOT replace an already-closer old value (order-independence:
// whichever facet is processed second must not clobber a genuinely nearer first result).
TEST_CASE(EvaluationEngine_ShouldReplaceDeviation_FartherNewValue_KeepsOld)
{
	CHECK(!EvaluationEngine::shouldReplaceDeviation(0.05, 0.20), "a farther new value must not replace a closer old one");
	CHECK(!EvaluationEngine::shouldReplaceDeviation(-0.05, 0.20), "farther new value must not replace regardless of old sign");
}

// Case 12: sign preservation -- a negative value that is closer to zero than a positive value
// must win, and the SIGN of the surviving (closer) value must be preserved (not just its
// magnitude) -- this is the "symmetrical scale around 0 stays correct" requirement from P17.
TEST_CASE(EvaluationEngine_ShouldReplaceDeviation_NegativeCloserThanPositive_SignPreserved)
{
	const double oldValue = 0.30;  // farther, positive
	const double newValue = -0.10; // closer, negative
	CHECK(EvaluationEngine::shouldReplaceDeviation(oldValue, newValue),
	      "a closer NEGATIVE value must replace a farther POSITIVE one");
	// The engine only decides REPLACE/KEEP; the caller (EvaluationAdapter) writes newValue verbatim
	// on replace -- so confirming shouldReplaceDeviation()'s true/false here is exactly what
	// guarantees the sign of -0.10 (not +0.10) ends up in the scalar field.
}

// Case 13: exact tie (|old| == |new|) keeps the OLD value -- documented in the header as the
// deliberate tie-break (irrelevant for correctness, but keeps the function a pure predicate on the
// value set rather than needing "was there a tie" bookkeeping).
TEST_CASE(EvaluationEngine_ShouldReplaceDeviation_ExactTie_KeepsOld)
{
	CHECK(!EvaluationEngine::shouldReplaceDeviation(0.15, 0.15), "exact tie (equal magnitude, same sign) keeps old");
	CHECK(!EvaluationEngine::shouldReplaceDeviation(0.15, -0.15), "exact tie (equal magnitude, opposite sign) keeps old");
}

// Case 14: full pipeline via evaluateFacet() for two overlapping facets (simulating what
// EvaluationAdapter does across two calls into the SAME point) -- a point in the overlap of two
// tilted planes must end up, via shouldReplaceDeviation(), with the signed distance to the plane
// that is actually nearest, order-independent.
TEST_CASE(EvaluationEngine_TwoOverlappingFacets_MinAbsoluteWins_OrderIndependent)
{
	// Facet A: plane z=0, boundary a 4x4 square centered at the origin.
	const std::vector<CCVector3d> boundaryA = makeSquareBoundary();
	const CCVector3d normalA(0, 0, 1);
	const double dA = 0.0;

	// Facet B: plane z=1 (parallel, overlapping XY-extent), same square footprint.
	const std::vector<CCVector3d> boundaryB = makeSquareBoundary();
	const CCVector3d normalB(0, 0, 1);
	const double dB = 1.0;

	// A single shared point at z=0.4: distance to A is +0.4, distance to B is -0.6 -- A is nearer.
	const std::vector<EvaluationCandidatePoint> candidates = { makeCandidate(0, 0, 0.4, 0) };

	EvaluationParams params;
	params.maxDistance = 10.0; // generous -- both facets see the point in scope.
	params.contourTolerance = 1e-6;

	const EvaluationResult resultA = EvaluationEngine::evaluateFacet(normalA, dA, boundaryA, candidates, params);
	const EvaluationResult resultB = EvaluationEngine::evaluateFacet(normalB, dB, boundaryB, candidates, params);

	CHECK(resultA.metrics.count == 1, "point must be in scope of facet A");
	CHECK(resultB.metrics.count == 1, "point must be in scope of facet B");
	CHECK(approx(resultA.pointResults[0].signedDistance, 0.4), "facet A signed distance must be +0.4");
	CHECK(approx(resultB.pointResults[0].signedDistance, -0.6), "facet B signed distance must be -0.6");

	// Simulate EvaluationAdapter's aggregation: process A then B (order 1).
	{
		double sf = std::nan("");
		if (EvaluationEngine::shouldReplaceDeviation(sf, resultA.pointResults[0].signedDistance))
		{
			sf = resultA.pointResults[0].signedDistance;
		}
		if (EvaluationEngine::shouldReplaceDeviation(sf, resultB.pointResults[0].signedDistance))
		{
			sf = resultB.pointResults[0].signedDistance;
		}
		CHECK(approx(sf, 0.4), "order A-then-B: nearest (facet A, +0.4) must win, not the last writer (B)");
	}

	// Simulate the reverse selection order: process B then A (order 2) -- must yield the SAME
	// final value (order-invariance, P17's explicit requirement).
	{
		double sf = std::nan("");
		if (EvaluationEngine::shouldReplaceDeviation(sf, resultB.pointResults[0].signedDistance))
		{
			sf = resultB.pointResults[0].signedDistance;
		}
		if (EvaluationEngine::shouldReplaceDeviation(sf, resultA.pointResults[0].signedDistance))
		{
			sf = resultA.pointResults[0].signedDistance;
		}
		CHECK(approx(sf, 0.4), "order B-then-A: result must be identical to order A-then-B (order-invariance)");
	}
}

// Case 15: single-facet scope (no overlap at all) must behave exactly as before E2 -- the only
// value ever computed for the point is written verbatim (shouldReplaceDeviation() against the
// NaN-reset sentinel always replaces, per Case 9).
TEST_CASE(EvaluationEngine_SingleFacetScope_UnchangedFromE1)
{
	const std::vector<CCVector3d> boundary = makeSquareBoundary();
	const CCVector3d normal(0, 0, 1);
	const double d = 0.0;

	const std::vector<EvaluationCandidatePoint> candidates = { makeCandidate(0, 0, 0.15, 0) };

	EvaluationParams params;
	params.maxDistance = 1.0;
	params.contourTolerance = 1e-6;

	const EvaluationResult result = EvaluationEngine::evaluateFacet(normal, d, boundary, candidates, params);
	CHECK(result.metrics.count == 1, "point must be in scope of the single facet");

	double sf = std::nan("");
	CHECK(EvaluationEngine::shouldReplaceDeviation(sf, result.pointResults[0].signedDistance),
	      "the only facet touching this point this run must always write (NaN-reset sentinel)");
	sf = result.pointResults[0].signedDistance;
	CHECK(approx(sf, 0.15), "single-scope behaviour must be unchanged from E1: value written verbatim");
}
