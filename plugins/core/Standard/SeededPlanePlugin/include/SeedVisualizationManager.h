#pragma once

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

	//! Toggles visibility of all seed markers (current and future) without removing them.
	void setMarkersVisible(bool visible);
	bool markersVisible() const;

private:
	bool ensureRoot();

private:
	ccMainAppInterface* m_app;
	ccHObject* m_root;
	bool m_markersVisible;
};
