#include "../include/qPlaneRelations.h"
#include "../include/PlanarEntityAdapter.h"
#include "../include/PlaneRelationsDialog.h"

#include <ccHObject.h>
#include <ccLog.h>
#include <ccMainAppInterface.h>

#include <QMainWindow>

qPlaneRelations::qPlaneRelations(QObject* parent)
	: QObject(parent)
	, ccStdPluginInterface(":/CC/plugin/qPlaneRelations/info.json")
	, m_action(nullptr)
	, m_dialog(nullptr)
{
}

void qPlaneRelations::onNewSelection(const ccHObject::Container& selectedEntities)
{
	if (!m_action)
	{
		return;
	}

	// A cheap gate only: any non-empty selection enables the action. The exact count of
	// planar entities (>= 2 after recursive collection) is only known once we actually
	// collect, which happens on doAction().
	m_action->setEnabled(!selectedEntities.empty());
}

QList<QAction*> qPlaneRelations::getActions()
{
	if (!m_action)
	{
		m_action = new QAction(tr("Plane Relations"), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &qPlaneRelations::doAction);
	}

	return { m_action };
}

void qPlaneRelations::doAction()
{
	if (!m_app)
	{
		return;
	}

	if (m_app->getSelectedEntities().empty())
	{
		ccLog::Error("[qPlaneRelations] Select at least one entity containing planar entities.");
		return;
	}

	// R2: collect + log only; the actual relation run comes with R3/R4.
	const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
	    PlanarEntityAdapter::collect(m_app->getSelectedEntities());

	ccLog::Print(QString("[qPlaneRelations] Collected %1 planar entities:").arg(collected.size()));
	for (const PlanarEntityAdapter::CollectedEntity& item : collected)
	{
		ccLog::Print(QString("[qPlaneRelations]   '%1' (%2, %3 boundary points)")
		                 .arg(item.entity->getName(),
		                      item.entity->isKindOf(CC_TYPES::PLANE) ? "plane" : "facet")
		                 .arg(item.surface.boundary.size()));
	}
	if (collected.size() < 2)
	{
		ccLog::Warning("[qPlaneRelations] Need at least 2 planar entities (ccPlane/ccFacet) in the selection.");
	}

	if (!m_dialog)
	{
		m_dialog = new PlaneRelationsDialog(m_app->getMainWindow());
	}

	m_dialog->setStatusMessage(tr("%1 planar entities collected.").arg(collected.size()));
	m_dialog->show();
	m_dialog->raise();
	m_dialog->activateWindow();
}
