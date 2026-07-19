#include "../include/PluginConfig.h"

#include <ccLog.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QStandardPaths>

namespace
{
	constexpr const char* kLogPrefix = "[qSemiAutoRecon][PluginConfig]";

	//! S0: the full set of Seeded Planes tab config keys (SeededPlaneDialog::applyConfigDefaults(),
	//! also used to filter/validate "defaults.seededPlanes" and every seededPlanesPresets[] entry).
	//! Keep in sync with SeededPlaneDialog.cpp's applyConfigDefaults() and docs/config.md's key
	//! reference table.
	const QStringList& seededPlanesKnownKeys()
	{
		static const QStringList keys = {
			QStringLiteral("seedRadius"),
			QStringLiteral("pickTolerancePx"),
			QStringLiteral("showMarkers"),
			QStringLiteral("regionGrowingEnabled"),
			QStringLiteral("growthRadius"),
			QStringLiteral("maxNormalDistance"),
			QStringLiteral("maxNormalAngleDeg"),
			QStringLiteral("maxArea"),
			QStringLiteral("adaptiveRefit"),
			QStringLiteral("maxSeedOffset"),
			QStringLiteral("rmsColorGreenThresholdMm"),
			QStringLiteral("rmsColorRedThresholdMm"),
			QStringLiteral("sphereColorMode")
		};
		return keys;
	}

	//! S0: Trim & Relations tab config keys (PlaneRelationsDialog::applyConfigDefaults()). Keep in
	//! sync with PlaneRelationsDialog.cpp and docs/config.md.
	const QStringList& trimRelationsKnownKeys()
	{
		static const QStringList keys = {
			QStringLiteral("proximityGate"),
			QStringLiteral("parallelAngleToleranceDeg"),
			QStringLiteral("coplanarDistanceTolerance"),
			QStringLiteral("minEdgeLength"),
			QStringLiteral("maxCornerDistance"),
			QStringLiteral("extendEdges"),
			QStringLiteral("hidePointClouds"),
			QStringLiteral("hidePlanes"),
			QStringLiteral("trimBothSides"),
			QStringLiteral("trimAllSurfaces"),
			QStringLiteral("includeFacetOutlines"),
			QStringLiteral("exportCsvCompanion"),
			QStringLiteral("holeDiameterMm"),
			// S1: "Snap tolerance [deg]" (PlaneRelationsDialog::snapToleranceDeg(), Roadmap S1 --
			// the JSON mechanism itself was already introduced by S0, this only adds one more key).
			QStringLiteral("snapToleranceDeg")
		};
		return keys;
	}

	//! S0: Evaluation tab config keys (EvaluationDialog::applyConfigDefaults()). Keep in sync with
	//! EvaluationDialog.cpp and docs/config.md.
	const QStringList& evaluationKnownKeys()
	{
		static const QStringList keys = {
			QStringLiteral("maxDistance"),
			QStringLiteral("warnRmsThreshold")
		};
		return keys;
	}
}

QString PluginConfig::resolveConfigFilePath()
{
	const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	return QDir(base).filePath(QStringLiteral("qSemiAutoRecon/config.json"));
}

QVariantMap PluginConfig::filterKnownKeys(const QJsonObject& object, const QStringList& knownKeys, const QString& context)
{
	QVariantMap result;
	for (auto it = object.constBegin(); it != object.constEnd(); ++it)
	{
		if (knownKeys.contains(it.key()))
		{
			result.insert(it.key(), it.value().toVariant());
		}
		else
		{
			ccLog::Warning(QString("%1 Unknown key '%2' in %3 -- ignored.").arg(kLogPrefix, it.key(), context));
		}
	}
	return result;
}

void PluginConfig::writeTemplateFile(const QString& path)
{
	// S0 "Template-Erzeugung": every value below matches the CURRENT code default in the
	// corresponding dialog constructor (SeededPlaneDialog.cpp/PlaneRelationsDialog.cpp/
	// EvaluationDialog.cpp) at the time this was written -- kept in sync manually (small,
	// deliberately scoped task per the task spec, no single source of truth mechanism
	// introduced). Units match what each spinbox DISPLAYS (S0 "Prinzip der geringsten
	// Ueberraschung"), documented per-key in docs/config.md.
	QJsonObject seededPlanes;
	seededPlanes[QStringLiteral("seedRadius")] = 0.1;
	seededPlanes[QStringLiteral("pickTolerancePx")] = 10;
	seededPlanes[QStringLiteral("showMarkers")] = true;
	seededPlanes[QStringLiteral("regionGrowingEnabled")] = true;
	seededPlanes[QStringLiteral("growthRadius")] = 0.0;
	seededPlanes[QStringLiteral("maxNormalDistance")] = 0.0;
	seededPlanes[QStringLiteral("maxNormalAngleDeg")] = 20.0;
	seededPlanes[QStringLiteral("maxArea")] = 0.0;
	seededPlanes[QStringLiteral("adaptiveRefit")] = false;
	seededPlanes[QStringLiteral("maxSeedOffset")] = 0.0;
	seededPlanes[QStringLiteral("rmsColorGreenThresholdMm")] = 5.0;
	seededPlanes[QStringLiteral("rmsColorRedThresholdMm")] = 20.0;
	seededPlanes[QStringLiteral("sphereColorMode")] = QStringLiteral("RmsQuality");

	QJsonObject trimRelations;
	trimRelations[QStringLiteral("proximityGate")] = 0.05;
	trimRelations[QStringLiteral("parallelAngleToleranceDeg")] = 2.0;
	trimRelations[QStringLiteral("coplanarDistanceTolerance")] = 0.02;
	trimRelations[QStringLiteral("minEdgeLength")] = 0.01;
	trimRelations[QStringLiteral("maxCornerDistance")] = 1.0;
	trimRelations[QStringLiteral("extendEdges")] = true;
	trimRelations[QStringLiteral("hidePointClouds")] = false;
	trimRelations[QStringLiteral("hidePlanes")] = false;
	trimRelations[QStringLiteral("trimBothSides")] = true;
	trimRelations[QStringLiteral("trimAllSurfaces")] = true;
	trimRelations[QStringLiteral("includeFacetOutlines")] = true;
	trimRelations[QStringLiteral("exportCsvCompanion")] = true;
	trimRelations[QStringLiteral("holeDiameterMm")] = 100.0;
	trimRelations[QStringLiteral("snapToleranceDeg")] = 1.0;

	QJsonObject evaluation;
	evaluation[QStringLiteral("maxDistance")] = 0.05;
	evaluation[QStringLiteral("warnRmsThreshold")] = 0.01;

	QJsonObject defaults;
	defaults[QStringLiteral("seededPlanes")] = seededPlanes;
	defaults[QStringLiteral("trimRelations")] = trimRelations;
	defaults[QStringLiteral("evaluation")] = evaluation;

	// S0 point 2: two example presets (a subset of seededPlanes keys each -- missing keys fall
	// back to "defaults.seededPlanes" above, per the documented preset semantics) so the template
	// doubles as a worked example of the partial-override behavior, not just a single flat
	// snapshot of the defaults.
	QJsonObject fineSeedPreset;
	fineSeedPreset[QStringLiteral("name")] = QStringLiteral("Fine seed (dense scan)");
	fineSeedPreset[QStringLiteral("seedRadius")] = 0.05;
	fineSeedPreset[QStringLiteral("maxNormalAngleDeg")] = 10.0;
	fineSeedPreset[QStringLiteral("rmsColorGreenThresholdMm")] = 2.0;
	fineSeedPreset[QStringLiteral("rmsColorRedThresholdMm")] = 8.0;

	QJsonObject coarseSeedPreset;
	coarseSeedPreset[QStringLiteral("name")] = QStringLiteral("Coarse seed (sparse scan)");
	coarseSeedPreset[QStringLiteral("seedRadius")] = 0.25;
	coarseSeedPreset[QStringLiteral("maxNormalAngleDeg")] = 30.0;
	coarseSeedPreset[QStringLiteral("rmsColorGreenThresholdMm")] = 10.0;
	coarseSeedPreset[QStringLiteral("rmsColorRedThresholdMm")] = 40.0;

	QJsonArray presets;
	presets.append(fineSeedPreset);
	presets.append(coarseSeedPreset);

	QJsonObject root;
	root[QStringLiteral("defaults")] = defaults;
	root[QStringLiteral("seededPlanesPresets")] = presets;

	QFile file(path);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		ccLog::Warning(QString("%1 Could not create template config file '%2' -- using code defaults.").arg(kLogPrefix, path));
		return;
	}
	file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
	file.close();

	ccLog::Print(QString("%1 Template config file created at '%2'.").arg(kLogPrefix, path));
}

void PluginConfig::load()
{
	m_seededPlanesDefaults.clear();
	m_trimRelationsDefaults.clear();
	m_evaluationDefaults.clear();
	m_seededPlanesPresets.clear();

	m_filePath = resolveConfigFilePath();
	// S0 requirement: the resolved path is logged on EVERY load attempt, not just the first.
	ccLog::Print(QString("%1 Config file: %2").arg(kLogPrefix, m_filePath));

	const QFileInfo info(m_filePath);
	if (!QDir().mkpath(info.absolutePath()))
	{
		ccLog::Warning(QString("%1 Could not create directory '%2' -- using code defaults.").arg(kLogPrefix, info.absolutePath()));
		return;
	}

	if (!info.exists())
	{
		ccLog::Print(QString("%1 No config file found -- writing a template with the current code defaults.").arg(kLogPrefix));
		writeTemplateFile(m_filePath);
	}

	QFile file(m_filePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		ccLog::Warning(QString("%1 Could not open '%2' for reading -- using code defaults.").arg(kLogPrefix, m_filePath));
		return;
	}

	const QByteArray data = file.readAll();
	file.close();

	QJsonParseError parseError;
	const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
	if (parseError.error != QJsonParseError::NoError)
	{
		ccLog::Warning(QString("%1 Invalid JSON in '%2' at offset %3: %4 -- using code defaults.")
			.arg(kLogPrefix, m_filePath).arg(parseError.offset).arg(parseError.errorString()));
		return;
	}

	if (!doc.isObject())
	{
		ccLog::Warning(QString("%1 '%2' does not contain a JSON object at the top level -- using code defaults.").arg(kLogPrefix, m_filePath));
		return;
	}

	const QJsonObject root = doc.object();

	if (root.value(QStringLiteral("defaults")).isObject())
	{
		const QJsonObject defaultsObj = root.value(QStringLiteral("defaults")).toObject();

		if (defaultsObj.value(QStringLiteral("seededPlanes")).isObject())
		{
			m_seededPlanesDefaults = filterKnownKeys(defaultsObj.value(QStringLiteral("seededPlanes")).toObject(),
				seededPlanesKnownKeys(), QStringLiteral("defaults.seededPlanes"));
		}
		if (defaultsObj.value(QStringLiteral("trimRelations")).isObject())
		{
			m_trimRelationsDefaults = filterKnownKeys(defaultsObj.value(QStringLiteral("trimRelations")).toObject(),
				trimRelationsKnownKeys(), QStringLiteral("defaults.trimRelations"));
		}
		if (defaultsObj.value(QStringLiteral("evaluation")).isObject())
		{
			m_evaluationDefaults = filterKnownKeys(defaultsObj.value(QStringLiteral("evaluation")).toObject(),
				evaluationKnownKeys(), QStringLiteral("defaults.evaluation"));
		}
	}
	else if (root.contains(QStringLiteral("defaults")))
	{
		ccLog::Warning(QString("%1 'defaults' is present in '%2' but is not a JSON object -- ignored.").arg(kLogPrefix, m_filePath));
	}

	if (root.value(QStringLiteral("seededPlanesPresets")).isArray())
	{
		const QJsonArray presetsArray = root.value(QStringLiteral("seededPlanesPresets")).toArray();
		for (const QJsonValue& entryValue : presetsArray)
		{
			if (!entryValue.isObject())
			{
				ccLog::Warning(QString("%1 Skipping a non-object entry in 'seededPlanesPresets' in '%2'.").arg(kLogPrefix, m_filePath));
				continue;
			}

			QJsonObject entryObj = entryValue.toObject();
			const QString name = entryObj.value(QStringLiteral("name")).toString();
			if (name.isEmpty())
			{
				ccLog::Warning(QString("%1 Skipping a 'seededPlanesPresets' entry without a non-empty 'name' in '%2'.").arg(kLogPrefix, m_filePath));
				continue;
			}
			// "name" itself is not a Seeded Planes control key -- remove it before filtering so it
			// doesn't trip the "unknown key" warning for every single preset entry.
			entryObj.remove(QStringLiteral("name"));

			SeededPlanesPresetEntry preset;
			preset.name = name;
			preset.values = filterKnownKeys(entryObj, seededPlanesKnownKeys(), QString("seededPlanesPresets[\"%1\"]").arg(name));
			m_seededPlanesPresets.push_back(preset);
		}
	}
	else if (root.contains(QStringLiteral("seededPlanesPresets")))
	{
		ccLog::Warning(QString("%1 'seededPlanesPresets' is present in '%2' but is not a JSON array -- ignored.").arg(kLogPrefix, m_filePath));
	}
}
