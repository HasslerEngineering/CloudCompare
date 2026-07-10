#include "../include/PlaneRelationsDialog.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
	enum Column
	{
		ColumnA = 0,
		ColumnB,
		ColumnType,
		ColumnAngle,
		ColumnDistance,
		ColumnEdgeLength,
		ColumnOrthogonal,
		ColumnCount
	};

	QString typeToString(RelationType type)
	{
		switch (type)
		{
		case RelationType::Coplanar:
			return QObject::tr("Coplanar");
		case RelationType::Parallel:
			return QObject::tr("Parallel");
		case RelationType::Intersecting:
		default:
			return QObject::tr("Intersecting");
		}
	}

	QDoubleSpinBox* makeToleranceSpinBox(QWidget* parent, double defaultValue, double maxValue)
	{
		QDoubleSpinBox* spin = new QDoubleSpinBox(parent);
		spin->setDecimals(4);
		spin->setRange(0.0, maxValue);
		spin->setSingleStep(0.01);
		spin->setValue(defaultValue);
		// R12b: content-appropriate width -- these never need to show more than a handful of
		// digits, so there's no reason for them to stretch with the rest of the (now narrow)
		// tool panel.
		spin->setMaximumWidth(90);
		return spin;
	}
}

PlaneRelationsDialog::PlaneRelationsDialog(QWidget* parent)
	// Non-modal tool dialog with a main-window parent: QDialog(parent, Qt::Tool), not a
	// plain QDialog(parent) -- see AGENTS.md T18 (plain QDialog can end up hidden behind
	// the main window on synchronous DB/redraw updates).
	: QDialog(parent, Qt::Tool)
	, m_proximityGateSpin(makeToleranceSpinBox(this, 0.05, 100.0))
	, m_parallelAngleSpin(makeToleranceSpinBox(this, 2.0, 90.0))
	, m_coplanarDistanceSpin(makeToleranceSpinBox(this, 0.02, 100.0))
	, m_minEdgeLengthSpin(makeToleranceSpinBox(this, 0.01, 100.0))
	, m_maxCornerDistanceSpin(makeToleranceSpinBox(this, 1.0, 1000.0))
	, m_extendEdgesCheck(new QCheckBox(tr("Extend edges to corners"), this))
	, m_hidePointCloudsCheck(new QCheckBox(tr("Hide point clouds"), this))
	, m_hidePlanesCheck(new QCheckBox(tr("Hide planes"), this))
	, m_trimBothCheck(new QCheckBox(tr("Trim both"), this))
	, m_trimAllCheck(new QCheckBox(tr("Trim all"), this))
	, m_includeFacetOutlinesCheck(new QCheckBox(tr("Include facet outlines"), this))
	, m_exportCsvCompanionCheck(new QCheckBox(tr("Export CSV companion"), this))
	, m_computeButton(new QPushButton(tr("Compute Relations"), this))
	, m_updateCornersButton(new QPushButton(tr("Update Corners"), this))
	, m_pickTrimButton(new QPushButton(tr("Pick & Trim (Esc)"), this))
	, m_closeCornerButton(new QPushButton(tr("Close Corner (Esc)"), this))
	, m_undoButton(new QPushButton(tr("Undo (Ctrl+Z)"), this))
	, m_redoButton(new QPushButton(tr("Redo (Ctrl+Y)"), this))
	, m_exportDxfButton(new QPushButton(tr("Export DXF..."), this))
	, m_resultsToggleButton(new QToolButton(this))
	, m_table(new QTableWidget(this))
	, m_statusLabel(new QLabel(this))
{
	setWindowTitle(tr("Plane Relations"));
	m_extendEdgesCheck->setChecked(true);
	// R10b: "Trim both" default ON per projectPlan.md R10-Vorentscheidungen.
	m_trimBothCheck->setChecked(true);
	// R11b: "Trim all" default ON, same rationale as "Trim both".
	m_trimAllCheck->setChecked(true);
	// R11f/V32 (B20): deliberately NO `toggled` connection on m_trimBothCheck/m_trimAllCheck --
	// both are read on demand at gesture-resolve time only (trimBothSides()/trimAllSurfaces()),
	// never cached. Toggling either mid-gesture is therefore always safe: it changes nothing
	// about the in-progress anchor/highlight/overlay state, only which value gets read once the
	// gesture resolves. (B20's crash report -- toggle "Trim both" between the two Pick & Trim
	// clicks -- is NOT reproducible via this checkbox's own signal path; see qPlaneRelations.cpp's
	// isEntityAlive() for the defensive fix that was added regardless.)
	// R11a: nothing to undo yet when the dialog first opens.
	m_undoButton->setEnabled(false);
	// R11h: nothing to redo yet either.
	m_redoButton->setEnabled(false);
	// R13: both default ON (spec) -- most exports want the full wireframe + the CSV data basis.
	m_includeFacetOutlinesCheck->setChecked(true);
	m_exportCsvCompanionCheck->setChecked(true);

	// R12b: four groups (design decision, projectPlan.md) -- pure regrouping of the exact same
	// widgets/signals built above, no behavioural change.
	QGroupBox* interactiveGroup = new QGroupBox(tr("Interactive"), this);
	QGridLayout* interactiveLayout = new QGridLayout(interactiveGroup);
	interactiveLayout->addWidget(m_pickTrimButton, 0, 0);
	interactiveLayout->addWidget(m_trimBothCheck, 0, 1);
	interactiveLayout->addWidget(m_closeCornerButton, 1, 0);
	interactiveLayout->addWidget(m_trimAllCheck, 1, 1);

	QGroupBox* displayGroup = new QGroupBox(tr("Display"), this);
	QVBoxLayout* displayLayout = new QVBoxLayout(displayGroup);
	displayLayout->addWidget(m_hidePlanesCheck);
	displayLayout->addWidget(m_hidePointCloudsCheck);

	QGroupBox* historyGroup = new QGroupBox(tr("History"), this);
	QHBoxLayout* historyLayout = new QHBoxLayout(historyGroup);
	historyLayout->addWidget(m_undoButton);
	historyLayout->addWidget(m_redoButton);

	QGroupBox* automationGroup = new QGroupBox(tr("Automatic"), this);
	QVBoxLayout* automationLayout = new QVBoxLayout(automationGroup);
	QFormLayout* paramLayout = new QFormLayout();
	paramLayout->addRow(tr("Proximity gate"), m_proximityGateSpin);
	paramLayout->addRow(tr("Parallel angle tolerance [deg]"), m_parallelAngleSpin);
	paramLayout->addRow(tr("Coplanar distance tolerance"), m_coplanarDistanceSpin);
	paramLayout->addRow(tr("Min. edge length"), m_minEdgeLengthSpin);
	paramLayout->addRow(tr("Max. corner distance"), m_maxCornerDistanceSpin);
	paramLayout->addRow(QString(), m_extendEdgesCheck);
	automationLayout->addLayout(paramLayout);
	QHBoxLayout* automationButtonLayout = new QHBoxLayout();
	automationButtonLayout->addWidget(m_updateCornersButton);
	automationButtonLayout->addWidget(m_computeButton);
	automationLayout->addLayout(automationButtonLayout);

	// R13: fifth group, same QGroupBox style as R12b's four -- CAD-/DXF-Export.
	QGroupBox* exportGroup = new QGroupBox(tr("Export"), this);
	QVBoxLayout* exportLayout = new QVBoxLayout(exportGroup);
	exportLayout->addWidget(m_includeFacetOutlinesCheck);
	exportLayout->addWidget(m_exportCsvCompanionCheck);
	exportLayout->addWidget(m_exportDxfButton);

	m_table->setColumnCount(ColumnCount);
	m_table->setHorizontalHeaderLabels({ tr("A"), tr("B"), tr("Type"), tr("Angle [deg]"),
	                                    tr("Distance"), tr("Edge Length"), tr("Orthogonal") });
	m_table->horizontalHeader()->setStretchLastSection(true);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);

	// R12b: same collapsible mechanism as SeededPlaneDialog's "Debug Details" toggle
	// (m_detailsToggleButton/m_detailsWidget in SeededPlaneDialog.cpp) -- checkable QToolButton,
	// arrow indicates state, toggled -> setResultsExpanded(). Default collapsed (set at the end
	// of this constructor, once every widget below it exists).
	m_resultsToggleButton->setText(tr("Results"));
	m_resultsToggleButton->setCheckable(true);
	m_resultsToggleButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	m_resultsToggleButton->setArrowType(Qt::RightArrow);

	// B26: the status label must NEVER drive the dialog's width -- standard Qt pattern for a
	// label that should shrink with its layout instead of demanding room for its longest-ever
	// text (Ignored keeps its sizeHint out of the layout's width calculation entirely; the
	// vertical policy is left at the label's own default). setStatusMessage()/resizeEvent()
	// elide the actual text to whatever width this leaves it.
	m_statusLabel->setSizePolicy(QSizePolicy::Ignored, m_statusLabel->sizePolicy().verticalPolicy());

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(interactiveGroup);
	mainLayout->addWidget(displayGroup);
	mainLayout->addWidget(historyGroup);
	mainLayout->addWidget(automationGroup);
	mainLayout->addWidget(exportGroup);
	mainLayout->addWidget(m_resultsToggleButton);
	mainLayout->addWidget(m_table);
	mainLayout->addWidget(m_statusLabel);

	connect(m_computeButton, &QPushButton::clicked, this, &PlaneRelationsDialog::computeRequested);
	connect(m_updateCornersButton, &QPushButton::clicked, this, &PlaneRelationsDialog::updateCornersRequested);
	connect(m_pickTrimButton, &QPushButton::clicked, this, &PlaneRelationsDialog::pickTrimButtonClicked);
	connect(m_closeCornerButton, &QPushButton::clicked, this, &PlaneRelationsDialog::closeCornerButtonClicked);
	connect(m_hidePointCloudsCheck, &QCheckBox::toggled, this, &PlaneRelationsDialog::hidePointCloudsToggled);
	connect(m_hidePlanesCheck, &QCheckBox::toggled, this, &PlaneRelationsDialog::hidePlanesToggled);
	connect(m_undoButton, &QPushButton::clicked, this, &PlaneRelationsDialog::undoRequested);
	connect(m_redoButton, &QPushButton::clicked, this, &PlaneRelationsDialog::redoRequested);
	connect(m_exportDxfButton, &QPushButton::clicked, this, &PlaneRelationsDialog::exportDxfRequested);
	connect(m_resultsToggleButton, &QToolButton::toggled, this, &PlaneRelationsDialog::setResultsExpanded);

	// R12a: Space (formerly toggling the now-removed Pick Pair mode, R9i/B8) is gone ersatzlos
	// -- no rebind. With Pick & Trim and Close Corner as two equally-weighted modes, a single
	// toggle shortcut would be ambiguous (which mode does it start?).

	// R11a/V27: Ctrl+Z, same application-wide pattern -- confirmed unused elsewhere in
	// qCC/libs (session-handoff.md V27), so no shortcut collision to avoid.
	QShortcut* undoShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Z), this);
	undoShortcut->setContext(Qt::ApplicationShortcut);
	connect(undoShortcut, &QShortcut::activated, this, &PlaneRelationsDialog::onUndoShortcutActivated);

	// R11h/V36: Ctrl+Y, same application-wide pattern -- confirmed unused elsewhere in qCC/libs.
	QShortcut* redoShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Y), this);
	redoShortcut->setContext(Qt::ApplicationShortcut);
	connect(redoShortcut, &QShortcut::activated, this, &PlaneRelationsDialog::onRedoShortcutActivated);

	// R9c: the dialog opens passively (no auto-compute) -- make that explicit instead of
	// showing a blank status line.
	setStatusMessage(tr("No results yet -- click Compute Relations."));

	// R12b: default collapsed -- Compute Relations/Update Corners/parameters stay visible, only
	// the table itself starts hidden (design decision, projectPlan.md). Calling this (rather
	// than just setChecked(false), the default anyway) also runs adjustSize() once, right after
	// every widget above exists, so the dialog opens already sized for the collapsed state.
	setResultsExpanded(false);
}

void PlaneRelationsDialog::setStatusMessage(const QString& message)
{
	m_fullStatusMessage = message;
	updateStatusLabelDisplay();
}

void PlaneRelationsDialog::updateStatusLabelDisplay()
{
	// ElideMiddle: entity names sharing a long common prefix typically differ near the end
	// (e.g. two Pick & Trim sources from the same scan run) -- keeping both ends visible is
	// more useful than ElideRight for this label's actual content.
	const QFontMetrics metrics(m_statusLabel->font());
	m_statusLabel->setText(metrics.elidedText(m_fullStatusMessage, Qt::ElideMiddle, m_statusLabel->width()));
	// Full, unelided message always available -- tooltip here, CC console log for
	// handlungsrelevante messages (see qPlaneRelations::logToConsole(), R12c).
	m_statusLabel->setToolTip(m_fullStatusMessage);
}

void PlaneRelationsDialog::setPickTrimActive(bool active)
{
	m_pickTrimButton->setText(active ? tr("Exit Pick & Trim (Esc)") : tr("Pick & Trim (Esc)"));
	m_pickTrimButton->setStyleSheet(active ? QStringLiteral("background-color: #79c2ff;") : QString());
}

bool PlaneRelationsDialog::trimBothSides() const
{
	return m_trimBothCheck->isChecked();
}

void PlaneRelationsDialog::setCloseCornerActive(bool active)
{
	m_closeCornerButton->setText(active ? tr("Exit Close Corner (Esc)") : tr("Close Corner (Esc)"));
	m_closeCornerButton->setStyleSheet(active ? QStringLiteral("background-color: #b0f2b0;") : QString());
}

bool PlaneRelationsDialog::trimAllSurfaces() const
{
	return m_trimAllCheck->isChecked();
}

bool PlaneRelationsDialog::includeFacetOutlines() const
{
	return m_includeFacetOutlinesCheck->isChecked();
}

bool PlaneRelationsDialog::exportCsvCompanion() const
{
	return m_exportCsvCompanionCheck->isChecked();
}

void PlaneRelationsDialog::setHidePointCloudsChecked(bool checked)
{
	const QSignalBlocker blocker(m_hidePointCloudsCheck);
	m_hidePointCloudsCheck->setChecked(checked);
}

void PlaneRelationsDialog::setHidePlanesChecked(bool checked)
{
	const QSignalBlocker blocker(m_hidePlanesCheck);
	m_hidePlanesCheck->setChecked(checked);
}

void PlaneRelationsDialog::setResultsExpanded(bool expanded)
{
	m_table->setVisible(expanded);
	m_resultsToggleButton->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
	adjustSize();
}

void PlaneRelationsDialog::setUndoEnabled(bool enabled)
{
	m_undoButton->setEnabled(enabled);
}

void PlaneRelationsDialog::setRedoEnabled(bool enabled)
{
	m_redoButton->setEnabled(enabled);
}

void PlaneRelationsDialog::closeEvent(QCloseEvent* event)
{
	emit aboutToCloseWhileActive();
	QDialog::closeEvent(event);
}

void PlaneRelationsDialog::showEvent(QShowEvent* event)
{
	QDialog::showEvent(event);

	// R9f/B5 mitigation, carried over verbatim from the pre-M2 top-level dialog: an
	// activateWindow() call synchronously within the same click that triggered the plugin
	// action can race the OS still processing that activation -- the user's very next click
	// then lands while activation is still "in flight" and gets spent on it instead of the
	// button underneath. Re-asserting activation one event-loop turn later (after Qt/the
	// window system have settled) closes that race for the "freshly opened/shown" case. M2:
	// the show()/raise()/activateWindow() sequence itself now lives on the OUTER
	// SemiAutoReconDialog (qSemiAutoReconPlugin::doAction(), same as SeededPlanePlugin's tab,
	// M1) -- this re-assertion still applies to whichever top-level window this now-embedded
	// widget belongs to, harmless either way.
	QTimer::singleShot(0, this, [this]() {
		if (isVisible())
		{
			activateWindow();
		}
	});
}

void PlaneRelationsDialog::resizeEvent(QResizeEvent* event)
{
	QDialog::resizeEvent(event);
	// B26: the label's own width just changed (even though its size POLICY never drives ours,
	// see the constructor) -- re-elide against the new width so long messages don't stay
	// truncated tighter than necessary after the user widens the dialog, nor overflow after a
	// shrink.
	updateStatusLabelDisplay();
}

void PlaneRelationsDialog::onUndoShortcutActivated()
{
	if (!isVisible() || !m_undoButton->isEnabled())
	{
		return;
	}

	QWidget* focused = QApplication::focusWidget();
	const bool blockedByInputWidget = focused
	    && (qobject_cast<QAbstractSpinBox*>(focused) || qobject_cast<QLineEdit*>(focused)
	        || focused == m_table || m_table->isAncestorOf(focused));
	if (blockedByInputWidget)
	{
		return;
	}

	emit undoRequested();
}

void PlaneRelationsDialog::onRedoShortcutActivated()
{
	if (!isVisible() || !m_redoButton->isEnabled())
	{
		return;
	}

	QWidget* focused = QApplication::focusWidget();
	const bool blockedByInputWidget = focused
	    && (qobject_cast<QAbstractSpinBox*>(focused) || qobject_cast<QLineEdit*>(focused)
	        || focused == m_table || m_table->isAncestorOf(focused));
	if (blockedByInputWidget)
	{
		return;
	}

	emit redoRequested();
}

RelationParams PlaneRelationsDialog::relationParams() const
{
	RelationParams params;
	params.proximityGate = m_proximityGateSpin->value();
	params.parallelAngleToleranceDeg = m_parallelAngleSpin->value();
	params.coplanarDistanceTolerance = m_coplanarDistanceSpin->value();
	params.minEdgeLength = m_minEdgeLengthSpin->value();
	params.maxCornerDistance = m_maxCornerDistanceSpin->value();
	params.extendEdges = m_extendEdgesCheck->isChecked();
	return params;
}

void PlaneRelationsDialog::setRelationRows(const std::vector<RelationTableRow>& rows)
{
	m_table->setRowCount(static_cast<int>(rows.size()));

	for (int row = 0; row < static_cast<int>(rows.size()); ++row)
	{
		const RelationTableRow& data = rows[row];

		m_table->setItem(row, ColumnA, new QTableWidgetItem(data.nameA));
		m_table->setItem(row, ColumnB, new QTableWidgetItem(data.nameB));
		m_table->setItem(row, ColumnType, new QTableWidgetItem(typeToString(data.type)));
		m_table->setItem(row, ColumnAngle, new QTableWidgetItem(QString::number(data.angleDeg, 'f', 2)));
		m_table->setItem(row, ColumnDistance,
		                 new QTableWidgetItem(data.hasDistance ? QString::number(data.distance, 'f', 4)
		                                                       : QStringLiteral("-")));
		m_table->setItem(row, ColumnEdgeLength,
		                 new QTableWidgetItem(data.hasEdge ? QString::number(data.edgeLength, 'f', 4)
		                                                    : QStringLiteral("-")));
		m_table->setItem(row, ColumnOrthogonal,
		                 new QTableWidgetItem(data.orthogonal ? QStringLiteral("Yes") : QString()));
	}
}
