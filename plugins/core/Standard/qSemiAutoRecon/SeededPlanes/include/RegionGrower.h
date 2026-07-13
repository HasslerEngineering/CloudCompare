#pragma once

#include "FittedPlane.h"
#include "PlaneFitter.h"

#include <CCGeom.h>

#include <functional>
#include <vector>

namespace CCCoreLib
{
	class DgmOctree;
}

//! Parameters controlling how far/aggressively a seed region is grown.
struct RegionGrowingParams
{
	//! In-plane neighborhood search radius used for each growth step. Deliberately decoupled
	//! from the seed capture radius (T9): a large growth radius combined with a tight
	//! maxNormalDistance lets the region spread widely in-plane while still stopping cleanly
	//! at edges (the acceptance volume becomes a flat disc: wide in-plane, thin along the
	//! normal).
	double growthRadius = 0.0;
	//! Maximum point-to-plane distance along the normal for a candidate point to be accepted
	//! (T9: renamed from "distanceThreshold" to make the normal-only semantics explicit;
	//! behavior is unchanged).
	double maxNormalDistance = 0.0;
	//! Maximum unoriented angle in degrees between the local frontier patch normal and the
	//! current region normal. 0 disables both patch gates (orientation and planarity).
	double maxNormalAngleDeg = 20.0;
	//! Maximum min/max covariance eigenvalue ratio accepted for a frontier patch. This is an
	//! internal tuning parameter; 0.05 matches the initial T5 planarity warning heuristic.
	double maxPatchEigenValueRatio = 0.05;
	//! Maximum area (in cloud units squared) of the 2D bounding box of the region points
	//! projected onto the current plane fit (0 = unlimited). Growth stops hard the moment a
	//! candidate point would push this area over the limit (T9, replaces the old point-count
	//! limit as the user-facing growth bound).
	double maxArea = 0.0;
	//! Hard cap on the number of points in the grown region, purely as an internal safety net
	//! (0 = unlimited). No longer surfaced in the UI as of T9 -- maxArea is the user-facing
	//! growth limit.
	unsigned maxPoints = 0;
	//! Plane is re-fitted after this many newly accepted points (keeps the growth direction
	//! correct as the region extends away from the initial seed). The projected bounding box
	//! used for maxArea is fully rebuilt from all region points at each refit, since the plane
	//! frame rotates. Ignored when adaptiveRefit is true (T25: ring cadence supersedes it).
	unsigned refitEveryNPoints = 50;
	//! Safety cap on FIFO iterations, independent of maxPoints (avoids runaway loops).
	unsigned maxIterations = 200000;
	//! T25: false (default) preserves the original refitEveryNPoints-based cadence exactly,
	//! bit-identical to pre-T25 growth. True switches the refit cadence to once per fully
	//! processed BFS frontier generation ("ring") instead of every refitEveryNPoints accepted
	//! points, and activates the maxSeedOffset rollback check below.
	bool adaptiveRefit = false;
	//! T25: only consulted when adaptiveRefit is true. If, after a ring refit, any point in
	//! seedAnchorPoints (see grow()) is farther than this from the newly refitted plane, that
	//! refit is rolled back (the previous stable plane is kept instead) and growth stops at
	//! that ring -- keeps the plane from wandering away from the seed on curved surfaces. 0
	//! disables the check (a ring refit is then never rejected on this basis). Same units as
	//! maxNormalDistance.
	double maxSeedOffset = 0.0;
};

//! Result of a region-growing pass: the final point set and its plane fit.
struct RegionGrowingResult
{
	std::vector<CCVector3> points;
	std::vector<unsigned> pointIndices;
	FittedPlane finalFit;
};

//! Grows a planar region from a seed point set by iteratively absorbing neighboring points
//! that stay within a distance threshold of the (periodically refitted) plane.
/** Deliberately kept free of CloudCompare/Qt dependencies (CCCoreLib + PlaneFitter only) so
    it can be exercised in isolation later. Operates directly on a CCCoreLib::DgmOctree and
    its associated point cloud; callers pass a ccOctree (which extends DgmOctree) as-is.
**/
class RegionGrower
{
public:
	//! B34: invoked once for every intermediate plane refit performed DURING grow() -- both the
	//! point-count cadence (refitEveryNPoints) and the T25 per-ring cadence, including the
	//! (unchanged, rolled-back) plane on an adaptive-refit rollback, since that's also "the RMS
	//! was just recomputed and confirmed" from the caller's point of view. NOT invoked for the
	//! very first pre-growth fit (the caller already has/colors that one before calling grow(),
	//! T26) nor for the final fit (the caller uses RegionGrowingResult::finalFit for that,
	//! unchanged). Kept as a free function instead of a member/virtual so RegionGrower stays
	//! CC-/Qt-free (AGENTS.md) -- callers needing Qt-side effects (e.g. recoloring a sphere)
	//! capture what they need in the closure.
	using RefitObserver = std::function<void(const FittedPlane&)>;

	//! seedAnchorPoints (T25): one point per contributing seed (its capture anchor), consulted
	//! only when params.adaptiveRefit is true. Empty is fine when adaptiveRefit is false or
	//! params.maxSeedOffset is 0 (the check is skipped either way).
	RegionGrowingResult grow(CCCoreLib::DgmOctree* octree,
	                          int                   seedId,
	                          const std::vector<unsigned>& seedPointIndices,
	                          const RegionGrowingParams&   params,
	                          const std::vector<CCVector3>& seedAnchorPoints = {},
	                          const RefitObserver& onRefit = {}) const;

	//! Area of the 2D axis-aligned bounding box of `points` projected onto `plane`'s local
	//! frame (same basis createPlaneEntity() uses for the ccPlane extent). Exposed as a static
	//! helper so it can be reused for the maxArea growth limit and exercised directly by tests.
	static double projectedBoundingBoxArea(const FittedPlane& plane, const std::vector<CCVector3>& points);

private:
	PlaneFitter m_planeFitter;
};
