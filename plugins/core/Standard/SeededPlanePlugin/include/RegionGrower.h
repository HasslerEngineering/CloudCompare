#pragma once

#include "FittedPlane.h"
#include "PlaneFitter.h"

#include <CCGeom.h>

#include <vector>

namespace CCCoreLib
{
	class DgmOctree;
}

//! Parameters controlling how far/aggressively a seed region is grown.
struct RegionGrowingParams
{
	//! Neighborhood radius used for each growth step (typically the seed capture radius).
	double growthRadius = 0.0;
	//! Maximum distance from the current plane fit for a candidate point to be accepted.
	double distanceThreshold = 0.0;
	//! Hard cap on the number of points in the grown region (0 = unlimited).
	unsigned maxPoints = 0;
	//! Plane is re-fitted after this many newly accepted points (keeps the growth direction
	//! correct as the region extends away from the initial seed).
	unsigned refitEveryNPoints = 50;
	//! Safety cap on FIFO iterations, independent of maxPoints (avoids runaway loops).
	unsigned maxIterations = 200000;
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
	RegionGrowingResult grow(CCCoreLib::DgmOctree* octree,
	                          int                   seedId,
	                          const std::vector<unsigned>& seedPointIndices,
	                          const RegionGrowingParams&   params) const;

private:
	PlaneFitter m_planeFitter;
};
