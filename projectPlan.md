> **FROZEN (2026-07-10)** — weiterentwickelt als `qSemiAutoRecon`, siehe
> `plugins/core/Standard/qSemiAutoRecon/docs/projectPlan.md`. Der SeededPlane-Code wurde im M1-
> Batch (Branch `feature/merged-plugin`) nach `plugins/core/Standard/qSemiAutoRecon/SeededPlanes/`
> verschoben; das alte `SeededPlanePlugin` ist aus dem Build entfernt. Sicherheitsnetz: Git-Tag
> `pre-merge-r12-stable` markiert den letzten Stand mit funktionierendem separatem
> SeededPlanePlugin. Diese Datei bleibt unveraendert als Referenz stehen.

# Projektplan: SeededPlanePlugin (kompakt)

Original-Plan: `seededplane_projectPlan_part1.md`. Aktueller Validierungsstand:
`seededplane_session-handoff.md`. Repo-Regeln und Build-Recipe: `AGENTS.md`.

Stand 2026-07-04: T23/T24/T25 implementiert, Build gruen, Tests 12/12 gruen. Manuelle qCC-
Abnahme P1-P5 ist offen.

## Vision

SeededPlanePlugin extrahiert aus Punktwolken seed-basierte Ebenen. Nutzer setzen Seeds auf
planaren Bereichen; das Plugin fittet, waechst optional Regionen und erzeugt `ccPlane`-
Geometrie mit stabilen Metadaten. Es ist zugleich Vorstufe fuer groessere Aufmass-Workflows:
SurfaceModel, Batch-Auswertung, RelationGraph, Trimmen, Treppenerkennung und CAD-Export.

Leitidee: Fit-Ergebnisse sind nicht nur Anzeigeobjekte, sondern robuste geometrische
Zwischenprodukte fuer Folgeplugins. Deshalb: klare Metadaten, keine Namensparser, kleine
reversible Schritte, testbarer Kern.

## Aktueller Funktionsumfang

- Capture-Modus fuer Seeds mit Hover-Radius-Vorschau, Dwell-Analyse und Space/ESC-Steuerung.
- Seed-Verwaltung mit Remove Seed, Clear-Schutz, Undo und stabilen IDs.
- Farbfeedback per Skalarfeld `Seed ID`; Marker pixelkonstant und toggelbar.
- PCA-Fit und Region Growing mit getrenntem Growth Radius, Max Normal Distance, Max Area,
  Normal-Angle-Gate, optional Adaptive Refit und Seed-Offset-Sicherheitsnetz.
- Inkrementelles `Update Fits`, erzwungenes `Refit All`, idempotentes Refit ab Originalregion.
- `ccPlane`-Ergebnisse unter `SeededPlane Results`; `Keep Results` entlaesst sie aus
  Plugin-Besitz.
- STRG-Klick-Gruppen: mehrere Seeds koennen gemeinsam als eine Fit-Einheit wachsen und eine
  gemeinsame Plane erzeugen.
- Namespaced `SeededPlane.*`-Metadaten auf Ergebnis-Planes und Results-Root.

## Architektur

```text
SeededPlanePlugin/
  include/PlaneFitter.h        # PCA Fit, qCC-/Qt-headerfrei
  src/PlaneFitter.cpp
  include/RegionGrower.h      # Region Growing, qCC-/Qt-headerfrei
  src/RegionGrower.cpp
  include/SeedRegion.h        # Seed-Daten, Originalregion, Fit-Status, Gruppe
  src/SeedManager.cpp
  src/SeededPlanePlugin.cpp   # qCC-Orchestrierung, Picking, DB-Entities
  src/SeededPlaneDialog.cpp   # UI, Buttons, Shortcuts
  tests/                      # eigenstaendiges Test-Executable
```

Architekturregel: Algorithmische Logik gehoert in `PlaneFitter`/`RegionGrower` und wird durch
Tests abgesichert. qCC-/Qt-/DB-Tree-Logik bleibt in Plugin/Dialog und braucht manuelle qCC-
Abnahme.

## Kern-Invarianten

- Fit/Growing startet immer von `SeedRegion.originalPoints` und `originalPointIndices`.
  Gewachsene Regionen duerfen nicht als Startpunkt des naechsten Fits dienen.
- `Update Fits` ueberspringt unveraenderte, gueltige Einheiten; `Refit All` erzwingt alles.
- Close-Pfad fitttet nur ergebnislose Seeds/Einheiten nach; bereits gefittete oder gekeepte
  Ergebnisse duerfen dadurch nicht dupliziert werden.
- Keep Results setzt Root-/Plane-Tracking zurueck, laesst Fit-Zustand und sichtbare Results aber
  fachlich bestehen.
- Remove Seed aus einer Gruppe verwirft die gemeinsame Plane und erzwingt Refit der Restgruppe;
  schrumpft die Gruppe auf ein Mitglied, wird sie entgruppiert.
- Undo speichert SeedManager-Snapshots und baut Marker/SF/Results ueber idempotente Fits neu
  auf. Kein Redo, kein CloudCompare-weites Undo.
- Ergebnis-Planes sind die Maschinen-Schnittstelle: `SeededPlane.SchemaVersion`,
  `SourcePlugin`, `SeedId`/`GroupId`, Fit-Parameter, RMS, Normal, PointCount usw. pflegen.
- Keine Kopplung ueber Namen; Namen bleiben nur UI.
- Capture erzeugt Seeds erst auf Mouse-Release, wenn kein Drag ueber der Qt-Schwelle stattfand.
- Hover-Pick ist gedrosselt; teure Neighborhood/PCA nur im Dwell- oder Capture-/Fit-Pfad.

## Wichtige technische Fakten

- Build: Qt 6.11.1 / VS2022 ist validiert; Plugin-Flag `PLUGIN_STANDARD_SEEDED_PLANE=ON`.
  Tests ueber `PLUGIN_STANDARD_SEEDED_PLANE_TESTS=ON`.
- `mouseMoved` ohne Buttondruck funktioniert mit `INTERACT_SIG_MOUSE_MOVED`; alte Header-
  Kommentare dazu sind irrefuehrend.
- `leftButtonClicked` feuert bereits beim Press; Release liefert keine Koordinaten. Deshalb
  Pending-Klick + Move/Release-Logik im Plugin.
- `pointPicking()` mit vorhandenem Octree ist fuer gedrosselten Hover okay; keine
  Neighborhood-Abfrage pro Move.
- Preview-Entities laufen ueber `glWindow->addToOwnDB()`. Teardown explizit behandeln.
- `ccObject::setMetaData(QVariantMap, true)` ist die Metadaten-Schiene; qCC zeigt sie im
  Properties-Panel.
- Auto-Normalabstand: `max(2.0 * RMS, 1e-6)` aus dem Erst-Fit der Originalregion; bei Gruppen
  aus der Vereinigungsregion. Das Dialog-Label zeigt nur den ersten tatsaechlich angewendeten
  Auto-Wert eines Laufs.
- `RegionGrower` refittete schon vor T25 periodisch alle `refitEveryNPoints` akzeptierten
  Punkte. Adaptive Refit ist eine alternative Kadenz pro BFS-Ring plus Seed-Offset-Rollback.
- `CCCoreLib.dll` kann Qt-DLLs zur Laufzeit brauchen; die Core-Klassen bleiben trotzdem
  qCC-/Qt-headerfrei.
- **Doku-Notiz aus der T25-Abnahme (OSB-Boden-Befund):** Max Seed Offset deutlich UEBER der
  Normal Distance Threshold waehlen (1,5-2x), nie darunter — der Seed streut legitim bis an die
  Threshold; zu enger Offset loest Rollback auf Rauschen aus.

## Status

| Bereich | Status |
|---|---|
| T0-T7 Basis, Hover, Dwell, Remove, Keep, Region Growing | erledigt und qCC-validiert |
| T9 Parameter-Rework | erledigt und qCC-validiert |
| T10 Tests | erledigt, automatisiert validiert |
| T11-T15 Incremental Fit, Gates, Undo, UI, Metadaten | erledigt und validiert |
| T16-T20 Drag-Fix, ESC, Dialog/Single-Instance, Close/Keep-Fix | erledigt und validiert |
| T23 Space, T24 Gruppen, T25 Adaptive Refit/Seed Offset | implementiert, Tests gruen, qCC-Abnahme offen |
| T26 Seed-Kugel-Farbe (Live-RMS-Feedback) | implementiert (zusaetzliche Kugel je Seed, siehe session-handoff.md), Build+Tests (12/12) gruen, installiert; qCC-Abnahme P1-P3 offen |

## Offene Validierung

Vor neuem Feature-Code zuerst die P1-P5-Pruefliste in `seededplane_session-handoff.md`
abarbeiten:

- Space-Toggle.
- STRG-Ketten/Gruppen-Fit.
- Adaptive Refit aus = Bestandsverhalten.
- Adaptive Refit an + Seed-Offset auf gekruemmter Flaeche.
- Regression T14-T20.

Wenn P1-P5 gruen sind: Handoff aktualisieren, dann erst naechsten Task planen. Wenn ein Punkt
fehlschlaegt: Minimalrepro, betroffene Invariante, kleiner T26/T27-Fix.

## Backlog

Stand nach Backlog-Triage (Johannes, 2026-07-06); Details siehe
`session-handoff.md` und Abschnitt "Ausblick: Plugin-Fusion" unten.

- **GEPARKT:** T21/T22 reaktivieren, falls fachlich noch gewuenscht. Bei Reaktivierung dockt
  T22 am validierten Facet-Weg + Faecher-Triangulation an (unveraendert).
- **NICE TO HAVE** (herabgestuft): Presets fuer typische Scanner-/MLS-Setups. Das offene
  Presets-Architekturgespraech (gemeinsame vs. getrennte JSON-Datei) ist damit vorerst vom
  Tisch; bei Wiedervorlage gilt der neue Kontext "ein fusioniertes Plugin = eine Preset-Datei"
  (siehe "Ausblick: Plugin-Fusion").
- **NICE TO HAVE** (herabgestuft von hoch): Seed-Editing ueber Remove hinaus.

Gestrichen (Triage 2026-07-06): SurfaceModel/Batch-Auswertung (geht im Evaluation-Reiter des
fusionierten Plugins auf, s. u.), RelationGraph/Flaechenbeziehungen/Trimmen/Treppenerkennung/
CAD-Export-Querverweis (in `qPlaneRelations` umgesetzt bzw. dort im Backlog gefuehrt),
Pinsel-Selektion/Brush-Seeds (ersetzt durch T26, s. Status), Dwell-Warnschwellen-Tuning,
Nachbarschaftspunkte-Highlight im Dwell-Fall, RegionGrower-/`createPlaneEntity()`-Frame-
Angleichung.

- T26 "Seed-Kugel-Farbe als Live-RMS-Feedback": **implementiert** (2026-07-10, nach Johannes'
  Entscheid auf den V45-Befund: zusaetzliche, kleine `ccSphere` je Seed statt Umstellung des
  bestehenden `cc2DLabel`-Marker-Systems). Faerbung gruen/gelb/rot relativ zur effektiven Max.
  Normal Distance, Schwellen ueber zwei neue Dialog-Spinboxen einstellbar (nicht hartkodiert);
  bei T24-Gruppen eine Farbe je Gruppe aus dem Gruppen-Fit-RMS. Details, Wiederverwendungshinweise
  und offene manuelle P1-P3-Abnahme in `session-handoff.md`.

## Ausblick: Plugin-Fusion

Beide Plugins werden zu einem Plugin "Semi-Automatic Surface Reconstruction" (Arbeitstitel
qSemiAutoRecon, Name vorlaeufig bis Maintainer-Feedback) mit drei Reitern fusioniert:
(1) Seeded Planes, (2) Trim & Relations, (3) Evaluation (neu: gescopte Cloud-zu-Facet-Distanzen
als Scalar Field, Kennzahlen je Flaeche, Berichts-/CSV-Export). Ziel: Contribution ins
CloudCompare-Upstream-Projekt (PR). Migrationsplan in Batches M1-M3 existiert auf
Planungsebene; Upstream-RFC (GitHub Discussion) wird vor Merge-Beginn gepostet. Konsequenzen ab
sofort: neue UI-Strings auf Englisch, CC-Konventionen fuer neuen Code verbindlich;
Bestands-Angleichung erfolgt im Zuge des Merges, nicht als separater Vorab-Durchgang.

## Pflege

Dieser Plan soll knapp bleiben. Historische Task-Spezifikationen und Diagnosebelege gehoeren in
`seededplane_projectPlan_part1.md` oder ins Handoff. Neue Eintraege hier nur, wenn sie kuenftige
Agentenentscheidungen direkt steuern.
