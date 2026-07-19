#include "../include/DefineWorkingFrameDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

DefineWorkingFrameDialog::DefineWorkingFrameDialog(const QString& defaultName, QWidget* parent)
	: QDialog(parent)
	, m_nameEdit(new QLineEdit(defaultName, this))
	, m_floorCentroidRadio(new QRadioButton(tr("Use floor centroid as origin"), this))
	, m_pickOriginRadio(new QRadioButton(tr("Pick origin point (click on the floor next)"), this))
	, m_defaultName(defaultName)
{
	setWindowTitle(tr("Define Working Frame"));

	// Default per Roadmap S2 spec: floor centroid, no extra click needed.
	m_floorCentroidRadio->setChecked(true);

	QLabel* explanation = new QLabel(
	    tr("Floor and wall facets picked. Name the new working frame and choose its origin."), this);
	explanation->setWordWrap(true);

	QDialogButtonBox* buttons = new QDialogButtonBox(this);
	QPushButton* okButton = buttons->addButton(tr("OK"), QDialogButtonBox::AcceptRole);
	buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
	okButton->setDefault(true);
	connect(okButton, &QPushButton::clicked, this, &DefineWorkingFrameDialog::onAccept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	// B38 lesson: every widget added to a layout immediately, right here at construction time.
	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(explanation);
	mainLayout->addWidget(new QLabel(tr("Name:"), this));
	mainLayout->addWidget(m_nameEdit);
	mainLayout->addWidget(m_floorCentroidRadio);
	mainLayout->addWidget(m_pickOriginRadio);
	mainLayout->addWidget(buttons);
}

void DefineWorkingFrameDialog::onAccept()
{
	accept();
}

QString DefineWorkingFrameDialog::frameName() const
{
	const QString trimmed = m_nameEdit->text().trimmed();
	return trimmed.isEmpty() ? m_defaultName : trimmed;
}

bool DefineWorkingFrameDialog::useFloorCentroidOrigin() const
{
	return m_floorCentroidRadio->isChecked();
}
