#include "../include/SemiAutoReconDialog.h"

#include <QCloseEvent>
#include <QLabel>
#include <QTabWidget>
#include <QVBoxLayout>

namespace
{
	//! Simple placeholder page for the not-yet-implemented tabs (M2 "Trim & Relations", M3
	//! "Evaluation"). English per the repo's "new UI strings are English" M1 convention.
	QWidget* makePlaceholderPage(QWidget* parent, const QString& text)
	{
		QWidget* page = new QWidget(parent);
		QVBoxLayout* layout = new QVBoxLayout(page);
		QLabel* label = new QLabel(text, page);
		label->setWordWrap(true);
		label->setAlignment(Qt::AlignCenter);
		layout->addStretch();
		layout->addWidget(label);
		layout->addStretch();
		return page;
	}
}

SemiAutoReconDialog::SemiAutoReconDialog(QWidget* parent)
	// Same non-modal tool-dialog pattern as both pre-merge dialogs (AGENTS.md T18): QDialog(
	// parent, Qt::Tool), not a plain QDialog(parent).
	: QDialog(parent, Qt::Tool)
	, m_tabs(new QTabWidget(this))
	, m_seededPlanesPlaceholder(nullptr)
	, m_seededPlanesEmbedded(false)
{
	setWindowTitle(tr("Semi-Automatic Surface Reconstruction"));
	setAttribute(Qt::WA_DeleteOnClose, false);
	resize(800, 500);

	m_seededPlanesPlaceholder = makePlaceholderPage(m_tabs, tr("Loading..."));
	m_tabs->addTab(m_seededPlanesPlaceholder, tr("Seeded Planes"));
	m_tabs->addTab(makePlaceholderPage(m_tabs, tr("Trim & Relations -- not migrated to this plugin yet.\n"
	                                               "Use the separate qPlaneRelations plugin for now.")),
	               tr("Trim && Relations"));
	m_tabs->addTab(makePlaceholderPage(m_tabs, tr("Evaluation -- not implemented yet (planned: scoped "
	                                               "cloud-to-facet distances as a scalar field, per-facet "
	                                               "metrics, report/CSV export).")),
	               tr("Evaluation"));

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(m_tabs);

	connect(m_tabs, &QTabWidget::currentChanged, this, &SemiAutoReconDialog::onCurrentTabChanged);
}

void SemiAutoReconDialog::embedSeededPlanesTab(QWidget* seededPlanesWidget)
{
	if (!seededPlanesWidget || m_seededPlanesEmbedded)
	{
		return;
	}

	const int index = m_tabs->indexOf(m_seededPlanesPlaceholder);
	if (index < 0)
	{
		return;
	}

	m_tabs->removeTab(index);
	delete m_seededPlanesPlaceholder;
	m_seededPlanesPlaceholder = nullptr;

	m_tabs->insertTab(kSeededPlanesTabIndex, seededPlanesWidget, tr("Seeded Planes"));
	m_seededPlanesEmbedded = true;
}

void SemiAutoReconDialog::activateSeededPlanesTab()
{
	m_tabs->setCurrentIndex(kSeededPlanesTabIndex);
}

void SemiAutoReconDialog::onCurrentTabChanged(int index)
{
	if (index != kSeededPlanesTabIndex)
	{
		emit leavingSeededPlanesTab();
	}
}

void SemiAutoReconDialog::closeEvent(QCloseEvent* event)
{
	emit aboutToClose();
	QDialog::closeEvent(event);
}
