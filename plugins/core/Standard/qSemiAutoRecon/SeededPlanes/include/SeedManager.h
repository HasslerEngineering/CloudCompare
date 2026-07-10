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

	//! Removes the seed with the given ID. Returns false if no such seed exists.
	/** IDs are never reused/renumbered after a removal. **/
	bool removeSeedById(int seedId);

	const std::vector<SeedRegion>& seeds() const;
	std::vector<SeedRegion>& seeds();

	SeedRegion* findSeedById(int seedId);
	const SeedRegion* findSeedById(int seedId) const;

private:
	std::vector<SeedRegion> m_seeds;
	int m_nextId = 1;
};
