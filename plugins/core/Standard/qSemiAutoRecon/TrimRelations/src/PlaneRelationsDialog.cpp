#include "../include/PlaneRelationsDialog.h"
#include "../include/DxfUnits.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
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

	//! R16: "Hole diameter" spinbox -- displayed/entered in millimeters (P10 spec), range 1-2000 mm
	//! (P10: "sinnvolle Grenzen"), default 100 mm. Kept as a plain mm value here; the mm->m
	//! conversion happens once, at read time (holeDiameterMeters()), via the single isolated
	//! DxfUnits::millimetersToMeters() conversion point.
	QDoubleSpinBox* makeHoleDiameterSpinBox(QWidget* parent)
	{
		QDoubleSpinBox* spin = new QDoubleSpinBox(parent);
		spin->setDecimals(1);
		spin->setRange(1.0, 2000.0);
		spin->setSingleStep(5.0);
		spin->setValue(100.0);
		spin->setSuffix(QStringLiteral(" mm"));
		spin->setMaximumWidth(90);
		return spin;
	}

	//! S2: the "Active frame:" combo's sentinel first entry -- "no working frame selected, export
	//! in raw project coordinates" (today's unchanged default behaviour, see Roadmap S2 spec).
	//! Isolated here (one place) since it is compared against/returned in several methods below.
	QString noneFrameLabel()
	{
		return QObject::tr("(None -- project coordinates)");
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
	// S1: default 1.0 deg (Roadmap S1/Johannes 2026-07-19 decision), a single +/- tolerance value,
	// max 45 deg (see PlaneRegularizer::computeProposals()'s doc comment: past that a plane could
	// satisfy both the horizontal and vertical gate simultaneously -- not a meaningful UI value).
	, m_snapToleranceSpin(makeToleranceSpinBox(this, 1.0, 45.0))
	, m_extendEdgesCheck(new QCheckBox(tr("Extend edges to corners"), this))
	, m_hidePointCloudsCheck(new QCheckBox(tr("Hide point clouds"), this))
	, m_hidePlanesCheck(new QCheckBox(tr("Hide planes"), this))
	, m_trimBothCheck(new QCheckBox(tr("Trim both"), this))
	, m_trimAllCheck(new QCheckBox(tr("Trim all"), this))
	, m_includeFacetOutlinesCheck(new QCheckBox(tr("Include facet outlines"), this))
	, m_exportCsvCompanionCheck(new QCheckBox(tr("Export CSV companion"), this))
	, m_computeButton(new QPushButton(tr("Compute Relations"), this))
	, m_updateCornersButton(new QPushButton(tr("Update Corners"), this))
	, m_regularizeButton(new QPushButton(tr("Regularize planes..."), this))
	, m_pickTrimButton(new QPushButton(tr("Pick & Trim (Esc)"), this))
	, m_closeCornerButton(new QPushButton(tr("Close Corner (Esc)"), this))
	, m_markHoleButton(new QPushButton(tr("Mark Hole (Esc)"), this))
	, m_holeDiameterSpin(makeHoleDiameterSpinBox(this))
	, m_undoButton(new QPushButton(tr("Undo (Ctrl+Z)"), this))
	, m_redoButton(new QPushButton(tr("Redo (Ctrl+Y)"), this))
	, m_exportDxfButton(new QPushButton(tr("Export DXF..."), this))
	, m_showRelationsButton(new QPushButton(tr("Show relations..."), this))
	, m_workingFrameCombo(new QComboBox(this))
	, m_defineFrameButton(new QPushButton(tr("Define frame... (Esc)"), this))
	, m_deleteFrameButton(new QPushButton(tr("Delete frame"), this))
	, m_relationsTableWindow(nullptr)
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
	// R16: third exclusive interactive mode, same row/column convention as the two above --
	// button in column 0, its own parameter (the diameter, read live like Trim both/Trim all's
	// checkboxes) in column 1.
	interactiveLayout->addWidget(m_markHoleButton, 2, 0);
	QHBoxLayout* holeDiameterLayout = new QHBoxLayout();
	holeDiameterLayout->addWidget(new QLabel(tr("Hole diameter"), this));
	holeDiameterLayout->addWidget(m_holeDiameterSpin);
	interactiveLayout->addLayout(holeDiameterLayout, 2, 1);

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
	// S1: "Snap tolerance [deg]" grouped with the other Automatic-group parameters (button-
	// placement decision, Johannes 2026-07-19).
	paramLayout->addRow(tr("Snap tolerance [deg]"), m_snapToleranceSpin);
	paramLayout->addRow(QString(), m_extendEdgesCheck);
	automationLayout->addLayout(paramLayout);
	QHBoxLayout* automationButtonLayout = new QHBoxLayout();
	automationButtonLayout->addWidget(m_updateCornersButton);
	automationButtonLayout->addWidget(m_computeButton);
	// S1: same row as Compute Relations/Update Corners (Johannes, 2026-07-19: "neben 'Compute
	// Relations'/'Update Corners'").
	automationButtonLayout->addWidget(m_regularizeButton);
	automationLayout->addLayout(automationButtonLayout);

	// R13: fifth group, same QGroupBox style as R12b's four -- CAD-/DXF-Export.
	QGroupBox* exportGroup = new QGroupBox(tr("Export"), this);
	QVBoxLayout* exportLayout = new QVBoxLayout(exportGroup);
	exportLayout->addWidget(m_includeFacetOutlinesCheck);
	exportLayout->addWidget(m_exportCsvCompanionCheck);
	exportLayout->addWidget(m_exportDxfButton);

	// S2: sixth group, below Export (Roadmap S2 UI spec) -- the active working frame affects
	// every export path (DXF + both CSV companions), never the scene itself (export-only,
	// non-destructive). B38 lesson: every widget goes straight into a layout right here.
	m_workingFrameCombo->addItem(noneFrameLabel());
	QGroupBox* workingFrameGroup = new QGroupBox(tr("Working frame"), this);
	QVBoxLayout* workingFrameLayout = new QVBoxLayout(workingFrameGroup);
	QFormLayout* workingFrameFormLayout = new QFormLayout();
	workingFrameFormLayout->addRow(tr("Active frame:"), m_workingFrameCombo);
	workingFrameLayout->addLayout(workingFrameFormLayout);
	QHBoxLayout* workingFrameButtonLayout = new QHBoxLayout();
	workingFrameButtonLayout->addWidget(m_defineFrameButton);
	workingFrameButtonLayout->addWidget(m_deleteFrameButton);
	workingFrameLayout->addLayout(workingFrameButtonLayout);

	m_table->setColumnCount(ColumnCount);
	m_table->setHorizontalHeaderLabels({ tr("A"), tr("B"), tr("Type"), tr("Angle [deg]"),
	                                    tr("Distance"), tr("Edge Length"), tr("Orthogonal") });
	m_table->horizontalHeader()->setStretchLastSection(true);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	// B38 (U1-Nachbefund): child of `this` without a layout slot until ensureRelationsTableWindow()
	// reparents it -- Qt paints unmanaged children at (0,0) ("ghost" widget in the tab's top-left
	// corner). Explicitly hidden here; shown again right after the reparenting.
	m_table->hide();

	// B26: the status label must NEVER drive the dialog's width -- standard Qt pattern for a
	// label that should shrink with its layout instead of demanding room for its longest-ever
	// text (Ignored keeps its sizeHint out of the layout's width calculation entirely; the
	// vertical policy is left at the label's own default). setStatusMessage()/resizeEvent()
	// elide the actual text to whatever width this leaves it.
	m_statusLabel->setSizePolicy(QSizePolicy::Ignored, m_statusLabel->sizePolicy().verticalPolicy());

	// U1: m_table is constructed above (still parented to `this` for now, member-initializer
	// list) but not added to `mainLayout` below -- it's reparented into m_relationsTableWindow
	// the first time ensureRelationsTableWindow() runs (lazily, on the button click below).

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(interactiveGroup);
	mainLayout->addWidget(displayGroup);
	mainLayout->addWidget(historyGroup);
	mainLayout->addWidget(automationGroup);
	mainLayout->addWidget(exportGroup);
	mainLayout->addWidget(workingFrameGroup);
	mainLayout->addWidget(m_showRelationsButton);
	mainLayout->addWidget(m_statusLabel);
	// U1: this dialog's own size no longer follows the (now-removed) relations table -- fixes
	// it to whatever the remaining groups/buttons need (P14 point 2, same SetFixedSize approach
	// as SeededPlaneDialog).
	mainLayout->setSizeConstraint(QLayout::SetFixedSize);

	connect(m_computeButton, &QPushButton::clicked, this, &PlaneRelationsDialog::computeRequested);
	connect(m_updateCornersButton, &QPushButton::clicked, this, &PlaneRelationsDialog::updateCornersRequested);
	connect(m_regularizeButton, &QPushButton::clicked, this, &PlaneRelationsDialog::regularizePlanesRequested);
	connect(m_pickTrimButton, &QPushButton::clicked, this, &PlaneRelationsDialog::pickTrimButtonClicked);
	connect(m_closeCornerButton, &QPushButton::clicked, this, &PlaneRelationsDialog::closeCornerButtonClicked);
	connect(m_markHoleButton, &QPushButton::clicked, this, &PlaneRelationsDialog::markHoleButtonClicked);
	connect(m_hidePointCloudsCheck, &QCheckBox::toggled, this, &PlaneRelationsDialog::hidePointCloudsToggled);
	connect(m_hidePlanesCheck, &QCheckBox::toggled, this, &PlaneRelationsDialog::hidePlanesToggled);
	connect(m_undoButton, &QPushButton::clicked, this, &PlaneRelationsDialog::undoRequested);
	connect(m_redoButton, &QPushButton::clicked, this, &PlaneRelationsDialog::redoRequested);
	connect(m_exportDxfButton, &QPushButton::clicked, this, &PlaneRelationsDialog::exportDxfRequested);
	connect(m_showRelationsButton, &QPushButton::clicked, this, &PlaneRelationsDialog::onShowRelationsClicked);
	connect(m_defineFrameButton, &QPushButton::clicked, this, &PlaneRelationsDialog::defineFrameButtonClicked);
	connect(m_deleteFrameButton, &QPushButton::clicked, this, &PlaneRelationsDialog::deleteFrameRequested);
	connect(m_workingFrameCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlaneRelationsDialog::onWorkingFrameComboChanged);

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

void PlaneRelationsDialog::setMarkHoleActive(bool active)
{
	m_markHoleButton->setText(active ? tr("Exit Mark Hole (Esc)") : tr("Mark Hole (Esc)"));
	m_markHoleButton->setStyleSheet(active ? QStringLiteral("background-color: #ffd27f;") : QString());
}

double PlaneRelationsDialog::holeDiameterMeters() const
{
	// R16: the ONE conversion call site for this dialog's own reading of the spinbox -- the
	// spinbox itself stores/displays millimeters (P10 spec), DxfUnits::millimetersToMeters() is
	// the single isolated mm<->m factor (same one toMillimeters()/DxfExporter use).
	return DxfUnits::millimetersToMeters(m_holeDiameterSpin->value());
}

bool PlaneRelationsDialog::includeFacetOutlines() const
{
	return m_includeFacetOutlinesCheck->isChecked();
}

bool PlaneRelationsDialog::exportCsvCompanion() const
{
	return m_exportCsvCompanionCheck->isChecked();
}

double PlaneRelationsDialog::snapToleranceDeg() const
{
	return m_snapToleranceSpin->value();
}

void PlaneRelationsDialog::setDefineFrameActive(bool active)
{
	m_defineFrameButton->setText(active ? tr("Cancel define frame (Esc)") : tr("Define frame... (Esc)"));
	m_defineFrameButton->setStyleSheet(active ? QStringLiteral("background-color: #d9b3ff;") : QString());
}

void PlaneRelationsDialog::setWorkingFrameNames(const QStringList& names, const QString& activeName)
{
	const QSignalBlocker blocker(m_workingFrameCombo);
	m_workingFrameCombo->clear();
	m_workingFrameCombo->addItem(noneFrameLabel());
	for (const QString& name : names)
	{
		m_workingFrameCombo->addItem(name);
	}
	const int activeIndex = activeName.isEmpty() ? 0 : m_workingFrameCombo->findText(activeName);
	m_workingFrameCombo->setCurrentIndex(activeIndex >= 0 ? activeIndex : 0);
}

QString PlaneRelationsDialog::selectedWorkingFrameName() const
{
	const QString current = m_workingFrameCombo->currentText();
	return current == noneFrameLabel() ? QString() : current;
}

void PlaneRelationsDialog::onWorkingFrameComboChanged()
{
	emit activeWorkingFrameChanged(selectedWorkingFrameName());
}

void PlaneRelationsDialog::applyConfigDefaults(const QVariantMap& values)
{
	if (values.contains(QStringLiteral("proximityGate")))
	{
		m_proximityGateSpin->setValue(values.value(QStringLiteral("proximityGate")).toDouble());
	}
	if (values.contains(QStringLiteral("parallelAngleToleranceDeg")))
	{
		m_parallelAngleSpin->setValue(values.value(QStringLiteral("parallelAngleToleranceDeg")).toDouble());
	}
	if (values.contains(QStringLiteral("coplanarDistanceTolerance")))
	{
		m_coplanarDistanceSpin->setValue(values.value(QStringLiteral("coplanarDistanceTolerance")).toDouble());
	}
	if (values.contains(QStringLiteral("minEdgeLength")))
	{
		m_minEdgeLengthSpin->setValue(values.value(QStringLiteral("minEdgeLength")).toDouble());
	}
	if (values.contains(QStringLiteral("maxCornerDistance")))
	{
		m_maxCornerDistanceSpin->setValue(values.value(QStringLiteral("maxCornerDistance")).toDouble());
	}
	if (values.contains(QStringLiteral("extendEdges")))
	{
		m_extendEdgesCheck->setChecked(values.value(QStringLiteral("extendEdges")).toBool());
	}
	if (values.contains(QStringLiteral("hidePointClouds")))
	{
		// hidePointCloudsToggled() drives actual DB visibility in qPlaneRelations -- blocked here
		// the same way setHidePointCloudsChecked() already does, since applying a config default is
		// not a user-initiated toggle action.
		const QSignalBlocker blocker(m_hidePointCloudsCheck);
		m_hidePointCloudsCheck->setChecked(values.value(QStringLiteral("hidePointClouds")).toBool());
	}
	if (values.contains(QStringLiteral("hidePlanes")))
	{
		const QSignalBlocker blocker(m_hidePlanesCheck);
		m_hidePlanesCheck->setChecked(values.value(QStringLiteral("hidePlanes")).toBool());
	}
	if (values.contains(QStringLiteral("trimBothSides")))
	{
		m_trimBothCheck->setChecked(values.value(QStringLiteral("trimBothSides")).toBool());
	}
	if (values.contains(QStringLiteral("trimAllSurfaces")))
	{
		m_trimAllCheck->setChecked(values.value(QStringLiteral("trimAllSurfaces")).toBool());
	}
	if (values.contains(QStringLiteral("includeFacetOutlines")))
	{
		m_includeFacetOutlinesCheck->setChecked(values.value(QStringLiteral("includeFacetOutlines")).toBool());
	}
	if (values.contains(QStringLiteral("exportCsvCompanion")))
	{
		m_exportCsvCompanionCheck->setChecked(values.value(QStringLiteral("exportCsvCompanion")).toBool());
	}
	if (values.contains(QStringLiteral("holeDiameterMm")))
	{
		m_holeDiameterSpin->setValue(values.value(QStringLiteral("holeDiameterMm")).toDouble());
	}
	if (values.contains(QStringLiteral("snapToleranceDeg")))
	{
		m_snapToleranceSpin->setValue(values.value(QStringLiteral("snapToleranceDeg")).toDouble());
	}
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

void PlaneRelationsDialog::ensureRelationsTableWindow()
{
	if (m_relationsTableWindow)
	{
		return;
	}

	// T18 pattern (AGENTS.md): non-modal tool window, QDialog(parent, Qt::Tool). Parented to
	// `this` so it closes together with this dialog (see closeEvent()'s explicit close() call,
	// same V60b-precedent rationale as SeededPlaneDialog::ensureSeedTableWindow()).
	m_relationsTableWindow = new QDialog(this, Qt::Tool);
	m_relationsTableWindow->setWindowTitle(tr("Plane Relations"));
	m_relationsTableWindow->setAttribute(Qt::WA_DeleteOnClose, false);

	// U1: reparenting only (V60b precedent) -- m_table's existing signal/slot connections
	// (there are none of its own besides itemSelectionChanged, which nothing here listens to)
	// and its content-setting API (setRelationRows()) are completely unaffected.
	auto* windowLayout = new QVBoxLayout(m_relationsTableWindow);
	windowLayout->addWidget(m_table);
	// B38: undo the constructor's anti-ghost hide() -- an explicitly hidden widget stays hidden
	// across reparenting even once its new parent window shows.
	m_table->show();

	// Resizable and remembers its size for the session (P14 point 1) -- same "kept alive for
	// the instance's lifetime" reasoning as SeededPlaneDialog's demand window.
	m_relationsTableWindow->resize(640, 320);
}

void PlaneRelationsDialog::onShowRelationsClicked()
{
	ensureRelationsTableWindow();
	m_relationsTableWindow->show();
	m_relationsTableWindow->raise();
	m_relationsTableWindow->activateWindow();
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
	if (m_relationsTableWindow)
	{
		// U1: demand window closes together with this dialog (P14 point 1), same explicit-
		// close() precedent as qSemiAutoReconPlugin::onDialogAboutToClose().
		m_relationsTableWindow->close();
	}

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
	// U1/regression fix: QWidget::isAncestorOf() only returns true within the SAME top-level
	// window (Qt docs) -- m_table now lives in m_relationsTableWindow, its own top-level
	// window, so m_table->isAncestorOf(focused) alone would silently stop blocking Ctrl+Z once
	// that window exists. Explicitly check m_relationsTableWindow->isAncestorOf(focused) too
	// (null-checked; nullptr until the user opens the window once) -- same fix as
	// SeededPlaneDialog::onSpaceShortcutActivated().
	const bool focusInRelationsTableWindow = focused && m_relationsTableWindow && m_relationsTableWindow->isAncestorOf(focused);
	const bool blockedByInputWidget = focused
	    && (qobject_cast<QAbstractSpinBox*>(focused) || qobject_cast<QLineEdit*>(focused)
	        || focused == m_table || m_table->isAncestorOf(focused) || focusInRelationsTableWindow);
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
	// U1/regression fix: see onUndoShortcutActivated() above for the isAncestorOf/same-window
	// rationale.
	const bool focusInRelationsTableWindow = focused && m_relationsTableWindow && m_relationsTableWindow->isAncestorOf(focused);
	const bool blockedByInputWidget = focused
	    && (qobject_cast<QAbstractSpinBox*>(focused) || qobject_cast<QLineEdit*>(focused)
	        || focused == m_table || m_table->isAncestorOf(focused) || focusInRelationsTableWindow);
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
