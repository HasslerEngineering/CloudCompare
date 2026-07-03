#pragma once

#include "PlaneFitter.h"
#include "SeedColorFeedbackManager.h"
#include "SeedManager.h"
#include "SeedVisualizationManager.h"

#include <ccStdPluginInterface.h>
#include <ccGLWindowInterface.h>

#include <QAction>

#include <vector>

class ccHObject;
class ccPlane;
class ccPointCloud;
class SeededPlaneDialog;

class SeededPlanePlugin : public QObject, public ccStdPluginInterface
{
	Q_OBJECT
	Q_INTERFACES( ccPluginInterface ccStdPluginInterface )
	Q_PLUGIN_METADATA( IID "cccorp.cloudcompare.plugin.SeededPlanePlugin" FILE "../info.json" )

public:
	explicit SeededPlanePlugin(QObject* parent = nullptr);
	~SeededPlanePlugin() override = default;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

private:
	void doAction();
	void ensureDialog();
	void setActiveCloud(ccPointCloud* cloud);
	void refreshDialog();
	void startSeedCapture();
	void stopSeedCapture();
	void processViewportClick(int x, int y);
	bool ensureCloudOctree(ccPointCloud* cloud) const;
	bool pickAnchorPoint(int x, int y, unsigned& pickedPointIndex, CCVector3& pickedPoint) const;
	std::vector<CCVector3> captureSeedFromAnchorPoint(ccPointCloud* cloud, const CCVector3& pickedPoint, double seedRadius, std::vector<unsigned>& pointIndices) const;
	void runFitForAllSeeds();
	void clearSeeds();
	void setMarkersVisible(bool visible);
	void clearPlaneResults();
	ccPlane* createPlaneEntity(const SeedRegion& seed, const FittedPlane& plane) const;

private:
	QAction* m_action;
	SeededPlaneDialog* m_dialog;
	ccPointCloud* m_selectedCloud;
	ccGLWindowInterface* m_captureWindow;
	ccGLWindowInterface::INTERACTION_FLAGS m_previousInteractionMode;
	SeedManager m_seedManager;
	PlaneFitter m_planeFitter;
	SeedVisualizationManager m_seedVisualizationManager;
	SeedColorFeedbackManager m_seedColorFeedback;
	std::vector<FittedPlane> m_fittedPlanes;
	ccHObject* m_planeResultsRoot;
	bool m_isCapturingSeed;
};
