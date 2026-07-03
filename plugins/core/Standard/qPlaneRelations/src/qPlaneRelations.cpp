#include "../include/qPlaneRelations.h"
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

	if (!m_dialog)
	{
		m_dialog = new PlaneRelationsDialog(m_app->getMainWindow());
	}

	m_dialog->setStatusMessage(tr("Ready."));
	m_dialog->show();
	m_dialog->raise();
	m_dialog->activateWindow();
}
