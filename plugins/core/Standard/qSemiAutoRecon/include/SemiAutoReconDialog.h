#pragma once

// M1: generic QTabWidget-based container -- deliberately unaware of SeededPlanePlugin/
// PlaneRelationsDialog/EvaluationController specifics (those stay in qSemiAutoReconPlugin, which
// owns this dialog and all three per-tab controllers) so each tab's content can be swapped in
// without touching this class beyond the placeholder swap-out. E1c (P09): all three tabs
// ("Seeded Planes", "Trim & Relations", "Evaluation") are now real content -- no placeholder tabs
// remain.

#include <QDialog>

class QCloseEvent;
class QShowEvent;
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

	//! M2: same idea as embedSeededPlanesTab(), for the "Trim & Relations" tab -- embeds
	//! 'trimRelationsWidget' exactly once, replacing its placeholder page. No-op if called more
	//! than once or with a null widget.
	void embedTrimRelationsTab(QWidget* trimRelationsWidget);

	//! E1c (P09): same idea as embedSeededPlanesTab(), for the "Evaluation" tab -- embeds
	//! 'evaluationWidget' exactly once, replacing its placeholder page. No-op if called more than
	//! once or with a null widget.
	void embedEvaluationTab(QWidget* evaluationWidget);

	//! Switches to the "Seeded Planes" tab (used when (re-)activating the plugin action).
	void activateSeededPlanesTab();

	//! M2: same idea as activateSeededPlanesTab(), for "Trim & Relations".
	void activateTrimRelationsTab();

signals:
	//! M1/P4: emitted whenever the current tab changes AWAY FROM "Seeded Planes" (index 0) --
	//! the wrapper plugin uses this to abort an in-progress seed-capture gesture cleanly instead
	//! of leaving a dangling interaction mode on the (now background) GL window.
	void leavingSeededPlanesTab();
	//! M2/V61: same idea as leavingSeededPlanesTab(), for "Trim & Relations" (index 1) -- the
	//! wrapper plugin uses this to abort an in-progress Pick & Trim/Close Corner gesture.
	void leavingTrimRelationsTab();
	//! E1c (P09): same idea as leavingTrimRelationsTab(), for "Evaluation" (index 2) -- the
	//! Evaluation tab has no interaction mode of its own (P09 point 4), so its handler
	//! (EvaluationController::abortActiveGestureForTabSwitch()) is currently a no-op, kept only
	//! for symmetry with the other two tabs (see that method's own doc comment).
	void leavingEvaluationTab();
	//! M1: emitted from closeEvent(), before QDialog::closeEvent() -- lets the wrapper forward
	//! teardown to whichever tab controller(s) need it (e.g. SeededPlanePlugin::
	//! finalizeAndClose() via the embedded SeededPlaneDialog's own close()).
	void aboutToClose();

protected:
	void closeEvent(QCloseEvent* event) override;
	//! U1: positions this dialog over the DB-tree sidebar on the very FIRST show() of the
	//! session (V-step result: QMainWindow::findChild<QDockWidget*>("DockableDBTree"), fallback
	//! top-left corner of the main window's client area if not found) -- subsequent show()
	//! calls (e.g. re-activating the plugin action after the user moved the window) leave the
	//! current position untouched (see m_hasPositionedOnce).
	void showEvent(QShowEvent* event) override;

private slots:
	void onCurrentTabChanged(int index);

private:
	//! U1: the actual default-position logic, factored out of showEvent() so it only runs once
	//! (guarded by m_hasPositionedOnce there) -- computes the DB-tree dock's top-left corner in
	//! global screen coordinates and move()s this dialog there.
	void positionOverDbTreeSidebar();

	QTabWidget* m_tabs;
	QWidget* m_seededPlanesPlaceholder;
	QWidget* m_trimRelationsPlaceholder;
	QWidget* m_evaluationPlaceholder;
	bool m_seededPlanesEmbedded;
	bool m_trimRelationsEmbedded;
	bool m_evaluationEmbedded;
	//! M2/V61: onCurrentTabChanged(int index) only gets the NEW index from Qt's
	//! QTabWidget::currentChanged signal -- with three real (non-placeholder) tabs now live, which
	//! leaving-signal to emit depends on which tab was active BEFORE the switch, so that state
	//! has to be tracked explicitly (a switch from tab 2 to tab 3 must still emit
	//! leavingTrimRelationsTab(), which a bare "index != kSeededPlanesTabIndex" check would have
	//! wrongly skipped). Initialized to kSeededPlanesTabIndex (the tab that's active on
	//! construction).
	int m_previousTabIndex;
	//! U1: true once positionOverDbTreeSidebar() has run for this dialog INSTANCE (the instance
	//! is kept alive/hidden across tool sessions within one qCC run, same lifetime pattern as
	//! the per-tab dialogs) -- guards showEvent() so a user-moved position is never overridden
	//! by a later re-activation of the plugin action within the same qCC session (P14 point 3:
	//! "kein Zurueckspringen bei erneutem doAction()"). Deliberately NOT persisted across qCC
	//! sessions (P14 point 3: "KEINE Persistenz ueber Sessions" -- a fresh qCC process always
	//! gets a fresh SemiAutoReconDialog instance, so this naturally resets to false then, no
	//! extra code needed).
	bool m_hasPositionedOnce;
};
