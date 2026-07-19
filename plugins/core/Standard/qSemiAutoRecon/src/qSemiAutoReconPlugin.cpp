#include "../include/qSemiAutoReconPlugin.h"
#include "../include/SemiAutoReconDialog.h"
#include "../include/PluginConfig.h"
#include "../SeededPlanes/include/SeededPlanePlugin.h"
#include "../SeededPlanes/include/SeededPlaneDialog.h"
#include "../TrimRelations/include/qPlaneRelations.h"
#include "../TrimRelations/include/PlaneRelationsDialog.h"
#include "../Evaluation/include/EvaluationController.h"
#include "../Evaluation/include/EvaluationDialog.h"

#include <ccHObject.h>
#include <ccMainAppInterface.h>

#include <QMainWindow>

qSemiAutoReconPlugin::qSemiAutoReconPlugin(QObject* parent)
	: QObject(parent)
	, ccStdPluginInterface(":/CC/plugin/" QSAR_PLUGIN_NAME "/info.json")
	, m_action(nullptr)
	, m_dialog(nullptr)
	, m_seededPlanes(new SeededPlanePlugin(this))
	, m_planeRelations(new qPlaneRelations(this))
	, m_evaluation(new EvaluationController(this))
	, m_seededPlanesEverEmbedded(false)
	, m_trimRelationsEverEmbedded(false)
	, m_evaluationEverEmbedded(false)
{
	// B31: wired here in the constructor (both controllers exist from this point on, and the
	// signal cannot fire before setMainAppInterface() anyway -- every emit site requires m_app).
	// See onSeededPlaneEntityAboutToBeRemoved()'s doc comment for the coupling rationale.
	connect(m_seededPlanes, &SeededPlanePlugin::entityAboutToBeRemovedFromDB,
	        this, &qSemiAutoReconPlugin::onSeededPlaneEntityAboutToBeRemoved);
}

qSemiAutoReconPlugin::~qSemiAutoReconPlugin() = default;

void qSemiAutoReconPlugin::setMainAppInterface(ccMainAppInterface* app)
{
	ccStdPluginInterface::setMainAppInterface(app);
	m_seededPlanes->setMainAppInterface(app);
	m_planeRelations->setMainAppInterface(app);
	m_evaluation->setMainAppInterface(app);
}

void qSemiAutoReconPlugin::onNewSelection(const ccHObject::Container& selectedEntities)
{
	if (!m_action)
	{
		return;
	}

	// M2: broadened from M1's SeededPlane-only gate ("exactly one point cloud selected") --
	// qPlaneRelations' own pre-merge gate (onNewSelection()) only required a non-empty
	// selection, which is the weaker/necessary condition for EITHER tab's own activation guard
	// (SeededPlanePlugin::activateForEmbedding() still enforces its own stricter "exactly one
	// point cloud" check and logs its own error if that fails, unchanged). This lets the dialog
	// open for a Trim & Relations workflow even when the selection isn't a single point cloud.
	m_action->setEnabled(!selectedEntities.empty());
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
	connect(m_dialog, &SemiAutoReconDialog::leavingTrimRelationsTab, this, &qSemiAutoReconPlugin::onLeavingTrimRelationsTab);
	connect(m_dialog, &SemiAutoReconDialog::leavingEvaluationTab, this, &qSemiAutoReconPlugin::onLeavingEvaluationTab);
	connect(m_dialog, &SemiAutoReconDialog::aboutToClose, this, &qSemiAutoReconPlugin::onDialogAboutToClose);
}

void qSemiAutoReconPlugin::doAction()
{
	if (!m_app)
	{
		return;
	}

	ensureDialog();

	// M1/M2: each tab controller's own activateForEmbedding() runs its own, independent
	// selection guard (SeededPlanePlugin: exactly one point cloud; qPlaneRelations: non-empty
	// selection), logging its own error and returning nullptr if unmet -- neither controller's
	// failure blocks the other's tab from still being embedded/usable this same click. Known,
	// accepted quirk (see docs/session-handoff.md M2 entry): on a SUBSEQUENT activation whose
	// selection only satisfies ONE tab's guard, the other tab's controller (if not yet embedded
	// on an EARLIER click) still logs its own "wrong selection" error as noise -- once a tab's
	// dialog exists, though, its guard is skipped entirely (see activateForEmbedding()'s own
	// doc comment), so this is a one-time-per-tab annoyance at worst, not a repeat one.
	SeededPlaneDialog* seededPlanesWidget = m_seededPlanes->activateForEmbedding();
	if (seededPlanesWidget)
	{
		m_dialog->embedSeededPlanesTab(seededPlanesWidget);
		m_seededPlanesEverEmbedded = true;
	}

	PlaneRelationsDialog* trimRelationsWidget = m_planeRelations->activateForEmbedding();
	if (trimRelationsWidget)
	{
		m_dialog->embedTrimRelationsTab(trimRelationsWidget);
		m_trimRelationsEverEmbedded = true;
	}

	// E1c/P09: EvaluationController::activateForEmbedding() has no selection guard of its own
	// (the facet source is whatever is selected at "Compute distances" time, not at embed time,
	// see its doc comment) -- it only returns nullptr if m_app was never set, which cannot happen
	// here (doAction() requires m_app, checked above). Embedded unconditionally alongside the
	// other two tabs, every activation.
	EvaluationDialog* evaluationWidget = m_evaluation->activateForEmbedding();
	if (evaluationWidget)
	{
		m_dialog->embedEvaluationTab(evaluationWidget);
		m_evaluationEverEmbedded = true;
	}

	if (!seededPlanesWidget && !trimRelationsWidget && !evaluationWidget)
	{
		// No tab's guard was satisfied -- nothing usable to show; the two guarded controllers
		// already logged their own error.
		return;
	}

	// S0: reloaded from disk and re-applied on EVERY doAction() activation (S0 "Lade-Zeitpunkt: bei
	// jedem Oeffnen des Plugin-Dialogs") -- this is the "opening" event for all three tab dialogs,
	// whether they were just created above or already existed (kept-alive singletons, see each
	// controller's activateForEmbedding()). A short-lived, stack-local PluginConfig is
	// intentional: nothing in this plugin needs the parsed config to outlive this one call.
	PluginConfig config;
	config.load();
	if (seededPlanesWidget)
	{
		seededPlanesWidget->setConfigOptions(config.filePath(), config.seededPlanesDefaults(), config.seededPlanesPresets());
	}
	if (trimRelationsWidget)
	{
		trimRelationsWidget->applyConfigDefaults(config.trimRelationsDefaults());
	}
	if (evaluationWidget)
	{
		evaluationWidget->applyConfigDefaults(config.evaluationDefaults());
	}

	// M1 default (unchanged): Seeded Planes wins if both tabs are usable this click. No
	// selection-based tab-guessing heuristic -- out of scope for this batch.
	if (seededPlanesWidget)
	{
		m_dialog->activateSeededPlanesTab();
	}
	else
	{
		m_dialog->activateTrimRelationsTab();
	}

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

void qSemiAutoReconPlugin::onLeavingTrimRelationsTab()
{
	m_planeRelations->abortActiveGestureForTabSwitch();
}

void qSemiAutoReconPlugin::onLeavingEvaluationTab()
{
	m_evaluation->abortActiveGestureForTabSwitch();
}

void qSemiAutoReconPlugin::onSeededPlaneEntityAboutToBeRemoved(ccHObject* entity)
{
	if (!entity || !m_planeRelations)
	{
		return;
	}

	// B31: purge per node (entity itself plus every descendant, depth-first). Although parts of
	// purgeEntityFromTrackedState() are already descendant-aware (isSelfOrDescendantOf on anchors/
	// hide bookkeeping), its selection cleanup is entity-exact -- a selected CHILD of the removed
	// subtree would be missed by a root-only purge. Purging never removes children, so iterating
	// while recursing is safe.
	m_planeRelations->purgeEntityFromTrackedState(entity->getUniqueID(), entity);
	for (unsigned i = 0; i < entity->getChildrenNumber(); ++i)
	{
		onSeededPlaneEntityAboutToBeRemoved(entity->getChild(i));
	}
}

void qSemiAutoReconPlugin::onDialogAboutToClose()
{
	// M1/M2: the embedded SeededPlaneDialog/PlaneRelationsDialog are no longer top-level, so
	// their own OS close events never fire -- calling close() on them directly still triggers
	// their closeEvent() overrides (QWidget::close() works on non-top-level widgets too),
	// reproducing the unmodified dialogClosed()/aboutToCloseWhileActive() ->
	// finalizeAndClose()/onDialogClosingWhileActive() teardown chains. Gated by
	// m_seeded/trimRelationsEverEmbedded: a tab that was NEVER embedded this session must NOT
	// call activateForEmbedding() here -- with no existing m_dialog to just return, it would
	// instead freshly CREATE one against whatever is selected right now (possibly nothing to do
	// with what the user actually wanted), only to immediately close it again -- confusing,
	// wasteful, and exactly the asymmetric-guard trap documented in docs/session-handoff.md M2.
	if (m_seededPlanesEverEmbedded)
	{
		if (SeededPlaneDialog* seededPlanesWidget = m_seededPlanes->activateForEmbedding())
		{
			seededPlanesWidget->close();
		}
	}
	if (m_trimRelationsEverEmbedded)
	{
		if (PlaneRelationsDialog* trimRelationsWidget = m_planeRelations->activateForEmbedding())
		{
			trimRelationsWidget->close();
		}
	}
	// E1c/P09: EvaluationDialog has no closeEvent()-driven teardown chain of its own (no
	// interaction mode/gesture to tear down, see EvaluationController::
	// abortActiveGestureForTabSwitch()'s doc comment) -- close() here is only for consistency
	// with the other two tabs (and so the embedded dialog's own QCloseEvent-based Qt cleanup,
	// if any is ever added later, still fires). Same m_evaluationEverEmbedded guard rationale as
	// the other two flags above.
	if (m_evaluationEverEmbedded)
	{
		if (EvaluationDialog* evaluationWidget = m_evaluation->activateForEmbedding())
		{
			evaluationWidget->close();
		}
	}
}
