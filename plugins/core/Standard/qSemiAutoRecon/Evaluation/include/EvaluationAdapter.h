#pragma once

// The qCC_db/qCC boundary layer of the Evaluation tab's core (pattern: PlanarEntityAdapter for
// TrimRelations, SeededPlanePlugin::ensureCloudOctree() for octree setup). Converts a selected
// ccFacet's LIVE plane+contour and the scanned scene's ccPointCloud candidates into the CC-free
// EvaluationEngine::evaluateFacet() call, then writes the per-point result back onto the source
// cloud's "SASR_Deviation" scalar field. NO UI here (P08) -- this is the call surface P09's
// Evaluation tab will drive.

#include "../include/EvaluationEngine.h"

#include <cstddef>
#include <vector>

class ccFacet;
class ccHObject;
class ccMainAppInterface;
class ccPointCloud;

namespace EvaluationAdapter
{
	//! Name of the scalar field this module writes on a source cloud (P08 spec). Exposed so P09
	//! can look it up (e.g. to re-select it as the currently displayed SF) without duplicating the
	//! literal.
	extern const char* const kDeviationScalarFieldName;

	//! Outcome of evaluateSelectedFacets() for ONE facet, echoing back which facet + source cloud
	//! it belongs to (the caller passed ccHObject*s in; this is deliberately UID-free -- see
	//! "Lifetime-Disziplin" below) plus its aggregated metrics.
	struct FacetEvaluationOutcome
	{
		//! The facet this outcome belongs to (same pointer identity as the caller's input list,
		//! valid only for the duration of the current call -- see doc comment on
		//! evaluateSelectedFacets()).
		ccFacet* facet = nullptr;
		//! The source cloud whose scalar field was written for this facet's in-scope points (may
		//! be nullptr if no source cloud candidate was found for this facet at all -- see
		//! "kein Punkt im Scope"/no-source-cloud case in evaluateSelectedFacets()'s doc comment).
		ccPointCloud* sourceCloud = nullptr;
		EvaluationMetrics metrics;
	};

	//! Pipeline step (a)+(b)+(c)+(d)+(e) of P08, run once per call across ALL of `facets`:
	//!
	//! (a) For each facet, PlanarEntityAdapter::fromFacet() reads its LIVE plane equation +
	//!     current contour (works around ccFacet::getSurface()'s documented unreliability, see
	//!     projectPlan.md "Bekannte Totcode-Befunde").
	//! (b) Source clouds are found via a full DB-tree scan rooted at `dbRoot`, EXCLUDING both
	//!     TrimRelations' own results subtree (metadata key "PlaneRelations.CollectionType" ==
	//!     "RelationResults") and SeededPlane's own results subtree ("SeededPlane.CollectionType"
	//!     == "SeededPlaneResults") -- same DB-scan PATTERN as qPlaneRelations::
	//!     collectObstructingClouds() (V70b), reimplemented standalone here rather than reusing
	//!     that private method (Evaluation stays decoupled from both tab controllers). For each
	//!     candidate cloud, an octree (built on demand, cached on the cloud like
	//!     SeededPlanePlugin::ensureCloudOctree()) is queried for points within the facet's
	//!     bounding-sphere radius of its center -- a cheap pre-filter, not the final scope test.
	//! (c) Each pre-filtered candidate point is passed to EvaluationEngine::evaluateFacet(), which
	//!     applies the exact analytic plane-distance + RelationEngine::isPointInsideConvexPolygon()
	//!     contour test (E1a) and the `params.maxDistance` gate.
	//! (d) For every source cloud that contributed at least one in-scope point across ANY facet in
	//!     this call, its "SASR_Deviation" scalar field is fully reset to NAN_VALUE ONCE at the
	//!     start of this call (see the NaN-reset doc comment below), then populated with every
	//!     in-scope point's signed distance, then computeMinAndMax() + setSymmetricalScale(true) +
	//!     setCurrentDisplayedScalarField() + showSF(true) are applied (V70c / qM3C2Process.cpp
	//!     precedent) exactly once per touched cloud at the end of the call.
	//!     **E2:** a point whose scope overlaps more than one selected facet (e.g. an interior
	//!     corner) gets the SIGNED distance to whichever of those facets is actually nearest
	//!     (smallest absolute value), not whichever facet happened to be processed last --
	//!     EvaluationEngine::shouldReplaceDeviation() decides this per point as each facet is
	//!     written (order-independent result). The per-facet METRICS (RMS/mean/max/count
	//!     returned below) are unaffected by this and keep covering each facet's own FULL scope
	//!     -- a point in an overlap still counts toward every one of its facets' metrics, only
	//!     the SF DISPLAY aggregates the minimum (see projectPlan.md "Evaluation-Reiter:
	//!     fachlicher Rahmen").
	//! (e) Returns one FacetEvaluationOutcome per input facet, in the same order as `facets`
	//!     (including facets with metrics.count == 0 -- "no point in scope" is a valid, reported
	//!     outcome, not an omission).
	//!
	//! NaN-reset semantics (projectPlan.md "Evaluation-Reiter" NaN-Entscheidung, verbindlich): a
	//! source cloud's OWN "SASR_Deviation" field (if it already exists from an earlier call) is
	//! reset to NaN in full before this call's points are written -- points belonging to a facet
	//! that was selected in a PREVIOUS call but is NOT part of `facets` this time do NOT keep their
	//! old value. This makes the field's content a pure function of the CURRENT `facets` selection,
	//! never of call history.
	//!
	//! Lifetime-Disziplin (Statusanalyse 2.2): this function holds no raw pointer beyond its own
	//! call -- every ccFacet*/ccPointCloud* in `facets`/the returned outcomes is only ever the
	//! caller's own live pointer, echoed back, never cached. Callers (P09) must not retain a
	//! FacetEvaluationOutcome across a DB mutation without re-resolving by UID.
	std::vector<FacetEvaluationOutcome> evaluateSelectedFacets(const std::vector<ccFacet*>& facets,
	                                                            ccHObject* dbRoot,
	                                                            const EvaluationParams& params,
	                                                            ccMainAppInterface* app);
}
