#pragma once

#include <CCGeom.h>

#include <QString>

#include <vector>

struct SeedFitParameters
{
	bool valid = false;
	bool regionGrowingEnabled = false;
	bool normalDistanceAuto = false;
	double effectiveNormalDistance = 0.0;
	double growthRadius = 0.0;
	double maxArea = 0.0;
	double maxNormalAngleDeg = 0.0;
	//! T25: false (default) = original refitEveryNPoints cadence, bit-identical to pre-T25.
	bool adaptiveRefit = false;
	//! T25: 0 = disabled (no seed-offset rollback check performed during growth).
	double maxSeedOffset = 0.0;
};

struct SeedRegion
{
	int id = -1;
	QString label;
	CCVector3 anchorPoint = CCVector3(0, 0, 0);
	std::vector<CCVector3> points;
	std::vector<unsigned> pointIndices;
	//! Points/indices as captured, never mutated by region growing. Region growing always
	//! restarts from these so repeated "Run Fit" calls are idempotent (T9).
	std::vector<CCVector3> originalPoints;
	std::vector<unsigned> originalPointIndices;
	bool fitted = false;
	SeedFitParameters fitParameters;
	//! T24: -1 = ungrouped (single-seed fit, unchanged behavior). Seeds sharing the same
	//! positive groupId are fitted as one unit (union of their regions, one plane, one
	//! result object) -- see SeededPlanePlugin::runFitForAllSeedsImpl.
	int groupId = -1;
};
