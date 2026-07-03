#pragma once

#include <QDialog>

class QLabel;

class PlaneRelationsDialog : public QDialog
{
	Q_OBJECT

public:
	explicit PlaneRelationsDialog(QWidget* parent = nullptr);

	void setStatusMessage(const QString& message);

private:
	QLabel* m_statusLabel;
};
