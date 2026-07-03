#include "../include/SeedManager.h"

SeedRegion& SeedManager::addSeed(const CCVector3& anchorPoint, std::vector<CCVector3> points, std::vector<unsigned> pointIndices, const QString& label)
{
	SeedRegion seed;
	seed.id = m_nextId++;
	seed.label = label.isEmpty() ? QString("Seed %1").arg(seed.id) : label;
	seed.anchorPoint = anchorPoint;
	seed.originalPoints = points;
	seed.originalPointIndices = pointIndices;
	seed.points = std::move(points);
	seed.pointIndices = std::move(pointIndices);
	seed.fitted = false;

	m_seeds.push_back(std::move(seed));
	return m_seeds.back();
}

void SeedManager::clear()
{
	m_seeds.clear();
}

bool SeedManager::removeSeedById(int seedId)
{
	for (auto it = m_seeds.begin(); it != m_seeds.end(); ++it)
	{
		if (it->id == seedId)
		{
			m_seeds.erase(it);
			return true;
		}
	}

	return false;
}

const std::vector<SeedRegion>& SeedManager::seeds() const
{
	return m_seeds;
}

std::vector<SeedRegion>& SeedManager::seeds()
{
	return m_seeds;
}

SeedRegion* SeedManager::findSeedById(int seedId)
{
	for (SeedRegion& seed : m_seeds)
	{
		if (seed.id == seedId)
		{
			return &seed;
		}
	}

	return nullptr;
}

const SeedRegion* SeedManager::findSeedById(int seedId) const
{
	for (const SeedRegion& seed : m_seeds)
	{
		if (seed.id == seedId)
		{
			return &seed;
		}
	}

	return nullptr;
}
