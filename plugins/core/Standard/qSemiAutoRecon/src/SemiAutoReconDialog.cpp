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
	, m_trimRelationsPlaceholder(nullptr)
	, m_seededPlanesEmbedded(false)
	, m_trimRelationsEmbedded(false)
	, m_previousTabIndex(kSeededPlanesTabIndex)
{
	setWindowTitle(tr("Semi-Automatic Surface Reconstruction"));
	setAttribute(Qt::WA_DeleteOnClose, false);
	resize(800, 500);

	m_seededPlanesPlaceholder = makePlaceholderPage(m_tabs, tr("Loading..."));
	m_tabs->addTab(m_seededPlanesPlaceholder, tr("Seeded Planes"));
	m_trimRelationsPlaceholder = makePlaceholderPage(m_tabs, tr("Loading..."));
	m_tabs->addTab(m_trimRelationsPlaceholder, tr("Trim && Relations"));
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

void SemiAutoReconDialog::embedTrimRelationsTab(QWidget* trimRelationsWidget)
{
	if (!trimRelationsWidget || m_trimRelationsEmbedded)
	{
		return;
	}

	const int index = m_tabs->indexOf(m_trimRelationsPlaceholder);
	if (index < 0)
	{
		return;
	}

	m_tabs->removeTab(index);
	delete m_trimRelationsPlaceholder;
	m_trimRelationsPlaceholder = nullptr;

	m_tabs->insertTab(kTrimRelationsTabIndex, trimRelationsWidget, tr("Trim && Relations"));
	m_trimRelationsEmbedded = true;
}

void SemiAutoReconDialog::activateSeededPlanesTab()
{
	m_tabs->setCurrentIndex(kSeededPlanesTabIndex);
}

void SemiAutoReconDialog::activateTrimRelationsTab()
{
	m_tabs->setCurrentIndex(kTrimRelationsTabIndex);
}

void SemiAutoReconDialog::onCurrentTabChanged(int index)
{
	// M2/V61: evaluate against the tab we're LEAVING (tracked separately, see this class'
	// header doc comment for m_previousTabIndex), not the tab we're entering -- a bare
	// "index != kSeededPlanesTabIndex" check would have wrongly fired leavingSeededPlanesTab()
	// on every tab-3-to-tab-2 switch too, and never fired leavingTrimRelationsTab() at all.
	if (m_previousTabIndex == kSeededPlanesTabIndex)
	{
		emit leavingSeededPlanesTab();
	}
	else if (m_previousTabIndex == kTrimRelationsTabIndex)
	{
		emit leavingTrimRelationsTab();
	}
	m_previousTabIndex = index;
}

void SemiAutoReconDialog::closeEvent(QCloseEvent* event)
{
	emit aboutToClose();
	QDialog::closeEvent(event);
}
