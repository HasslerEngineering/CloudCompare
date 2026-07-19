#include "../include/SeededPlaneDialog.h"

#include "../include/FittedPlane.h"
#include "../include/SeedColorMapping.h"
#include "../include/SeedGroupPalette.h"
#include "../include/SeedRegion.h"

// B34b: reuses the single isolated meters<->millimeters conversion factor (already established by
// R19/B33 for the DXF export) instead of duplicating a 1000.0 literal here.
#include "../../TrimRelations/include/DxfUnits.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QWidget>

#include <algorithm>
#include <set>

namespace
{
	// T28: table column layout. kColumnCount grew from 6 (pre-T28) to 7 with the new color-swatch
	// column inserted right after "Group" (P12 point 1: "Farb-Swatch (eigene Spalte...)").
	constexpr int kColumnSeedId = 0;
	constexpr int kColumnGroup = 1;
	constexpr int kColumnColor = 2;
	constexpr int kColumnPointCount = 3;
	constexpr int kColumnFitStatus = 4;
	constexpr int kColumnRmsError = 5;
	constexpr int kColumnNormal = 6;
	constexpr int kColumnCount = 7;

	//! T28: builds a small solid-color swatch icon for a combo box row/current display, matching
	//! Qt's own standard "colored square icon in a combo box" idiom (no custom paint code needed).
	QIcon swatchIcon(const QColor& color)
	{
		QPixmap pixmap(16, 16);
		pixmap.fill(color);
		return QIcon(pixmap);
	}

	//! T28: role used to stash a row's group id on its color-combo-box item data so the slot
	//! doesn't need to re-derive it from the table (a combo box can outlive/move independently of
	//! the row it was built for, in principle -- this keeps the callback data self-contained).
	constexpr int kGroupIdRole = Qt::UserRole;
	//! Distinguishes a palette-entry row (data = palette index, int) from the trailing
	//! "Custom..." row (no int payload, a sentinel index instead).
	constexpr int kCustomEntryIndex = SeedGroupPalette::kPaletteSize;
}

SeededPlaneDialog::SeededPlaneDialog(QWidget* parent)
	: QDialog(parent, Qt::Tool)
	, m_activeCloudLabel(new QLabel(this))
	, m_statusLabel(new QLabel(this))
	, m_dwellAnalysisLabel(new QLabel(this))
	, m_lastUsedNormalDistanceLabel(new QLabel(this))
	, m_showSeedTableButton(new QPushButton(tr("Show seed table..."), this))
	, m_seedTableWindow(nullptr)
	, m_captureButton(new QPushButton(tr("Capture Seed"), this))
	, m_runFitButton(new QPushButton(tr("Update Fits"), this))
	, m_refitAllButton(new QPushButton(tr("Refit All"), this))
	, m_clearSeedsButton(new QPushButton(tr("Clear Seeds"), this))
	, m_removeSeedButton(new QPushButton(tr("Remove Seed"), this))
	, m_keepResultsButton(new QPushButton(tr("Keep Results"), this))
	, m_undoButton(new QPushButton(tr("Undo"), this))
	, m_seedRadiusSpinBox(new QDoubleSpinBox(this))
	, m_pickToleranceSpinBox(new QSpinBox(this))
	, m_showMarkersCheckBox(new QCheckBox(tr("Show markers"), this))
	, m_regionGrowingCheckBox(new QCheckBox(tr("Region growing"), this))
	, m_growthRadiusSpinBox(new QDoubleSpinBox(this))
	, m_maxNormalDistanceSpinBox(new QDoubleSpinBox(this))
	, m_maxNormalAngleSpinBox(new QDoubleSpinBox(this))
	, m_maxAreaSpinBox(new QDoubleSpinBox(this))
	, m_adaptiveRefitCheckBox(new QCheckBox(tr("Adaptive refit"), this))
	, m_maxSeedOffsetSpinBox(new QDoubleSpinBox(this))
	, m_rmsColorGreenThresholdSpinBoxMm(new QDoubleSpinBox(this))
	, m_rmsColorRedThresholdSpinBoxMm(new QDoubleSpinBox(this))
	, m_sphereColorModeComboBox(new QComboBox(this))
	, m_presetComboBox(new QComboBox(this))
	, m_seedTable(new QTableWidget(this))
	, m_assignGroupButton(new QPushButton(tr("Assign group..."), this))
	, m_captureToggleShortcut(new QShortcut(QKeySequence(Qt::Key_Space), this))
	, m_idleStatusMessage(tr("Ready."))
{
	setWindowTitle(tr("Seeded Plane Tool"));
	setAttribute(Qt::WA_DeleteOnClose, false);
	// U1: no more explicit resize(760, 260) here -- the seed table (this dialog's former
	// size driver) now lives in its own on-demand window (m_seedTableWindow, see
	// ensureSeedTableWindow()); this dialog's own size is fixed to its (now much smaller)
	// layout's natural size instead (QLayout::SetFixedSize, set on `layout` below).

	m_seedTable->setColumnCount(kColumnCount);
	m_seedTable->setHorizontalHeaderLabels(
		{ tr("Seed ID"), tr("Group"), tr("Color"), tr("Number of Points"), tr("Fit Status"), tr("RMS Error"), tr("Normal") });
	m_seedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_seedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
	// T28 (P12 point 2): multi-row selection so "Assign group" can regroup several seeds at once.
	m_seedTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_seedTable->verticalHeader()->setVisible(false);
	m_seedTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
	// T28: the color combo box needs to show its icon+text without being squeezed by Stretch on
	// every other column -- keep that one column interactive/content-sized instead.
	m_seedTable->horizontalHeader()->setSectionResizeMode(kColumnColor, QHeaderView::ResizeToContents);
	m_seedTable->setMinimumHeight(180);

	m_assignGroupButton->setEnabled(false);
	m_assignGroupButton->setToolTip(tr("Assign the selected seed(s) to an existing or new group. "
		"Triggers a refit of the affected plane(s)."));

	// B38 (U1-Nachbefund): until ensureSeedTableWindow() reparents them into the on-demand
	// window, these three widgets are children of THIS dialog without any layout slot -- Qt
	// paints unmanaged children at (0,0), which showed up as "ghost" widgets in the tab's
	// top-left corner. Explicitly hidden here; shown again right after the reparenting.
	m_seedTable->hide();
	m_removeSeedButton->hide();
	m_assignGroupButton->hide();

	m_seedRadiusSpinBox->setDecimals(4);
	m_seedRadiusSpinBox->setRange(0.0001, 1.0e9);
	m_seedRadiusSpinBox->setValue(0.1);
	m_seedRadiusSpinBox->setSingleStep(0.01);

	m_pickToleranceSpinBox->setRange(2, 50);
	m_pickToleranceSpinBox->setValue(10);

	m_showMarkersCheckBox->setChecked(true);

	m_regionGrowingCheckBox->setChecked(true);
	m_regionGrowingCheckBox->setToolTip(tr("Grow the fitted plane beyond the captured seed points (bounded by the growth radius, max normal distance and max area below)."));

	// 0 means "use the seed capture radius" (T9: decoupled so the in-plane search can be much
	// larger than the capture radius without changing what gets captured on click).
	m_growthRadiusSpinBox->setDecimals(4);
	m_growthRadiusSpinBox->setRange(0.0, 1.0e9);
	m_growthRadiusSpinBox->setValue(0.0);
	m_growthRadiusSpinBox->setSingleStep(0.01);
	m_growthRadiusSpinBox->setSpecialValueText(tr("= Seed Radius"));

	// 0 means "let the plugin auto-compute a default from the seed's initial RMS".
	m_maxNormalDistanceSpinBox->setDecimals(6);
	m_maxNormalDistanceSpinBox->setRange(0.0, 1.0e9);
	m_maxNormalDistanceSpinBox->setValue(0.0);
	m_maxNormalDistanceSpinBox->setSingleStep(0.001);
	m_maxNormalDistanceSpinBox->setSpecialValueText(tr("Auto"));

	m_maxNormalAngleSpinBox->setDecimals(1);
	m_maxNormalAngleSpinBox->setRange(0.0, 90.0);
	m_maxNormalAngleSpinBox->setValue(20.0);
	m_maxNormalAngleSpinBox->setSingleStep(1.0);
	m_maxNormalAngleSpinBox->setSuffix(tr(" deg"));
	m_maxNormalAngleSpinBox->setSpecialValueText(tr("Off"));
	m_maxNormalAngleSpinBox->setToolTip(tr("Maximum local patch-normal deviation; 0 disables orientation and planarity gates."));

	// 0 means unlimited. Area of the projected 2D bounding box, in cloud units squared
	// (typically m^2 for point clouds captured in meters).
	m_maxAreaSpinBox->setDecimals(3);
	m_maxAreaSpinBox->setRange(0.0, 1.0e9);
	m_maxAreaSpinBox->setValue(0.0);
	m_maxAreaSpinBox->setSingleStep(0.1);
	m_maxAreaSpinBox->setSpecialValueText(tr("Unlimited"));

	// T25: default OFF keeps growth bit-identical to pre-T25 behavior (original
	// refitEveryNPoints cadence, no seed-offset check).
	m_adaptiveRefitCheckBox->setChecked(false);
	m_adaptiveRefitCheckBox->setToolTip(tr("Refit the plane once per growth ring instead of every N accepted points, "
		"so growth follows the region's actual shape (e.g. on noisy/curved surfaces). "
		"Combine with Max. Seed Offset to stop growth if the plane strays too far from the seed."));

	// 0 disables the seed-offset rollback check (only consulted while Adaptive refit is on).
	m_maxSeedOffsetSpinBox->setDecimals(6);
	m_maxSeedOffsetSpinBox->setRange(0.0, 1.0e9);
	m_maxSeedOffsetSpinBox->setValue(0.0);
	m_maxSeedOffsetSpinBox->setSingleStep(0.001);
	m_maxSeedOffsetSpinBox->setSpecialValueText(tr("Off"));
	m_maxSeedOffsetSpinBox->setToolTip(tr("If, after a ring refit, the seed point(s) end up farther than this from the "
		"plane, that refit is rolled back and growth stops there instead of running away from the seed. "
		"Only used when Adaptive refit is on."));

	// B34b (Planungsebene-Entscheidung, 2026-07-13): thresholds are now ABSOLUTE RMS values, no
	// longer a ratio of RMS to the (auto-derived, self-referential) effective Max. Normal Distance
	// -- see SeedColorMapping.h's doc comment for the full root-cause writeup (short version: in
	// the default auto-NDT path, ndt = 2 * initial rms BY CONSTRUCTION, so rms/ndt only ever
	// measured "how much did RMS grow relative to itself", never absolute surface quality; a
	// genuinely flat wall landed in a constant middle/yellow band regardless of fit quality, the
	// B34a-era retuning (0.6/0.85) only re-tuned the wrong axis). Displayed/edited in millimeters
	// (matches the Evaluation tab's "Warn if RMS >" convention, also absolute/mm), converted to the
	// project's native meters unit at the getter (rmsColorGreenThresholdMeters()/
	// rmsColorRedThresholdMeters()) via the single isolated DxfUnits::millimetersToMeters() factor.
	// Defaults 5 mm / 20 mm are exactly the ORIGINAL T26 defaults (0.005 / 0.02), now correctly
	// read as the absolute meter values they were almost certainly always meant to be.
	m_rmsColorGreenThresholdSpinBoxMm->setDecimals(2);
	m_rmsColorGreenThresholdSpinBoxMm->setRange(0.01, 1000.0);
	m_rmsColorGreenThresholdSpinBoxMm->setValue(DxfUnits::kMetersToMillimeters * SeedColorMapping::kDefaultGreenThresholdMeters);
	m_rmsColorGreenThresholdSpinBoxMm->setSingleStep(0.5);
	m_rmsColorGreenThresholdSpinBoxMm->setSuffix(tr(" mm"));
	m_rmsColorGreenThresholdSpinBoxMm->setToolTip(tr("Seed color marker is green while RMS stays at or below this value (millimeters)."));

	m_rmsColorRedThresholdSpinBoxMm->setDecimals(2);
	m_rmsColorRedThresholdSpinBoxMm->setRange(0.01, 1000.0);
	m_rmsColorRedThresholdSpinBoxMm->setValue(DxfUnits::kMetersToMillimeters * SeedColorMapping::kDefaultRedThresholdMeters);
	m_rmsColorRedThresholdSpinBoxMm->setSingleStep(0.5);
	m_rmsColorRedThresholdSpinBoxMm->setSuffix(tr(" mm"));
	m_rmsColorRedThresholdSpinBoxMm->setToolTip(tr("Seed color marker is red once RMS reaches this value (millimeters); "
		"yellow in between the green and red threshold."));

	// T27/T28: three entries -- RmsQuality (T26 default/current behavior), Uniform, and (T28)
	// Group. Row index order matches SeedSphereColorMode declaration order (see
	// onSphereColorModeIndexChanged()/sphereColorMode() below) -- append-only, never renumbered.
	m_sphereColorModeComboBox->addItem(tr("Fit quality (RMS)"));
	m_sphereColorModeComboBox->addItem(tr("Uniform"));
	m_sphereColorModeComboBox->addItem(tr("Group colour"));
	m_sphereColorModeComboBox->setCurrentIndex(0);
	m_sphereColorModeComboBox->setToolTip(tr("How seed color marker spheres are colored: by fit quality (RMS, green/yellow/red), "
		"a single uniform neutral color, or each seed's assigned group colour."));

	// S0: only a placeholder "(Defaults)" entry until setConfigOptions() is called (every
	// qSemiAutoReconPlugin::doAction() activation, before the dialog is shown/raised) -- populated
	// for real there. Task spec point 2: this dropdown is Reiter-1-ONLY, the other two tabs get no
	// preset UI at all.
	m_presetComboBox->addItem(tr("(Defaults)"));
	m_presetComboBox->setToolTip(tr("No config file loaded yet."));

	m_dwellAnalysisLabel->setWordWrap(true);
	m_lastUsedNormalDistanceLabel->setWordWrap(true);
	m_lastUsedNormalDistanceLabel->setText(tr("Last used normal distance: -"));

	m_removeSeedButton->setEnabled(false);
	m_keepResultsButton->setEnabled(false);
	m_undoButton->setEnabled(false);

	auto* controlsLayout = new QFormLayout();
	// S0: above the existing controls (task spec: "oberhalb der bestehenden Controls").
	controlsLayout->addRow(tr("Preset"), m_presetComboBox);
	controlsLayout->addRow(tr("Seed Radius"), m_seedRadiusSpinBox);
	controlsLayout->addRow(tr("Pick Tolerance (px)"), m_pickToleranceSpinBox);
	controlsLayout->addRow(QString(), m_showMarkersCheckBox);
	controlsLayout->addRow(QString(), m_regionGrowingCheckBox);
	controlsLayout->addRow(tr("Growth Radius"), m_growthRadiusSpinBox);
	controlsLayout->addRow(tr("Max. Normal Distance"), m_maxNormalDistanceSpinBox);
	controlsLayout->addRow(tr("Max. Normal Angle"), m_maxNormalAngleSpinBox);
	controlsLayout->addRow(tr("Max. Area"), m_maxAreaSpinBox);
	controlsLayout->addRow(QString(), m_adaptiveRefitCheckBox);
	controlsLayout->addRow(tr("Max. Seed Offset"), m_maxSeedOffsetSpinBox);
	controlsLayout->addRow(tr("Green if RMS <="), m_rmsColorGreenThresholdSpinBoxMm);
	controlsLayout->addRow(tr("Red if RMS >="), m_rmsColorRedThresholdSpinBoxMm);
	controlsLayout->addRow(tr("Sphere color mode"), m_sphereColorModeComboBox);
	controlsLayout->addRow(QString(), m_lastUsedNormalDistanceLabel);

	auto* buttonLayout = new QGridLayout();
	buttonLayout->addWidget(m_captureButton, 0, 0);
	buttonLayout->addWidget(m_runFitButton, 0, 1);
	buttonLayout->addWidget(m_refitAllButton, 0, 2);
	buttonLayout->addWidget(m_clearSeedsButton, 0, 3);
	buttonLayout->addWidget(m_keepResultsButton, 1, 0);
	buttonLayout->addWidget(m_undoButton, 1, 1);
	buttonLayout->setColumnStretch(4, 1);

	// U1: m_seedTable/m_removeSeedButton are constructed above (still parented to `this` for
	// now, see the member-initializer list) but NOT added to `layout` below anymore -- they're
	// reparented into m_seedTableWindow the first time ensureSeedTableWindow() runs (lazily, on
	// the button click below). Until then they simply exist, unparented-into-any-layout,
	// invisible children of `this` (harmless; QTableWidget/QPushButton don't need to be in a
	// layout to exist).

	auto* layout = new QVBoxLayout(this);
	layout->addWidget(m_activeCloudLabel);
	layout->addLayout(controlsLayout);
	layout->addLayout(buttonLayout);
	layout->addWidget(m_statusLabel);
	layout->addWidget(m_dwellAnalysisLabel);
	layout->addWidget(m_showSeedTableButton);
	// U1: this dialog's own size no longer follows the (now-removed) seed table -- fixes it to
	// whatever the remaining controls/buttons need, and keeps it there even if a later status
	// message or table content elsewhere temporarily wants more room (SetFixedSize re-derives the
	// fixed size from the layout's sizeHint() on every relayout, so it still tracks legitimate
	// content changes -- e.g. a longer translated button label -- without ever becoming
	// user-resizable, per P14 point 2: prefer this over a hard setFixedSize()).
	layout->setSizeConstraint(QLayout::SetFixedSize);

	connect(m_captureButton, &QPushButton::clicked, this, &SeededPlaneDialog::captureSeedRequested);
	connect(m_runFitButton, &QPushButton::clicked, this, &SeededPlaneDialog::runFitForAllSeedsRequested);
	connect(m_refitAllButton, &QPushButton::clicked, this, &SeededPlaneDialog::refitAllSeedsRequested);
	connect(m_clearSeedsButton, &QPushButton::clicked, this, &SeededPlaneDialog::clearSeedsRequested);
	connect(m_removeSeedButton, &QPushButton::clicked, this, &SeededPlaneDialog::onRemoveSeedClicked);
	connect(m_keepResultsButton, &QPushButton::clicked, this, &SeededPlaneDialog::keepResultsRequested);
	connect(m_undoButton, &QPushButton::clicked, this, &SeededPlaneDialog::undoRequested);
	connect(m_showMarkersCheckBox, &QCheckBox::toggled, this, &SeededPlaneDialog::showMarkersToggled);
	connect(m_sphereColorModeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SeededPlaneDialog::onSphereColorModeIndexChanged);
	connect(m_presetComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SeededPlaneDialog::onPresetComboBoxIndexChanged);
	connect(m_seedRadiusSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SeededPlaneDialog::seedRadiusChanged);
	connect(m_seedTable, &QTableWidget::itemSelectionChanged, this, &SeededPlaneDialog::onSeedTableSelectionChanged);
	connect(m_showSeedTableButton, &QPushButton::clicked, this, &SeededPlaneDialog::onShowSeedTableClicked);
	connect(m_assignGroupButton, &QPushButton::clicked, this, &SeededPlaneDialog::onAssignGroupClicked);

	// T23: fires regardless of whether the 3D view or the dialog itself has OS focus (same
	// mechanism documented for qPlaneRelations R9i in AGENTS.md), guarded in the slot so it
	// doesn't fire while an input widget in this dialog has focus and so it never fires while
	// the dialog is hidden (the instance is kept around hidden between tool sessions).
	m_captureToggleShortcut->setContext(Qt::ApplicationShortcut);
	connect(m_captureToggleShortcut, &QShortcut::activated, this, &SeededPlaneDialog::onSpaceShortcutActivated);

	setActiveCloudName(QString());
	setCaptureMode(false);
	clearDwellAnalysis();
}

void SeededPlaneDialog::setActiveCloudName(const QString& cloudName)
{
	m_activeCloudLabel->setText(tr("Active cloud: %1").arg(cloudName.isEmpty() ? tr("<none>") : cloudName));
}

void SeededPlaneDialog::setCaptureMode(bool active)
{
	m_captureButton->setText(active ? tr("Stop Capture (Esc)") : tr("Capture Seed"));
	m_statusLabel->setText(active
		? tr("Seed capture active: click repeatedly to add seeds; Esc stops capture.")
		: m_idleStatusMessage);
}

void SeededPlaneDialog::setIdleStatusMessage(const QString& message)
{
	m_idleStatusMessage = message.isEmpty() ? tr("Ready.") : message;
	if (!m_statusLabel->text().startsWith(tr("Seed capture active:")))
	{
		m_statusLabel->setText(m_idleStatusMessage);
	}
}

void SeededPlaneDialog::setDefaultSeedRadius(double radius)
{
	if (radius > 0.0)
	{
		m_seedRadiusSpinBox->setValue(radius);
	}
}

void SeededPlaneDialog::updateSeeds(const std::vector<SeedRegion>& seeds, const std::vector<FittedPlane>& fittedPlanes, const SeedGroupPalette& groupPalette)
{
	// T28: remember the selected seed ids across the rebuild -- setRowCount()/setItem() below
	// discard the QTableWidgetItem selection state, but a refit/regroup that doesn't remove any
	// of the currently-selected seeds should leave the user's selection (and therefore the D13
	// 3D highlight) intact rather than silently clearing it.
	std::set<int> previouslySelectedSeedIds;
	for (QTableWidgetItem* item : m_seedTable->selectedItems())
	{
		if (item->column() == kColumnSeedId)
		{
			previouslySelectedSeedIds.insert(item->text().toInt());
		}
	}

	{
		const QSignalBlocker blocker(m_seedTable);
		m_seedTable->setRowCount(static_cast<int>(seeds.size()));

		for (int row = 0; row < static_cast<int>(seeds.size()); ++row)
		{
			const SeedRegion& seed = seeds[static_cast<size_t>(row)];
			const FittedPlane* plane = findPlaneForSeed(seed.id, seed.groupId, fittedPlanes);

			m_seedTable->setItem(row, kColumnSeedId, new QTableWidgetItem(QString::number(seed.id)));
			m_seedTable->setItem(row, kColumnGroup, new QTableWidgetItem(seed.groupId > 0 ? QString::number(seed.groupId) : tr("-")));

			// T28: only a grouped seed has a meaningful, assignable group color -- an ungrouped
			// seed (groupId <= 0) shows a plain "-" cell instead of a dropdown (nothing to assign
			// a color TO: SeedGroupPalette keys by groupId, and D12/P12 never asked for
			// per-ungrouped-seed colors).
			if (seed.groupId > 0)
			{
				const bool isCustom = groupPalette.hasCustomColor(seed.groupId);
				const int paletteIndex = groupPalette.paletteIndexForGroup(seed.groupId);
				const RgbColor customColor = groupPalette.colorForGroup(seed.groupId);
				m_seedTable->setCellWidget(row, kColumnColor, createGroupColorComboBox(seed.groupId, paletteIndex, isCustom, customColor));
			}
			else
			{
				m_seedTable->removeCellWidget(row, kColumnColor);
				m_seedTable->setItem(row, kColumnColor, new QTableWidgetItem(tr("-")));
			}

			m_seedTable->setItem(row, kColumnPointCount, new QTableWidgetItem(QString::number(seed.points.size())));
			m_seedTable->setItem(row, kColumnFitStatus, new QTableWidgetItem(
				plane && plane->valid ? tr("Fitted") : (seed.fitted ? tr("Failed") : tr("Pending"))));
			m_seedTable->setItem(row, kColumnRmsError, new QTableWidgetItem(
				plane && plane->valid ? QString::number(plane->rmsError, 'f', 6) : tr("-")));
			m_seedTable->setItem(row, kColumnNormal, new QTableWidgetItem(
				plane && plane->valid
					? QString("(%1, %2, %3)")
						.arg(plane->normal.x, 0, 'f', 4)
						.arg(plane->normal.y, 0, 'f', 4)
						.arg(plane->normal.z, 0, 'f', 4)
					: tr("-")));

			if (previouslySelectedSeedIds.count(seed.id) > 0)
			{
				m_seedTable->selectRow(row);
			}
		}
	}

	updateRemoveButtonState();
	onSeedTableSelectionChanged();
}

double SeededPlaneDialog::seedRadius() const
{
	return m_seedRadiusSpinBox->value();
}

int SeededPlaneDialog::pickTolerancePixels() const
{
	return m_pickToleranceSpinBox->value();
}

bool SeededPlaneDialog::regionGrowingEnabled() const
{
	return m_regionGrowingCheckBox->isChecked();
}

double SeededPlaneDialog::regionGrowingGrowthRadius() const
{
	return m_growthRadiusSpinBox->value();
}

double SeededPlaneDialog::regionGrowingMaxNormalDistance() const
{
	return m_maxNormalDistanceSpinBox->value();
}

double SeededPlaneDialog::regionGrowingMaxNormalAngleDeg() const
{
	return m_maxNormalAngleSpinBox->value();
}

double SeededPlaneDialog::regionGrowingMaxArea() const
{
	return m_maxAreaSpinBox->value();
}

bool SeededPlaneDialog::regionGrowingAdaptiveRefit() const
{
	return m_adaptiveRefitCheckBox->isChecked();
}

double SeededPlaneDialog::regionGrowingMaxSeedOffset() const
{
	return m_maxSeedOffsetSpinBox->value();
}

double SeededPlaneDialog::rmsColorGreenThresholdMeters() const
{
	return DxfUnits::millimetersToMeters(m_rmsColorGreenThresholdSpinBoxMm->value());
}

double SeededPlaneDialog::rmsColorRedThresholdMeters() const
{
	return DxfUnits::millimetersToMeters(m_rmsColorRedThresholdSpinBoxMm->value());
}

SeedSphereColorMode SeededPlaneDialog::sphereColorMode() const
{
	// T27/T28: row index order matches SeedSphereColorMode declaration order (see the combo box
	// setup in the constructor and onSphereColorModeIndexChanged() below).
	switch (m_sphereColorModeComboBox->currentIndex())
	{
	case 1:
		return SeedSphereColorMode::Uniform;
	case 2:
		return SeedSphereColorMode::Group;
	default:
		return SeedSphereColorMode::RmsQuality;
	}
}

void SeededPlaneDialog::setLastUsedNormalDistance(double distance)
{
	m_lastUsedNormalDistanceLabel->setText(distance > 0.0
		? tr("Last used normal distance: %1").arg(distance, 0, 'f', 6)
		: tr("Last used normal distance: -"));
}

void SeededPlaneDialog::setShowMarkers(bool visible)
{
	const QSignalBlocker blocker(m_showMarkersCheckBox);
	m_showMarkersCheckBox->setChecked(visible);
}

bool SeededPlaneDialog::showMarkers() const
{
	return m_showMarkersCheckBox->isChecked();
}

void SeededPlaneDialog::showDwellAnalysis(int pointCount, float rmsError, float eigenValueRatio, bool warning)
{
	m_dwellAnalysisLabel->setText(tr("Hover pause: %1 points, RMS %2, ratio %3%4")
		.arg(pointCount)
		.arg(rmsError, 0, 'f', 6)
		.arg(eigenValueRatio, 0, 'f', 4)
		.arg(warning ? tr(" — warning: possible double surface, try a smaller radius") : QString()));
	m_dwellAnalysisLabel->setStyleSheet(warning ? QStringLiteral("color: red; font-weight: bold;") : QString());
}

void SeededPlaneDialog::clearDwellAnalysis()
{
	m_dwellAnalysisLabel->setText(tr("Hover pause: hold the cursor still to analyze the local neighborhood."));
	m_dwellAnalysisLabel->setStyleSheet(QString());
}

void SeededPlaneDialog::setKeepResultsEnabled(bool enabled)
{
	m_keepResultsButton->setEnabled(enabled);
}

void SeededPlaneDialog::setUndoEnabled(bool enabled)
{
	m_undoButton->setEnabled(enabled);
}

void SeededPlaneDialog::onRemoveSeedClicked()
{
	const int row = m_seedTable->currentRow();
	if (row < 0)
	{
		return;
	}

	QTableWidgetItem* idItem = m_seedTable->item(row, 0);
	if (!idItem)
	{
		return;
	}

	bool ok = false;
	const int seedId = idItem->text().toInt(&ok);
	if (ok)
	{
		emit removeSeedRequested(seedId);
	}
}

void SeededPlaneDialog::updateRemoveButtonState()
{
	m_removeSeedButton->setEnabled(m_seedTable->currentRow() >= 0);
}

void SeededPlaneDialog::onSeedTableSelectionChanged()
{
	std::vector<int> selectedSeedIds;
	QSet<int> seenRows;
	for (QTableWidgetItem* item : m_seedTable->selectedItems())
	{
		if (item->column() != kColumnSeedId)
		{
			continue;
		}
		if (seenRows.contains(item->row()))
		{
			continue;
		}
		seenRows.insert(item->row());
		selectedSeedIds.push_back(item->text().toInt());
	}

	m_assignGroupButton->setEnabled(!selectedSeedIds.empty());
	emit selectedSeedIdsChanged(selectedSeedIds);
}

void SeededPlaneDialog::onAssignGroupClicked()
{
	std::vector<int> selectedSeedIds;
	std::set<int> existingGroupIds;
	QSet<int> seenRows;
	for (QTableWidgetItem* item : m_seedTable->selectedItems())
	{
		if (item->column() != kColumnSeedId || seenRows.contains(item->row()))
		{
			continue;
		}
		seenRows.insert(item->row());
		selectedSeedIds.push_back(item->text().toInt());
	}

	if (selectedSeedIds.empty())
	{
		return;
	}

	for (int row = 0; row < m_seedTable->rowCount(); ++row)
	{
		QTableWidgetItem* groupItem = m_seedTable->item(row, kColumnGroup);
		if (!groupItem)
		{
			continue;
		}
		bool ok = false;
		const int groupId = groupItem->text().toInt(&ok);
		if (ok && groupId > 0)
		{
			existingGroupIds.insert(groupId);
		}
	}

	// A simple, dependency-free prompt (QInputDialog::getItem): existing groups listed by number,
	// plus a "New group" entry that requests a brand-new (never-before-seen) id from the caller.
	// A custom dialog (radio buttons etc.) would add UI weight for no functional gain here (P12
	// point 2 only asks for "existing or new group", not a specific widget).
	QStringList options;
	const QString newGroupOption = tr("New group");
	options << newGroupOption;
	for (int groupId : existingGroupIds)
	{
		options << tr("Group %1").arg(groupId);
	}

	bool accepted = false;
	const QString choice = QInputDialog::getItem(this, tr("Assign Group"),
		tr("Assign %1 selected seed(s) to:").arg(selectedSeedIds.size()),
		options, 0, false, &accepted);
	if (!accepted)
	{
		return;
	}

	int targetGroupId = -1;
	if (choice == newGroupOption)
	{
		targetGroupId = existingGroupIds.empty() ? 1 : (*existingGroupIds.rbegin() + 1);
	}
	else
	{
		for (int groupId : existingGroupIds)
		{
			if (choice == tr("Group %1").arg(groupId))
			{
				targetGroupId = groupId;
				break;
			}
		}
	}

	if (targetGroupId <= 0)
	{
		return;
	}

	emit assignGroupRequested(selectedSeedIds, targetGroupId);
}

QComboBox* SeededPlaneDialog::createGroupColorComboBox(int groupId, int paletteIndex, bool isCustom, const RgbColor& customColor)
{
	auto* comboBox = new QComboBox(m_seedTable);
	comboBox->setProperty("seedGroupId", groupId);

	for (int i = 0; i < SeedGroupPalette::kPaletteSize; ++i)
	{
		const RgbColor color = SeedGroupPalette::paletteColor(i);
		comboBox->addItem(swatchIcon(QColor(color.r, color.g, color.b)), tr(SeedGroupPalette::paletteColorName(i)));
	}
	comboBox->addItem(swatchIcon(QColor(customColor.r, customColor.g, customColor.b)), tr("Custom..."));

	comboBox->setCurrentIndex(isCustom ? kCustomEntryIndex : paletteIndex);
	if (isCustom)
	{
		// The trailing "Custom..." row always shows the fixed placeholder icon above (rebuilt
		// fresh every updateSeeds() call) -- overwrite it here with the ACTUAL current custom
		// color so the swatch reflects reality immediately, not just after the row is reopened.
		comboBox->setItemIcon(kCustomEntryIndex, swatchIcon(QColor(customColor.r, customColor.g, customColor.b)));
	}

	connect(comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		[this, groupId, comboBox](int index)
		{
			onGroupColorComboBoxChanged(groupId, comboBox, index);
		});

	return comboBox;
}

void SeededPlaneDialog::onGroupColorComboBoxChanged(int groupId, QComboBox* comboBox, int index)
{
	if (index == kCustomEntryIndex)
	{
		const QColor picked = QColorDialog::getColor(Qt::white, this, tr("Choose Group Color"));
		if (!picked.isValid())
		{
			// Cancelled: revert the combo box to whatever it showed before (palette entry 0 is a
			// harmless default if we can't recover the exact prior selection, but we CAN -- the
			// row will be rebuilt on the next updateSeeds() anyway; here we just avoid leaving the
			// box on a half-picked "Custom..." row with no color chosen).
			const QSignalBlocker blocker(comboBox);
			comboBox->setCurrentIndex(0);
			return;
		}

		const RgbColor color{ static_cast<unsigned char>(picked.red()), static_cast<unsigned char>(picked.green()), static_cast<unsigned char>(picked.blue()) };
		comboBox->setItemIcon(kCustomEntryIndex, swatchIcon(picked));
		emit groupCustomColorChosen(groupId, color);
		return;
	}

	emit groupColorPaletteIndexChanged(groupId, index);
}

void SeededPlaneDialog::onSphereColorModeIndexChanged(int index)
{
	switch (index)
	{
	case 1:
		emit sphereColorModeChanged(SeedSphereColorMode::Uniform);
		break;
	case 2:
		emit sphereColorModeChanged(SeedSphereColorMode::Group);
		break;
	default:
		emit sphereColorModeChanged(SeedSphereColorMode::RmsQuality);
		break;
	}
}

QVariantMap SeededPlaneDialog::codeDefaultsMap()
{
	// S0: mirrors the literal defaults set in this file's constructor -- see that block's comments
	// for the rationale behind each individual value. Kept in sync manually (small, deliberately
	// scoped task, no single source of truth mechanism introduced -- see docs/config.md).
	QVariantMap defaults;
	defaults[QStringLiteral("seedRadius")] = 0.1;
	defaults[QStringLiteral("pickTolerancePx")] = 10;
	defaults[QStringLiteral("showMarkers")] = true;
	defaults[QStringLiteral("regionGrowingEnabled")] = true;
	defaults[QStringLiteral("growthRadius")] = 0.0;
	defaults[QStringLiteral("maxNormalDistance")] = 0.0;
	defaults[QStringLiteral("maxNormalAngleDeg")] = 20.0;
	defaults[QStringLiteral("maxArea")] = 0.0;
	defaults[QStringLiteral("adaptiveRefit")] = false;
	defaults[QStringLiteral("maxSeedOffset")] = 0.0;
	defaults[QStringLiteral("rmsColorGreenThresholdMm")] = DxfUnits::kMetersToMillimeters * SeedColorMapping::kDefaultGreenThresholdMeters;
	defaults[QStringLiteral("rmsColorRedThresholdMm")] = DxfUnits::kMetersToMillimeters * SeedColorMapping::kDefaultRedThresholdMeters;
	defaults[QStringLiteral("sphereColorMode")] = QStringLiteral("RmsQuality");
	return defaults;
}

void SeededPlaneDialog::applyConfigValues(const QVariantMap& values)
{
	if (values.contains(QStringLiteral("seedRadius")))
	{
		const QSignalBlocker blocker(m_seedRadiusSpinBox);
		m_seedRadiusSpinBox->setValue(values.value(QStringLiteral("seedRadius")).toDouble());
	}
	if (values.contains(QStringLiteral("pickTolerancePx")))
	{
		m_pickToleranceSpinBox->setValue(values.value(QStringLiteral("pickTolerancePx")).toInt());
	}
	if (values.contains(QStringLiteral("showMarkers")))
	{
		const QSignalBlocker blocker(m_showMarkersCheckBox);
		m_showMarkersCheckBox->setChecked(values.value(QStringLiteral("showMarkers")).toBool());
	}
	if (values.contains(QStringLiteral("regionGrowingEnabled")))
	{
		m_regionGrowingCheckBox->setChecked(values.value(QStringLiteral("regionGrowingEnabled")).toBool());
	}
	if (values.contains(QStringLiteral("growthRadius")))
	{
		m_growthRadiusSpinBox->setValue(values.value(QStringLiteral("growthRadius")).toDouble());
	}
	if (values.contains(QStringLiteral("maxNormalDistance")))
	{
		m_maxNormalDistanceSpinBox->setValue(values.value(QStringLiteral("maxNormalDistance")).toDouble());
	}
	if (values.contains(QStringLiteral("maxNormalAngleDeg")))
	{
		m_maxNormalAngleSpinBox->setValue(values.value(QStringLiteral("maxNormalAngleDeg")).toDouble());
	}
	if (values.contains(QStringLiteral("maxArea")))
	{
		m_maxAreaSpinBox->setValue(values.value(QStringLiteral("maxArea")).toDouble());
	}
	if (values.contains(QStringLiteral("adaptiveRefit")))
	{
		m_adaptiveRefitCheckBox->setChecked(values.value(QStringLiteral("adaptiveRefit")).toBool());
	}
	if (values.contains(QStringLiteral("maxSeedOffset")))
	{
		m_maxSeedOffsetSpinBox->setValue(values.value(QStringLiteral("maxSeedOffset")).toDouble());
	}
	if (values.contains(QStringLiteral("rmsColorGreenThresholdMm")))
	{
		m_rmsColorGreenThresholdSpinBoxMm->setValue(values.value(QStringLiteral("rmsColorGreenThresholdMm")).toDouble());
	}
	if (values.contains(QStringLiteral("rmsColorRedThresholdMm")))
	{
		m_rmsColorRedThresholdSpinBoxMm->setValue(values.value(QStringLiteral("rmsColorRedThresholdMm")).toDouble());
	}
	if (values.contains(QStringLiteral("sphereColorMode")))
	{
		const QSignalBlocker blocker(m_sphereColorModeComboBox);
		const QString mode = values.value(QStringLiteral("sphereColorMode")).toString();
		if (mode == QStringLiteral("Uniform"))
		{
			m_sphereColorModeComboBox->setCurrentIndex(1);
		}
		else if (mode == QStringLiteral("Group"))
		{
			m_sphereColorModeComboBox->setCurrentIndex(2);
		}
		else
		{
			// "RmsQuality" and anything unrecognized both fall back to the default row -- a typo'd
			// enum string in a hand-edited JSON file should degrade gracefully, not silently pick
			// an arbitrary other mode.
			m_sphereColorModeComboBox->setCurrentIndex(0);
		}
	}
}

void SeededPlaneDialog::applyResolvedPreset(int presetComboBoxIndex)
{
	QVariantMap resolved = codeDefaultsMap();
	for (auto it = m_jsonDefaults.constBegin(); it != m_jsonDefaults.constEnd(); ++it)
	{
		resolved.insert(it.key(), it.value());
	}

	if (presetComboBoxIndex > 0 && presetComboBoxIndex <= static_cast<int>(m_presets.size()))
	{
		const QVariantMap& presetValues = m_presets[static_cast<size_t>(presetComboBoxIndex - 1)].values;
		for (auto it = presetValues.constBegin(); it != presetValues.constEnd(); ++it)
		{
			resolved.insert(it.key(), it.value());
		}
	}

	applyConfigValues(resolved);
}

void SeededPlaneDialog::onPresetComboBoxIndexChanged(int index)
{
	applyResolvedPreset(index);
}

void SeededPlaneDialog::setConfigOptions(const QString& configFilePath, const QVariantMap& jsonDefaults, const std::vector<SeededPlanesPresetEntry>& presets)
{
	m_jsonDefaults = jsonDefaults;
	m_presets = presets;

	{
		const QSignalBlocker blocker(m_presetComboBox);
		m_presetComboBox->clear();
		m_presetComboBox->addItem(tr("(Defaults)"));
		for (const SeededPlanesPresetEntry& preset : m_presets)
		{
			m_presetComboBox->addItem(preset.name);
		}
		// S0: "Beim Dialog-Oeffnen ist '(Defaults)' aktiv" -- every setConfigOptions() call (i.e.
		// every plugin open) resets the selection back to index 0, regardless of what was selected
		// the last time this same kept-alive dialog instance was open.
		m_presetComboBox->setCurrentIndex(0);
	}
	m_presetComboBox->setToolTip(tr("Config file: %1").arg(configFilePath));

	applyResolvedPreset(0);
}

void SeededPlaneDialog::onSpaceShortcutActivated()
{
	if (!isVisible())
	{
		// The dialog instance is kept alive (hidden) between tool sessions (T19
		// single-instance guard); an ApplicationShortcut must not fire while it's closed.
		return;
	}

	QWidget* focused = QApplication::focusWidget();
	// U1/regression fix: QWidget::isAncestorOf() only returns true for a child WITHIN THE SAME
	// WINDOW as the (supposed) ancestor (Qt docs: "and both widgets are within the same
	// window") -- since m_seedTable now lives inside m_seedTableWindow (its own top-level
	// window, see ensureSeedTableWindow()), m_seedTable->isAncestorOf(focused) would silently
	// return false for the table's own viewport/cells once that window exists, even though the
	// table is still visually and logically "the same input widget" it always was. Guard against
	// that by ALSO checking m_seedTableWindow->isAncestorOf(focused) explicitly (the demand
	// window itself is `focused`'s real same-window ancestor now) -- m_seedTableWindow is
	// nullptr until the user opens it once, so this is null-checked.
	const bool focusInSeedTableWindow = focused && m_seedTableWindow && m_seedTableWindow->isAncestorOf(focused);
	if (focused
		&& (qobject_cast<QAbstractSpinBox*>(focused)
			|| qobject_cast<QLineEdit*>(focused)
			|| m_seedTable->isAncestorOf(focused)
			|| focusInSeedTableWindow))
	{
		// Space must keep its normal meaning (step/type a value, table navigation) while
		// editing an input widget inside this dialog OR its seed-table demand window.
		return;
	}

	emit captureSeedRequested();
}

void SeededPlaneDialog::ensureSeedTableWindow()
{
	if (m_seedTableWindow)
	{
		return;
	}

	// T18 pattern (AGENTS.md): non-modal tool window, QDialog(parent, Qt::Tool). Parented to
	// `this` so it closes automatically when this dialog closes (Qt destroys/hides child
	// top-level windows along with their parent -- see closeEvent() below for the explicit
	// close() call, which additionally makes the teardown order deterministic rather than
	// relying only on Qt's implicit parent-child window cleanup).
	m_seedTableWindow = new QDialog(this, Qt::Tool);
	m_seedTableWindow->setWindowTitle(tr("Seed Table"));
	m_seedTableWindow->setAttribute(Qt::WA_DeleteOnClose, false);

	// U1: reparenting only (QTabWidget::insertTab()-style move, V60b precedent) -- neither
	// m_seedTable's nor m_removeSeedButton's existing signal/slot connections are touched by
	// this, Qt connections are independent of widget-tree position.
	auto* windowLayout = new QVBoxLayout(m_seedTableWindow);
	windowLayout->addWidget(m_seedTable);

	auto* buttonLayout = new QHBoxLayout();
	buttonLayout->addWidget(m_removeSeedButton);
	buttonLayout->addWidget(m_assignGroupButton);
	buttonLayout->addStretch(1);
	windowLayout->addLayout(buttonLayout);

	// B38: undo the constructor's anti-ghost hide() -- an explicitly hidden widget stays hidden
	// across reparenting even once its new parent window shows, so re-arm show-with-parent here.
	m_seedTable->show();
	m_removeSeedButton->show();
	m_assignGroupButton->show();

	// Resizable and remembers its size for the session (P14 point 1): no fixed-size constraint
	// here, and since m_seedTableWindow is created once and kept alive (hidden, not deleted)
	// for the rest of this SeededPlaneDialog instance's lifetime, Qt naturally preserves
	// whatever size the user last resized it to across repeated show()/hide() cycles of this
	// SAME instance -- no separate QSize bookkeeping needed.
	m_seedTableWindow->resize(640, 320);
}

void SeededPlaneDialog::onShowSeedTableClicked()
{
	ensureSeedTableWindow();
	m_seedTableWindow->show();
	m_seedTableWindow->raise();
	m_seedTableWindow->activateWindow();
}

void SeededPlaneDialog::closeEvent(QCloseEvent* event)
{
	if (m_seedTableWindow)
	{
		// U1: demand windows close together with this dialog (P14 point 1) -- explicit close()
		// rather than relying purely on Qt's parent-child window teardown, same rationale as
		// qSemiAutoReconPlugin::onDialogAboutToClose()'s explicit close() calls on the embedded
		// tab dialogs (V60b precedent: QWidget::close() works fine on a widget that isn't the
		// window currently receiving the OS close event).
		m_seedTableWindow->close();
	}

	emit dialogClosed();
	QDialog::closeEvent(event);
}

void SeededPlaneDialog::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_Escape)
	{
		emit escapePressed();
		event->accept();
		return;
	}

	QDialog::keyPressEvent(event);
}

const FittedPlane* SeededPlaneDialog::findPlaneForSeed(int seedId, int groupId, const std::vector<FittedPlane>& fittedPlanes) const
{
	for (const FittedPlane& plane : fittedPlanes)
	{
		if (groupId > 0 ? (plane.groupId == groupId) : (plane.seedId == seedId && plane.groupId <= 0))
		{
			return &plane;
		}
	}

	return nullptr;
}
