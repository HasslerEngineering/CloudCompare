#include "SyntheticClouds.h"
#include "TestRunner.h"

#include "../include/PlaneFitter.h"

#include <PointCloud.h>

#include <cmath>

using namespace test_clouds;

namespace
{
	std::vector<CCVector3> pointsOf(const CCCoreLib::PointCloud& cloud)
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

// Test 1: a perfectly flat grid must yield the exact normal and (near) zero RMS.
TEST_CASE(PlaneFitter_PerfectPlane_ExactNormalZeroRms)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(1);
	appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0, 0.05, 0.0, rng);

	PlaneFitter fitter;
	FittedPlane plane = fitter.fitPlane(1, pointsOf(cloud));

	CHECK(plane.valid, "expected a valid fit for a perfect planar grid");
	CHECK(std::abs(std::abs(plane.normal.z) - 1.0) < 1.0e-4, "normal should be (0,0,+-1) for an XY-plane grid");
	CHECK(plane.rmsError < 1.0e-5, "RMS should be ~0 for a perfectly flat grid");
}

// Test 2: uniform noise along the normal should show up in the RMS (same order of magnitude as
// the noise amplitude) while the eigenvalue ratio stays small (still overwhelmingly a single
// plane, not a genuinely 3D point spread).
TEST_CASE(PlaneFitter_NoisyPlane_RmsTracksNoiseSmallEigenRatio)
{
	CCCoreLib::PointCloud cloud;
	std::mt19937 rng(42);
	const double noiseAmplitude = 0.01;
	appendPlaneGrid(cloud, CCVector3(0, 0, 0), CCVector3(1, 0, 0), CCVector3(0, 1, 0), CCVector3(0, 0, 1),
		1.0, 1.0, 0.02, noiseAmplitude, rng);

	PlaneFitter fitter;
	FittedPlane plane = fitter.fitPlane(2, pointsOf(cloud));

	CHECK(plane.valid, "expected a valid fit for a noisy planar grid");
	CHECK(std::abs(std::abs(plane.normal.z) - 1.0) < 0.05, "normal should still be close to (0,0,+-1)");
	CHECK(plane.rmsError > 0.3 * noiseAmplitude && plane.rmsError < 3.0 * noiseAmplitude,
		"RMS should track the injected noise amplitude");
	CHECK(plane.eigenValueRatio < 0.05, "eigenvalue ratio should stay small for a single noisy plane");
}
