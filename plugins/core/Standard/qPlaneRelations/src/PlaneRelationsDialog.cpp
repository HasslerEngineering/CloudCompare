#include "../include/PlaneRelationsDialog.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShortcut>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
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
	, m_computeButton(new QPushButton(tr("Compute Relations"), this))
	, m_updateCornersButton(new QPushButton(tr("Update Corners"), this))
	, m_pickPairButton(new QPushButton(tr("Pick Pair (Esc)"), this))
	, m_pickTrimButton(new QPushButton(tr("Pick & Trim (Esc)"), this))
	, m_closeCornerButton(new QPushButton(tr("Close Corner (Esc)"), this))
	, m_undoButton(new QPushButton(tr("Undo (Ctrl+Z)"), this))
	, m_redoButton(new QPushButton(tr("Redo (Ctrl+Y)"), this))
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

	QFormLayout* paramLayout = new QFormLayout();
	paramLayout->addRow(tr("Proximity gate"), m_proximityGateSpin);
	paramLayout->addRow(tr("Parallel angle tolerance [deg]"), m_parallelAngleSpin);
	paramLayout->addRow(tr("Coplanar distance tolerance"), m_coplanarDistanceSpin);
	paramLayout->addRow(tr("Min. edge length"), m_minEdgeLengthSpin);
	paramLayout->addRow(tr("Max. corner distance"), m_maxCornerDistanceSpin);
	paramLayout->addRow(QString(), m_extendEdgesCheck);

	QHBoxLayout* buttonLayout = new QHBoxLayout();
	buttonLayout->addWidget(m_pickPairButton);
	buttonLayout->addWidget(m_pickTrimButton);
	buttonLayout->addWidget(m_trimBothCheck);
	buttonLayout->addWidget(m_closeCornerButton);
	buttonLayout->addWidget(m_trimAllCheck);
	buttonLayout->addWidget(m_hidePointCloudsCheck);
	buttonLayout->addWidget(m_hidePlanesCheck);
	buttonLayout->addWidget(m_undoButton);
	buttonLayout->addWidget(m_redoButton);
	buttonLayout->addStretch();
	buttonLayout->addWidget(m_updateCornersButton);
	buttonLayout->addWidget(m_computeButton);

	m_table->setColumnCount(ColumnCount);
	m_table->setHorizontalHeaderLabels({ tr("A"), tr("B"), tr("Type"), tr("Angle [deg]"),
	                                    tr("Distance"), tr("Edge Length"), tr("Orthogonal") });
	m_table->horizontalHeader()->setStretchLastSection(true);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addLayout(paramLayout);
	mainLayout->addLayout(buttonLayout);
	mainLayout->addWidget(m_table);
	mainLayout->addWidget(m_statusLabel);

	resize(640, 420);

	connect(m_computeButton, &QPushButton::clicked, this, &PlaneRelationsDialog::computeRequested);
	connect(m_updateCornersButton, &QPushButton::clicked, this, &PlaneRelationsDialog::updateCornersRequested);
	connect(m_pickPairButton, &QPushButton::clicked, this, &PlaneRelationsDialog::pickPairButtonClicked);
	connect(m_pickTrimButton, &QPushButton::clicked, this, &PlaneRelationsDialog::pickTrimButtonClicked);
	connect(m_closeCornerButton, &QPushButton::clicked, this, &PlaneRelationsDialog::closeCornerButtonClicked);
	connect(m_hidePointCloudsCheck, &QCheckBox::toggled, this, &PlaneRelationsDialog::hidePointCloudsToggled);
	connect(m_hidePlanesCheck, &QCheckBox::toggled, this, &PlaneRelationsDialog::hidePlanesToggled);
	connect(m_undoButton, &QPushButton::clicked, this, &PlaneRelationsDialog::undoRequested);
	connect(m_redoButton, &QPushButton::clicked, this, &PlaneRelationsDialog::redoRequested);

	// R9i/B8: Space toggles Pick Pair mode, application-wide (Qt::ApplicationShortcut) so it
	// fires whether the GL view or this dialog currently has OS focus -- see V9/V10 in
	// session-handoff.md. onSpaceShortcutActivated() gates it to "dialog visible" and "no
	// input widget focused".
	QShortcut* pickPairSpaceShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
	pickPairSpaceShortcut->setContext(Qt::ApplicationShortcut);
	connect(pickPairSpaceShortcut, &QShortcut::activated, this, &PlaneRelationsDialog::onSpaceShortcutActivated);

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
	m_statusLabel->setText(tr("No results yet -- click Compute Relations."));
}

void PlaneRelationsDialog::setStatusMessage(const QString& message)
{
	m_statusLabel->setText(message);
}

void PlaneRelationsDialog::setPickPairActive(bool active)
{
	m_pickPairButton->setText(active ? tr("Exit Pick Pair (Esc)") : tr("Pick Pair (Esc)"));
	m_pickPairButton->setStyleSheet(active ? QStringLiteral("background-color: #ffd479;") : QString());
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

	// R9f/B5 mitigation: qPlaneRelations::doAction() calls activateWindow() synchronously
	// within the same click that triggered the plugin action, before the OS has actually
	// finished processing that activation -- the user's very next click can then land
	// while activation is still "in flight" and gets spent on it instead of the button
	// underneath. Re-asserting activation one event-loop turn later (after Qt/the window
	// system have settled) closes that race for the "freshly opened dialog" case.
	QTimer::singleShot(0, this, [this]() {
		if (isVisible())
		{
			activateWindow();
		}
	});
}

void PlaneRelationsDialog::onSpaceShortcutActivated()
{
	if (!isVisible())
	{
		return;
	}

	// R9i acceptance: Space must not fire while a spinbox/table/line-edit has keyboard
	// focus (typing a tolerance value, navigating the table). m_table->isAncestorOf() also
	// catches its viewport (the actual focus target for a table without in-place editors).
	QWidget* focused = QApplication::focusWidget();
	const bool blockedByInputWidget = focused
	    && (qobject_cast<QAbstractSpinBox*>(focused) || qobject_cast<QLineEdit*>(focused)
	        || focused == m_table || m_table->isAncestorOf(focused));
	if (blockedByInputWidget)
	{
		return;
	}

	// Same code path as the "Pick Pair" button itself (R9i requirement 1).
	emit pickPairButtonClicked();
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
