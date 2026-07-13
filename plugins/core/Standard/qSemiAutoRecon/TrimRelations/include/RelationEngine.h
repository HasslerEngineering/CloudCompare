#pragma once

// CC-/Qt-free relation core (pattern: SeededPlane's PlaneFitter/RegionGrower). Only
// CCCoreLib base types (CCVector3d) plus the standard library -- keep it that way so the
// standalone test executable stays Qt-free (see tests/).

#include <CCGeom.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

//! Source-agnostic planar entity: geometry is the contract, everything else is enrichment.
struct PlanarSurface
{
	//! Unit normal of the supporting plane.
	CCVector3d normal;
	//! Plane equation constant: normal . x = d.
	double d = 0.0;
	//! Closed boundary polygon (3D points lying in the plane, no repeated end point).
	std::vector<CCVector3d> boundary;
	//! Display name of the source entity (informational only).
	std::string sourceName;
	//! Caller-side identifier (informational only).
	int id = -1;
};

struct RelationParams
{
	//! Max distance boundary polygon <-> intersection line for an edge to be created.
	double proximityGate = 0.05;
	//! Classification boundary parallel/intersecting; also used for the orthogonal flag.
	double parallelAngleToleranceDeg = 2.0;
	//! Max mutual plane distance for "coplanar".
	double coplanarDistanceTolerance = 0.02;
	//! Edges shorter than this are discarded as numerical noise.
	double minEdgeLength = 0.01;
	//! Max distance a candidate three-plane corner point may have from any of its triple's
	//! existing edges (point-to-segment distance) to be accepted. Also implicitly bounds how
	//! far an edge can be extended in computeCornerPoints()'s stage 2.
	double maxCornerDistance = 1.0;
	//! Stage 2 of computeCornerPoints(): extend each intersecting pair's clipped edge toward
	//! the nearest accepted corner point beyond either end. Never shortens an edge.
	bool extendEdges = true;
};

enum class RelationType
{
	Intersecting,
	Parallel,
	Coplanar
};

struct PlaneRelation
{
	//! Indices into the input surface vector.
	int indexA = -1;
	int indexB = -1;
	RelationType type = RelationType::Intersecting;
	//! Orientation-free angle between the planes, folded to [0 deg, 90 deg].
	double angleDeg = 0.0;
	//! Intersecting pairs only: |90 deg - angle| <= parallel tolerance.
	bool orthogonal = false;
	//! Parallel/coplanar pairs only: min(|AB.N1|, |AB.N2|) with A/B = boundary centroids.
	double distance = 0.0;

	//! Intersecting pairs only: clipped intersection edge (if the surfaces really meet).
	bool hasEdge = false;
	CCVector3d edgeStart;
	CCVector3d edgeEnd;
	CCVector3d edgeDirection;
	double edgeLength = 0.0;

	//! Set once at edge creation (M1 clipping), before any computeCornerPoints() stage-2
	//! extension -- the final (possibly extended) length is edgeLength.
	double clippedLength = 0.0;
	//! Whether computeCornerPoints() moved edgeStart/edgeEnd outward to reach a corner.
	bool extendedStart = false;
	bool extendedEnd = false;
	//! R9: set by computeForcedEdge() (never by computePairRelation()) -- an interactively
	//! forced edge whose interval is the union of both boundaries' projections, not their
	//! M1-clipped intersection.
	bool forced = false;
};

//! R9: why computeForcedEdge() did not produce an edge.
enum class ForcedEdgeReason
{
	Success,
	//! The pair is parallel/coplanar (angle <= params.parallelAngleToleranceDeg, or a
	//! numerically-parallel line/plane-system solve) -- no intersection line exists.
	Parallel
};

//! R9: result of computeForcedEdge(). `relation` is only meaningful when
//! `reason == ForcedEdgeReason::Success`.
struct ForcedEdgeResult
{
	ForcedEdgeReason reason = ForcedEdgeReason::Parallel;
	PlaneRelation relation;
};

//! A validated three-plane intersection point (see RelationEngine::computeCornerPoints).
struct CornerPoint
{
	CCVector3d position;
	//! Indices into the input surface vector; always indexA < indexB < indexC.
	int indexA = -1;
	int indexB = -1;
	int indexC = -1;
	//! How many of the triple's three pairwise relations have hasEdge == true (2 or 3).
	int edgeCount = 0;
};

//! R10a: outcome of trimConvexPolygon().
enum class TrimStatus
{
	//! `polygon`/`contactStart`/`contactEnd` are valid.
	Success,
	//! The cutting line misses `target` entirely and `target` lies on the discard side --
	//! trimming it would remove the whole surface. Refused, no result.
	WouldVanish,
	//! `target`/`cutter` are quasi-parallel (same gate as computePairRelation()/
	//! computeForcedEdge(), i.e. params.parallelAngleToleranceDeg) -- no usable cutting line.
	Parallel,
	//! `keepPoint` lies on the cutting line itself (within tolerance) -- the caller cannot
	//! tell which side to keep. Caller should ask the user to click more decisively.
	AmbiguousSide
};

//! R10a: result of trimConvexPolygon(). Only `polygon`/`contactStart`/`contactEnd` are
//! meaningful when `status == TrimStatus::Success`.
struct TrimResult
{
	TrimStatus status = TrimStatus::Parallel;
	//! Ordered, convex polygon in `target`'s plane (3D points).
	std::vector<CCVector3d> polygon;
	//! Contact segment on the cutting line, in `target`'s plane (Start = smaller line
	//! parameter, End = larger).
	CCVector3d contactStart;
	CCVector3d contactEnd;
};

//! R11i (B21): one previously-applied, real trim cut, oriented as a KEEP half-space --
//! `normal.dot(p) >= d` holds for every point that survived that cut. Persisted (chained,
//! oldest first) on a trimmed facet's own metadata (PlaneRelations.TrimConstraints) so a
//! LATER operation on that facet (specifically, Close Corner's expandConvexPolygonToPoint())
//! can refuse to silently grow the polygon back across a cut the user already made and
//! confirmed. `normal` is NOT required to be unit (expandConvexPolygonToPoint() normalizes
//! defensively), but is always stored already keep-oriented -- never the raw cutter
//! normal/d if the kept side was the negative one.
struct TrimConstraint
{
	CCVector3d normal;
	double d = 0.0;
};

//! R11i (B21) / R11k (design revised): outcome of expandConvexPolygonToPoint(). Always
//! Success now -- see R11k's doc comment on ExpandToPointResult for why the earlier
//! CornerBehindPriorTrim refusal was removed. Kept as an enum (rather than dropping the field
//! outright) so a future, different refusal reason has a slot to land in without another
//! signature change.
enum class ExpandStatus
{
	//! `polygon` is valid.
	Success,
	//! A diagnostic guard tripped; caller should abort the operation and surface the guard
	//! message rather than continuing with partial geometry assumptions.
	GuardTripped
};

//! R11i (B21): result of expandConvexPolygonToPoint(). `polygon` is only meaningful when
//! `status == ExpandStatus::Success` (currently the only possible status, see ExpandStatus).
//!
//! R11k (design revised, P3 from the R11f-R11i acceptance round): the original R11i rule --
//! "a prior real trim is a promise; if `point` violates it, refuse the whole expansion
//! atomically" -- is replaced by an explicit user decision: Close Corner OVERRIDES a violated
//! prior trim instead of refusing. A constraint `point` violates (beyond tolerance) is simply
//! left out of the clip -- never rejected -- and recorded in `overriddenConstraints` (oldest
//! first, same order as `constraints`) purely for the caller to build a status message /
//! console log line and to STRIP those entries from the constraint chain it persists onto the
//! resulting facet (an overridden constraint must not haunt the next operation on that facet as
//! a ghost gate). Every constraint `point` does NOT violate is still clipped against, exactly as
//! in R11i -- this only removes the atomic refusal, not the "don't silently regrow past a
//! *respected* constraint" protection.
struct ExpandToPointResult
{
	ExpandStatus status = ExpandStatus::Success;
	std::vector<CCVector3d> polygon;
	//! R11k: the subset of the input `constraints` that `point` violated and that were
	//! therefore excluded from the clip (and must be excluded from the resulting facet's own
	//! constraint chain too). Empty when nothing was overridden.
	std::vector<TrimConstraint> overriddenConstraints;
	std::string guardMessage;
};

//! R11j (B21-Rest): outcome of applyTrimConstraints().
enum class ApplyConstraintsStatus
{
	//! `polygon` is valid and non-degenerate.
	Success,
	//! Clipping against the given constraints leaves fewer than 3 distinct vertices -- the same
	//! "nothing geometrically meaningful survives" case trimConvexPolygon() treats as
	//! WouldVanish. Refused, no result.
	Empty,
	//! A diagnostic guard tripped; caller should abort the operation and surface the guard
	//! message rather than continuing with partial geometry assumptions.
	GuardTripped
};

//! R11j (B21-Rest): result of applyTrimConstraints(). `polygon` only meaningful when
//! `status == ApplyConstraintsStatus::Success`.
struct ApplyConstraintsResult
{
	ApplyConstraintsStatus status = ApplyConstraintsStatus::Success;
	std::vector<CCVector3d> polygon;
	std::string guardMessage;
};

//! Optional diagnostics hooks for crash/freeze investigation. Default behavior remains unchanged
//! when this is omitted/null.
struct RelationDiagnostics
{
	//! Called only for exceptional diagnostic events (currently guard trips).
	std::function<void(const std::string&)> log;
};

namespace RelationEngine
{
	//! Computes all pairwise relations between the given surfaces. R9h: pairs listed in
	//! `excludePairs` (index pairs, order-independent) are skipped entirely -- no relation
	//! entry is produced for them at all, consistent with computeCornerPoints()'s "missing
	//! pair == no edge" semantics. Used so a "Compute Relations" run doesn't create a
	//! duplicate auto edge for a pair already represented by an interactive/manual edge.
	std::vector<PlaneRelation> computeRelations(const std::vector<PlanarSurface>& surfaces,
	                                            const RelationParams& params,
	                                            const std::vector<std::pair<int, int>>& excludePairs = {});

	//! Classifies and (for intersecting pairs) clips a single pair. Exposed for tests.
	PlaneRelation computePairRelation(const PlanarSurface& a, const PlanarSurface& b,
	                                  const RelationParams& params);

	//! Computes validated three-plane corner points from already-computed pairwise
	//! `relations` (as produced by computeRelations() on the same `surfaces`). After the
	//! degeneracy/topology/distance gates (1-3), a fourth shadowing gate (R7) rejects a
	//! candidate that lies beyond a given end of one of its triple's real edges if another
	//! gate-1..3 candidate beyond that *same* end is strictly nearer to it -- unless the
	//! candidate falls inside the edge's clipped interval (T-junction case), which is always
	//! admissible. A candidate is accepted only if it is admissible on every real edge of its
	//! triple. Single pass over the fixed gate-1..3 candidate set: rejecting one shadowed
	//! candidate could in theory free one further behind it, but no fixpoint iteration is
	//! done until a real case forces it (documented M2 simplification). Then -- if
	//! params.extendEdges -- extends each intersecting pair's edge outward to the nearest
	//! *accepted* corner beyond either end (never shortens). Mutates `relations` in place
	//! (edge geometry/extension flags only, never indices/type/angle/distance).
	std::vector<CornerPoint> computeCornerPoints(const std::vector<PlanarSurface>& surfaces,
	                                             std::vector<PlaneRelation>& relations,
	                                             const RelationParams& params);

	//! R9 (interactive click-move-click mode): forces an edge between exactly `a` and `b`,
	//! independent of any proximity gate or the other surface's own clipped interval. The
	//! interval is the union of both boundaries' vertex projections onto the intersection
	//! line, so the edge spans both surfaces including any gap between them. Fails only for
	//! parallel/coplanar pairs (see ForcedEdgeReason). `indexA`/`indexB` are left at -1 (as
	//! in computePairRelation()) -- the caller sets them.
	ForcedEdgeResult computeForcedEdge(const PlanarSurface& a, const PlanarSurface& b,
	                                   const RelationParams& params);

	//! R10a (Pick & Trim): trims -- or extends -- a convex planar polygon (`target`) against
	//! a cutting plane (`cutter`, only its normal/d are used), keeping the side that contains
	//! `keepPoint` (a 3D point expected to lie in `target`'s plane, e.g. the click that picked
	//! the target). Case split:
	//! - The cutting line crosses `target`'s boundary: Sutherland-Hodgman clip against the
	//!   keep half-plane (a single cutting edge, so convex stays convex). The contact segment
	//!   is exactly the new edge created on the line.
	//! - The line misses `target` and `target` lies entirely on the keep side (e.g. a wall
	//!   that doesn't quite reach the floor plane yet): TrimStatus::Success, but the polygon
	//!   is *extended* -- the two boundary points that are extremal along the line's own
	//!   direction are projected onto the line, and the result is the convex hull of the
	//!   original polygon plus those two projections. The contact segment spans the
	//!   projection (see projectPlan.md R10-Vorentscheidungen "Verlaengern").
	//! - The line misses `target` and `target` lies entirely on the discard side:
	//!   TrimStatus::WouldVanish (refused, never silently deletes the surface).
	//! - `target`/`cutter` are quasi-parallel: TrimStatus::Parallel.
	//! - `keepPoint` is (within tolerance) exactly on the cutting line: TrimStatus::
	//!   AmbiguousSide.
	//! A resulting polygon collapsing to fewer than 3 distinct vertices (e.g. the line only
	//!   grazes a single corner) is treated the same as TrimStatus::WouldVanish -- documented
	//!   R10a simplification, see RelationEngine.cpp.
	TrimResult trimConvexPolygon(const PlanarSurface& target, const PlanarSurface& cutter,
	                             const CCVector3d& keepPoint, const RelationParams& params);

	//! R11b (Close Corner): standalone three-plane intersection point, using exactly the
	//! same determinant gate and Cramer's-rule position formula as computeCornerPoints()'s
	//! Stage 1 -- but without its topological (Gate 2)/distance (Gate 3)/shadowing (Gate 4)
	//! gates, which all require an already-computed relation graph (real edges) that don't
	//! exist yet at Close Corner's pre-trim degeneracy-check point. Returns false (leaving
	//! `outCorner` untouched) if any two of the three normals are quasi-parallel (same
	//! `params.parallelAngleToleranceDeg`-driven degeneracy the trim/edge code already uses)
	//! or all three normals are coplanar (det near zero) -- both are exactly what
	//! `kCornerDegenerateDetThreshold` catches in computeCornerPoints() too.
	bool computeThreePlaneCorner(const PlanarSurface& a, const PlanarSurface& b, const PlanarSurface& c,
	                             CCVector3d& outCorner);

	//! R11c (B17): given a convex planar polygon `polygon` (lying in the plane normal.x=d) and a
	//! point `point` expected to lie in the same plane (e.g. a three-plane corner point, which by
	//! construction satisfies this plane's equation too), returns the convex hull of polygon+point
	//! (R10a's convexHull2D() monotone chain) -- i.e. `polygon` unchanged in shape (though possibly
	//! reordered/rewound) if `point` already lies inside/on its boundary, otherwise the smallest
	//! convex expansion that includes it. `point` is projected onto the plane first (tolerates
	//! small off-plane noise, same pattern as trimConvexPolygon()'s keepPoint/anchor handling).
	//! Root cause this fixes (B17): trimConvexPolygon()'s "extend" branch only reaches as far as
	//! the target polygon's OWN projected width along the cutting line -- a three-plane corner
	//! point can lie beyond that width (its position is set by a THIRD plane the extend branch
	//! doesn't know about), so a Close Corner chain of two trims per surface can complete
	//! successfully without the resulting polygon actually touching the corner. Called after
	//! Close Corner's chained trims, with the corner point itself.
	//!
	//! R11i (B21): `constraints` (default empty, backward compatible) are every real trim cut
	//! previously applied to this polygon's facet (see TrimConstraint's doc comment). The
	//! expanded hull is clipped (Sutherland-Hodgman, restricted to this plane) against every
	//! constraint `point` does NOT violate -- without this, hull(polygon + point) alone can
	//! reach back across a constraint's line on the side AWAY from `point`, silently re-adding
	//! area an earlier trim removed (B21's "Fläche in Bereichen hinzugefügt, die zuvor bereits
	//! weggetrimmt waren").
	//!
	//! R11k (design revised): a constraint `point` DOES violate is no longer a refusal reason --
	//! it is simply excluded from the clip and reported back via
	//! ExpandToPointResult::overriddenConstraints (see that field's own doc comment for the
	//! rationale). `status` is therefore always ExpandStatus::Success.
	ExpandToPointResult expandConvexPolygonToPoint(const std::vector<CCVector3d>& polygon,
	                                               const CCVector3d& normal, double d,
	                                               const CCVector3d& point,
	                                               const std::vector<TrimConstraint>& constraints = {},
	                                               const RelationDiagnostics* diagnostics = nullptr);

	//! R11j (B21-Rest): clips an already-computed convex polygon (`polygon`, lying in the plane
	//! normal.x=d) against every given prior TrimConstraint -- Sutherland-Hodgman, same
	//! clipPolygon2D() math expandConvexPolygonToPoint() uses for its own constraint pass, but
	//! WITHOUT touching trimConvexPolygon() itself (R9a precedent: that function stays
	//! untouched). Root cause this fixes (B21-Rest/R11j): trimConvexPolygon()'s "extend" branch
	//! (case b -- the target polygon lies entirely on the keep side, the cutting line beyond it)
	//! only knows about the CURRENT cutter. It can extend the polygon (convex hull of the
	//! boundary plus two line projections) far enough to reach back across an entirely
	//! unrelated, earlier real trim's cut line, silently re-adding area that trim already
	//! removed -- the Verlaengern-Zweig counterpart of B21, which R11i already fixed for Close
	//! Corner's expandConvexPolygonToPoint(). Intended caller: performTrim(), on
	//! trimConvexPolygon()'s result, against that side's own stored constraints (excluding the
	//! constraint the CURRENT trim step itself is about to add -- trimConvexPolygon() already
	//! applied exactly that cut).
	ApplyConstraintsResult applyTrimConstraints(const std::vector<CCVector3d>& polygon,
	                                            const CCVector3d& normal, double d,
	                                            const std::vector<TrimConstraint>& constraints,
	                                            const RelationDiagnostics* diagnostics = nullptr);

	//! E1a (V70b): lateral point-in-facet query for the Evaluation tab's re-scoping step. Facets
	//! are convex by construction (documented invariant, see projectPlan.md/session-handoff.md
	//! "E1 V70"), so this is deliberately a convex-only edge-sign test -- NOT a general point-in-
	//! polygon algorithm (no ray casting/winding number needed).
	//!
	//! Semantics:
	//! - The supporting plane's normal is derived from `polygon3D` itself (Newell's method, robust
	//!   against a single near-collinear vertex) -- there is no separate normal/d parameter, unlike
	//!   trimConvexPolygon()/expandConvexPolygonToPoint(). `point` is projected onto that plane
	//!   first (same tolerate-small-off-plane-noise pattern as trimConvexPolygon()'s keepPoint).
	//! - Only the LATERAL position (inside/outside the 2D contour) is judged -- the plane-normal
	//!   distance from `point` to the polygon's plane is deliberately NOT part of this test (a point
	//!   far above/below the plane but laterally inside still returns true). Checking that distance
	//!   is E1b's separate responsibility (deviation scalar field).
	//! - `tolerance` (>= 0) is applied per-edge in the same 2D frame clipPolygon2D() (RelationEngine.
	//!   cpp, anonymous namespace) uses for its own inside/outside split: a point exactly on an edge
	//!   or vertex counts as inside, and so does a point up to `tolerance` outside any edge's line.
	//! - Degenerate input (fewer than 3 points, or a polygon whose vertices are (quasi-)collinear so
	//!   no reliable normal/2D frame can be built) returns `false` -- never asserts/crashes.
	bool isPointInsideConvexPolygon(const CCVector3d& point, const std::vector<CCVector3d>& polygon3D,
	                                double tolerance);

	//! R16 (Bohrungsmarker/hole markers): intersects a camera ray (`rayOrigin` + `rayDirection`,
	//! direction need not be unit) with the plane `normal.x = d` (`normal` need not be unit --
	//! normalized internally). This is the "R16-Muster" the roadmap references for later reuse
	//! (S2/K1) -- a single, reusable ray/plane cut, deliberately factored out of any picking/
	//! viewport code so it stays CC-/Qt-free and unit-testable here alongside the rest of
	//! RelationEngine.
	//! Returns false (leaving `outPoint` untouched) if the ray is (quasi-)parallel to the plane
	//! (|dot(normal, rayDirection)| below a small fixed epsilon, same degeneracy-gate style as
	//! computePairRelation()'s parallel check) -- a genuine "no intersection" case, not an error.
	//! No sidedness/behind-the-camera check is performed here (callers that need "in front of the
	//! viewer only" apply that separately) -- this is a pure infinite-ray/infinite-plane cut.
	bool intersectRayWithPlane(const CCVector3d& rayOrigin, const CCVector3d& rayDirection,
	                           const CCVector3d& normal, double d, CCVector3d& outPoint);

	//! R16: returns `normal` (normalized) if it already points toward `viewerPosition` from
	//! `pointOnPlane` (i.e. `dot(normal, viewerPosition - pointOnPlane) >= 0`), otherwise the
	//! flipped normal -- so the result always points from the plane toward the side the viewer is
	//! on. Used to orient the hole marker's 20 mm normal line "Richtung Betrachter" (toward the
	//! viewpoint at the moment of the click), independent of whichever arbitrary orientation the
	//! source facet/plane's own fitted normal happens to have (PlanarEntityAdapter's fromPlane()/
	//! fromFacet() never guarantee an outward-facing convention, see their own doc comments).
	//! Degenerate input (near-zero `normal`) returns `normal` unchanged (nothing sensible to flip).
	CCVector3d orientNormalTowardViewer(const CCVector3d& normal, const CCVector3d& pointOnPlane,
	                                    const CCVector3d& viewerPosition);
}
