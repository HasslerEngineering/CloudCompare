# session-handoff.md — SeededPlanePlugin

Wird am Ende **jeder** Arbeitssession aktualisiert (neuester Eintrag oben).
Zweck: Ein neuer Agent (oder Mensch) kann ohne Chatverlauf weiterarbeiten.
Roadmap: `projectPlan.md` · Agentenregeln: `AGENTS.md`

---

## Eintrag 2026-07-03 — T5 Dwell-Timer-Analyse (Zwei-Wände-Frühwarnung)

### Erledigt
- `FittedPlane` bekam `eigenValueRatio` (min/max Kovarianz-Eigenwert); `PlaneFitter::fitPlane()`
  berechnet es aus dem ohnehin vorhandenen `eigenValues`-Vektor (`std::max_element`) —
  keine zweite PCA nötig, `runFitForAllSeeds()` (T1) profitiert unverändert mit.
  Datei: `FittedPlane.h`, `PlaneFitter.cpp`.
- Neuer `QTimer* m_dwellTimer` (200 ms, `singleShot`) in `SeededPlanePlugin`: wird bei
  jeder gültigen Hover-Position (`updateSeedPreview()`, nach erfolgreichem Pick) über
  `restartDwellTimer()` neu gestartet, dabei wird die Dialog-Anzeige sofort invalidiert
  (`clearDwellAnalysis()`); bei Drag, Fehltreffer oder Capture-Ende stoppt
  `stopDwellTimer()` ihn und setzt die Anzeige zurück.
- `performDwellAnalysis()` (nur beim Timer-Timeout, also wenn der Cursor ruht): nutzt das
  bestehende `captureSeedFromAnchorPoint()` (gleiche Nachbarschaftsabfrage wie beim echten
  Capture) + `PlaneFitter::fitPlane()`, zeigt Punktanzahl/RMS/Eigenwertverhältnis im
  Dialog; Warnung (rot/fett) wenn RMS > `kDwellRmsWarningFactor * radius` (0.15) oder
  Eigenwertverhältnis > `kDwellEigenRatioWarningThreshold` (0.05) — beides erste,
  ungetunte Heuristik-Konstanten in `SeededPlanePlugin.cpp`.
- `SeededPlaneDialog` bekam `m_dwellAnalysisLabel` + `showDwellAnalysis()`/
  `clearDwellAnalysis()`, unterhalb des Status-Labels platziert.
- Dateien: `FittedPlane.h`, `PlaneFitter.cpp`, `SeededPlaneDialog.h/.cpp`,
  `SeededPlanePlugin.h/.cpp`. `SeedManager`, T1–T4b-Kernlogik unverändert.
- Commits: `e6396f13` (T5: Code), `444db236` (Doku: `AGENTS.md` + `projectPlan.md`).

### Validiert
- Build (Release, `PLUGIN_STANDARD_SEEDED_PLANE=ON`) und Install fehlerfrei.
- Manuell in qCC bestätigt (8 Checklistenpunkte, inkl. Kernfall Zwei-Wände-Test): Analyse
  erscheint nur nach Stillstand, wird bei Bewegung/Drag sofort invalidiert, Warnung greift
  im Zwei-Wände-Fall, normale Hover-Flüssigkeit unbeeinträchtigt, Capture-Ende/Dialog-Close
  räumt sauber auf, T1–T4b unverändert funktionsfähig.

### Befunde
- Eigenwertverhältnis fällt bei bereits vorhandener Eigenwertzerlegung praktisch kostenlos
  ab — Wiederverwendung statt Neuimplementierung war hier eindeutig richtig.
- **Nutzer-Feedback nach dem Test:** Mit dem zusätzlichen Dwell-Timer im Spiel wurde der
  T4b-Hover-Throttle-Wert (50 ms) erneut als schlechter empfunden als 30 ms — obwohl 30 ms
  im T4b-Test (ohne Dwell-Last) noch als "spürbar nachlaufend" beurteilt wurde. Möglich,
  dass die Dwell-Timer-Interaktion (Timer-Restarts, zusätzliche Dialog-Updates) das
  Verhalten bei 50 ms subjektiv verschlechtert hat, oder die ursprüngliche 50-ms-Bewertung
  war grenzwertig. **Nicht geändert** (Nutzerwunsch: erst beim nächsten Durchgang
  mitanpassen) — Konstante ist `kSeedPreviewMinIntervalMs` in `SeededPlanePlugin.cpp`.

### Offen
- **Throttle-Wert nachjustieren:** `kSeedPreviewMinIntervalMs` von 50 ms auf 30 ms (oder
  neu evaluieren) beim nächsten Durchgang, der die Hover-Vorschau anfasst.
- Warnschwellen (`kDwellRmsWarningFactor`, `kDwellEigenRatioWarningThreshold`) sind
  ungetunt — an einer echten Zwei-Wände-Szene erneut prüfen, sobald verfügbar.
- Nachbarschaftspunkte-Highlighting (T5-Spec, als "optional" markiert) nicht umgesetzt.
- T6 (Seed löschen) ist der nächste Roadmap-Punkt.

### Nächster Schritt
- **T6** (Seed-Tabellenzeile wählen → Seed inkl. Marker/SF/ggf. ccPlane entfernen) gemäß
  `projectPlan.md` Abschnitt 4. Dabei den offenen Throttle-Tuning-Punkt oben mit erledigen,
  falls thematisch passend, sonst als eigene kleine Nachbesserung vorziehen.

---

## Eintrag 2026-07-03 — T4b Hover-Vorschau des Seed-Radius

### Erledigt
- `startSeedCapture()`: Octree wird jetzt einmalig beim Capture-Start gebaut (statt lazy
  beim ersten Klick/Hover); Interaktionsmodus additiv gesetzt
  (`previousMode | INTERACT_SIG_LB_CLICKED | INTERACT_SIG_MOUSE_MOVED`) statt pauschal
  `INTERACT_SEND_ALL_SIGNALS` — dadurch ist Kamera-Navigation (Rotieren/Pan/Zoom) während
  Capture jetzt aktiv, was vorher deaktiviert war.
- Neue, wiederverwendbare `ccSphere* m_seedRadiusPreview` (gestippelt, gelb) wird einmalig
  erzeugt, pro Capture-Start via `addToOwnDB()`/`setRadius()` (aktueller Dialog-Radius)
  aktiviert und bei `stopSeedCapture()` per `removeFromOwnDB()` wieder ausgehängt
  (nicht gelöscht); tatsächliches `delete` erst im neuen Plugin-Destruktor.
- Neuer `mouseMoved`-Slot `updateSeedPreview(x, y, buttons)`: verwirft bei gehaltener
  Maustaste sofort (Drag), pickt sonst über das bestehende `pickAnchorPoint()` (kein
  `getPointsInSphericalNeighbourhood()`), bewegt die Sphäre per `setGLTransformation()`,
  blendet bei Fehltreffer aus. `redraw(true, false)` nach jeder Aktualisierung.
- `SeededPlaneDialog` bekam Signal `seedRadiusChanged(double)` (an
  `QDoubleSpinBox::valueChanged` gekoppelt) → Plugin-Slot `updateSeedPreviewRadius()`
  aktualisiert die Vorschau-Sphäre live bei Radius-Änderung im Dialog.
- **Performance-Nachbesserung (nach Nutzer-Feedback):** Ungedrosseltes Picking pro
  `mouseMoved`-Event verursachte auf einer großen Wolke einen wachsenden, mehrsekündigen
  Lag. Fix: `QElapsedTimer m_seedPreviewThrottle`, Events werden verworfen, wenn seit dem
  letzten verarbeiteten Event weniger als 50 ms vergangen sind (Gate direkt vor dem Pick,
  nach dem Drag-Check). Empirisch gegen 30 ms (noch spürbar nachlaufend) und 250 ms
  (deutlich schlechter, sichtbares Abarbeiten veralteter Zwischenpositionen) getestet.
- Dateien: `SeededPlanePlugin.h/.cpp`, `SeededPlaneDialog.h/.cpp`. `SeedManager`,
  `PlaneFitter`, T1–T3-Logik unverändert.
- Commits: `2e020af4` (T4b: Code, initial 30ms→50ms-Anpassung im selben Commit da vor
  Nutzer-Bestätigung noch iteriert wurde), `f5d24532` (Doku: `AGENTS.md` + `projectPlan.md`).

### Validiert
- Build (Release, `PLUGIN_STANDARD_SEEDED_PLANE=ON`) und Install fehlerfrei, mehrfach
  während der Tuning-Iteration (30 ms / 250 ms / 50 ms).
- Manuell in qCC bestätigt (9 Checklistenpunkte): Vorschau folgt dem Cursor, verschwindet
  bei Drag/leerem Raum/Capture-Ende, Radius-Änderung wirkt sofort, Klick-Capture
  unverändert, kein Vorschau-Rest nach Dialog-Schließen, T1–T3 unverändert funktionsfähig.
  Performance auf großer Wolke nach Tuning auf 50 ms akzeptabel (User-Bestätigung).

### Befunde
- `redraw(true, false)` (`only2D=true`) überspringt `deprecate3DLayer()`
  (`ccGLWindowInterface.h:190-193`) — für den ccTracePolylineTool-Fall (reine 2D-Neuprojektion,
  kein Picking) korrekt/billig; für ein bewegtes 3D-Objekt wie unsere Vorschau-Sphäre sagt
  dieser Parameter nichts über die tatsächlichen Redraw-Kosten aus (Bewegung war trotzdem
  sichtbar, `addToOwnDB`-Objekte scheinen unabhängig vom 3D-Layer-Cache gezeichnet zu werden).
- `ccGenericPrimitive`/`ccSphere` haben **kein** `setForeground()` — das ist eine
  `ccPolyline`-spezifische Eigenschaft. Beim direkten Übernehmen des
  ccTracePolylineTool-Musters auf eine Sphäre fällt dieser Aufruf ersatzlos weg.
- **Wichtigste Korrektur:** Die als "geklärt, nicht anzweifeln" dokumentierte Regel "kein
  Throttling im Hover-Pfad" galt nur für Vorbilder, die selbst nicht pro Event picken.
  Sobald der Hover-Slot ein echtes `pointPicking()` pro Bewegung braucht, ist das ohne
  Zeit-Gate auf großen Wolken nicht praxistauglich (wachsender Verarbeitungsrückstand,
  keine native Event-Drosselung durch Qt/OS in diesem Fall ausreichend). Regel für
  künftige Hover-Features mit Pick-pro-Event: Zeit-Gate von Anfang an einplanen.
  In `AGENTS.md` und `projectPlan.md` Abschnitt 3 korrigiert.

### Offen
- T5 (Dwell-Analyse) ist der nächste Roadmap-Punkt.

### Nächster Schritt
- **T5** (Hover-Vorschau Stufe 2: Dwell-Timer + Schnell-PCA für Zwei-Wände-Frühwarnung)
  gemäß `projectPlan.md` Abschnitt 4. Beim Dwell-Timer-Design das T4b-Throttling-Muster
  (`QElapsedTimer`-Gate) als Vorbild für den Timer-Reset-bei-Bewegung-Mechanismus nutzen.

---

## Eintrag 2026-07-03 — T3 Pixelkonstante, abschaltbare Seed-Marker

### Erledigt
- `SeedVisualizationManager`: `ccSphere`-Markererzeugung samt Bounding-Box-Radiuslogik
  entfernt; jedes Seed-`cc2DLabel` bekommt stattdessen `setRelativeMarkerScale(2.0f)`,
  um dessen bereits pixelkonstanten Punktmarker gut sichtbar zu machen.
  `addSeedMarker()` verlor dadurch die Parameter `anchorPoint`/`markerRadius`.
- Neues `bool m_markersVisible`-Flag + `setMarkersVisible(bool)`/`markersVisible() const`
  auf `SeedVisualizationManager`: schaltet den Wurzelknoten "SeededPlane Seed Markers"
  per `setEnabled()` sichtbar/unsichtbar (nicht löschen); `ensureRoot()` wendet das Flag
  auch beim (Neu-)Anlegen nach einem Clear an, sodass danach erfasste Marker den
  Toggle-Zustand respektieren.
- `SeededPlaneDialog`: neue Checkbox "Show markers" (Default an) mit Signal
  `showMarkersToggled(bool)` sowie `setShowMarkers()`/`showMarkers()`; `refreshDialog()`
  synchronisiert die Checkbox nach Cloud-Wechsel mit dem tatsächlichen (persistenten)
  Manager-Zustand statt sie zurückzusetzen.
- Zwei durch T2/T3 erledigte TODO-Kommentare in `SeededPlanePlugin.cpp` entfernt
  ("per-seed point cloud coloring", "constant marker size").
- Dateien: `SeedVisualizationManager.h/.cpp`, `SeededPlaneDialog.h/.cpp`,
  `SeededPlanePlugin.h/.cpp`. `SeedManager`, `PlaneFitter`, T1/T2-Logik unverändert.
- Commits: `7092c884` (T3: Code), `57a90b0e` (Doku: `projectPlan.md` + `AGENTS.md`).

### Validiert
- Build (Release, `PLUGIN_STANDARD_SEEDED_PLANE=ON`) und Install fehlerfrei.
- Manuell in qCC bestätigt (8 Checklistenpunkte): Marker pixelkonstant bei Zoom
  (visuell weiterhin kugelig/schattiert, da `cc2DLabel` intern eine skalierte `ccSphere`
  zeichnet — erwartet, siehe Befunde), Toggle wirkt sofort, neue Seeds bei
  deaktiviertem Toggle bleiben unsichtbar bis zum Wiedereinschalten, Clear funktioniert
  in beiden Toggle-Zuständen, Cloud-Wechsel behält den Toggle-Zustand statt ihn
  zurückzusetzen, T1/T2-Funktionalität unverändert.

### Befunde
- `cc2DLabel::drawMeOnly3D()` zeichnet den Punktmarker bereits bildschirmkonstant
  (`context.labelMarkerSize * m_relMarkerScale`), intern aber weiterhin als `ccSphere`
  — daher optisch kugelig/schattiert, nur eben zoom-unabhängig in der Größe.
  `setRelativeMarkerScale()` ist der richtige Hebel, kein Geometrie-Neuaufbau nötig.
- Keine Per-Marker-Farbe für `cc2DLabel`-Punktmarker verfügbar (folgt dem globalen
  `context.labelDefaultMarkerCol`) — anders als bei `ccSphere::setTempColor()`. Die
  bisherige Magenta-Färbung der Seed-Marker entfällt dadurch ersatzlos.
- `ccHObject::draw()` bricht bei `!isEnabled()` vor der Rekursion in Kinder ab —
  `setEnabled(false)` auf einem Wurzelknoten versteckt automatisch alle aktuellen
  und künftig hinzugefügten Kinder, ideal für einen einzigen Toggle-Schalter.

### Offen
- T4a/T4b (Hover-Vorschau) ist der nächste Roadmap-Punkt.

### Nächster Schritt
- **T4b** (Hover-Vorschau Stufe 1, Muster ccTracePolylineTool, Spec bereits final in
  `projectPlan.md`) gemäß Abschnitt 4. T4a-Recherche ist bereits erledigt.

---

## Eintrag 2026-07-03 — T2 Farb-Feedback pro Seed via Skalarfeld

### Erledigt
- Neue Klasse `SeedColorFeedbackManager` (Header+Source): verwaltet ein Skalarfeld
  "Seed ID" auf der aktiven Cloud. `applySeed(cloud, seedId, pointIndices)` legt das Feld
  bei Bedarf an oder setzt ein gleichnamiges Alt-Feld einmalig zurück, trägt die Punktindizes
  ein (überlappende Seeds: letzter gewinnt, rein durch Aufruf-Reihenfolge) und zeigt es an
  (`setCurrentDisplayedScalarField` + `showSF(true)`).
- `clear(cloud)` löscht das Feld wieder und restauriert den vor dem ersten Zugriff gemerkten
  Anzeigezustand (Name des vorher aktiven SF, `sfShown()`, `colorsShown()`) — Reihenfolge:
  erst `deleteScalarField()`, danach expliziter Restore (überschreibt dessen interne
  Auto-Auswahl-Heuristik).
- `SeededPlanePlugin::setActiveCloud()` ruft `clear()` jetzt auf die **alte** Cloud auf,
  bevor `m_selectedCloud` neu zugewiesen wird; `clearSeeds()` ruft es zusätzlich zu Marker-
  und Ergebnis-Aufräumung auf.
- Nötige Nebenänderung: `SeedRegion` und `SeedManager::addSeed()` führen jetzt zusätzlich
  `pointIndices` mit (aus `captureSeedFromAnchorPoint()`, das dafür einen Ausgabeparameter
  bekam) — nötig, um das Skalarfeld pro Punkt zu adressieren. `PlaneFitter` und die
  T1-Ergebnislogik unverändert.
- Dateien (neu): `include/SeedColorFeedbackManager.h`, `src/SeedColorFeedbackManager.cpp`
  (+ CMake-Einträge). Geändert: `SeedRegion.h`, `SeedManager.h/.cpp`,
  `SeededPlanePlugin.h/.cpp`, `projectPlan.md`.
- Commit: `641079b2` (T2: Code).

### Validiert
- Build (Release, `PLUGIN_STANDARD_SEEDED_PLANE=ON`) und Install fehlerfrei.
- Manuell in qCC bestätigt (7 Checklistenpunkte): Einzelfarbe pro Seed, mehrere Seeds
  nacheinander ohne gegenseitiges Zurücksetzen, Überlappung → letzter Seed gewinnt, Clear
  entfernt Feld und stellt Ausgangszustand exakt wieder her, Alt-Feld gleichen Namens wird
  überschrieben statt dupliziert, Cloud-Wechsel restauriert die alte Cloud automatisch,
  T1-Workflow (ccPlane-Ergebnisse) weiterhin unverändert funktionsfähig.

### Befunde
- `CCCoreLib::ScalarField` (Basis von `ccScalarField`) bringt bereits alles Nötige mit:
  `fill(NAN_VALUE)`, `setValue(index, value)`, `computeMinAndMax()`, `currentSize()`.
  `NAN_VALUE` liegt in `CCCoreLib` (`CCConst.h`), `ScalarType` dagegen ist ein **globaler**
  Typedef (`CCTypes.h`, kein `CCCoreLib::`-Präfix) — `CCCoreLib::ScalarType` kompiliert nicht.
- `ccPointCloud::deleteScalarField(index)` wählt intern selbst ein neues "current SF" per
  Heuristik und ruft `showSF()` entsprechend auf — wer einen bestimmten Zielzustand nach dem
  Löschen braucht, muss explizit *danach* erneut `setCurrentDisplayedScalarField`/`showSF`
  setzen, sonst gewinnt die interne Heuristik.
- `addScalarField(name)` schlägt fehl (gibt -1 zurück), wenn ein SF gleichen Namens bereits
  existiert — Wiederverwendung muss über `getScalarFieldIndexByName()` **vor** dem
  `addScalarField()`-Aufruf geprüft werden.
- Eigener Bug beim ersten Entwurf gefunden und korrigiert: ein naives "SF gefunden → fill(NaN)"
  hätte bei jedem weiteren Seed derselben Session die vorherigen Seed-Zuweisungen gelöscht.
  Lösung: zusätzliches `m_ownFieldInitialized`-Flag, das nur beim allerersten Zugriff pro
  Session (egal ob neu angelegt oder Alt-Feld übernommen) ein Reset auslöst.

### Offen
- T3 (pixelkonstante Marker) ist der nächste Roadmap-Punkt.

### Nächster Schritt
- **T3** (ccSphere-Marker durch bildschirmkonstante cc2DLabel-Marker ersetzen) gemäß
  `projectPlan.md` Abschnitt 4.

---

## Eintrag 2026-07-03 — T1 ccPlane-Objekte aus gefitteten Ebenen

### Erledigt
- `SeededPlanePlugin::createPlaneEntity()` neu: baut aus `FittedPlane` (Normale +
  Zentroid) via `ccGLMatrix::FromToRotation(Z, normal)` ein lokales Ebenen-Koordinatensystem,
  projiziert die Seed-Punkte darauf (Bounding Box → Breite/Höhe) und erzeugt ein
  `ccPlane` namens `Seed <ID> Plane`.
- Neuer Knoten `SeededPlane Results` wird einmalig als Kind der aktiven Cloud angelegt
  (`addChild` vor `addToDB`, analog zum bestehenden Octree-Proxy-Muster) und nimmt alle
  validen Ebenen als Kinder auf.
- `runFitForAllSeeds()` räumt den Ergebnis-Knoten vor jedem (Re-)Fit ab (`clearPlaneResults()`)
  — keine Duplikate bei mehrfachem "Run Fit". `clearSeeds()` und Cloud-Wechsel in
  `setActiveCloud()` entfernen ihn ebenfalls.
- Dateien: `include/SeededPlanePlugin.h`, `src/SeededPlanePlugin.cpp`. `SeedManager`,
  `SeedRegion`, Dialog unverändert (wie geplant).
- Commits: `7fa228e0` (T0-Doku-Baseline), `4f046c20` (T1: Code + `projectPlan.md`-Update).

### Validiert
- Build (Release, `PLUGIN_STANDARD_SEEDED_PLANE=ON`) und Install fehlerfrei.
- Manuell in qCC bestätigt (alle 6 Checklistenpunkte): Ebenen erscheinen korrekt orientiert/
  begrenzt unter "SeededPlane Results"; Re-Fit erzeugt keine Duplikate; Clear entfernt Marker
  und Ebenen; Cloud-Wechsel hinterlässt keine Altlasten; fehlgeschlagene Seeds crashen nicht
  und blockieren die übrigen Ebenen nicht.

### Befunde
- `ccPlane`-Konstruktor: `ccPlane(xWidth, yWidth, transMat, name)` — Normale entspricht der
  Z-Spalte der Transformation. `ccGLMatrix::FromToRotation(from, to)` liefert eine passende
  Rotationsmatrix Z→Normale inkl. beliebiger, aber deterministischer X/Y-Achsen — ausreichend,
  um die Seed-Punkte darauf zu projizieren und eine Bounding Box zu bilden.
- `ccDBRoot::addElement()` (aufgerufen von `addToDB`) prüft `object->getParent()`: ist der
  Parent vorher per `addChild()` gesetzt, wird das Kind an der richtigen Stelle im Baum
  eingefügt statt an die Wurzel gehängt. Muster: erst `parent->addChild(obj)`, dann
  `m_app->addToDB(obj, false, false, false, false)`.
- Design-Entscheidung (in `projectPlan.md` T1 festgehalten): "Run Fit" hat bewusst
  Replace-Semantik (Idempotenz, keine Akkumulation). Daraus abgeleitete Backlog-Aufgabe
  "Keep Results" (Ergebnis-Ebenen aus Plugin-Besitz entlassen) — nicht umgesetzt, nur notiert.

### Offen
- "Keep Results"-Aktion (Backlog, siehe `projectPlan.md` T1) — kein aktueller Task.
- T2 (Farb-Feedback Skalarfeld) ist der nächste Roadmap-Punkt.

### Nächster Schritt
- **T2** (Skalarfeld "Seed ID" auf der Cloud) gemäß `projectPlan.md` Abschnitt 4.

---

## Eintrag 2026-07-03 — T0 Build-Verifikation (manuell, kein Code geändert)

### Erledigt
- Build-Pipeline aufgesetzt und verifiziert: Repo `C:\AI\CloudCompare`,
  Qt **6.11.1 msvc2022_64**, VS2022. Recipe in `AGENTS.md` dokumentiert.
- Wichtig: `PLUGIN_STANDARD_SEEDED_PLANE=ON` musste nachgeschoben werden —
  ohne Flag baut alles durch, aber ohne Plugin (dokumentierter Stolperstein).

### Validiert
- Milestone-2.5-Stand kompiliert unverändert gegen aktuellen Master + Qt 6;
  Plugin lädt in qCC, Seed-Capture + Fit funktionieren.

### Befunde
- Die Qt5-Annahme aus der MVP1-Zeit ist obsolet; Qt 6.11 funktioniert.
- Risiko "Fork-Drift / alter Code vs. neue Codebasis" ist ausgeräumt.

### Nächster Schritt
- **T1** (ccPlane-Objekte aus gefitteten Ebenen) per Agent-Session.

---

## Eintrag 2026-07-02 — Wiederaufnahme nach Pause (Analysephase, kein Code geändert)

### Stand
- Letzter lauffähiger Stand: Commit `052333f9` "Milestone 2.5 working"
  (einziger Commit; Historie davor existiert nicht).
- Ist-Zustand per Code-Analyse erfasst und in `projectPlan.md` Abschnitt 2
  dokumentiert: Seed-Capture per Klick, PCA-Fit, Marker, Dialog funktionieren;
  ccPlane-Ausgabe, Farb-Feedback, Hover-Vorschau u. a. fehlen.
- mouseMoved-Frage per Code-Analyse geklärt (Ergebnis in `projectPlan.md`
  Abschnitt 3 und `AGENTS.md`): Hover ohne Buttondruck ist mit
  `INTERACT_SIG_MOUSE_MOVED` möglich; Referenzen qBroom + ccTracePolylineTool.
- **T4a-Recherche erledigt:** ccTracePolylineTool ist das Vorbild; kein Throttling,
  kein Neighborhood-Query im Hover-Pfad, `addToOwnDB`, `redraw(true, false)`,
  Teardown per Modus-Restore. T4b-Spec final in `projectPlan.md`; T5 als
  Dwell-Timer-Analyse umgeplant.
- **Alte MVP1-Dokumente gefunden und ausgewertet:** Ur-Vision "qZADTools"
  (Brush-Seeds → Batch → Segmentierung → RelationGraph/Flächenbeziehungen,
  Fernziele Trimmen/Treppenerkennung/CAD-Export) in Plan Abschnitt 1 + "Später"
  aufgenommen. Unverifiziertes Build-Template (VS2022, Qt 5.15.x, Befehle) aus
  alter Buildanleitung in `AGENTS.md` übernommen.
- Roadmap T0–T6 festgelegt, `AGENTS.md` und dieses Dokument neu angelegt.

### Nächster Schritt
**T0:** Build-Template aus `AGENTS.md` validieren (Stand unverändert bauen mit
`PLUGIN_STANDARD_SEEDED_PLANE=ON`), Plugin in qCC laden, Capture + Fit manuell
durchspielen, verifiziertes Recipe in `AGENTS.md` eintragen. Direkt danach **T1**
(ccPlane-Objekt), sofern T0 sauber.

### Offen / Parallel
- Ungeklärt: Ist `PlaneFitter` CloudCompare-frei testbar? (relevant erst für
  Region-Growing-Meilenstein)
- Ungeklärt: Kompiliert der Stand gegen den aktuellen CloudCompare-Master oder
  ist der Fork eingefroren? → wird durch T0 beantwortet.
- Geklärt (2026-07-02): "qZADTools" aus den MVP1-Dokumenten wurde nie als Code
  umgesetzt (weder im Repo noch auf dem alten PC) — keine Reste zu suchen.

---

## Vorlage für neue Einträge (kopieren, oben einfügen)

## Eintrag YYYY-MM-DD — <Task-Nr und Kurztitel>

### Erledigt
- <Änderungen mit Dateien; Commit-Hash(es)>

### Validiert
- <Was wurde in qCC manuell geprüft, mit welchem Ergebnis>

### Befunde
- <Neue technische Erkenntnisse, Stolperfallen; wichtige davon auch in AGENTS.md>

### Offen
- <Nicht geschaffte Teile, entdeckte Folgeaufgaben, Ideen für später>

### Nächster Schritt
- <Konkreter Startpunkt der nächsten Session>
