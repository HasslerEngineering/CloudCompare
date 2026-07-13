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
	Uniform,
	//! T28: spheres take their seed's GROUP color (SeedGroupPalette, D12) instead of the RMS
	//! feedback color -- a live re-fit in this mode does NOT recolor the sphere (the group color
	//! is stable regardless of fit quality); only setSeedGroupColor() (below) changes it. The
	//! RMS color is still cached via setSeedColorMarker() while this mode is active (spec: "Cache
	//! update darf trotzdem laufen"), so switching back to RmsQuality shows the current value.
	Group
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

	//! T28: sets/updates the GROUP color cached for 'seedId' (looked up from SeedGroupPalette by
	//! the caller) and, if the Group color mode is currently active AND this seed already has a
	//! color marker sphere, re-colors that sphere immediately -- same "no geometry rebuild"
	//! contract as setColorMode(). No-op on the sphere if no marker exists yet for this seed (the
	//! cached color is still stored, so the marker picks it up as soon as it's created).
	void setSeedGroupColor(int seedId, const ccColor::Rgb& color);

	//! T28: sets the Selected-State (D13 Stufe 1: native CC bounding-box highlight) of the color
	//! marker sphere for 'seedId'. No-op if no marker exists yet for this seed.
	void setSeedMarkerSelected(int seedId, bool selected);

	//! Toggles visibility of all seed markers (current and future) without removing them.
	void setMarkersVisible(bool visible);
	bool markersVisible() const;

	//! T27/T28: switches how ALL sphere markers (current and future) are colored. Takes effect
	//! immediately on every existing sphere via setTempColor() -- no geometry rebuild, no re-fit
	//! needed (spec point 4). The RMS color passed into setSeedColorMarker() by the caller is
	//! cached per seed so switching back to RmsQuality restores the correct color even for seeds
	//! that were (re-)fitted while Uniform (or, T28, Group) was active.
	void setColorMode(SeedSphereColorMode mode);
	SeedSphereColorMode colorMode() const;

private:
	bool ensureRoot();
	//! Applies the color appropriate for the current mode (cached RMS color, cached group color,
	//! or the uniform color) to a single sphere, keyed by 'seedId' for the group-color lookup.
	void applyColorModeToSphere(int seedId, ccSphere* sphere, const ccColor::Rgb& rmsColor) const;

private:
	ccMainAppInterface* m_app;
	ccHObject* m_root;
	std::map<int, cc2DLabel*> m_markersBySeed;
	//! T26: parallel to m_markersBySeed, keyed the same way -- see setSeedColorMarker().
	std::map<int, ccSphere*> m_colorMarkersBySeed;
	//! T27: last RMS-quality color computed by the caller for each seed, kept even while
	//! Uniform/Group is active so RmsQuality can be restored exactly (see setColorMode()).
	std::map<int, ccColor::Rgb> m_lastRmsColorBySeed;
	//! T28: last GROUP color assigned to each seed (via setSeedGroupColor()), kept even while a
	//! different mode is active so switching to Group shows the correct color immediately.
	std::map<int, ccColor::Rgb> m_lastGroupColorBySeed;
	bool m_markersVisible;
	SeedSphereColorMode m_colorMode;
};
