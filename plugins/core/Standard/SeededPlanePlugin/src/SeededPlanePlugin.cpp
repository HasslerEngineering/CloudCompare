#include "../include/SeededPlanePlugin.h"
#include "../include/SeededPlaneDialog.h"
#include "../include/DwellWarning.h"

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

	constexpr int kSeededPlaneMetadataSchemaVersion = 1;
	const char* kMetaSchemaVersion = "SeededPlane.SchemaVersion";
	const char* kMetaEntityType = "SeededPlane.EntityType";
	const char* kMetaCollectionType = "SeededPlane.CollectionType";
	const char* kMetaSourcePlugin = "SeededPlane.SourcePlugin";
	const char* kMetaSourceKind = "SeededPlane.SourceKind";
	const char* kMetaSeedId = "SeededPlane.SeedId";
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
	const char* kMetaSourceCloudName = "SeededPlane.SourceCloudName";
	const char* kMetaSourceCloudId = "SeededPlane.SourceCloudUniqueId";
	const char* kMetaKept = "SeededPlane.Kept";
	const char* kMetaKeptIndex = "SeededPlane.KeptIndex";
}

SeededPlanePlugin::SeededPlanePlugin(QObject* parent)
	: QObject(parent)
	, ccStdPluginInterface(":/CC/plugin/SeededPlanePlugin/info.json")
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_selectedCloud(nullptr)
	, m_captureWindow(nullptr)
	, m_previousInteractionMode(ccGLWindowInterface::MODE_TRANSFORM_CAMERA)
	, m_seedVisualizationManager(nullptr)
	, m_planeResultsRoot(nullptr)
	, m_keptResultsCount(0)
	, m_seedRadiusPreview(nullptr)
	, m_dwellTimer(new QTimer(this))
	, m_lastHoverPoint(0, 0, 0)
	, m_pendingClick(false)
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
	if (!m_action)
	{
		m_action = new QAction(tr("Seeded Plane Tool"), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &SeededPlanePlugin::doAction);
	}

	return { m_action };
}

void SeededPlanePlugin::doAction()
{
	if (!m_app)
	{
		return;
	}
	if (m_dialog && m_dialog->isVisible())
	{
		m_dialog->raise();
		m_dialog->activateWindow();
		return;
	}

	m_seedVisualizationManager.setApp(m_app);

	const ccHObject::Container& selectedEntities = m_app->getSelectedEntities();
	if (!m_app->haveOneSelection() || !selectedEntities.front()->isA(CC_TYPES::POINT_CLOUD))
	{
		ccLog::Error("[SeededPlanePlugin] Select exactly one point cloud.");
		return;
	}

	ccPointCloud* cloud = static_cast<ccPointCloud*>(selectedEntities.front());
	setActiveCloud(cloud);
	ensureDialog();
	refreshDialog();

	m_dialog->show();
	m_dialog->raise();
	m_dialog->activateWindow();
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
	connect(m_dialog, &SeededPlaneDialog::seedRadiusChanged, this, &SeededPlanePlugin::updateSeedPreviewRadius);
	connect(m_dialog, &SeededPlaneDialog::escapePressed, this, &SeededPlanePlugin::handleEscape);
	connect(m_dialog, &SeededPlaneDialog::dialogClosed, this, &SeededPlanePlugin::finalizeAndClose);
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
	clearPlaneResults();

	if (m_selectedCloud)
	{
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
	m_dialog->updateSeeds(m_seedManager.seeds(), m_fittedPlanes);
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
	SeedRegion& seed = m_seedManager.addSeed(anchorPoint, std::move(points), pointIndices);

	if (!m_seedVisualizationManager.addSeedMarker(m_selectedCloud, seed.id, pickedPointIndex))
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

	m_dwellTimer->start(kDwellTimerIntervalMs);
}

void SeededPlanePlugin::stopDwellTimer()
{
	m_dwellTimer->stop();

	if (m_dialog)
	{
		m_dialog->clearDwellAnalysis();
	}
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
		return;
	}

	const FittedPlane plane = m_planeFitter.fitPlane(-1, points);
	if (!plane.valid)
	{
		m_dialog->clearDwellAnalysis();
		return;
	}

	const bool warning = DwellWarning::shouldWarn(plane, radius);
	m_dialog->showDwellAnalysis(static_cast<int>(points.size()), plane.rmsError, plane.eigenValueRatio, warning);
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

	for (SeedRegion& seed : m_seedManager.seeds())
	{
		const double configuredGrowthRadius = m_dialog ? m_dialog->regionGrowingGrowthRadius() : 0.0;
		const double effectiveGrowthRadius = m_dialog
			? (configuredGrowthRadius > 0.0 ? configuredGrowthRadius : m_dialog->seedRadius())
			: 0.0;
		const double configuredNormalDistance = m_dialog ? m_dialog->regionGrowingMaxNormalDistance() : 0.0;
		const double configuredMaxArea = m_dialog ? m_dialog->regionGrowingMaxArea() : 0.0;
		const double configuredMaxAngle = m_dialog ? m_dialog->regionGrowingMaxNormalAngleDeg() : 0.0;

		auto sameDouble = [](double a, double b)
		{
			return std::abs(a - b) <= 1.0e-12 * std::max({ 1.0, std::abs(a), std::abs(b) });
		};
		const bool paramsMatch = seed.fitParameters.valid
			&& seed.fitParameters.regionGrowingEnabled == regionGrowing
			&& (!regionGrowing
				|| (sameDouble(seed.fitParameters.growthRadius, effectiveGrowthRadius)
					&& sameDouble(seed.fitParameters.maxArea, configuredMaxArea)
					&& sameDouble(seed.fitParameters.maxNormalAngleDeg, configuredMaxAngle)
					&& ((configuredNormalDistance <= 0.0 && seed.fitParameters.normalDistanceAuto)
						|| (configuredNormalDistance > 0.0 && !seed.fitParameters.normalDistanceAuto
							&& sameDouble(seed.fitParameters.effectiveNormalDistance, configuredNormalDistance)))));

		const auto previousPlaneIt = std::find_if(previousPlanes.begin(), previousPlanes.end(),
			[&seed](const FittedPlane& plane) { return plane.seedId == seed.id && plane.valid; });

		// T20: the close path's implicit fit (onlyResultlessSeeds) must never touch a seed
		// that already has a result, whether it's still plugin-tracked or was handed off via
		// Keep Results (which clears m_planeEntitiesBySeed but leaves seed.fitted/fitParameters
		// untouched -- see projectPlan.md T19 "Duplikat-Raetsel"). Applying new parameters to a
		// parameter-stale-but-fitted seed is exclusively the explicit buttons' job, so this mode
		// ignores paramsMatch and the tracked-entity lookup entirely.
		const bool skipSeed = onlyResultlessSeeds
			? (seed.fitted && previousPlaneIt != previousPlanes.end())
			: (!forceRefit && seed.fitted && paramsMatch
				&& previousPlaneIt != previousPlanes.end()
				&& m_planeEntitiesBySeed.find(seed.id) != m_planeEntitiesBySeed.end());
		if (skipSeed)
		{
			m_fittedPlanes.push_back(*previousPlaneIt);
			++keptCount;
			continue;
		}

		// T9(d): always restart from the original captured region rather than a previously
		// grown one, so repeated "Run Fit" calls are idempotent instead of compounding growth.
		seed.points = seed.originalPoints;
		seed.pointIndices = seed.originalPointIndices;

		FittedPlane plane = m_planeFitter.fitPlane(seed.id, seed.points);
		seed.fitted = true;
		SeedFitParameters usedParameters;
		usedParameters.valid = false;
		usedParameters.regionGrowingEnabled = regionGrowing;
		usedParameters.normalDistanceAuto = regionGrowing && configuredNormalDistance <= 0.0;
		usedParameters.growthRadius = regionGrowing ? effectiveGrowthRadius : 0.0;
		usedParameters.maxArea = regionGrowing ? configuredMaxArea : 0.0;
		usedParameters.maxNormalAngleDeg = regionGrowing ? configuredMaxAngle : 0.0;
		bool growingParametersApplied = !regionGrowing;

		if (plane.valid && regionGrowing && m_selectedCloud && ensureCloudOctree(m_selectedCloud))
		{
			RegionGrowingParams params;
			params.growthRadius = effectiveGrowthRadius;
			params.maxNormalDistance = configuredNormalDistance;
			if (params.maxNormalDistance <= 0.0)
			{
				// Auto default: at least twice the initial (unfitted) RMS, with a small
				// absolute floor so a near-perfect initial fit doesn't collapse the threshold
				// to (near) zero and immediately halt growth.
				params.maxNormalDistance = std::max(2.0 * plane.rmsError, 1.0e-6);
			}
			params.maxArea = configuredMaxArea;
			params.maxNormalAngleDeg = configuredMaxAngle;
			usedParameters.effectiveNormalDistance = params.maxNormalDistance;
			// params.maxPoints keeps its struct default as an internal safety net only (T9:
			// no longer user-configurable, maxArea is the growth limit users tune).

			ccOctree::Shared octree = m_selectedCloud->getOctree();
			RegionGrowingResult grown = m_regionGrower.grow(octree.data(), seed.id, seed.pointIndices, params);
			growingParametersApplied = true;

			if (grown.finalFit.valid && grown.points.size() > seed.points.size())
			{
				ccLog::Print(QString("[SeededPlanePlugin] Seed %1: region growing %2 -> %3 points (max normal distance=%4).")
					.arg(seed.id)
					.arg(seed.points.size())
					.arg(grown.points.size())
					.arg(params.maxNormalDistance, 0, 'f', 6));

				seed.points = std::move(grown.points);
				seed.pointIndices = std::move(grown.pointIndices);
				plane = grown.finalFit;

				m_seedColorFeedback.applySeed(m_selectedCloud, seed.id, seed.pointIndices);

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
		seed.fitParameters = usedParameters;
		removePlaneResult(seed.id);
		++updatedCount;

		m_fittedPlanes.push_back(plane);

		if (plane.valid)
		{
			const float d = -plane.normal.dot(plane.centroid);
			ccLog::Print(QString("[SeededPlanePlugin] Seed %1 fit: %2 x + %3 y + %4 z + %5 = 0 | RMS=%6")
				.arg(seed.id)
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

				ccPlane* planeEntity = createPlaneEntity(seed, plane);
				if (planeEntity)
				{
					applyPlaneMetadata(planeEntity, seed, plane);
					planeEntity->setDisplay(m_selectedCloud->getDisplay());
					m_planeResultsRoot->addChild(planeEntity);
					m_app->addToDB(planeEntity, false, false, false, false);
					m_planeEntitiesBySeed[seed.id] = planeEntity;
				}
				else
				{
					ccLog::Warning(QString("[SeededPlanePlugin] Seed %1: failed to build plane entity.").arg(seed.id));
				}
			}
		}
		else
		{
			ccLog::Warning(QString("[SeededPlanePlugin] Seed %1 fit failed.").arg(seed.id));
		}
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

void SeededPlanePlugin::clearSeeds()
{
	const size_t seedCount = m_seedManager.seeds().size();
	if (seedCount == 0)
	{
		return;
	}

	if (QMessageBox::question(m_app ? m_app->getMainWindow() : nullptr,
		tr("Clear Seeds"),
		tr("Entfernt %1 Seeds und die aktuellen Ergebnis-Ebenen — fortfahren?").arg(seedCount),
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

void SeededPlanePlugin::clearPlaneResults()
{
	if (m_planeResultsRoot && m_app)
	{
		m_app->removeFromDB(m_planeResultsRoot, true);
	}

	m_planeResultsRoot = nullptr;
	m_planeEntitiesBySeed.clear();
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
		m_app->removeFromDB(planeIt->second, true);
	}
	m_planeEntitiesBySeed.erase(planeIt);

	if (m_planeResultsRoot && m_planeResultsRoot->getChildrenNumber() == 0)
	{
		clearPlaneResults();
	}
}

void SeededPlanePlugin::removeSeed(int seedId)
{
	if (!m_seedManager.findSeedById(seedId))
	{
		ccLog::Warning(QString("[SeededPlanePlugin] Seed %1 not found (already removed?).").arg(seedId));
		return;
	}

	pushUndoSnapshot();
	m_seedManager.removeSeedById(seedId);

	m_seedVisualizationManager.removeSeedMarker(seedId);

	m_fittedPlanes.erase(
		std::remove_if(m_fittedPlanes.begin(), m_fittedPlanes.end(),
			[seedId](const FittedPlane& plane) { return plane.seedId == seedId; }),
		m_fittedPlanes.end());

	auto planeIt = m_planeEntitiesBySeed.find(seedId);
	if (planeIt != m_planeEntitiesBySeed.end())
	{
		if (m_app)
		{
			m_app->removeFromDB(planeIt->second, true);
		}
		m_planeEntitiesBySeed.erase(planeIt);

		// Drop the now-possibly-empty results group rather than leaving a stray node.
		if (m_planeResultsRoot && m_planeResultsRoot->getChildrenNumber() == 0)
		{
			clearPlaneResults();
		}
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

	for (SeedRegion& seed : m_seedManager.seeds())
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
			m_seedVisualizationManager.addSeedMarker(m_selectedCloud, seed.id, markerIndex);
		}

		if (!seed.fitted || !seed.fitParameters.valid)
		{
			continue;
		}

		seed.points = seed.originalPoints;
		seed.pointIndices = seed.originalPointIndices;
		FittedPlane plane = m_planeFitter.fitPlane(seed.id, seed.points);

		if (plane.valid && seed.fitParameters.regionGrowingEnabled && m_selectedCloud
			&& ensureCloudOctree(m_selectedCloud))
		{
			RegionGrowingParams params;
			params.growthRadius = seed.fitParameters.growthRadius;
			params.maxNormalDistance = seed.fitParameters.effectiveNormalDistance;
			params.maxArea = seed.fitParameters.maxArea;
			params.maxNormalAngleDeg = seed.fitParameters.maxNormalAngleDeg;
			ccOctree::Shared octree = m_selectedCloud->getOctree();
			RegionGrowingResult grown = m_regionGrower.grow(octree.data(), seed.id, seed.pointIndices, params);
			if (grown.finalFit.valid && grown.points.size() > seed.points.size())
			{
				seed.points = std::move(grown.points);
				seed.pointIndices = std::move(grown.pointIndices);
				plane = grown.finalFit;
			}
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
			ccPlane* planeEntity = createPlaneEntity(seed, plane);
			if (planeEntity)
			{
				applyPlaneMetadata(planeEntity, seed, plane);
				planeEntity->setDisplay(m_selectedCloud->getDisplay());
				m_planeResultsRoot->addChild(planeEntity);
				m_app->addToDB(planeEntity, false, false, false, false);
				m_planeEntitiesBySeed[seed.id] = planeEntity;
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

	return new ccPlane(width, height, &orientation, QString("Seed %1 Plane").arg(seed.id));
}
