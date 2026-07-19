#include "../include/SeededPlanePlugin.h"
#include "../include/SeededPlaneDialog.h"
#include "../include/DwellWarning.h"
#include "../include/SeedColorMapping.h"

// B34b: reuses the single isolated meters<->millimeters conversion factor (R19/B33) for the
// millimeter-formatted console diagnostic line below, same as SeededPlaneDialog.cpp.
#include "../../TrimRelations/include/DxfUnits.h"

#include <ccColorTypes.h>
#include <ccGenericGLDisplay.h>
#include <ccGLMatrix.h>
#include <ccGLWindowInterface.h>
#include <ccGLWindowSignalEmitter.h>
#include <ccHObject.h>
#include <ccLog.h>
#include <ccMainAppInterface.h>
#include <ccPlane.h>
#include <ccPointCloud.h>
#include <ccOctree.h>
#include <ccOctreeProxy.h>
#include <ccProgressDialog.h>
#include <ccSphere.h>

#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMessageBox>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace
{
	// Coalesces hover-preview picks: pointPicking() is octree-accelerated but not free on
	// large/dense clouds, and mouseMoved events can arrive faster than that (no OS-level
	// throttling); without a floor, events back up into a growing, visible lag. Tuned
	// empirically: 250 ms was clearly worse (visibly "catches up" through stale in-between
	// positions); 50 ms (T4b) still lagged once the T5 dwell timer added load; 30 ms felt
	// best in the combined T4b+T5 retest.
	constexpr qint64 kSeedPreviewMinIntervalMs = 30;

	// Dwell analysis (T5): runs only once the cursor rests, so it can afford the real
	// getPointsInSphericalNeighbourhood() + PCA that the hover path itself must avoid.
	constexpr int kDwellTimerIntervalMs = 200;

	// T26: seed color marker radius, expressed as a fraction of the seed capture radius so it
	// stays visually small/dot-like relative to the seed's own patch, no matter how the capture
	// radius is configured -- not pixel-constant (that would need a new screen-space-size
	// mechanism, see the T4b hover-preview throttle history for the cost of getting that wrong;
	// out of scope for this "erwarteter Kleinaufwand" task per its own spec).
	constexpr double kSeedColorMarkerRadiusFactor = 0.2;

	//! B34b: green/yellow/red from the ABSOLUTE fit RMS (project unit, meters) against the
	//! dialog's configurable absolute thresholds (also meters) -- no longer a ratio to the
	//! effective Max. Normal Distance (NDT), see SeedColorMapping.h's doc comment for why that
	//! ratio basis was itself the B34b root cause. The actual banding decision lives in the
	//! CC-/Qt-free SeedColorMapping::classify() (unit-tested in SeededPlanePluginTests) -- this
	//! wrapper only adds the ccColor::Rgb mapping, which needs Qt/CC types and therefore can't
	//! live in that header.
	ccColor::Rgb rmsFeedbackColor(double rms, double greenThresholdMeters, double redThresholdMeters)
	{
		switch (SeedColorMapping::classify(rms, greenThresholdMeters, redThresholdMeters))
		{
		case SeedColorMapping::Band::Green:
			return ccColor::Rgb(0, 200, 0);
		case SeedColorMapping::Band::Yellow:
			return ccColor::Rgb(220, 200, 0);
		case SeedColorMapping::Band::Red:
		default:
			return ccColor::Rgb(220, 0, 0);
		}
	}

	//! B34a (H-C diagnosis aid): human-readable band name for the console diagnostic line below.
	const char* bandName(SeedColorMapping::Band band)
	{
		switch (band)
		{
		case SeedColorMapping::Band::Green:
			return "green";
		case SeedColorMapping::Band::Yellow:
			return "yellow";
		case SeedColorMapping::Band::Red:
		default:
			return "red";
		}
	}

	//! T28: SeedGroupPalette is deliberately CC-/Qt-free (AGENTS.md) and therefore returns plain
	//! RgbColor triples -- convert at this Qt/CC-side boundary.
	ccColor::Rgb toRgb(const RgbColor& color)
	{
		return ccColor::Rgb(color.r, color.g, color.b);
	}

	constexpr int kSeededPlaneMetadataSchemaVersion = 1;
	const char* kMetaSchemaVersion = "SeededPlane.SchemaVersion";
	const char* kMetaEntityType = "SeededPlane.EntityType";
	const char* kMetaCollectionType = "SeededPlane.CollectionType";
	const char* kMetaSourcePlugin = "SeededPlane.SourcePlugin";
	const char* kMetaSourceKind = "SeededPlane.SourceKind";
	const char* kMetaSeedId = "SeededPlane.SeedId";
	//! T24: -1 for a single-seed plane; the shared group id for a seed-group plane.
	const char* kMetaGroupId = "SeededPlane.GroupId";
	//! T28 (P12 point 5 / V-Schritt): only written when seed.groupId > 0 (an ungrouped plane has
	//! no group color to persist -- see applyPlaneMetadata()). Three separate 0-255 int channels,
	//! same convention as the existing Normal/Centroid X/Y/Z triples above rather than a single
	//! packed value, so each channel stays individually visible/greppable in the qCC "Meta data"
	//! properties panel (AGENTS.md T15 fact) without decoding.
	const char* kMetaGroupColorR = "SeededPlane.GroupColorR";
	const char* kMetaGroupColorG = "SeededPlane.GroupColorG";
	const char* kMetaGroupColorB = "SeededPlane.GroupColorB";
	const char* kMetaPointCount = "SeededPlane.PointCount";
	const char* kMetaRmsError = "SeededPlane.RmsError";
	const char* kMetaNormalX = "SeededPlane.NormalX";
	const char* kMetaNormalY = "SeededPlane.NormalY";
	const char* kMetaNormalZ = "SeededPlane.NormalZ";
	const char* kMetaCentroidX = "SeededPlane.CentroidX";
	const char* kMetaCentroidY = "SeededPlane.CentroidY";
	const char* kMetaCentroidZ = "SeededPlane.CentroidZ";
	const char* kMetaGrowingEnabled = "SeededPlane.GrowingEnabled";
	const char* kMetaMaxNormalDistance = "SeededPlane.MaxNormalDistance";
	const char* kMetaMaxNormalDistanceAuto = "SeededPlane.MaxNormalDistanceAuto";
	const char* kMetaGrowthRadius = "SeededPlane.GrowthRadius";
	const char* kMetaMaxArea = "SeededPlane.MaxArea";
	const char* kMetaMaxNormalAngleDeg = "SeededPlane.MaxNormalAngleDeg";
	const char* kMetaAdaptiveRefit = "SeededPlane.AdaptiveRefit";
	const char* kMetaMaxSeedOffset = "SeededPlane.MaxSeedOffset";
	const char* kMetaSourceCloudName = "SeededPlane.SourceCloudName";
	const char* kMetaSourceCloudId = "SeededPlane.SourceCloudUniqueId";
	const char* kMetaKept = "SeededPlane.Kept";
	const char* kMetaKeptIndex = "SeededPlane.KeptIndex";
}

SeededPlanePlugin::SeededPlanePlugin(QObject* parent)
	: QObject(parent)
	// M1: the old SeededPlanePlugin.qrc/info.json resource no longer exists (moved into
	// qSemiAutoRecon.qrc/info.json) -- updated so this still-compiling base-class init doesn't
	// point at a deleted resource, even though getIcon()/getDescription() are effectively unused
	// now (see the now-vestigial getActions() above).
	, ccStdPluginInterface(":/CC/plugin/qSemiAutoRecon/info.json")
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_selectedCloud(nullptr)
	, m_captureWindow(nullptr)
	, m_previousInteractionMode(ccGLWindowInterface::MODE_TRANSFORM_CAMERA)
	, m_seedVisualizationManager(nullptr)
	, m_planeResultsRoot(nullptr)
	, m_keptResultsCount(0)
	, m_seedRadiusPreview(nullptr)
	, m_inRefitRepaint(false)
	, m_dwellTimer(new QTimer(this))
	, m_lastHoverPoint(0, 0, 0)
	, m_pendingClick(false)
	, m_pendingClickCtrl(false)
	, m_isCapturingSeed(false)
{
	m_dwellTimer->setSingleShot(true);
	connect(m_dwellTimer, &QTimer::timeout, this, &SeededPlanePlugin::performDwellAnalysis);
}

SeededPlanePlugin::~SeededPlanePlugin()
{
	delete m_seedRadiusPreview;
	m_seedRadiusPreview = nullptr;
}

void SeededPlanePlugin::onNewSelection(const ccHObject::Container& selectedEntities)
{
	if (!m_action)
	{
		return;
	}

	m_action->setEnabled(selectedEntities.size() == 1 && selectedEntities.front()->isA(CC_TYPES::POINT_CLOUD));
}

QList<QAction*> SeededPlanePlugin::getActions()
{
	// M1: vestigial -- qSemiAutoReconPlugin (the now-registered plugin) has its own QAction and
	// never calls this anymore (this class isn't independently plugin-registered any longer, see
	// this header's class doc comment). Kept as a harmless, still-compiling override rather than
	// ripped out wholesale (Batch 3 territory); connect target updated so it still builds.
	if (!m_action)
	{
		m_action = new QAction(tr("Seeded Plane Tool"), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &SeededPlanePlugin::activateForEmbedding);
	}

	return { m_action };
}

SeededPlaneDialog* SeededPlanePlugin::activateForEmbedding()
{
	if (!m_app)
	{
		return nullptr;
	}
	if (m_dialog)
	{
		// M1: mirrors the pre-merge "already open -> just refocus" shortcut, generalized to
		// "already embedded -> just refresh" (the wrapper owns show/raise/tab-activation now).
		refreshDialog();
		return m_dialog;
	}

	m_seedVisualizationManager.setApp(m_app);

	const ccHObject::Container& selectedEntities = m_app->getSelectedEntities();
	if (!m_app->haveOneSelection() || !selectedEntities.front()->isA(CC_TYPES::POINT_CLOUD))
	{
		ccLog::Error("[SeededPlanePlugin] Select exactly one point cloud.");
		return nullptr;
	}

	ccPointCloud* cloud = static_cast<ccPointCloud*>(selectedEntities.front());
	setActiveCloud(cloud);
	ensureDialog();
	refreshDialog();

	return m_dialog;
}

void SeededPlanePlugin::abortActiveGestureForTabSwitch()
{
	if (!m_isCapturingSeed)
	{
		return;
	}

	const QString message = tr("Seed capture stopped (switched tab).");
	if (m_dialog)
	{
		// Buffered via m_idleStatusMessage (startsWith-guard in setIdleStatusMessage());
		// stopSeedCapture()'s final refreshDialog() -> setCaptureMode(false) then writes it
		// into the status label, so it IS shown when the user returns to this tab.
		m_dialog->setIdleStatusMessage(message);
	}
	stopSeedCapture();

	// B30: the status label lives on the tab page the user just LEFT (hidden by the tab
	// switch), so the label alone is invisible at the moment it matters. Additionally log
	// to the CC console, mirroring qPlaneRelations::abortActiveGestureForTabSwitch() --
	// a forced mid-gesture abort is action-relevant enough for the console.
	ccLog::Print(QString("[SeededPlanePlugin] %1").arg(message));
}

void SeededPlanePlugin::ensureDialog()
{
	if (m_dialog)
	{
		return;
	}

	m_dialog = new SeededPlaneDialog(m_app->getMainWindow());

	connect(m_dialog, &SeededPlaneDialog::captureSeedRequested, this, &SeededPlanePlugin::toggleSeedCapture);
	connect(m_dialog, &SeededPlaneDialog::runFitForAllSeedsRequested, this, &SeededPlanePlugin::runFitForAllSeeds);
	connect(m_dialog, &SeededPlaneDialog::refitAllSeedsRequested, this, &SeededPlanePlugin::refitAllSeeds);
	connect(m_dialog, &SeededPlaneDialog::clearSeedsRequested, this, &SeededPlanePlugin::clearSeeds);
	connect(m_dialog, &SeededPlaneDialog::removeSeedRequested, this, &SeededPlanePlugin::removeSeed);
	connect(m_dialog, &SeededPlaneDialog::keepResultsRequested, this, &SeededPlanePlugin::keepResults);
	connect(m_dialog, &SeededPlaneDialog::undoRequested, this, &SeededPlanePlugin::undo);
	connect(m_dialog, &SeededPlaneDialog::showMarkersToggled, this, &SeededPlanePlugin::setMarkersVisible);
	connect(m_dialog, &SeededPlaneDialog::sphereColorModeChanged, this, &SeededPlanePlugin::setSphereColorMode);
	connect(m_dialog, &SeededPlaneDialog::seedRadiusChanged, this, &SeededPlanePlugin::updateSeedPreviewRadius);
	connect(m_dialog, &SeededPlaneDialog::escapePressed, this, &SeededPlanePlugin::handleEscape);
	connect(m_dialog, &SeededPlaneDialog::dialogClosed, this, &SeededPlanePlugin::finalizeAndClose);
	connect(m_dialog, &SeededPlaneDialog::assignGroupRequested, this, &SeededPlanePlugin::assignSeedsToGroup);
	connect(m_dialog, &SeededPlaneDialog::groupColorPaletteIndexChanged, this, &SeededPlanePlugin::setGroupPaletteIndex);
	connect(m_dialog, &SeededPlaneDialog::groupCustomColorChosen, this, &SeededPlanePlugin::setGroupCustomColor);
	connect(m_dialog, &SeededPlaneDialog::selectedSeedIdsChanged, this, &SeededPlanePlugin::setSelectedSeedIds);
}

void SeededPlanePlugin::setActiveCloud(ccPointCloud* cloud)
{
	if (m_selectedCloud == cloud)
	{
		return;
	}

	stopSeedCapture();

	if (m_selectedCloud)
	{
		m_seedColorFeedback.clear(m_selectedCloud);
	}

	m_selectedCloud = cloud;
	m_seedManager.clear();
	m_undoStack.clear();
	m_fittedPlanes.clear();
	m_seedVisualizationManager.clear();
	m_seedGroupPalette.clear();
	clearPlaneResults();

	if (m_selectedCloud)
	{
		// B28: after a project load, a previously kept results root can already be sitting as a
		// direct child of the newly selected cloud (re-attached under a fresh runtime UID -- see
		// AGENTS.md V82). Adopt it instead of silently letting the next fit create a duplicate.
		// m_planeEntitiesBySeed/ByGroup are intentionally left empty: the adopted root's existing
		// planes have no seed to associate with here (seeds are not persisted/reloaded), so they
		// stay untracked "kept" results exactly like a fresh keepResults() would leave them --
		// only NEW fits populate those maps, same as the fresh-project path below.
		m_planeResultsRoot = findExistingResultsRoot(m_selectedCloud);
		if (m_planeResultsRoot)
		{
			ccLog::Print(QString("[SeededPlanePlugin] Adopted existing results root '%1' under '%2'.")
				.arg(m_planeResultsRoot->getName())
				.arg(m_selectedCloud->getName()));
		}

		ccLog::Print(QString("[SeededPlanePlugin] Active cloud set to '%1'.").arg(m_selectedCloud->getName()));
	}

	if (m_dialog && m_selectedCloud)
	{
		const double diag = m_selectedCloud->getOwnBB().getDiagNormd();
		if (diag > 0.0)
		{
			m_dialog->setDefaultSeedRadius(diag * 0.01);
		}
	}
}

void SeededPlanePlugin::refreshDialog()
{
	if (!m_dialog)
	{
		return;
	}

	m_dialog->setActiveCloudName(m_selectedCloud ? m_selectedCloud->getName() : QString());
	m_dialog->setCaptureMode(m_isCapturingSeed);
	m_dialog->updateSeeds(m_seedManager.seeds(), m_fittedPlanes, m_seedGroupPalette);
	m_dialog->setShowMarkers(m_seedVisualizationManager.markersVisible());
	m_dialog->setKeepResultsEnabled(m_planeResultsRoot != nullptr);
	m_dialog->setUndoEnabled(!m_undoStack.empty());
}

void SeededPlanePlugin::toggleSeedCapture()
{
	if (m_isCapturingSeed)
	{
		stopSeedCapture();
	}
	else
	{
		startSeedCapture();
	}
}

void SeededPlanePlugin::startSeedCapture()
{
	if (!m_app || !m_selectedCloud)
	{
		ccLog::Error("[SeededPlanePlugin] No active cloud available for seed capture.");
		return;
	}

	if (m_isCapturingSeed)
	{
		ccLog::Warning("[SeededPlanePlugin] Seed capture is already active.");
		return;
	}

	m_captureWindow = m_app->getActiveGLWindow();
	if (!m_captureWindow)
	{
		ccLog::Error("[SeededPlanePlugin] No active 3D window available for seed capture.");
		return;
	}

	if (!ensureCloudOctree(m_selectedCloud))
	{
		ccLog::Error("[SeededPlanePlugin] Cannot start seed capture without an octree.");
		m_captureWindow = nullptr;
		return;
	}

	ensureSeedPreview();
	m_seedRadiusPreview->setRadius(static_cast<PointCoordinateType>(m_dialog->seedRadius()));
	m_seedRadiusPreview->setVisible(false);
	m_seedRadiusPreview->setDisplay(m_captureWindow);
	m_captureWindow->addToOwnDB(m_seedRadiusPreview);
	if (m_escapeFilterWidget)
	{
		m_escapeFilterWidget->removeEventFilter(this);
	}
	m_escapeFilterWidget = m_captureWindow->asWidget();
	m_escapeFilterWidget->installEventFilter(this);

	m_seedPreviewThrottle.invalidate();
	m_pendingClick = false;

	m_previousInteractionMode = m_captureWindow->getInteractionMode();
	connect(m_captureWindow->signalEmitter(), &ccGLWindowSignalEmitter::leftButtonClicked, this, &SeededPlanePlugin::beginViewportClick, Qt::UniqueConnection);
	connect(m_captureWindow->signalEmitter(), &ccGLWindowSignalEmitter::mouseMoved, this, &SeededPlanePlugin::updateSeedPreview, Qt::UniqueConnection);
	connect(m_captureWindow->signalEmitter(), &ccGLWindowSignalEmitter::buttonReleased, this, &SeededPlanePlugin::finishViewportClick, Qt::UniqueConnection);
	connect(m_captureWindow->signalEmitter(), &ccGLWindowSignalEmitter::aboutToClose, this, [this](ccGLWindowInterface*)
	{
		stopSeedCapture();
	}, Qt::UniqueConnection);
	m_captureWindow->setInteractionMode(m_previousInteractionMode | ccGLWindowInterface::INTERACT_SIG_LB_CLICKED | ccGLWindowInterface::INTERACT_SIG_MOUSE_MOVED | ccGLWindowInterface::INTERACT_SIG_BUTTON_RELEASED);
	m_captureWindow->redraw(false);

	m_isCapturingSeed = true;
	ccLog::Print("[SeededPlanePlugin] Seed capture active. Click near the target area to place a seed.");

	refreshDialog();
}

void SeededPlanePlugin::stopSeedCapture()
{
	if (!m_isCapturingSeed)
	{
		return;
	}

	if (m_captureWindow)
	{
		m_captureWindow->signalEmitter()->disconnect(this);
		m_captureWindow->setInteractionMode(m_previousInteractionMode);

		if (m_seedRadiusPreview)
		{
			m_seedRadiusPreview->setVisible(false);
			m_captureWindow->removeFromOwnDB(m_seedRadiusPreview);
		}

		m_captureWindow->redraw(false);
		m_captureWindow = nullptr;
	}

	stopDwellTimer();
	m_pendingClick = false;

	m_isCapturingSeed = false;
	refreshDialog();
}

bool SeededPlanePlugin::eventFilter(QObject* watched, QEvent* event)
{
	if (m_escapeFilterWidget && watched == m_escapeFilterWidget
		&& event->type() == QEvent::KeyPress
		&& static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
	{
		handleEscape();
		return true;
	}

	return QObject::eventFilter(watched, event);
}

void SeededPlanePlugin::handleEscape()
{
	if (m_isCapturingSeed)
	{
		stopSeedCapture();
		return;
	}

	if (m_dialog)
	{
		m_dialog->close();
	}
}

void SeededPlanePlugin::finalizeAndClose()
{
	stopSeedCapture();
	if (m_escapeFilterWidget)
	{
		m_escapeFilterWidget->removeEventFilter(this);
		m_escapeFilterWidget = nullptr;
	}

	if (!m_seedManager.seeds().empty())
	{
		// T20: only fit seeds without any result yet; kept or parameter-stale seeds keep
		// their last visible plane untouched (see projectPlan.md T20).
		runFitForAllSeedsImpl(false, /*onlyResultlessSeeds=*/true);
		if (m_planeResultsRoot)
		{
			keepResults();
		}
	}

	m_seedManager.clear();
	m_fittedPlanes.clear();
	m_seedVisualizationManager.clear();
	m_seedGroupPalette.clear();
	clearPlaneResults();
	if (m_selectedCloud)
	{
		m_seedColorFeedback.clear(m_selectedCloud);
	}
	m_undoStack.clear();
}

void SeededPlanePlugin::beginViewportClick(int x, int y)
{
	if (!m_isCapturingSeed)
	{
		return;
	}

	m_pendingClickPosition = QPoint(x, y);
	m_pendingClick = true;
	// T24: sampled at press time (mirrors the existing click-vs-drag position sampling, T16)
	// so it reflects the modifier held down for *this* click rather than whatever is held at
	// release, which could differ across a drag.
	m_pendingClickCtrl = QApplication::keyboardModifiers().testFlag(Qt::ControlModifier);
}

void SeededPlanePlugin::finishViewportClick()
{
	if (!m_pendingClick)
	{
		return;
	}

	const QPoint clickPosition = m_pendingClickPosition;
	m_pendingClick = false;
	captureSeedAt(clickPosition.x(), clickPosition.y());
}

void SeededPlanePlugin::captureSeedAt(int x, int y)
{
	if (!m_isCapturingSeed || !m_selectedCloud || !m_dialog)
	{
		return;
	}

	unsigned pickedPointIndex = 0;
	CCVector3 anchorPoint(0, 0, 0);
	if (!pickAnchorPoint(x, y, pickedPointIndex, anchorPoint))
	{
		ccLog::Warning("[SeededPlanePlugin] No point found within the current pick tolerance.");
		return;
	}

	const double radius = m_dialog->seedRadius();
	std::vector<unsigned> pointIndices;
	std::vector<CCVector3> points = captureSeedFromAnchorPoint(m_selectedCloud, anchorPoint, radius, pointIndices);
	if (points.size() < 3)
	{
		ccLog::Warning("[SeededPlanePlugin] Seed radius did not capture enough points. Increase the radius and try again.");
		return;
	}

	pushUndoSnapshot();
	const bool ctrlHeld = m_pendingClickCtrl;
	m_pendingClickCtrl = false;
	SeedRegion& seed = m_seedManager.addSeed(anchorPoint, std::move(points), pointIndices);

	// T24: Ctrl+Click chains the new seed onto the group of the most-recently-captured seed
	// (the element just before this one in capture order -- vector append order, so it stays
	// correct after undo/remove without needing a separate "last seed id" member to keep in
	// sync). A plain click always starts a new, ungrouped seed.
	std::vector<SeedRegion>& allSeeds = m_seedManager.seeds();
	if (ctrlHeld && allSeeds.size() >= 2)
	{
		SeedRegion& previousSeed = allSeeds[allSeeds.size() - 2];
		int groupId = previousSeed.groupId;
		if (groupId <= 0)
		{
			groupId = 0;
			for (const SeedRegion& s : allSeeds)
			{
				groupId = std::max(groupId, s.groupId);
			}
			++groupId;
			previousSeed.groupId = groupId;
			m_seedVisualizationManager.setSeedMarkerGroup(previousSeed.id, groupId);
		}
		seed.groupId = groupId;
		ccLog::Print(QString("[SeededPlanePlugin] Seed %1 joined group %2 (with seed %3).")
			.arg(seed.id).arg(groupId).arg(previousSeed.id));
	}
	else if (ctrlHeld)
	{
		ccLog::Print("[SeededPlanePlugin] Ctrl+Click had no previous seed to group with; started a new seed instead.");
		if (m_dialog)
		{
			m_dialog->setIdleStatusMessage(tr("Ctrl+Click had no previous seed to group with; started a new seed."));
		}
	}

	if (!m_seedVisualizationManager.addSeedMarker(m_selectedCloud, seed.id, pickedPointIndex, seed.groupId))
	{
		ccLog::Warning("[SeededPlanePlugin] Seed was captured, but marker creation failed.");
	}

	m_seedColorFeedback.applySeed(m_selectedCloud, seed.id, seed.pointIndices);

	// TODO: Replace radius-based seed capture with true painted brush selection
	// TODO: Add seed editing (move/delete individual seed)

	ccLog::Print(QString("[SeededPlanePlugin] Captured seed %1 at (%2, %3, %4) with %5 points.")
		.arg(seed.id)
		.arg(seed.anchorPoint.x, 0, 'f', 3)
		.arg(seed.anchorPoint.y, 0, 'f', 3)
		.arg(seed.anchorPoint.z, 0, 'f', 3)
		.arg(seed.points.size()));

	refreshDialog();
}

bool SeededPlanePlugin::ensureCloudOctree(ccPointCloud* cloud) const
{
	if (!cloud)
	{
		return false;
	}

	if (cloud->getOctree())
	{
		return true;
	}

	ccProgressDialog progressDialog(false, m_app ? m_app->getMainWindow() : nullptr);
	ccOctree::Shared octree = cloud->computeOctree(&progressDialog);
	if (!octree)
	{
		ccLog::Error("[SeededPlanePlugin] Failed to compute octree for seed capture.");
		return false;
	}

	if (cloud->getParent() && m_app)
	{
		m_app->addToDB(static_cast<ccHObject*>(cloud->getOctreeProxy()), false, false, false, false);
	}

	return true;
}

void SeededPlanePlugin::flushRefitRepaint()
{
	// Re-entrancy guard (B34a/H-A): processEvents() below can pump ANY pending event, including
	// one that calls back into runFitForAllSeedsImpl() (e.g. a queued dialog signal) while the
	// CURRENT grow() call is still on the stack. If that nested call is itself mid-growth and
	// hits this function again, skip straight through -- its color update already happened via
	// setSeedColorMarker() before this call, so nothing is lost, it just isn't force-painted
	// again until the outermost call (or the next real event-loop turn) does it.
	if (m_inRefitRepaint)
	{
		return;
	}

	// Same throttle window as the hover-preview pick gate (kSeedPreviewMinIntervalMs) -- this
	// isn't a per-mouse-move hot path, but there's no reason to invent a second magic number:
	// refits inside grow() can fire every refitEveryNPoints points / every BFS ring, potentially
	// many times per second on a fast growth pass, and forcing a full immediate repaint on every
	// single one would reintroduce the kind of lag T4b already had to fix once for hover picks.
	if (m_refitRepaintThrottle.isValid() && m_refitRepaintThrottle.elapsed() < kSeedPreviewMinIntervalMs)
	{
		return;
	}
	m_refitRepaintThrottle.start();

	m_inRefitRepaint = true;
	// ExcludeUserInputEvents: only pump the paint/update machinery, not mouse/keyboard input --
	// grow() runs synchronously in response to a single user action (Fit/Update Fits/Undo), and
	// must not start processing a NEW click/key press re-entrantly while it's still executing
	// (AGENTS.md Regel 3: no grow() architecture change, this stays a plain synchronous call with
	// a deliberately narrow event pump around it, not a step toward async/threaded growth).
	QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
	m_inRefitRepaint = false;
}

bool SeededPlanePlugin::pickAnchorPoint(int x, int y, unsigned& pickedPointIndex, CCVector3& pickedPoint) const
{
	if (!m_selectedCloud || !m_captureWindow || !m_dialog || !ensureCloudOctree(m_selectedCloud))
	{
		return false;
	}

	ccGLCameraParameters camera;
	m_captureWindow->getGLCameraParameters(camera);

	const CCVector2d clickedPos(x, m_captureWindow->glHeight() - 1 - y);
	int nearestPointIndex = -1;
	double nearestSquareDist = -1.0;
	const int tolerancePixels = m_dialog->pickTolerancePixels();

	if (!m_selectedCloud->pointPicking(clickedPos,
		camera,
		nearestPointIndex,
		nearestSquareDist,
		tolerancePixels,
		tolerancePixels,
		true))
	{
		return false;
	}

	if (nearestPointIndex < 0)
	{
		return false;
	}

	pickedPointIndex = static_cast<unsigned>(nearestPointIndex);
	pickedPoint = *m_selectedCloud->getPoint(pickedPointIndex);
	return true;
}

void SeededPlanePlugin::ensureSeedPreview()
{
	if (m_seedRadiusPreview)
	{
		return;
	}

	m_seedRadiusPreview = new ccSphere(1.0f, nullptr, "Seed Radius Preview", 24);
	m_seedRadiusPreview->enableStippling(true);
	m_seedRadiusPreview->setTempColor(ccColor::yellow, true);
	m_seedRadiusPreview->setVisible(false);
}

void SeededPlanePlugin::hideSeedPreview()
{
	if (!m_seedRadiusPreview || !m_seedRadiusPreview->isVisible())
	{
		return;
	}

	m_seedRadiusPreview->setVisible(false);

	// B34c: the preview is going away (capture end / drag / failed pick) -- any dwell-analysis
	// color it was showing is now meaningless, reset it so it doesn't reappear stale the next
	// time the preview is shown. resetSeedPreviewColor() covers the repaint that used to happen
	// here directly.
	resetSeedPreviewColor();
}

//! B34c: neutral state for the hover-preview sphere's RMS color feedback (see performDwellAnalysis()
//! below) -- yellow, matching ensureSeedPreview()'s original construction-time color, with an
//! immediate repaint using the same only2D redraw the rest of the preview path already uses
//! (updateSeedPreview()/hideSeedPreview()), since addToOwnDB() entities are redrawn every frame
//! independent of the 3D-layer cache (AGENTS.md Hover-Vorschau-Fakten).
void SeededPlanePlugin::resetSeedPreviewColor()
{
	if (!m_seedRadiusPreview)
	{
		return;
	}

	m_seedRadiusPreview->setTempColor(ccColor::yellow, true);

	if (m_captureWindow)
	{
		m_captureWindow->redraw(true, false);
	}
}

void SeededPlanePlugin::restartDwellTimer(const CCVector3& hoverPoint)
{
	m_lastHoverPoint = hoverPoint;

	if (m_dialog)
	{
		// movement invalidates any previous analysis; the new one only appears once the
		// cursor rests again for kDwellTimerIntervalMs
		m_dialog->clearDwellAnalysis();
	}

	// B34c: the sphere is about to keep moving with the cursor -- its last dwell RMS color no
	// longer describes the (now stale) previous position, so it must not visually "stick" there.
	resetSeedPreviewColor();

	m_dwellTimer->start(kDwellTimerIntervalMs);
}

void SeededPlanePlugin::stopDwellTimer()
{
	m_dwellTimer->stop();

	if (m_dialog)
	{
		m_dialog->clearDwellAnalysis();
	}

	// B34c: dwell analysis is being abandoned outright (capture stopping) -- same staleness
	// reasoning as restartDwellTimer().
	resetSeedPreviewColor();
}

void SeededPlanePlugin::performDwellAnalysis()
{
	if (!m_isCapturingSeed || !m_selectedCloud || !m_dialog)
	{
		return;
	}

	const double radius = m_dialog->seedRadius();
	std::vector<unsigned> pointIndices;
	std::vector<CCVector3> points = captureSeedFromAnchorPoint(m_selectedCloud, m_lastHoverPoint, radius, pointIndices);
	if (points.size() < 3)
	{
		m_dialog->clearDwellAnalysis();
		// B34c: too few points for a meaningful fit -- no RMS to color by, fall back to neutral.
		resetSeedPreviewColor();
		return;
	}

	const FittedPlane plane = m_planeFitter.fitPlane(-1, points);
	if (!plane.valid)
	{
		m_dialog->clearDwellAnalysis();
		// B34c: fit failed -- same fallback as the too-few-points case above.
		resetSeedPreviewColor();
		return;
	}

	const bool warning = DwellWarning::shouldWarn(plane, radius);
	m_dialog->showDwellAnalysis(static_cast<int>(points.size()), plane.rmsError, plane.eigenValueRatio, warning);

	// B34c: this is the actual feature -- color the PREVIEW sphere at the cursor (not just the
	// post-fit marker) using the same absolute-RMS thresholds as the final marker color, so the
	// user can read fit quality directly off the cursor before placing the seed, instead of having
	// to check the dialog's dwell-analysis text. Reuses the same rmsFeedbackColor() wrapper/
	// thresholds as fitSeedUnit()/restoreVisualsFromSeedState() (B34b) for one consistent color
	// scale across preview and result.
	if (m_seedRadiusPreview)
	{
		const ccColor::Rgb color = rmsFeedbackColor(plane.rmsError,
			m_dialog->rmsColorGreenThresholdMeters(), m_dialog->rmsColorRedThresholdMeters());
		m_seedRadiusPreview->setTempColor(color, true);

		if (m_captureWindow)
		{
			m_captureWindow->redraw(true, false);
		}
	}
}

void SeededPlanePlugin::updateSeedPreview(int x, int y, Qt::MouseButtons buttons)
{
	if (!m_isCapturingSeed || !m_selectedCloud || !m_dialog || !m_seedRadiusPreview)
	{
		return;
	}

	if (buttons != Qt::NoButton)
	{
		if (m_pendingClick && (buttons & Qt::LeftButton)
			&& (QPoint(x, y) - m_pendingClickPosition).manhattanLength() >= QApplication::startDragDistance())
		{
			m_pendingClick = false;
		}

		// dragging (e.g. camera navigation): hide the preview, don't pick
		hideSeedPreview();
		stopDwellTimer();
		return;
	}

	if (m_seedPreviewThrottle.isValid() && m_seedPreviewThrottle.elapsed() < kSeedPreviewMinIntervalMs)
	{
		// drop this event; a subsequent (or the final) mouseMoved event will supersede it
		return;
	}
	m_seedPreviewThrottle.start();

	unsigned pickedPointIndex = 0;
	CCVector3 anchorPoint(0, 0, 0);
	if (!pickAnchorPoint(x, y, pickedPointIndex, anchorPoint))
	{
		hideSeedPreview();
		stopDwellTimer();
		return;
	}

	ccGLMatrix transform;
	transform.setTranslation(anchorPoint);
	m_seedRadiusPreview->setGLTransformation(transform);
	m_seedRadiusPreview->setVisible(true);

	if (m_captureWindow)
	{
		m_captureWindow->redraw(true, false);
	}

	restartDwellTimer(anchorPoint);
}

void SeededPlanePlugin::updateSeedPreviewRadius(double radius)
{
	if (!m_isCapturingSeed || !m_seedRadiusPreview || radius <= 0.0)
	{
		return;
	}

	m_seedRadiusPreview->setRadius(static_cast<PointCoordinateType>(radius));

	if (m_captureWindow)
	{
		m_captureWindow->redraw(true, false);
	}
}

std::vector<CCVector3> SeededPlanePlugin::captureSeedFromAnchorPoint(ccPointCloud* cloud, const CCVector3& pickedPoint, double seedRadius, std::vector<unsigned>& pointIndices) const
{
	std::vector<CCVector3> points;
	pointIndices.clear();

	if (!cloud || !ensureCloudOctree(cloud) || seedRadius <= 0.0)
	{
		return points;
	}

	ccOctree::Shared octree = cloud->getOctree();
	if (!octree)
	{
		return points;
	}

	CCCoreLib::DgmOctree::NeighboursSet neighbours;
	const unsigned char level = octree->findBestLevelForAGivenNeighbourhoodSizeExtraction(static_cast<PointCoordinateType>(seedRadius));
	const int neighbourCount = octree->getPointsInSphericalNeighbourhood(
		pickedPoint,
		static_cast<PointCoordinateType>(seedRadius),
		neighbours,
		level);

	if (neighbourCount <= 0)
	{
		return points;
	}

	points.reserve(static_cast<size_t>(neighbourCount));
	pointIndices.reserve(static_cast<size_t>(neighbourCount));
	for (int i = 0; i < neighbourCount; ++i)
	{
		if (neighbours[static_cast<size_t>(i)].point)
		{
			points.push_back(*neighbours[static_cast<size_t>(i)].point);
			pointIndices.push_back(neighbours[static_cast<size_t>(i)].pointIndex);
		}
	}

	return points;
}

void SeededPlanePlugin::runFitForAllSeeds()
{
	runFitForAllSeedsImpl(false);
}

void SeededPlanePlugin::refitAllSeeds()
{
	runFitForAllSeedsImpl(true);
}

void SeededPlanePlugin::runFitForAllSeedsImpl(bool forceRefit, bool onlyResultlessSeeds)
{
	if (m_seedManager.seeds().empty())
	{
		ccLog::Warning("[SeededPlanePlugin] No seeds captured yet.");
		if (m_dialog)
		{
			m_dialog->setIdleStatusMessage(tr("No seeds captured yet."));
		}
		return;
	}

	pushUndoSnapshot();

	const std::vector<FittedPlane> previousPlanes = m_fittedPlanes;
	m_fittedPlanes.clear();
	m_fittedPlanes.reserve(m_seedManager.seeds().size());

	const bool regionGrowing = m_dialog && m_dialog->regionGrowingEnabled();
	double appliedNormalDistance = 0.0;
	int updatedCount = 0;
	int keptCount = 0;

	// T24: process seeds unit-by-unit -- a group (shared positive groupId) is fitted once as
	// the union of its members' regions; an ungrouped seed (groupId <= 0) is fitted alone,
	// exactly as before T24.
	std::vector<SeedRegion>& allSeeds = m_seedManager.seeds();
	std::vector<bool> processed(allSeeds.size(), false);

	for (size_t i = 0; i < allSeeds.size(); ++i)
	{
		if (processed[i])
		{
			continue;
		}

		if (allSeeds[i].groupId <= 0)
		{
			processed[i] = true;
			fitSeedUnit({ &allSeeds[i] }, -1, previousPlanes, regionGrowing, forceRefit, onlyResultlessSeeds,
				appliedNormalDistance, updatedCount, keptCount);
			continue;
		}

		const int groupId = allSeeds[i].groupId;
		std::vector<SeedRegion*> members;
		for (size_t j = i; j < allSeeds.size(); ++j)
		{
			if (!processed[j] && allSeeds[j].groupId == groupId)
			{
				members.push_back(&allSeeds[j]);
				processed[j] = true;
			}
		}
		fitSeedUnit(members, groupId, previousPlanes, regionGrowing, forceRefit, onlyResultlessSeeds,
			appliedNormalDistance, updatedCount, keptCount);
	}

	if (m_dialog && appliedNormalDistance > 0.0)
	{
		m_dialog->setLastUsedNormalDistance(appliedNormalDistance);
	}

	if (m_dialog)
	{
		m_dialog->setIdleStatusMessage(forceRefit
			? tr("Refit complete: updated %1, kept %2.").arg(updatedCount).arg(keptCount)
			: tr("Update complete: updated %1, kept %2.").arg(updatedCount).arg(keptCount));
	}

	ccLog::Print(QString("[SeededPlanePlugin] Fit complete: updated %1, kept %2.")
		.arg(updatedCount)
		.arg(keptCount));

	refreshDialog();
}

void SeededPlanePlugin::fitSeedUnit(const std::vector<SeedRegion*>& members,
                                     int groupId,
                                     const std::vector<FittedPlane>& previousPlanes,
                                     bool regionGrowing,
                                     bool forceRefit,
                                     bool onlyResultlessSeeds,
                                     double& appliedNormalDistance,
                                     int& updatedCount,
                                     int& keptCount)
{
	if (members.empty())
	{
		return;
	}

	SeedRegion& primary = *members.front();

	const double configuredGrowthRadius = m_dialog ? m_dialog->regionGrowingGrowthRadius() : 0.0;
	const double effectiveGrowthRadius = m_dialog
		? (configuredGrowthRadius > 0.0 ? configuredGrowthRadius : m_dialog->seedRadius())
		: 0.0;
	const double configuredNormalDistance = m_dialog ? m_dialog->regionGrowingMaxNormalDistance() : 0.0;
	const double configuredMaxArea = m_dialog ? m_dialog->regionGrowingMaxArea() : 0.0;
	const double configuredMaxAngle = m_dialog ? m_dialog->regionGrowingMaxNormalAngleDeg() : 0.0;
	const bool configuredAdaptiveRefit = m_dialog && m_dialog->regionGrowingAdaptiveRefit();
	const double configuredMaxSeedOffset = m_dialog ? m_dialog->regionGrowingMaxSeedOffset() : 0.0;

	auto sameDouble = [](double a, double b)
	{
		return std::abs(a - b) <= 1.0e-12 * std::max({ 1.0, std::abs(a), std::abs(b) });
	};
	// Group members always share identical fitParameters (assigned together below), so
	// comparing the primary member's stored parameters against the dialog's current
	// configuration is representative of the whole unit.
	const bool paramsMatch = primary.fitParameters.valid
		&& primary.fitParameters.regionGrowingEnabled == regionGrowing
		&& (!regionGrowing
			|| (sameDouble(primary.fitParameters.growthRadius, effectiveGrowthRadius)
				&& sameDouble(primary.fitParameters.maxArea, configuredMaxArea)
				&& sameDouble(primary.fitParameters.maxNormalAngleDeg, configuredMaxAngle)
				&& primary.fitParameters.adaptiveRefit == configuredAdaptiveRefit
				&& sameDouble(primary.fitParameters.maxSeedOffset, configuredMaxSeedOffset)
				&& ((configuredNormalDistance <= 0.0 && primary.fitParameters.normalDistanceAuto)
					|| (configuredNormalDistance > 0.0 && !primary.fitParameters.normalDistanceAuto
						&& sameDouble(primary.fitParameters.effectiveNormalDistance, configuredNormalDistance)))));

	const auto previousPlaneIt = std::find_if(previousPlanes.begin(), previousPlanes.end(),
		[&](const FittedPlane& plane)
		{
			return plane.valid && (groupId > 0 ? plane.groupId == groupId : (plane.seedId == primary.id && plane.groupId <= 0));
		});

	const bool hasTrackedEntity = groupId > 0
		? m_planeEntitiesByGroup.find(groupId) != m_planeEntitiesByGroup.end()
		: m_planeEntitiesBySeed.find(primary.id) != m_planeEntitiesBySeed.end();

	const bool allMembersFitted = std::all_of(members.begin(), members.end(),
		[](const SeedRegion* s) { return s->fitted; });

	// T20/T24: onlyResultlessSeeds (the T17 close path) treats the whole unit as one -- a
	// group is skipped only if every one of its members already carries a result, and is
	// otherwise fitted once as a group rather than falling back to per-seed fits.
	const bool skipUnit = onlyResultlessSeeds
		? (allMembersFitted && previousPlaneIt != previousPlanes.end())
		: (!forceRefit && allMembersFitted && paramsMatch
			&& previousPlaneIt != previousPlanes.end()
			&& hasTrackedEntity);

	if (skipUnit)
	{
		m_fittedPlanes.push_back(*previousPlaneIt);
		keptCount += static_cast<int>(members.size());
		return;
	}

	// T9(d)/T24: always restart from each member's original captured region (never a
	// previously grown one) so repeated "Run Fit" calls are idempotent group-wise, not just
	// per seed.
	std::vector<CCVector3> unionPoints;
	std::vector<unsigned> unionIndices;
	{
		std::unordered_set<unsigned> seen;
		for (SeedRegion* member : members)
		{
			member->points = member->originalPoints;
			member->pointIndices = member->originalPointIndices;
			for (size_t k = 0; k < member->originalPointIndices.size(); ++k)
			{
				const unsigned index = member->originalPointIndices[k];
				if (seen.insert(index).second)
				{
					unionIndices.push_back(index);
					unionPoints.push_back(member->originalPoints[k]);
				}
			}
		}
	}

	FittedPlane plane = m_planeFitter.fitPlane(primary.id, unionPoints);
	plane.groupId = groupId;
	for (SeedRegion* member : members)
	{
		member->fitted = true;
	}

	SeedFitParameters usedParameters;
	usedParameters.valid = false;
	usedParameters.regionGrowingEnabled = regionGrowing;
	usedParameters.normalDistanceAuto = regionGrowing && configuredNormalDistance <= 0.0;
	usedParameters.growthRadius = regionGrowing ? effectiveGrowthRadius : 0.0;
	usedParameters.maxArea = regionGrowing ? configuredMaxArea : 0.0;
	usedParameters.maxNormalAngleDeg = regionGrowing ? configuredMaxAngle : 0.0;
	usedParameters.adaptiveRefit = regionGrowing && configuredAdaptiveRefit;
	usedParameters.maxSeedOffset = regionGrowing && configuredAdaptiveRefit ? configuredMaxSeedOffset : 0.0;
	bool growingParametersApplied = !regionGrowing;

	if (plane.valid && regionGrowing && m_selectedCloud && ensureCloudOctree(m_selectedCloud))
	{
		RegionGrowingParams params;
		params.growthRadius = effectiveGrowthRadius;
		params.maxNormalDistance = configuredNormalDistance;
		if (params.maxNormalDistance <= 0.0)
		{
			// Auto default: at least twice the initial (unfitted) RMS of the union, with a
			// small absolute floor so a near-perfect initial fit doesn't collapse the
			// threshold to (near) zero and immediately halt growth. T25: unaffected by
			// adaptiveRefit -- this threshold is computed once, up front, from the initial
			// (pre-growth) union fit and never recomputed mid-growth either way.
			params.maxNormalDistance = std::max(2.0 * plane.rmsError, 1.0e-6);
		}
		params.maxArea = configuredMaxArea;
		params.maxNormalAngleDeg = configuredMaxAngle;
		params.adaptiveRefit = configuredAdaptiveRefit;
		params.maxSeedOffset = configuredAdaptiveRefit ? configuredMaxSeedOffset : 0.0;
		usedParameters.effectiveNormalDistance = params.maxNormalDistance;

		// T25: one anchor per contributing seed, consulted by the adaptive-refit rollback
		// check (ignored otherwise). "The seed remains the anchor": the seed's original click
		// point, not its whole captured patch.
		std::vector<CCVector3> anchorPoints;
		anchorPoints.reserve(members.size());
		for (const SeedRegion* member : members)
		{
			anchorPoints.push_back(member->anchorPoint);
		}

		// B34: recolors every member's live-feedback sphere immediately on each intermediate
		// refit performed INSIDE grow() (point-count cadence, T25 ring cadence, and adaptive-
		// refit rollback) -- previously the sphere only ever saw the FINAL post-grow() RMS, since
		// grow() ran to completion before any color code observed a single intermediate result
		// (P13/B34 root cause: a pre-existing T26 gap, not a T27 regression -- T27 only changed
		// HOW setSeedColorMarker() colors, never WHEN it's called). Cheap: fires only at actual
		// refit cadence points inside a real fit/refit action, never per hover/mouse-move event.
		// B34b: no longer needs an ndt guard -- the color is now the ABSOLUTE fit RMS against the
		// dialog's absolute thresholds, meaningful regardless of whether/how a Max. Normal Distance
		// was computed.
		auto recolorMembers = [this, &members](const FittedPlane& intermediatePlane)
		{
			if (!intermediatePlane.valid || !m_selectedCloud || !m_dialog)
			{
				return;
			}

			const ccColor::Rgb color = rmsFeedbackColor(intermediatePlane.rmsError,
				m_dialog->rmsColorGreenThresholdMeters(), m_dialog->rmsColorRedThresholdMeters());
			const double markerRadius = std::max(m_dialog->seedRadius() * kSeedColorMarkerRadiusFactor, 1.0e-6);
			for (SeedRegion* member : members)
			{
				m_seedVisualizationManager.setSeedColorMarker(m_selectedCloud, member->id, member->anchorPoint, markerRadius, color);
			}

			// B34a (H-A fix): grow() runs fully synchronously -- without forcing a paint here, the
			// recoloring above only ever gets flushed once grow() returns (setSeedColorMarker()'s
			// own redraw() merely POSTS a queued repaint, see flushRefitRepaint()'s doc comment).
			// Throttled + re-entrancy-guarded, so this stays cheap even at a fast refit cadence.
			flushRefitRepaint();
		};

		// Growth starts from the union of all member seeds' original points as one FIFO
		// frontier -- RegionGrower already de-duplicates via its 'included' set, so this
		// naturally implements "grow from every seed of the group, union the regions" (T24).
		ccOctree::Shared octree = m_selectedCloud->getOctree();
		RegionGrowingResult grown = m_regionGrower.grow(octree.data(), primary.id, unionIndices, params, anchorPoints, recolorMembers);
		growingParametersApplied = true;

		if (grown.finalFit.valid && grown.points.size() > unionPoints.size())
		{
			ccLog::Print(QString("[SeededPlanePlugin] %1 %2: region growing %3 -> %4 points (max normal distance=%5).")
				.arg(groupId > 0 ? tr("Group") : tr("Seed"))
				.arg(groupId > 0 ? groupId : primary.id)
				.arg(unionPoints.size())
				.arg(grown.points.size())
				.arg(params.maxNormalDistance, 0, 'f', 6));

			unionPoints = std::move(grown.points);
			unionIndices = std::move(grown.pointIndices);
			plane = grown.finalFit;
			plane.groupId = groupId;

			if (appliedNormalDistance <= 0.0)
			{
				appliedNormalDistance = params.maxNormalDistance;
			}
		}
	}
	else if (regionGrowing)
	{
		usedParameters.effectiveNormalDistance = configuredNormalDistance;
	}

	usedParameters.valid = plane.valid && growingParametersApplied;

	// The whole unit shares one region: every member's points/pointIndices/fitParameters
	// reflect the same grown (or ungrown) union, so the table shows consistent per-row
	// point counts and the group's replace-semantics (below) stays a single operation.
	for (SeedRegion* member : members)
	{
		member->points = unionPoints;
		member->pointIndices = unionIndices;
		member->fitParameters = usedParameters;
	}

	// B34b: live RMS color feedback from the ABSOLUTE fit RMS against the dialog's absolute
	// thresholds -- no longer gated on a positive effective Normal Distance (that guard existed
	// only because the OLD rms/ndt ratio basis was undefined/meaningless without a positive ndt;
	// an absolute RMS is meaningful regardless of whether region growing ran or computed an NDT).
	// `plane` here is already the FINAL fit result for this unit -- for adaptive refit (T25),
	// RegionGrower's seed-offset rollback already replaced it with the rolled-back state before
	// returning, so this naturally uses the RMS of the restored state, not the discarded one (spec
	// point 4), with no special-casing needed. Groups (T24) share one `plane`/RMS for the whole
	// unit, so every member gets the exact same color (spec point 2) -- only the position (each
	// member's own anchor) differs per marker.
	if (plane.valid && m_selectedCloud && m_dialog)
	{
		const double greenThresholdMeters = m_dialog->rmsColorGreenThresholdMeters();
		const double redThresholdMeters = m_dialog->rmsColorRedThresholdMeters();
		const ccColor::Rgb color = rmsFeedbackColor(plane.rmsError, greenThresholdMeters, redThresholdMeters);
		const double markerRadius = std::max(m_dialog->seedRadius() * kSeedColorMarkerRadiusFactor, 1.0e-6);
		for (SeedRegion* member : members)
		{
			m_seedVisualizationManager.setSeedColorMarker(m_selectedCloud, member->id, member->anchorPoint, markerRadius, color);
		}

		// B34a (H-C diagnosis aid), B34b: one line per completed fit (NOT per intermediate refit
		// tick -- the RefitObserver above can fire many times per grow() call, which would flood the
		// console) naming the exact numbers that decided the final color, so a user re-testing
		// this can see WHY a sphere ended up green/yellow/red instead of just observing the color.
		// Now in millimeters (matches the dialog's mm spinboxes and the Evaluation tab's absolute
		// "Warn if RMS >" convention). Console (ccLog::Print), not a trace channel: this fires only
		// once per user-triggered fit action (Fit/Update Fits/Refit All), same rate as the existing
		// region-growing summary line a few lines above in this function -- not hot enough to need
		// gating behind a trace flag.
		ccLog::Print(QString("[SeededPlanePlugin] %1 %2: rms=%3 mm (green<=%4 mm, red>=%5 mm) -> %6")
			.arg(groupId > 0 ? tr("Group") : tr("Seed"))
			.arg(groupId > 0 ? groupId : primary.id)
			.arg(plane.rmsError * DxfUnits::kMetersToMillimeters, 0, 'f', 3)
			.arg(greenThresholdMeters * DxfUnits::kMetersToMillimeters, 0, 'f', 3)
			.arg(redThresholdMeters * DxfUnits::kMetersToMillimeters, 0, 'f', 3)
			.arg(bandName(SeedColorMapping::classify(plane.rmsError, greenThresholdMeters, redThresholdMeters))));
	}

	if (m_selectedCloud)
	{
		m_seedColorFeedback.applySeed(m_selectedCloud, primary.id, unionIndices);
	}

	if (groupId > 0)
	{
		removeGroupPlaneResult(groupId);
	}
	else
	{
		removePlaneResult(primary.id);
	}
	updatedCount += static_cast<int>(members.size());

	m_fittedPlanes.push_back(plane);

	if (plane.valid)
	{
		const float d = -plane.normal.dot(plane.centroid);
		ccLog::Print(QString("[SeededPlanePlugin] %1 %2 fit: %3 x + %4 y + %5 z + %6 = 0 | RMS=%7")
			.arg(groupId > 0 ? tr("Group") : tr("Seed"))
			.arg(groupId > 0 ? groupId : primary.id)
			.arg(plane.normal.x, 0, 'f', 6)
			.arg(plane.normal.y, 0, 'f', 6)
			.arg(plane.normal.z, 0, 'f', 6)
			.arg(d, 0, 'f', 6)
			.arg(plane.rmsError, 0, 'f', 6));

		if (m_selectedCloud && m_app)
		{
			if (!m_planeResultsRoot)
			{
				m_planeResultsRoot = new ccHObject("SeededPlane Results");
				applyResultsRootMetadata(m_planeResultsRoot);
				m_selectedCloud->addChild(m_planeResultsRoot);
				m_app->addToDB(m_planeResultsRoot, false, false, false, false);
			}

			ccPlane* planeEntity = createPlaneEntity(primary, plane);
			if (planeEntity)
			{
				applyPlaneMetadata(planeEntity, primary, plane);
				planeEntity->setDisplay(m_selectedCloud->getDisplay());
				m_planeResultsRoot->addChild(planeEntity);
				m_app->addToDB(planeEntity, false, false, false, false);
				if (groupId > 0)
				{
					m_planeEntitiesByGroup[groupId] = planeEntity;
				}
				else
				{
					m_planeEntitiesBySeed[primary.id] = planeEntity;
				}
			}
			else
			{
				ccLog::Warning(QString("[SeededPlanePlugin] %1 %2: failed to build plane entity.")
					.arg(groupId > 0 ? tr("Group") : tr("Seed"))
					.arg(groupId > 0 ? groupId : primary.id));
			}
		}
	}
	else
	{
		ccLog::Warning(QString("[SeededPlanePlugin] %1 %2 fit failed.")
			.arg(groupId > 0 ? tr("Group") : tr("Seed"))
			.arg(groupId > 0 ? groupId : primary.id));
	}
}

void SeededPlanePlugin::clearSeeds()
{
	const size_t seedCount = m_seedManager.seeds().size();
	if (seedCount == 0)
	{
		return;
	}

	if (QMessageBox::question(m_app ? m_app->getMainWindow() : nullptr,
		tr("Clear Seeds"),
		tr("Removes %1 seeds and the current result planes -- continue?").arg(seedCount),
		QMessageBox::Yes | QMessageBox::No,
		QMessageBox::No) != QMessageBox::Yes)
	{
		return;
	}

	pushUndoSnapshot();
	stopSeedCapture();
	m_seedManager.clear();
	m_fittedPlanes.clear();
	m_seedVisualizationManager.clear();
	m_seedGroupPalette.clear();
	clearPlaneResults();
	m_seedColorFeedback.clear(m_selectedCloud);
	ccLog::Print("[SeededPlanePlugin] Cleared all captured seeds.");
	refreshDialog();
}

void SeededPlanePlugin::setMarkersVisible(bool visible)
{
	m_seedVisualizationManager.setMarkersVisible(visible);

	if (m_selectedCloud && m_selectedCloud->getDisplay())
	{
		m_selectedCloud->getDisplay()->redraw(false);
	}
}

void SeededPlanePlugin::setSphereColorMode(SeedSphereColorMode mode)
{
	m_seedVisualizationManager.setColorMode(mode);

	if (m_selectedCloud && m_selectedCloud->getDisplay())
	{
		m_selectedCloud->getDisplay()->redraw(false);
	}
}

void SeededPlanePlugin::applyGroupColorToMembers(int groupId)
{
	if (groupId <= 0)
	{
		return;
	}

	const ccColor::Rgb color = toRgb(m_seedGroupPalette.colorForGroup(groupId));
	for (const SeedRegion& seed : m_seedManager.seeds())
	{
		if (seed.groupId == groupId)
		{
			m_seedVisualizationManager.setSeedGroupColor(seed.id, color);
		}
	}
}

void SeededPlanePlugin::assignSeedsToGroup(const std::vector<int>& seedIds, int targetGroupId)
{
	if (seedIds.empty() || targetGroupId <= 0)
	{
		return;
	}

	pushUndoSnapshot();

	// T24 precedent (removeSeed()): collect every OLD group touched by this reassignment so a
	// group left with a single remaining member collapses back to "ungrouped" exactly like a
	// single-seed removal already does, and so every affected old/new group gets refitted below.
	std::set<int> touchedOldGroupIds;
	std::vector<SeedRegion*> reassigned;
	for (int seedId : seedIds)
	{
		SeedRegion* seed = m_seedManager.findSeedById(seedId);
		if (!seed)
		{
			continue;
		}
		if (seed->groupId == targetGroupId)
		{
			continue;
		}
		if (seed->groupId > 0)
		{
			touchedOldGroupIds.insert(seed->groupId);
		}
		seed->groupId = targetGroupId;
		seed->fitted = false;
		seed->fitParameters = SeedFitParameters();
		m_seedVisualizationManager.setSeedMarkerGroup(seedId, targetGroupId);
		reassigned.push_back(seed);
	}

	if (reassigned.empty())
	{
		// Nothing actually changed (e.g. every selected seed was already in targetGroupId) --
		// drop the snapshot pushed above so an unrelated Undo click doesn't restore a state
		// that's identical to the current one anyway (harmless either way, but avoids a
		// confusing no-op Undo entry).
		if (!m_undoStack.empty())
		{
			m_undoStack.pop_back();
			if (m_dialog)
			{
				m_dialog->setUndoEnabled(!m_undoStack.empty());
			}
		}
		return;
	}

	// Old groups that now have exactly one (or zero) remaining member collapse back to
	// "ungrouped", same rule as removeSeed()'s T24 handling.
	for (int oldGroupId : touchedOldGroupIds)
	{
		std::vector<SeedRegion*> remaining;
		for (SeedRegion& seed : m_seedManager.seeds())
		{
			if (seed.groupId == oldGroupId)
			{
				remaining.push_back(&seed);
			}
		}
		if (remaining.size() <= 1)
		{
			for (SeedRegion* seed : remaining)
			{
				seed->groupId = -1;
				seed->fitted = false;
				seed->fitParameters = SeedFitParameters();
				m_seedVisualizationManager.setSeedMarkerGroup(seed->id, -1);
			}
			m_fittedPlanes.erase(
				std::remove_if(m_fittedPlanes.begin(), m_fittedPlanes.end(),
					[oldGroupId](const FittedPlane& plane) { return plane.groupId == oldGroupId; }),
				m_fittedPlanes.end());
			removeGroupPlaneResult(oldGroupId);
			m_seedGroupPalette.forgetGroup(oldGroupId);
		}
	}

	// P12 point 2: "Loest Refit der betroffenen Flaechen ueber die VORHANDENE Multi-Seed-
	// Maschinerie aus" -- runFitForAllSeedsImpl() already re-derives every unit (group or single
	// seed) from scratch each call, so forcing a full refit here is the simplest way to guarantee
	// every affected unit (both the seeds' new target group AND whatever's left of their old
	// group(s)) gets refitted consistently, without hand-picking which units changed.
	runFitForAllSeedsImpl(/*forceRefit=*/true);

	applyGroupColorToMembers(targetGroupId);

	if (m_dialog)
	{
		m_dialog->setIdleStatusMessage(tr("Assigned %1 seed(s) to group %2.").arg(reassigned.size()).arg(targetGroupId));
	}
	ccLog::Print(QString("[SeededPlanePlugin] Assigned %1 seed(s) to group %2.").arg(reassigned.size()).arg(targetGroupId));

	refreshDialog();
}

void SeededPlanePlugin::setGroupPaletteIndex(int groupId, int paletteIndex)
{
	if (groupId <= 0)
	{
		return;
	}

	m_seedGroupPalette.setPaletteIndexForGroup(groupId, paletteIndex);
	applyGroupColorToMembers(groupId);

	if (m_selectedCloud && m_selectedCloud->getDisplay())
	{
		m_selectedCloud->getDisplay()->redraw(false);
	}

	refreshDialog();
}

void SeededPlanePlugin::setGroupCustomColor(int groupId, const RgbColor& color)
{
	if (groupId <= 0)
	{
		return;
	}

	m_seedGroupPalette.setCustomColor(groupId, color);
	applyGroupColorToMembers(groupId);

	if (m_selectedCloud && m_selectedCloud->getDisplay())
	{
		m_selectedCloud->getDisplay()->redraw(false);
	}

	refreshDialog();
}

void SeededPlanePlugin::setSelectedSeedIds(const std::vector<int>& seedIds)
{
	// D13 Stufe 1: the table's selection is the single source of truth for which markers are
	// highlighted -- every seed not in 'seedIds' gets its Selected-State cleared, every seed IN
	// 'seedIds' gets it set. No 3D->table back-channel exists (P12: explicitly not built), so
	// there's no risk of this fighting with some other selection source.
	const std::set<int> selected(seedIds.begin(), seedIds.end());
	for (const SeedRegion& seed : m_seedManager.seeds())
	{
		m_seedVisualizationManager.setSeedMarkerSelected(seed.id, selected.count(seed.id) > 0);
	}

	if (m_selectedCloud && m_selectedCloud->getDisplay())
	{
		m_selectedCloud->getDisplay()->redraw(false);
	}
}

void SeededPlanePlugin::clearPlaneResults()
{
	if (m_planeResultsRoot && m_app)
	{
		// B31: announce the removal BEFORE it happens (root only -- the receiver recurses,
		// see the signal's doc comment) so the wrapper can purge cross-tab tracked state.
		emit entityAboutToBeRemovedFromDB(m_planeResultsRoot);
		m_app->removeFromDB(m_planeResultsRoot, true);
	}

	m_planeResultsRoot = nullptr;
	m_planeEntitiesBySeed.clear();
	m_planeEntitiesByGroup.clear();
}

void SeededPlanePlugin::removePlaneResult(int seedId)
{
	auto planeIt = m_planeEntitiesBySeed.find(seedId);
	if (planeIt == m_planeEntitiesBySeed.end())
	{
		return;
	}

	if (m_app)
	{
		// B31: see clearPlaneResults() -- same pre-removal announcement, single entity here.
		emit entityAboutToBeRemovedFromDB(planeIt->second);
		m_app->removeFromDB(planeIt->second, true);
	}
	m_planeEntitiesBySeed.erase(planeIt);

	if (m_planeResultsRoot && m_planeResultsRoot->getChildrenNumber() == 0)
	{
		clearPlaneResults();
	}
}

void SeededPlanePlugin::removeGroupPlaneResult(int groupId)
{
	auto planeIt = m_planeEntitiesByGroup.find(groupId);
	if (planeIt == m_planeEntitiesByGroup.end())
	{
		return;
	}

	if (m_app)
	{
		// B31: see clearPlaneResults() -- same pre-removal announcement, single entity here.
		emit entityAboutToBeRemovedFromDB(planeIt->second);
		m_app->removeFromDB(planeIt->second, true);
	}
	m_planeEntitiesByGroup.erase(planeIt);

	if (m_planeResultsRoot && m_planeResultsRoot->getChildrenNumber() == 0)
	{
		clearPlaneResults();
	}
}

void SeededPlanePlugin::removeSeed(int seedId)
{
	const SeedRegion* existing = m_seedManager.findSeedById(seedId);
	if (!existing)
	{
		ccLog::Warning(QString("[SeededPlanePlugin] Seed %1 not found (already removed?).").arg(seedId));
		return;
	}

	const int removedGroupId = existing->groupId;

	pushUndoSnapshot();
	m_seedManager.removeSeedById(seedId);

	m_seedVisualizationManager.removeSeedMarker(seedId);

	if (removedGroupId > 0)
	{
		// T24: the removed seed was part of a shared-result group. That result no longer
		// reflects the group's composition, so drop it and require a refit rather than
		// leaving a stale (and, worse, dangling-pointer-prone) shared entity around.
		m_fittedPlanes.erase(
			std::remove_if(m_fittedPlanes.begin(), m_fittedPlanes.end(),
				[removedGroupId](const FittedPlane& plane) { return plane.groupId == removedGroupId; }),
			m_fittedPlanes.end());
		removeGroupPlaneResult(removedGroupId);

		std::vector<SeedRegion*> remainingMembers;
		for (SeedRegion& seed : m_seedManager.seeds())
		{
			if (seed.groupId == removedGroupId)
			{
				remainingMembers.push_back(&seed);
			}
		}

		if (remainingMembers.size() == 1)
		{
			// A group of one is just a single seed again.
			remainingMembers.front()->groupId = -1;
			m_seedVisualizationManager.setSeedMarkerGroup(remainingMembers.front()->id, -1);
		}
		for (SeedRegion* member : remainingMembers)
		{
			member->fitted = false;
			member->fitParameters = SeedFitParameters();
		}
	}
	else
	{
		m_fittedPlanes.erase(
			std::remove_if(m_fittedPlanes.begin(), m_fittedPlanes.end(),
				[seedId](const FittedPlane& plane) { return plane.seedId == seedId && plane.groupId <= 0; }),
			m_fittedPlanes.end());

		removePlaneResult(seedId);
	}

	rebuildSeedColorFeedback();

	ccLog::Print(QString("[SeededPlanePlugin] Removed seed %1.").arg(seedId));
	refreshDialog();
}

void SeededPlanePlugin::keepResults()
{
	if (!m_planeResultsRoot)
	{
		ccLog::Warning("[SeededPlanePlugin] No results to keep yet.");
		return;
	}

	++m_keptResultsCount;
	m_planeResultsRoot->setName(QString("SeededPlane Results (kept #%1)").arg(m_keptResultsCount));
	applyResultsRootMetadata(m_planeResultsRoot, true, m_keptResultsCount);

	ccLog::Print(QString("[SeededPlanePlugin] Kept current results as '%1'; the plugin no longer manages them.")
		.arg(m_planeResultsRoot->getName()));

	// Release ownership: Clear/re-Fit must not touch this node or its planes anymore.
	m_planeResultsRoot = nullptr;
	m_planeEntitiesBySeed.clear();
	m_planeEntitiesByGroup.clear();

	refreshDialog();
}

void SeededPlanePlugin::pushUndoSnapshot()
{
	constexpr size_t kUndoDepth = 10;
	if (m_undoStack.size() == kUndoDepth)
	{
		m_undoStack.pop_front();
	}
	m_undoStack.push_back(m_seedManager);
	if (m_dialog)
	{
		m_dialog->setUndoEnabled(true);
	}
}

void SeededPlanePlugin::undo()
{
	if (m_undoStack.empty())
	{
		return;
	}

	stopSeedCapture();
	m_seedManager = std::move(m_undoStack.back());
	m_undoStack.pop_back();
	restoreVisualsFromSeedState();
	ccLog::Print("[SeededPlanePlugin] Restored previous plugin state.");
	refreshDialog();
}

void SeededPlanePlugin::restoreVisualsFromSeedState()
{
	m_fittedPlanes.clear();
	m_seedVisualizationManager.clear();
	clearPlaneResults();
	if (m_selectedCloud)
	{
		m_seedColorFeedback.clear(m_selectedCloud);
	}

	std::vector<SeedRegion>& allSeeds = m_seedManager.seeds();

	for (SeedRegion& seed : allSeeds)
	{
		if (m_selectedCloud && !seed.originalPointIndices.empty())
		{
			unsigned markerIndex = seed.originalPointIndices.front();
			double bestDistance = std::numeric_limits<double>::max();
			for (unsigned index : seed.originalPointIndices)
			{
				if (index >= m_selectedCloud->size())
				{
					continue;
				}
				const double distance = (*m_selectedCloud->getPoint(index) - seed.anchorPoint).norm2d();
				if (distance < bestDistance)
				{
					bestDistance = distance;
					markerIndex = index;
				}
			}
			m_seedVisualizationManager.addSeedMarker(m_selectedCloud, seed.id, markerIndex, seed.groupId);
		}
	}

	// T24: rebuild fit results unit-by-unit (mirrors runFitForAllSeedsImpl's grouping), so a
	// group's shared result is reconstructed exactly once, not once per member.
	std::vector<bool> processed(allSeeds.size(), false);
	for (size_t i = 0; i < allSeeds.size(); ++i)
	{
		if (processed[i])
		{
			continue;
		}

		std::vector<SeedRegion*> members;
		if (allSeeds[i].groupId <= 0)
		{
			processed[i] = true;
			members.push_back(&allSeeds[i]);
		}
		else
		{
			const int groupId = allSeeds[i].groupId;
			for (size_t j = i; j < allSeeds.size(); ++j)
			{
				if (!processed[j] && allSeeds[j].groupId == groupId)
				{
					members.push_back(&allSeeds[j]);
					processed[j] = true;
				}
			}
		}

		SeedRegion& primary = *members.front();
		if (!primary.fitted || !primary.fitParameters.valid)
		{
			continue;
		}

		std::vector<CCVector3> unionPoints;
		std::vector<unsigned> unionIndices;
		{
			std::unordered_set<unsigned> seen;
			for (SeedRegion* member : members)
			{
				for (size_t k = 0; k < member->originalPointIndices.size(); ++k)
				{
					const unsigned index = member->originalPointIndices[k];
					if (seen.insert(index).second)
					{
						unionIndices.push_back(index);
						unionPoints.push_back(member->originalPoints[k]);
					}
				}
			}
		}

		FittedPlane plane = m_planeFitter.fitPlane(primary.id, unionPoints);
		plane.groupId = primary.groupId;

		if (plane.valid && primary.fitParameters.regionGrowingEnabled && m_selectedCloud
			&& ensureCloudOctree(m_selectedCloud))
		{
			RegionGrowingParams params;
			params.growthRadius = primary.fitParameters.growthRadius;
			params.maxNormalDistance = primary.fitParameters.effectiveNormalDistance;
			params.maxArea = primary.fitParameters.maxArea;
			params.maxNormalAngleDeg = primary.fitParameters.maxNormalAngleDeg;
			params.adaptiveRefit = primary.fitParameters.adaptiveRefit;
			params.maxSeedOffset = primary.fitParameters.maxSeedOffset;
			std::vector<CCVector3> anchorPoints;
			anchorPoints.reserve(members.size());
			for (const SeedRegion* member : members)
			{
				anchorPoints.push_back(member->anchorPoint);
			}

			// B34: same intermediate-refit recoloring as fitSeedUnit() (see the comment there for
			// the root-cause explanation) -- this is a separate grow() call site (undo rebuild
			// path), so it needs its own callback rather than relying on fitSeedUnit() having run.
			// B34b: no longer needs an ndt guard, same reasoning as fitSeedUnit()'s recolorMembers().
			auto recolorMembers = [this, &members](const FittedPlane& intermediatePlane)
			{
				if (!intermediatePlane.valid || !m_selectedCloud || !m_dialog)
				{
					return;
				}

				const ccColor::Rgb color = rmsFeedbackColor(intermediatePlane.rmsError,
					m_dialog->rmsColorGreenThresholdMeters(), m_dialog->rmsColorRedThresholdMeters());
				const double markerRadius = std::max(m_dialog->seedRadius() * kSeedColorMarkerRadiusFactor, 1.0e-6);
				for (SeedRegion* member : members)
				{
					m_seedVisualizationManager.setSeedColorMarker(m_selectedCloud, member->id, member->anchorPoint, markerRadius, color);
				}

				// B34a (H-A fix): same throttled immediate-repaint flush as fitSeedUnit()'s
				// recolorMembers() -- see flushRefitRepaint()'s doc comment for why setSeedColorMarker()'s
				// own redraw() alone isn't enough while grow() is still executing synchronously.
				flushRefitRepaint();
			};

			ccOctree::Shared octree = m_selectedCloud->getOctree();
			RegionGrowingResult grown = m_regionGrower.grow(octree.data(), primary.id, unionIndices, params, anchorPoints, recolorMembers);
			if (grown.finalFit.valid && grown.points.size() > unionPoints.size())
			{
				unionPoints = std::move(grown.points);
				unionIndices = std::move(grown.pointIndices);
				plane = grown.finalFit;
				plane.groupId = primary.groupId;
			}
		}

		for (SeedRegion* member : members)
		{
			member->points = unionPoints;
			member->pointIndices = unionIndices;
		}

		// B34b: same absolute-RMS color-feedback rule as fitSeedUnit() -- restoreVisualsFromSeedState()
		// is a separate rebuild path (undo), so the marker has to be recreated here too rather than
		// relying on fitSeedUnit() having run.
		if (plane.valid && m_selectedCloud && m_dialog)
		{
			const double greenThresholdMeters = m_dialog->rmsColorGreenThresholdMeters();
			const double redThresholdMeters = m_dialog->rmsColorRedThresholdMeters();
			const ccColor::Rgb color = rmsFeedbackColor(plane.rmsError, greenThresholdMeters, redThresholdMeters);
			const double markerRadius = std::max(m_dialog->seedRadius() * kSeedColorMarkerRadiusFactor, 1.0e-6);
			for (SeedRegion* member : members)
			{
				m_seedVisualizationManager.setSeedColorMarker(m_selectedCloud, member->id, member->anchorPoint, markerRadius, color);
			}

			// B34a (H-C diagnosis aid), B34b: same one-line-per-completed-fit console diagnostic
			// (now in millimeters) as fitSeedUnit() -- this is a separate code path (undo rebuild),
			// so it needs its own line.
			ccLog::Print(QString("[SeededPlanePlugin] %1 %2 (undo restore): rms=%3 mm (green<=%4 mm, red>=%5 mm) -> %6")
				.arg(primary.groupId > 0 ? tr("Group") : tr("Seed"))
				.arg(primary.groupId > 0 ? primary.groupId : primary.id)
				.arg(plane.rmsError * DxfUnits::kMetersToMillimeters, 0, 'f', 3)
				.arg(greenThresholdMeters * DxfUnits::kMetersToMillimeters, 0, 'f', 3)
				.arg(redThresholdMeters * DxfUnits::kMetersToMillimeters, 0, 'f', 3)
				.arg(bandName(SeedColorMapping::classify(plane.rmsError, greenThresholdMeters, redThresholdMeters))));
		}

		m_fittedPlanes.push_back(plane);
		if (plane.valid && m_selectedCloud && m_app)
		{
			if (!m_planeResultsRoot)
			{
				m_planeResultsRoot = new ccHObject("SeededPlane Results");
				applyResultsRootMetadata(m_planeResultsRoot);
				m_selectedCloud->addChild(m_planeResultsRoot);
				m_app->addToDB(m_planeResultsRoot, false, false, false, false);
			}
			ccPlane* planeEntity = createPlaneEntity(primary, plane);
			if (planeEntity)
			{
				applyPlaneMetadata(planeEntity, primary, plane);
				planeEntity->setDisplay(m_selectedCloud->getDisplay());
				m_planeResultsRoot->addChild(planeEntity);
				m_app->addToDB(planeEntity, false, false, false, false);
				if (primary.groupId > 0)
				{
					m_planeEntitiesByGroup[primary.groupId] = planeEntity;
				}
				else
				{
					m_planeEntitiesBySeed[primary.id] = planeEntity;
				}
			}
		}
	}

	rebuildSeedColorFeedback();
}

void SeededPlanePlugin::rebuildSeedColorFeedback()
{
	if (!m_selectedCloud)
	{
		return;
	}

	m_seedColorFeedback.clear(m_selectedCloud);

	for (const SeedRegion& seed : m_seedManager.seeds())
	{
		m_seedColorFeedback.applySeed(m_selectedCloud, seed.id, seed.pointIndices);
	}
}

void SeededPlanePlugin::applyResultsRootMetadata(ccHObject* root, bool kept /*= false*/, int keptIndex /*= 0*/) const
{
	if (!root)
	{
		return;
	}

	QVariantMap metadata;
	metadata.insert(kMetaSchemaVersion, kSeededPlaneMetadataSchemaVersion);
	metadata.insert(kMetaCollectionType, QStringLiteral("SeededPlaneResults"));
	metadata.insert(kMetaSourcePlugin, QStringLiteral("SeededPlanePlugin"));
	metadata.insert(kMetaKept, kept);
	if (kept)
	{
		metadata.insert(kMetaKeptIndex, keptIndex);
	}
	else
	{
		root->removeMetaData(kMetaKeptIndex);
	}

	root->setMetaData(metadata, true);
}

ccHObject* SeededPlanePlugin::findExistingResultsRoot(ccPointCloud* cloud) const
{
	if (!cloud)
	{
		return nullptr;
	}

	// B28: scoped to DIRECT children only -- a results root is always attached directly under
	// its source cloud (see the two creation sites, ~:1139/1533), never nested deeper. Adopting
	// the first match keeps this a cheap, unambiguous O(children) scan instead of a DB-wide walk.
	for (unsigned i = 0; i < cloud->getChildrenNumber(); ++i)
	{
		ccHObject* child = cloud->getChild(i);
		if (child && child->getMetaData(kMetaCollectionType).toString() == QStringLiteral("SeededPlaneResults"))
		{
			return child;
		}
	}

	return nullptr;
}

void SeededPlanePlugin::applyPlaneMetadata(ccPlane* planeEntity, const SeedRegion& seed, const FittedPlane& plane) const
{
	if (!planeEntity)
	{
		return;
	}

	QVariantMap metadata;
	metadata.insert(kMetaSchemaVersion, kSeededPlaneMetadataSchemaVersion);
	metadata.insert(kMetaEntityType, QStringLiteral("PlanarSurface"));
	metadata.insert(kMetaSourcePlugin, QStringLiteral("SeededPlanePlugin"));
	metadata.insert(kMetaSourceKind, QStringLiteral("ManualSeed"));
	metadata.insert(kMetaSeedId, seed.id);
	metadata.insert(kMetaGroupId, seed.groupId);
	metadata.insert(kMetaPointCount, static_cast<qulonglong>(seed.points.size()));
	metadata.insert(kMetaRmsError, static_cast<double>(plane.rmsError));
	metadata.insert(kMetaNormalX, static_cast<double>(plane.normal.x));
	metadata.insert(kMetaNormalY, static_cast<double>(plane.normal.y));
	metadata.insert(kMetaNormalZ, static_cast<double>(plane.normal.z));
	metadata.insert(kMetaCentroidX, static_cast<double>(plane.centroid.x));
	metadata.insert(kMetaCentroidY, static_cast<double>(plane.centroid.y));
	metadata.insert(kMetaCentroidZ, static_cast<double>(plane.centroid.z));
	metadata.insert(kMetaGrowingEnabled, seed.fitParameters.regionGrowingEnabled);
	metadata.insert(kMetaMaxNormalDistance, seed.fitParameters.effectiveNormalDistance);
	metadata.insert(kMetaMaxNormalDistanceAuto, seed.fitParameters.normalDistanceAuto);
	metadata.insert(kMetaGrowthRadius, seed.fitParameters.growthRadius);
	metadata.insert(kMetaMaxArea, seed.fitParameters.maxArea);
	metadata.insert(kMetaMaxNormalAngleDeg, seed.fitParameters.maxNormalAngleDeg);
	metadata.insert(kMetaAdaptiveRefit, seed.fitParameters.adaptiveRefit);
	metadata.insert(kMetaMaxSeedOffset, seed.fitParameters.maxSeedOffset);

	// T28 (P12 point 5 / V-Schritt): group color is only meaningful for a grouped plane -- an
	// ungrouped seed's plane simply has no kMetaGroupColor* keys at all (rather than writing a
	// meaningless "color of a group of one" that was never chosen by the user).
	if (seed.groupId > 0)
	{
		const RgbColor groupColor = m_seedGroupPalette.colorForGroup(seed.groupId);
		metadata.insert(kMetaGroupColorR, static_cast<int>(groupColor.r));
		metadata.insert(kMetaGroupColorG, static_cast<int>(groupColor.g));
		metadata.insert(kMetaGroupColorB, static_cast<int>(groupColor.b));
	}

	if (m_selectedCloud)
	{
		metadata.insert(kMetaSourceCloudName, m_selectedCloud->getName());
		metadata.insert(kMetaSourceCloudId, static_cast<qulonglong>(m_selectedCloud->getUniqueID()));
	}

	planeEntity->setMetaData(metadata, true);
}

ccPlane* SeededPlanePlugin::createPlaneEntity(const SeedRegion& seed, const FittedPlane& plane) const
{
	if (!plane.valid || seed.points.empty())
	{
		return nullptr;
	}

	// Build an orthonormal frame for the plane (X/Y axes derived from the fitted normal).
	ccGLMatrix orientation = ccGLMatrix::FromToRotation(CCVector3(0, 0, 1), plane.normal);
	const CCVector3 xAxis = orientation.getColumnAsVec3D(0);
	const CCVector3 yAxis = orientation.getColumnAsVec3D(1);

	// Project the seed points onto the plane's local frame to derive the extent.
	PointCoordinateType minU = 0, maxU = 0, minV = 0, maxV = 0;
	for (size_t i = 0; i < seed.points.size(); ++i)
	{
		const CCVector3 d = seed.points[i] - plane.centroid;
		const PointCoordinateType u = d.dot(xAxis);
		const PointCoordinateType v = d.dot(yAxis);

		if (i == 0)
		{
			minU = maxU = u;
			minV = maxV = v;
		}
		else
		{
			minU = std::min(minU, u);
			maxU = std::max(maxU, u);
			minV = std::min(minV, v);
			maxV = std::max(maxV, v);
		}
	}

	const PointCoordinateType width  = std::max(maxU - minU, static_cast<PointCoordinateType>(1.0e-3));
	const PointCoordinateType height = std::max(maxV - minV, static_cast<PointCoordinateType>(1.0e-3));
	const CCVector3 center = plane.centroid + xAxis * ((minU + maxU) / 2) + yAxis * ((minV + maxV) / 2);

	orientation.setTranslation(center);

	// T24: a group's shared plane is named after the group, not its (arbitrary) representative
	// member seed id.
	const QString name = seed.groupId > 0
		? QString("Seed Group %1 Plane").arg(seed.groupId)
		: QString("Seed %1 Plane").arg(seed.id);
	return new ccPlane(width, height, &orientation, name);
}
