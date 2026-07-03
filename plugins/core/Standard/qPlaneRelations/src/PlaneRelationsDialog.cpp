#include "../include/PlaneRelationsDialog.h"

#include <QLabel>
#include <QVBoxLayout>

PlaneRelationsDialog::PlaneRelationsDialog(QWidget* parent)
	: QDialog(parent)
	, m_statusLabel(new QLabel(this))
{
	setWindowTitle(tr("Plane Relations"));

	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->addWidget(m_statusLabel);
}

void PlaneRelationsDialog::setStatusMessage(const QString& message)
{
	m_statusLabel->setText(message);
}
