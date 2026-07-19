# qSemiAutoRecon: JSON-Konfigurationsdatei (S0)

Ein einziger, von Hand editierter JSON-Konfigurationsmechanismus für alle Standardwerte des
Plugins (alle drei Reiter: Seeded Planes, Trim & Relations, Evaluation) plus benannte Presets für
Reiter 1 (Seeded Planes). Umgesetzt als `PluginConfig`
(`plugins/core/Standard/qSemiAutoRecon/include/PluginConfig.h` +
`plugins/core/Standard/qSemiAutoRecon/src/PluginConfig.cpp`).

## Dateipfad

```
QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/qSemiAutoRecon/config.json"
```

Unter Windows typischerweise `%APPDATA%\<Organisation>\<App>\qSemiAutoRecon\config.json` (der
genaue `AppDataLocation`-Wert hängt von den in qCC gesetzten `QCoreApplication`-Organisation-/
App-Namen ab — deshalb kein fest verdrahteter Pfad hier, siehe unten). Der tatsächlich verwendete,
vollständige Pfad wird bei **jedem** Ladeversuch per `ccLog::Print` in die CC-Konsole geschrieben
(`[qSemiAutoRecon][PluginConfig] Config file: <Pfad>`) und steht zusätzlich als Tooltip auf dem
Preset-Dropdown in Reiter 1.

## Ladeverhalten

- **Zeitpunkt:** bei jedem Öffnen des Plugin-Dialogs, d. h. bei jedem Klick auf die Plugin-Aktion
  (`qSemiAutoReconPlugin::doAction()`) — unabhängig davon, ob die drei Reiter-Dialoge in dieser
  qCC-Sitzung neu erzeugt oder (üblicher Fall: sie werden versteckt, nicht zerstört) wiederverwendet
  werden. Kein qCC-Neustart nötig: JSON-Datei editieren, Plugin-Fenster schließen und erneut
  öffnen genügt.
- **Template-Erzeugung:** Existiert die Datei beim Ladeversuch nicht, wird sie automatisch mit
  allen aktuellen Code-Defaults sowie zwei Beispiel-Presets angelegt (Vorlage zum Editieren, siehe
  unten). Ein Schreibfehler dabei wird per `ccLog::Warning` gemeldet, blockiert aber das weitere
  Laden/den Dialog nicht.
- **Verteilung:** `PluginConfig` kennt selbst keine Dialog-Controls — sie liefert nur drei
  Key/Wert-Maps (je Reiter eine) plus die Preset-Liste; `qSemiAutoReconPlugin::doAction()` reicht
  diese an `SeededPlaneDialog::setConfigOptions()` / `PlaneRelationsDialog::applyConfigDefaults()`
  / `EvaluationDialog::applyConfigDefaults()` weiter, die jeweils nur die ihnen bekannten Keys auf
  ihre eigenen Controls anwenden.
- **Presets (nur Reiter 1):** Das Preset-Dropdown ("Preset:") oben in Reiter 1 bietet
  `(Defaults)` plus einen Eintrag je Preset aus der JSON, in Dateireihenfolge. Beim Öffnen des
  Plugin-Dialogs ist immer `(Defaults)` aktiv. Ein Preset darf eine TEILMENGE der Seeded-Planes-
  Keys enthalten — fehlende Keys fallen auf den Wert aus `defaults.seededPlanes` zurück, und
  fehlt der Key auch dort, auf den Code-Default. Ein Wechsel im Dropdown wendet die so aufgelösten
  Werte sofort auf die Reiter-1-Controls an; die Controls bleiben danach zur Laufzeit frei
  änderbar (das Preset ist nur ein Startpunkt, kein Zwang).

## Robustheit

- **Fehlendes/nicht lesbares/nicht anlegbares File:** `ccLog::Warning`, alle drei Defaults-Maps
  und die Preset-Liste bleiben leer — jeder Dialog behält dann einfach seinen bisherigen
  (Code-Default-)Wert für jeden Control.
- **Ungültiges JSON:** `ccLog::Warning` mit Parse-Fehlertext und Zeichen-Offset
  (`QJsonParseError::errorString()`/`offset`), Plugin läuft mit Code-Defaults weiter — niemals
  Absturz oder blockierter Dialog.
- **Unbekannte Keys** (Tippfehler, veraltete Keys, versehentlich falscher Reiter): `ccLog::Warning`
  je Key, der Key wird ignoriert; alle anderen, bekannten Keys werden trotzdem angewendet.
- **Wertebereiche:** Werden von den jeweiligen `QDoubleSpinBox`/`QSpinBox`-Controls selbst
  geklemmt (`setRange()`); kein zusätzliches Klemm-Warning (nice-to-have, nicht umgesetzt, siehe
  Restpunkte unten).
- **Qt-Bindung:** `PluginConfig` ist bewusst Qt-gebunden (`QJsonDocument`, `QStandardPaths`,
  `QVariantMap`) — die bestehenden CC-/Qt-freien Test-Executables
  (`SeededPlanePluginTests`/`qPlaneRelationsTests`/`EvaluationEngineTests`) können sie daher NICHT
  automatisiert testen. Ausgleich: die defensiven Fehlerpfade oben (nie werfen, nie blockieren)
  plus die manuelle Prüfliste im `session-handoff.md`-Eintrag "S0 umgesetzt".

## Struktur

```json
{
  "defaults": {
    "seededPlanes":  { "seedRadius": 0.1, "...": "..." },
    "trimRelations": { "proximityGate": 0.05, "...": "..." },
    "evaluation":    { "maxDistance": 0.05, "...": "..." }
  },
  "seededPlanesPresets": [
    { "name": "Fine seed (dense scan)", "seedRadius": 0.05, "maxNormalAngleDeg": 10.0 },
    { "name": "Coarse seed (sparse scan)", "seedRadius": 0.25, "maxNormalAngleDeg": 30.0 }
  ]
}
```

`"name"` ist bei einem Preset-Eintrag der einzige Pflicht-Key und selbst kein Seeded-Planes-
Control-Key (wird vor der Unbekannte-Keys-Prüfung herausgefiltert). Presets ohne nicht-leeren
`"name"` werden mit `ccLog::Warning` übersprungen.

## Key-Referenz

Einheiten entsprechen IMMER dem, was das jeweilige UI-Control ANZEIGT (nicht zwingend der
Projekteinheit) — Prinzip der geringsten Überraschung beim Editieren.

### Reiter 1 — Seeded Planes (`defaults.seededPlanes`, auch in `seededPlanesPresets[]`)

| Key | Einheit | Code-Default | Bedeutung |
|---|---|---|---|
| `seedRadius` | Projekteinheit (i. d. R. m) | `0.1` | Radius der Seed-Kugel beim Capture. |
| `pickTolerancePx` | Pixel | `10` | Pick-Toleranz beim Klicken im 3D-Fenster. |
| `showMarkers` | bool | `true` | "Show markers"-Checkbox (Seed-Kugeln/Labels sichtbar). |
| `regionGrowingEnabled` | bool | `true` | "Region growing"-Checkbox. |
| `growthRadius` | Projekteinheit | `0.0` | Wachstumsradius; `0` = Seed-Radius verwenden (Spezialwert "= Seed Radius"). |
| `maxNormalDistance` | Projekteinheit | `0.0` | Max. Normalenabstand; `0` = automatisch aus initialer RMS ableiten (Spezialwert "Auto"). |
| `maxNormalAngleDeg` | Grad | `20.0` | Max. lokale Normalenabweichung; `0` deaktiviert das Orientierungs-/Planaritätsgate (Spezialwert "Off"). |
| `maxArea` | (Projekteinheit)² | `0.0` | Max. Fläche der projizierten 2D-Bounding-Box; `0` = unbegrenzt (Spezialwert "Unlimited"). |
| `adaptiveRefit` | bool | `false` | "Adaptive refit"-Checkbox (Refit je Wachstumsring statt alle N Punkte). |
| `maxSeedOffset` | Projekteinheit | `0.0` | Rollback-Schwelle für Adaptive Refit; `0` deaktiviert die Prüfung (Spezialwert "Off"). |
| `rmsColorGreenThresholdMm` | mm | `5.0` | Kugel-/Marker-Farbe ist grün bis zu diesem RMS-Wert. |
| `rmsColorRedThresholdMm` | mm | `20.0` | Kugel-/Marker-Farbe ist rot ab diesem RMS-Wert (dazwischen gelb). |
| `sphereColorMode` | String: `"RmsQuality"` \| `"Uniform"` \| `"Group"` | `"RmsQuality"` | Einfärbungsmodus der Seed-Kugeln. Unbekannter/fehlerhafter Wert fällt auf `"RmsQuality"` zurück. |

### Reiter 2 — Trim & Relations (`defaults.trimRelations`)

| Key | Einheit | Code-Default | Bedeutung |
|---|---|---|---|
| `proximityGate` | Projekteinheit | `0.05` | Max. Abstand Kontur<->Schnittlinie für eine erzeugte Kante. |
| `parallelAngleToleranceDeg` | Grad | `2.0` | Toleranz für Parallel-/Orthogonal-Klassifikation. |
| `coplanarDistanceTolerance` | Projekteinheit | `0.02` | Max. gegenseitiger Ebenenabstand für "koplanar". |
| `minEdgeLength` | Projekteinheit | `0.01` | Kanten kürzer als dieser Wert werden verworfen. |
| `maxCornerDistance` | Projekteinheit | `1.0` | Max. Punkt-zu-Kante-Abstand für einen akzeptierten Eckpunkt. |
| `extendEdges` | bool | `true` | "Extend edges to corners"-Checkbox. |
| `hidePointClouds` | bool | `false` | "Hide point clouds"-Checkbox. |
| `hidePlanes` | bool | `false` | "Hide planes"-Checkbox. |
| `trimBothSides` | bool | `true` | "Trim both"-Checkbox (Pick & Trim). |
| `trimAllSurfaces` | bool | `true` | "Trim all"-Checkbox (Close Corner). |
| `includeFacetOutlines` | bool | `true` | "Include facet outlines"-Checkbox (DXF-Export). |
| `exportCsvCompanion` | bool | `true` | "Export CSV companion"-Checkbox. |
| `holeDiameterMm` | mm | `100.0` | "Hole diameter"-Spinbox (Mark Hole). |
| `snapToleranceDeg` | Grad | `1.0` | "Snap tolerance [deg]"-Spinbox (S1, "Regularize planes..."). Einziger +/--Toleranzwert für waagrecht/lotrecht/Azimut-Familien, siehe `docs/session-handoff.md` "S1 umgesetzt". |

### Reiter 3 — Evaluation (`defaults.evaluation`)

| Key | Einheit | Code-Default | Bedeutung |
|---|---|---|---|
| `maxDistance` | Projekteinheit (i. d. R. m) | `0.05` | "Max distance"-Spinbox. |
| `warnRmsThreshold` | Projekteinheit (i. d. R. m) | `0.01` | "Warn if RMS >"-Spinbox (Zeilen-Hervorhebung). |

Reine Aktions-Buttons/Statusanzeigen sind keine Konfigwerte und tauchen hier bewusst nicht auf.

## Beispiel mit zwei Presets

Das automatisch erzeugte Template enthält bereits genau dieses Beispiel (siehe
`PluginConfig::writeTemplateFile()`):

```json
{
  "defaults": {
    "seededPlanes": {
      "seedRadius": 0.1,
      "pickTolerancePx": 10,
      "showMarkers": true,
      "regionGrowingEnabled": true,
      "growthRadius": 0.0,
      "maxNormalDistance": 0.0,
      "maxNormalAngleDeg": 20.0,
      "maxArea": 0.0,
      "adaptiveRefit": false,
      "maxSeedOffset": 0.0,
      "rmsColorGreenThresholdMm": 5.0,
      "rmsColorRedThresholdMm": 20.0,
      "sphereColorMode": "RmsQuality"
    },
    "trimRelations": {
      "proximityGate": 0.05,
      "parallelAngleToleranceDeg": 2.0,
      "coplanarDistanceTolerance": 0.02,
      "minEdgeLength": 0.01,
      "maxCornerDistance": 1.0,
      "extendEdges": true,
      "hidePointClouds": false,
      "hidePlanes": false,
      "trimBothSides": true,
      "trimAllSurfaces": true,
      "includeFacetOutlines": true,
      "exportCsvCompanion": true,
      "holeDiameterMm": 100.0,
      "snapToleranceDeg": 1.0
    },
    "evaluation": {
      "maxDistance": 0.05,
      "warnRmsThreshold": 0.01
    }
  },
  "seededPlanesPresets": [
    {
      "name": "Fine seed (dense scan)",
      "seedRadius": 0.05,
      "maxNormalAngleDeg": 10.0,
      "rmsColorGreenThresholdMm": 2.0,
      "rmsColorRedThresholdMm": 8.0
    },
    {
      "name": "Coarse seed (sparse scan)",
      "seedRadius": 0.25,
      "maxNormalAngleDeg": 30.0,
      "rmsColorGreenThresholdMm": 10.0,
      "rmsColorRedThresholdMm": 40.0
    }
  ]
}
```

Beide Presets oben lassen z. B. `pickTolerancePx`, `showMarkers`, `regionGrowingEnabled` usw.
bewusst weg — diese Keys werden dann aus `defaults.seededPlanes` übernommen (hier: die
Code-Default-Werte, da `defaults.seededPlanes` in diesem Beispiel selbst nur die Code-Defaults
widerspiegelt).

## Restpunkte (bewusst nicht umgesetzt, kleiner Scope)

- Kein Settings-Editor, kein Schreiben aus der UI heraus — die Datei wird ausschließlich von Hand
  editiert (Task-Vorgabe).
- Kein Warning bei geklemmten Werten (`QDoubleSpinBox::setValue()` klemmt still auf `setRange()`).
