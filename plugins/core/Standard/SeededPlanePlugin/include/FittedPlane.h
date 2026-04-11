#pragma once

#include <CCGeom.h>

struct FittedPlane
{
	int seedId = -1;
	CCVector3 centroid = CCVector3(0, 0, 0);
	CCVector3 normal = CCVector3(0, 0, 1);
	float rmsError = 0.0f;
	bool valid = false;
};
