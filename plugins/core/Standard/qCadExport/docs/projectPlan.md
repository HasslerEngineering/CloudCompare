# projectPlan — qCadExport (X-Serie, Arbeitstitel)

Angelegt: 2026-07-20 (Planungsebene, Auftrag Johannes). Status: **nicht begonnen** — dieses
Dokument ist die Arbeitsgrundlage für kommende Umsetzungs-Sessions. Verbindliche Grob-Spec:
`plugins/core/Standard/qSemiAutoRecon/docs/Roadmap.md`, Abschnitt 5 (Phase 3 — X-Serie) und
Entscheidungsregister (D2 entschieden, D3/D4 offen). Bei Widerspruch gilt die Roadmap bzw.
der jeweils neuere Stand dieses Plans.

## 1. Zweck und Einordnung

Fork-only-Plugin (Entscheidung D2): Export-Sonderfunktionen für den SolidWorks-Workflow von
Johannes. Bewusst NICHT als vierter Reiter in qSemiAutoRecon — upstream bleibt sauber, das
Plugin ist auch ohne qSemiAutoRecon nutzbar (Wolken-Export braucht keine Facets).

**Kopplungsregel (Leitplanke 0.2 der Roadmap):** Kopplung an qSemiAutoRecon ausschließlich
über den DB-Tree (ccFacet-Entities, UIDs, Metadaten-Konventionen) — KEINE Link-Abhängigkeit
zwischen den Plugins. Grundlage ist das Schnittstellen-Dokument aus X0.

**Leitplanke 0.4:** Keine Mutation von Nutzdaten bei Exporten — sämtliche Transformationen
(Skalierung, Orientierung) wirken auf Kopien bzw. auf den Datenstrom beim Schreiben.

## 2. Voraussetzungen (Stand 2026-07-20 — alle erfüllt oder bekannt)

- **V82/UID-Persistenz:** geklärt (UIDs überleben den .bin-Roundtrip NICHT; Wiedererkennung
  läuft über Namen/Metadaten — s. qSemiAutoRecon session-handoff B28/S2). Konsequenz: das
  Schnittstellen-Dokument referenziert Entities über Metadaten-Keys/Namen, nicht über UIDs.
- **R13/R19-Export-Schicht:** DXF/CSV-Export in qSemiAutoRecon existiert und ist
  UI-agnostisch geschnitten (`TrimRelations/src/DxfExporter.cpp`, `DxfCsvBuilder.cpp`,
  mm-Konvention über `DxfUnits.h`). X3 reicht sie durch statt sie zu duplizieren.
- **S2 WorkingFrame:** Arbeits-KS existiert (`TrimRelations/include/WorkingFrame.h`,
  CC-/Qt-frei) und wird beim qSemiAutoRecon-Export VOR der mm-Umrechnung angewendet
  (Pipeline: Global Shift → Frame → Einheiten). X1 setzt seine SolidWorks-Matrix NACH dem
  aktiven Arbeits-KS an (Reihenfolge im Dialog anzeigen, s. Roadmap).

## 3. Task-Backlog

### X0 — Scaffold + Schnittstellen-Dokument (erster Task)

1. Plugin-Gerüst nach qSemiAutoRecon-Muster: eigener Ordner (dieser), genau EIN
   Q_PLUGIN_METADATA-Einstiegspunkt, `info.json` + Icon, CMake-Option
   `PLUGIN_STANDARD_QCAD_EXPORT` (Default OFF), Registrierung in
   `plugins/core/Standard/CMakeLists.txt` (Muster qSemiAutoRecon ansehen).
2. **Schnittstellen-Dokument `docs/interface.md`:** Welche Metadaten-Keys, Namens- und
   Ordner-Konventionen und Einheiten-Annahmen qCadExport aus qSemiAutoRecon-Ergebnissen
   liest. Startbestand (aus qSemiAutoRecon-Handoff verifizieren, nicht blind übernehmen):
   - Projekteinheit **Meter** (isolierte Konstante `DxfUnits.h`).
   - `SeededPlane.GroupId` (int, -1 = ungruppiert), `SeededPlane.GroupColorR/G/B`
     (int 0-255, nur wenn GroupId > 0) und die übrigen `kMeta*`-Keys (Normal/Centroid/
     MaxNormalDistance etc.) auf Ergebnis-Planes.
   - Results-Root-/"Holes"-Ordnerkonventionen (Reiter 1/2), `_holes.csv`-Companion.
   - "Working Frames"-Root (S2): Frames als Metadaten-Entities, aktives Frame per NAME.
3. Doku-Satz light: dieser projectPlan + `session-handoff.md` (mit X0 anlegen) + eigener
   AGENTS.md-Abschnitt bzw. Verweis auf die Repo-AGENTS.md.
4. In der Repo-AGENTS.md verankern: Jede spätere Metadaten-Änderung in qSemiAutoRecon wird
   gegen `qCadExport/docs/interface.md` geprüft.

### X1 — SolidWorks-Vorbereitung (Kern-Task)

Ersetzt den manuellen Ablauf: Skalierung ×1000 (m→mm) + Orientierungsmatrix (Z-hoch →
Y-hoch) vor dem SolidWorks-Import.

- Ein Klick "Prepare for SolidWorks": ausgewählte Entities (Wolken, Facets, Polylinien)
  werden ALS KOPIE transformiert oder direkt in den Export gestreamt — Original unangetastet.
- Transformationsmatrix als benanntes, editierbares Preset (Default: scale 1000, Achstausch
  Z→Y); weitere Presets möglich. Preset-Ablage: JSON-Mechanismus nach S0-Muster
  (qSemiAutoRecon `PluginConfig` als Vorlage kopieren — KEINE Link-Abhängigkeit, Kopie ist
  erlaubt und gewollt, s. D10-Präzedenz der K-Serie).
- Verkettung mit S2: aktives Arbeits-KS wird VOR der SolidWorks-Matrix angewendet;
  Reihenfolge im Dialog sichtbar machen.
- **Präzisions-V-Schritt VOR Implementierung (Pflicht):** CC hält Koordinaten als float +
  Global Shift. ×1000 auf große TLS-Landeskoordinaten ohne Shift-Behandlung zerstört die
  mm-Genauigkeit. Verhalten von Global Shift bei Skalierung am Code klären
  (`ccGlobalShiftManager`, Export-Pfade); Abnahme mit echten TLS-Koordinaten (analog R13-P2).

### X2 — Punktwolken-Export

- Export der (per X1 transformierten) Wolke in ein SolidWorks-taugliches Format.
- **D3 OFFEN: Zielformat(e).** Kandidaten XYZ/ASCII (ScanTo3D-sicher, groß), PLY, E57.
  Default-Empfehlung: XYZ + optionales Subsampling (Zielpunktzahl-Parameter). Entscheidung
  nach Praxistest mit ScanTo3D — vor Umsetzung Johannes als nummerierte Optionen vorlegen.
- Subsampling über CC-native Mechanismen (kein Neubau).

### X3 — DXF-Durchreiche

- Aufruf der bestehenden qSemiAutoRecon-Export-Schicht mit vorgeschalteter
  X1-Transformation — ein Ausgabepfad für "DXF in mm, Y-hoch, im Arbeits-KS". Kein eigener
  DXF-Writer. ACHTUNG Kopplungsregel: kein Link gegen qSemiAutoRecon — die Durchreiche
  muss über einen kopierten/geteilten Writer-Kern ODER über einen von qSemiAutoRecon
  exportierten Datenstrom laufen; Optionen vor Umsetzung mit Datei-/Symbol-Analyse vorlegen
  (STOPP-Konvention, falls beides unsauber wird).

### X4 — IFC-Export (ZURÜCKGESTELLT, D4)

Nur Platzhalter. Trigger für Reaktivierung: erster BIM-pflichtiger Auftrag. Keine
Architekturvorleistung.

**Hinweis STEP (Nutzerfrage 2026-07-19):** STEP-Ausgabe ist laut D8/G3 ein EXTERNES
Konverter-Tool (CSV/JSON → Python/OCC → STEP), kein Plugin-Export. qCadExport liefert dafür
ggf. den CSV/JSON-Strom — bereits im Arbeits-KS transformiert (S2-Schicht), der Konverter
braucht keine KS-Logik.

## 4. Arbeitskonventionen für Umsetzungs-Sessions

- Gemeinsame Regeln: `plugins/core/Standard/qSemiAutoRecon/docs/prompts/README.md`
  (Build-Nachweis, Selbsttests, Handoff-Pflege, Commit-Pflicht, STOPP-Konvention) gelten
  sinngemäß; Build-Recipe: Repo-AGENTS.md bzw. `BUILD-MERKBLATT.md` im Repo-Root.
- NIEMALS eine laufende CloudCompare.exe beenden; vor `cmake --install` per tasklist prüfen.
- Engine-/Transformations-Logik CC-/Qt-frei schneiden + Unit-Tests (Muster
  qSemiAutoRecon-Testtargets); eigenes Test-Executable `qCadExportTests` mit X0 anlegen.
- Alle UI-Strings englisch (`tr()`), Doku deutsch.
- Arbeitstitel "qCadExport" ist an genau dieser Stelle isoliert — Umbenennung später =
  Ordner + info.json + CMake-Option, sonst nichts.

## 5. Reihenfolge / Abhängigkeiten

X0 → X1 → X2/X3 (parallel möglich). Laut Roadmap-Gesamtreihenfolge nach der S-Serie
(erledigt seit 2026-07-19/20) — qCadExport ist damit AB SOFORT startbar. G-Serie (qFloorPlan)
wartet auf X3; K-Serie ist unabhängig.
