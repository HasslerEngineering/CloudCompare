#pragma once

#include "PlaneFitter.h"
#include "RegionGrower.h"
#include "SeedColorFeedbackManager.h"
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

class SeededPlanePlugin : public QObject, public ccStdPluginInterface
{
	Q_OBJECT
	Q_INTERFACES( ccPluginInterface ccStdPluginInterface )
	Q_PLUGIN_METADATA( IID "cccorp.cloudcompare.plugin.SeededPlanePlugin" FILE "../info.json" )

public:
	explicit SeededPlanePlugin(QObject* parent = nullptr);
	~SeededPlanePlugin() override;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	void doAction();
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
	void restartDwellTimer(const CCVector3& hoverPoint);
	void stopDwellTimer();
	void performDwellAnalysis();
	bool ensureCloudOctree(ccPointCloud* cloud) const;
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
	void clearPlaneResults();
	void removePlaneResult(int seedId);
	//! T24: removes the shared result entity for a seed group (all group members reference
	//! the same tracked ccPlane*, so this must be a single, group-keyed removal rather than
	//! per-seed removePlaneResult() calls that would double-free/erase the same pointer).
	void removeGroupPlaneResult(int groupId);
	void applyResultsRootMetadata(ccHObject* root, bool kept = false, int keptIndex = 0) const;
	void applyPlaneMetadata(ccPlane* planeEntity, const SeedRegion& seed, const FittedPlane& plane) const;
	ccPlane* createPlaneEntity(const SeedRegion& seed, const FittedPlane& plane) const;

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
