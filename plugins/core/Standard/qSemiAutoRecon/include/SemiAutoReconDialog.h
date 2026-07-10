#pragma once

// M1: generic QTabWidget-based container -- deliberately unaware of SeededPlanePlugin/
// PlaneRelationsDialog specifics (those stay in qSemiAutoReconPlugin, which owns both this
// dialog and the per-tab controllers) so tab 2 "Trim & Relations" (M2) and tab 3 "Evaluation"
// (M3) can be added later without touching this class beyond the placeholder swap-out.

#include <QDialog>

class QCloseEvent;
class QTabWidget;
class QWidget;

class SemiAutoReconDialog : public QDialog
{
	Q_OBJECT

public:
	explicit SemiAutoReconDialog(QWidget* parent = nullptr);

	//! Index of the "Seeded Planes" tab.
	static constexpr int kSeededPlanesTabIndex = 0;
	static constexpr int kTrimRelationsTabIndex = 1;
	static constexpr int kEvaluationTabIndex = 2;

	//! M1: embeds 'seededPlanesWidget' as the content of the "Seeded Planes" tab, replacing its
	//! placeholder page. The widget is embedded exactly once for the lifetime of this dialog
	//! (mirrors the pre-merge single-instance-guard precedent: SeededPlanePlugin keeps its
	//! dialog alive, just hidden, across tool sessions -- so is this container). No-op if called
	//! more than once or with a null widget.
	void embedSeededPlanesTab(QWidget* seededPlanesWidget);

	//! Switches to the "Seeded Planes" tab (used when (re-)activating the plugin action).
	void activateSeededPlanesTab();

signals:
	//! M1/P4: emitted whenever the current tab changes AWAY FROM "Seeded Planes" (index 0) --
	//! the wrapper plugin uses this to abort an in-progress seed-capture gesture cleanly instead
	//! of leaving a dangling interaction mode on the (now background) GL window.
	void leavingSeededPlanesTab();
	//! M1: emitted from closeEvent(), before QDialog::closeEvent() -- lets the wrapper forward
	//! teardown to whichever tab controller(s) need it (e.g. SeededPlanePlugin::
	//! finalizeAndClose() via the embedded SeededPlaneDialog's own close()).
	void aboutToClose();

protected:
	void closeEvent(QCloseEvent* event) override;

private slots:
	void onCurrentTabChanged(int index);

private:
	QTabWidget* m_tabs;
	QWidget* m_seededPlanesPlaceholder;
	bool m_seededPlanesEmbedded;
};
