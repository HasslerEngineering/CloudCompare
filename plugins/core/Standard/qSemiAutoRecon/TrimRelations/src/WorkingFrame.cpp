#include "../include/WorkingFrame.h"

namespace
{
	// Same style/magnitude as RelationEngine.cpp's own degeneracy gates (a fixed, small absolute
	// threshold on a normalized cross product's length) -- see WorkingFrame.h's doc comment.
	constexpr double kParallelEpsilon = 1e-9;
}

namespace WorkingFrame
{
	WorkingFrameBuildResult build(const CCVector3d& floorNormal, const CCVector3d& floorCentroid,
	                               const CCVector3d& wallNormal, const CCVector3d* customOrigin)
	{
		WorkingFrameBuildResult result;

		CCVector3d z = floorNormal;
		if (z.norm() < kParallelEpsilon)
		{
			// Degenerate floor normal -- nothing sensible to build. Treated the same as a parallel
			// wall (no valid frame), since the caller-facing contract only distinguishes
			// Success/WallParallelToFloor.
			result.status = WorkingFrameBuildStatus::WallParallelToFloor;
			return result;
		}
		z.normalize();
		// "Upward" orientation: flip if the floor normal currently points more toward global -Z
		// than +Z (see WorkingFrame.h's doc comment for why this simple rule was chosen).
		if (z.dot(CCVector3d(0, 0, 1)) < 0.0)
		{
			z = -z;
		}

		CCVector3d x = z.cross(wallNormal);
		const double xLength = x.norm();
		if (xLength < kParallelEpsilon)
		{
			result.status = WorkingFrameBuildStatus::WallParallelToFloor;
			return result;
		}
		x = x * (1.0 / xLength);

		// Right-handed by construction: Y = Z x X.
		CCVector3d y = z.cross(x);
		y.normalize();

		WorkingFrameBasis basis;
		basis.xAxis = x;
		basis.yAxis = y;
		basis.zAxis = z;

		if (customOrigin)
		{
			// Project the caller-supplied point onto the floor plane (through floorCentroid,
			// normal z) along z -- defensive against small off-plane noise (see doc comment).
			const CCVector3d toPoint = *customOrigin - floorCentroid;
			const double offPlaneDistance = toPoint.dot(z);
			basis.origin = *customOrigin - z * offPlaneDistance;
		}
		else
		{
			basis.origin = floorCentroid;
		}

		result.status = WorkingFrameBuildStatus::Success;
		result.basis = basis;
		return result;
	}

	CCVector3d transformPoint(const WorkingFrameBasis& basis, const CCVector3d& p)
	{
		const CCVector3d d = p - basis.origin;
		return CCVector3d(d.dot(basis.xAxis), d.dot(basis.yAxis), d.dot(basis.zAxis));
	}

	CCVector3d inverseTransformPoint(const WorkingFrameBasis& basis, const CCVector3d& pLocal)
	{
		return basis.origin + basis.xAxis * pLocal.x + basis.yAxis * pLocal.y + basis.zAxis * pLocal.z;
	}

	CCVector3d transformVector(const WorkingFrameBasis& basis, const CCVector3d& v)
	{
		return CCVector3d(v.dot(basis.xAxis), v.dot(basis.yAxis), v.dot(basis.zAxis));
	}

	CCVector3d inverseTransformVector(const WorkingFrameBasis& basis, const CCVector3d& vLocal)
	{
		return basis.xAxis * vLocal.x + basis.yAxis * vLocal.y + basis.zAxis * vLocal.z;
	}
}
