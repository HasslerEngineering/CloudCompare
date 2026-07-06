#pragma once

#include "RelationEngine.h"

#include <QDialog>
#include <QString>

#include <vector>

class QCheckBox;
class QCloseEvent;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QShowEvent;
class QTableWidget;

//! Presentation-only row for the relation table (one row per pair from computeRelations()).
struct RelationTableRow
{
	QString nameA;
	QString nameB;
	RelationType type = RelationType::Intersecting;
	double angleDeg = 0.0;
	//! Set for parallel/coplanar pairs only (qFacets-style plane distance).
	bool hasDistance = false;
	double distance = 0.0;
	//! Set for intersecting pairs that produced a clipped edge.
	bool hasEdge = false;
	double edgeLength = 0.0;
	bool orthogonal = false;
};

//! Nuechterner Produktionsdialog (T14-Lehre): die Tabelle ist das Produkt, kein
//! Debug-Bereich noetig.
class PlaneRelationsDialog : public QDialog
{
	Q_OBJECT

public:
	explicit PlaneRelationsDialog(QWidget* parent = nullptr);

	void setStatusMessage(const QString& message);
	//! Reads the parameter fields (defaults per projectPlan.md Abschnitt 4/R5).
	RelationParams relationParams() const;
	void setRelationRows(const std::vector<RelationTableRow>& rows);

	//! R9: reflects the interactive mode's actual state in the button's text/style. Driven
	//! externally by qPlaneRelations (not a checkable button -- see the two-stage ESC-like
	//! click semantics in qPlaneRelations::onPickPairButtonClicked()).
	void setPickPairActive(bool active);

	//! R10b: same idea as setPickPairActive(), for the "Pick & Trim" button.
	void setPickTrimActive(bool active);
	//! R10b: state of the "Trim both" checkbox (default checked) -- read at gesture-resolve
	//! time, like relationParams().
	bool trimBothSides() const;

	//! R11b (B16): same idea as setPickPairActive(), for the "Close Corner" button.
	void setCloseCornerActive(bool active);
	//! R11b: state of the "Trim all" checkbox (default checked) -- read at Close Corner's
	//! third-click resolve time, like trimBothSides().
	bool trimAllSurfaces() const;

	//! R9e: forces the checkbox back to unchecked without emitting hidePointCloudsToggled
	//! (used when qPlaneRelations restores cloud visibility on its own, e.g. mode teardown).
	void setHidePointCloudsChecked(bool checked);

	//! R9g: forces the "Hide planes" checkbox back to unchecked without emitting
	//! hidePlanesToggled (used when qPlaneRelations restores plane visibility on its own,
	//! e.g. dialog close).
	void setHidePlanesChecked(bool checked);

	//! R11a (B15): enables/disables both the "Undo" button and the Ctrl+Z shortcut's effect
	//! (the shortcut slot itself checks this rather than disabling the QShortcut, matching
	//! the Space/Pick-Pair pattern).
	void setUndoEnabled(bool enabled);

	//! R11h (B23): same idea as setUndoEnabled(), for "Redo"/Ctrl+Y.
	void setRedoEnabled(bool enabled);

signals:
	void computeRequested();
	//! R9h: "Update Corners" button clicked.
	void updateCornersRequested();
	//! R9: emitted on every click of the "Pick Pair" button, regardless of current state --
	//! qPlaneRelations decides whether this starts the mode, cancels the current gesture, or
	//! exits the mode entirely (two-stage semantics, see AGENTS.md T17).
	void pickPairButtonClicked();
	//! R10b: same two-stage-click semantics as pickPairButtonClicked(), for "Pick & Trim".
	//! Clicking this while Pick Pair is active switches modes (mutual exclusion); the Space
	//! shortcut stays exclusively bound to pickPairButtonClicked().
	void pickTrimButtonClicked();
	//! R11b (B16): same two-stage-click semantics, for "Close Corner" (three clicks). Space
	//! stays exclusively bound to Pick Pair.
	void closeCornerButtonClicked();
	//! R9: fired from closeEvent(), before the dialog actually closes.
	void aboutToCloseWhileActive();
	//! R9e: "Hide point clouds" checkbox toggled by the user.
	void hidePointCloudsToggled(bool checked);
	//! R9g: "Hide planes" checkbox toggled by the user. Deliberately independent of the
	//! interactive mode's lifecycle (stays in effect through ESC/mode-end -- only an
	//! explicit uncheck or closing the dialog restores visibility, see B6/R9g spec).
	void hidePlanesToggled(bool checked);
	//! R11a (B15): "Undo" button clicked, or Ctrl+Z pressed (same code path, see
	//! onUndoShortcutActivated()).
	void undoRequested();
	//! R11h (B23): "Redo" button clicked, or Ctrl+Y pressed (same code path, see
	//! onRedoShortcutActivated()).
	void redoRequested();

protected:
	//! R9: the dialog may be closed while the interactive mode is active -- make sure the
	//! mode gets torn down (no dangling GL-window signal connections / overlay entities).
	void closeEvent(QCloseEvent* event) override;
	//! R9f/B5 mitigation: re-asserts window activation one event-loop turn after becoming
	//! visible, so the OS-level activation (triggered by show()/activateWindow() in
	//! qPlaneRelations::doAction()) has actually completed before the user's next physical
	//! click -- see qPlaneRelations.cpp::doAction() for the other half of this fix.
	void showEvent(QShowEvent* event) override;

private slots:
	//! R9i/B8: fired by the application-wide Space shortcut. Re-emits pickPairButtonClicked()
	//! (the exact same code path as the button) unless the dialog is currently hidden or an
	//! input widget (spinbox/table/line edit) has keyboard focus -- see V9/V10 in
	//! session-handoff.md for why an application-scoped QShortcut was chosen over an
	//! eventFilter on the GL widget.
	void onSpaceShortcutActivated();
	//! R11a/V27: application-wide Ctrl+Z (confirmed unused elsewhere in qCC/libs, see
	//! session-handoff.md V27 -- free to bind, no shortcut collision to avoid). Same
	//! focus/visibility guards as onSpaceShortcutActivated(); additionally checks
	//! m_undoButton->isEnabled() (set via setUndoEnabled()) so the shortcut and the button
	//! always agree on whether Undo is currently possible.
	void onUndoShortcutActivated();
	//! R11h/V36: application-wide Ctrl+Y (confirmed unused elsewhere in qCC/libs, same check as
	//! V27 for Ctrl+Z -- free to bind). Same focus/visibility guards as
	//! onUndoShortcutActivated(); checks m_redoButton->isEnabled() (set via setRedoEnabled()).
	void onRedoShortcutActivated();

private:
	QDoubleSpinBox* m_proximityGateSpin;
	QDoubleSpinBox* m_parallelAngleSpin;
	QDoubleSpinBox* m_coplanarDistanceSpin;
	QDoubleSpinBox* m_minEdgeLengthSpin;
	QDoubleSpinBox* m_maxCornerDistanceSpin;
	QCheckBox* m_extendEdgesCheck;
	QCheckBox* m_hidePointCloudsCheck;
	QCheckBox* m_hidePlanesCheck;
	QCheckBox* m_trimBothCheck;
	QCheckBox* m_trimAllCheck;
	QPushButton* m_computeButton;
	QPushButton* m_updateCornersButton;
	QPushButton* m_pickPairButton;
	QPushButton* m_pickTrimButton;
	QPushButton* m_closeCornerButton;
	QPushButton* m_undoButton;
	QPushButton* m_redoButton;
	QTableWidget* m_table;
	QLabel* m_statusLabel;
};
