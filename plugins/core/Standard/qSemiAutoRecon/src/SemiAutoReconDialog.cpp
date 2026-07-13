#include "../include/SemiAutoReconDialog.h"

#include <QCloseEvent>
#include <QDockWidget>
#include <QLabel>
#include <QMainWindow>
#include <QShowEvent>
#include <QTabWidget>
#include <QVBoxLayout>

namespace
{
	//! Simple placeholder page shown until a tab's real controller embeds its widget (M1/M2/E1c:
	//! only used transiently, right after construction, until doAction() embeds all three tabs on
	//! the very first activation). English per the repo's "new UI strings are English" M1
	//! convention.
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
	, m_evaluationPlaceholder(nullptr)
	, m_seededPlanesEmbedded(false)
	, m_trimRelationsEmbedded(false)
	, m_evaluationEmbedded(false)
	, m_previousTabIndex(kSeededPlanesTabIndex)
	, m_hasPositionedOnce(false)
{
	setWindowTitle(tr("Semi-Automatic Surface Reconstruction"));
	setAttribute(Qt::WA_DeleteOnClose, false);
	// U1: no more explicit resize(800, 500) here -- with all three tabs' large tables now
	// extracted into their own on-demand windows (SeededPlaneDialog/PlaneRelationsDialog/
	// EvaluationDialog, each already fixed-size via their own mainLayout->setSizeConstraint()),
	// this outer wrapper's own layout below is given the same SetFixedSize constraint instead,
	// so its size simply follows whichever embedded tab widget is largest (see the mainLayout
	// setup below, after the QTabWidget is fully populated).

	m_seededPlanesPlaceholder = makePlaceholderPage(m_tabs, tr("Loading..."));
	m_tabs->addTab(m_seededPlanesPlaceholder, tr("Seeded Planes"));
	m_trimRelationsPlaceholder = makePlaceholderPage(m_tabs, tr("Loading..."));
	m_tabs->addTab(m_trimRelationsPlaceholder, tr("Trim && Relations"));
	// E1c (P09): real content now embeds here too (embedEvaluationTab()) -- this placeholder is
	// only ever shown transiently, before the first doAction() activation.
	m_evaluationPlaceholder = makePlaceholderPage(m_tabs, tr("Loading..."));
	m_tabs->addTab(m_evaluationPlaceholder, tr("Evaluation"));

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->addWidget(m_tabs);
	// U1/P14 point 2: fixes this dialog's size to the QTabWidget's sizeHint() -- QStackedLayout
	// (which QTabWidget uses internally) reports the MAXIMUM sizeHint() across ALL its pages by
	// default, not just the current one (a well-known Qt convention -- it's why a plain
	// QTabWidget traditionally does NOT visibly shrink/grow when switching to a smaller/larger
	// tab; people who want per-tab sizing have to work around this default, not enable it).
	// Decision (P14 point 2, "Tab-Wechsel darf die Groesse anpassen oder auf das Maximum der
	// drei Reiter fixieren"): fix to the MAXIMUM of the three tabs. Rationale: switching tabs
	// with the window silently resizing itself each time is the more distracting/less "ruhig"
	// of the two options, especially right next to the DB-tree sidebar (P14 point 3) where a
	// growing/shrinking window could visually jump around the dock's edge; a single, stable
	// footprint sized for the largest tab is calmer and costs nothing extra here (SetFixedSize
	// + QStackedLayout's own default max-of-all-pages sizeHint() alone achieve it, no bespoke
	// per-tab max-size bookkeeping needed). Preferred over a hard setFixedSize() call (P14 point
	// 2) so this keeps tracking legitimate future content changes (e.g. a longer translated tab
	// label, or T28/P12 growing the seed table's demand window's OWN size -- which does not
	// affect this outer dialog at all now that the table lives in a separate window).
	mainLayout->setSizeConstraint(QLayout::SetFixedSize);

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

void SemiAutoReconDialog::embedEvaluationTab(QWidget* evaluationWidget)
{
	if (!evaluationWidget || m_evaluationEmbedded)
	{
		return;
	}

	const int index = m_tabs->indexOf(m_evaluationPlaceholder);
	if (index < 0)
	{
		return;
	}

	m_tabs->removeTab(index);
	delete m_evaluationPlaceholder;
	m_evaluationPlaceholder = nullptr;

	m_tabs->insertTab(kEvaluationTabIndex, evaluationWidget, tr("Evaluation"));
	m_evaluationEmbedded = true;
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
	else if (m_previousTabIndex == kEvaluationTabIndex)
	{
		emit leavingEvaluationTab();
	}
	m_previousTabIndex = index;
}

void SemiAutoReconDialog::showEvent(QShowEvent* event)
{
	QDialog::showEvent(event);

	if (!m_hasPositionedOnce)
	{
		// P14 point 3: only the FIRST show() of this dialog INSTANCE's lifetime positions the
		// window -- a user-moved position must be respected on every subsequent re-activation
		// (qSemiAutoReconPlugin::doAction() calls show() again each time the plugin's QAction is
		// triggered, on the SAME kept-alive m_dialog instance, see that method's own doc
		// comment). No persistence across qCC sessions is intended (P14 point 3) -- a fresh qCC
		// process constructs a fresh SemiAutoReconDialog, so m_hasPositionedOnce naturally starts
		// false again then, no extra bookkeeping needed.
		positionOverDbTreeSidebar();
		m_hasPositionedOnce = true;
	}
}

void SemiAutoReconDialog::positionOverDbTreeSidebar()
{
	// V-step result (P14): the DB-tree dock's object name is "DockableDBTree"
	// (qCC/ui_templates/mainWindow.ui), left-docked by default (dockWidgetArea=1 ==
	// Qt::LeftDockWidgetArea). Reached from a plugin only via QMainWindow::findChild() -- qCC
	// does not expose it through any plugin-facing interface, so this is the intended lookup
	// path (parentWidget() here is whatever qSemiAutoReconPlugin::ensureDialog() passed as this
	// dialog's parent, i.e. m_app->getMainWindow()).
	QWidget* mainWindow = parentWidget();
	if (mainWindow)
	{
		if (QDockWidget* dbTreeDock = mainWindow->findChild<QDockWidget*>(QStringLiteral("DockableDBTree")))
		{
			move(dbTreeDock->mapToGlobal(QPoint(0, 0)));
			return;
		}
	}

	// Fallback (P14 V-step, "falls nicht robust auffindbar"): top-left corner of the main
	// window's client area -- deliberately the SAME fallback whether mainWindow itself is null
	// (should not happen in practice, doAction() requires m_app) or the dock just isn't found by
	// that object name (e.g. a future qCC UI refactor renames/removes it).
	if (mainWindow)
	{
		move(mainWindow->mapToGlobal(QPoint(0, 0)));
	}
}

void SemiAutoReconDialog::closeEvent(QCloseEvent* event)
{
	emit aboutToClose();
	QDialog::closeEvent(event);
}
