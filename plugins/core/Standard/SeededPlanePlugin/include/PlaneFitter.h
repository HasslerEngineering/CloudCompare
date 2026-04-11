#pragma once

#include "FittedPlane.h"

#include <CCGeom.h>

#include <vector>

class PlaneFitter
{
public:
	FittedPlane fitPlane(int seedId, const std::vector<CCVector3>& points) const;
};
