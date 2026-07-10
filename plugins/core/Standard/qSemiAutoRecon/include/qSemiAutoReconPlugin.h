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
class SemiAutoReconDialog;

//! M1: the ONE ccStdPluginInterface CloudCompare actually loads for this DLL. Owns/drives the
//! per-tab controllers (SeededPlanePlugin for "Seeded Planes"; "Trim & Relations"/"Evaluation"
//! are still empty placeholders, see SemiAutoReconDialog) and the shared QTabWidget-based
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
	//! class) -- SeededPlanePlugin is just an internally-owned helper CC never sees directly, so
	//! it would never get its own m_app/getMainAppInterface() otherwise. Forwarded explicitly.
	void setMainAppInterface(ccMainAppInterface* app) override;

	void onNewSelection(const ccHObject::Container& selectedEntities) override;
	QList<QAction*> getActions() override;

private slots:
	void doAction();
	//! M1/P4: forwarded from SemiAutoReconDialog::leavingSeededPlanesTab() -- aborts an
	//! in-progress seed-capture gesture cleanly instead of leaving a dangling interaction mode.
	void onLeavingSeededPlanesTab();
	//! M1: forwarded from SemiAutoReconDialog::aboutToClose() -- since the embedded
	//! SeededPlaneDialog is no longer top-level, its own OS close event never fires anymore;
	//! this explicitly calls close() on it instead, reproducing the exact same
	//! dialogClosed() -> SeededPlanePlugin::finalizeAndClose() teardown chain the pre-merge
	//! plugin relied on, unmodified.
	void onDialogAboutToClose();

private:
	void ensureDialog();

	QAction* m_action;
	QPointer<SemiAutoReconDialog> m_dialog;
	SeededPlanePlugin* m_seededPlanes;
};
