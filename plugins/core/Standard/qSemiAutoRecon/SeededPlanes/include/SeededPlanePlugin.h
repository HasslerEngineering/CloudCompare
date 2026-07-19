#pragma once

#include "PlaneFitter.h"
#include "RegionGrower.h"
#include "SeedColorFeedbackManager.h"
#include "SeedGroupPalette.h"
#include "SeedManager.h"
#include "SeedVisualizationManager.h"

#include <ccStdPluginInterface.h>
#include <ccGLWindowInterface.h>

#include <QAction>
#include <QElapsedTimer>
#include <QPoint>
#include <QPointer>
#include <QTimer>

#include <map>
#include <deque>
#include <vector>

class ccHObject;
class ccPlane;
class ccPointCloud;
class ccSphere;
class SeededPlaneDialog;
class QWidget;

//! M1: no longer independently plugin-registered (Q_INTERFACES/Q_PLUGIN_METADATA removed) --
//! qSemiAutoReconPlugin is now the one registered ccStdPluginInterface for this DLL (a Qt plugin
//! DLL can only have ONE Q_PLUGIN_METADATA entry point). This class still derives from
//! ccStdPluginInterface purely for its convenience members (m_app via setMainAppInterface(),
//! getIcon()/getDescription()) and is instantiated/driven directly by qSemiAutoReconPlugin as an
//! internal "Seeded Planes" tab controller. Class name deliberately unchanged (Batch 3 territory,
//! see docs/projectPlan.md).
class SeededPlanePlugin : public QObject, public ccStdPluginInterface
{
	Q_OBJECT

public:
	explicit SeededPlanePlugin(QObject* parent = nullptr);
	~SeededPlanePlugin() override;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;
	bool eventFilter(QObject* watched, QEvent* event) override;

	//! M1: lazily creates (if needed) and wires up the seed-capture dialog widget, exactly like
	//! the pre-merge doAction() did, but returns the widget instead of show()/raise()/
	//! activateWindow()-ing it as a top-level window -- the qSemiAutoRecon wrapper embeds it into
	//! its "Seeded Planes" tab instead (embedded once; later calls just refresh and return the
	//! same widget, mirroring the pre-merge "already open -> just refocus" shortcut). Returns
	//! nullptr (nothing to embed, error already logged) if the selection guard fails (not exactly
	//! one point cloud selected) on first activation.
	SeededPlaneDialog* activateForEmbedding();

	//! M1/P4: called by the outer qSemiAutoRecon tab container when the user switches away from
	//! the "Seeded Planes" tab while a seed-capture gesture is active -- aborts the gesture
	//! cleanly (same effect as ESC's "stage 1"), but WITHOUT ESC's "stage 2" fallback of closing
	//! the dialog when no gesture is in progress (switching tabs must never close the embedded
	//! dialog). No-op if no capture is in progress.
	void abortActiveGestureForTabSwitch();

signals:
	//! B31: emitted immediately BEFORE this controller removes `entity` from the DB
	//! (clearPlaneResults()/removePlaneResult()/removeGroupPlaneResult() -- i.e. every
	//! plugin-initiated `removeFromDB()` on a fit-result entity, reached via undo(),
	//! clearSeeds(), removeSeed() and re-fit replacement). For a subtree removal
	//! (m_planeResultsRoot) only the ROOT node is emitted -- recursing over descendants is
	//! deliberately the RECEIVER's job (qSemiAutoReconPlugin), so the three emit sites here
	//! stay one-liners and this class stays ignorant of what the receiver tracks per node.
	//! Seed MARKER removals (ccSphere/cc2DLabel via SeedVisualizationManager) are deliberately
	//! NOT routed through this signal: markers are never planar-pickable, so no cross-tab
	//! consumer can hold state on them (B31 analysis, docs/session-handoff.md).
	void entityAboutToBeRemovedFromDB(ccHObject* entity);

private:
	void ensureDialog();
	void setActiveCloud(ccPointCloud* cloud);
	void refreshDialog();
	void toggleSeedCapture();
	void startSeedCapture();
	void stopSeedCapture();
	void handleEscape();
	void finalizeAndClose();
	void beginViewportClick(int x, int y);
	void finishViewportClick();
	void captureSeedAt(int x, int y);
	void updateSeedPreview(int x, int y, Qt::MouseButtons buttons);
	void updateSeedPreviewRadius(double radius);
	void ensureSeedPreview();
	void hideSeedPreview();
	//! B34c: resets the hover-preview sphere to neutral yellow (and repaints) whenever the dwell
	//! RMS-color feedback becomes stale -- movement invalidating the last dwell analysis, the
	//! dwell timer stopping, an in-progress dwell analysis turning out too-few-points/invalid, or
	//! the preview hiding outright. No-op if m_seedRadiusPreview is null (not yet created / no
	//! active capture).
	void resetSeedPreviewColor();
	void restartDwellTimer(const CCVector3& hoverPoint);
	void stopDwellTimer();
	void performDwellAnalysis();
	bool ensureCloudOctree(ccPointCloud* cloud) const;
	//! B34a (H-A fix): throttled immediate flush of any pending GL repaint, called from the
	//! RegionGrower::RefitObserver callbacks right after a color-marker update so the recolored
	//! sphere is actually visible DURING synchronous growth, not only once grow() returns (see the
	//! m_refitRepaintThrottle/m_inRefitRepaint doc comments in the header). No-op while a flush is
	//! already in progress further up the call stack (re-entrancy guard) or while the throttle
	//! window hasn't elapsed yet.
	void flushRefitRepaint();
	bool pickAnchorPoint(int x, int y, unsigned& pickedPointIndex, CCVector3& pickedPoint) const;
	std::vector<CCVector3> captureSeedFromAnchorPoint(ccPointCloud* cloud, const CCVector3& pickedPoint, double seedRadius, std::vector<unsigned>& pointIndices) const;
	void runFitForAllSeeds();
	void refitAllSeeds();
	//! T20: onlyResultlessSeeds restricts the skip condition to seed.fitted alone (no
	//! paramsMatch/tracked-entity check) -- used by the T17 close path so it never refits
	//! a kept-and-untracked or merely parameter-stale seed. forceRefit and
	//! onlyResultlessSeeds are mutually exclusive modes; the "Update Fits"/"Refit All"
	//! buttons never pass onlyResultlessSeeds=true.
	void runFitForAllSeedsImpl(bool forceRefit, bool onlyResultlessSeeds = false);
	//! T24: fits one seed (groupId <= 0) or one seed-group (groupId > 0, 'members' holds all
	//! its seeds) as a single unit -- union of regions, one plane, one result entity. Called
	//! once per unit from runFitForAllSeedsImpl(); accumulates into updatedCount/keptCount
	//! (counted per member seed, so totals still add up to the seed count) and
	//! appliedNormalDistance (first auto-computed threshold in this run, unchanged T9(e)
	//! display semantics).
	void fitSeedUnit(const std::vector<SeedRegion*>& members,
	                  int groupId,
	                  const std::vector<FittedPlane>& previousPlanes,
	                  bool regionGrowing,
	                  bool forceRefit,
	                  bool onlyResultlessSeeds,
	                  double& appliedNormalDistance,
	                  int& updatedCount,
	                  int& keptCount);
	void clearSeeds();
	void removeSeed(int seedId);
	void keepResults();
	void undo();
	void pushUndoSnapshot();
	void restoreVisualsFromSeedState();
	void rebuildSeedColorFeedback();
	void setMarkersVisible(bool visible);
	//! T27: single Dialog -> Plugin -> SeedVisualizationManager setter path for the sphere color
	//! mode combo box. Applies immediately to all existing spheres (see
	//! SeedVisualizationManager::setColorMode()).
	void setSphereColorMode(SeedSphereColorMode mode);
	//! T28: reassigns 'seedIds' to 'targetGroupId' (existing or brand-new), then triggers a refit
	//! of every AFFECTED group/seed (the seeds' old group(s), if any, plus the target group) via
	//! the existing runFitForAllSeedsImpl() multi-seed machinery -- undo-able via the existing
	//! pushUndoSnapshot()/m_undoStack (SeedManager snapshot, same mechanism as every other
	//! seed-mutating action).
	void assignSeedsToGroup(const std::vector<int>& seedIds, int targetGroupId);
	//! T28 (D12): assigns 'groupId' a fixed palette entry, updates every member seed's color
	//! marker (if the Group color mode is active) and refreshes the dialog table's swatch/dropdown.
	void setGroupPaletteIndex(int groupId, int paletteIndex);
	//! T28 (D12): assigns 'groupId' a custom (picker) color, same follow-up as above.
	void setGroupCustomColor(int groupId, const RgbColor& color);
	//! T28 (D13 Stufe 1): applies the table's current multi-selection as the Selected-State
	//! (bounding-box highlight) of the corresponding color-marker spheres; every OTHER seed's
	//! marker has its Selected-State cleared.
	void setSelectedSeedIds(const std::vector<int>& seedIds);
	//! T28: pushes the current effective color (palette or custom) for every member of 'groupId'
	//! into SeedVisualizationManager (cache + immediate recolor if Group mode is active).
	void applyGroupColorToMembers(int groupId);
	void clearPlaneResults();
	void removePlaneResult(int seedId);
	//! T24: removes the shared result entity for a seed group (all group members reference
	//! the same tracked ccPlane*, so this must be a single, group-keyed removal rather than
	//! per-seed removePlaneResult() calls that would double-free/erase the same pointer).
	void removeGroupPlaneResult(int groupId);
	void applyResultsRootMetadata(ccHObject* root, bool kept = false, int keptIndex = 0) const;
	void applyPlaneMetadata(ccPlane* planeEntity, const SeedRegion& seed, const FittedPlane& plane) const;
	ccPlane* createPlaneEntity(const SeedRegion& seed, const FittedPlane& plane) const;
	//! B28: after a .bin load, ccObject::fromFile() assigns brand-new runtime UniqueIDs (the
	//! saved UID only survives in an internal old->new remap table, see AGENTS.md V82) -- any
	//! previously kept "SeededPlane Results" root reachable as a direct child of `cloud` can
	//! therefore NOT be re-found by pointer or UID. Recognition instead uses the persistent
	//! kMetaCollectionType=="SeededPlaneResults" metadata marker (survives the roundtrip via
	//! QVariantMap serialization, already written by applyResultsRootMetadata()). Scoped to
	//! DIRECT children of `cloud` only (mirrors the sole attachment point used when a root is
	//! first created, SeededPlanePlugin.cpp ~:1139/1533) -- deliberately narrower than
	//! qPlaneRelations::collectObstructingClouds()'s whole-DB scan, so this can never adopt an
	//! unrelated scene's results root. Returns the FIRST match (see session-handoff.md B28 for
	//! the multi-root edge case), or nullptr if none exists (caller falls back to creating a
	//! new root, unchanged behavior).
	ccHObject* findExistingResultsRoot(ccPointCloud* cloud) const;

private:
	QAction* m_action;
	SeededPlaneDialog* m_dialog;
	ccPointCloud* m_selectedCloud;
	ccGLWindowInterface* m_captureWindow;
	ccGLWindowInterface::INTERACTION_FLAGS m_previousInteractionMode;
	SeedManager m_seedManager;
	PlaneFitter m_planeFitter;
	RegionGrower m_regionGrower;
	SeedVisualizationManager m_seedVisualizationManager;
	SeedColorFeedbackManager m_seedColorFeedback;
	//! T28: transient (session-only, like SeedManager itself -- see the P12 persistence
	//! V-Schritt) group -> color assignment (palette index or custom color). Result-side
	//! persistence is a SEPARATE, derived write into kMetaGroupColor* metadata at fit time
	//! (applyPlaneMetadata()), not this map itself.
	SeedGroupPalette m_seedGroupPalette;
	std::vector<FittedPlane> m_fittedPlanes;
	ccHObject* m_planeResultsRoot;
	std::map<int, ccPlane*> m_planeEntitiesBySeed;
	//! T24: one shared result entity per seed group (key = SeedRegion::groupId), tracked
	//! separately from m_planeEntitiesBySeed which only ever holds ungrouped seeds.
	std::map<int, ccPlane*> m_planeEntitiesByGroup;
	std::deque<SeedManager> m_undoStack;
	int m_keptResultsCount;
	ccSphere* m_seedRadiusPreview;
	QElapsedTimer m_seedPreviewThrottle;
	//! B34a (H-A fix): grow() runs fully synchronously on the GUI thread (AGENTS.md Regel 3 --
	//! no threading), so setSeedColorMarker()'s own redraw(false) only ever POSTS a queued
	//! QEvent::UpdateRequest; nothing paints it until the event loop regains control, i.e. not
	//! until grow()/fitSeedUnit()/restoreVisualsFromSeedState() has already returned. The
	//! RefitObserver callbacks (fitSeedUnit(), restoreVisualsFromSeedState()) therefore follow
	//! each color-marker update with a throttled immediate
	//! QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents) so the queued repaint
	//! is actually flushed while growth is still in progress. m_refitRepaintThrottle gates this
	//! the same way m_seedPreviewThrottle gates hover picks (same kSeedPreviewMinIntervalMs
	//! constant is reused: this is not a hot per-mouse-move path, but there is no reason for a
	//! second magic number either).
	QElapsedTimer m_refitRepaintThrottle;
	//! B34a: re-entrancy guard for the processEvents() call above. processEvents() can pump ANY
	//! pending event, including e.g. a re-triggered dialog signal that would call back into
	//! runFitForAllSeedsImpl()/fitSeedUnit() (which itself calls grow() with a NEW RefitObserver)
	//! while the outer grow() call is still on the stack. Guarding with a simple bool (checked
	//! and set immediately around the processEvents() call, not around the whole fit) keeps a
	//! nested refit repaint from recursing into ANOTHER processEvents() call -- the nested call
	//! simply skips its own immediate repaint, its color update is still applied via
	//! setSeedColorMarker() and gets painted whenever the OUTERMOST processEvents()/next real
	//! event-loop turn runs.
	bool m_inRefitRepaint;
	QTimer* m_dwellTimer;
	QPointer<QWidget> m_escapeFilterWidget;
	CCVector3 m_lastHoverPoint;
	QPoint m_pendingClickPosition;
	bool m_pendingClick;
	//! T24: Ctrl state sampled at press time (beginViewportClick), applied when the seed is
	//! actually captured at release (captureSeedAt) -- chains the new seed onto the group of
	//! the most-recently-captured seed.
	bool m_pendingClickCtrl;
	bool m_isCapturingSeed;
};
