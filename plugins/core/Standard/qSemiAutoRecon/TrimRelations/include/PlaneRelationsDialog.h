#pragma once

#include "RelationEngine.h"

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <vector>

class QCheckBox;
class QCloseEvent;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QResizeEvent;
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

	//! B26: never lets the status text drive the dialog's width -- the label's own horizontal
	//! size policy is Ignored, and the displayed text is elided (QFontMetrics::elidedText(),
	//! ElideMiddle -- entity names sharing a long common prefix usually differ near the end,
	//! e.g. "Wall_North_Segment_..._A" vs "..._B") to whatever width the label currently has.
	//! The full, unelided message is always still available: as the widget's tooltip, and
	//! (R12c) via the CC console log for every handlungsrelevante message. Re-elided on resize
	//! (see resizeEvent()) since the label's available width can change afterwards.
	void setStatusMessage(const QString& message);
	//! Reads the parameter fields (defaults per projectPlan.md Abschnitt 4/R5).
	RelationParams relationParams() const;
	void setRelationRows(const std::vector<RelationTableRow>& rows);

	//! R9/R10b: reflects the interactive mode's actual state in the button's text/style. Driven
	//! externally by qPlaneRelations (not a checkable button -- see the two-stage ESC-like
	//! click semantics in qPlaneRelations::onPickTrimButtonClicked()).
	void setPickTrimActive(bool active);
	//! R10b: state of the "Trim both" checkbox (default checked) -- read at gesture-resolve
	//! time, like relationParams().
	bool trimBothSides() const;

	//! R11b (B16): same idea as setPickTrimActive(), for the "Close Corner" button.
	void setCloseCornerActive(bool active);
	//! R11b: state of the "Trim all" checkbox (default checked) -- read at Close Corner's
	//! third-click resolve time, like trimBothSides().
	bool trimAllSurfaces() const;

	//! R16 (Bohrungsmarker): same two-stage-click active/inactive text toggle as
	//! setPickTrimActive()/setCloseCornerActive(), for the "Mark Hole" button (a ONE-click
	//! gesture though -- see qPlaneRelations::handleMarkHolePick() -- so there is no anchor stage
	//! for this one, just mode-active/mode-inactive).
	void setMarkHoleActive(bool active);
	//! R16: reads the "Hole diameter" spinbox, in METERS (project's native unit) -- the spinbox
	//! itself displays millimeters (P10 spec), converted at exactly this one call site via
	//! DxfUnits::millimetersToMeters() (the isolated R16/R19 conversion point).
	double holeDiameterMeters() const;

	//! R9e: forces the checkbox back to unchecked without emitting hidePointCloudsToggled
	//! (used when qPlaneRelations restores cloud visibility on its own, e.g. mode teardown).
	void setHidePointCloudsChecked(bool checked);

	//! R9g: forces the "Hide planes" checkbox back to unchecked without emitting
	//! hidePlanesToggled (used when qPlaneRelations restores plane visibility on its own,
	//! e.g. dialog close).
	void setHidePlanesChecked(bool checked);

	//! R11a (B15): enables/disables both the "Undo" button and the Ctrl+Z shortcut's effect
	//! (the shortcut slot itself checks this rather than disabling the QShortcut).
	void setUndoEnabled(bool enabled);

	//! R11h (B23): same idea as setUndoEnabled(), for "Redo"/Ctrl+Y.
	void setRedoEnabled(bool enabled);

	//! R13: state of the "Include facet outlines" checkbox (default checked) -- read on demand
	//! at export time, same on-demand pattern as trimBothSides()/trimAllSurfaces().
	bool includeFacetOutlines() const;
	//! R13: state of the "Export CSV companion" checkbox (default checked).
	bool exportCsvCompanion() const;

	//! S0: applies PluginConfig::trimRelationsDefaults() to every control it has a recognized key
	//! for (unrecognized/absent keys left untouched -- PluginConfig has already warned about/
	//! dropped unrecognized keys before this is ever called). Called once per
	//! qSemiAutoReconPlugin::doAction() activation (every plugin open), no preset dropdown on this
	//! tab (task spec point 2: presets are Reiter-1-only).
	void applyConfigDefaults(const QVariantMap& values);

	//! S1: reads the "Snap tolerance [deg]" spinbox -- the single +/- tolerance value (Johannes,
	//! 2026-07-13/2026-07-19: one value, no separate lot/waagerecht bounds in the UI) that
	//! PlaneRegularizer::computeProposals() gates every horizontal/vertical/azimuth-family
	//! decision on. Read on demand, like relationParams() -- never cached.
	double snapToleranceDeg() const;

	//! S2: same two-stage active/inactive text toggle as setPickTrimActive() et al., for the
	//! "Define frame..." button.
	void setDefineFrameActive(bool active);
	//! S2: repopulates the "Active frame:" combo from scratch -- `names` is every working frame
	//! currently found in the project (qPlaneRelations::refreshWorkingFrameCombo()), in DB-tree
	//! child order; `activeName` (empty == none) is selected if present, else "(None -- project
	//! coordinates)" is selected and qPlaneRelations is told so via the RETURN value (the caller
	//! reads selectedWorkingFrameName() right back if it needs to know the effective selection).
	//! Blocked via QSignalBlocker (same convention as setHidePointCloudsChecked() et al.) -- this
	//! is qPlaneRelations pushing state, never a user action, so activeWorkingFrameChanged() must
	//! not fire.
	void setWorkingFrameNames(const QStringList& names, const QString& activeName);
	//! S2: the combo's current selection, or an empty string for "(None -- project coordinates)".
	QString selectedWorkingFrameName() const;

signals:
	void computeRequested();
	//! R9h: "Update Corners" button clicked.
	void updateCornersRequested();
	//! S1: "Regularize planes..." button clicked (Automatic group, next to Compute Relations/
	//! Update Corners per Johannes' 2026-07-19 button-placement decision). A single click always
	//! starts the two-stage analyze-then-report flow -- unlike Pick & Trim/Close Corner/Mark Hole
	//! this is not an interactive viewport gesture with its own active/inactive state, so there is
	//! no companion setXActive() toggle here.
	void regularizePlanesRequested();
	//! R9/R10b: emitted on every click of the "Pick & Trim" button, regardless of current
	//! state -- qPlaneRelations decides whether this starts the mode, cancels the current
	//! gesture, or exits the mode entirely (two-stage semantics, see AGENTS.md T17). R12a: no
	//! shortcut bound to this (Space, formerly Pick Pair's, was removed ersatzlos -- two
	//! equally-weighted modes make a single toggle ambiguous).
	void pickTrimButtonClicked();
	//! R11b (B16): same two-stage-click semantics, for "Close Corner" (three clicks).
	void closeCornerButtonClicked();
	//! R16 (Bohrungsmarker): "Mark Hole" button clicked, regardless of current state --
	//! qPlaneRelations decides whether this starts the mode or exits it (same two-stage-toggle
	//! convention as pickTrimButtonClicked()/closeCornerButtonClicked(), but the mode itself is a
	//! ONE-click gesture, not two/three).
	void markHoleButtonClicked();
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
	//! R13: "Export DXF..." button clicked. qPlaneRelations reads includeFacetOutlines()/
	//! exportCsvCompanion() and opens its own QFileDialog::getSaveFileName() (same
	//! button-click-is-just-a-trigger convention as computeRequested() etc. -- the dialog owns
	//! widget state, the plugin owns file I/O and DB-tree gathering).
	void exportDxfRequested();
	//! S2: "Define frame..." button clicked, regardless of current state -- qPlaneRelations
	//! decides whether this starts the gesture, cancels the current pick, or exits the mode
	//! (same two-stage-toggle convention as pickTrimButtonClicked() et al.).
	void defineFrameButtonClicked();
	//! S2: "Delete frame" button clicked -- deletes whichever frame is currently selected in the
	//! combo (a no-op if "(None)" is selected, see qPlaneRelations::onDeleteFrameRequested()).
	void deleteFrameRequested();
	//! S2: the "Active frame:" combo's selection was changed BY THE USER (not by
	//! setWorkingFrameNames(), which is blocked -- see that method's doc comment). Carries the
	//! new selection's name (empty == "(None)") so qPlaneRelations doesn't need a second query.
	void activeWorkingFrameChanged(const QString& name);

protected:
	//! R9: the dialog may be closed while the interactive mode is active -- make sure the
	//! mode gets torn down (no dangling GL-window signal connections / overlay entities).
	void closeEvent(QCloseEvent* event) override;
	//! R9f/B5 mitigation: re-asserts window activation one event-loop turn after becoming
	//! visible, so the OS-level activation (M2: triggered by show()/activateWindow() on the
	//! OUTER SemiAutoReconDialog now, see qSemiAutoReconPlugin.cpp::doAction()) has actually
	//! completed before the user's next physical click -- see PlaneRelationsDialog.cpp's
	//! showEvent() for the other half of this fix.
	void showEvent(QShowEvent* event) override;
	//! B26: the status label's available width changes with the dialog's own width (e.g. the
	//! user manually widening it, or the Results table toggle changing the natural size) --
	//! re-elide `m_fullStatusMessage` against the label's new width so it never silently reverts
	//! to an un-elided (width-driving) state.
	void resizeEvent(QResizeEvent* event) override;

private slots:
	//! R11a/V27: application-wide Ctrl+Z (confirmed unused elsewhere in qCC/libs, see
	//! session-handoff.md V27 -- free to bind, no shortcut collision to avoid). Guards against
	//! firing while a spinbox/table/line-edit has keyboard focus; additionally checks
	//! m_undoButton->isEnabled() (set via setUndoEnabled()) so the shortcut and the button
	//! always agree on whether Undo is currently possible.
	void onUndoShortcutActivated();
	//! R11h/V36: application-wide Ctrl+Y (confirmed unused elsewhere in qCC/libs, same check as
	//! V27 for Ctrl+Z -- free to bind). Same focus/visibility guards as
	//! onUndoShortcutActivated(); checks m_redoButton->isEnabled() (set via setRedoEnabled()).
	void onRedoShortcutActivated();
	//! U1: opens (creating once, lazily) the on-demand "Show relations..." window that now
	//! hosts m_table -- replaces the former in-place collapsible-results mechanism (R12b).
	void onShowRelationsClicked();
	//! S2: the combo's currentIndexChanged -- re-emits activeWorkingFrameChanged() with the
	//! resolved name (empty for "(None)"). Not connected while setWorkingFrameNames() repopulates
	//! the combo (QSignalBlocker there).
	void onWorkingFrameComboChanged();

private:
	//! B26: elides `m_fullStatusMessage` to m_statusLabel's CURRENT width and applies it (text +
	//! tooltip). Called from setStatusMessage() (new message) and resizeEvent() (same message,
	//! new width).
	void updateStatusLabelDisplay();
	//! U1: creates (once, lazily) the on-demand "Show relations..." window and reparents
	//! m_table into it -- see this class' header doc comment above m_relationsTableWindow for
	//! the full rationale.
	void ensureRelationsTableWindow();

	QDoubleSpinBox* m_proximityGateSpin;
	QDoubleSpinBox* m_parallelAngleSpin;
	QDoubleSpinBox* m_coplanarDistanceSpin;
	QDoubleSpinBox* m_minEdgeLengthSpin;
	QDoubleSpinBox* m_maxCornerDistanceSpin;
	//! S1: "Snap tolerance [deg]" -- see snapToleranceDeg().
	QDoubleSpinBox* m_snapToleranceSpin;
	QCheckBox* m_extendEdgesCheck;
	QCheckBox* m_hidePointCloudsCheck;
	QCheckBox* m_hidePlanesCheck;
	QCheckBox* m_trimBothCheck;
	QCheckBox* m_trimAllCheck;
	QCheckBox* m_includeFacetOutlinesCheck;
	QCheckBox* m_exportCsvCompanionCheck;
	QPushButton* m_computeButton;
	QPushButton* m_updateCornersButton;
	//! S1: "Regularize planes..." -- see regularizePlanesRequested().
	QPushButton* m_regularizeButton;
	QPushButton* m_pickTrimButton;
	QPushButton* m_closeCornerButton;
	//! R16: "Mark Hole" -- third exclusive interactive mode, alongside Pick & Trim/Close Corner.
	QPushButton* m_markHoleButton;
	//! R16: "Hole diameter" spinbox, displayed in mm (P10 spec) -- see holeDiameterMeters() for
	//! the mm->m conversion at read time.
	QDoubleSpinBox* m_holeDiameterSpin;
	QPushButton* m_undoButton;
	QPushButton* m_redoButton;
	QPushButton* m_exportDxfButton;
	QPushButton* m_showRelationsButton;
	//! S2 (Working frame group): "Active frame:" combo -- index 0 is always
	//! "(None -- project coordinates)" (not user-deletable, see m_deleteFrameButton), every
	//! further entry one working frame found in the project (see setWorkingFrameNames()).
	QComboBox* m_workingFrameCombo;
	//! S2: "Define frame... (Esc)" -- starts the floor/wall(/origin) pick gesture.
	QPushButton* m_defineFrameButton;
	//! S2: "Delete frame" -- removes the combo's current selection from the project (no-op on
	//! "(None)").
	QPushButton* m_deleteFrameButton;
	//! U1: on-demand, non-modal window (QDialog(this, Qt::Tool), T18 pattern) that hosts m_table
	//! once opened -- lazily created on first click of m_showRelationsButton (nullptr until
	//! then), kept alive (hidden, not deleted) afterwards for the rest of the session so its
	//! user-resized size is remembered across repeated show()/hide() cycles of this SAME
	//! instance. Resizable and closes automatically when this dialog closes (see closeEvent()).
	QDialog* m_relationsTableWindow;
	QTableWidget* m_table;
	QLabel* m_statusLabel;
	//! B26: the last message passed to setStatusMessage(), UNELIDED -- what the tooltip shows,
	//! and what resizeEvent() re-elides against the label's new width.
	QString m_fullStatusMessage;
};
