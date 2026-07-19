#pragma once

// E1c (P09): the "Evaluation" tab's UI widget -- same pattern as SeededPlaneDialog/
// PlaneRelationsDialog (a QDialog built for embedding into SemiAutoReconDialog's QTabWidget, never
// shown top-level). Deliberately minimal per projectPlan.md "Evaluation-Reiter: fachlicher
// Rahmen": no general distance-configuration UI, no interaction mode (no picking/gestures) -- just
// a "Max distance" parameter, a "Compute distances" button, a per-facet metrics table, a "Warn if
// RMS >" threshold with row highlighting, and a CSV export button. The facet source is always the
// CURRENT DB selection at click time -- there is no separate facet list to manage.

#include <QDialog>
#include <QString>
#include <QVariantMap>

#include <cstddef>
#include <vector>

class QCloseEvent;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QResizeEvent;
class QTableWidget;

//! Presentation-only row for the metrics table (one row per facet from a "Compute distances" run).
struct EvaluationTableRow
{
	QString name;
	//! Facet UID (P09: exported as a CSV column, not shown as its own table column -- the facet
	//! name is enough for on-screen orientation, same convention as PlaneRelationsDialog's table).
	unsigned facetUid = 0;
	std::size_t pointCount = 0;
	double rms = 0.0;
	double mean = 0.0;
	double maxAbsolute = 0.0;
};

class EvaluationDialog : public QDialog
{
	Q_OBJECT

public:
	explicit EvaluationDialog(QWidget* parent = nullptr);

	//! Reads the "Max distance" spinbox (meters, default 0.05 per P09).
	double maxDistance() const;

	//! Reads the "Warn if RMS >" spinbox (default 0.01 per P09).
	double warnRmsThreshold() const;

	//! Replaces the table contents. Rows whose rms exceeds warnRmsThreshold() are highlighted
	//! (P09: "Zeilen darueber werden eingefaerbt").
	void setTableRows(const std::vector<EvaluationTableRow>& rows);

	//! Same elided-status-label convention as PlaneRelationsDialog::setStatusMessage() (B26) --
	//! full message as tooltip + CC console (caller's job), elided text in the label itself.
	void setStatusMessage(const QString& message);

	//! Current table contents, for CSV export (P09: same columns as the table plus facet UID).
	const std::vector<EvaluationTableRow>& tableRows() const { return m_rows; }

	//! S0: applies PluginConfig::evaluationDefaults() to every control it has a recognized key
	//! for (unrecognized/absent keys left untouched). Called once per
	//! qSemiAutoReconPlugin::doAction() activation (every plugin open), no preset dropdown on this
	//! tab (task spec point 2: presets are Reiter-1-only).
	void applyConfigDefaults(const QVariantMap& values);

signals:
	//! "Compute distances" button clicked.
	void computeRequested();
	//! "Export CSV" button clicked.
	void exportCsvRequested();

protected:
	void resizeEvent(QResizeEvent* event) override;
	//! U1: closes the on-demand metrics-table window (if it was ever opened) together with this
	//! dialog -- same pattern/rationale as SeededPlaneDialog/PlaneRelationsDialog's closeEvent().
	void closeEvent(QCloseEvent* event) override;

private:
	void updateStatusLabelDisplay();
	//! Re-applies warn-threshold highlighting to the current rows (called after either the table
	//! or the threshold spinbox changes).
	void refreshWarnHighlighting();
	//! U1: creates (once, lazily) the on-demand "Show metrics..." window and reparents m_table
	//! into it -- see this class' header doc comment above m_metricsTableWindow.
	void ensureMetricsTableWindow();
	void onShowMetricsTableClicked();

	QDoubleSpinBox* m_maxDistanceSpin;
	QDoubleSpinBox* m_warnRmsSpin;
	QPushButton* m_computeButton;
	QPushButton* m_exportCsvButton;
	QPushButton* m_showMetricsTableButton;
	//! U1: on-demand, non-modal window (QDialog(this, Qt::Tool), T18 pattern) that hosts m_table
	//! once opened -- lazily created on first click of m_showMetricsTableButton (nullptr until
	//! then), kept alive (hidden, not deleted) afterwards for the rest of the session so its
	//! user-resized size is remembered across repeated show()/hide() cycles of this SAME
	//! instance. Resizable and closes automatically when this dialog closes.
	QDialog* m_metricsTableWindow;
	QTableWidget* m_table;
	QLabel* m_statusLabel;
	QString m_fullStatusMessage;
	std::vector<EvaluationTableRow> m_rows;
};
