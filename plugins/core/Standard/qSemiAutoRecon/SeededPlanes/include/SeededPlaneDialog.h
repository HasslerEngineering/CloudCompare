#pragma once

#include "SeedVisualizationManager.h"

#include <QDialog>

#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QCloseEvent;
class QKeyEvent;
class QDoubleSpinBox;
class QSpinBox;
class QShortcut;

struct SeedRegion;
struct FittedPlane;

class SeededPlaneDialog : public QDialog
{
	Q_OBJECT

public:
	explicit SeededPlaneDialog(QWidget* parent = nullptr);

	void setActiveCloudName(const QString& cloudName);
	void setCaptureMode(bool active);
	void setIdleStatusMessage(const QString& message);
	void setDefaultSeedRadius(double radius);
	void updateSeeds(const std::vector<SeedRegion>& seeds, const std::vector<FittedPlane>& fittedPlanes);
	double seedRadius() const;
	int pickTolerancePixels() const;

	bool regionGrowingEnabled() const;
	//! <= 0 means "use the seed capture radius" (T9: decoupled from it by default).
	double regionGrowingGrowthRadius() const;
	//! <= 0 means "let the plugin auto-compute a per-seed default from the initial RMS".
	double regionGrowingMaxNormalDistance() const;
	//! 0 disables the patch orientation/planarity gates.
	double regionGrowingMaxNormalAngleDeg() const;
	//! <= 0 means unlimited. Area of the projected 2D bounding box (T9: replaces the old
	//! point-count limit).
	double regionGrowingMaxArea() const;
	//! T25: false (default) = original refitEveryNPoints cadence, bit-identical to pre-T25
	//! growth. True = refit once per BFS growth ring instead, with the seed-offset rollback
	//! check below active.
	bool regionGrowingAdaptiveRefit() const;
	//! T25: 0 disables the seed-offset rollback check (only consulted when
	//! regionGrowingAdaptiveRefit() is true).
	double regionGrowingMaxSeedOffset() const;
	//! T26: RMS/NDT ratio at or below which a seed's color marker is green (default 0.005,
	//! revised 2026-07-10 -- was 0.5).
	double rmsColorGreenFactor() const;
	//! T26: RMS/NDT ratio at or above which a seed's color marker is red (default 0.02, revised
	//! 2026-07-10 -- was 1.0). Ratios strictly between the green and red factor are yellow.
	double rmsColorRedFactor() const;
	//! T27: current sphere color mode selection (default RmsQuality).
	SeedSphereColorMode sphereColorMode() const;
	//! Displays the last auto-computed normal distance as an informational label only (T9:
	//! no longer written back into the input field, so a later seed can't silently inherit an
	//! earlier seed's auto threshold).
	void setLastUsedNormalDistance(double distance);

	//! Sets the "Show markers" checkbox state without emitting showMarkersToggled().
	void setShowMarkers(bool visible);
	bool showMarkers() const;

	//! Displays the dwell-timer neighborhood analysis (point count, RMS, eigenvalue ratio).
	void showDwellAnalysis(int pointCount, float rmsError, float eigenValueRatio, bool warning);
	//! Resets the dwell analysis display to its neutral placeholder (called on movement/end).
	void clearDwellAnalysis();

	//! Enables/disables the "Keep Results" button (no fitted results to keep otherwise).
	void setKeepResultsEnabled(bool enabled);
	void setUndoEnabled(bool enabled);

signals:
	void captureSeedRequested();
	void runFitForAllSeedsRequested();
	void refitAllSeedsRequested();
	void clearSeedsRequested();
	void removeSeedRequested(int seedId);
	void keepResultsRequested();
	void undoRequested();
	void showMarkersToggled(bool visible);
	//! T27: fires whenever the "Sphere color mode" combo box selection changes.
	void sphereColorModeChanged(SeedSphereColorMode mode);
	void seedRadiusChanged(double radius);
	void escapePressed();
	void dialogClosed();

protected:
	void closeEvent(QCloseEvent* event) override;
	void keyPressEvent(QKeyEvent* event) override;

private:
	//! T24: matches by seedId for ungrouped seeds (groupId <= 0); for a grouped seed, matches
	//! the one FittedPlane entry that shares its groupId (the group's shared result).
	const FittedPlane* findPlaneForSeed(int seedId, int groupId, const std::vector<FittedPlane>& fittedPlanes) const;
	void onRemoveSeedClicked();
	void updateRemoveButtonState();
	//! U1: creates (once, lazily) the on-demand "Show seed table..." window and reparents
	//! m_seedTable/m_removeSeedButton into it -- see this class' header doc comment above
	//! m_seedTableWindow for the full rationale.
	void ensureSeedTableWindow();
	void onShowSeedTableClicked();
	//! T23: Space toggles capture, exactly like clicking m_captureButton (same
	//! captureSeedRequested() signal), except while an input widget (spinbox, table) has
	//! focus, and only while the dialog is actually visible.
	void onSpaceShortcutActivated();
	//! T27: translates the combo box's current row index into a SeedSphereColorMode and emits
	//! sphereColorModeChanged().
	void onSphereColorModeIndexChanged(int index);

private:
	QLabel* m_activeCloudLabel;
	QLabel* m_statusLabel;
	QLabel* m_dwellAnalysisLabel;
	QLabel* m_lastUsedNormalDistanceLabel;
	QPushButton* m_showSeedTableButton;
	//! U1: on-demand, non-modal window (QDialog(this, Qt::Tool), T18 pattern) that hosts
	//! m_seedTable + m_removeSeedButton once opened -- lazily created on first click of
	//! m_showSeedTableButton (nullptr until then), kept alive (hidden, not deleted) afterwards
	//! for the rest of the session so its user-resized size is remembered (Qt keeps a hidden
	//! QWidget's size across hide()/show() on the SAME instance -- no separate QSize bookkeeping
	//! needed, same "instance kept alive across sessions" precedent as SeededPlaneDialog itself,
	//! see SeededPlanePlugin::activateForEmbedding()). Resizable (no fixed-size constraint of its
	//! own) and closes automatically when this dialog closes (see closeEvent()).
	QDialog* m_seedTableWindow;
	QPushButton* m_captureButton;
	QPushButton* m_runFitButton;
	QPushButton* m_refitAllButton;
	QPushButton* m_clearSeedsButton;
	QPushButton* m_removeSeedButton;
	QPushButton* m_keepResultsButton;
	QPushButton* m_undoButton;
	QDoubleSpinBox* m_seedRadiusSpinBox;
	QSpinBox* m_pickToleranceSpinBox;
	QCheckBox* m_showMarkersCheckBox;
	QCheckBox* m_regionGrowingCheckBox;
	QDoubleSpinBox* m_growthRadiusSpinBox;
	QDoubleSpinBox* m_maxNormalDistanceSpinBox;
	QDoubleSpinBox* m_maxNormalAngleSpinBox;
	QDoubleSpinBox* m_maxAreaSpinBox;
	QCheckBox* m_adaptiveRefitCheckBox;
	QDoubleSpinBox* m_maxSeedOffsetSpinBox;
	QDoubleSpinBox* m_rmsColorGreenFactorSpinBox;
	QDoubleSpinBox* m_rmsColorRedFactorSpinBox;
	QComboBox* m_sphereColorModeComboBox;
	QTableWidget* m_seedTable;
	QShortcut* m_captureToggleShortcut;
	QString m_idleStatusMessage;
};
