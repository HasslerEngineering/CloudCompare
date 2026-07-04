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
	//! groupId <= 0 means ungrouped (T24); the marker is labeled "Seed <id>" in that case,
	//! "Seed <id> (Group <groupId>)" otherwise.
	bool addSeedMarker(ccPointCloud* cloud, int seedId, unsigned pointIndex, int groupId = -1);
	//! Removes and deletes the marker for 'seedId', if any. No-op if not found.
	void removeSeedMarker(int seedId);
	//! T24: relabels an existing marker's name when its group membership changes (e.g. the
	//! first seed of a Ctrl+Click chain retroactively becomes grouped). No-op if not found.
	void setSeedMarkerGroup(int seedId, int groupId);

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
