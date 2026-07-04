#pragma once

// Synthetic point cloud generators for PlaneFitter/RegionGrower unit tests (T10). Kept minimal
// and CC-/Qt-free, same as the code under test.

#include <CCGeom.h>
#include <PointCloud.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace test_clouds
{
	//! Describes a regular grid of points appended to a cloud, so callers can address individual
	//! grid points by (i, j) without recomputing the row-major layout themselves.
	struct PlaneGrid
	{
		unsigned baseIndex = 0;
		int stepsU = 0;
		int stepsV = 0;

		unsigned indexAt(int i, int j) const
		{
			return baseIndex + static_cast<unsigned>(i * stepsV + j);
		}

		unsigned pointCount() const
		{
			return static_cast<unsigned>(stepsU * stepsV);
		}
	};

	//! Appends a regular grid of points spanning [0, width] x [0, height] in the plane through
	//! `origin` spanned by `uAxis`/`vAxis`, optionally displaced along `normal` by uniform noise
	//! in [-noiseAmplitude, +noiseAmplitude].
	inline PlaneGrid appendPlaneGrid(CCCoreLib::PointCloud& cloud,
	                                  const CCVector3&       origin,
	                                  const CCVector3&       uAxis,
	                                  const CCVector3&       vAxis,
	                                  const CCVector3&       normal,
	                                  double                 width,
	                                  double                 height,
	                                  double                 spacing,
	                                  double                 noiseAmplitude,
	                                  std::mt19937&          rng)
	{
		PlaneGrid grid;
		grid.baseIndex = cloud.size();
		grid.stepsU    = static_cast<int>(width / spacing) + 1;
		grid.stepsV    = static_cast<int>(height / spacing) + 1;

		std::uniform_real_distribution<double> noiseDist(-noiseAmplitude, noiseAmplitude);

		cloud.reserve(cloud.size() + grid.pointCount());

		for (int i = 0; i < grid.stepsU; ++i)
		{
			for (int j = 0; j < grid.stepsV; ++j)
			{
				const double u = i * spacing;
				const double v = j * spacing;

				CCVector3 point = origin
					+ uAxis * static_cast<PointCoordinateType>(u)
					+ vAxis * static_cast<PointCoordinateType>(v);

				if (noiseAmplitude > 0.0)
				{
					point += normal * static_cast<PointCoordinateType>(noiseDist(rng));
				}

				cloud.addPoint(point);
			}
		}

		return grid;
	}

	//! Returns the indices of a small (2*halfSize+1)^2 block of grid points centered on
	//! (centerI, centerJ), clipped to the grid bounds. Used to build a plausible multi-point
	//! seed patch (PlaneFitter/RegionGrower both require >= 3 points) instead of a single pixel.
	inline std::vector<unsigned> seedPatch(const PlaneGrid& grid, int centerI, int centerJ, int halfSize = 1)
	{
		std::vector<unsigned> indices;
		for (int i = std::max(0, centerI - halfSize); i <= std::min(grid.stepsU - 1, centerI + halfSize); ++i)
		{
			for (int j = std::max(0, centerJ - halfSize); j <= std::min(grid.stepsV - 1, centerJ + halfSize); ++j)
			{
				indices.push_back(grid.indexAt(i, j));
			}
		}
		return indices;
	}

	//! Returns the indices of every point in `grid` as a std::vector<unsigned>.
	inline std::vector<unsigned> allIndices(const PlaneGrid& grid)
	{
		std::vector<unsigned> indices;
		indices.reserve(grid.pointCount());
		for (unsigned i = 0; i < grid.pointCount(); ++i)
		{
			indices.push_back(grid.baseIndex + i);
		}
		return indices;
	}

	//! Appends a chain of flat segments approximating a section of a cylinder mantle (T25): each
	//! segment is a flat PlaneGrid of the same width/height, tangent to the previous one but
	//! rotated by 'dihedralDeg' more around the world Y axis, so consecutive segments join edge to
	//! edge like the facets of a low-poly cylinder. segments[0] starts at the origin, spanning
	//! +X/+Y; the sweep bends the strip towards +Z. Useful for exercising T25's adaptive-refit /
	//! seed-offset rollback: a plane that keeps refitting against the accumulated region can
	//! "follow" a few segments of the bend, unlike a single seed-local PCA normal.
	inline std::vector<PlaneGrid> appendBentStrip(CCCoreLib::PointCloud& cloud,
	                                               int                    segmentCount,
	                                               double                 segmentWidth,
	                                               double                 height,
	                                               double                 dihedralDeg,
	                                               double                 spacing,
	                                               std::mt19937&          rng)
	{
		std::vector<PlaneGrid> segments;
		segments.reserve(static_cast<size_t>(segmentCount));

		const double dihedralRad = dihedralDeg * 3.14159265358979323846 / 180.0;
		CCVector3 origin(0, 0, 0);

		for (int k = 0; k < segmentCount; ++k)
		{
			const double theta = k * dihedralRad;
			const CCVector3 uAxis(static_cast<PointCoordinateType>(std::cos(theta)), 0, static_cast<PointCoordinateType>(std::sin(theta)));
			const CCVector3 vAxis(0, 1, 0);
			const CCVector3 normal(static_cast<PointCoordinateType>(-std::sin(theta)), 0, static_cast<PointCoordinateType>(std::cos(theta)));

			segments.push_back(appendPlaneGrid(cloud, origin, uAxis, vAxis, normal, segmentWidth, height, spacing, 0.0, rng));

			origin = origin + uAxis * static_cast<PointCoordinateType>(segmentWidth);
		}

		return segments;
	}
}
