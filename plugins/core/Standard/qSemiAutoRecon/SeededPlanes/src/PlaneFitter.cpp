#include "../include/PlaneFitter.h"

#include <Jacobi.h>
#include <SquareMatrix.h>

#include <algorithm>
#include <cmath>

FittedPlane PlaneFitter::fitPlane(int seedId, const std::vector<CCVector3>& points) const
{
	FittedPlane plane;
	plane.seedId = seedId;

	const size_t pointCount = points.size();
	if (pointCount < 3)
	{
		return plane;
	}

	CCVector3d centroid(0.0, 0.0, 0.0);
	for (const CCVector3& point : points)
	{
		centroid.x += point.x;
		centroid.y += point.y;
		centroid.z += point.z;
	}

	const double invCount = 1.0 / static_cast<double>(pointCount);
	centroid.x *= invCount;
	centroid.y *= invCount;
	centroid.z *= invCount;

	CCCoreLib::SquareMatrixd covariance(3);
	covariance.clear();

	for (const CCVector3& point : points)
	{
		const double dx = static_cast<double>(point.x) - centroid.x;
		const double dy = static_cast<double>(point.y) - centroid.y;
		const double dz = static_cast<double>(point.z) - centroid.z;

		covariance.m_values[0][0] += dx * dx;
		covariance.m_values[0][1] += dx * dy;
		covariance.m_values[0][2] += dx * dz;
		covariance.m_values[1][1] += dy * dy;
		covariance.m_values[1][2] += dy * dz;
		covariance.m_values[2][2] += dz * dz;
	}

	covariance.m_values[0][0] *= invCount;
	covariance.m_values[0][1] *= invCount;
	covariance.m_values[0][2] *= invCount;
	covariance.m_values[1][1] *= invCount;
	covariance.m_values[1][2] *= invCount;
	covariance.m_values[2][2] *= invCount;
	covariance.m_values[1][0] = covariance.m_values[0][1];
	covariance.m_values[2][0] = covariance.m_values[0][2];
	covariance.m_values[2][1] = covariance.m_values[1][2];

	CCCoreLib::SquareMatrixd eigenVectors;
	std::vector<double> eigenValues;
	if (!CCCoreLib::Jacobi<double>::ComputeEigenValuesAndVectors(covariance, eigenVectors, eigenValues, false))
	{
		return plane;
	}

	CCVector3d normal(0.0, 0.0, 1.0);
	double minEigenValue = 0.0;
	if (!CCCoreLib::Jacobi<double>::GetMinEigenValueAndVector(eigenVectors, eigenValues, minEigenValue, normal.u))
	{
		return plane;
	}

	if (normal.norm2() == 0.0)
	{
		return plane;
	}

	normal.normalize();

	const double maxEigenValue = *std::max_element(eigenValues.begin(), eigenValues.end());
	plane.eigenValueRatio = static_cast<float>(maxEigenValue > 0.0 ? minEigenValue / maxEigenValue : 0.0);

	double squaredErrorSum = 0.0;
	for (const CCVector3& point : points)
	{
		const CCVector3d diff(
			static_cast<double>(point.x) - centroid.x,
			static_cast<double>(point.y) - centroid.y,
			static_cast<double>(point.z) - centroid.z);
		const double distance = normal.dot(diff);
		squaredErrorSum += distance * distance;
	}

	plane.centroid = centroid.toPC();
	plane.normal = normal.toPC();
	plane.rmsError = static_cast<float>(std::sqrt(squaredErrorSum * invCount));
	plane.valid = true;

	return plane;
}
