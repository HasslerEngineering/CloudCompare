# Projektplan: SeededPlanePlugin für CloudCompare

Stand: 2026-07-04 (T23/T24/T25 implementiert, Build+Tests gruen, manuelle qCC-Validierung offen) · Ersetzt das alte Handoff-Dokument aus der ExamplePlugin-Phase (obsolet).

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

## 2. Ist-Zustand — HISTORISCH (Milestone 2.5, Stand vor T0–T7)

**Hinweis:** Dieser Abschnitt beschreibt den Wiederaufnahme-Zustand vom 2026-07-02.
Der aktuelle Funktionsumfang ergibt sich aus den ✅-Einträgen der Roadmap (Abschnitt 4);
die "Fehlt"-Liste unten ist bis auf Pinsel-Selektion, Persistenz, Undo und Tests abgearbeitet.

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
| Metadata-Schiene | `ccObject::setMetaData(QVariantMap, true)` ist die vorhandene Schnittstelle für namespaced Metadaten; qCC zeigt sie automatisch im Properties-Panel unter "Meta data" (numerisch/bool sichtbar). Kein Namensparsing als Primärschnittstelle nötig. | T15-Implementierung |
| `leftButtonClicked` und Drag | Das Signal wird bereits beim Mouse-Press emittiert; `m_mouseMoved` wird erst bei späteren Move-Events gesetzt und unterdrückt den Press nicht. `buttonReleased()` liefert keine Koordinaten, `mouseMoved` dagegen Position und Buttons. Klick-vs-Drag muss daher plugin-seitig bis Release verzögert werden. | `ccGLWindowInterface.cpp:6238-6276, 6328-6335, 6688-6706`; T16 |
| **Auto-Normal-Distance-Schwelle — genaue Statistik (T23-Schritt-0-Doku-Lücke)** | Größe: **RMS-Fehler des PCA-Ebenenfits** (`FittedPlane::rmsError`, quadratischer Mittelwert der Punkt-Ebene-Abstände entlang der Normalen, `PlaneFitter::fitPlane()`). Schätzer: Fit über die **Original-Seed-Region vor jedem Wachstum** (bei T24-Gruppen: über die Vereinigung der Original-Regionen aller Gruppenmitglieder, ein gemeinsamer RMS). Faktor: **`max(2.0 × RMS, 1e-6)`** (`SeededPlanePlugin.cpp`, `fitSeedUnit()`, unverändert seit T9). **Wirkverhalten:** korrekt pro Einheit (Seed oder Gruppe) — jede Einheit bekommt ihre eigene, aus ihrem eigenen Erst-Fit abgeleitete Schwelle, auch bei "Update Fits" über mehrere Seeds gleichzeitig. **Anzeigeverhalten (Dialog-Label "Last used normal distance"):** zeigt nur den Wert der **ersten** Einheit in diesem Lauf, die tatsächlich über ihre Capture-Region hinausgewachsen ist (`appliedNormalDistance`-Variable, wird nur einmal pro `runFitForAllSeedsImpl()`-Aufruf gesetzt) — bei mehreren Seeds/Gruppen mit Auto-Schwelle im selben Lauf sind die tatsächlich je Einheit verwendeten Werte (korrekt in `SeededPlane.MaxNormalDistance`-Metadaten je Ergebnis-Plane sichtbar) im UI-Label **nicht** einzeln sichtbar, nur der erste. Kein Bug (Anzeige war laut T9(e) immer schon als reiner Hinweis gedacht, nie als vollständiges Protokoll), aber bislang nicht dokumentierte Einschränkung. | `SeededPlanePlugin.cpp` (`fitSeedUnit()`, vormals der Fit-Teil von `runFitForAllSeedsImpl()`), `PlaneFitter.cpp:84-97` |
| **Region-Growing-Refit-Kadenz (T25-Schritt-0/V1-Verifikation)** | **Widerlegt die T25-Auftragsannahme "Erst-Fit-Ebene des Seeds konstant":** `RegionGrower::grow()` refittete bereits **vor** T25 periodisch gegen die bis dahin akzeptierte Region — Kadenz **`refitEveryNPoints` (Default 50), gemessen in akzeptierten Punkten, nicht Ringen/BFS-Wellen und nicht UI-konfigurierbar** (`RegionGrower.cpp`, Feld existierte bereits seit T9). Es gab also nie eine Wachstumsphase gegen eine eingefrorene Erst-Ebene. T25 führt daher **keine grundsätzlich neue Refit-Fähigkeit** ein, sondern (a) eine **alternative Kadenz** ("adaptiveRefit"-Option: einmal pro BFS-Ring statt alle 50 Punkte) und (b) das tatsächlich neue Sicherheitsnetz: den **Seed-Offset-Rollback** (kein Äquivalent existierte vorher). Default `adaptiveRefit=false` reproduziert die alte Punktzahl-Kadenz bit-identisch (Regressionstests `RegionGrower_*`, 10/10 vor T25 weiterhin grün). | `RegionGrower.h/.cpp` vor und nach T25; `tests/test_region_grower.cpp` |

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
`kDwellEigenRatioWarningThreshold = 0.05f`) sind ein erster Richtwert. Der Hover-Throttle
wurde in der Batch-Session auf 30 ms gesetzt (Commit `1710c204`) und mit den
T6/T7-Änderungen auf großer Wolke validiert.

### T6 — Seed löschen — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Button "Remove Seed" (nur aktiv bei Tabellenselektion) entfernt Seed aus `SeedManager`,
Marker (`SeedVisualizationManager` trackt Marker jetzt per Seed-ID in einer Map für
gezieltes Entfernen) und ggf. `ccPlane`-Ergebnis-Ebene (Plugin trackt `seedId → ccPlane*`;
wird der Results-Knoten dadurch leer, wird er mitentfernt). SF "Seed ID" wird komplett aus
den verbleibenden Seeds neu aufgebaut (`rebuildSeedColorFeedback()`, via `clear()` +
erneutes `applySeed()` je Seed) statt nur die Punkte des gelöschten Seeds zu invalidieren —
wegen "letzter gewinnt" könnten die sonst fälschlich einem verbleibenden Seed gehören.
Seed-IDs bleiben stabil.

### T6b — Keep Results — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Button "Keep Results" (nur aktiv wenn Ergebnisse vorhanden) benennt den aktuellen
"SeededPlane Results"-Knoten um (`SeededPlane Results (kept #<laufende Nr>)`) und setzt
den internen Root-Zeiger sowie die Seed→Plane-Map zurück — Clear/Re-Fit fassen den Knoten
danach nicht mehr an, der nächste Fit erzeugt einen frischen Results-Knoten.

### T7 — Region Growing — ✅ ERLEDIGT (2026-07-03, validiert in qCC inkl. Zwei-Wände-Kernfall)
`PlaneFitter` bestätigt frei von CloudCompare-/Qt-Abhängigkeiten (nur `<Jacobi.h>`,
`<SquareMatrix.h>`, `<algorithm>`, `<cmath>` — reines CCCoreLib). Neue Klasse `RegionGrower`
folgt demselben Muster: nur `CCCoreLib::DgmOctree` + `PlaneFitter`/`FittedPlane`, kein
`ccOctree`/Qt (Aufrufer übergibt `ccOctree*` direkt als `DgmOctree*`, da `ccOctree` von
`DgmOctree` erbt). Algorithmus wie geplant: initialer PCA-Fit → FIFO-Front über
Octree-Kugelnachbarschaften um noch unverarbeitete Regionspunkte → Aufnahme bei Abstand
< Distanzschwelle zur (alle `refitEveryNPoints` neu gefitteten) Ebene → Abbruch bei leerer
Front (= kein Wachstum mehr), Max-Punktzahl oder Max-Iterationen (Sicherheitsnetz).
Dialog: Checkbox "Region growing" (Default an, ohne Häkchen exakt das alte
Single-Shot-Verhalten), Distanzschwelle-Feld (0/"Auto" = `max(2× initiales RMS, kleiner
Absolutwert 1e-6)`, wird nach erstem Wachstum als konkreter Wert zurückgeschrieben) und
Max-Punkte-Feld (0 = unbegrenzt). Bei erfolgreichem Wachstum ersetzen die gewachsenen
Punkte/Indizes `seed.points`/`seed.pointIndices` direkt, wodurch Tabellenpunktzahl,
"Seed ID"-Farb-SF (erneutes `applySeed()`) und `ccPlane`-Ausdehnung automatisch die
gewachsene Region widerspiegeln, ohne dass `createPlaneEntity()` angefasst werden musste.
**Akzeptanz (manuell validiert, inkl. Zwei-Wände-Kernfall):** Rückwand-Punkte
bleiben außerhalb der Distanzschwelle draußen, da die Front nur über die Kugelnachbarschaft
bereits akzeptierter Punkte wächst und die Lücke zwischen den Wänden nicht überspringt.

### T9 — Region-Growing-Parameter-Rework — ✅ ERLEDIGT (2026-07-03, validiert in qCC)
Nutzerfeedback nach T7-Validierung. Fünf zusammenhängende Änderungen:
**(a) Wachstumsradius entkoppeln:** Der In-Ebene-Suchradius der FIFO-Front ist derzeit
hart an den Seed-Radius gekoppelt. Neues Dialogfeld "Wachstumsradius" (0 = Seed-Radius
verwenden), als eigener `RegionGrower`-Parameter. Motivation: großzügig in der Ebene
suchen dürfen, ohne den Capture-Radius zu ändern.
**(b) Schwelle klar benennen:** Die bestehende "Distanzschwelle" ist bereits der
Punkt-zu-Ebene-Abstand entlang der Normalen — UI-Label und interne Benennung auf
"Max. Normalabstand" ändern (Semantik unverändert). Zusammen mit (a) wird das
Akzeptanzvolumen eine flache Scheibe (in der Ebene weit, senkrecht eng) — hält Kanten
sauber, weil Punkte der Nachbarfläche am Kantenband nicht mehr eingesammelt werden.
**(c) Max. Fläche statt Max. Punkte:** UI-Feld "Max. Fläche [Einheiten², bei Wolken in
Metern = m²]" (0 = unbegrenzt) ersetzt das Max-Punkte-Feld. Definition: Fläche der
2D-Bounding-Box der auf die aktuelle Fit-Ebene projizierten Regionspunkte — dieselbe
Basis wie die spätere ccPlane-Ausdehnung, das Limit entspricht also dem sichtbaren
Ergebnis. Inkrementell zwischen Refits erweitern, bei jedem Refit aus allen
Regionspunkten neu berechnen (Ebenen-Frame ändert sich). Interner Iterations-/Punkte-
Hardcap bleibt als Sicherheitsnetz bestehen (nicht mehr im UI).
**(d) Idempotenz:** Original-Capture-Indizes in `SeedRegion` getrennt aufbewahren;
Wachstum startet bei jedem "Run Fit" von der Original-Region, nicht von der zuvor
gewachsenen — wiederholtes Fitten liefert identische Ergebnisse (T1-Designentscheidung
"Replace-Semantik/Idempotenz" gilt damit auch für Growing).
**(e) Auto-Schwellen-Anzeige statt Rückschreibung:** Der automatisch bestimmte
Normalabstand wird nicht mehr ins Eingabefeld zurückgeschrieben (sonst erbt Seed 2
stillschweigend die Schwelle von Seed 1), sondern nur als Anzeige-Label
("zuletzt verwendet: …") dargestellt; Eingabefeld 0/Auto bleibt 0.
**Akzeptanz:** Kantentest Wand/Boden: großer Wachstumsradius + enger Normalabstand →
Region endet sauber an der Kante; Flächenlimit stoppt das Wachstum hart; doppeltes
"Run Fit" ändert Punktzahl nicht mehr; Single-Shot (Checkbox aus) unverändert.
Alle 6 Punkte der manuellen qCC-Prüfcheckliste wurden am 2026-07-03 bestätigt.

### T10 — Unit-Tests für PlaneFitter und RegionGrower (mittel)
Erst jetzt möglich, weil beide Klassen CC-/Qt-frei sind. Eigenständiges Test-Executable
(neue CMake-Option `PLUGIN_STANDARD_SEEDED_PLANE_TESTS`, Default OFF), verlinkt nur
CCCoreLib + die beiden Klassen — kein Qt, kein qCC, kein externes Test-Framework
(schlichte Check-Helfer + Rückgabecode genügen, gern CTest-registriert).
Synthetische Wolken als Testfälle: (1) perfekte Ebene → Normale exakt, RMS ≈ 0;
(2) verrauschte Ebene → RMS ≈ Rauschamplitude, Eigenwertverhältnis klein;
(3) zwei parallele Ebenen im Abstand > Normalabstand → Growing bleibt vollständig auf
der Startseite; (4) 90°-Kante (zwei senkrechte Ebenen) mit großem Wachstumsradius und
engem Normalabstand → kein Punkt der zweiten Ebene in der Region (testet T9 direkt);
(5) Flächenlimit → Wachstum stoppt, Fläche ≤ Limit; (6) Idempotenz → zweiter Lauf von
der Original-Region liefert identische Punktmenge.
**Akzeptanz:** Tests bauen über die CMake-Option, laufen grün, und schlagen nachweislich
fehl, wenn man eine Schwelle absichtlich verstellt (kurzer Negativ-Nachweis im Handoff).
**Zweck:** Schwellen-Tuning und künftige Algorithmus-Änderungen ohne manuelle
qCC-Validierungsrunden — der Mensch ist aktuell der Flaschenhals, nicht die Agent-Kapazität.

### T11 — Inkrementelles Fitten — ✅ ERLEDIGT (2026-07-03, in qCC validiert)
`SeedRegion` speichert nach einem erfolgreichen Fit die effektiv verwendeten Parameter:
Normalabstand, Wachstumsradius, Flächenlimit, Winkel-Gate und Growing an/aus. "Run Fit For
All Seeds" überspringt Seeds mit gültigem Ergebnis und unveränderten Parametern; alle
anderen werden gemäß T9-Idempotenz von ihrer Original-Region aus neu gefittet. Ergebnis-
Ebenen übersprungener Seeds bleiben unangetastet: Replace-Semantik gilt pro Seed über die
vorhandene `seedId → ccPlane*`-Map, nicht mehr pauschal für den Results-Knoten. Neuer Button
"Refit All" erzwingt die Neuberechnung aller Seeds.
**Validierungsbefund:** Die Logik funktioniert fachlich wie beabsichtigt (nur neue/geänderte
Seeds werden aktualisiert, unveränderte Ergebnisse bleiben erhalten). Der UI-Text
"Run Fit For All Seeds" bzw. die Sprachregel "fitted N, skipped M" ist dafür aber irreführend
und wird in T14 auf "Update Fits" / "updated N, kept M" bereinigt.

### T12 — Wachstums-Gates gegen Schnittlinien-Kriechen — ✅ ERLEDIGT (2026-07-03, 10/10 Tests grün und in qCC validiert)
Beim Expandieren eines Front-Punkts wird dessen ohnehin abgefragte Kugelnachbarschaft genau
einmal per Patch-PCA (`PlaneFitter`) geprüft. Expansion nur, wenn der orientierungsfreie
Winkel zwischen Patch- und Regionsnormale höchstens `maxNormalAngleDeg` beträgt (Dialog,
Default 20°, 0 = aus) und das Patch-Eigenwertverhältnis höchstens der internen, an T5
orientierten Planaritätsschwelle entspricht. Patches mit weniger als 3 Punkten passieren
das Gate nicht; keine PCA pro Kandidat. `RegionGrower` bleibt CC-/Qt-frei. Tests: Fall 7
zwei sich mit 60° schneidende Ebenen ohne Übertritt; Fall 8 ein 170°-Knick, mit Gate
getrennt und mit 0°-Gate zusammengewachsen, inklusive Negativ-Nachweis.
**Praxisbefund:** Auf glatten Holzflächen mit SLAM-/MLS-Rundung kann ein deutlich strengerer
Wert als der Default sinnvoll sein; im validierten Fall war **5°** für "Max. Normal Angle"
passend. Kontext der Testdaten: SLAM-Scanner ungefähr ±1,5 cm Ungenauigkeit; MLS-Filter mit
5 cm Suchradius, wobei 3 cm vermutlich ebenfalls gereicht hätten.

### T13 — Clear-Schutz und Snapshot-Undo — ✅ ERLEDIGT (2026-07-03, in qCC validiert)
"Clear Seeds" fragt bei mindestens einem Seed per `QMessageBox` nach. Plugin-interner
Undo-Stack (Tiefe 10) speichert Snapshots des vollständigen `SeedManager`-Zustands vor
Capture, Remove, Clear und Run Fit/Refit All. "Undo" stellt Seeds einschließlich Original-
Indizes und T11-Fit-Parametern wieder her und baut Marker, Farbfeedback und gültige Ergebnis-
Ebenen durch idempotentes Re-Fit neu auf. Kein Redo, kein CloudCompare-weites Undo; bereits
gekepte Results-Knoten bleiben außerhalb des Plugin-Besitzes und des Undo-Scopes. Der
Button ist bei leerem Stack deaktiviert.

### T14 — Production UI Cleanup — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Nur UI-/Sprachbereinigung, keine Algorithmusänderung. Ziele: "Run Fit For All Seeds" in
"Update Fits" umbenennen, Statussprache von "fitted/skipped" auf "updated/kept" drehen,
die Debug-Tabelle standardmäßig einklappen/aus dem Hauptfluss nehmen, den Dwell-Hinweis
kompakter machen und den Dialog im Alltagszustand sichtbar beruhigen. Remove Seed bleibt
über den Details-Bereich bzw. die Tabellenselektion erreichbar. Regressionen auf T11–T13
(Update/Refit, Undo/Clear, Keep Results, Hover/Dwell) manuell gegenprüfen.
**Implementiert:** Buttontext jetzt "Update Fits"; normaler Lauf meldet/loggt
"updated N, kept M"; `Refit All` bleibt separat. Die Seed-Tabelle steckt in einem
standardmäßig eingeklappten "Debug Details"-Bereich; Remove Seed blieb daran gekoppelt und
liegt deshalb ebenfalls dort. Dwell-Hinweis auf kompaktere "Hover pause"-Sprache gekürzt;
Warnungen bleiben rot/fett.
**Validierungsbefund:** Im Capture-Modus erzeugt der Beginn einer Links-Drag-Rotation
fälschlich einen Seed. Das Verhalten ist vermutlich seit T4b latent und wurde erst durch
die Alltagsnutzung auffällig; T16 behebt es.

### T15 — Plane Result Metadata for Future Surface Consumers — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
SeededPlane erzeugt weiter dieselben `ccPlane`-Ergebnisobjekte, ergänzt sie aber um ein
stabiles namespaced Metadata-Schema auf Plane-Ebene und am aktuellen Results-Root. Ziel ist
eine robuste Maschinen-Schnittstelle für spätere quellenagnostische Folge-Plugins, ohne
jetzt schon ein SurfaceModel-/Verschnitt-Plugin oder einen RelationGraph zu bauen. Keep
Results muss Metadaten erhalten; Undo/Rebuild muss sie beim Neuaufbau erneut korrekt setzen.
**Implementiert:** `ccPlane`-Ergebnisse tragen jetzt `SeededPlane.*`-Metadaten für Schema-
Version, Typ, Quelle, Seed-ID, Punktzahl, RMS, Normale, Zentroid sowie die effektiv
verwendeten Growing-Parameter. Der aktuelle Results-Root trägt ebenfalls `SeededPlane.*`
(`SchemaVersion`, `CollectionType`, `SourcePlugin`); bei Keep Results kommen `Kept=true`
und `KeptIndex` hinzu. Umsetzung basiert direkt auf `ccObject::setMetaData(QVariantMap, true)`,
also ohne Namensparser und ohne Kopplung an ein künftiges Folge-Plugin.

### T16 — Klick-vs-Drag: kein Seed bei Rotations-Drag — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Vor der Implementierung wird das tatsächliche Emissionsverhalten von
`ccGLWindowInterface::leftButtonClicked` einschließlich vorhandener Drag-Unterdrückung und
verfügbarer Press-/Release-/Move-Signale im Core verifiziert. Der Fix bleibt plugin-seitig:
Ein Seed entsteht nur bei einem echten Klick ohne Bewegung über der Qt-Drag-Schwelle;
Links-Drag rotiert die Kamera ohne Seed. Hover/Dwell, 30-ms-Gate und Capture-Teardown
bleiben unverändert.
**Implementiert:** Der Press legt nur einen Pending-Klick an. `mouseMoved` verwirft ihn bei
Linksbewegung ab `QApplication::startDragDistance()`; erst `buttonReleased()` erzeugt den
Seed an der Press-Position. Der Pending-Zustand wird bei Capture-Start und -Ende verworfen.

### T17 — Kontinuierlicher Capture-Modus + ESC-Leiter — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Capture bleibt nach jedem Seed aktiv und der Capture-Button wird zum Start/Stop-Toggle.
ESC beendet im aktiven Capture-Modus nur den Modus und räumt Interaktionsmodus, Preview und
Dwell-Timer auf; außerhalb des Modus schließt ESC das Tool. Dialog-ESC und GL-Fokus werden
über einen nur während Capture aktiven Event-Filter vereinheitlicht. Beim Schließen über ESC
oder X werden ausstehende Fits mit der T11-Logik aktualisiert, aktuelle Results mit der
Keep-Results-Semantik inklusive T15-Metadaten übernommen und anschließend Marker, Seed-SF,
Cloud-Anzeigezustand und Undo-Stack vollständig zurückgebaut. Ohne Seeds entstehen keine
Ergebnisse.
**Implementiert:** Capture ist ein Toggle und bleibt nach erfolgreichen Seeds aktiv. Dialog-
ESC sowie ein am zuletzt verwendeten GL-Widget installierter Event-Filter bilden die
zweistufige ESC-Leiter auch bei unverändertem GL-Fokus ab; der Filter bleibt deshalb bis zum
Tool-Schließen installiert. Der gemeinsame Close-Finalizer aktualisiert Fits inkrementell,
keept den aktuellen Results-Root und räumt Seeds, Marker, Seed-SF sowie Undo vollständig auf.
**Validierungsbefunde:** Nach einem Undo-Klick verschwindet der Dialog optisch und wird erst
nach einem App-Fokuswechsel wieder sichtbar (T18). Außerdem wurden nach erneutem Plugin-Start
und anschließendem Speichern einmalig doppelte gefittete Ebenen beobachtet; der Befund war
bisher nicht reproduzierbar und wird in T19 über den Wiederöffnungs-/Instanzpfad untersucht.

### T18 — Dialog nach Undo verdeckt/verschwunden — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Den Undo-Pfad einschließlich Snapshot-Rebuild, DB-/Redraw-Aufrufen und Dialogzustand vor
und nach dem Rebuild untersuchen. Window-Parent/-Flags und `isVisible()` verifizieren; die
Arbeitshypothese einer reinen Z-Order-Verdeckung nicht ungeprüft übernehmen. Minimaler Fix
entsprechend dem Befund, ohne Timer oder Polling. Undo, Clear+Undo und Undo im Capture-Modus
müssen den Dialog durchgehend sichtbar und bedienbar lassen; T17s ESC-Leiter bleibt intakt.
**Analyse/Fix:** Der Undo-Pfad zerstört oder versteckt den Dialog nicht und enthält keinen
explizit aktivierenden/hebeartigen Aufruf; der DB-/Visual-Rebuild ändert nur Modell und
GL-Anzeige. Der Dialog war jedoch als normales `QDialog(parent)` konfiguriert und konnte
damit hinter sein Hauptfenster geraten. Analog zu den qCC-Werkzeugdialogen verwendet er
jetzt `QDialog(parent, Qt::Tool)`, wodurch die Owner-Z-Order korrekt bleibt.

### T19 — Single-Instance-Guard + Duplikat-Pfad schließen — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Den heutigen `doAction()`-/`ensureDialog()`-Pfad bei bereits offenem Tool und den gemeldeten
Duplikatpfad explizit analysieren und soweit lokal möglich reproduzieren. Wiederholtes
Auslösen der Plugin-Action darf keine zweite Dialog-/State-Instanz erzeugen, sondern muss
den bestehenden Dialog mit unverändertem Seed-/Result-/Undo-Zustand per `raise()` und
`activateWindow()` nach vorn holen. Zu jedem Zeitpunkt existieren höchstens ein vom Plugin
verwalteter Results-Root und ein Undo-Stack.
**Analyse/Fix:** `ensureDialog()` erzeugte bereits nur bei `m_dialog == nullptr` einen
Dialog; Results-Root und Undo-Stack sind ebenfalls je ein Member der Plugin-Instanz. Der
vermutete Zwei-Dialog-Mechanismus ist über den QAction-Codepfad daher nicht reproduzierbar.
Zusätzlich beendet `doAction()` jetzt bei einem sichtbaren Dialog den Pfad sofort nach
`raise()`/`activateWindow()`, sodass weder Selection-/Cloud-Wechsel noch Refresh den
laufenden Zustand berühren.
**Duplikat-Rätsel GEKLÄRT (2026-07-04, durch Johannes reproduziert, Ursache nicht in T19,
sondern Semantik-Konflikt T6b × T17):** Reproduktionsschritte: Seeds fitten → manuelles
"Keep Results" → Tool schließen. Ursache: `keepResults()` (T6b) leert `m_planeEntitiesBySeed`
und setzt `m_planeResultsRoot = nullptr`, lässt aber `seed.fitted`/`seed.fitParameters`
(T11) und das Member `m_fittedPlanes` unangetastet — nach Keep besitzt also **kein** Seed
mehr einen im Plugin getrackten Ergebnis-Eintrag, obwohl alle Seeds weiterhin als "fitted"
gelten. Der T17-Close-Pfad ruft `runFitForAllSeedsImpl(false)` auf, deren
Skip-Bedingung zusätzlich zu `seed.fitted`/`paramsMatch` auch
`m_planeEntitiesBySeed.find(seed.id) != end()` verlangt (`SeededPlanePlugin.cpp:764-766`)
— nach Keep ist diese Bedingung für **alle** Seeds falsch, der Close-Pfad fittet daher
sämtliche Seeds erneut und keept den neu entstandenen Root → identischer zweiter
Ebenensatz. Kein Zusammenhang mit Dialog-Instanzen; die T19-Analyse (kein Zwei-Dialog-Pfad
über `doAction()`) bleibt korrekt und unverändert gültig. Fix: **T20**.

### T20 — Close-Semantik: kein Refit gekeepter oder parameter-veralteter Seeds — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Duplikat-Reproduktion (Fitten → Keep Results → Schließen erzeugte einen zweiten,
identischen Ebenensatz) ist mit dem `onlyResultlessSeeds`-Fix nicht mehr reproduzierbar;
Abnahme durch Johannes bestanden.
**Design-Entscheidung (Planungsebene, verbindlich):** Der Close-Pfad (ESC-ESC und X,
T17) folgt dem Prinzip "Was sichtbar ist, wird behalten — plus Fits nur für Seeds
ohne jedes Ergebnis":
1. "Keep Results" invalidiert die Seeds nicht mehr: Die per T11 pro Seed gespeicherten
   Fit-Zustände bleiben nach dem Keep als "erfüllt (extern/kept)" erhalten. Ein Seed
   gilt nur dann als ergebnislos, wenn er nie gefittet wurde oder nach dem letzten
   Fit/Keep neu gesetzt bzw. inhaltlich verändert wurde (in der aktuellen Codebasis
   deckungsgleich mit `!seed.fitted`, da nichts sonst `fitted` nachträglich zurücksetzt).
2. Der implizite Update-Fits-Lauf im Close-Pfad fittet ausschließlich ergebnislose Seeds
   im Sinne von (1). Insbesondere fittet er nicht Seeds, die lediglich parameter-veraltet
   sind (Dialogwerte geändert, Update Fits nie gedrückt) — deren zuletzt sichtbare Ebenen
   werden unverändert übernommen. Parameteränderungen anzuwenden bleibt allein Aufgabe des
   expliziten Update-Fits-/Refit-All-Buttons. (Bewusste Verschärfung der ursprünglichen
   T17-Formulierung "ohne gültiges Ergebnis bzw. mit geänderten Parametern".)
3. Ergibt (2) keine zu fittenden Seeds und existiert kein plugin-eigener Results-Root,
   erzeugt der Close-Pfad keinen neuen Root (nur Teardown gemäß T17: Marker, SF,
   Anzeigezustand, Undo-Stack).
**Umsetzung:** `runFitForAllSeedsImpl()` bekommt einen zusätzlichen Modus-Parameter
(`onlyResultlessSeeds`), der die Skip-Bedingung für Seeds auf `seed.fitted` reduziert
(ohne `paramsMatch`- oder `m_planeEntitiesBySeed`-Abhängigkeit). Der T17-Close-Pfad ruft
diesen Modus auf; die bestehenden Buttons "Update Fits"/"Refit All" bleiben unverändert
auf der bisherigen Skip-Logik. Kein paralleles Flag-System — Wiederverwendung der
bestehenden T11-Zustandsstrukturen (`SeedRegion::fitted`, `SeedFitParameters`).
**Akzeptanz:**
1. Fitten → Keep Results → Schließen (ESC-ESC und separat via X testen): exakt EIN
   Ebenensatz im Baum (der gekeepte), kein zweiter Root, kein Refit.
2. Fitten → Keep → EINEN neuen Seed setzen → Schließen: gekeepter Satz unverändert,
   neuer Root enthält AUSSCHLIESSLICH die Ebene des neuen Seeds.
3. Fitten → Parameter ändern (ohne Update Fits) → Schließen: sichtbare Ebenen werden
   genau einmal übernommen, kein Refit mit den neuen Parametern.
4. Fitten → Schließen ohne Keep (Normalfall): Verhalten wie bisher (ein Satz, gekeept).
5. Regression: T17-ESC-Leiter, T13-Undo, T11-Update-Fits/Refit-All, T19-Guard.

### T23 — Leertaste toggelt Capture-Modus — ✅ ERLEDIGT (2026-07-04, Build gruen; manuelle qCC-Validierung steht aus)
Umsetzung nach dem in AGENTS.md dokumentierten Shortcut-Mechanismus (qPlaneRelations R9i):
`QShortcut(Qt::Key_Space, dialog)` mit `setContext(Qt::ApplicationShortcut)`, feuert denselben
`captureSeedRequested()`-Signalpfad wie der Capture-Button. Guard im Slot: kein Auslösen, wenn
der Dialog unsichtbar ist (Instanz bleibt zwischen Tool-Sitzungen versteckt am Leben, T19) oder
ein Eingabe-Widget (Spinbox, Seed-Tabelle/Viewport) den Fokus hat. Zweistufige ESC-Leiter (T17)
und implizites Keep beim Schließen unverändert, da nur der bestehende Capture-Toggle-Codepfad
erneut angesprochen wird.
**Akzeptanz:** Space startet/stoppt Capture auch nach Klick in die 3D-Ansicht; Space in einer
Spinbox/Tabelle toggelt nicht; ESC-Leiter unverändert. Commit `e19149d4`.

### T24 — Multi-Seed-Gruppen per STRG+Klick — ✅ ERLEDIGT (2026-07-04, Build + 10/10 Tests gruen; manuelle qCC-Validierung steht aus)
`SeedRegion`/`FittedPlane` bekommen ein `groupId`-Feld (-1 = ungruppiert). STRG+Klick im
Capture-Modus haengt den neuen Seed an die Gruppe des zuletzt gesetzten Seeds (Vektor-
Anhaengeposition in `SeedManager`, robust gegenueber Undo, da rein zustandsabgeleitet statt
über einen separaten Zaehler) — bildet dabei ggf. erst eine Gruppe aus Vorgaenger + neuem Seed.
STRG+Klick als allererster Seed verhaelt sich wie ein normaler Klick plus kurzer Statushinweis.
`runFitForAllSeedsImpl()` verarbeitet Seeds jetzt einheitenweise (`fitSeedUnit()`): eine Gruppe
wird als Vereinigung der Original-Regionen aller Mitglieder an `RegionGrower::grow()` übergeben
(ein PCA-Fit, ein `FittedPlane`-Eintrag mit `groupId`, ein `ccPlane`-Ergebnis "Seed Group N
Plane"), ungruppierte Seeds laufen unverändert einzeln. Replace-Semantik (T14) und das
T20-Close-Prinzip (`onlyResultlessSeeds`) wirken dadurch automatisch gruppenweise (eine
Gruppe ohne Ergebnis wird beim Schliessen einmal als Gruppe gefittet). Separates
`m_planeEntitiesByGroup`-Tracking neben `m_planeEntitiesBySeed` verhindert Doppel-Free über die
geteilte Plane-Entity. Sichtbares Feedback: Seed-Marker- und Plane-Namen zeigen die Gruppen-
zugehörigkeit ("Seed N (Group G)" / "Seed Group G Plane"); neue Metadaten
`SeededPlane.GroupId`; Debug-Tabelle bekommt eine Group-Spalte.
**Entwurfsentscheidung (Remove Seed × Gruppe, über die Akzeptanzkriterien hinaus):** Entfernt
man ein einzelnes Gruppenmitglied, wird das gemeinsame Ergebnis der Gruppe verworfen und alle
verbleibenden Mitglieder als ungefittet markiert (erzwingt Refit beim nächsten Update Fits);
schrumpft die Gruppe auf 1 Mitglied, wird dieses automatisch entgruppt. Nicht Teil der
T24-Akzeptanzkriterien, aber notwendig, um einen dangling/doppelt-getrackten Plane-Pointer zu
vermeiden.
**Akzeptanz:** 3 Seeds per STRG-Kette + 1 Einzel-Seed, Update Fits → genau 2 Ergebnisflächen
(Gruppenfläche deckt alle 3 Regionen ab); erneutes Update Fits erzeugt keine Duplikate
(Replace gruppenweise); Einzel-Seed-Verhalten in allen Pfaden unverändert (10/10 bestehende
`SeededPlanePluginTests` weiterhin grün, keine Regression an PlaneFitter/RegionGrower).
Commit `4c57f3f0`.

### T25 — Adaptives Refit beim Region Growing (Option) — ✅ ERLEDIGT (2026-07-04, Build + 12/12 Tests gruen; manuelle qCC-Validierung steht aus)
**V1-Befund zuerst (siehe auch Abschnitt 3, Tabellenzeile "Region-Growing-Refit-Kadenz"):**
Die Auftragsannahme "Erst-Fit-Ebene konstant" ist durch den Code widerlegt — `RegionGrower`
refittete bereits seit T9 periodisch (`refitEveryNPoints`, Default 50 akzeptierte Punkte,
nicht UI-konfigurierbar) gegen die akkumulierte Region. T25 ist damit keine neue
Refit-Fähigkeit, sondern (a) eine alternative Kadenz (pro BFS-Ring statt pro Punktzahl) und
(b) das tatsächlich neue Sicherheitsnetz: der Seed-Offset-Rollback.
**Umsetzung:** Neue `RegionGrowingParams`-Felder `adaptiveRefit` (Default `false`, reproduziert
die alte Punktzahl-Kadenz bit-identisch) und `maxSeedOffset` (0 = aus). Bei `adaptiveRefit=true`
refittet `RegionGrower::grow()` einmal pro vollständig abgearbeiteter BFS-Ringgeneration
(`ringRemaining`-Zähler) statt alle `refitEveryNPoints` Punkte. Nach jedem Ring-Refit wird bei
`maxSeedOffset > 0` geprüft, ob ein Seed-Ankerpunkt (`seedAnchorPoints`, ein Punkt je
beitragendem Seed — bei T24-Gruppen also einer je Gruppenmitglied) weiter als `maxSeedOffset`
von der neu gefitteten Ebene absteht; falls ja, wird **nur der Refit** zurückgerollt (letzte
stabile Ebene bleibt bestehen, bereits akzeptierte Punkte des Rings bleiben Teil der Region)
und das Wachstum endet dort. Dialog: Checkbox "Adaptive refit" (Default aus) + Feld "Max. Seed
Offset" (0/"Off"). Neue Metadaten `SeededPlane.AdaptiveRefit`/`SeededPlane.MaxSeedOffset`;
`SeedFitParameters` um beide Felder erweitert, `paramsMatch` (T11 Update-Fits-Skip) und der
Undo-Rebuild-Pfad (`restoreVisualsFromSeedState`) berücksichtigen sie.
**Auto-Normal-Schwelle vom Refit berührt?** Nein — der Schwellenwert selbst
(`max(2×RMS,1e-6)`) wird einmalig vor Wachstumsbeginn aus dem Erst-Fit der Union berechnet und
nie neu berechnet, unabhängig von `adaptiveRefit`; nur die *Ebene*, gegen die der Abstand
gemessen wird, ändert sich mit dem Refit. Verhalten bei Default-AUS unverändert.
**Zusammenspiel mit T24:** funktioniert unverändert (`fitSeedUnit()` reicht die Anker-Punkte
aller Gruppenmitglieder durch) — kein Sonderfall nötig, da `grow()` bereits generisch über
eine Liste von Ankerpunkten arbeitet.
**Automatisiert validiert (statt nur qCC, analog T10):** zwei neue Tests in
`test_region_grower.cpp`: `RegionGrower_BentStrip_SeedOffsetStopsGrowthOnCurvature` (neuer
Synthetic-Cloud-Helfer `appendBentStrip()` — Facetten-Kette mit 8°-Diederwinkel pro Segment,
approximiert einen Zylindermantelausschnitt; belegt, dass eine enge `maxSeedOffset`-Schwelle
das Wachstum nachweislich früher stoppt als ohne Schwelle, und dass der Seed-Ankerpunkt
innerhalb der Toleranz zur finalen Ebene bleibt) sowie
`RegionGrower_AdaptiveRefitDefaultOff_MatchesPreT25Idempotency` (Default-Werte-Regressionscheck).
12/12 Tests grün, keine Regression an den 10 Bestandstests.
**Nicht automatisiert nachgewiesen (Doku-Ehrlichkeit):** Das ursprüngliche Akzeptanzkriterium
"leicht verrauschte große Ebene, Seed nahe Rand: Fläche wächst weiter (Mittelung über die
Region statt lokaler Seed-Normale)" beruhte auf der widerlegten V1-Annahme (dieser Codebasis
gab es die "nur lokale Seed-Normale, kein Refit" Referenzsituation nie) und ist daher nicht
sinnvoll als eigenständiger automatisierter Test reproduzierbar; der tatsächlich neue,
demonstrierbare Effekt ist die Ring- vs. Punktzahl-Kadenz plus der Seed-Offset-Rollback, beide
oben getestet.
**Akzeptanz:** Option AUS: Ergebnisse identisch zum Bestand (bestehende 10 Regressionstests
unverändert grün). Option AN + Zylindermantel-Szene: Growing stoppt über das
Seed-Offset-Kriterium statt endlos um die Krümmung herumzulaufen; Ergebnis-Ebene enthält den
Seed innerhalb der Toleranz (automatisiert nachgewiesen). Manuelle qCC-Prüfung (reale
SLAM-Wand/Zylinder) steht noch aus, siehe `session-handoff.md`.

### Später (eigene Meilensteine, erst nach T0–T7 planen)
- **SurfaceModel / Verschnitt / RelationGraph als eigenes künftiges Plugin:** Der
  quellenagnostische Verbraucher planarer Entitäten soll separat von SeededPlane geplant
  werden, nicht als Ausbau der aktuellen Plugin-internen Datenstrukturen.
  **Gestartet als `qPlaneRelations` (2026-07-04):** eigenes Plugin mit eigener Doku unter
  `plugins/core/Standard/qPlaneRelations/` (`projectPlan.md`, `session-handoff.md`).
- **Zulieferer-Modell:** SeededPlanePlugin (manuell, wenige Flächen) und qRANSAC_SD
  (automatisch, viele Flächen) sind gleichberechtigte Produzenten planarer Entitäten.
- **Design-Constraint für das künftige Plugin:** Es konsumiert planare Entitäten
  quellenagnostisch über stabile Metadaten/Objekteigenschaften und darf nicht an
  SeededPlane-interne Datenstrukturen gekoppelt werden.
- **SurfaceModel + Batch-Auswertung (Ur-Vision):** gefittete Ebenen als eigenständige
  Ergebnisobjekte mit Metadaten; "Evaluate All Seeds"-Workflow über alle Seeds.
- **RelationGraph / Flächenbeziehungen (Ur-Vision):** Nachbarschaften, Winkel, Schnittkanten
  zwischen gefitteten Flächen; Fernziele Trimmen, Treppenerkennung, CAD-Export.
  **Design-Constraint für RelationGraph/Verschnitt:** Quellenagnostisch: arbeitet auf einer
  Menge planarer Entitäten unabhängig von deren Herkunft — SeededPlanePlugin (manuell,
  wenige Flächen) und qRANSAC_SD-Ausgabe (automatisch, viele Flächen) sind gleichberechtigte
  Zulieferer; keine Kopplung an SeededPlane-interne Datenstrukturen.
- **Stab-/Profil-Tool:** Zwei Punkte → Profilvorschlag → extrudierter Körper →
  Feinausrichtung. Bewusst ein separates künftiges Plugin, nicht Teil von SeededPlane.
- **Pinsel-Selektion (Ur-Vision der Interaktion):** eigener Paint-Modus mit gesperrter
  Kamera; durch Hover-Vorschau deutlich weniger dringend, aber ursprünglich als
  Kerninteraktion gedacht — bei Wiederaufnahme qBroom-Drag-Pfad als Referenz.
- **Persistenz der Seeds, Undo/Redo.**
- **T21 (geparkt, nicht spezifiziert) — Schmale Flächen:** Patch-PCA-Nachbarschaft vor
  der Statistik per Scheiben-Kriterium auf ebenen-konsistente Punkte filtern + robuster
  Erst-Fit (Fit → Ausreißer verwerfen → Refit). Senkt die Mindest-Streifenbreite von
  ~2× auf ~1× Growth Radius. Punktdichte-Untergrenze bleibt hart (Growth Radius
  ~2–3× Punktabstand). **Trigger für Reaktivierung:** schmale Flächen klemmen
  praxisrelevant in TLS-Daten. **Regressions-Pflichtfall:** T12-Schnittlinien-Szene
  (Scheiben-Filter darf den Gate-Schutz an Kanten nicht aushebeln).
- **Backlog — Parameter-Presets im Dialog** (TLS eng / SLAM grob). **Trigger:**
  regelmäßiger Scanner-Wechsel im Workflow.
- **T22 (geparkt, nicht spezifiziert) — Polygon-Kontur-Repräsentation der gewachsenen
  Region als alternatives Ergebnisformat zur Rechteck-ccPlane** (Leica-Vorbild;
  konvergiert mit der qPlaneRelations-Facet-Richtung, siehe dortiges Meilenstein-3/R10-
  Vorhaben). **Trigger:** nächste größere SeededPlane-Überarbeitung.

## 5. Arbeitsweise (verbindlich)

1. Tasks einzeln oder als Batch-Session gemäß Auftrag (verbindliche Details:
   `AGENTS.md`, Arbeitsregel 1); kein Scope-Creep. Erkenntnisse für spätere Tasks nur notieren.
2. Vor jeder Implementierung: betroffene Dateien lesen, Plan in 3–5 Sätzen formulieren,
   erst dann editieren.
3. Nach jeder Implementierung: Build, manuelle Validierung in qCC (Mensch), Commit mit
   aussagekräftiger Message (`T<Nr>: <was und warum>`), `session-handoff.md` aktualisieren.
4. Modell-Routing: Exploration/Repo-Suche → günstiges Modell; Implementierung,
   Architektur, Fehlerdiagnose → starkes Modell.
5. Neue technische Befunde (API-Verhalten, Stolperfallen) in Abschnitt 3 dieses Plans
   bzw. in `AGENTS.md` nachtragen — nichts nur im Chatverlauf lassen.
