#pragma once

#include <CCGeom.h>

struct FittedPlane
{
	int seedId = -1;
	//! T24: -1 for a single-seed fit; for a seed-group fit, the shared group id (see
	//! SeedRegion::groupId). One FittedPlane entry represents the whole group's shared result.
	int groupId = -1;
	CCVector3 centroid = CCVector3(0, 0, 0);
	CCVector3 normal = CCVector3(0, 0, 1);
	float rmsError = 0.0f;
	//! Smallest / largest covariance eigenvalue. Near 0 for a well-defined single plane;
	//! rises when the point set spans more than one surface (e.g. two close parallel walls).
	float eigenValueRatio = 0.0f;
	bool valid = false;
};
