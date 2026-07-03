#include "../include/RegionGrower.h"

#include <DgmOctree.h>
#include <GenericIndexedCloudPersist.h>

#include <cmath>
#include <deque>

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
}

RegionGrowingResult RegionGrower::grow(CCCoreLib::DgmOctree*         octree,
                                        int                           seedId,
                                        const std::vector<unsigned>& seedPointIndices,
                                        const RegionGrowingParams&    params) const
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

	unsigned pointsSinceRefit = 0;
	unsigned iterations = 0;

	while (!frontier.empty()
		&& (params.maxPoints == 0 || result.points.size() < params.maxPoints)
		&& iterations < params.maxIterations)
	{
		++iterations;

		const unsigned frontPointIndex = frontier.front();
		frontier.pop_front();

		CCCoreLib::DgmOctree::NeighboursSet neighbours;
		octree->getPointsInSphericalNeighbourhood(
			*cloud->getPoint(frontPointIndex),
			static_cast<PointCoordinateType>(params.growthRadius),
			neighbours,
			level);

		for (const CCCoreLib::DgmOctree::PointDescriptor& neighbour : neighbours)
		{
			if (!neighbour.point || neighbour.pointIndex >= included.size() || included[neighbour.pointIndex])
			{
				continue;
			}

			double distance = 0.0;
			if (!pointToPlaneDistance(currentPlane, *neighbour.point, distance) || distance >= params.distanceThreshold)
			{
				continue;
			}

			included[neighbour.pointIndex] = true;
			result.points.push_back(*neighbour.point);
			result.pointIndices.push_back(neighbour.pointIndex);
			frontier.push_back(neighbour.pointIndex);

			if (++pointsSinceRefit >= params.refitEveryNPoints)
			{
				FittedPlane refit = m_planeFitter.fitPlane(seedId, result.points);
				if (refit.valid)
				{
					currentPlane = refit;
				}
				pointsSinceRefit = 0;
			}

			if (params.maxPoints != 0 && result.points.size() >= params.maxPoints)
			{
				break;
			}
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
