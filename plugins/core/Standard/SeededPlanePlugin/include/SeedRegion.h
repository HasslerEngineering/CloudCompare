#pragma once

#include <CCGeom.h>

#include <QString>

#include <vector>

struct SeedRegion
{
	int id = -1;
	QString label;
	CCVector3 anchorPoint = CCVector3(0, 0, 0);
	std::vector<CCVector3> points;
	std::vector<unsigned> pointIndices;
	bool fitted = false;
};
