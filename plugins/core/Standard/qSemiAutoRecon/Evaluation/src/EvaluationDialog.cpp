#include "../include/EvaluationDialog.h"

#include <QAbstractItemView>
#include <QCloseEvent>
#include <QColor>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace
{
	enum Column
	{
		ColumnName = 0,
		ColumnPointCount,
		ColumnRms,
		ColumnMean,
		ColumnMax,
		ColumnCount
	};

	//! Same content-appropriate-width convention as PlaneRelationsDialog's makeToleranceSpinBox().
	QDoubleSpinBox* makeDistanceSpinBox(QWidget* parent, double defaultValue)
	{
		QDoubleSpinBox* spin = new QDoubleSpinBox(parent);
		spin->setDecimals(4);
		spin->setRange(0.0, 1000.0);
		spin->setSingleStep(0.01);
		spin->setValue(defaultValue);
		spin->setMaximumWidth(90);
		return spin;
	}
}

EvaluationDialog::EvaluationDialog(QWidget* parent)
	// Same non-modal tool-dialog pattern as SeededPlaneDialog/PlaneRelationsDialog (AGENTS.md
	// T18): QDialog(parent, Qt::Tool). Embedded into SemiAutoReconDialog's QTabWidget, never
	// shown top-level -- see EvaluationController::activateForEmbedding().
	: QDialog(parent, Qt::Tool)
	, m_maxDistanceSpin(makeDistanceSpinBox(this, 0.05))
	, m_warnRmsSpin(makeDistanceSpinBox(this, 0.01))
	, m_computeButton(new QPushButton(tr("Compute distances"), this))
	// E2: precise the SASR_Deviation SF's per-point meaning now that overlapping facet scopes
	// aggregate to the nearest one (min-|d| rule, see EvaluationEngine::shouldReplaceDeviation())
	// instead of "whichever facet was written last".
	, m_exportCsvButton(new QPushButton(tr("Export CSV..."), this))
	, m_showMetricsTableButton(new QPushButton(tr("Show metrics..."), this))
	, m_metricsTableWindow(nullptr)
	, m_table(new QTableWidget(this))
	, m_statusLabel(new QLabel(this))
{
	setWindowTitle(tr("Evaluation"));

	// E2: the written scalar field is the SIGNED distance to the NEAREST selected facet, not to
	// "the last facet processed" -- relevant wherever two selected facets' scopes overlap (e.g. an
	// interior corner). Precised here (P17) since this button is the only user-facing surface that
	// names the SF's per-point semantics; the table columns below remain per-facet (each facet's
	// own full scope, unaffected by this aggregation -- see projectPlan.md "Evaluation-Reiter:
	// fachlicher Rahmen").
	m_computeButton->setToolTip(
		tr("Writes the SASR_Deviation scalar field: signed distance to the nearest selected facet "
		   "(if a point falls inside more than one selected facet's scope, the value shown is the "
		   "one with the smallest absolute distance)."));

	QGroupBox* paramGroup = new QGroupBox(tr("Parameters"), this);
	QFormLayout* paramLayout = new QFormLayout(paramGroup);
	paramLayout->addRow(tr("Max distance"), m_maxDistanceSpin);
	paramLayout->addRow(tr("Warn if RMS >"), m_warnRmsSpin);

	QHBoxLayout* buttonLayout = new QHBoxLayout();
	buttonLayout->addWidget(m_computeButton);
	buttonLayout->addWidget(m_exportCsvButton);
	// P09: CSV export needs a computed table first -- disabled until setTableRows() has
	// something to export (re-enabled there).
	m_exportCsvButton->setEnabled(false);

	m_table->setColumnCount(ColumnCount);
	m_table->setHorizontalHeaderLabels({ tr("Name"), tr("Point count"), tr("RMS"), tr("Mean"), tr("Max") });
	m_table->horizontalHeader()->setStretchLastSection(true);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	// B38 (U1-Nachbefund): child of `this` without a layout slot until ensureMetricsTableWindow()
	// reparents it -- Qt paints unmanaged children at (0,0) ("ghost" widget in the tab's top-left
	// corner). Explicitly hidden here; shown again right after the reparenting.
	m_table->hide();

	// Same "never let the status label drive the dialog's width" convention as
	// PlaneRelationsDialog (B26).
	m_statusLabel->setSizePolicy(QSizePolicy::Ignored, m_statusLabel->sizePolicy().verticalPolicy());

	// U1: m_table is constructed above (still parented to `this` for now, member-initializer
	// list) but not added to `mainLayout` below -- it's reparented into m_metricsTableWindow the
	// first time ensureMetricsTableWindow() runs (lazily, on the button click below).

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(paramGroup);
	mainLayout->addLayout(buttonLayout);
	mainLayout->addWidget(m_showMetricsTableButton);
	mainLayout->addWidget(m_statusLabel);
	// U1: this dialog's own size no longer follows the (now-removed) metrics table -- fixes it
	// to whatever the remaining controls/buttons need (P14 point 2, same SetFixedSize approach
	// as the other two tabs).
	mainLayout->setSizeConstraint(QLayout::SetFixedSize);

	connect(m_computeButton, &QPushButton::clicked, this, &EvaluationDialog::computeRequested);
	connect(m_exportCsvButton, &QPushButton::clicked, this, &EvaluationDialog::exportCsvRequested);
	connect(m_showMetricsTableButton, &QPushButton::clicked, this, &EvaluationDialog::onShowMetricsTableClicked);
	// P09: the warn threshold is re-read live (no separate "apply" step) -- changing it
	// re-highlights the CURRENT table immediately, same on-demand-read spirit as
	// PlaneRelationsDialog's trimBothSides()/trimAllSurfaces() but for a value that visibly
	// affects already-displayed rows.
	connect(m_warnRmsSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) {
		refreshWarnHighlighting();
	});

	setStatusMessage(tr("No results yet -- select facets and click Compute distances."));
}

double EvaluationDialog::maxDistance() const
{
	return m_maxDistanceSpin->value();
}

double EvaluationDialog::warnRmsThreshold() const
{
	return m_warnRmsSpin->value();
}

void EvaluationDialog::applyConfigDefaults(const QVariantMap& values)
{
	if (values.contains(QStringLiteral("maxDistance")))
	{
		m_maxDistanceSpin->setValue(values.value(QStringLiteral("maxDistance")).toDouble());
	}
	if (values.contains(QStringLiteral("warnRmsThreshold")))
	{
		// Setting this re-triggers refreshWarnHighlighting() via the existing valueChanged
		// connection (harmless/desired here -- it just re-applies highlighting to whatever rows are
		// currently in the table, which is empty on a fresh dialog open anyway).
		m_warnRmsSpin->setValue(values.value(QStringLiteral("warnRmsThreshold")).toDouble());
	}
}

void EvaluationDialog::setTableRows(const std::vector<EvaluationTableRow>& rows)
{
	m_rows = rows;

	m_table->setRowCount(static_cast<int>(rows.size()));
	for (int row = 0; row < static_cast<int>(rows.size()); ++row)
	{
		const EvaluationTableRow& data = rows[static_cast<std::size_t>(row)];
		m_table->setItem(row, ColumnName, new QTableWidgetItem(data.name));
		m_table->setItem(row, ColumnPointCount, new QTableWidgetItem(QString::number(data.pointCount)));
		m_table->setItem(row, ColumnRms, new QTableWidgetItem(QString::number(data.rms, 'f', 4)));
		m_table->setItem(row, ColumnMean, new QTableWidgetItem(QString::number(data.mean, 'f', 4)));
		m_table->setItem(row, ColumnMax, new QTableWidgetItem(QString::number(data.maxAbsolute, 'f', 4)));
	}

	m_exportCsvButton->setEnabled(!rows.empty());
	refreshWarnHighlighting();
}

void EvaluationDialog::refreshWarnHighlighting()
{
	const double threshold = warnRmsThreshold();
	// Qt-standard background highlight (P09: "Qt-Standard, z. B. Hintergrund") -- no custom color
	// scale UI, just a single warn color applied per-row.
	const QColor warnColor(255, 205, 205);
	const QColor normalColor = m_table->palette().color(QPalette::Base);

	for (int row = 0; row < m_table->rowCount(); ++row)
	{
		if (row >= static_cast<int>(m_rows.size()))
		{
			continue;
		}
		const bool warn = m_rows[static_cast<std::size_t>(row)].rms > threshold;
		const QColor background = warn ? warnColor : normalColor;
		for (int col = 0; col < ColumnCount; ++col)
		{
			if (QTableWidgetItem* item = m_table->item(row, col))
			{
				item->setBackground(background);
			}
		}
	}
}

void EvaluationDialog::setStatusMessage(const QString& message)
{
	m_fullStatusMessage = message;
	updateStatusLabelDisplay();
}

void EvaluationDialog::updateStatusLabelDisplay()
{
	const QFontMetrics metrics(m_statusLabel->font());
	const QString elided = metrics.elidedText(m_fullStatusMessage, Qt::ElideMiddle, m_statusLabel->width());
	m_statusLabel->setText(elided);
	m_statusLabel->setToolTip(m_fullStatusMessage);
}

void EvaluationDialog::resizeEvent(QResizeEvent* event)
{
	QDialog::resizeEvent(event);
	updateStatusLabelDisplay();
}

void EvaluationDialog::closeEvent(QCloseEvent* event)
{
	if (m_metricsTableWindow)
	{
		// U1: demand window closes together with this dialog (P14 point 1), same explicit-
		// close() precedent as SeededPlaneDialog/PlaneRelationsDialog.
		m_metricsTableWindow->close();
	}

	QDialog::closeEvent(event);
}

void EvaluationDialog::ensureMetricsTableWindow()
{
	if (m_metricsTableWindow)
	{
		return;
	}

	// T18 pattern (AGENTS.md): non-modal tool window, QDialog(parent, Qt::Tool). Parented to
	// `this` so it closes together with this dialog (see closeEvent() above, same V60b-precedent
	// rationale as the other two tabs' demand windows).
	m_metricsTableWindow = new QDialog(this, Qt::Tool);
	m_metricsTableWindow->setWindowTitle(tr("Evaluation Metrics"));
	m_metricsTableWindow->setAttribute(Qt::WA_DeleteOnClose, false);

	// U1: reparenting only (V60b precedent) -- m_table's existing content-setting API
	// (setTableRows()/refreshWarnHighlighting()) is completely unaffected.
	auto* windowLayout = new QVBoxLayout(m_metricsTableWindow);
	windowLayout->addWidget(m_table);
	// B38: undo the constructor's anti-ghost hide() -- an explicitly hidden widget stays hidden
	// across reparenting even once its new parent window shows.
	m_table->show();

	// Resizable and remembers its size for the session (P14 point 1) -- same "kept alive for
	// the instance's lifetime" reasoning as the other two tabs' demand windows.
	m_metricsTableWindow->resize(640, 320);
}

void EvaluationDialog::onShowMetricsTableClicked()
{
	ensureMetricsTableWindow();
	m_metricsTableWindow->show();
	m_metricsTableWindow->raise();
	m_metricsTableWindow->activateWindow();
}
