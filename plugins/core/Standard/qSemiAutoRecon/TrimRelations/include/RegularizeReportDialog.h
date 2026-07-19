#pragma once

// S1: mandatory two-stage report/confirm dialog for "Regularize planes..." (Johannes,
// 2026-07-19 -- "Der Report ist Pflicht: der Nutzer muss Rauschen [...] von echter
// Bauwerksschiefe [...] unterscheiden koennen"). Shown AFTER PlaneRegularizer::computeProposals()
// has analyzed the current selection and BEFORE anything in the scene is touched -- "Apply"
// mutates only the checked rows, "Cancel"/closing the dialog changes nothing at all.

#include <QDialog>
#include <QString>

#include <vector>

class QTableWidget;

//! One report row -- one PlaneRegularizer::RegularizerSnapProposal, presentation-only.
struct RegularizeReportRow
{
	//! qPlaneRelations-side identifier (the same `id` PlaneRegularizer::RegularizerSnapProposal
	//! carries) -- lets the caller map an applied row back to its source entity/proposal after
	//! exec() without re-deriving anything from display strings.
	int id = -1;
	QString planeName;
	//! e.g. "Horizontal", "Vertical (leads family)", "Vertical (family of 'Wall A')".
	QString snapTarget;
	double deviationDeg = 0.0;
	//! Default checked (task spec) -- the user opts individual rows OUT, not in.
	bool apply = true;
};

//! Small, self-contained QDialog (B38 lesson: every widget goes straight into a layout at
//! construction time -- this dialog is always built fresh per invocation and never reparented
//! later, so there is no lazy-window "ghost widget" risk to begin with, but the discipline is
//! followed anyway for consistency with the rest of this plugin).
class RegularizeReportDialog : public QDialog
{
	Q_OBJECT

public:
	//! `rows` is taken by value and re-emitted (with each row's checkbox state as the user left
	//! it) via rows() once exec() returns QDialog::Accepted ("Apply" was clicked).
	explicit RegularizeReportDialog(std::vector<RegularizeReportRow> rows, QWidget* parent = nullptr);

	//! Only meaningful after exec() == QDialog::Accepted -- reads back each row's current
	//! checkbox state (apply/skip) from the table.
	std::vector<RegularizeReportRow> rows() const;

private slots:
	void onApplyClicked();

private:
	std::vector<RegularizeReportRow> m_rows;
	QTableWidget* m_table;
};
