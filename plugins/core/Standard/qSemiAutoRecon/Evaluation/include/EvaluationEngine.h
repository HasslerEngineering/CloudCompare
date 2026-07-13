#pragma once

// CC-/Qt-free evaluation core (pattern: SeededPlane's PlaneFitter/RegionGrower, TrimRelations'
// RelationEngine). Only CCCoreLib base types (CCVector3d) plus the standard library -- keeps the
// standalone test executable Qt-free (see tests/). The qCC_db-facing glue (Facet/cloud/scalar-
// field access, octree pre-filtering) lives in EvaluationAdapter, not here.
//
// P08/E1b: implements V70b's geometric re-scoping (option i) -- no persistent point-to-facet
// index exists in the codebase (V70a), so every "Compute distances" run re-derives, per selected
// facet, which candidate points currently lie inside its CURRENT contour and how far they are
// from its plane. See docs/session-handoff.md "E1 V70" / docs/projectPlan.md "Evaluation-Reiter".

#include <CCGeom.h>

#include <cstddef>
#include <vector>

//! Parameters controlling a single facet's evaluation pass. Kept separate from the geometry
//! itself (FacetEvaluationInput) since a caller may reuse the same threshold across many facets
//! in one "Compute distances" run (P09's single "Max distance" spinbox, per P08).
struct EvaluationParams
{
	//! Candidate points whose absolute (unsigned) plane distance exceeds this are excluded from
	//! both the metrics and the scalar-field write (deliberately NOT clamped/saturated -- simply
	//! not considered part of this facet's evaluation). Must be > 0 for any point to ever match;
	//! 0 or negative excludes everything (documented degenerate case, see tests).
	double maxDistance = 0.0;
	//! Lateral (in-plane) contour tolerance forwarded as-is to
	//! RelationEngine::isPointInsideConvexPolygon()'s `tolerance` parameter (E1a). Real distance
	//! in the facet's plane, not an index/count.
	double contourTolerance = 0.0;
};

//! One evaluation candidate: a point together with the caller-side index it should be attributed
//! to when writing back into a scalar field (EvaluationAdapter's job, not this struct's). Kept as
//! a flat struct (rather than a parallel cloud-index vector) so the CC-free core never needs to
//! know what a "cloud" or "scalar field index" even is.
struct EvaluationCandidatePoint
{
	CCVector3d position;
	//! Caller-defined identifier (e.g. a point index in the source cloud). Only ever echoed back
	//! in EvaluationPointResult -- never interpreted by the engine itself.
	std::size_t candidateId = 0;
};

//! Per-point outcome of evaluateFacet(), for exactly the points that ended up IN this facet's
//! scope (inside the current contour AND within maxDistance). Points that fail either gate are
//! simply absent from the result vector -- see EvaluationResult::pointResults.
struct EvaluationPointResult
{
	std::size_t candidateId = 0;
	//! Signed plane distance (normal.dot(point - centroidOnPlane)), analytic, same formula as
	//! PlaneFitter.cpp's RMS computation (normal.dot(diff)) -- see V70b. Positive/negative side is
	//! whichever side the facet's stored normal points to; not otherwise normalized.
	double signedDistance = 0.0;
};

//! Aggregated per-facet metrics (P08 pipeline step (e)). Coverage/percentage-of-cloud is
//! deliberately NOT computed here (P08 explicitly defers it -- see EvaluationEngine.cpp doc
//! comment / session-handoff.md handoff note).
struct EvaluationMetrics
{
	//! Number of candidate points that ended up in this facet's scope (inside contour, within
	//! maxDistance). 0 if none -- "no point in scope" is not an error case (see
	//! EvaluationResult::pointResults being empty too).
	std::size_t count = 0;
	//! Root-mean-square of signedDistance over the in-scope points. 0 when count == 0 (documented
	//! empty-scope convention -- there is no meaningful RMS of an empty set, but returning NaN
	//! would force every caller to NaN-guard before display; see EvaluationEngine.cpp).
	double rms = 0.0;
	//! Signed arithmetic mean of signedDistance over the in-scope points. 0 when count == 0.
	double mean = 0.0;
	//! Largest ABSOLUTE signedDistance over the in-scope points (P08: "Max (betragsmaessig)").
	//! 0 when count == 0.
	double maxAbsolute = 0.0;
};

//! Full result of evaluateFacet(): the per-point detail (for the caller's scalar-field write) plus
//! the aggregated metrics (for the caller's per-facet report row).
struct EvaluationResult
{
	EvaluationMetrics metrics;
	//! One entry per in-scope candidate point (see EvaluationPointResult). Empty when
	//! metrics.count == 0 -- "no point in scope" is representable without any sentinel value.
	std::vector<EvaluationPointResult> pointResults;
};

namespace EvaluationEngine
{
	//! E2: the per-point SF aggregation decision when a candidate point falls inside more than one
	//! selected facet's scope (overlapping contours, e.g. an interior corner). `oldValue` is the
	//! value already written to this point's scalar field in the CURRENT run (NAN_VALUE if this is
	//! the first facet to touch the point this run -- see EvaluationAdapter's per-run NaN-reset,
	//! unchanged by E2), `newValue` is the signed distance just computed for another facet whose
	//! scope also contains this point. Returns true iff `newValue` should REPLACE `oldValue` --
	//! i.e. iff `oldValue` is NaN (nothing written yet) or `|newValue| < |oldValue|` (the new facet
	//! is strictly closer). Ties (`|newValue| == |oldValue|`) deliberately keep the OLD value (first
	//! writer wins on an exact tie) -- irrelevant for correctness (both distances are equally
	//! "nearest"), but makes the function's result a pure, order-independent function of the VALUE
	//! SET seen so far, not of "did an exact tie occur" (see EvaluationEngineTests' order-invariance
	//! case, which only requires equal-or-closer never regresses, not tie-breaking behaviour).
	//! Pure/CC-free by design (only <cmath>), independently unit-testable -- see P17.
	bool shouldReplaceDeviation(double oldValue, double newValue);

	//! Pipeline steps (c)+(e) of P08: for each candidate point, tests membership (lateral contour
	//! test via RelationEngine::isPointInsideConvexPolygon(), which itself re-derives the plane
	//! from `facetBoundary` via Newell's method -- see RelationEngine.h/E1a) and, if inside,
	//! computes the signed analytic plane distance and gates it against `params.maxDistance`
	//! (absolute value compared, so both sides of the facet are covered symmetrically). A point
	//! must pass BOTH gates (contour AND distance) to appear in the result.
	//!
	//! `facetNormal`/`facetD` are the facet's OWN plane equation (normal.dot(x) = facetD) as read
	//! by the caller from its current PlanarSurface/ccFacet -- passed explicitly (rather than
	//! re-derived from `facetBoundary` a second time here) so the exact plane used for the
	//! distance matches the one the caller already has (e.g. PlanarEntityAdapter::fromFacet()'s
	//! least-squares plane equation), not a possibly-slightly-different Newell renormalization of
	//! the same contour. `facetNormal` need not be pre-normalized; this function normalizes its
	//! own copy defensively (mirrors trimConvexPolygon()'s handling of caller-supplied normals in
	//! RelationEngine.cpp).
	//!
	//! Degenerate/empty cases (empty `candidates`, degenerate `facetBoundary` per E1a's own
	//! degeneracy rule, or a near-zero `facetNormal`) simply yield an EvaluationResult with
	//! `metrics.count == 0` and an empty `pointResults` -- never a crash/assert, matching E1a's
	//! and the rest of this file's degenerate-input convention.
	EvaluationResult evaluateFacet(const CCVector3d& facetNormal, double facetD,
	                               const std::vector<CCVector3d>& facetBoundary,
	                               const std::vector<EvaluationCandidatePoint>& candidates,
	                               const EvaluationParams& params);
}
