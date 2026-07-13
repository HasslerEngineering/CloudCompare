#pragma once

// E1c (P09): the Evaluation tab's controller -- same role as SeededPlanePlugin/qPlaneRelations for
// their tabs, but deliberately a PLAIN QObject (not a ccStdPluginInterface): this tab has no
// interaction mode/gesture of its own to register (P09 point 4 -- no picking), so none of
// ccStdPluginInterface's convenience machinery (QAction/getIcon()/getDescription() etc.) is
// actually needed here. Owns the EvaluationDialog, drives EvaluationAdapter::
// evaluateSelectedFacets() on "Compute distances", and handles the CSV export.

#include <QObject>
#include <QPointer>

class ccMainAppInterface;
class EvaluationDialog;

class EvaluationController : public QObject
{
	Q_OBJECT

public:
	explicit EvaluationController(QObject* parent = nullptr);

	void setMainAppInterface(ccMainAppInterface* app);

	//! Same "already embedded -> just return the existing widget" precedent as
	//! SeededPlanePlugin::activateForEmbedding()/qPlaneRelations::activateForEmbedding() -- BUT
	//! unlike those two, this tab has NO selection guard of its own (P09: the facet source is
	//! whatever is selected at "Compute distances" time, not at embed time) -- so this never
	//! returns nullptr once `m_app` is set. Returns nullptr only if setMainAppInterface() was
	//! never called.
	EvaluationDialog* activateForEmbedding();

	//! P09 point 4: the Evaluation tab has no interaction mode/gesture (no picking) -- so there is
	//! nothing to abort on a tab switch. Kept as a no-op method (rather than omitted) so the
	//! wrapper's three tabs stay symmetric (mirrors SeededPlanePlugin::
	//! abortActiveGestureForTabSwitch()/qPlaneRelations::abortActiveGestureForTabSwitch()) and so a
	//! future interaction mode (should one ever become necessary) has an obvious place to hook in
	//! -- see docs/prompts/P09-e1c-evaluation-ui.md point 4 (a real mode would need a STOPP first).
	void abortActiveGestureForTabSwitch();

private slots:
	void onComputeRequested();
	void onExportCsvRequested();

private:
	void ensureDialog();

	ccMainAppInterface* m_app;
	QPointer<EvaluationDialog> m_dialog;
};
