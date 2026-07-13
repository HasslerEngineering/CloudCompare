#include "../include/EvaluationController.h"
#include "../include/EvaluationAdapter.h"
#include "../include/EvaluationDialog.h"

// P09 point 2: "Facets/Planes via PlanarEntityAdapter-Logik erkennen" -- reuses
// PlanarEntityAdapter::collect()'s existing recursive-selection/dedup logic (TrimRelations)
// rather than re-implementing a second DB-selection walker; only the facets are kept (ccPlane
// entities in the selection are silently ignored -- this tab evaluates trimmed/original facets,
// not raw seed-plane rectangles, per the P08/EvaluationAdapter API which takes ccFacet* only).
#include <PlanarEntityAdapter.h>

#include <ccFacet.h>
#include <ccHObject.h>
#include <ccMainAppInterface.h>
#include <ccPointCloud.h>

#include <QFileDialog>
#include <QFileInfo>
#include <QIODevice>
#include <QFile>
#include <QMainWindow>
#include <QString>

#include <sstream>
#include <iomanip>

EvaluationController::EvaluationController(QObject* parent)
	: QObject(parent)
	, m_app(nullptr)
	, m_dialog(nullptr)
{
}

void EvaluationController::setMainAppInterface(ccMainAppInterface* app)
{
	m_app = app;
}

void EvaluationController::ensureDialog()
{
	if (m_dialog)
	{
		return;
	}

	m_dialog = new EvaluationDialog(m_app ? m_app->getMainWindow() : nullptr);
	connect(m_dialog, &EvaluationDialog::computeRequested, this, &EvaluationController::onComputeRequested);
	connect(m_dialog, &EvaluationDialog::exportCsvRequested, this, &EvaluationController::onExportCsvRequested);
}

EvaluationDialog* EvaluationController::activateForEmbedding()
{
	if (!m_app)
	{
		return nullptr;
	}

	ensureDialog();
	return m_dialog;
}

void EvaluationController::abortActiveGestureForTabSwitch()
{
	// P09 point 4: no interaction mode on this tab -- nothing to abort. See header doc comment.
}

namespace
{
	//! Same recursive-selection-to-facets extraction as PlanarEntityAdapter::collect(), filtered
	//! to ccFacet (ccPlane entities in the selection are silently skipped -- see this file's
	//! top-of-file doc comment).
	std::vector<ccFacet*> collectSelectedFacets(ccMainAppInterface* app)
	{
		std::vector<ccFacet*> facets;
		if (!app)
		{
			return facets;
		}

		const std::vector<PlanarEntityAdapter::CollectedEntity> collected =
			PlanarEntityAdapter::collect(app->getSelectedEntities());
		facets.reserve(collected.size());
		for (const PlanarEntityAdapter::CollectedEntity& item : collected)
		{
			if (item.entity && item.entity->isA(CC_TYPES::FACET))
			{
				facets.push_back(static_cast<ccFacet*>(item.entity));
			}
		}
		return facets;
	}

	//! Same full-precision real formatting as DxfCsvBuilder.cpp's own formatReal() (duplicated
	//! literal on purpose -- this controller stays independent of TrimRelations' internal export
	//! module, only consuming its documented CSV CONVENTIONS, not its private code, per P09 point 2
	//! "DxfCsvBuilder pruefen und uebernehmen, NICHT dessen Code duplizieren, wenn ein Helfer
	//! wiederverwendbar ist" -- DxfCsvBuilder itself exposes no facet-metrics-shaped helper to
	//! reuse, only the whole-CSV buildFacetCsv(std::vector<PlanarSurface>&), which does not fit
	//! this table's columns; the CONVENTIONS -- RFC 4180 quoting, decimal point, UTF-8 -- are what
	//! is reused here).
	std::string formatReal(double value)
	{
		std::ostringstream oss;
		oss << std::setprecision(17) << value;
		return oss.str();
	}

	//! Same RFC 4180 quoting convention as DxfCsvBuilder.cpp's csvQuote() (always quote, double
	//! internal quotes) -- facet names can contain commas (auto " (trimmed)" suffixes).
	std::string csvQuote(const std::string& value)
	{
		std::string out;
		out.reserve(value.size() + 2);
		out.push_back('"');
		for (char c : value)
		{
			if (c == '"')
			{
				out.push_back('"');
			}
			out.push_back(c);
		}
		out.push_back('"');
		return out;
	}
}

void EvaluationController::onComputeRequested()
{
	if (!m_app || !m_dialog)
	{
		return;
	}

	const std::vector<ccFacet*> facets = collectSelectedFacets(m_app);
	if (facets.empty())
	{
		// P09 point 5: empty selection / selection without facets -> status-line message, no
		// dialog spam.
		const QString msg = QObject::tr("Compute distances: select at least one facet first.");
		m_dialog->setStatusMessage(msg);
		m_dialog->setTableRows({});
		return;
	}

	EvaluationParams params;
	params.maxDistance = m_dialog->maxDistance();
	params.contourTolerance = 0.0;

	const std::vector<EvaluationAdapter::FacetEvaluationOutcome> outcomes =
		EvaluationAdapter::evaluateSelectedFacets(facets, m_app->dbRootObject(), params, m_app);

	std::vector<EvaluationTableRow> rows;
	rows.reserve(outcomes.size());
	std::size_t totalPoints = 0;
	for (const EvaluationAdapter::FacetEvaluationOutcome& outcome : outcomes)
	{
		EvaluationTableRow row;
		row.name = outcome.facet ? outcome.facet->getName() : QObject::tr("<unknown facet>");
		row.facetUid = outcome.facet ? outcome.facet->getUniqueID() : 0;
		row.pointCount = outcome.metrics.count;
		row.rms = outcome.metrics.rms;
		row.mean = outcome.metrics.mean;
		row.maxAbsolute = outcome.metrics.maxAbsolute;
		totalPoints += outcome.metrics.count;
		rows.push_back(row);
	}
	m_dialog->setTableRows(rows);

	// P09 point 3: "Evaluated N facets against M points." -- N = facets in this run, M = the total
	// number of in-scope points across all of them (not the scanned scene's total point count --
	// that number is not meaningful here, the whole point of scoping is that most of the scene is
	// NOT in scope).
	const QString msg = QObject::tr("Evaluated %1 facet(s) against %2 point(s).")
	                         .arg(outcomes.size())
	                         .arg(totalPoints);
	m_dialog->setStatusMessage(msg);
	if (m_app)
	{
		m_app->dispToConsole(QStringLiteral("[EvaluationController] ") + msg, ccMainAppInterface::STD_CONSOLE_MESSAGE);
		// B36: refreshAll() only repaints windows whose 'toBeRefreshed' flag was set -- now true for
		// every touched cloud thanks to EvaluationAdapter::evaluateSelectedFacets()'s new
		// prepareDisplayForRefresh() call (see that function's B36 comment). updateUI() additionally
		// refreshes the Properties panel/DB tree so a currently-displayed "Meta data"/SF entry for a
		// touched cloud doesn't lag behind either.
		m_app->refreshAll();
		m_app->updateUI();
	}
}

void EvaluationController::onExportCsvRequested()
{
	if (!m_dialog)
	{
		return;
	}

	const std::vector<EvaluationTableRow>& rows = m_dialog->tableRows();
	if (rows.empty())
	{
		const QString msg = QObject::tr("Export CSV: nothing to export -- run Compute distances first.");
		m_dialog->setStatusMessage(msg);
		return;
	}

	const QString filename = QFileDialog::getSaveFileName(m_dialog, QObject::tr("Export CSV"), QString(),
	                                                        QObject::tr("CSV (*.csv)"));
	if (filename.isEmpty())
	{
		return; // user cancelled -- no status message needed (same convention as onExportDxfRequested()).
	}

	// P09 point 2: same conventions as DxfCsvBuilder (decimal point, UTF-8, RFC 4180 quoting) --
	// columns = table columns (Name, Point count, RMS, Mean, Max) + Facet UID.
	std::ostringstream out;
	out << "Name,FacetUID,PointCount,RMS,Mean,Max\n";
	for (const EvaluationTableRow& row : rows)
	{
		out << csvQuote(row.name.toStdString()) << ','
		    << row.facetUid << ','
		    << row.pointCount << ','
		    << formatReal(row.rms) << ','
		    << formatReal(row.mean) << ','
		    << formatReal(row.maxAbsolute) << '\n';
	}

	QFile file(filename);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		const QString msg = QObject::tr("Export CSV failed: could not open '%1' for writing.")
		                         .arg(QFileInfo(filename).fileName());
		m_dialog->setStatusMessage(msg);
		return;
	}
	const std::string csv = out.str();
	file.write(csv.data(), static_cast<qint64>(csv.size()));
	file.close();

	const QString msg = QObject::tr("Export CSV: %1 row(s) -> '%2'.")
	                         .arg(rows.size())
	                         .arg(QFileInfo(filename).fileName());
	m_dialog->setStatusMessage(msg);
	if (m_app)
	{
		m_app->dispToConsole(QStringLiteral("[EvaluationController] ") + msg, ccMainAppInterface::STD_CONSOLE_MESSAGE);
	}
}
