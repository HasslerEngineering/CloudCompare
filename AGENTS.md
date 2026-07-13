# AGENTS.md — SeededPlanePlugin (CloudCompare)

Anweisungen für Coding-Agenten (Codex, Claude Code, u. a.). Bei Konflikten gilt:
Nutzer-Anweisung > diese Datei > eigene Präferenz.

## Projekt

CloudCompare-Plugin zur seed-basierten Ebenenextraktion und zu Flächenbeziehungen/Trimmen.
Arbeitstitel des fusionierten Plugins: `qSemiAutoRecon` ("Semi-Automatic Surface
Reconstruction"), Pfad `plugins/core/Standard/qSemiAutoRecon`. Roadmap und geklärte
technische Fakten: `plugins/core/Standard/qSemiAutoRecon/docs/projectPlan.md`. Aktueller
Sessionstand: `plugins/core/Standard/qSemiAutoRecon/docs/session-handoff.md`.

**Hinweis (2026-07-10, M2; aktualisiert 2026-07-13, E1c):** Die beiden vormals separaten Plugins
`SeededPlanePlugin` (seed-basierte Ebenenextraktion) und `qPlaneRelations` (Flächenbeziehungen,
quellenagnostisch) sind vollständig zu `qSemiAutoRecon` fusioniert (Reiter "Seeded Planes"/"Trim &
Relations"; dritter Reiter "Evaluation" ist seit E1c ebenfalls implementiert, siehe
`plugins/core/Standard/qSemiAutoRecon/docs/projectPlan.md` "Evaluation-Reiter" -- kein Platzhalter
mehr). Beide alten Plugins sind aus dem Build
entfernt (kein `PLUGIN_STANDARD_SEEDED_PLANE`/`PLUGIN_STANDARD_QPLANE_RELATIONS` mehr). Die
Arbeitsregeln und das Build-Recipe dieser Datei gelten unverändert für `qSemiAutoRecon`; die
unten dokumentierten Fakten (Datei+Zeile) beziehen sich weiterhin auf dieselben Klassen/Methoden
unter ihren neuen Pfaden (`.../qSemiAutoRecon/SeededPlanes/...` bzw. `.../qSemiAutoRecon/
TrimRelations/...` statt der alten Plugin-Wurzeln) -- Klassennamen sind unverändert (Batch-3-
Territorium), Datei-Basisnamen ebenfalls, daher bleiben die vorhandenen `Datei.cpp:Zeile`-
Verweise unten gültig. Die alten Doku-Sätze (`projectPlan.md`/`session-handoff.md` im Repo-Root
für SeededPlanePlugin, `plugins/core/Standard/qPlaneRelations/` für qPlaneRelations) sind
FROZEN und bleiben nur als historische Referenz liegen -- nicht mehr weiterpflegen.

## Build

- CMake-Option (M2, seit M1 gültig): `PLUGIN_STANDARD_QSEMI_AUTO_RECON=ON` (default OFF —
  ohne dieses Flag wird das Plugin nicht gebaut, Codeänderungen erscheinen dann nicht zur
  Laufzeit). Die alte Option `PLUGIN_STANDARD_SEEDED_PLANE` existiert nicht mehr (M1); die
  alte Option `PLUGIN_STANDARD_QPLANE_RELATIONS` existiert seit M2 ebenfalls nicht mehr.
  Test-Option: `PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS=ON` (baut beide Test-Executables,
  `SeededPlanePluginTests` + `qPlaneRelationsTests`, Namen unverändert, s. u.).
- Validierung ausschließlich in **qCC** (Hauptanwendung), nicht ccViewer.
- Build-Erfolg ≠ Plugin lädt: DLL-Ausgabepfad und qCC-Plugin-Suchpfad müssen
  zusammenpassen. Nach einer Migration (wie M1/M2) eine STALE DLL des alten,
  entfernten Plugins im Install-Verzeichnis prüfen -- `cmake --install` räumt aus dem
  Build entfernte Alt-Targets nicht selbst weg (in M1 UND M2 je einmal aufgetreten,
  `SeededPlanePlugin.dll` bzw. `qPlaneRelations.dll`), sonst lädt qCC weiterhin die alte
  Version parallel zur neuen.

### Build-Recipe (VERIFIZIERT 2026-07-10, Windows, VS2022, Qt 6.11.1)

Repo: `C:\AI\CloudCompare` · Build-Ordner: `C:\AI\CloudCompare\CloudCompare-build`
Qt: **6.11.1 msvc2022_64** (aktueller Master unterstützt Qt 6; die alte
"Qt < 6.0"-Anforderung galt nur für CloudCompare 2.13 und ist obsolet).

```
cmake -S C:\AI\CloudCompare -B C:\AI\CloudCompare\CloudCompare-build ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.11.1\msvc2022_64 ^
  -DPLUGIN_STANDARD_QSEMI_AUTO_RECON=ON ^
  -DPLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS=ON

cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel
cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release
```

Bestätigt: Der Milestone-2.5-Stand kompiliert und läuft gegen diese Umgebung
(Plugin lädt in qCC, Capture + Fit funktionieren). Das Risiko "alter Code vs.
aktuelle Codebasis/Qt 6" ist damit ausgeräumt.

Hinweise:
- Ohne das Plugin-Flag läuft der Build durch, aber das Plugin wird nicht gebaut —
  bei jedem frischen Build-Ordner daran denken.
- Nach Codeänderungen genügt `cmake --build ... --parallel` + `cmake --install ...`;
  erneutes Configure nur bei CMakeLists-Änderungen nötig.
- Validierung in der **installierten** qCC-Instanz (Install-Schritt deployt die
  Plugin-DLL an den Ort, von dem qCC lädt).

<!-- Optional nachtragen: exakter Pfad der Plugin-DLL und der gestarteten qCC.exe -->

## Architektur (Dateien und Zuständigkeiten)

| Datei | Zuständigkeit |
|---|---|
| `SeededPlanePlugin.cpp` | Plugin-Registrierung, QAction, Selektionslogik, Capture-Orchestrierung, Hover-Vorschau (T4b), Dwell-Timer-Analyse (T5), Seed-Entfernen/Keep-Results (T6/T6b), Region-Growing-Orchestrierung (T7); zwei TODO-Kommentare bei :533-534 (M3-Aufraeumen: geprueft und als gueltiges Backlog belassen, s. `qSemiAutoRecon/docs/session-handoff.md`) |
| `SeededPlaneDialog.cpp` | UI: Radius/Toleranz, Buttons (inkl. Remove Seed, Keep Results), Seed-Tabelle, Dwell-Analyse-Anzeige (T5), Region-Growing-Parameter (T7) |
| `SeedManager` | Datenhaltung: SeedRegion (ID, Ankerpunkt, Punktliste, Punktindizes, Fit-Status); `removeSeedById()` (T6, keine Re-Nummerierung) |
| `SeedVisualizationManager.cpp` | Marker (ccSphere + cc2DLabel) unter Wurzelknoten "SeededPlane Seed Markers"; seit T6 pro Seed-ID in einer Map getrackt für gezieltes `removeSeedMarker()` |
| `PlaneFitter.cpp` | PCA-Fit: Kovarianz, CCCoreLib::Jacobi, RMS, Eigenwertverhältnis (min/max, T5). Kein cloud->computeNormals() — Normale ist ausschließlich die PCA-Ebenennormale pro Seed. Bestätigt CC-/Qt-frei (T7) |
| `RegionGrower.cpp` (T7) | FIFO-Region-Growing über Octree-Kugelnachbarschaften, nur `CCCoreLib::DgmOctree` + `PlaneFitter`/`FittedPlane` — ebenfalls CC-/Qt-frei |
| `SeedGroupPalette.cpp` (T28) | Gruppe->Farbe-Zuordnung (12er-Palette + Custom-Override je Gruppe), eigener `RgbColor`-POD-Typ — CC-/Qt-frei, testbar im selben `SeededPlanePluginTests`-Executable |

Architekturregel: Algorithmik (PlaneFitter, RegionGrower) so weit wie möglich frei von
CloudCompare-/Qt-Abhängigkeiten halten; UI-/Plugin-Glue nicht in die Algorithmik mischen.
Ziel ist spätere isolierte Testbarkeit. Mit T7 umgesetzt: `RegionGrower` nimmt einen
`CCCoreLib::DgmOctree*` entgegen; Aufrufer übergeben `ccOctree*` direkt (implizites Upcast,
da `ccOctree : public QObject, public CCCoreLib::DgmOctree`), ohne dass RegionGrower selbst
`ccOctree.h`/Qt kennen muss.

## Geklärte API-Fakten (nicht erneut recherchieren, nicht anzweifeln)

- `mouseMoved` (ccGLWindowSignalEmitter) feuert **auch ohne gedrückte Maustaste**,
  sobald `INTERACT_SIG_MOUSE_MOVED` gesetzt ist (`ccGLWindowInterface.cpp:6332`).
  Der Header-Kommentar "only if a button is clicked" (`ccGLWindowInterface.h:98`)
  ist veraltet und falsch.
- Flag additiv setzen (`previousMode | ccGLWindowInterface::INTERACT_SIG_MOUSE_MOVED`)
  und beim Teardown den vorherigen Modus restaurieren. Nicht pauschal
  `INTERACT_SEND_ALL_SIGNALS` verwenden.
- Hover vs. Drag im Slot über den mitgelieferten Buttons-Parameter unterscheiden
  (`Qt::NoButton` = Hover).
- Mouse-Tracking ist bei `ccGLWindow` faktisch immer aktiv (`ccGLWindow.h:146`
  ignoriert den enable-Parameter); Gating erfolgt allein über das Interaktionsflag.
- Referenzimplementierungen für Hover-Muster: `qCC/ccTracePolylineTool.cpp:338`
  (Live-Tip-Vorschau), `plugins/core/Standard/qBroom/src/qBroomDlg.cpp:1294`
  (bewegter Radius-Bereich). Signal-Ansatz verwenden, keinen Qt-EventFilter.
- Bestes Hover-Vorbild ist **ccTracePolylineTool** (qBrooms Hover-Nebenpfad nutzt
  Ebenen-Intersection statt Cloud-Pick und ist kein passendes Muster).
- **Korrigiert durch T4b (2026-07-03):** "Kein Throttling" gilt nur, wenn der Hover-Slot
  selbst nicht pickt (wie bei ccTracePolylineTool, das nur eine bereits bekannte 3D-Position
  neu projiziert). Sobald der Slot pro Event `pointPicking()` aufruft, ist ein Zeit-Gate
  nötig — siehe Hover-Vorschau-Fakten unten.
- Im Hover-Pfad nur `pointPicking()` (octree-beschleunigt, billig) — **niemals**
  `getPointsInSphericalNeighbourhood()` pro Bewegung; teure Analysen nur klick- oder
  Dwell-Timer-gesteuert. Octree einmalig beim Capture-Start bauen.
- Temporäre Vorschau-Entities über `glWindow->addToOwnDB()` / `removeFromOwnDB()`
  (fensterlokal), nicht `m_app->addToDB()`; sichtbar/unsichtbar via `setEnabled()`,
  Bewegung via `setGLTransformation()` (Translation, kein Geometrie-Neuaufbau).
- Teardown ohne manuelles `disconnect`: Modus-Restore ohne `INTERACT_SIG_MOUSE_MOVED`
  genügt, das Signal verstummt an der Quelle (`ccTracePolylineTool.cpp:375-376`).
- `pointPicking()` betrachtet nur Punkte der übergebenen Cloud — eine Vorschau-Sphäre
  kann Picks nicht verfälschen.

### Klick-vs-Drag-Fakten (aus T16, 2026-07-04)

- `leftButtonClicked(x, y)` wird in `processMousePressEvent()` sofort beim Drücken
  emittiert. Das interne `m_mouseMoved` ist zu diesem Zeitpunkt noch `false`, wird erst
  bei späteren Move-Events gesetzt und unterdrückt die Press-Emission nicht.
- `buttonReleased()` ist koordinaten- und buttonlos; `mouseMoved(x, y, buttons)` liefert
  dagegen die nötigen Daten. Plugin-seitiges Muster: Press-Position vormerken, bei
  Linksbewegung ab `QApplication::startDragDistance()` verwerfen, erst bei Release capturen.

### ESC-Leiter-Fakten (aus T16/T17, jetzt repo-/plugin-übergreifend relevant)

- Klick-vs-Drag-Diskriminierung (T16, SeededPlanePlugin-Muster): Press-Position in
  `leftButtonClicked(x,y)` merken (`m_pendingClickPosition`, `m_pendingClick = true`); im
  `mouseMoved(x,y,buttons)`-Slot bei gehaltener Linkstaste prüfen, ob
  `(pos - pendingClickPosition).manhattanLength() >= QApplication::startDragDistance()`
  überschritten ist — wenn ja, `m_pendingClick = false` (Geste wird zur Kamera-Drehung, kein
  Pick). `buttonReleased()` führt den Pick nur aus, wenn `m_pendingClick` noch `true` ist.
  Referenz: `SeededPlanePlugin.cpp:386-395` (`beginViewportClick`/`finishViewportClick`),
  `SeededPlanePlugin.cpp:599-612` (`updateSeedPreview`, Drag-Abbruch).
- Zweistufige ESC-Leiter (T17): ein `QEvent::KeyPress`-Eventfilter wird auf das GL-Widget
  selbst installiert (`glWindow->asWidget()->installEventFilter(this)`), nicht auf den
  Dialog — reagiert auf `Qt::Key_Escape` unabhängig vom Fokus, solange der Modus aktiv ist.
  `handleEscape()` bricht bei aktivem Modus nur die laufende Aktion/den Modus ab (Referenz:
  `SeededPlanePlugin.cpp:328-353`); ohne aktiven Modus schließt derselbe Handler stattdessen
  den Dialog (zweite Stufe der Leiter).
- **`QDialog`-Standardverhalten für ESC muss überschrieben werden**, sonst schließt ESC im
  Dialog selbst den kompletten Dialog (statt nur den Modus zu verlassen): eigenes
  `keyPressEvent(QKeyEvent*)`, das bei `Qt::Key_Escape` ein eigenes Signal emittiert
  (`emit escapePressed(); event->accept(); return;`) und NICHT `QDialog::keyPressEvent()`
  aufruft — sonst greift Qts Default (`reject()`/Schließen). Referenz:
  `SeededPlaneDialog.cpp:353-363`.

### Werkzeugdialog-Fakten (aus T18, 2026-07-04)

- Ein nicht-modaler Plugin-Werkzeugdialog mit Hauptfenster-Parent sollte wie die qCC-
  Referenzdialoge als `QDialog(parent, Qt::Tool)` erzeugt werden. Ein normales
  `QDialog(parent)` kann bei synchronen DB-/Redraw-Aktualisierungen hinter das Hauptfenster
  geraten, obwohl `isVisible()` weiterhin `true` ist.

### Fokus-unabhängige Tastenkürzel für Werkzeugdialoge (aus qPlaneRelations-R9i, 2026-07-04)

- Ein einzelnes Tastenkürzel, das unabhängig davon feuern soll, ob die 3D-Ansicht oder der
  Werkzeugdialog selbst den OS-Fokus hat, lässt sich am einfachsten über einen
  `QShortcut(QKeySequence(...), dialogParent)` mit `setContext(Qt::ApplicationShortcut)`
  lösen — kein manuelles `installEventFilter()` auf dem GL-Widget nötig (das reicht nur, um
  Tasten *während* eines aktiven Modus abzufangen, wenn die 3D-Ansicht fokussiert ist, wie
  bei der bestehenden ESC-Leiter, s.o. — nicht aber, um den Modus über dieselbe Taste auch zu
  *starten*, wenn der Dialog offen, aber noch kein Modus aktiv ist).
- CloudCompare-Kern kennt für genau dieses Bedürfnis bereits `ccOverlayDialog`
  (`libs/CCPluginAPI/include/ccOverlayDialog.h`, u. a. von `qCompass` sowie mehreren
  qCC-Werkzeugen wie `ccGraphicalSegmentationTool` genutzt): `addOverriddenShortcut(key)` +
  `eventFilter()` auf **allen** `QApplication::topLevelWidgets()`. Für ein normales
  `QDialog(parent, Qt::Tool)`-Werkzeugfenster (T18-Muster) ist das aber unnötig invasiv (der
  Basisklassen-Konstruktor erzwingt `Qt::FramelessWindowHint`, dazu eine eigene
  `start()`/`stop()`/`linkWith()`-Lebenszyklus-Semantik) — der schlankere
  `Qt::ApplicationShortcut`-Weg erreicht denselben Effekt ohne diese Nebenwirkungen.
- Ein derart global registriertes Tastenkürzel feuert auch, während ein Eingabe-Widget
  (Spinbox, Tabelle, Textfeld) innerhalb desselben Dialogs den Fokus hat — falls das
  Kürzel dort NICHT auslösen soll (z. B. weil die Taste sonst Text-/Werteingabe stören
  würde), muss der Slot selbst `QApplication::focusWidget()` prüfen (u. a.
  `qobject_cast<QAbstractSpinBox*>` / `QLineEdit*` sowie `widget->isAncestorOf(focused)`
  für Containerwidgets wie eine Tabelle, deren Viewport das eigentliche Fokusziel ist) und
  in diesem Fall früh zurückkehren, statt sich auf Qt, ein zweites Kürzel oder den
  Widget-eigenen Tastaturhandler zu verlassen.
- Betrifft plugin-übergreifend jeden Werkzeugdialog mit T18-Muster, der ein globales
  Tastenkürzel braucht (SeededPlane erhält denselben Mechanismus bei Bedarf in einer
  Folgesession, s. `qPlaneRelations/session-handoff.md` R9i).
- **R12a (2026-07-06):** `qPlaneRelations` hat das Space-`QShortcut` aus diesem Muster wieder
  entfernt (band an den seither ersatzlos gestrichenen Pick-Pair-Modus, kein Rebind — zwei
  gleichwertige Modi machen einen einzelnen Toggle mehrdeutig). Das Muster selbst bleibt gültig;
  SeededPlane nutzt es weiterhin unverändert.
- **`isAncestorOf`-Praezisierung (U1, 2026-07-13):** `QWidget::isAncestorOf(child)` prüft laut
  Qt-Dokumentation NICHT rein die `parentWidget()`-Kette unabhängig von der Fenstergrenze,
  sondern liefert nur dann `true`, wenn beide Widgets zusätzlich **im selben Top-Level-Fenster**
  liegen ("and both widgets are within the same window"). Ein Fokus-Guard wie
  `tableWidget->isAncestorOf(focused)` (s. o.) bricht daher STILLSCHWEIGEND, sobald
  `tableWidget` in ein eigenes Top-Level-Fenster reparentiert wird (z. B. ein T18-Bedarfsfenster,
  s. u. U1) — der Guard liefert dann `false`, obwohl `focused` weiterhin ein echter Nachfahre
  von `tableWidget` ist. Fix (U1-Präzedenzfall, `SeededPlaneDialog`/`PlaneRelationsDialog`):
  zusätzlich explizit das neue Top-Level-Fenster selbst prüfen
  (`demandWindow && demandWindow->isAncestorOf(focused)`, ODER-verknüpft mit der bestehenden
  Prüfung, nullgeprüft falls das Fenster erst lazily bei Bedarf entsteht).
- **U1 (2026-07-13): Tabellen als Bedarfsfenster + Fenstergeometrie-Fixierung.** Alle drei
  Reiter-Dialoge (`SeededPlaneDialog`, `PlaneRelationsDialog`, `EvaluationDialog`) haben ihre
  jeweils dominante Tabelle in ein eigenes, lazily erzeugtes `QDialog(this, Qt::Tool)`
  ausgegliedert (T18-Muster, reines Reparenting ohne Signal-/Slot-Umbau — V60b-Präzedenzfall
  bestätigt das erneut). `SemiAutoReconDialog` (der äußere Tab-Wrapper) fixiert seine Größe über
  `mainLayout->setSizeConstraint(QLayout::SetFixedSize)`; da `QStackedLayout` (intern von
  `QTabWidget` genutzt) standardmäßig die MAXIMALE `sizeHint()` über alle Tab-Seiten liefert
  (nicht nur die der aktuell sichtbaren), fixiert das die Fenstergröße automatisch aufs Maximum
  aller drei Reiter, ganz ohne eigene Größen-Buchhaltung. Default-Position beim ersten `show()`
  einer Dialog-Instanz: `mainWindow->findChild<QDockWidget*>("DockableDBTree")` (Objektname aus
  `qCC/ui_templates/mainWindow.ui:544`, `dockWidgetArea=1` == `Qt::LeftDockWidgetArea`) ->
  `dbTreeDock->mapToGlobal(QPoint(0,0))`, Fallback `mainWindow->mapToGlobal(QPoint(0,0))` bei
  `nullptr`. Details/Entscheidungsbegründungen: `qSemiAutoRecon/docs/session-handoff.md`
  Abschnitt "U1 umgesetzt".

### Skalarfeld-Fakten (aus T2, 2026-07-03)

- `ScalarType` ist ein **globaler** Typedef (`CCTypes.h`) — `CCCoreLib::ScalarType`
  kompiliert nicht. `NAN_VALUE` dagegen liegt in `CCCoreLib` (`CCConst.h`).
- `CCCoreLib::ScalarField` bringt `fill(NAN_VALUE)`, `setValue(index, value)`,
  `computeMinAndMax()`, `currentSize()` mit — nichts selbst bauen.
- `ccPointCloud::addScalarField(name)` gibt **-1** zurück, wenn ein SF gleichen Namens
  existiert — vor dem Anlegen immer `getScalarFieldIndexByName()` prüfen und ggf.
  wiederverwenden.
- `ccPointCloud::deleteScalarField(index)` wählt danach per interner Heuristik selbst
  ein neues "current SF" und ruft `showSF()` auf — gewünschten Zielzustand **nach** dem
  Löschen explizit per `setCurrentDisplayedScalarField`/`showSF` setzen.
- Muster aus T2: Ein wiederverwendetes eigenes SF darf nur beim **ersten** Zugriff pro
  Session per `fill(NaN)` zurückgesetzt werden (Init-Flag wie `m_ownFieldInitialized`),
  sonst löscht jeder neue Seed die Zuweisungen der vorherigen.

### Visualisierungs-Fakten (aus T3, 2026-07-03)

- `cc2DLabel`-Punktmarker sind bereits bildschirmkonstant
  (`context.labelMarkerSize * m_relMarkerScale`); Größenanpassung über
  `setRelativeMarkerScale()`, kein Geometrie-Neuaufbau.
- `cc2DLabel`-Punktmarker haben **keine Per-Marker-Farbe** (folgen der globalen
  `context.labelDefaultMarkerCol`) — anders als `ccSphere::setTempColor()`.
- `ccHObject::draw()` bricht bei `!isEnabled()` **vor** der Kind-Rekursion ab:
  `setEnabled(false)` auf einem Wurzelknoten versteckt alle aktuellen und künftig
  hinzugefügten Kinder — ideal für Sichtbarkeits-Toggles ganzer Gruppen.
- **(T27, 2026-07-13)** Jedes `ccDrawableObject` (Basis unter anderem von `ccHObject`,
  damit auch `ccSphere`/`ccGenericPrimitive`) initialisiert seine eigene `m_tempColor` im
  Konstruktor mit `setTempColor(ccColor::white, false)` (`ccDrawableObject.cpp:33`) — das ist
  die "neutrale" Farbe eines frisch erzeugten Objekts, bevor irgendein Aufrufer `setTempColor()`
  mit einem eigenen Wert überschreibt. Nützlich als Referenz für "wie sah X aus, bevor Feature Y
  es eingefärbt hat", wenn X selbst erst mit Y neu eingeführt wurde (kein Vorgängerzustand im
  Objekt selbst).

### Hover-Vorschau-Fakten (aus T4b, 2026-07-03)

- `redraw(true, false)` (also `only2D=true`) überspringt `deprecate3DLayer()`
  (`ccGLWindowInterface.h:190-193`, setzt nur `m_updateFBO`) — für reine 2D-Overlays
  (ccTracePolylineTool) korrekt/billig, für ein 3D-Vorschauobjekt wie unsere Sphäre aber
  kein Hinweis auf die tatsächlichen Kosten des Redraws (Objekte in der fensterlokalen
  `addToOwnDB`-DB werden unabhängig vom 3D-Layer-Cache jeden Frame gezeichnet).
- `ccGenericPrimitive`/`ccSphere` haben **kein** `setForeground()` (das ist
  `ccPolyline`-spezifisch, `ccPolyline.h`) — beim Übernehmen des ccTracePolylineTool-Musters
  auf eine Sphäre entfällt dieser Aufruf ersatzlos.
- **Throttling war in der Praxis nötig**, entgegen der ursprünglichen "kein Throttling"-Regel:
  `pointPicking()` pro `mouseMoved`-Event ist auf großen/dichten Wolken teuer genug, dass
  ungedrosselte Events (keine OS-/Qt-seitige Drosselung dieser Events) in einen wachsenden
  Verarbeitungsrückstand laufen (spürbarer, mehrsekündiger Lag, der sich erst nach
  Mausstillstand auflöst). Fix: einfaches Zeit-Gate (`QElapsedTimer`, Event verwerfen wenn
  `elapsed() < X ms`) direkt im Hover-Slot, vor dem Pick.
  **Stand:** aktuell **30 ms** (`kSeedPreviewMinIntervalMs` in `SeededPlanePlugin.cpp`,
  Commit `1710c204`), mit den T6/T7-Änderungen auf großer Wolke validiert. Empirische
  Historie: 250 ms deutlich zu träge (sichtbares Abarbeiten veralteter Zwischenpositionen),
  50 ms in Kombination mit der Dwell-Timer-Last schlechter als 30 ms.
  Regel für künftige Hover-Features mit Pick-pro-Event: Zeit-Gate von Anfang an einplanen,
  nicht erst bei spürbarem Lag nachrüsten.

### Redraw-Queue-Fakt (aus B34a, 2026-07-13)

- `ccGLWindowInterface::redraw()` **malt nicht selbst**: es setzt nur Invalidation-Flags
  (`deprecate3DLayer()` bei `only2D=false`) und ruft `requestUpdate()` --
  `ccGLWindow::requestUpdate()` ist ein blosses `QOpenGLWidget::update()`
  (`ccGLWindowInterface.cpp:903-923`, `ccGLWindow.cpp:123-129`), das ein
  `QEvent::UpdateRequest` in die Event-Queue POSTET. Gemalt wird erst, wenn die Event-Loop
  wieder die Kontrolle hat. Konsequenz: Aus einer **synchron im GUI-Thread laufenden
  Schleife** heraus (z. B. `RegionGrower::grow()` samt RefitObserver-Callbacks) sind
  beliebig viele `redraw()`-Aufrufe wirkungslos fuer die sichtbare Anzeige -- alle
  Zwischenzustaende erscheinen erst nach Rueckkehr der Schleife auf einmal. (Hover-Pfade
  sind davon nicht betroffen, weil dort jedes Maus-Event einzeln durch die Event-Loop
  laeuft.) Abhilfe-Muster (B34a, `SeededPlanePlugin::flushRefitRepaint()`): gedrosseltes
  `QApplication::processEvents(QEventLoop::ExcludeUserInputEvents)` direkt nach dem
  `redraw()` -- Zeit-Gate (30-ms-Praezedenz wie T4b) gegen Repaint-Flut, boolescher
  Re-Entranz-Guard eng um den `processEvents()`-Aufruf, weil `processEvents()` auch
  Timer-/Queued-Signal-Events pumpt, die re-entrant in denselben Fit-Pfad zurueckrufen
  koennen; `ExcludeUserInputEvents` haelt nur Maus/Tastatur draussen, nicht Timer.

### Dwell-Analyse-Fakten (aus T5, 2026-07-03)

- `PlaneFitter::fitPlane()` berechnet die Kovarianz-Eigenwertzerlegung ohnehin schon für die
  Normale — das Eigenwertverhältnis (min/max, `FittedPlane::eigenValueRatio`) fällt praktisch
  kostenlos mit ab (`std::max_element` über den bereits vorhandenen `eigenValues`-Vektor).
  Kein Grund, für die Dwell-Analyse eine zweite/eigene PCA zu schreiben.
- Der Dwell-Timer läuft komplett außerhalb des throttled Hover-Pfads (eigener `QTimer`,
  `singleShot`, 200 ms, Neustart bei jeder gültigen Hover-Position) — die teure
  `getPointsInSphericalNeighbourhood()`-Abfrage passiert nur einmal, wenn der Cursor
  wirklich ruht, verteuert also die reine Mausbewegung nicht.
- Warnschwellen (RMS relativ zum Seed-Radius, Eigenwertverhältnis absolut) sind bewusst als
  erste Heuristik markiert (`kDwellRmsWarningFactor = 0.15f`,
  `kDwellEigenRatioWarningThreshold = 0.05f` in `SeededPlanePlugin.cpp`) — noch nicht an
  einer echten Zwei-Wände-Szene feinjustiert.

### Seed-Entfernen-Fakten (aus T6, 2026-07-03)

- `ccHObject::addChild()` setzt standardmäßig `DP_PARENT_OF_OTHER` (= `DP_DELETE_OTHER`
  gesetzt) — ein Kind, das mit den Default-Flags hinzugefügt wurde, wird beim späteren
  `removeChild()` bzw. `m_app->removeFromDB(child, true)` tatsächlich gelöscht, nicht nur
  abgehängt. Für gezieltes Entfernen einzelner Kinder (statt der ganzen Gruppe) reicht daher
  `removeFromDB(einzelnesKind, true)` auf das getrackte Objekt, ohne den Elternknoten
  anzufassen.
- Wer einzelne Kinder gezielt entfernen will, muss sie selbst nach einem Schlüssel (hier
  Seed-ID) tracken (z. B. `std::map<int, cc2DLabel*>`) — es gibt keine eingebaute
  "finde Kind nach Name/ID"-Suche, die für diesen Zweck robust genug wäre (`cc2DLabel`s
  `getName()` kann durch `updateName()` vom Konstruktor-Namen abweichen).

### Region-Growing-Fakten (aus T7, 2026-07-03)

- `PlaneFitter` war bereits vor T7 vollständig frei von CloudCompare-/Qt-Abhängigkeiten
  (nur `<Jacobi.h>`, `<SquareMatrix.h>`, `<algorithm>`, `<cmath>` aus CCCoreLib) — keine
  Core/Shell-Trennung nötig, `RegionGrower` konnte direkt im selben Stil aufgesetzt werden.
- `ccOctree : public QObject, public CCCoreLib::DgmOctree` — ein `ccOctree*` lässt sich
  daher direkt (implizites Upcast) als `CCCoreLib::DgmOctree*` an CC-freien Code
  übergeben, ohne dass dieser `ccOctree.h`/Qt kennen muss. Punktzugriff über
  `octree->associatedCloud()->getPoint(index)` (liefert `const CCVector3*`), nicht
  `getAssociatedCloud()` (Methode heißt `associatedCloud()`).
- `CCCoreLib::DgmOctree::NeighboursSet` ist ein `std::vector<PointDescriptor>` — direkt
  range-for-fähig, der `int`-Rückgabewert von `getPointsInSphericalNeighbourhood()` (Anzahl)
  muss nicht separat verfolgt werden, wenn man ohnehin über den frisch befüllten Container
  iteriert.
- "Kein Wachstum mehr" als Abbruchkriterium braucht keinen Sonderfall: Eine FIFO-Front, die
  leerläuft (kein Kandidat mehr innerhalb der Distanzschwelle), beendet die
  `while`-Schleife ganz natürlich.
- **(B34, 2026-07-13)** `RegionGrower::grow()` lief bis einschließlich T25 vollständig
  synchron durch und gab nur das FINALE `RegionGrowingResult`/`FittedPlane` zurück — auch
  wenn intern (Punkt-Kadenz `refitEveryNPoints`, T25-Ring-Kadenz) mehrfach neu gefittet
  wurde, konnte kein Aufrufer eine Zwischen-RMS beobachten, solange `grow()` nicht
  zurückkehrte. B34 hat dafür `RegionGrower::RefitObserver` ergänzt (`std::function<void(const
  FittedPlane&)>`, optionaler letzter Parameter von `grow()`, Default `{}` → quellkompatibel
  zu allen bestehenden Aufrufstellen), aufgerufen an JEDEM internen Refit-Punkt (Punkt-Kadenz
  `RegionGrower.cpp:277-297`; Ring-Kadenz inkl. Rollback-Fall `RegionGrower.cpp:305-357` — der
  Rollback ruft den Observer mit der unveränderten, weiterhin gültigen `currentPlane` auf, da
  aus Aufrufersicht auch eine bestätigte Rücknahme "die RMS wurde gerade neu betrachtet"
  bedeutet). Bleibt CC-/Qt-frei (reiner `std::function`, keine Qt-Signale) — Aufrufer mit
  Qt-seitigen Nebenwirkungen (z. B. Kugel neu einfärben) fangen das in der Callback-Closure
  selbst ab, `RegionGrower` selbst bleibt ahnungslos darüber.

### Metadata-Fakten (aus T15, 2026-07-03)

- Strukturierte Objekt-Metadaten hängen an `ccObject`/`ccHObject` via
  `setMetaData(key, QVariant)`, `setMetaData(QVariantMap, overwrite)`,
  `getMetaData()`, `hasMetaData()`, `removeMetaData()` (`ccObject.h/.cpp`). Kein
  eigenes Plugin-Format erfinden, solange `QVariant`-Werte reichen.
- qCC zeigt diese Metadaten im Properties-Panel automatisch unter **"Meta data"** an
  (`ccPropertiesTreeDelegate::fillWithMetaData`). Werte werden dort nach String
  konvertiert; numerische/boolesche `QVariant`s sind also sichtbar, ohne zusätzliche UI.
- Für mehrere Schlüssel in einem Rutsch ist `setMetaData(QVariantMap, true)` der richtige
  Weg: existierende Schlüssel werden überschrieben, andere bleiben unangetastet.

### Selektions-/Highlight-Fakt (aus T28, 2026-07-13)

- `ccDrawableObject::setSelected(bool)`/`isSelected()` (Basis u. a. von `ccHObject`, damit auch
  `ccSphere`/`ccGenericPrimitive`) ist der billigste native "Selected-State"-Mechanismus: sobald
  `isSelected() == true`, zeichnet `ccHObject::draw()` automatisch eine Bounding-Box um das Objekt
  (`ccHObject.cpp:847-851`, `context.bbDefaultCol`, Default-Verhalten `SELECTION_AA_BBOX`) — kein
  eigener Zeichencode nötig, kein Geometrie-Neuaufbau. Praktisch für "Tabellenzeile ausgewählt ->
  3D-Hervorhebung"-Anforderungen (D13 Stufe 1 in T28): einfach `setSelected()` auf dem
  gewünschten Marker-Objekt umschalten + `redraw()`.

### Architektur-Präzedenzfall: CC-/Qt-freie Datenhaltung testbar machen (aus T28, 2026-07-13)

- Reine Zuordnungs-/Verwaltungslogik (hier: Gruppe -> Farbe, `SeedGroupPalette`) lässt sich nach
  demselben Muster wie `PlaneFitter`/`RegionGrower`/`EvaluationEngine` CC-/Qt-frei halten (eigener
  `RgbColor`-POD-Typ statt `ccColor::Rgb`/`QString`), auch wenn sie inhaltlich zu einer sonst
  Qt-gebundenen Datenklasse (`SeedManager`, das bereits `QString` nutzt) gehört — die neue Logik
  muss dafür nicht in dieselbe Klasse/Datei wandern, ein separates CC-/Qt-freies Modul reicht und
  bleibt so im selben `CCCoreLib`-only Test-Executable exercierbar (`SeededPlanePluginTests`,
  kein Qt-Link). Konvertierung zu/von den Qt/CC-Typen passiert an der Grenze im aufrufenden
  Qt-Code (hier `SeededPlanePlugin.cpp`s `toRgb()`-Helfer).

### Tab-Embedding-Fakt (aus B31/P02, 2026-07-12)

- `SeededPlaneDialog`/`PlaneRelationsDialog` sind als `QDialog(parent, Qt::Tool)` konstruiert,
  werden aber NIE top-level `show()`n -- `qSemiAutoReconPlugin::doAction()` haengt sie per
  `QTabWidget::insertTab()` in die aeussere `SemiAutoReconDialog` ein. Sobald ein Widget so
  reparentiert wird, verwirft Qt dessen `Qt::Window`/`Qt::Tool`-Flags (die
  flag-lose `setParent(QWidget*)`-Ueberladung, die `QStackedLayout`/`QTabWidget` intern nutzt);
  `isVisible()` folgt danach zuverlaessig den normalen Tab-Seiten-Regeln (nicht-aktive Tab-Seite
  = `false`), auch schon vor dem ersten `show()` der aeusseren Dialoghuelle. Ein
  `isVisible()`-Guard fuer ein Ctrl+Z-`QShortcut(..., Qt::ApplicationShortcut)` auf so einem
  eingebetteten Dialog ist also robust -- solange niemand nachtraeglich `setParent()`/
  `setWindowFlags()`/`exec()`/`open()` auf der eingebetteten Instanz aufruft (keiner dieser
  Aufrufe kommt im Plugin-Code vor, Stand B31).

### Delete-/Lifetime-Fakt für qPlaneRelations (aus R15, 2026-07-07)

- `qPlaneRelations::purgeEntityFromTrackedState(...)` ist die **verbindliche zentrale
  Vorstufe vor jeder plugin-initiierten Entity-Entfernung** (`removeFromDB`, indirekte
  Löschung über `removeChild`, Kanten-/Facet-Ersatz, Undo-Aufräumung). Neue Halter von
  Entity-Lebensdauer/Identität (Rohzeiger, UIDs in aktivem Gestenzustand, Highlight- oder
  Selektionsbuchführung) müssen dort registriert werden, sonst droht dieselbe Fehlerklasse
  wie B20/B27 (Use-after-free nach Plugin-Löschung).

### dxflib-CIRCLE-Fakt (aus R16, 2026-07-13)

- `DL_Dxf::writeCircle()`/`DL_CircleData` (vendored `dxflib`, `dl_entities.h`/`dl_dxf.cpp`)
  unterstützt **keine Extrusion/OCS** — die geschriebene Kreis-Entity liegt immer in der
  Welt-XY-Ebene (nur `cx/cy/cz` + `radius`, kein Normalenvektor-Parameter). Ein Kreis auf einer
  gekippten Fläche (z. B. eine Bohrung in einer Wand) lässt sich damit NICHT korrekt als
  native DXF-`CIRCLE`-Entity schreiben. Workaround (R16-Präzedenz, `DxfExporter.cpp`s
  HOLES-Layer): geschlossene 3D-Polylinie als Kreisapproximation (`writePolyline`/
  `writeVertex`, `DL_PolylineData(n, 0,0, 1|8)` closed+3D) — dieselbe Technik, die der
  bestehende OUTLINES-Layer für Facet-Konturen bereits nutzt. Gilt für jeden künftigen
  Export-Task, der einen Kreis/Bogen auf einer nicht-Welt-XY-Ebene schreiben will.
- `RelationEngine::intersectRayWithPlane()`/`RelationEngine::orientNormalTowardViewer()`
  (`RelationEngine.h/.cpp`, neu in R16) sind die geteilten CC-freien Bausteine für
  "Kamerastrahl gegen Ebene schneiden" bzw. "Normale Richtung Betrachter orientieren" —
  von der Roadmap als "R16-Muster" referenziert für spätere Wiederverwendung (S2/K1), nicht
  duplizieren.

### ccFacet-Picking-Fakt (aus B35, 2026-07-13)

- `ccFacet::createInternalRepresentation()` (`libs/qCC_db/src/ccFacet.cpp:311`) baut das
  Polygon-Mesh (`getPolygon()`) **nur**, wenn `CCCoreLib::Delaunay2dMesh::Available()` true ist
  (CGAL-Build). Dieser Build hat `CCCORELIB_USE_CGAL=OFF` (`CloudCompare-build/CMakeCache.txt`)
  — jeder `ccFacet`, der NICHT über `qPlaneRelations::ensureFacetPolygonMesh()` (deren eigene
  CGAL-freie Fallback-Triangulierung, nur in `createTrimmedFacetEntity()`/
  `restoreDeletedFacet()` aufgerufen) läuft, hat **kein** Polygon-Mesh — nur eine
  Kontur-Polyline. Ein `ccGLWindowInterface::startPicking(POINT_OR_TRIANGLE_PICKING)`-Pick
  (Dreieck-basiert, das Muster dieser Klasse für Pick & Trim/Close Corner/Mark Hole) trifft ein
  solches Facet NIE, obwohl es visuell voll sichtbar ist (nur die Kontur, keine Dreiecke).
  Betrifft jeden `ccFacet`, der aus einer anderen Quelle als dieser Plugin-Klasse selbst kommt
  (geladenes Projekt, qRANSAC_SD, o. ä. — `PlanarEntityAdapter.h` dokumentiert die Klasse
  bewusst als "quellenagnostisch"). Robuster Umgang (B35-Präzedenz,
  `qPlaneRelations::handleMarkHolePick()`): PickingHub-Treffer nur als schneller Erstversuch
  behandeln, bei Fehlschlag auf denselben Ray-Ebenen-Schnitt (`RelationEngine::
  intersectRayWithPlane()` + `isPointInsideConvexPolygon()`) gegen
  `PlanarEntityAdapter::collect(getSelectedEntities())` zurückfallen, den auch die Hover-Vorschau
  nutzt — kein Pick-Modus-Wechsel nötig, keine Abhängigkeit von einem Mesh.

## Arbeitsregeln

1. **Tasks einzeln ODER als Batch-Session gemäß Auftrag.** In Batch-Sessions gilt: ein
   Commit pro Task, Build muss nach jedem Task grün sein, manuelle qCC-Validierung wird
   gesammelt ans Session-Ende verschoben. Kein Scope-Creep; Ideen für später in
   `session-handoff.md` notieren.
2. **Erst lesen, dann planen, dann editieren.** Vor Codeänderungen die betroffenen
   Dateien lesen und den Plan in wenigen Sätzen nennen.
3. **Kleine, reversible Änderungen.** Keine Umbauten "bei der Gelegenheit".
4. **Commit-Disziplin:** mindestens ein Commit pro Task, Message-Format
   `T<Nr>: <was und warum>`. Niemals mehrere Tasks in einem Commit sammeln.
   (Hintergrund: Phase 1 des Projekts landete komplett in einem einzigen Commit,
   die Historie ist dadurch als Wissensquelle verloren.)
5. **Validierung ist manuell:** Der Mensch baut/startet qCC und bestätigt das
   Verhalten. Der Agent liefert dafür eine kurze Checkliste ("was du sehen solltest").
6. **Session-Ende:** `session-handoff.md` aktualisieren (erledigt / offen / Befunde /
   nächster Schritt). Neue API-Erkenntnisse zusätzlich hier in AGENTS.md nachtragen.
7. **Keine Änderungen an** CloudCompare-Kern (`libs/`, `qCC/`) — nur lesen.
   Das Plugin-Verzeichnis ist der einzige Schreibbereich.
8. **Dokumentierte Fakten sind verbindlicher Startpunkt.** Widerspricht die
   Code-Realität einem Fakt: im Code verifizieren, Doku korrigieren, im Handoff
   begründen — niemals stillschweigend abweichen, niemals wider besseres Wissen dem
   Dokument folgen.
9. **Kontextbudget-Management in langen Sessions:** Sinkt der verbleibende Kontext
   unter ~7 %, keinen neuen Task beginnen; laufenden Task in einen sauber committbaren
   Zustand bringen (notfalls als klar markierter WIP-Commit), `session-handoff.md`
   besonders gründlich ausfüllen (inkl. exaktem Wiedereinstiegspunkt und kombinierter
   Test-Checkliste aller unvalidierten Tasks), dann stoppen und auf den Menschen warten.
