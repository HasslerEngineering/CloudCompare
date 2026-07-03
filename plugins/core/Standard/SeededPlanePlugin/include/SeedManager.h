#pragma once

#include "SeedRegion.h"

#include <QString>

#include <vector>

class SeedManager
{
public:
	SeedManager() = default;

	SeedRegion& addSeed(const CCVector3& anchorPoint, std::vector<CCVector3> points, std::vector<unsigned> pointIndices, const QString& label = QString());
	void clear();

	const std::vector<SeedRegion>& seeds() const;
	std::vector<SeedRegion>& seeds();

	SeedRegion* findSeedById(int seedId);
	const SeedRegion* findSeedById(int seedId) const;

private:
	std::vector<SeedRegion> m_seeds;
	int m_nextId = 1;
};
