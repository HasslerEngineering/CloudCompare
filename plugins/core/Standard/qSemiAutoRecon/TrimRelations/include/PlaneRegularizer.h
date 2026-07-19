#pragma once

// S1 (Constraint-Snapping / Ebenen-Regularisierung): CC-/Qt-free engine, same pattern as
// RelationEngine.h -- pure math/clustering over small caller-defined structs (CCVector3d only,
// from CCCoreLib), no CC/Qt types, fully unit-testable in qPlaneRelationsTests.
// qPlaneRelations.cpp is the sole CC/Qt-facing boundary layer: it builds RegularizerPlaneInfo
// from PlanarSurface/ccHObject and applies the resulting proposals back onto the scene (new
// ccFacet per applied proposal, existing supersede/undo/edge-maintenance machinery -- see
// qPlaneRelations::onRegularizePlanesRequested()/performRegularize()).

#include <CCGeom.h>

#include <vector>

//! One caller-supplied planar entity, as far as PlaneRegularizer needs to know about it.
struct RegularizerPlaneInfo
{
	//! Caller-defined identifier (e.g. an index into its own PlanarEntityAdapter::collect()
	//! result) -- opaque to this engine, only ever echoed back via SnapProposal::id/familyLeaderId.
	int id = -1;
	//! Need not be unit -- normalized internally.
	CCVector3d normal;
	//! Rotation pivot for this plane (see rotateBoundaryToNormal()) -- typically the boundary's
	//! own vertex-average centroid (RelationEngine.cpp's centroidOf() convention, reused here by
	//! computePolygonAreaAndCentroid() below).
	CCVector3d centroid;
	//! D5 (Johannes, 2026-07-19): within an azimuth snap group the plane with the LARGEST area
	//! leads -- its (already tilted) azimuth becomes the exact family grid, every other member
	//! snaps onto it (see computeProposals()). Caller decides the metric: real polygon area when a
	//! boundary is available (always true for qSemiAutoRecon's Trim & Relations entities --
	//! computePolygonAreaAndCentroid() below), or a point-count proxy per the Roadmap's documented
	//! fallback ("meiste Punkte, falls Fläche nicht verfügbar") for a future caller that lacks a
	//! boundary. Larger wins; ties broken by the lower `id` (deterministic, no other meaning).
	double area = 0.0;
};

enum class RegularizerSnapKind
{
	//! Normal snapped exactly to +/-referenceUpAxis (floor/ceiling).
	Horizontal,
	//! Normal tipped exactly into the plane perpendicular to referenceUpAxis (a wall) -- and, if
	//! this plane is not its azimuth family's leader, additionally rotated onto the family's
	//! 0/90/180/270 grid (D5).
	Vertical
};

struct RegularizerSnapProposal
{
	int id = -1;
	RegularizerSnapKind kind = RegularizerSnapKind::Horizontal;
	//! Final proposed unit normal (already includes both the tilt step and, for a non-leader
	//! Vertical plane, the azimuth-grid step).
	CCVector3d newNormal;
	//! Angle in degrees ([0, 180]) between the ORIGINAL (input) normal and `newNormal` -- the
	//! combined effect of every step this proposal applies. This is the report's "Winkelabweichung
	//! vor Snap" column. A value very close to 0 is a valid, still-listed "already exact" proposal
	//! (Roadmap S1 spec) -- no special flag here, the caller's UI decides the display threshold.
	double deviationDeg = 0.0;
	//! Vertical only: true if this plane's OWN (already tilted) azimuth defines the family's
	//! reference grid -- D5's leader is by definition never itself azimuth-rotated. Always false
	//! for Horizontal (the concept doesn't apply -- floors/ceilings aren't clustered by azimuth).
	bool isFamilyLeader = false;
	//! Vertical only: the `id` of this plane's family leader (equals `id` itself when
	//! isFamilyLeader is true). -1 for Horizontal.
	int familyLeaderId = -1;
};

namespace PlaneRegularizer
{
	//! S1: classifies and computes exact-snap proposals for every plane in `planes` that falls
	//! within `toleranceDeg` of horizontal OR vertical (a plane outside BOTH tolerances is omitted
	//! entirely from the result -- real building skew, not sensor/fit noise, per the Roadmap S1
	//! spec "Ebenen ausserhalb jeder Toleranz erscheinen NICHT im Report"). Priority per plane,
	//! exactly as specified: 1) horizontal, 2) vertical (+ azimuth family, D5) -- a plane within
	//! tolerance of both (only geometrically possible once toleranceDeg > 45) is classified
	//! horizontal. Comparisons are inclusive (<=), so a plane exactly AT the tolerance boundary is
	//! still a candidate.
	//!
	//! Azimuth families (vertical planes only): two planes belong to the same family iff their
	//! (already tilted) azimuths, taken modulo 90 degrees, agree within `toleranceDeg` (circular
	//! distance on the mod-90 circle, so e.g. 89.6 deg and 0.2 deg are 0.6 deg apart, not 89.4).
	//! Assignment is greedy, largest-area-first (D5): the largest still-unassigned vertical plane
	//! becomes a new family's leader; every other still-unassigned plane whose mod-90 azimuth is
	//! within tolerance of the leader's joins that family. The leader's OWN final normal is its
	//! tilted normal, unchanged by azimuth (never itself rotated); every other member's FULL
	//! (not mod-90) azimuth snaps to the nearest of {leaderAzimuth + k*90, k in Z} -- this preserves
	//! which of the four cardinal directions the wall was already closest to (never flips a wall to
	//! face the opposite way).
	//!
	//! `referenceUpAxis` isolates the "what counts as vertical" reference in exactly one place
	//! (Roadmap S1: "im Code an EINER Stelle als Konstante/Parameter isolieren" -- a future S2
	//! work-coordinate-system only ever needs to swap this one parameter, nothing else here).
	//! Defaults to the global +Z axis (today's only reference). Need not be unit; normalized
	//! internally.
	std::vector<RegularizerSnapProposal> computeProposals(const std::vector<RegularizerPlaneInfo>& planes,
	                                                       double toleranceDeg,
	                                                       const CCVector3d& referenceUpAxis = CCVector3d(0, 0, 1));

	//! Rotates every point of `boundary` from `oldNormal` to `newNormal` via the shortest-arc
	//! rotation (Rodrigues' rotation formula) about an axis THROUGH `centroid` (the axis direction
	//! is cross(oldNormal, newNormal), which by construction lies in `centroid`'s own plane) --
	//! `centroid` is therefore invariant, it is the pivot itself, not merely a nearby point spared
	//! by coincidence. Returns `boundary` unchanged if `oldNormal`/`newNormal` are already
	//! (quasi-)parallel (nothing to rotate -- the "already exact" case). Not intended for the
	//! (never occurring at S1's small tolerances) near-180-degree case: a degenerate near-zero
	//! cross product is always treated as "already aligned", never as "needs a 180 deg flip".
	std::vector<CCVector3d> rotateBoundaryToNormal(const std::vector<CCVector3d>& boundary,
	                                                const CCVector3d& centroid,
	                                                const CCVector3d& oldNormal,
	                                                const CCVector3d& newNormal);

	//! Vertex-average centroid (matches RelationEngine.cpp's own centroidOf() convention -- exact
	//! for regular polygons, a documented simplification for irregular ones; facets/planes are
	//! convex by construction elsewhere in this codebase -- see RelationEngine.h's
	//! isPointInsideConvexPolygon() doc comment -- so the approximation stays close in practice)
	//! plus the polygon's real 3D area (Newell-style sum-of-cross-products about that centroid,
	//! works for any planar polygon, convex or not). Degenerate input (fewer than 3 points) yields
	//! outArea=0 and outCentroid=(0,0,0).
	void computePolygonAreaAndCentroid(const std::vector<CCVector3d>& boundary, double& outArea, CCVector3d& outCentroid);
}
