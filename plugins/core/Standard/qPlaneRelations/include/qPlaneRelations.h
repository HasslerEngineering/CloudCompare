#pragma once

#include "RelationEngine.h"

#include <ccStdPluginInterface.h>

#include <QAction>

class ccHObject;
class ccPointCloud;
class ccPolyline;
class PlaneRelationsDialog;

//! Computes pairwise relations (intersection edges, angles, parallel distances) between
//! planar entities, independently of the plugin that produced them (source-agnostic:
//! geometry is the contract, metadata is enrichment only).
class qPlaneRelations : public QObject, public ccStdPluginInterface
{
	Q_OBJECT
	Q_INTERFACES( ccPluginInterface ccStdPluginInterface )
	Q_PLUGIN_METADATA( IID "cccorp.cloudcompare.plugin.qPlaneRelations" FILE "../info.json" )

public:
	explicit qPlaneRelations(QObject* parent = nullptr);
	~qPlaneRelations() override = default;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

protected slots:
	void onComputeRequested();

private:
	void doAction();
	//! Collects the current selection, runs the RelationEngine and (re-)builds the
	//! "Plane Relations" results (Replace-Semantik: the previous run is removed first).
	void computeAndBuildResults(const RelationParams& params);
	ccPolyline* createEdgeEntity(const PlaneRelation& relation,
	                             const QString& nameA, const QString& nameB) const;
	ccPointCloud* createCornerEntity(const CornerPoint& corner, const QString& nameA,
	                                 const QString& nameB, const QString& nameC) const;

	//! R8: lowest common ancestor of `entities` in the DB tree (walks each entity's
	//! getParent() chain up to the DB root and intersects them from the root side).
	//! Falls back to m_app->dbRootObject() if `entities` is empty or shares no ancestor.
	ccHObject* findCommonAncestor(const std::vector<ccHObject*>& entities) const;
	//! R8: the direct child of `parent` carrying PlaneRelations.CollectionType ==
	//! "RelationResults" (our own results root), if any -- looked up by metadata, never by
	//! a cached pointer, so roots under other parents are never touched.
	ccHObject* findExistingResultsRoot(ccHObject* parent) const;
	//! R8: attaches `root` to the DB under `parent` (child of `parent` if it isn't the DB
	//! root, else a plain top-level entity -- unchanged behaviour for the "everything under
	//! DB root" case), see the ccDBRoot::addElement() finding in projectPlan.md Abschnitt 3.
	void attachResultsRoot(ccHObject* root, ccHObject* parent);

	QAction* m_action;
	PlaneRelationsDialog* m_dialog;
	//! The most recently created results root, if any. R8: comfort cache only -- replacement
	//! decisions are made via findExistingResultsRoot(), never via this pointer directly.
	ccHObject* m_resultsRoot;
};
