#include "../include/RegularizeReportDialog.h"

#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace
{
	enum Column
	{
		ColumnPlane = 0,
		ColumnSnapTarget,
		ColumnDeviation,
		ColumnApply,
		ColumnCount
	};
}

RegularizeReportDialog::RegularizeReportDialog(std::vector<RegularizeReportRow> rows, QWidget* parent)
	: QDialog(parent)
	, m_rows(std::move(rows))
	, m_table(new QTableWidget(this))
{
	setWindowTitle(tr("Regularize Planes"));

	m_table->setColumnCount(ColumnCount);
	m_table->setHorizontalHeaderLabels({ tr("Plane"), tr("Snap target"), tr("Angle deviation before snap [deg]"), tr("Apply") });
	m_table->horizontalHeader()->setStretchLastSection(false);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionMode(QAbstractItemView::NoSelection);
	m_table->setRowCount(static_cast<int>(m_rows.size()));

	for (int row = 0; row < static_cast<int>(m_rows.size()); ++row)
	{
		const RegularizeReportRow& data = m_rows[static_cast<size_t>(row)];

		m_table->setItem(row, ColumnPlane, new QTableWidgetItem(data.planeName));
		m_table->setItem(row, ColumnSnapTarget, new QTableWidgetItem(data.snapTarget));
		m_table->setItem(row, ColumnDeviation, new QTableWidgetItem(QString::number(data.deviationDeg, 'f', 2)));

		// Default-on checkbox (task spec) -- the user opts individual rows OUT, not in.
		QTableWidgetItem* applyItem = new QTableWidgetItem();
		applyItem->setFlags((applyItem->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsEditable);
		applyItem->setCheckState(data.apply ? Qt::Checked : Qt::Unchecked);
		m_table->setItem(row, ColumnApply, applyItem);
	}
	m_table->resizeColumnsToContents();

	QLabel* explanation = new QLabel(
	    tr("These planes deviate slightly from exactly horizontal/vertical/orthogonal. Uncheck any "
	       "row that is real building skew rather than fit/sensor noise before applying."),
	    this);
	explanation->setWordWrap(true);

	QDialogButtonBox* buttons = new QDialogButtonBox(this);
	QPushButton* applyButton = buttons->addButton(tr("Apply"), QDialogButtonBox::AcceptRole);
	buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
	applyButton->setDefault(true);
	connect(applyButton, &QPushButton::clicked, this, &RegularizeReportDialog::onApplyClicked);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

	// B38 lesson: every widget added to a layout immediately, right here at construction time --
	// this dialog has no lazy/deferred-reparenting window of its own to begin with.
	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(explanation);
	mainLayout->addWidget(m_table);
	mainLayout->addWidget(buttons);
	resize(640, 320);
}

void RegularizeReportDialog::onApplyClicked()
{
	accept();
}

std::vector<RegularizeReportRow> RegularizeReportDialog::rows() const
{
	std::vector<RegularizeReportRow> result = m_rows;
	for (int row = 0; row < static_cast<int>(result.size()); ++row)
	{
		const QTableWidgetItem* applyItem = m_table->item(row, ColumnApply);
		result[static_cast<size_t>(row)].apply = applyItem && applyItem->checkState() == Qt::Checked;
	}
	return result;
}
