# AGENTS.md — SeededPlanePlugin (CloudCompare)

Anweisungen für Coding-Agenten (Codex, Claude Code, u. a.). Bei Konflikten gilt:
Nutzer-Anweisung > diese Datei > eigene Präferenz.

## Projekt

CloudCompare-Plugin zur seed-basierten Ebenenextraktion.
Pfad: `plugins/core/Standard/SeededPlanePlugin` (interner Name: SeededPlanePlugin,
nicht SeedPlanePlugin). Roadmap und geklärte technische Fakten: `projectPlan.md`.
Aktueller Sessionstand: `session-handoff.md`.

## Build

- CMake-Option: `PLUGIN_STANDARD_SEEDED_PLANE=ON` (default OFF — ohne dieses Flag
  wird das Plugin nicht gebaut, Codeänderungen erscheinen dann nicht zur Laufzeit).
- Validierung ausschließlich in **qCC** (Hauptanwendung), nicht ccViewer.
- Build-Erfolg ≠ Plugin lädt: DLL-Ausgabepfad und qCC-Plugin-Suchpfad müssen
  zusammenpassen.

### Build-Recipe (VERIFIZIERT 2026-07-03, Windows, VS2022, Qt 6.11.1)

Repo: `C:\AI\CloudCompare` · Build-Ordner: `C:\AI\CloudCompare\CloudCompare-build`
Qt: **6.11.1 msvc2022_64** (aktueller Master unterstützt Qt 6; die alte
"Qt < 6.0"-Anforderung galt nur für CloudCompare 2.13 und ist obsolet).

```
cmake -S C:\AI\CloudCompare -B C:\AI\CloudCompare\CloudCompare-build ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.11.1\msvc2022_64 ^
  -DPLUGIN_STANDARD_SEEDED_PLANE=ON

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
| `SeededPlanePlugin.cpp` | Plugin-Registrierung, QAction, Selektionslogik, Capture-Orchestrierung; TODO-Kommentare bei :186, :243-244 |
| `SeededPlaneDialog.cpp` | UI: Radius/Toleranz, "Show markers"-Checkbox, Buttons, Seed-Tabelle |
| `SeedManager` | Datenhaltung: SeedRegion (ID, Ankerpunkt, Punktliste, Punktindizes, Fit-Status) |
| `SeedVisualizationManager.cpp` | Marker (cc2DLabel, pixelkonstant) unter Wurzelknoten "SeededPlane Seed Markers"; Sichtbarkeit über `setEnabled()` toggelbar (T3) |
| `PlaneFitter.cpp` | PCA-Fit: Kovarianz, CCCoreLib::Jacobi, RMS. Kein cloud->computeNormals() — Normale ist ausschließlich die PCA-Ebenennormale pro Seed |

Architekturregel: Algorithmik (PlaneFitter, künftig Region Growing) so weit wie möglich
frei von CloudCompare-/Qt-Abhängigkeiten halten; UI-/Plugin-Glue nicht in die
Algorithmik mischen. Ziel ist spätere isolierte Testbarkeit.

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
- **Kein Throttling** im Hover-Slot (keines der Vorbilder throttelt); stattdessen billige
  Arbeit pro Event und leichter Redraw: `redraw(true, false)` (nur 2D/Overlay-Layer).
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

### Marker-/Sichtbarkeits-Fakten (aus T3, 2026-07-03)

- `cc2DLabel` rendert seinen Punktmarker bereits pixelkonstant (`drawMeOnly3D`,
  Skalierung über `context.labelMarkerSize * m_relMarkerScale`, `cc2DLabel.cpp:1145`)
  — intern trotzdem als (skalierte) `ccSphere` gezeichnet, sieht also weiterhin
  schattiert/kugelig aus, ist aber welt-zoom-unabhängig. `setRelativeMarkerScale(f)`
  (Default 1.0) skaliert nur diesen Marker, kein Geometrie-Neuaufbau nötig.
- Die Marker-Farbe folgt `context.labelDefaultMarkerCol` (globaler CC-Anzeigeparameter,
  nicht pro Label überschreibbar) — anders als bei `ccSphere::setTempColor()` gibt es
  keinen Per-Marker-Farb-Override.
- `ccHObject::draw()` bricht bei `!isEnabled()` sofort ab, bevor Kinder rekursiv
  gezeichnet werden (`ccHObject.cpp:750-753`) — `setEnabled(false)` auf einem
  Wurzelknoten versteckt also automatisch alle aktuellen *und künftig hinzugefügten*
  Kinder, ohne dass jedes Kind einzeln behandelt werden muss.

## Arbeitsregeln

1. **Ein Task pro Session** gemäß `projectPlan.md`, in der dort festgelegten
   Reihenfolge. Kein Scope-Creep; Ideen für später in `session-handoff.md` notieren.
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
