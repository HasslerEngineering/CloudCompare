#pragma once

#include "RelationEngine.h"

#include <QDialog>
#include <QString>

#include <vector>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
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

	void setStatusMessage(const QString& message);
	//! Reads the parameter fields (defaults per projectPlan.md Abschnitt 4/R5).
	RelationParams relationParams() const;
	void setRelationRows(const std::vector<RelationTableRow>& rows);

signals:
	void computeRequested();

private:
	QDoubleSpinBox* m_proximityGateSpin;
	QDoubleSpinBox* m_parallelAngleSpin;
	QDoubleSpinBox* m_coplanarDistanceSpin;
	QDoubleSpinBox* m_minEdgeLengthSpin;
	QDoubleSpinBox* m_maxCornerDistanceSpin;
	QCheckBox* m_extendEdgesCheck;
	QPushButton* m_computeButton;
	QTableWidget* m_table;
	QLabel* m_statusLabel;
};
