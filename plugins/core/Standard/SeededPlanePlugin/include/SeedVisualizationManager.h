#pragma once

#include <CCGeom.h>

class ccHObject;
class ccMainAppInterface;
class ccPointCloud;

class SeedVisualizationManager
{
public:
	explicit SeedVisualizationManager(ccMainAppInterface* app = nullptr);

	void setApp(ccMainAppInterface* app);
	void clear();
	bool addSeedMarker(ccPointCloud* cloud, int seedId, unsigned pointIndex, const CCVector3& anchorPoint, float markerRadius);

private:
	bool ensureRoot();

private:
	ccMainAppInterface* m_app;
	ccHObject* m_root;
};
