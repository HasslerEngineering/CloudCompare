# Projektplan: qSemiAutoRecon (kompakt)

Arbeitstitel `qSemiAutoRecon` ist VORLAEUFIG (Maintainer-Feedback aussteht). Repo-Regeln und
Build-Recipe: `AGENTS.md`. Aktueller Validierungsstand: `session-handoff.md` (in diesem
Verzeichnis).

Vorgaenger-Doku (eingefroren, nur noch Referenz):
- SeededPlanePlugin: `projectPlan.md` + `session-handoff.md` im Repo-Root.
- qPlaneRelations: `plugins/core/Standard/qPlaneRelations/projectPlan.md` + `session-handoff.md`.

Sicherheitsnetz: Git-Tag `pre-merge-r12-stable` markiert den letzten stabilen Zwei-Plugin-Stand
vor diesem Merge (produktiv genutzte Version). Diese Arbeit laeuft auf dem Branch
`feature/merged-plugin`.

Stand 2026-07-10: **M1 implementiert** (Scaffold, SeededPlane-Umzug, altes SeededPlanePlugin aus
dem Build entfernt), Build+Tests (12/12) gruen, `cmake --install` erfolgreich. Manuelle qCC-
Abnahme P1-P4 (M1) offen, siehe `session-handoff.md`.

**M2 implementiert** (qPlaneRelations-Umzug nach Reiter 2 "Trim & Relations", Tab-Wechsel-Guard
fuer beide Interaktionsmechanismen, altes qPlaneRelations aus dem Build entfernt), Build+Tests
(SeededPlane 12/12, Relations 58/58) gruen, `cmake --install` erfolgreich. Manuelle qCC-Abnahme
P1-P4 (M2) ebenfalls offen, siehe `session-handoff.md`. **Hinweis:** M2 wurde begonnen, OBWOHL
die M1-P1-P4-Abnahme zu diesem Zeitpunkt noch nicht zurueckgemeldet war (explizite Entscheidung
von Johannes, s. `session-handoff.md`) -- beide Abnahmelisten stehen daher aktuell offen.

Stand 2026-07-11: **M3 Teile 1-3 implementiert** (letzte deutsche UI-Strings auf Englisch +
Glossar, Kommentare der angefassten Dateien auf Englisch, TODO-Audit + B12-Debug-Logs hinter
Trace-Kanal + Totcode-Befund konsolidiert), je eigener Commit, Build+Tests (SeededPlane 12/12,
Relations 58/58) gruen, `cmake --install` erfolgreich. **Teil 4 (Umbenennungen) NICHT
ausgefuehrt** -- kein Maintainer-Feedback aus der GitHub-Discussion lag vor (nur der
Auftrags-Platzhalter), wie im Auftrag fuer diesen Fall vorgesehen. Manuelle qCC-Abnahme
P1-P2 (M3) offen, siehe `session-handoff.md`; M1/M2-P1-P4-Listen ebenfalls weiterhin offen.

Stand 2026-07-11 (E1-Kickoff): **V70 (Kernfrage Punkt-zu-Facet-Zuordnung) recherchiert und
dokumentiert, wie im Auftrag verlangt STOPP nach diesem Schritt -- keine Implementierung in
dieser Session.** Befund: keine persistente Zuordnung im Bestand; geometrisches Re-Scoping
empfohlen (nicht Index-Persistenz); CC-Scalar-Field-Muster (`qM3C2Process.cpp`-Praezedenzfall)
belegt. Details/vollstaendige Herleitung in `session-handoff.md` Abschnitt "E1 V70". Wartet auf
Zuschnitts-Freigabe durch die Planungsebene.

Stand 2026-07-13 (E1a/E1b): **E1a implementiert** (`RelationEngine::isPointInsideConvexPolygon()`
+ 7 Tests, `qPlaneRelationsTests.exe` 58 -> 65). **E1b implementiert**: neuer Unterordner
`Evaluation/` mit CC-armem `EvaluationEngine`-Kern (Kontur-Test via E1a + analytische
Ebenen-Distanz + Kennzahlen) und qCC_db-gebundenem `EvaluationAdapter` (Facet-/Wolken-/SF-Zugriff,
Octree-Vorfilter, `SASR_Deviation`-Scalar-Field-Schreiben mit vollem NaN-Reset je Lauf) -- noch
OHNE UI (Aufruf-API fuer P09). Details in `session-handoff.md` "E1b umgesetzt". Build+Tests
(SeededPlane 12/12, Relations 65/65, neu EvaluationEngineTests 8/8) gruen, `cmake --install`
erfolgreich.

Stand 2026-07-13 (E1c, E1 abgeschlossen): **E1c implementiert:** Evaluation-Reiter-UI
(`EvaluationDialog` + `EvaluationController`, `Evaluation/`-Modul), dritter, schlanker Controller
(kein `ccStdPluginInterface` -- kein Interaktionsmodus noetig, s. `session-handoff.md` "E1c
umgesetzt" fuer die Begruendung), eingebettet ueber denselben `SemiAutoReconDialog`-Mechanismus wie
die beiden Bestandsreiter. UI: DB-Selektion als Facet-Quelle, "Max distance"-Spinbox (Default
0.05), "Compute distances"-Button, Kennzahlen-Tabelle (Name/Point count/RMS/Mean/Max),
"Warn if RMS >"-Schwelle (Default 0.01) mit Zeilen-Einfaerbung, CSV-Export (Facet-UID-Spalte).
Damit ist der komplette Evaluation-Reiter (E1a-E1c) fertig. Build+Tests (SeededPlane 12/12,
Relations 65/65, EvaluationEngineTests 8/8, unveraendert) gruen, `cmake --install` erfolgreich.

## Vision

Beide bisherigen Plugins (`SeededPlanePlugin`, `qPlaneRelations`) werden zu EINEM Plugin
"Semi-Automatic Surface Reconstruction" fusioniert, mit drei Reitern in einem gemeinsamen
QTabWidget-Dialog:

1. **Seeded Planes** — seed-basierte Ebenenextraktion (bisheriger SeededPlanePlugin-Funktionsumfang,
   T0-T26-Stand).
2. **Trim & Relations** — Flaechenbeziehungen, Pick & Trim, Close Corner, DXF-/CSV-Export
   (bisheriger qPlaneRelations-Funktionsumfang, R1-R15-Stand).
3. **Evaluation** — implementiert (E1a-E1c): gescopte Cloud-zu-Facet-Distanzen als Scalar Field,
   Kennzahlen je Flaeche, CSV-Export.

Ziel: Contribution ins CloudCompare-Upstream-Projekt (PR). Upstream-RFC (GitHub Discussion) wird
vor Merge-Beginn (des fertigen Plugins ins Upstream-Repo, nicht zu verwechseln mit diesem
Migrations-"Merge") gepostet.

Namens-Isolation: Plugin-Name/Anzeigename haengt an GENAU EINER CMake-Variable
(`PLUGIN_STANDARD_QSEMI_AUTO_RECON` bzw. `PROJECT_NAME`/`AddPlugin( NAME ... )`, siehe
`CMakeLists.txt`) + EINER Info-Konstante (`info.json`/Plugin-Metadaten). Keine weiteren
Hardcodings des Namens im Code -- eine spaetere Umbenennung (Maintainer-Feedback) muss ein
Zwei-Zeilen-Diff bleiben.

## Migrationsplan

- **M1 -- IMPLEMENTIERT, manuelle P1-P4-Abnahme offen:** Plugin-Scaffold, SeededPlane-Umzug
  (Reiter 1 komplett funktional), Reiter 2/3 als leere Platzhalter, altes `SeededPlanePlugin`
  aus dem Build entfernt. `qPlaneRelations` blieb in diesem Batch UNVERAENDERT parallel im Build
  (kein Code-Umzug, kein Symbol-Konflikt -- disjunkter Code, siehe V60c in
  `session-handoff.md`).
- **M2 (dieser Batch) -- IMPLEMENTIERT, manuelle P1-P4-Abnahme offen:** qPlaneRelations-Umzug
  nach Reiter 2 "Trim & Relations" (git mv nach `TrimRelations/`, Klassennamen unveraendert,
  RelationEngine + 58 Tests mitgezogen), Tab-Wechsel-Guard fuer BEIDE Interaktionsmechanismen
  (`ccGLWindowSignalEmitter`-Direktverbindung fuer Reiter 1, `ccPickingHub` fuer Reiter 2, s.
  V61 in `session-handoff.md`), Ctrl+Z/Ctrl+Y kommen ueber den bestehenden
  `isVisible()`-Guard automatisch scoped (kein neuer Code noetig, V61-Nachweis). Altes
  `qPlaneRelations`-Plugin aus dem Build entfernt.
- **M3 (dieser Batch) -- Teile 1-3 IMPLEMENTIERT, Teil 4 zurueckgestellt:** letzte deutsche
  UI-Strings auf Englisch + Glossar (Teil 1), Kommentare der angefassten Dateien auf Englisch
  (Teil 2), TODO/HACK-Audit + Totcode-Dokumentation + B12-Debug-Logs hinter `traceB27()`-Kanal
  (Teil 3). Teil 4 (feedback-abhaengige Umbenennungen: Plugin-Name, ggf. Klassen-/Dateinamen,
  CMake-Integration, Qt-Zielversion) NICHT ausgefuehrt -- kein Maintainer-Feedback vorlag (nur
  der Auftrags-Platzhalter); folgt in einer Folgesession, sobald es vorliegt.
- **Evaluation-Reiter / E1 -- IMPLEMENTIERT (E1a-E1c):** gescopte Cloud-zu-Facet-Distanzen als
  Scalar Field, Kennzahlen je Flaeche, CSV-Export. V70-Kernfragen-Befund (Punkt-zu-Facet-Zuordnung,
  Rekonstruktionsoptionen, CC-SF-Muster) in `session-handoff.md` "E1 V70" dokumentiert. E1a
  (`isPointInsideConvexPolygon()`), E1b (`Evaluation/`-Kern: `EvaluationEngine` +
  `EvaluationAdapter`, `SASR_Deviation`-SF) und E1c (Evaluation-Reiter-UI: `EvaluationDialog` +
  `EvaluationController`, "Max distance"-Parameter, Kennzahlen-Tabelle, Warnschwelle, CSV-Export)
  sind umgesetzt, Details in `session-handoff.md` "E1a umgesetzt"/"E1b umgesetzt"/"E1c umgesetzt".
  Ggf. Upstream-RFC nach Fertigstellung.

## Evaluation-Reiter: fachlicher Rahmen (Abgrenzung, E1-Auftrag)

CloudCompare kann Cloud/Mesh-Distanzen bereits nativ berechnen (das allgemeine "Compute
Distances"-Werkzeug). Der Mehrwert dieses Reiters liegt NICHT in einer weiteren allgemeinen
Distanz-UI (die wuerde CC-Bordmittel duplizieren -- explizit NICHT bauen), sondern in:

- **Scoping:** Distanz je Facet nur gegen die dem Facet tatsaechlich ZUGEHOERIGEN Punkte, nicht
  gegen die gesamte Wolke -- via geometrisches Re-Scoping (Ebenen-Distanz + Konturtest gegen die
  AKTUELLE Facet-Kontur), s. V70b in `session-handoff.md`. Keine persistente
  Punkt-zu-Facet-Zuordnung existiert im Bestand (V70a) -- muss bei jeder Auswertung neu bestimmt
  werden, was gleichzeitig automatisch korrektes Verhalten fuer getrimmte Facets sicherstellt.
- **Aggregation:** Kennzahlen je Flaeche (RMS, Mittelwert, Max, Punktanzahl, ggf. Abdeckung),
  Warnfarben gegen eine Schwelle, CSV-Berichtsdatenbasis -- alles Dinge, die das allgemeine
  Distanz-Werkzeug nicht je-Flaeche aggregiert liefert.

Dieser Rahmen ist verbindlich fuer jede zukuenftige Erweiterung dieses Reiters: keine
allgemeine Distanz-Konfigurations-UI, kein Duplizieren von CC-Bordmitteln.

**NaN-Entscheidung (E1b, verbindlich):** Jeder Auswertungslauf setzt das `SASR_Deviation`-Scalar-
Field auf der Quellwolke VOLLSTAENDIG auf `NAN_VALUE` zurueck, bevor er nur die Punkte der
aktuell ausgewaehlten Facets neu befuellt -- Werte aus einem frueheren Lauf fuer inzwischen
abgewaehlte/entfernte Facets bleiben also NICHT stehen (volle Neuberechnung je Lauf, keine
additive Akkumulation ueber mehrere Laeufe hinweg). Begruendung: Vorhersagbarkeit (der SF-Zustand
haengt nur von der aktuellen Auswahl ab, nie von der Lauf-Historie), s. Herleitung in
`session-handoff.md` "E1 V70" (Offene Design-Frage).

**Aggregations-Entscheidung SF vs. Kennzahlen (E2, verbindlich):** Ueberlappen sich die Scopes
zweier selektierter Facets (ein Punkt liegt innerhalb der Kontur UND unter dem Max-distance-Gate
BEIDER Facets, z. B. an einer Innenecke), zeigt das `SASR_Deviation`-SF je Punkt den
VORZEICHENBEHAFTETEN Abstand zur NAECHSTEN dieser Facets (betragskleinster Wert,
`EvaluationEngine::shouldReplaceDeviation()`) -- nicht mehr den Abstand zum zuletzt verarbeiteten
Facet. Die Facet-KENNZAHLEN (RMS/Mittelwert/Max/Count je Facet) bleiben davon unberuehrt und werden
weiterhin je Facet ueber DESSEN vollen Scope berechnet -- ein Punkt im Ueberlappbereich zaehlt also
weiterhin zu den Kennzahlen JEDES seiner Facets. Begruendung: Kennzahlen beantworten "wie gut passt
DIESES Facet zur Wolke", das SF beantwortet "wie weit ist dieser PUNKT von der naechsten Flaeche" --
zwei verschiedene Fragen mit unterschiedlicher, jeweils in sich konsistenter Aggregation. s.
`session-handoff.md` "E2 umgesetzt".

## Architektur (Stand nach E1c, E1 abgeschlossen)

```text
qSemiAutoRecon/
  docs/                              # diese Doku
  include/, src/                     # Plugin-Wrapper (Tab-Dialog, Registrierung; besitzt alle
                                      # drei Tab-Controller: SeededPlanePlugin, qPlaneRelations,
                                      # EvaluationController)
  SeededPlanes/                      # M1: kompletter SeededPlane-Code (git mv, Klassennamen
                                      # unveraendert -- Umbenennung erst Batch 3)
    include/PlaneFitter.h, RegionGrower.h, SeedRegion.h, SeedManager.h,
            SeedVisualizationManager.h, SeedColorFeedbackManager.h,
            SeededPlaneDialog.h, SeededPlanePlugin.h
    src/... (Spiegelbild)
    tests/                           # eigenstaendiges Test-Executable (SeededPlanePluginTests,
                                      # Name unveraendert), unveraendert gruen (12/12)
  TrimRelations/                     # M2: kompletter qPlaneRelations-Code (git mv, Klassennamen
                                      # unveraendert)
    include/RelationEngine.h, PlanarEntityAdapter.h, PlaneRelationsDialog.h,
            qPlaneRelations.h, DxfCsvBuilder.h, DxfExporter.h
    src/... (Spiegelbild)
    tests/                           # eigenstaendiges Test-Executable (qPlaneRelationsTests,
                                      # Name unveraendert), unveraendert gruen (65/65)
    experiments/                     # R10-V0 Facet-Fidelity-Experiment (eigene Option, nicht
                                      # Teil des Standard-Builds)
  Evaluation/                        # E1a-E1c: CC-armer Kern + qCC_db-Adapter + UI, alle getrennt
    include/EvaluationEngine.h, EvaluationAdapter.h, EvaluationDialog.h, EvaluationController.h
    src/... (Spiegelbild)
    tests/                           # eigenstaendiges Test-Executable (EvaluationEngineTests),
                                      # gruen (8/8) -- EvaluationDialog/-Controller sind qCC_db-/
                                      # Qt-UI-gebunden, kein automatisierter Test (wie
                                      # PlaneRelationsDialog/qPlaneRelations)
```

Details zur V60-Machbarkeitsanalyse (Dialog-Basisklassen, Reparenting-Nachweis,
Symbol-Kollisions-Pruefung) und zur V61-Wechselwirkungsanalyse (Tab-Wechsel-Guard fuer beide
Interaktionsmechanismen) in `session-handoff.md`.

## Verbindliche Invarianten -- Trim & Relations

Konsolidiert aus dem FROZEN `qPlaneRelations/projectPlan.md` (M2-Doku-Konsolidierung, s.
AGENTS.md-Hinweis); seit R18 (2026-07-12/13) an die Nutzerentscheidung "Auto-Schnittlinien
komplett raus" angepasst -- Details/Herleitung im alten Dok bzw. `session-handoff.md` (R18).

- Results-Roots sind nach gemeinsamem Vorfahren der aktuellen Quellen gescoped. Kein Lauf darf
  fremde Szene-/Wolken-Roots ersetzen.
- Kantenidentitaet laeuft ueber Source-UniqueIDs plus Provenienz/Lineage, nicht ueber Namen.
- **R18 (Nutzerentscheidung 2026-07-12, Option a):** Compute Relations erzeugt KEINE
  Auto-Schnittkanten-Entities ("IntersectionEdge") und keine Auto-Corner-Marker mehr -- die
  getrimmten Facet-Konturen uebernehmen die visuelle Funktion. Die Paar-KLASSIFIKATION
  (Tabelle/Statuszeile) bleibt; deren edge-/corner-Zahlen beschreiben BERECHNETE Geometrie,
  keine Entities. Vorhandene `Source=auto`-Entities aus Bestandsszenen werden beim naechsten
  Compute-Relations-Lauf deterministisch entfernt (Blockersatz, jetzt mit
  `purgeEntityFromTrackedState()`-Disziplin). Interaktive Kanten werden von Compute Relations
  weiterhin nicht ersetzt.
- **Corner-Marker sind seit R18 ausschliesslich Gesten-Ergebnis:** die Corner-Stage
  (`rebuildCornersFromExistingEdges()`, genutzt von Close Corner, Update Corners und seit R18
  auch Compute Relations) liest NUR noch interaktive Kanten als Input -- kein Corner-Marker
  ohne lebende interaktive Kanten, die ihn begruenden (B32 by construction unmoeglich). Marker
  bleiben `Source=auto` getaggt (Semantik: "deterministisch ersetzbar", nicht "von Compute
  Relations erzeugt").
- **DXF-Export (R13/R18):** EDGES-/CORNERS-Layer werden zum Exportzeitpunkt LIVE aus der
  RelationEngine berechnet (identische Pipeline wie die Klassifikation: excludePairs fuer
  interaktiv abgedeckte Paare, kombinierter Corner-Schritt); Gesten-Kanten weiterhin aus ihren
  DB-Entities ("InteractiveEdge"); OUTLINES/CSV unveraendert facet-basiert. Alt-
  "IntersectionEdge"-Entities werden bewusst NICHT exportiert (stale by definition). Ein
  vorheriger Compute-Relations-Lauf ist fuer den Export keine Voraussetzung mehr.
- **DXF-Export-Einheiten (R19/B33):** die DXF-Datei wird in **Millimetern** geschrieben (x1000,
  isoliert in `DxfUnits::toMillimeters()`/`kMetersToMillimeters`,
  `TrimRelations/include/DxfUnits.h`) und deklariert `$INSUNITS = 4` im Header
  (`DxfExporter.cpp`, direkt nach `dxf.writeHeader()`) -- alle drei Layer (EDGES, CORNERS,
  OUTLINES, kuenftig HOLES) konsistent. Wurzelursache: Meter-Rohwerte ohne Einheitendeklaration
  wurden von SolidWorks (kein Skalierungs-Prompt beim Import) nach Zoll-Default interpretiert
  (~39x zu klein), LibreCAD zeigt Rohzahlen unabhaengig von der Einheit korrekt an. Die **CSV**
  bleibt bewusst in **Metern** (Datengrundlage, keine CAD-Zeichnung, kein Import-Fehlrisiko).
  Die Szene/DB selbst bleibt unangetastet (reine Schreibpfad-Transformation).
- Superseded Originalquellen bleiben erhalten und werden ausgeblendet. Plugin-eigene
  Zwischen-Facets duerfen geloescht werden, wenn Provenienz und Undo-Snapshots erhalten bleiben.
- Getrimmte Facets tragen `TrimSourceChain` und `PlaneRelations.TrimConstraints`. Beim
  Wiederherstellen immer vollstaendige Metadaten-Snapshots kopieren, keine
  Feld-fuer-Feld-Liste pflegen.
- `ccFacet` ist ein Komposit: Kontur und Polygon-Mesh sind eigene Kinder. Sichtbarkeit,
  Highlight, Display-Zuweisung und Supersession-Hide muessen diese Kinder beruecksichtigen.
- Facet-Picks koennen als Mesh-Kind eintreffen; Picking muss zum Facet-Vorfahren aufsteigen.
- Close Corner darf fruehere Trims nicht rueckgaengig machen (verletzte Constraints werden seit
  R11k explizit ueberstimmt statt abgebrochen, mit Statusmeldung).
- Wiederholte Trims/Corner-Laeufe aktualisieren vorhandene Paar-Kanten entlang der Lineage statt
  Duplikate zu erzeugen.
- Undo/Redo ist snapshot-basiert. UID-Wechsel nach Restore muessen in Undo- und Redo-Stacks
  nachgezogen werden. Neue Aktionen nach Undo leeren Redo.
- Facet-Namen duerfen maximal ein trailing ` (trimmed)` tragen.
- `purgeEntityFromTrackedState()` ist die verbindliche zentrale Vorstufe vor jeder
  plugin-initiierten Entity-Entfernung (s. AGENTS.md "Delete-/Lifetime-Fakt").
- Interaktion nutzt `ccPickingHub::addListener()` (exklusiv); Pick & Trim und Close Corner sind
  gegenseitig exklusive Modi. Ctrl+Z/Ctrl+Y sind ans Dialog-`isVisible()` gebunden (M2: dadurch
  automatisch auf den aktiven Tab gescoped, s. V61).

## Bekannte Totcode-Befunde in CloudCompare-Kern (nicht fixbar hier, Regel 7)

- **R10-V0, `ccFacet::getSurface()`:** liefert historisch unzuverlaessige Werte (Kern-Klasse,
  `libs/qCC_db`) -- `qPlaneRelations.cpp` (`createTrimmedFacetEntity()`, ~Zeile 1114) und
  `PlanarEntityAdapter.cpp` umgehen ihn deshalb bewusst und rekonstruieren die Facet-Flaeche
  stattdessen selbst (explizite Ebenengleichung + eigener Boundary-Punktesatz statt
  `ccFacet::Create()`s automatischem Refit). Kein Upstream-Fix in diesem Repo (Regel 7: keine
  Aenderungen an `libs/`/`qCC/`); dies ist reine Dokumentation eines bekannten Umgehungspfads,
  konsolidiert aus dem FROZEN `qPlaneRelations/projectPlan.md` (M3-Aufraeumen).

## Glossary (M3, English terms used consistently across both tabs)

Both tabs' user-visible text (UI strings, status messages, console log) uses these terms
consistently -- do not introduce synonyms for the same concept in new UI strings.

| Term | Meaning |
|---|---|
| Seed | User-picked anchor point (plus captured neighbourhood) that a plane is fitted from (Tab 1). |
| Facet | A `ccFacet` result entity: a bounded planar surface with a contour, as opposed to an unbounded `ccPlane`. |
| Trim | Clipping a planar entity's boundary against another plane, producing a new (trimmed) Facet. |
| Corner | The point where three planar entities meet ("Close Corner" gesture, "corner point" result entity). |
| Constraint | A previously-applied Trim cut recorded on a Facet (`PlaneRelations.TrimConstraints`), respected -- or explicitly overridden -- by later Trim/Close Corner operations. |
| Supersede | Marking an original source entity as replaced (hidden, tagged `Superseded`) by a newer trimmed/derived result, without deleting it. |
| Entity | Generic term for any planar source (`ccPlane`/`ccFacet`) collected by `PlanarEntityAdapter`. |
| Relation | A pairwise classification between two entities (coplanar/parallel/intersecting), optionally with a computed edge. |
| Group | A set of Seeds (Tab 1) fitted together as one shared plane (`SeedRegion::groupId`); user-assignable via Ctrl+Click at capture time or "Assign group..." in the seed table (T28), with its own display color (D12 palette). |
| Hole | A user-marked opening/penetration in a Facet ("Mark Hole" gesture, R16): a circle + center point + a short normal-direction line, grouped under a "Holes" folder, exported to a dedicated DXF layer + CSV companion. |

M3 also translated the two remaining German-language user-visible strings repo-wide (a
`QMessageBox` confirmation in `SeededPlanePlugin::clearSeeds()` and the Compute-Relations status/
console-log line in `qPlaneRelations::computeAndBuildResults()`) -- no German UI-visible text
should remain in either tab from this point forward.

## Pflege

Dieser Plan soll knapp bleiben. Historische Nachweise/Diagnosen gehoeren ins Handoff. Neue
Eintraege hier nur, wenn sie kuenftige Agentenentscheidungen direkt steuern.
