# Projektplan: SeededPlanePlugin für CloudCompare

Stand: 2026-07-02 · Ersetzt das alte Handoff-Dokument aus der ExamplePlugin-Phase (obsolet).

---

## 1. Vision

Das Projekt hat zwei gleichberechtigte Ebenen:

**Funktional:** Ein CloudCompare-Plugin zur seed-basierten Ebenenextraktion aus Punktwolken.
Der Nutzer pickt per Mausklick Seed-Punkte auf planaren Flächen (Wände, Böden, Bleche),
das Plugin fittet Ebenen und stellt sie als nutzbare Geometrie bereit. Zielgruppe ist der
reale Vermessungs-/Konstruktions-Workflow (3D-Aufmaß → CAD-taugliche Geometrie).

**Ur-Vision (aus den MVP1-Dokumenten rekonstruiert, 2026-07):** Das Projekt startete als
"qZADTools" mit einer größeren Werkzeugkette: brush-basierte Seed-Erfassung →
Batch-Auswertung aller Seeds → Segmentierung planarer Flächen → **Analyse von
Flächenbeziehungen** (Datenmodell SeedRegion / SurfaceModel / RelationGraph), Fernziele
Treppenerkennung, Trimmen, CAD-Export. Der aktuelle Stand deckt nur die untere Hälfte
(Seed → Fit) ab. Die obere Hälfte (SurfaceModel, Batch, RelationGraph) ist als
Langfrist-Meilenstein wieder im Plan (Abschnitt 4, "Später") und soll frühere
Design-Entscheidungen informieren (gefittete Ebenen als Vorstufe eines SurfaceModel
denken, nicht als reine Anzeigeobjekte).

**Workflow:** Das Projekt dient als Testbed für AI-gestützte C++/Qt-Plugin-Entwicklung
mit kontrolliertem Vorgehen: kleine reversible Änderungen, klare Validierung, saubere
Dokumentations- und Commit-Disziplin (Lehre aus Phase 1: alles landete in einem einzigen
Commit `052333f9`, die Historie ist als Wissensquelle wertlos).

## 2. Ist-Zustand (verifiziert durch Code-Analyse, Milestone 2.5)

Ort: `plugins/core/Standard/SeededPlanePlugin` · Build-Flag: `PLUGIN_STANDARD_SEEDED_PLANE=ON` (default OFF)

**Funktioniert:**
- Plugin-Registrierung (ccStdPluginInterface), QAction, aktiv bei genau einer selektierten Cloud
- Seed-Erfassung per Klick: `leftButtonClicked`-Signal, `INTERACT_SEND_ALL_SIGNALS`,
  `ccPointCloud::pointPicking()` mit Pixel-Toleranz, Octree-Kugelnachbarschaft
  (`getPointsInSphericalNeighbourhood`) → `SeedRegion` im `SeedManager`
- PCA-Ebenenfit (`PlaneFitter.cpp`): Kovarianz + Jacobi-Eigenwertzerlegung, RMS-Fehler.
  Hinweis: keine Punkt-Normalen der Cloud, nur die Ebenennormale pro Seed
- Marker: ccSphere (magenta) + cc2DLabel pro Seed unter Wurzelknoten "SeededPlane Seed Markers"
- Dialog: Cloud-Anzeige, Radius/Toleranz, Capture/Run Fit/Clear, Seed-Tabelle
  (ID, Punktzahl, Status, RMS, Normale)

**Fehlt:**
- ccPlane-Objekt der gefitteten Ebene (nur Konsolen-Log)
- Farb-Feedback auf der Wolke, Hover-Vorschau, pixelkonstante Marker, Seed-Editing,
  Pinsel-Selektion (die 5 TODOs im Code, `SeededPlanePlugin.cpp:173,229-232`)
- Region Growing (Fit nutzt nur die initiale Kugelnachbarschaft)
- Persistenz der Seeds, Undo/Redo, Tests, Build-Dokumentation

## 3. Geklärte technische Fakten (nicht erneut recherchieren)

| Frage | Antwort | Beleg |
|---|---|---|
| Feuert `mouseMoved` ohne Buttondruck? | **Ja**, wenn `INTERACT_SIG_MOUSE_MOVED` (512) gesetzt ist. Kein Buttons-Gate vor der Emission. | `ccGLWindowInterface.cpp:6332` |
| Header-Kommentar "only if a button is clicked" | **Veraltet/falsch**, Implementierung widerspricht. | `ccGLWindowInterface.h:98` |
| Mouse-Tracking | Bei `ccGLWindow` faktisch immer aktiv (`doSetMouseTracking` ignoriert Parameter); Gating rein über das Interaktionsflag. | `ccGLWindow.h:146` |
| Flag-Setzung | Additiv: `previousMode \| INTERACT_SIG_MOUSE_MOVED`, nicht pauschal `INTERACT_SEND_ALL_SIGNALS`. Beim Teardown restaurieren. | `ccGLWindowInterface.cpp:4398` |
| Hover vs. Drag | Im Slot via mitgeliefertem `event->buttons()` unterscheiden (`Qt::NoButton` = Hover). | Signal-Signatur |
| Referenzimplementierungen | ccTracePolylineTool (Polylinien-Tip-Vorschau), qBroom (bewegter Radius-Bereich), ferner ccGraphicalSegmentationTool, qCloudLayers u. a. | `ccTracePolylineTool.cpp:338`, `qBroomDlg.cpp:1294` |
| Bestes Hover-Vorbild | **ccTracePolylineTool**, nicht qBroom (dessen Hauptpfad ist drag-gebunden; der Hover-Nebenpfad nutzt Ebenen-Intersection statt Cloud-Pick). | T4a-Analyse |
| Throttling | **Keines der Vorbilder throttelt.** Stattdessen: billige Arbeit pro Event + leichter `redraw(true, false)` (nur 2D/Overlay-Layer). | `ccTracePolylineTool.cpp:400,449` |
| Hover-Pick-Kosten | `pointPicking()` ist mit vorhandenem Octree billig; **kein** `getPointsInSphericalNeighbourhood()` pro Hover-Event (teuer, bleibt click-only bzw. Dwell-gesteuert). Octree einmalig beim Capture-Start bauen. | `ccGenericPointCloud.cpp:340-378` |
| Vorschau-Entity | Über `glWindow->addToOwnDB()` einhängen (fensterlokal, nicht im Haupt-DB-Baum), `setForeground(true)`, ein-/ausblenden per `setEnabled()`, bewegen per `setGLTransformation()` (reine Translation, kein Geometrie-Neuaufbau). | `ccTracePolylineTool.cpp:332`, `qBroomDlg.cpp:594` |
| Teardown | Kein manuelles `disconnect` nötig: Modus-Restore ohne `INTERACT_SIG_MOUSE_MOVED` lässt das Signal an der Quelle verstummen; Entity per `removeFromOwnDB()` entfernen. | `ccTracePolylineTool.cpp:375-376` |
| Kugel verdeckt Pick? | Nein — `pointPicking()` betrachtet nur Punkte der übergebenen Cloud, die Vorschau-Sphäre ist kein Pick-Ziel. | T4a-Analyse |
| Fehltreffer (leerer Raum) | Einfach `setEnabled(false)` + Redraw, kein Fehler-UI (Muster ccTracePolylineTool). | `ccTracePolylineTool.cpp:460-464` |

T4a (qBroom-Recherche) ist damit **erledigt**.

## 4. Roadmap

Reihenfolge ist verbindlich; jeder Task endet mit Build + manueller Validierung in qCC
und einem Update von `session-handoff.md`. Ein Task = mindestens ein eigener Commit.

### T0 — Build-Verifikation — ✅ ERLEDIGT (2026-07-03, manuell)
Milestone-2.5-Stand kompiliert und läuft gegen aktuellen Master mit **Qt 6.11.1** /
VS2022 (die alte Qt5-Annahme aus der MVP1-Zeit ist obsolet). Plugin lädt in qCC,
Capture + Fit funktionieren. Verifiziertes Build-Recipe steht in `AGENTS.md`.
Damit sind die T0-Risiken (Fork-Drift, Qt-Inkompatibilität) ausgeräumt.

### T1 — ccPlane-Objekt erzeugen — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Gefittete Ebenen erscheinen als "Seed <ID> Plane" unter "SeededPlane Results" (Kind der
Cloud); Clear entfernt sie; erneuter Fit ersetzt den Ergebnis-Knoten (keine Duplikate).
**Design-Entscheidung (bewusst):** "Run Fit" hat Replace-Semantik — der Results-Knoten
ist eine abgeleitete Ansicht des aktuellen Seed-Bestands, kein Akkumulator (Idempotenz,
keine Duplikat-Anhäufung, eindeutige Seed↔Ebene-Zuordnung).
**Daraus abgeleitete Folgeaufgabe (Backlog, klein):** "Keep Results"-Aktion — entlässt
die aktuellen Ergebnis-Ebenen aus dem Plugin-Besitz (Knoten umbenennen, Plugin verwaltet
sie nicht mehr; Clear/Re-Fit fassen sie nicht mehr an). Konzeptioneller Vorgriff auf das
SurfaceModel: der Moment, in dem flüchtige Fit-Ausgabe zu persistentem Ergebnis wird.

### T2 — Farb-Feedback via Skalarfeld — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Neue Klasse `SeedColorFeedbackManager` pflegt ein Skalarfeld "Seed ID" auf der aktiven
Cloud: bei Capture werden die Punktindizes des Seeds eingetragen (überlappende Seeds:
letzter gewinnt, da rein zeitliche Aufruf-Reihenfolge), das Feld wird angezeigt
(`setCurrentDisplayedScalarField` + `showSF(true)`). Vor dem ersten Eingriff wird der
bisherige Anzeigezustand (aktives SF per Name, SF-/Farb-Sichtbarkeit) gemerkt; "Clear"
und Cloud-Wechsel entfernen das Feld wieder und restaurieren diesen Zustand vollständig.
Existiert bereits ein SF namens "Seed ID" (z. B. Altlast einer früheren Session), wird es
beim ersten Capture einmalig zurückgesetzt und danach wiederverwendet, keine Duplikate.
**Nötige Nebenänderung:** `SeedRegion`/`SeedManager` führen jetzt zusätzlich zu den
Punktkoordinaten auch die Punktindizes mit (nötig, um das Skalarfeld zu adressieren);
`PlaneFitter` und die T1-Ergebnislogik sind unverändert.
**Akzeptanz:** Seeds farblich unterscheidbar auf der Wolke; Clear stellt Ausgangszustand
her — manuell in qCC bestätigt (7 Checklistenpunkte inkl. Überlappung, Altlast-SF,
Cloud-Wechsel, T1-Regression).

### T3 — Pixelkonstante Marker (klein)
ccSphere-Marker durch cc2DLabel-Punktmarker ersetzen bzw. deren Marker-Größe nutzen
(Labels rendern bereits bildschirmkonstant). Welt-skalierte Sphären entfallen.
**Akzeptanz:** Markergröße bleibt bei Zoom konstant, Seed-ID weiter ablesbar.

### T4a — Recherche qBroom/TracePolyline — ✅ ERLEDIGT (2026-07-02)
Ergebnis in Abschnitt 3 eingearbeitet. Kernbefund: ccTracePolylineTool-Muster übernehmen,
kein Throttling, kein Neighborhood-Query im Hover-Pfad, `addToOwnDB`, `redraw(true, false)`.

### T4b — Hover-Vorschau Stufe 1 (mittel, Spec final)
Muster: ccTracePolylineTool. Umsetzung:
1. `startSeedCapture()`: Octree einmalig bauen; `INTERACT_SIG_MOUSE_MOVED` additiv zum
   Modus; Vorschau-`ccSphere` (Radius = Seed-Radius, Wireframe/Stippling) einmalig anlegen,
   `setForeground(true)`, `setEnabled(false)`, via `m_captureWindow->addToOwnDB()` einhängen
   (bewusst NICHT `m_app->addToDB()` — temporär, fensterlokal, unsichtbar im DB-Baum).
2. `mouseMoved`-Slot: erster Check `if (buttons != Qt::NoButton) { sphere->setEnabled(false);
   redraw(true, false); return; }`. Dann bestehendes `pickAnchorPoint()` wiederverwenden
   (octree-beschleunigt, billig). KEIN `getPointsInSphericalNeighbourhood()` hier.
3. Treffer: `setGLTransformation(Translation zum Pickpunkt)`, `setEnabled(true)`,
   `redraw(true, false)`. Fehltreffer: `setEnabled(false)` + Redraw. Kein Throttling.
4. `stopSeedCapture()`: Modus restaurieren (Signal verstummt an der Quelle, kein
   disconnect nötig), `removeFromOwnDB(sphere)`.
Radius-Änderung im Dialog muss die Vorschau-Sphäre aktualisieren.
**Akzeptanz:** flüssige Vorschau auch auf großen Wolken; Vorschau verschwindet bei Drag,
leerem Raum und Capture-Ende; kein Zustandsleck (Modus, Entity) nach Ende.

### T5 — Hover-Vorschau Stufe 2: Dwell-Analyse (mittel)
Zwei-Wände-Frühwarnung, ohne den Hover-Pfad zu verteuern: **Dwell-Timer** (~200 ms
QTimer, bei jeder Bewegung neu gestartet). Erst wenn der Cursor ruht:
`getPointsInSphericalNeighbourhood()` + Schnell-PCA auf der Nachbarschaft → Punktanzahl,
RMS und Eigenwertverhältnis im Dialog anzeigen; optional Nachbarschaftspunkte transient
highlighten. Bewegung → Anzeige invalidieren.
**Akzeptanz:** Beim ruhenden Cursor über zwei nahen parallelen Ebenen ist die Warnung
(hoher RMS / schlechtes Eigenwertverhältnis) sichtbar, bevor geklickt wird; flüssiges
Bewegen bleibt unbeeinträchtigt.

### T6 — Seed löschen (klein)
Tabellenzeile wählen → Seed aus SeedManager entfernen, Marker + SF-Einträge + ggf.
ccPlane mitziehen. Verschieben = Löschen + neu capturen (kein eigenes Feature).

### Später (eigene Meilensteine, erst nach T0–T6 planen)
- **Region Growing:** iteratives Wachsen über Ebenen-Distanz-Schwelle statt Single-Shot-Fit.
  Fachlich der wichtigste Schritt, löst das Zwei-Wände-Problem an der Wurzel. Vorher klären,
  ob `PlaneFitter` CloudCompare-frei testbar ist (→ Core/Shell-Trennung, Unit-Tests).
- **SurfaceModel + Batch-Auswertung (Ur-Vision):** gefittete Ebenen als eigenständige
  Ergebnisobjekte mit Metadaten; "Evaluate All Seeds"-Workflow über alle Seeds.
- **RelationGraph / Flächenbeziehungen (Ur-Vision):** Nachbarschaften, Winkel, Schnittkanten
  zwischen gefitteten Flächen; Fernziele Trimmen, Treppenerkennung, CAD-Export.
- **Pinsel-Selektion (Ur-Vision der Interaktion):** eigener Paint-Modus mit gesperrter
  Kamera; durch Hover-Vorschau deutlich weniger dringend, aber ursprünglich als
  Kerninteraktion gedacht — bei Wiederaufnahme qBroom-Drag-Pfad als Referenz.
- **Persistenz der Seeds, Undo/Redo.**

## 5. Arbeitsweise (verbindlich)

1. Ein Task pro Session, kein Scope-Creep. Erkenntnisse für spätere Tasks nur notieren.
2. Vor jeder Implementierung: betroffene Dateien lesen, Plan in 3–5 Sätzen formulieren,
   erst dann editieren.
3. Nach jeder Implementierung: Build, manuelle Validierung in qCC (Mensch), Commit mit
   aussagekräftiger Message (`T<Nr>: <was und warum>`), `session-handoff.md` aktualisieren.
4. Modell-Routing: Exploration/Repo-Suche → günstiges Modell; Implementierung,
   Architektur, Fehlerdiagnose → starkes Modell.
5. Neue technische Befunde (API-Verhalten, Stolperfallen) in Abschnitt 3 dieses Plans
   bzw. in `AGENTS.md` nachtragen — nichts nur im Chatverlauf lassen.
