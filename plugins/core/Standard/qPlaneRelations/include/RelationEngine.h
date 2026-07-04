#pragma once

// CC-/Qt-free relation core (pattern: SeededPlane's PlaneFitter/RegionGrower). Only
// CCCoreLib base types (CCVector3d) plus the standard library -- keep it that way so the
// standalone test executable stays Qt-free (see tests/).

#include <CCGeom.h>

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
}
