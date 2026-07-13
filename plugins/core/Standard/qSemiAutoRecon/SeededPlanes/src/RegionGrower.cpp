#include "../include/RegionGrower.h"

#include <DgmOctree.h>
#include <GenericIndexedCloudPersist.h>

#include <cmath>
#include <deque>
#include <algorithm>

namespace
{
	bool pointToPlaneDistance(const FittedPlane& plane, const CCVector3& point, double& distance)
	{
		if (!plane.valid)
		{
			return false;
		}

		distance = std::abs(static_cast<double>(plane.normal.dot(point - plane.centroid)));
		return true;
	}

	//! Builds an arbitrary but deterministic orthonormal in-plane frame from a plane normal
	//! (Gram-Schmidt against whichever world axis is least parallel to the normal). Kept
	//! CC-free (CCVector3 only) so RegionGrower doesn't need ccGLMatrix; the resulting in-plane
	//! rotation need not match createPlaneEntity()'s ccGLMatrix::FromToRotation exactly, only
	//! the projected bounding-box *area* (used for the maxArea growth limit) needs to
	//! correspond to what will end up on screen, and both are axis-aligned bboxes of the same
	//! point set on the same plane.
	void buildPlaneFrame(const CCVector3& normal, CCVector3& xAxis, CCVector3& yAxis)
	{
		CCVector3 reference(0, 0, 1);
		if (std::abs(normal.dot(reference)) > 0.9)
		{
			reference = CCVector3(1, 0, 0);
		}

		xAxis = reference.cross(normal);
		xAxis.normalize();
		yAxis = normal.cross(xAxis);
		yAxis.normalize();
	}

	//! Running 2D bounding box of points projected onto a plane's local frame.
	struct ProjectedBBox
	{
		CCVector3 xAxis;
		CCVector3 yAxis;
		double minU = 0.0, maxU = 0.0, minV = 0.0, maxV = 0.0;
		bool initialized = false;

		void reset(const FittedPlane& plane)
		{
			buildPlaneFrame(plane.normal, xAxis, yAxis);
			initialized = false;
		}

		double area() const
		{
			return initialized ? (maxU - minU) * (maxV - minV) : 0.0;
		}

		//! Returns the area the box would have if `point` (relative to `plane.centroid`) were
		//! included, without mutating the box.
		double areaWith(const FittedPlane& plane, const CCVector3& point) const
		{
			const CCVector3 d = point - plane.centroid;
			const double u = d.dot(xAxis);
			const double v = d.dot(yAxis);

			if (!initialized)
			{
				return 0.0;
			}

			const double newMinU = std::min(minU, u), newMaxU = std::max(maxU, u);
			const double newMinV = std::min(minV, v), newMaxV = std::max(maxV, v);
			return (newMaxU - newMinU) * (newMaxV - newMinV);
		}

		void extend(const FittedPlane& plane, const CCVector3& point)
		{
			const CCVector3 d = point - plane.centroid;
			const double u = d.dot(xAxis);
			const double v = d.dot(yAxis);

			if (!initialized)
			{
				minU = maxU = u;
				minV = maxV = v;
				initialized = true;
			}
			else
			{
				minU = std::min(minU, u);
				maxU = std::max(maxU, u);
				minV = std::min(minV, v);
				maxV = std::max(maxV, v);
			}
		}

		//! Full rebuild from all points against the (possibly just-refitted) plane -- needed
		//! whenever the plane changes, since the frame rotates with it.
		void rebuild(const FittedPlane& plane, const std::vector<CCVector3>& points)
		{
			reset(plane);
			for (const CCVector3& point : points)
			{
				extend(plane, point);
			}
		}
	};
}

double RegionGrower::projectedBoundingBoxArea(const FittedPlane& plane, const std::vector<CCVector3>& points)
{
	if (!plane.valid || points.empty())
	{
		return 0.0;
	}

	ProjectedBBox bbox;
	bbox.rebuild(plane, points);
	return bbox.area();
}

RegionGrowingResult RegionGrower::grow(CCCoreLib::DgmOctree*         octree,
                                        int                           seedId,
                                        const std::vector<unsigned>& seedPointIndices,
                                        const RegionGrowingParams&    params,
                                        const std::vector<CCVector3>& seedAnchorPoints,
                                        const RefitObserver&          onRefit) const
{
	RegionGrowingResult result;

	if (!octree || !octree->associatedCloud() || seedPointIndices.size() < 3 || params.growthRadius <= 0.0)
	{
		return result;
	}

	CCCoreLib::GenericIndexedCloudPersist* cloud = octree->associatedCloud();

	// Seed the region with the initial capture; fit once up front so growth has a plane to
	// measure candidates against.
	std::vector<bool> included(cloud->size(), false);
	std::deque<unsigned> frontier;

	result.points.reserve(seedPointIndices.size());
	result.pointIndices.reserve(seedPointIndices.size());
	for (unsigned index : seedPointIndices)
	{
		if (index >= included.size() || included[index])
		{
			continue;
		}

		included[index] = true;
		result.points.push_back(*cloud->getPoint(index));
		result.pointIndices.push_back(index);
		frontier.push_back(index);
	}

	FittedPlane currentPlane = m_planeFitter.fitPlane(seedId, result.points);
	if (!currentPlane.valid)
	{
		// Can't grow without a plane to measure against; caller falls back to the seed as-is.
		result.finalFit = currentPlane;
		return result;
	}

	const unsigned char level = octree->findBestLevelForAGivenNeighbourhoodSizeExtraction(static_cast<PointCoordinateType>(params.growthRadius));

	ProjectedBBox bbox;
	bbox.rebuild(currentPlane, result.points);
	bool areaLimitReached = params.maxArea > 0.0 && bbox.area() > params.maxArea;

	unsigned pointsSinceRefit = 0;
	unsigned iterations = 0;

	// T25: only tracked/used when params.adaptiveRefit is true -- otherwise these never
	// influence the loop below, preserving the exact pre-T25 growth for the default case.
	size_t ringRemaining = params.adaptiveRefit ? frontier.size() : 0;
	bool stopGrowth = false;

	while (!areaLimitReached
		&& !stopGrowth
		&& !frontier.empty()
		&& (params.maxPoints == 0 || result.points.size() < params.maxPoints)
		&& iterations < params.maxIterations)
	{
		++iterations;

		const unsigned frontPointIndex = frontier.front();
		frontier.pop_front();
		if (params.adaptiveRefit && ringRemaining > 0)
		{
			--ringRemaining;
		}

		CCCoreLib::DgmOctree::NeighboursSet neighbours;
		octree->getPointsInSphericalNeighbourhood(
			*cloud->getPoint(frontPointIndex),
			static_cast<PointCoordinateType>(params.growthRadius),
			neighbours,
			level);

		// T12: one PCA per processed frontier point, never per candidate. Near an
		// intersection the spherical patch contains the competing surface as well, making
		// it non-planar and/or rotating its normal away from the current region normal.
		if (params.maxNormalAngleDeg > 0.0)
		{
			if (neighbours.size() < 3)
			{
				continue;
			}

			std::vector<CCVector3> patchPoints;
			patchPoints.reserve(neighbours.size());
			for (const CCCoreLib::DgmOctree::PointDescriptor& neighbour : neighbours)
			{
				if (neighbour.point)
				{
					patchPoints.push_back(*neighbour.point);
				}
			}

			if (patchPoints.size() < 3)
			{
				continue;
			}

			const FittedPlane patchPlane = m_planeFitter.fitPlane(seedId, patchPoints);
			if (!patchPlane.valid || patchPlane.eigenValueRatio > params.maxPatchEigenValueRatio)
			{
				continue;
			}

			const double absNormalDot = std::clamp(
				std::abs(static_cast<double>(patchPlane.normal.dot(currentPlane.normal))), 0.0, 1.0);
			const double angleDeg = std::acos(absNormalDot) * 180.0 / 3.14159265358979323846;
			if (angleDeg > params.maxNormalAngleDeg)
			{
				continue;
			}
		}

		for (const CCCoreLib::DgmOctree::PointDescriptor& neighbour : neighbours)
		{
			if (!neighbour.point || neighbour.pointIndex >= included.size() || included[neighbour.pointIndex])
			{
				continue;
			}

			double distance = 0.0;
			if (!pointToPlaneDistance(currentPlane, *neighbour.point, distance) || distance >= params.maxNormalDistance)
			{
				continue;
			}

			// T9(c): hard-stop the moment accepting this point would push the projected
			// bounding-box area over the limit -- reject the point and end growth entirely
			// rather than shrinking an already-accepted region.
			if (params.maxArea > 0.0 && bbox.areaWith(currentPlane, *neighbour.point) > params.maxArea)
			{
				areaLimitReached = true;
				break;
			}

			included[neighbour.pointIndex] = true;
			result.points.push_back(*neighbour.point);
			result.pointIndices.push_back(neighbour.pointIndex);
			frontier.push_back(neighbour.pointIndex);
			bbox.extend(currentPlane, *neighbour.point);

			// T25: when adaptiveRefit is on, the point-count cadence is superseded by the
			// per-ring cadence below -- this branch is then simply never taken.
			if (!params.adaptiveRefit && ++pointsSinceRefit >= params.refitEveryNPoints)
			{
				FittedPlane refit = m_planeFitter.fitPlane(seedId, result.points);
				if (refit.valid)
				{
					currentPlane = refit;
					// The plane frame rotated -- the running bbox is only valid against the
					// frame it was built with, so rebuild it from scratch (T9(c)).
					bbox.rebuild(currentPlane, result.points);
					if (params.maxArea > 0.0 && bbox.area() > params.maxArea)
					{
						areaLimitReached = true;
					}
					// B34: the RMS just changed -- let the caller react immediately (e.g. recolor
					// the live-feedback sphere) instead of only seeing the final post-grow() RMS.
					if (onRefit)
					{
						onRefit(currentPlane);
					}
				}
				pointsSinceRefit = 0;
			}

			if (areaLimitReached || (params.maxPoints != 0 && result.points.size() >= params.maxPoints))
			{
				break;
			}
		}

		// T25: a ring is complete once every point that was queued at its start has been
		// processed (ringRemaining reaches 0) and it produced at least one accepted point for
		// the next ring. Refit against the whole region so far; if any seed anchor has drifted
		// too far from the result, roll the refit back (keep the previous stable plane) and
		// stop growth here instead of letting the plane wander away from the seed.
		if (params.adaptiveRefit && ringRemaining == 0 && !areaLimitReached && !frontier.empty())
		{
			const FittedPlane ringRefit = m_planeFitter.fitPlane(seedId, result.points);
			if (ringRefit.valid)
			{
				bool seedOffsetExceeded = false;
				if (params.maxSeedOffset > 0.0)
				{
					for (const CCVector3& anchor : seedAnchorPoints)
					{
						double anchorDistance = 0.0;
						if (pointToPlaneDistance(ringRefit, anchor, anchorDistance) && anchorDistance > params.maxSeedOffset)
						{
							seedOffsetExceeded = true;
							break;
						}
					}
				}

				if (seedOffsetExceeded)
				{
					// Rollback: currentPlane (the last stable plane) is left untouched; the
					// points already accepted into this ring stay (they were accepted against
					// that stable plane, before this rejected refit), but no further rings run.
					stopGrowth = true;
					// B34: the rollback confirms/re-affirms currentPlane's RMS as the region's
					// current state (the caller-visible plane didn't change, but this ring's
					// growth did) -- still worth a color refresh, spec point "Adaptive-Refit-
					// Rollback".
					if (onRefit)
					{
						onRefit(currentPlane);
					}
				}
				else
				{
					currentPlane = ringRefit;
					bbox.rebuild(currentPlane, result.points);
					if (params.maxArea > 0.0 && bbox.area() > params.maxArea)
					{
						areaLimitReached = true;
					}
					if (onRefit)
					{
						onRefit(currentPlane);
					}
				}
			}

			ringRemaining = frontier.size();
		}
	}

	// Final fit reflects the complete grown point set, regardless of the periodic refit cadence.
	result.finalFit = m_planeFitter.fitPlane(seedId, result.points);
	if (!result.finalFit.valid)
	{
		result.finalFit = currentPlane;
	}

	return result;
}
