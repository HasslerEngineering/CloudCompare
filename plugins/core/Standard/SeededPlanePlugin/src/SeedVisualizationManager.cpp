#include "../include/SeedVisualizationManager.h"

#include <cc2DLabel.h>
#include <ccColorTypes.h>
#include <ccGLMatrix.h>
#include <ccHObject.h>
#include <ccMainAppInterface.h>
#include <ccPointCloud.h>
#include <ccSphere.h>

SeedVisualizationManager::SeedVisualizationManager(ccMainAppInterface* app)
	: m_app(app)
	, m_root(nullptr)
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
}

bool SeedVisualizationManager::addSeedMarker(ccPointCloud* cloud, int seedId, unsigned pointIndex, const CCVector3& anchorPoint, float markerRadius)
{
	if (!cloud || !ensureRoot())
	{
		return false;
	}

	ccGLMatrix markerTransform;
	markerTransform.setTranslation(anchorPoint);

	ccSphere* marker = new ccSphere(markerRadius, &markerTransform, QString("Seed %1").arg(seedId), 24);
	marker->showNameIn3D(true);
	marker->setTempColor(ccColor::magenta, true);
	marker->setVisible(true);
	marker->setDisplay(cloud->getDisplay());
	m_root->addChild(marker);

	cc2DLabel* label = new cc2DLabel(QString("%1").arg(seedId));
	if (!label->addPickedPoint(cloud, pointIndex))
	{
		delete label;
		return false;
	}

	label->setDisplayedIn2D(false);
	label->displayPointLegend(false);
	label->setVisible(true);
	label->setDisplay(cloud->getDisplay());
	m_root->addChild(label);

	if (cloud->getDisplay())
	{
		cloud->getDisplay()->redraw(false);
	}

	return true;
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
	m_app->addToDB(m_root, false, false, false, false);
	return true;
}
