#include "SyntheticClouds.h"
#include "TestRunner.h"

#include "../include/DwellWarning.h"
#include "../include/PlaneFitter.h"

#include <PointCloud.h>

using namespace test_clouds;

namespace
{
	std::vector<CCVector3> dwellPoints(const CCCoreLib::PointCloud& cloud)
	{
		std::vector<CCVector3> points;
		points.reserve(cloud.size());
		for (unsigned i = 0; i < cloud.size(); ++i)
		{
			points.push_back(*cloud.getPoint(i));
		}
		return points;
	}
}

TEST_CASE(DwellWarning_SinglePlane_DoesNotWarn)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(10);
	appendPlaneGrid(cloud, CCVector3(-0.2f, -0.2f, 0), CCVector3(1, 0, 0),
		CCVector3(0, 1, 0), CCVector3(0, 0, 1), 0.4, 0.4, 0.02, 0.001, rng);

	const FittedPlane plane = PlaneFitter().fitPlane(10, dwellPoints(cloud));
	CHECK(plane.valid, "single-plane dwell patch must fit");
	CHECK(!DwellWarning::shouldWarn(plane, 0.5), "a single planar dwell neighborhood must not warn");
}

TEST_CASE(DwellWarning_TwoParallelPlanes_Warns)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(11);
	appendPlaneGrid(cloud, CCVector3(-0.2f, -0.2f, -0.05f), CCVector3(1, 0, 0),
		CCVector3(0, 1, 0), CCVector3(0, 0, 1), 0.4, 0.4, 0.02, 0.001, rng);
	appendPlaneGrid(cloud, CCVector3(-0.2f, -0.2f, 0.05f), CCVector3(1, 0, 0),
		CCVector3(0, 1, 0), CCVector3(0, 0, 1), 0.4, 0.4, 0.02, 0.001, rng);

	const FittedPlane plane = PlaneFitter().fitPlane(11, dwellPoints(cloud));
	CHECK(plane.valid, "two-plane dwell neighborhood must produce a fit");
	CHECK(DwellWarning::shouldWarn(plane, 0.5), "two planes inside one dwell neighborhood must trigger the warning");
}
