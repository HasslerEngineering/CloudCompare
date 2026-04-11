#pragma once

#include <QDialog>

#include <vector>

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

signals:
	void captureSeedRequested();
	void runFitForAllSeedsRequested();
	void clearSeedsRequested();
	void dialogClosed();

protected:
	void closeEvent(QCloseEvent* event) override;

private:
	const FittedPlane* findPlaneForSeed(int seedId, const std::vector<FittedPlane>& fittedPlanes) const;

private:
	QLabel* m_activeCloudLabel;
	QLabel* m_statusLabel;
	QPushButton* m_captureButton;
	QPushButton* m_runFitButton;
	QPushButton* m_clearSeedsButton;
	QDoubleSpinBox* m_seedRadiusSpinBox;
	QSpinBox* m_pickToleranceSpinBox;
	QTableWidget* m_seedTable;
};
