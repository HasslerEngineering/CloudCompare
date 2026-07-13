#pragma once

// M1: single point of truth (in-code) for the plugin's provisional name -- see this file's
// Q_PLUGIN_METADATA use and docs/projectPlan.md "Namens-Isolation". The other single point of
// truth is the CMake project/target name in CMakeLists.txt; the two static resource files
// (info.json, qSemiAutoRecon.qrc) are not templated (same convention every other plugin in this
// repo uses) and need their own literal update on a rename, same as any other plugin would.
#define QSAR_PLUGIN_NAME "qSemiAutoRecon"

#include <ccStdPluginInterface.h>

#include <QAction>
#include <QPointer>

class SeededPlanePlugin;
class qPlaneRelations;
class EvaluationController;
class SemiAutoReconDialog;

//! M1/M2/E1c: the ONE ccStdPluginInterface CloudCompare actually loads for this DLL. Owns/drives
//! the per-tab controllers (SeededPlanePlugin for "Seeded Planes", qPlaneRelations for "Trim &
//! Relations", EvaluationController for "Evaluation") and the shared QTabWidget-based
//! SemiAutoReconDialog they're embedded into.
class qSemiAutoReconPlugin : public QObject, public ccStdPluginInterface
{
	Q_OBJECT
	Q_INTERFACES( ccPluginInterface ccStdPluginInterface )
	Q_PLUGIN_METADATA( IID "cccorp.cloudcompare.plugin." QSAR_PLUGIN_NAME FILE "../info.json" )

public:
	explicit qSemiAutoReconPlugin(QObject* parent = nullptr);
	~qSemiAutoReconPlugin() override;

	//! M1: CC's plugin loader only calls this on the ONE registered ccStdPluginInterface (this
	//! class) -- SeededPlanePlugin/qPlaneRelations are just internally-owned helpers CC never
	//! sees directly, so they would never get their own m_app/getMainAppInterface() otherwise.
	//! Forwarded explicitly to both.
	void setMainAppInterface(ccMainAppInterface* app) override;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

private slots:
	void doAction();
	//! M1/P4: forwarded from SemiAutoReconDialog::leavingSeededPlanesTab() -- aborts an
	//! in-progress seed-capture gesture cleanly instead of leaving a dangling interaction mode.
	void onLeavingSeededPlanesTab();
	//! M2/V61: same idea as onLeavingSeededPlanesTab(), forwarded from SemiAutoReconDialog::
	//! leavingTrimRelationsTab() -- aborts an in-progress Pick & Trim/Close Corner gesture.
	void onLeavingTrimRelationsTab();
	//! E1c/P09: same idea as onLeavingTrimRelationsTab(), forwarded from SemiAutoReconDialog::
	//! leavingEvaluationTab() -- currently a no-op forward (see EvaluationController::
	//! abortActiveGestureForTabSwitch()'s own doc comment: the Evaluation tab has no interaction
	//! mode), kept for symmetry with the other two tabs.
	void onLeavingEvaluationTab();
	//! M1: forwarded from SemiAutoReconDialog::aboutToClose() -- since the embedded
	//! SeededPlaneDialog/PlaneRelationsDialog are no longer top-level, their own OS close events
	//! never fire anymore; this explicitly calls close() on both instead, reproducing the exact
	//! same dialogClosed()/aboutToCloseWhileActive() -> finalizeAndClose()/
	//! onDialogClosingWhileActive() teardown chains the pre-merge plugins relied on, unmodified.
	void onDialogAboutToClose();
	//! B31: forwarded from SeededPlanePlugin::entityAboutToBeRemovedFromDB() -- purges the
	//! announced entity AND (recursively) every descendant from qPlaneRelations' tracked state
	//! (gesture anchors, hide bookkeeping, selection/highlight) BEFORE the actual removeFromDB()
	//! happens. This is the ONE place the two tab controllers are coupled (via their owner);
	//! SeededPlanePlugin stays qPlaneRelations-ignorant, qPlaneRelations stays source-agnostic.
	//! Recursion lives here (receiver side) rather than at the three emit sites -- see the
	//! signal's doc comment in SeededPlanePlugin.h. Purge on unknown entities is a no-op.
	void onSeededPlaneEntityAboutToBeRemoved(ccHObject* entity);

private:
	void ensureDialog();

	QAction* m_action;
	QPointer<SemiAutoReconDialog> m_dialog;
	SeededPlanePlugin* m_seededPlanes;
	qPlaneRelations* m_planeRelations;
	EvaluationController* m_evaluation;
	//! M2: guards onDialogAboutToClose() against calling a tab controller's
	//! activateForEmbedding() for a tab that was NEVER actually embedded this session --
	//! without this, a tab whose selection guard failed on every doAction() click would still
	//! get a fresh (never-embedded, immediately-closed) dialog conjured up at close time if the
	//! CURRENT selection happens to satisfy its guard by then (see docs/session-handoff.md M2
	//! entry for why the two tabs' guards aren't symmetric). Set once embedSeeded/
	//! TrimRelationsTab() actually runs in doAction(), never cleared (dialogs are embedded at
	//! most once for this object's lifetime, same single-instance-guard precedent as the tab
	//! controllers themselves).
	bool m_seededPlanesEverEmbedded;
	bool m_trimRelationsEverEmbedded;
	//! E1c/P09: same idea, for the Evaluation tab. EvaluationController::activateForEmbedding()
	//! has no selection guard of its own (see its doc comment) -- it never fails once m_app is
	//! set -- so this is set unconditionally alongside the other two in doAction(), for the same
	//! close()-teardown symmetry.
	bool m_evaluationEverEmbedded;
};
