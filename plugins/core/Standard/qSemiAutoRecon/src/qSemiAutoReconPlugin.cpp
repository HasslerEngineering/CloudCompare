#include "../include/qSemiAutoReconPlugin.h"
#include "../include/SemiAutoReconDialog.h"
#include "../SeededPlanes/include/SeededPlanePlugin.h"
#include "../SeededPlanes/include/SeededPlaneDialog.h"

#include <ccHObject.h>
#include <ccMainAppInterface.h>

#include <QMainWindow>

qSemiAutoReconPlugin::qSemiAutoReconPlugin(QObject* parent)
	: QObject(parent)
	, ccStdPluginInterface(":/CC/plugin/" QSAR_PLUGIN_NAME "/info.json")
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_seededPlanes(new SeededPlanePlugin(this))
{
}

qSemiAutoReconPlugin::~qSemiAutoReconPlugin() = default;

void qSemiAutoReconPlugin::setMainAppInterface(ccMainAppInterface* app)
{
	ccStdPluginInterface::setMainAppInterface(app);
	m_seededPlanes->setMainAppInterface(app);
}

void qSemiAutoReconPlugin::onNewSelection(const ccHObject::Container& selectedEntities)
{
	if (!m_action)
	{
		return;
	}

	// M1: same gate SeededPlanePlugin::onNewSelection() used pre-merge -- Seeded Planes is the
	// only functional tab so far, so the top-level action's enabled state mirrors its
	// requirement (exactly one point cloud selected). Revisit once Trim & Relations (M2) also
	// needs the action enabled for facet/plane selections.
	m_action->setEnabled(selectedEntities.size() == 1 && selectedEntities.front()->isA(CC_TYPES::POINT_CLOUD));
}

QList<QAction*> qSemiAutoReconPlugin::getActions()
{
	if (!m_action)
	{
		m_action = new QAction(tr("Semi-Automatic Surface Reconstruction"), this);
		m_action->setToolTip(getDescription());
		m_action->setIcon(getIcon());
		connect(m_action, &QAction::triggered, this, &qSemiAutoReconPlugin::doAction);
	}

	return { m_action };
}

void qSemiAutoReconPlugin::ensureDialog()
{
	if (m_dialog)
	{
		return;
	}

	m_dialog = new SemiAutoReconDialog(m_app ? m_app->getMainWindow() : nullptr);
	connect(m_dialog, &SemiAutoReconDialog::leavingSeededPlanesTab, this, &qSemiAutoReconPlugin::onLeavingSeededPlanesTab);
	connect(m_dialog, &SemiAutoReconDialog::aboutToClose, this, &qSemiAutoReconPlugin::onDialogAboutToClose);
}

void qSemiAutoReconPlugin::doAction()
{
	if (!m_app)
	{
		return;
	}

	ensureDialog();

	// M1: SeededPlanePlugin::activateForEmbedding() runs the exact same selection guard
	// doAction() used to run itself pre-merge (see that method's doc comment) -- logs+bails if
	// not exactly one point cloud is selected, otherwise (re-)wires and returns the dialog
	// widget, ready to embed/refresh.
	if (SeededPlaneDialog* seededPlanesWidget = m_seededPlanes->activateForEmbedding())
	{
		m_dialog->embedSeededPlanesTab(seededPlanesWidget);
	}
	else
	{
		return;
	}

	m_dialog->activateSeededPlanesTab();

	const bool wasVisible = m_dialog->isVisible();
	m_dialog->show();
	if (!wasVisible || !m_dialog->isActiveWindow())
	{
		m_dialog->raise();
		m_dialog->activateWindow();
	}
}

void qSemiAutoReconPlugin::onLeavingSeededPlanesTab()
{
	m_seededPlanes->abortActiveGestureForTabSwitch();
}

void qSemiAutoReconPlugin::onDialogAboutToClose()
{
	// M1: the embedded SeededPlaneDialog is no longer top-level, so its own OS close event
	// never fires -- calling close() on it directly still triggers its closeEvent() override
	// (QWidget::close() works on non-top-level widgets too), reproducing the unmodified
	// dialogClosed() -> SeededPlanePlugin::finalizeAndClose() teardown chain.
	// activateForEmbedding() is safe to call again here: once the widget already exists it just
	// refreshes and returns the same pointer (see its own doc comment), no new dialog/side
	// effects.
	if (SeededPlaneDialog* seededPlanesWidget = m_seededPlanes->activateForEmbedding())
	{
		seededPlanesWidget->close();
	}
}
