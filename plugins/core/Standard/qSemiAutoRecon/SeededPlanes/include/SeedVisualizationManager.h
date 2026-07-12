#pragma once

#include <ccColorTypes.h>
#include <CCGeom.h>

#include <map>

class cc2DLabel;
class ccHObject;
class ccMainAppInterface;
class ccPointCloud;
class ccSphere;

//! T27: sphere color mode for the T26 live-RMS-feedback markers. Kept as its own enum (rather
//! than a bool) so T28 (Roadmap: group / RMS / uniform / off selector) can ADD values here
//! without any caller needing to change its switch/if-chain shape -- T27 itself only wires up
//! the first two.
enum class SeedSphereColorMode
{
	//! Default, T26 behavior: green/yellow/red from RMS relative to the effective Max. Normal
	//! Distance (SeededPlanePlugin::rmsFeedbackColor()).
	RmsQuality,
	//! T27: single neutral color for all spheres, ignoring RMS. Same white as every
	//! ccDrawableObject's own temp-color default before T26 introduced this sphere
	//! (ccDrawableObject::ccDrawableObject() -> setTempColor(ccColor::white, false),
	//! ccDrawableObject.cpp:33) -- i.e. "as if T26 had never colored it".
	Uniform
};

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

	//! T26: creates (first call for this seedId) or repositions/recolors (subsequent calls) a
	//! small sphere marker for live RMS color feedback, at 'worldPosition' tinted 'color'. Kept
	//! as a SEPARATE object from the cc2DLabel marker above -- cc2DLabel has no per-marker color
	//! (it always follows the single, global context.labelDefaultMarkerCol, see AGENTS.md T3
	//! fact / cc2DLabel.cpp), so per-seed/group color feedback needs a colorable primitive
	//! (ccSphere::setTempColor()) instead. 'radius' is only applied on first creation -- the
	//! sphere is never resized afterward, only repositioned/recolored, since the seed's anchor
	//! point doesn't move between refits. Returns false if 'cloud' has no display (nothing to
	//! redraw against) or the sphere couldn't be created.
	bool setSeedColorMarker(ccPointCloud* cloud, int seedId, const CCVector3& worldPosition, double radius, const ccColor::Rgb& color);

	//! Toggles visibility of all seed markers (current and future) without removing them.
	void setMarkersVisible(bool visible);
	bool markersVisible() const;

	//! T27: switches how ALL sphere markers (current and future) are colored. Takes effect
	//! immediately on every existing sphere via setTempColor() -- no geometry rebuild, no re-fit
	//! needed (spec point 4). The RMS color passed into setSeedColorMarker() by the caller is
	//! cached per seed so switching back to RmsQuality restores the correct color even for seeds
	//! that were (re-)fitted while Uniform was active.
	void setColorMode(SeedSphereColorMode mode);
	SeedSphereColorMode colorMode() const;

private:
	bool ensureRoot();
	//! Applies the color appropriate for the current mode (cached RMS color, or the uniform
	//! color) to a single sphere.
	void applyColorModeToSphere(ccSphere* sphere, const ccColor::Rgb& rmsColor) const;

private:
	ccMainAppInterface* m_app;
	ccHObject* m_root;
	std::map<int, cc2DLabel*> m_markersBySeed;
	//! T26: parallel to m_markersBySeed, keyed the same way -- see setSeedColorMarker().
	std::map<int, ccSphere*> m_colorMarkersBySeed;
	//! T27: last RMS-quality color computed by the caller for each seed, kept even while
	//! Uniform is active so RmsQuality can be restored exactly (see setColorMode()).
	std::map<int, ccColor::Rgb> m_lastRmsColorBySeed;
	bool m_markersVisible;
	SeedSphereColorMode m_colorMode;
};
