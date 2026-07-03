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
| Throttling | Keines der Vorbilder throttelt — **aber** beide picken auch nicht pro Event (ccTracePolylineTool projiziert nur eine bekannte 3D-Position neu). Sobald der Slot selbst `pointPicking()` aufruft (unser Fall), ist ein Zeit-Gate nötig: auf großen Wolken lief das ungedrosselt in einen wachsenden Lag (T4b-Praxistest, siehe unten). | `ccTracePolylineTool.cpp:400,449`; T4b-Implementierung |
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
SF "Seed ID" (NaN = neutral, Seed-Punkte = ID, letzter gewinnt bei Überlappung),
nicht-destruktiv: Anzeigezustand wird bei Clear restauriert, SF entfernt.

### T3 — Pixelkonstante, abschaltbare Marker — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Label-Punktmarker (bildschirmkonstant via `setRelativeMarkerScale`) statt welt-skalierter
Sphären; "Show markers"-Toggle über `setEnabled` am Wurzelknoten.
**Inkaufnahme:** cc2DLabel-Punktmarker haben keine Per-Marker-Farbe (folgen der globalen
Label-Farbe) — die Magenta-Färbung entfällt; Seed-Sichtbarkeit übernimmt das T2-Farb-SF.

### T4a — Recherche qBroom/TracePolyline — ✅ ERLEDIGT (2026-07-02)
Ergebnis in Abschnitt 3 eingearbeitet. Kernbefund: ccTracePolylineTool-Muster übernehmen,
kein Throttling, kein Neighborhood-Query im Hover-Pfad, `addToOwnDB`, `redraw(true, false)`.

### T4b — Hover-Vorschau Stufe 1 — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Muster: ccTracePolylineTool, mit einer wichtigen Korrektur gegenüber der ursprünglichen
Spec. Umsetzung: Octree einmalig in `startSeedCapture()` gebaut; Interaktionsmodus additiv
(`previousMode | INTERACT_SIG_LB_CLICKED | INTERACT_SIG_MOUSE_MOVED` statt pauschal
`INTERACT_SEND_ALL_SIGNALS` — reaktiviert dadurch Kamera-Navigation während Capture, die
vorher deaktiviert war); wiederverwendbare, gestippelte `ccSphere` (Radius = Seed-Radius)
via `addToOwnDB()`/`removeFromOwnDB()`, Bewegung per `setGLTransformation()`. `mouseMoved`-
Slot verwirft bei gehaltener Maustaste sofort (Drag). `setForeground()` entfällt (nur auf
`ccPolyline` verfügbar, nicht auf `ccSphere`).
**Korrektur (Praxistest, nicht in ursprünglicher Spec):** "Kein Throttling" hat sich auf
großen/dichten Wolken als falsch erwiesen — `pointPicking()` pro Event ist teuer genug,
dass ungedrosselte `mouseMoved`-Events in einen wachsenden, mehrsekündigen Lag liefen. Fix:
Zeit-Gate (`QElapsedTimer`, 50 ms, empirisch getestet gegen 30 ms/250 ms) direkt im
Hover-Slot vor dem Pick.
**Akzeptanz:** flüssige Vorschau auch auf großen Wolken (mit 50-ms-Gate bestätigt); Vorschau
verschwindet bei Drag, leerem Raum und Capture-Ende; Radius-Änderung im Dialog wirkt live;
kein Zustandsleck (Modus, Entity) nach Ende — alle Punkte manuell in qCC bestätigt.

### T5 — Hover-Vorschau Stufe 2: Dwell-Analyse — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Zwei-Wände-Frühwarnung, ohne den Hover-Pfad zu verteuern: `QTimer` (200 ms, `singleShot`),
bei jeder gültigen Hover-Position neu gestartet, Anzeige sofort invalidiert. Erst wenn der
Cursor ruht: `getPointsInSphericalNeighbourhood()` (bestehendes `captureSeedFromAnchorPoint()`
wiederverwendet) + `PlaneFitter::fitPlane()` (jetzt inkl. Eigenwertverhältnis) → Punktanzahl,
RMS und Eigenwertverhältnis im Dialog. Nachbarschaftspunkte-Highlighting (im Plan als
"optional" markiert) nicht umgesetzt, um den Scope klein zu halten.
**Akzeptanz:** Beim ruhenden Cursor über zwei nahen parallelen Ebenen ist die Warnung
(hoher RMS / schlechtes Eigenwertverhältnis) sichtbar, bevor geklickt wird; flüssiges
Bewegen bleibt unbeeinträchtigt — manuell in qCC bestätigt (8 Checklistenpunkte).
**Offen (Feinabstimmung, kein Blocker):** Warnschwellen (`kDwellRmsWarningFactor = 0.15f`,
`kDwellEigenRatioWarningThreshold = 0.05f`) sind ein erster Richtwert. Außerdem hat der
T5-Test ergeben, dass der T4b-Hover-Throttle-Wert (aktuell 50 ms) mit der zusätzlichen
Dwell-Timer-Last erneut auf 30 ms zurückgestuft werden sollte — im nächsten Durchgang
mitändern (siehe `AGENTS.md`, Hover-Vorschau-Fakten).

### T6 — Seed löschen (klein)
Tabellenzeile wählen → Button "Remove Seed": Seed aus `SeedManager` entfernen, zugehörigen
Marker und ggf. zugehörige `ccPlane`-Ergebnis-Ebene mitziehen. SF "Seed ID": wegen
"letzter gewinnt" bei Überlappung nicht nur die Punkte des gelöschten Seeds auf NaN setzen
(könnten zu einem verbleibenden Seed gehören) — komplett aus den verbleibenden Seeds neu
aufbauen. Seed-IDs bleiben stabil (keine Re-Nummerierung). Ohne Selektion: Button
deaktiviert oder No-Op mit Log-Hinweis. Verschieben = Löschen + neu capturen (kein eigenes
Feature).

### T6b — Keep Results (klein)
Button "Keep Results": Der aktuelle "SeededPlane Results"-Knoten wird umbenannt (z. B.
"SeededPlane Results (kept #<laufende Nr>)") und aus der Plugin-Verwaltung entlassen —
Clear und erneuter Fit fassen ihn nicht mehr an; der nächste Fit erzeugt einen frischen
Results-Knoten. Ohne vorhandene Ergebnisse: deaktiviert/No-Op. Konzeptioneller Vorgriff auf
das SurfaceModel (siehe T1-Eintrag): der Moment, in dem flüchtige Fit-Ausgabe zu
persistentem Ergebnis wird.

### T7 — Region Growing (Kernstück)
Löst das Zwei-Wände-Problem an der Wurzel statt es nur per Dwell-Warnung (T5) anzuzeigen.
Vorab klären (nur Bericht, kein Refactoring): Ist `PlaneFitter` aktuell frei von
CloudCompare-/Qt-Abhängigkeiten (nur CCCoreLib)?
**Neue Klasse `RegionGrower`**, so CC-arm wie möglich (Eingabe: Punktzugriff/Octree,
Seed-Punktliste, Parameter; Ausgabe: gewachsene Punktindex-Liste + finaler Fit).
**Algorithmus:** initialer PCA-Fit auf der Seed-Region → iterativ Kandidaten über
Octree-Kugelnachbarschaften um noch nicht verarbeitete Regionspunkte (FIFO-Front) → Punkt
aufnehmen, wenn Abstand zur aktuellen Ebene < Distanzschwelle → Ebene periodisch neu fitten
(z. B. alle N aufgenommenen Punkte) → Abbruch bei: kein Wachstum, Max-Punktzahl erreicht,
Max-Iterationen.
**Parameter im Dialog:** Distanzschwelle (Default: `max(2× Initial-RMS, kleiner
Absolutwert)`), Max-Punkte; Wachstumsradius = vorhandener Seed-Radius.
**Integration:** Checkbox "Region growing" beim Fit (Default an ist okay, aber
Single-Shot-Verhalten muss ohne Häkchen erhalten bleiben); gewachsene Region aktualisiert
SF-Färbung und Punktanzahl in der Tabelle; Ergebnis-Ebene (Ausdehnung!) basiert auf der
gewachsenen Region.
**Akzeptanz:** Bei zwei nahen parallelen Wänden bleiben Rückwand-Punkte außerhalb der
Distanzschwelle draußen — die gefittete Ebene liegt sauber auf der vorderen Wand.

### Später (eigene Meilensteine, erst nach T0–T7 planen)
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
