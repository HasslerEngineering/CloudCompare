#pragma once

// S0 (2026-07-19): JSON-based configuration mechanism for qSemiAutoRecon's plugin-wide default
// values (all three tabs -- Seeded Planes, Trim & Relations, Evaluation) plus named presets for
// the Seeded Planes tab only (task spec point 2: "NUR im Reiter 1 zusaetzlich benannte
// PRESETS"). Lives at this (top-level qSemiAutoRecon) layer rather than under SeededPlanes/
// TrimRelations/Evaluation because it is used by all three tab dialogs symmetrically --
// qSemiAutoReconPlugin::doAction() is the natural owner/caller (see that method).
//
// Qt-bound (QVariantMap/QJsonDocument/QStandardPaths) by design (task spec: "Sie ist Qt-gebunden
// (UI-Schicht)") -- the existing CC-/Qt-free test executables (SeededPlanePluginTests,
// qPlaneRelationsTests, EvaluationEngineTests) therefore cannot exercise this class; the
// documented compensating control is a thorough manual checklist plus defensive error paths that
// never throw/crash (see docs/config.md and docs/session-handoff.md "S0 umgesetzt").

#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <vector>

class QJsonObject;

//! One named Seeded-Planes-only preset (S0 point 2): 'values' is a POSSIBLY PARTIAL map of
//! SeededPlaneDialog config keys (see docs/config.md's key reference table) -- keys missing from
//! 'values' fall back to PluginConfig::seededPlanesDefaults(), and keys missing from THAT fall
//! back to the dialog's own code defaults. Resolution order is entirely SeededPlaneDialog's job
//! (PluginConfig only hands over key/value pairs, per the task's "der Config-Loader kennt nur
//! Key/Wert-Paare je Reiter" design decision).
struct SeededPlanesPresetEntry
{
	QString name;
	QVariantMap values;
};

//! Loads qSemiAutoRecon's single JSON config file. One instance is created and load()ed on every
//! qSemiAutoReconPlugin::doAction() activation (S0 "Lade-Zeitpunkt: bei jedem Oeffnen des
//! Plugin-Dialogs") -- no qCC restart needed to pick up an edited file, just close and reopen the
//! plugin dialog.
class PluginConfig
{
public:
	PluginConfig() = default;

	//! Resolves the config file path (QStandardPaths::AppDataLocation + "/qSemiAutoRecon/
	//! config.json"), logs it via ccLog::Print on EVERY call (S0 requirement: the resolved path
	//! must always be visible in the console, not just on first run), creates a template file
	//! there if none exists yet (S0 "Template-Erzeugung"), then parses it. A missing/unreadable/
	//! malformed file leaves every defaults map and the presets list empty -- callers therefore
	//! silently keep whatever code defaults are already set on their widgets (S0 "Robustheit":
	//! never crashes, never blocks the dialog from opening).
	void load();

	//! The resolved path this instance loaded from (or attempted to), valid after load(). Also
	//! shown in the Seeded Planes preset dropdown's tooltip.
	const QString& filePath() const { return m_filePath; }

	//! Seeded Planes tab's "defaults" section (S0 point 1), already filtered to known keys (any
	//! unknown key was warned about via ccLog::Warning and dropped during load()). Empty if the
	//! file was missing/malformed/had no "defaults.seededPlanes" object.
	const QVariantMap& seededPlanesDefaults() const { return m_seededPlanesDefaults; }
	//! Same idea, Trim & Relations tab ("defaults.trimRelations").
	const QVariantMap& trimRelationsDefaults() const { return m_trimRelationsDefaults; }
	//! Same idea, Evaluation tab ("defaults.evaluation").
	const QVariantMap& evaluationDefaults() const { return m_evaluationDefaults; }

	//! Seeded Planes tab's named presets (S0 point 2), in file order. Empty if the file was
	//! missing/malformed/had no "seededPlanesPresets" array.
	const std::vector<SeededPlanesPresetEntry>& seededPlanesPresets() const { return m_seededPlanesPresets; }

private:
	static QString resolveConfigFilePath();
	//! Writes a fresh template file at 'path' containing every current code default (S0
	//! "Template-Erzeugung") plus two example presets -- best-effort (a write failure is logged
	//! via ccLog::Warning and otherwise ignored; load() still proceeds to try to read back
	//! whatever exists afterwards, if anything).
	static void writeTemplateFile(const QString& path);
	//! Converts a JSON object into a QVariantMap containing only entries whose key is in
	//! 'knownKeys' -- any other key is logged via ccLog::Warning (S0 "Unbekannte Keys -> Warning +
	//! ignorieren") and dropped. 'context' names the JSON location for the warning message (e.g.
	//! "defaults.seededPlanes").
	static QVariantMap filterKnownKeys(const QJsonObject& object, const QStringList& knownKeys, const QString& context);

	QString m_filePath;
	QVariantMap m_seededPlanesDefaults;
	QVariantMap m_trimRelationsDefaults;
	QVariantMap m_evaluationDefaults;
	std::vector<SeededPlanesPresetEntry> m_seededPlanesPresets;
};
