#pragma once

// S2: small modal dialog shown after the "Define frame" gesture's second click (wall facet) --
// Johannes' 2026-07-19 "einfachste saubere Loesung": name + origin choice, no separate step for
// each. Same self-contained-QDialog-with-everything-in-its-constructor-layout convention as
// RegularizeReportDialog (B38 lesson, followed here even though this dialog is likewise always
// built fresh per invocation and never reparented).

#include <QDialog>
#include <QString>

class QLineEdit;
class QRadioButton;

class DefineWorkingFrameDialog : public QDialog
{
	Q_OBJECT

public:
	//! `defaultName` pre-fills the name field (e.g. "Frame 1", "Frame 2", ... -- the next unused
	//! auto-numbered name, computed by the caller from the existing Working Frames root).
	explicit DefineWorkingFrameDialog(const QString& defaultName, QWidget* parent = nullptr);

	//! Only meaningful after exec() == QDialog::Accepted. Never empty (falls back to the
	//! constructor's `defaultName` if the user clears the field -- see onAccept()).
	QString frameName() const;

	//! true: origin = floor centroid (finalize immediately, no further click). false: origin =
	//! caller must wait for one more click (a point on the floor), see
	//! qPlaneRelations::handleDefineFramePick()'s m_frameAwaitingOrigin state.
	bool useFloorCentroidOrigin() const;

private slots:
	void onAccept();

private:
	QLineEdit* m_nameEdit;
	QRadioButton* m_floorCentroidRadio;
	QRadioButton* m_pickOriginRadio;
	QString m_defaultName;
};
