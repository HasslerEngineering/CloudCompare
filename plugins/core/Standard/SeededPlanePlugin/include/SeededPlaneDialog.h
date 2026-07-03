#pragma once

#include <QDialog>

#include <vector>

class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QCloseEvent;
class QDoubleSpinBox;
class QSpinBox;

struct SeedRegion;
struct FittedPlane;

class SeededPlaneDialog : public QDialog
{
	Q_OBJECT

public:
	explicit SeededPlaneDialog(QWidget* parent = nullptr);

	void setActiveCloudName(const QString& cloudName);
	void setCaptureMode(bool active);
	void setDefaultSeedRadius(double radius);
	void updateSeeds(const std::vector<SeedRegion>& seeds, const std::vector<FittedPlane>& fittedPlanes);
	double seedRadius() const;
	int pickTolerancePixels() const;

	bool regionGrowingEnabled() const;
	//! <= 0 means "let the plugin auto-compute a per-seed default from the initial RMS".
	double regionGrowingDistanceThreshold() const;
	//! 0 means unlimited.
	unsigned regionGrowingMaxPoints() const;
	//! Reflects an auto-computed distance threshold back into the field (does not emit signals).
	void setDefaultDistanceThreshold(double threshold);

	//! Sets the "Show markers" checkbox state without emitting showMarkersToggled().
	void setShowMarkers(bool visible);
	bool showMarkers() const;

	//! Displays the dwell-timer neighborhood analysis (point count, RMS, eigenvalue ratio).
	void showDwellAnalysis(int pointCount, float rmsError, float eigenValueRatio, bool warning);
	//! Resets the dwell analysis display to its neutral placeholder (called on movement/end).
	void clearDwellAnalysis();

	//! Enables/disables the "Keep Results" button (no fitted results to keep otherwise).
	void setKeepResultsEnabled(bool enabled);

signals:
	void captureSeedRequested();
	void runFitForAllSeedsRequested();
	void clearSeedsRequested();
	void removeSeedRequested(int seedId);
	void keepResultsRequested();
	void showMarkersToggled(bool visible);
	void seedRadiusChanged(double radius);
	void dialogClosed();

protected:
	void closeEvent(QCloseEvent* event) override;

private:
	const FittedPlane* findPlaneForSeed(int seedId, const std::vector<FittedPlane>& fittedPlanes) const;
	void onRemoveSeedClicked();
	void updateRemoveButtonState();

private:
	QLabel* m_activeCloudLabel;
	QLabel* m_statusLabel;
	QLabel* m_dwellAnalysisLabel;
	QPushButton* m_captureButton;
	QPushButton* m_runFitButton;
	QPushButton* m_clearSeedsButton;
	QPushButton* m_removeSeedButton;
	QPushButton* m_keepResultsButton;
	QDoubleSpinBox* m_seedRadiusSpinBox;
	QSpinBox* m_pickToleranceSpinBox;
	QCheckBox* m_showMarkersCheckBox;
	QCheckBox* m_regionGrowingCheckBox;
	QDoubleSpinBox* m_distanceThresholdSpinBox;
	QSpinBox* m_maxPointsSpinBox;
	QTableWidget* m_seedTable;
};
