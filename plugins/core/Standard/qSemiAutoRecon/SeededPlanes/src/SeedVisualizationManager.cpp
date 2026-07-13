#include "../include/SeedVisualizationManager.h"

#include <cc2DLabel.h>
#include <ccGLMatrix.h>
#include <ccHObject.h>
#include <ccMainAppInterface.h>
#include <ccPointCloud.h>
#include <ccSphere.h>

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
	, m_colorMode(SeedSphereColorMode::RmsQuality)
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
	m_colorMarkersBySeed.clear();
	m_lastRmsColorBySeed.clear();
	m_lastGroupColorBySeed.clear();
}

namespace
{
	QString seedMarkerName(int seedId, int groupId)
	{
		return groupId > 0 ? QString("Seed %1 (Group %2)").arg(seedId).arg(groupId) : QString("Seed %1").arg(seedId);
	}
}

bool SeedVisualizationManager::addSeedMarker(ccPointCloud* cloud, int seedId, unsigned pointIndex, int groupId)
{
	if (!cloud || !ensureRoot())
	{
		return false;
	}

	cc2DLabel* label = new cc2DLabel(seedMarkerName(seedId, groupId));
	if (!label->addPickedPoint(cloud, pointIndex))
	{
		delete label;
		return false;
	}

	// cc2DLabel::addPickedPoint() calls updateName() internally, which overwrites the
	// constructor-provided name with its own picked-point-based scheme -- re-apply our name
	// afterwards so the seed/group identity stays visible on the marker (T24).
	label->setName(seedMarkerName(seedId, groupId));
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

bool SeedVisualizationManager::setSeedColorMarker(ccPointCloud* cloud, int seedId, const CCVector3& worldPosition, double radius, const ccColor::Rgb& color)
{
	if (!cloud || !ensureRoot())
	{
		return false;
	}

	// T27: cache the caller-computed RMS color regardless of the active mode, so a later
	// switch back to RmsQuality restores it exactly -- including for seeds (re-)fitted while
	// Uniform was active (spec point 3).
	m_lastRmsColorBySeed[seedId] = color;

	auto it = m_colorMarkersBySeed.find(seedId);
	ccSphere* sphere = (it != m_colorMarkersBySeed.end()) ? it->second : nullptr;

	if (!sphere)
	{
		sphere = new ccSphere(static_cast<PointCoordinateType>(radius), nullptr, "Seed RMS Color", 12);
		sphere->setVisible(true);
		sphere->setDisplay(cloud->getDisplay());
		m_root->addChild(sphere);
		m_colorMarkersBySeed[seedId] = sphere;
	}

	ccGLMatrix transform;
	transform.setTranslation(worldPosition);
	sphere->setGLTransformation(transform);
	applyColorModeToSphere(seedId, sphere, color);

	if (cloud->getDisplay())
	{
		cloud->getDisplay()->redraw(false);
	}

	return true;
}

void SeedVisualizationManager::setSeedGroupColor(int seedId, const ccColor::Rgb& color)
{
	m_lastGroupColorBySeed[seedId] = color;

	auto it = m_colorMarkersBySeed.find(seedId);
	if (it == m_colorMarkersBySeed.end() || !it->second)
	{
		return;
	}

	if (m_colorMode != SeedSphereColorMode::Group)
	{
		// T28 spec point 3: "RMS-/Uniform-Modi unveraendert" -- a group color change while a
		// different mode is active must not repaint the sphere; it only updates the cache above,
		// picked up the next time Group mode is (re-)selected.
		return;
	}

	ccSphere* sphere = it->second;
	const auto rmsIt = m_lastRmsColorBySeed.find(seedId);
	const ccColor::Rgb rmsColor = (rmsIt != m_lastRmsColorBySeed.end()) ? rmsIt->second : ccColor::whiteRGB;
	applyColorModeToSphere(seedId, sphere, rmsColor);

	if (sphere->getDisplay())
	{
		sphere->getDisplay()->redraw(false);
	}
}

void SeedVisualizationManager::setSeedMarkerSelected(int seedId, bool selected)
{
	auto it = m_colorMarkersBySeed.find(seedId);
	if (it == m_colorMarkersBySeed.end() || !it->second)
	{
		return;
	}

	ccSphere* sphere = it->second;
	if (sphere->isSelected() == selected)
	{
		return;
	}

	sphere->setSelected(selected);
	if (sphere->getDisplay())
	{
		sphere->getDisplay()->redraw(false);
	}
}

void SeedVisualizationManager::setSeedMarkerGroup(int seedId, int groupId)
{
	auto it = m_markersBySeed.find(seedId);
	if (it == m_markersBySeed.end())
	{
		return;
	}

	it->second->setName(seedMarkerName(seedId, groupId));
}

void SeedVisualizationManager::removeSeedMarker(int seedId)
{
	auto it = m_markersBySeed.find(seedId);
	if (it != m_markersBySeed.end())
	{
		cc2DLabel* label = it->second;
		m_markersBySeed.erase(it);

		if (m_app)
		{
			m_app->removeFromDB(label, true);
		}
	}

	// T26: same seedId keying as the label above -- remove the color marker too, if any.
	auto colorIt = m_colorMarkersBySeed.find(seedId);
	if (colorIt != m_colorMarkersBySeed.end())
	{
		ccSphere* sphere = colorIt->second;
		m_colorMarkersBySeed.erase(colorIt);

		if (m_app)
		{
			m_app->removeFromDB(sphere, true);
		}
	}

	// T27: drop the cached RMS color too, otherwise a future seed re-using this id (SeedManager
	// never re-numbers, so this is only a defensive cleanup) could briefly restore a stale color.
	m_lastRmsColorBySeed.erase(seedId);
	// T28: same defensive cleanup for the cached group color.
	m_lastGroupColorBySeed.erase(seedId);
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

void SeedVisualizationManager::setColorMode(SeedSphereColorMode mode)
{
	if (m_colorMode == mode)
	{
		return;
	}

	m_colorMode = mode;

	// T27 spec point 4: takes effect immediately on every EXISTING sphere, no geometry rebuild --
	// each cached RMS color is looked up again so RmsQuality mode restores the exact color, not
	// just "some" color.
	bool anyDisplay = false;
	for (auto& entry : m_colorMarkersBySeed)
	{
		ccSphere* sphere = entry.second;
		if (!sphere)
		{
			continue;
		}

		auto rmsIt = m_lastRmsColorBySeed.find(entry.first);
		const ccColor::Rgb rmsColor = (rmsIt != m_lastRmsColorBySeed.end()) ? rmsIt->second : ccColor::whiteRGB;
		applyColorModeToSphere(entry.first, sphere, rmsColor);

		if (sphere->getDisplay())
		{
			anyDisplay = true;
		}
	}

	if (anyDisplay && m_root)
	{
		m_root->redrawDisplay();
	}
}

SeedSphereColorMode SeedVisualizationManager::colorMode() const
{
	return m_colorMode;
}

void SeedVisualizationManager::applyColorModeToSphere(int seedId, ccSphere* sphere, const ccColor::Rgb& rmsColor) const
{
	if (!sphere)
	{
		return;
	}

	switch (m_colorMode)
	{
	case SeedSphereColorMode::Uniform:
		// T27: neutral pre-T26 sphere color -- see the SeedSphereColorMode::Uniform doc comment
		// in the header for the ccDrawableObject default-temp-color evidence.
		sphere->setTempColor(ccColor::white, true);
		break;
	case SeedSphereColorMode::Group:
	{
		// T28: group color if one was ever assigned for this seed, else fall back to white (same
		// "neutral, as if nothing colored it yet" fallback as Uniform) -- can only happen for a
		// seed that was never part of any Ctrl+Click chain and never had setSeedGroupColor()
		// called on it (ungrouped seeds still get a default group-of-one color from the caller,
		// see SeededPlanePlugin, so this fallback is a defensive belt-and-braces case, not the
		// expected path).
		auto groupIt = m_lastGroupColorBySeed.find(seedId);
		sphere->setTempColor(groupIt != m_lastGroupColorBySeed.end() ? groupIt->second : ccColor::white, true);
		break;
	}
	case SeedSphereColorMode::RmsQuality:
	default:
		sphere->setTempColor(rmsColor, true);
		break;
	}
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
