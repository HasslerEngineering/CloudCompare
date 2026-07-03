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

	QAction* m_action;
	PlaneRelationsDialog* m_dialog;
	//! The plugin-managed results root ("Plane Relations"), if a run has produced one.
	//! Replace-Semantik: removed and rebuilt on every subsequent run (no Keep/Undo in M1).
	ccHObject* m_resultsRoot;
};
