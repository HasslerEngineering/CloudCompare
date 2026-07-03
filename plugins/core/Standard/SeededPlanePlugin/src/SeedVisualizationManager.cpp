#include "../include/SeedVisualizationManager.h"

#include <cc2DLabel.h>
#include <ccHObject.h>
#include <ccMainAppInterface.h>
#include <ccPointCloud.h>

namespace
{
	// cc2DLabel's own point marker already renders at a screen-constant size;
	// this only enlarges it so the seed anchor stays clearly visible.
	constexpr float kSeedMarkerRelativeScale = 2.0f;
}

SeedVisualizationManager::SeedVisualizationManager(ccMainAppInterface* app)
	: m_app(app)
	, m_root(nullptr)
	, m_markersVisible(true)
{
}

void SeedVisualizationManager::setApp(ccMainAppInterface* app)
{
	m_app = app;
}

void SeedVisualizationManager::clear()
{
	if (m_root && m_app)
	{
		m_app->removeFromDB(m_root, true);
	}

	m_root = nullptr;
	m_markersBySeed.clear();
}

bool SeedVisualizationManager::addSeedMarker(ccPointCloud* cloud, int seedId, unsigned pointIndex)
{
	if (!cloud || !ensureRoot())
	{
		return false;
	}

	cc2DLabel* label = new cc2DLabel(QString("%1").arg(seedId));
	if (!label->addPickedPoint(cloud, pointIndex))
	{
		delete label;
		return false;
	}

	label->setDisplayedIn2D(false);
	label->displayPointLegend(false);
	label->setRelativeMarkerScale(kSeedMarkerRelativeScale);
	label->setVisible(true);
	label->setDisplay(cloud->getDisplay());
	m_root->addChild(label);
	m_markersBySeed[seedId] = label;

	if (cloud->getDisplay())
	{
		cloud->getDisplay()->redraw(false);
	}

	return true;
}

void SeedVisualizationManager::removeSeedMarker(int seedId)
{
	auto it = m_markersBySeed.find(seedId);
	if (it == m_markersBySeed.end())
	{
		return;
	}

	cc2DLabel* label = it->second;
	m_markersBySeed.erase(it);

	if (m_app)
	{
		m_app->removeFromDB(label, true);
	}
}

void SeedVisualizationManager::setMarkersVisible(bool visible)
{
	m_markersVisible = visible;

	if (m_root)
	{
		m_root->setEnabled(visible);
	}
}

bool SeedVisualizationManager::markersVisible() const
{
	return m_markersVisible;
}

bool SeedVisualizationManager::ensureRoot()
{
	if (m_root)
	{
		return true;
	}

	if (!m_app)
	{
		return false;
	}

	m_root = new ccHObject("SeededPlane Seed Markers");
	m_root->setVisible(true);
	m_root->setEnabled(m_markersVisible);
	m_app->addToDB(m_root, false, false, false, false);
	return true;
}
