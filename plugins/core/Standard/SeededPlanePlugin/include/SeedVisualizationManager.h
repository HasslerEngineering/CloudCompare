#pragma once

#include <map>

class cc2DLabel;
class ccHObject;
class ccMainAppInterface;
class ccPointCloud;

class SeedVisualizationManager
{
public:
	explicit SeedVisualizationManager(ccMainAppInterface* app = nullptr);

	void setApp(ccMainAppInterface* app);
	void clear();
	bool addSeedMarker(ccPointCloud* cloud, int seedId, unsigned pointIndex);
	//! Removes and deletes the marker for 'seedId', if any. No-op if not found.
	void removeSeedMarker(int seedId);

	//! Toggles visibility of all seed markers (current and future) without removing them.
	void setMarkersVisible(bool visible);
	bool markersVisible() const;

private:
	bool ensureRoot();

private:
	ccMainAppInterface* m_app;
	ccHObject* m_root;
	std::map<int, cc2DLabel*> m_markersBySeed;
	bool m_markersVisible;
};
