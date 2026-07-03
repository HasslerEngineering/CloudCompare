#pragma once

#include <ccStdPluginInterface.h>

#include <QAction>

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

private:
	void doAction();

	QAction* m_action;
	PlaneRelationsDialog* m_dialog;
};
