# Session-Handoff: qSemiAutoRecon (kompakt)

Repo-Regeln/Build-Recipe: `AGENTS.md` (Repo-Root). Fachliche Wahrheit/Backlog: `projectPlan.md`
(dieses Verzeichnis). Vorgaenger-Doku (eingefroren): `projectPlan.md`/`session-handoff.md` im
Repo-Root (SeededPlanePlugin) und `plugins/core/Standard/qPlaneRelations/projectPlan.md`/
`session-handoff.md`.

Branch: `feature/merged-plugin`. Sicherheitsnetz: Git-Tag `pre-merge-r12-stable` (letzter stabiler
Zwei-Plugin-Stand vor diesem Merge).

## Aktueller Stand (2026-07-13, Abnahmen R19/Icon + neue Befunde/Tasks)

**Abgenommen (Johannes, 2026-07-13):** R19 -- "DXF Export Skalierung passt jetzt!"
(SolidWorks-Import mm-korrekt, B33 geschlossen). Icon -- eigenes 64x64-Logo eingebunden
und bestaetigt ("Logo ist auch drin"). Upstream-Formalie Nr. 2 (statusAnalysis Abschn. 5)
damit erledigt.

**R16 umgesetzt (2026-07-13, P10-Session):** Bohrungsmarker ("Mark Hole", dritter
Interaktionsmodus in Reiter 2) -- Cursor-Ring-Vorschau, Kreis+Zentrumspunkt+20-mm-
Normalenlinie je Bohrung, DXF-HOLES-Layer + eigene `_holes.csv`-Companion-Datei. Details/
Pruefliste s. Abschnitt "R16 umgesetzt" weiter unten. Manuelle Abnahme durch Johannes noch
ausstehend (Pruefliste dort).

**Neue Befunde/Tasks (Prompts folgen der Nummerierung in `docs/prompts/README.md`):**

- **B34 (behoben, s. Abschnitt weiter unten):** Die Seed-Kugel behielt beim Seed Capturing
  ihre Farbe unabhaengig vom RMS-Wert -- die T26-RMS-Faerbung aktualisierte waehrend der
  Capture-/Refit-Kadenz nicht. Befund: **H2 bestaetigt** (Vor-T27-Luecke, keine
  T27-Regression) -- `RegionGrower::grow()` lief seit T9/T25 vollstaendig synchron durch
  (inkl. interner Refit-Kadenz und T25-Ring-Kadenz) und gab nur das FINALE `FittedPlane`
  zurueck; T26 hookte `setSeedColorMarker()` ausschliesslich NACH dem `grow()`-Aufruf in
  `fitSeedUnit()`/`restoreVisualsFromSeedState()` -- das war schon vor T27 so, T27 hat an
  diesen beiden Aufrufstellen nichts geaendert (nur WIE `setSeedColorMarker()` intern
  faerbt, siehe `git show c5d47623`). Fix: neuer optionaler `RegionGrower::RefitObserver`-
  Callback (`RegionGrower.h:81-89`), aufgerufen bei jedem internen Refit (Punkt-Kadenz
  `RegionGrower.cpp:277-297`, Ring-Kadenz inkl. Rollback `RegionGrower.cpp:305-357`);
  `SeededPlanePlugin::fitSeedUnit()` (`SeededPlanePlugin.cpp:1056-1084`) und
  `restoreVisualsFromSeedState()` (`SeededPlanePlugin.cpp:1546-1567`) uebergeben je eine
  Closure (`recolorMembers`), die bei jedem Aufruf `setSeedColorMarker()` (Cache-Update +
  Neufaerbung) erneut ausfuehrt. Details/Pruefliste s. Abschnitt "B34 (2026-07-13,
  erledigt)" weiter unten. -> Prompt P13.
- **B34a (behoben, s. Abschnitt "B34a" weiter unten):** Nachbefund zu B34 -- der Fix war im
  Binary, wirkte aber nicht sichtbar. Zwei unabhaengige Ursachen bestaetigt: **H-A**
  (redraw() postet nur ein queued UpdateRequest, waehrend des synchronen grow() malt nie
  jemand -> gedrosselter Sofort-Redraw `flushRefitRepaint()` mit
  `processEvents(ExcludeUserInputEvents)` + Re-Entranz-Guard) und **H-C** (Schwellen-
  Defaults 0.005/0.02 im Auto-NDT-Regime [0.5, 1.0] unerreichbar -> neue Defaults 0.6/0.85,
  Mapping als CC-freies `SeedColorMapping.h` testbar geschnitten, 5 neue Tests,
  Diagnose-Logzeile je Fit). Install noch AUSSTEHEND (Nutzer-qCC lief waehrend der
  Session). -> Prompt P15.
- **U1 (neuer Task, Fenster-UX, Nutzeranforderung 2026-07-13):** (a) Das Pluginfenster
  soll NICHT groessenveraenderbar sein (fix); die Tabellen, die heute die Vergroesserung
  noetig machen, sollen BEI BEDARF in einem eigenen kleinen Fenster oeffnen. (b) Das
  Pluginfenster soll standardmaessig UEBER der DB-Tree-Seitenleiste oeffnen (dort werden
  die Optionen waehrend der Plugin-Nutzung nicht gebraucht; Wegziehen bleibt moeglich) --
  aktuell muss es jedes Mal beiseite gezogen werden, um den 3D-Bereich zu sehen.
  -> Prompt P14.
- **B35 (behoben, s. Abschnitt "B35" weiter unten):** Nachbefund zu R16 -- "Mark Hole
  hinterlaesst keine Geometrie." **H-C bestaetigt** (PickingHub-Triangle-Pick trifft
  ccFacets ohne Polygon-Mesh nicht, dieser Build hat `CCCORELIB_USE_CGAL=OFF`), H-A/H-B
  widerlegt (Kandidatenmenge war bereits live, Sichtbarkeit war bereits korrekt gesetzt).
  Fix: Ray-Ebenen-Schnitt-Fallback (dasselbe Muster wie die Ring-Vorschau) im Klick-Pfad
  + unterscheidbare Statuszeilen-Meldungen + traceB27-Diagnose. -> Prompt P16.
- **B34c (behoben, s. Abschnitt "B34c umgesetzt" weiter unten, 2026-07-19):** Anforderungs-
  Missverstaendnis in B34/B34a/B34b aufgedeckt -- alle drei faerbten die MARKER-Kugel nach dem
  Fit statt der VORSCHAU-Kugel am Mauszeiger vor dem Platzieren. Teil 1: Dwell-Pfad faerbt jetzt
  `m_seedRadiusPreview` live nach lokalem RMS (gleiche B34b-Schwellen), Reset auf Neutral-Gelb bei
  Bewegung/Timer-Stopp/ungueltiger Analyse/Preview-Hide. Teil 2: B34/B34a-Live-Refit-Faerbung
  (`RegionGrower::RefitObserver`, `flushRefitRepaint()`) vollstaendig zurueckgebaut -- kein
  `processEvents()` mehr in `SeededPlanePlugin`, entschaerft B37-Hypothese H-A (P19). B37 selbst
  bleibt offen (H-B/H-C ungeprueft).
- **S1-Anforderung (Nutzerentscheidung 2026-07-13, in Roadmap S1 eingetragen):**
  Snap-Winkeltoleranz als EIN +/--Toleranzwert (z. B. +/-1 Grad), Ober-/Untergrenzen
  daraus berechnet; aenderbar zur Laufzeit UND ueber eine JSON-Datei "wie andere
  Grenzwerte". ACHTUNG Diskrepanz, bei S1-Spec klaeren: Im Plugin existiert bisher KEIN
  JSON-Parameter-Mechanismus (alle Grenzwerte sind Dialog-Spinboxen mit Code-Defaults,
  z. B. `RelationEngine.h:34-36` + `PlaneRelationsDialog::relationParams()`) -- entweder
  fuehrt S1 einen kleinen JSON-Config-Mechanismus neu ein (dann fuer ALLE Grenzwerte
  konsistent andenken) oder Johannes meinte ein anderes Werkzeug.

## B34a (2026-07-13, P15-Session): Kugel-RMS-Farbe wirkt trotz B34-Fix nicht -- Nachbefund + Fix

**Auftrag:** `docs/prompts/P15-b34a-kugel-farbe-nachbefund.md`. Nutzerbefund nach eigenem
Build/Test des B34-Stands: "Die Kugelfarbe aendert sich noch immer nicht entsprechend des
RMS-Werts." Alle drei Hypothesen H-A/H-B/H-C am Code geprueft; **H-A UND H-C treffen zu**
(beide unabhaengig voneinander ausreichend, den Befund zu erklaeren), H-B verworfen.
Der B34-Eintrag oben bleibt unveraendert gueltig (der RefitObserver-Mechanismus selbst
funktioniert und wird von diesem Fix weiterverwendet).

### H-A BESTAETIGT (Repaint-Problem): redraw() ist nur eine Queue-Anfrage, kein Paint

- `SeedVisualizationManager::setSeedColorMarker()` ruft nach dem Umfaerben
  `cloud->getDisplay()->redraw(false)` auf (`SeedVisualizationManager.cpp:115-118`) --
  das ist bereits die "volle" 3D-Variante (kein only2D-Problem).
- ABER: `ccGLWindowInterface::redraw()` (`libs/qCC_glWindow/src/ccGLWindowInterface.cpp:903-923`)
  ruft am Ende nur `requestUpdate()` auf, und `ccGLWindow::requestUpdate()`
  (`libs/qCC_glWindow/src/ccGLWindow.cpp:123-129`) ist ein blosses `QOpenGLWidget::update()`
  -- das POSTET ein `QEvent::UpdateRequest` in die Event-Queue, malt aber selbst nichts.
- `RegionGrower::grow()` laeuft vollstaendig SYNCHRON im GUI-Thread (AGENTS.md B34-Fakt);
  zwischen den Observer-Aufrufen kehrt die Event-Loop nie zurueck. Alle vom B34-Observer
  angestossenen Update-Requests stauen sich in der Queue und werden erst NACH Rueckkehr von
  `grow()`/`fitSeedUnit()` verarbeitet -- Zwischenfarben konnten also prinzipiell nie
  sichtbar werden, egal wie oft der Observer feuerte. Genau darum "wirkte" der B34-Fix
  nicht, obwohl er im Binary war und die Farb-Caches korrekt aktualisierte. (Warum die
  Hover-Vorschau trotzdem fluessig sichtbar ist: dort kommt jedes `mouseMoved`-Event einzeln
  ueber die Event-Loop herein, d. h. zwischen zwei Redraw-Anfragen laeuft die Queue leer.)

**Fix (gedrosselter Sofort-Redraw, maximal zulaessige Eingriffstiefe laut P15 -- KEIN
grow()-Umbau, kein Threading):** neuer privater Helfer `SeededPlanePlugin::flushRefitRepaint()`
(`SeededPlanePlugin.cpp:641-673`, Deklaration `SeededPlanePlugin.h:98-104`), aufgerufen am
Ende BEIDER `recolorMembers`-Closures (`SeededPlanePlugin.cpp:1158` in `fitSeedUnit()`,
`SeededPlanePlugin.cpp:1840` in `restoreVisualsFromSeedState()`):

- **Sofort-Paint:** `QApplication::processEvents(QEventLoop::ExcludeUserInputEvents)` pumpt
  die Queue (inkl. des gerade geposteten UpdateRequests) genau einmal --
  `ExcludeUserInputEvents` haelt Maus-/Tastatur-Events draussen, damit waehrend des
  synchronen grow() kein neuer Klick/Shortcut re-entrant verarbeitet wird.
- **Zeit-Gate:** `m_refitRepaintThrottle` (`QElapsedTimer`, `SeededPlanePlugin.h:220`),
  gleiche 30-ms-Konstante wie der Hover-Pfad (`kSeedPreviewMinIntervalMs` wiederverwendet,
  P15 nennt "30-ms-Praezedenz" explizit) -- Refits koennen pro grow() dutzendfach feuern,
  ungedrosselte Voll-Repaints wuerden die T4b-Lag-Klasse wieder einfuehren.
- **Re-Entranz-Absicherung:** `m_inRefitRepaint`-Guard (`SeededPlanePlugin.h:230`, gesetzt
  eng um den `processEvents()`-Aufruf): `processEvents()` kann JEDES anstehende Event
  verarbeiten, auch eines, das erneut `runFitForAllSeedsImpl()`/`fitSeedUnit()` (und damit
  einen VERSCHACHTELTEN grow()-Lauf mit eigenem Observer) startet, waehrend der aeussere
  grow() noch auf dem Stack liegt. Der Guard laesst den verschachtelten Lauf seine Farben
  weiterhin per `setSeedColorMarker()` setzen, ueberspringt aber dessen eigenen
  `processEvents()`-Aufruf -- keine Rekursion in eine zweite Event-Pump-Ebene; gemalt wird
  dann beim naechsten Flush des AEUSSEREN Laufs bzw. beim regulaeren Event-Loop-Turn.
  Restrisiko dokumentiert: `ExcludeUserInputEvents` schuetzt nicht vor Timer-/Queued-
  Signal-Events (z. B. Dwell-Timer); deren Slots laufen aber alle gegen konsistenten
  Zustand (SeedManager/Maps werden in fitSeedUnit() erst NACH grow() gemutiert; die
  `members`-Zeiger der Closure zeigen auf SeedManager-eigene, waehrend grow() nicht
  umallozierte SeedRegions) -- kein weiterer Guard noetig.

### H-C BESTAETIGT (Mapping/Schwellen): Defaults 0.005/0.02 im Auto-NDT-Fall unerreichbar

- Farbe = `rms/ndt` gegen `greenFactor`/`redFactor` (`rmsFeedbackColor()`,
  `SeededPlanePlugin.cpp:56-73`); Defaults waren Green<=0.005 / Red>=0.02
  (`SeededPlaneDialog.cpp:194/200` vor diesem Fix).
- Der NENNER ist die effektive Max. Normal Distance -- und die Spinbox "Max. Normal
  Distance" steht per Default auf 0 = "Auto" (`SeededPlaneDialog.cpp:151-153`). Im
  Auto-Fall gilt `ndt = max(2 * initialRMS, 1e-6)` (`SeededPlanePlugin.cpp:1113`, T9):
  **per Konstruktion** startet `rms/ndt` damit bei ~0.5 und kann waehrend des Wachstums nur
  Richtung 1.0 steigen (die Growing-Akzeptanzschwelle kappt Punkte ab Distanz `ndt` hart,
  `RegionGrower.cpp:255`). Ratios von 0.005/0.02 sind in diesem Regime UNERREICHBAR --
  jede Auto-NDT-Kugel landete konstant im Rot-Band, voellig unabhaengig von der realen
  Flaechenqualitaet. Exakt der Nutzerbefund ("Farbe aendert sich nicht entsprechend RMS").
- Historie (git-belegt, nicht geraten): T26 (`18f95322`) setzte Green<=0.5/Red>=1.0 --
  das haette zum Auto-Regime [0.5, 1.0] sogar grob gepasst. Die Revision auf 0.005/0.02
  (`ecd3ba93`, "T26: RMS-Farbschwellen ... revidiert") war laut eigener Commit-Message eine
  reine Spinbox-Praezisions-/Wortlaut-Korrektur ("vorheriger Wortlaut war widerspruechlich
  ueberlappend", "Reine Spinbox-Default-/Praezisionsaenderung, keine Logikaenderung") --
  gegen die am SELBEN TAG eingefuehrte Auto-NDT-Formel wurde nie gegengerechnet.

**Fix:**

- Mapping-Funktion testbar geschnitten (P15-Selbsttest-Vorgabe): neuer CC-/Qt-freier Header
  `SeededPlanes/include/SeedColorMapping.h` (Muster `DwellWarning.h`) mit
  `SeedColorMapping::classify(rms, ndt, greenFactor, redFactor) -> Band{Green,Yellow,Red}`
  und den neuen Default-Konstanten `kDefaultGreenFactor = 0.6` / `kDefaultRedFactor = 0.85`
  (Begruendung als Doc-Kommentar direkt an den Konstanten). `rmsFeedbackColor()`
  (`SeededPlanePlugin.cpp:56-73`) ist jetzt nur noch der duenne ccColor::Rgb-Wrapper darum.
- Spinbox-Defaults auf diese Konstanten umgestellt (`SeededPlaneDialog.cpp:188-212`):
  0.6/0.85 teilen das reale Auto-NDT-Arbeitsintervall [0.5, 1.0] in drei tatsaechlich
  erreichbare Baender (nahe initialem RMS -> gruen; moderat gestiegen -> gelb; an der
  Wachstums-Akzeptanzgrenze -> rot) und bleiben fuer manuell konfigurierte NDT gleich
  sinnvoll ("wieviel der eigenen Toleranz hat der Fit verbraucht"). Semantik/Vergleiche
  (<= gruen, < rot) unveraendert; Nutzer-konfigurierte Werte bleiben weiterhin frei
  einstellbar (Range unveraendert 0.0001-10.0).
- **5 neue Unit-Tests** (`tests/test_seed_color_mapping.cpp`, in
  `tests/CMakeLists.txt` registriert): Ratio unter/zwischen/ueber den Schwellen (inkl.
  beider Boundary-Faelle), Auto-NDT-Arbeitsbereich 0.5/0.7/0.95 -> Gruen/Gelb/Rot mit den
  neuen Defaults, sowie "zwei Seeds mit deutlich unterschiedlichem RMS ergeben
  unterschiedliche Baender" (der eigentliche Nutzeranspruch aus P15 Punkt 2).

**Diagnose-Logzeile (P15 Punkt 3):** einmal pro abgeschlossenem Fit (NICHT pro
Refit-Tick -- der Observer kann pro grow() vielfach feuern und wuerde die Konsole fluten),
in BEIDEN Pfaden: `fitSeedUnit()` (`SeededPlanePlugin.cpp:1225-1240`) und
`restoreVisualsFromSeedState()` (`SeededPlanePlugin.cpp:1874-1884`, mit "(undo restore)"
markiert). Format: `[SeededPlanePlugin] Seed 3: rms=0.001234 ndt=0.002468 ratio=0.5000
(green<=0.6000, red>=0.8500) -> yellow`. **Kanalwahl Konsole** (`ccLog::Print`), kein
Trace-Kanal: feuert nur einmal pro nutzerausgeloester Fit-Aktion (gleiche Rate wie die
bestehende Region-Growing-Summary-Zeile direkt daneben) -- zu selten, um ein Trace-Gate zu
rechtfertigen, und der Nutzer soll die Zahlen beim naechsten Test OHNE Extraschritt sehen.

### H-B VERWORFEN (falsche Entity)

- Es gibt genau zwei Kugeln: die Hover-Vorschau `m_seedRadiusPreview` ("Seed Radius
  Preview", `SeededPlanePlugin.cpp:683-687`) ist fest GELB + gestrichelt
  (`enableStippling(true)`, `setTempColor(ccColor::yellow)`), fensterlokal
  (`addToOwnDB`), und nur sichtbar, solange der Cursor vor dem Klick ueber der Wolke
  schwebt (`hideSeedPreview()` bei Drag/Pick-Fehlschlag/Capture-Ende).
- Die RMS-Farbkugel ("Seed RMS Color", `SeedVisualizationManager.cpp:103`) entsteht erst
  MIT dem Fit am Anker und bleibt danach stehen. Beide sind gleichzeitig nur kurz sichtbar
  und klar unterscheidbar (Stippling + Groesse: Vorschau = voller Seed-Radius, Marker =
  0.2x). Eine Verwechslung erklaert den Befund "Endfarben konstant" nicht -- den erklaert
  H-C vollstaendig; die fehlende Aenderung WAEHREND des Wachstums erklaert H-A. Kein Fix.

### Build/Test/Install (2026-07-13)

- `cmake --build ... --parallel` gruen (keine Fehler/Warnungen aus dem geaenderten Code).
- `SeededPlanePluginTests.exe`: **27/27** (22 bestehende + 5 neue SeedColorMapping-Tests).
- `qPlaneRelationsTests.exe`: **82/82**. `EvaluationEngineTests.exe`: **8/8**.
- **Install AUSSTEHEND:** `cmake --install` schlug fehl, weil die Nutzer-qCC-Instanz lief
  (CloudCompare.exe gesperrt, "Permission denied" auf CloudCompare.exe) -- bewusst NICHT
  beendet. Vor dem naechsten Test: qCC schliessen, dann
  `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` ausfuehren und
  den Stale-DLL-Check laut AGENTS.md machen (nur `qSemiAutoRecon.dll` in
  `CloudCompare-install/CloudCompare/plugins/`).

### Manuelle Pruefung (B34a)

0. **Zuerst installieren:** qCC schliessen, `cmake --install C:\AI\CloudCompare\
   CloudCompare-build --config Release` ausfuehren (+ Stale-DLL-Check), qCC neu starten --
   der Fix ist erst dann im installierten Plugin.
1. **Zwei Seeds auf unterschiedlich rauen Regionen** (glatte Wand vs. Kante/Kruemmung),
   Region Growing an, "Max. Normal Distance" auf Default "Auto": Kugeln zeigen sichtbar
   unterschiedliche Farben; die Konsole nennt pro Fit eine Zeile
   `rms=... ndt=... ratio=... (green<=..., red>=...) -> <farbe>`. FEHLSCHLAG: beide Kugeln
   gleichfarbig trotz deutlich unterschiedlicher ratio-Werte in der Konsole, oder keine
   Diagnosezeile.
2. **Continuous Capture / Wachstum beobachten:** Seed auf grosser, leicht unebener Flaeche
   setzen (so dass das Growing sichtbar Zeit braucht). ERWARTET: die Kugel aktualisiert
   ihre Farbe SICHTBAR WAEHREND des Wachstums (H-A-Nachweis), nicht erst nach Abschluss.
   FEHLSCHLAG: Farbe springt erst am Ende um.
3. **Schwellen-Spinboxen aendern** (z. B. Green 0.6 -> 0.9: mehr Kugeln gruen; Red 0.85 ->
   0.55: mehr Kugeln rot), dann "Update Fits". ERWARTET: Farben reagieren entsprechend;
   Diagnosezeile zeigt die neuen Schwellen. FEHLSCHLAG: Farben ignorieren die Spinboxen.
4. **Uniform-/Group-Modus-Regressionsschutz (T27/T28):** "Sphere color mode" auf "Uniform"
   -> alle Kugeln sofort weiss, bleiben weiss auch waehrend weiterer Fits (kein
   RMS-Farb-Aufblitzen trotz des neuen Sofort-Redraws -- `applyColorModeToSphere()`
   entscheidet weiterhin pro Paint ueber den Modus); auf "Group" -> Gruppenfarben; zurueck
   auf "Fit quality (RMS)" -> AKTUELLE RMS-Farben. FEHLSCHLAG: Aufblitzen fremder Farben
   oder veraltete Farbe nach Rueckwechsel.

## T28 umgesetzt (2026-07-13, P12-Session): Seed-Verwaltung -- Gruppierung, Gruppenfarben, Selektions-Sync

### V-Schritt (Pflicht, vor der Umsetzung durchgefuehrt)

**Persistenz-Frage (Roadmap T28 vs. V70a-Fakt "Seeds/SeedRegion transient"):** verifiziert im
Code, KEIN Widerspruch, erwartete Aufteilung bestaetigt:

- `SeedRegion::groupId` (`SeedRegion.h:40`) ist bereits seit T24 ein transientes Feld im
  `SeedManager` (sessiongebunden, ueberlebt keinen .bin-Roundtrip -- Seeds werden nie
  gespeichert/geladen, V70a unveraendert gueltig).
- `SeededPlanePlugin::applyPlaneMetadata()` (`SeededPlanePlugin.cpp:1884-1922`) schreibt
  bereits seit T24 `kMetaGroupId` ("SeededPlane.GroupId") auf die ERGEBNIS-`ccPlane`-Entity
  -- das ist bereits genau die erwartete Aufteilung (Gruppen-ID auf dem Ergebnis
  persistent, Live-Seed-Gruppierung selbst transient). T28 musste also NUR noch die
  fehlende Gruppen-FARBE als analoge Metadaten-Ergaenzung nachziehen (kein neuer
  Mechanismus, kein Umbau) -- s. "Persistenz" unten. Kein STOPP noetig.

### Entscheidungen (D12/D13 aus Roadmap uebernommen, nicht neu aufgemacht)

- **D12 (12er-Palette + Custom-Picker):** neue CC-/Qt-freie Klasse `SeedGroupPalette`
  (`SeededPlanes/include/SeedGroupPalette.h` + `.../src/SeedGroupPalette.cpp`) -- 12 fest
  benannte, Okabe-Ito-artige (farbfehlsichtstauglich unterscheidbare) Basisfarben, deterministisch
  per `(groupId - 1) % 12` einer Default-Palettenfarbe zugeordnet (stabil ueber Undo/Redo, da
  reine Funktion von `groupId`, kein verstecktes Session-Zaehlwerk). Custom-Farbe pro Gruppe via
  `setCustomColor()`, mit Palette-Auswahl gegenseitig exklusiv (Zuweisen eines Paletteneintrags
  loescht eine vorherige Custom-Farbe). Bewusst KEIN `ccColor::Rgb`/`QString` in dieser Klasse
  (eigener `RgbColor`-POD-Typ) -- Architekturregel "Algorithmik/Datenhaltung CC-/Qt-frei", analog
  `PlaneFitter`/`RegionGrower`/`EvaluationEngine`, damit die Zuordnungslogik im
  `SeededPlanePluginTests`-Executable (nur `CCCoreLib`-Link) testbar ist.
- **D13 (Selected-State/BBox Stufe 1):** `ccSphere::setSelected(bool)` (geerbt von
  `ccDrawableObject`) auf der T26-Farb-Marker-Kugel -- `ccHObject::draw()` zeichnet die
  Bounding-Box automatisch, sobald `m_selected == true` (`ccHObject.cpp:847-851`,
  `context.bbDefaultCol`, `SELECTION_AA_BBOX`-Default), kein Custom-Zeichencode noetig. Kein
  Ring-Overlay/Helligkeit (bewusst Stufe 1, s. Roadmap D13-Notiz). Rueckrichtung 3D-Klick ->
  Tabellenzeile NICHT gebaut (Auftrag: nur Handoff-Notiz als Ausbaustufe, s. u.).

### Umsetzung (Datei:Zeile)

1. **Tabelle erweitert** (`SeededPlaneDialog.h/.cpp`): Spalte "Color" neu eingefuegt (Position 2,
   nach "Group") -- `kColumnCount` 6 -> 7 (`SeededPlaneDialog.cpp` anonymer Namespace,
   `kColumnSeedId..kColumnNormal`). Mehrfachauswahl aktiviert
   (`QAbstractItemView::ExtendedSelection`, vorher `SingleSelection`). Farb-Spalte zeigt fuer
   gruppierte Seeds eine `QComboBox` mit Swatch-Icon je Zeile (12 Paletteneintraege +
   "Custom..."), fuer ungruppierte Seeds ein einfaches "-" (keine Gruppe = keine zuweisbare
   Gruppenfarbe). `updateSeeds()` (Header + `.cpp`) bekam einen dritten Parameter
   `const SeedGroupPalette&`, damit die Tabelle die aktuelle Zuordnung anzeigen kann; behaelt die
   Zeilenauswahl ueber einen Rebuild hinweg (Seed-ID-basiert), damit ein Refit die
   D13-Markierung nicht kommentarlos aufhebt.
2. **Umgruppieren** (`SeededPlaneDialog::onAssignGroupClicked()` + neuer Button
   "Assign group..." neben "Remove Seed" im Seed-Tabellen-Bedarfsfenster): sammelt die
   Seed-IDs der aktuellen Mehrfachauswahl, `QInputDialog::getItem()` bietet bestehende
   Gruppen + "New group" an (bewusst kein Custom-Dialog -- P12 verlangt nur "bestehende
   oder neue Gruppe", kein bestimmtes Widget). Signal `assignGroupRequested(seedIds,
   targetGroupId)` -> `SeededPlanePlugin::assignSeedsToGroup()`
   (`SeededPlanePlugin.cpp`, neu): `pushUndoSnapshot()` zuerst (Snapshot-Muster wie jede
   andere Seed-Mutation), setzt `SeedRegion::groupId` fuer alle betroffenen Seeds, loest
   alte Gruppen mit nur noch einem Restmitglied wieder auf (identische Regel wie
   `removeSeed()`s T24-Handling), ruft dann `runFitForAllSeedsImpl(/*forceRefit=*/true)`
   -- die VORHANDENE Multi-Seed-Maschinerie berechnet jede betroffene Einheit (alte wie
   neue Gruppe) konsistent neu. Entity-Ersetzung laeuft ausschliesslich ueber
   `removeGroupPlaneResult()`/`removePlaneResult()` (unveraendert, B31-Signal
   `entityAboutToBeRemovedFromDB` bleibt intakt, da `runFitForAllSeedsImpl`/`fitSeedUnit`
   selbst nichts Neues an dieser Stelle einfuehrt). Undo stellt `SeedManager` wieder her
   (Gruppierung inklusive); die `SeedGroupPalette`-Zuordnung selbst ist NICHT Teil des
   Undo-Snapshots (nur `SeedManager` wird gesnapshotet, wie bisher) -- eine per Undo
   wieder aufgeloeste Gruppen-ID hinterlaesst hoechstens eine verwaiste, nie wieder
   referenzierte Palette-Zuordnung (harmlos, kein Speicherleck: `SeedGroupPalette` ist ein
   simple `std::map`).
3. **Gruppenfarben:** `SeedSphereColorMode` um `Group` erweitert
   (`SeedVisualizationManager.h:18-34`) -- ComboBox-Eintrag "Group colour" als dritte
   Zeile (`SeededPlaneDialog.cpp`, Reihenfolge = Enum-Reihenfolge, RMS/Uniform-Zeilen
   unangetastet). `SeedVisualizationManager::setSeedGroupColor(seedId, color)` (neu)
   cached die Gruppenfarbe pro Seed (`m_lastGroupColorBySeed`, paralleles Muster zu
   T27s `m_lastRmsColorBySeed`) und faerbt die Kugel NUR um, wenn der Group-Modus aktiv
   ist (T27/B34-Vorgabe: RMS-Refit im Group-Modus faerbt NICHT um, `applyColorModeToSphere()`
   liest im `Group`-Fall den Cache statt `rmsColor`). `SeededPlanePlugin::setGroupPaletteIndex()`/
   `setGroupCustomColor()` (neu) aktualisieren `m_seedGroupPalette` und stossen
   `applyGroupColorToMembers()` an (iteriert alle Seeds der Gruppe, ruft
   `setSeedGroupColor()`). B34-Live-Refit-Pfad (`RefitObserver`/`recolorMembers`-Closures in
   `fitSeedUnit()`/`restoreVisualsFromSeedState()`) bleibt unveraendert -- die dortigen Aufrufe
   gehen weiterhin an `setSeedColorMarker()` (RMS-Cache-Update), das unabhaengig vom aktiven
   Modus laeuft (Cache-Update-Pflicht aus P12 Punkt 3 erfuellt); nur die tatsaechliche
   Kugel-Einfaerbung haengt vom Modus ab (in `applyColorModeToSphere()` zentral entschieden).
4. **Selektions-Sync Tabelle->3D** (`SeededPlaneDialog::onSeedTableSelectionChanged()`, neu,
   ersetzt den alten `updateRemoveButtonState()`-Slot als `itemSelectionChanged`-Handler):
   sammelt alle ausgewaehlten Seed-IDs, emittiert `selectedSeedIdsChanged(seedIds)` ->
   `SeededPlanePlugin::setSelectedSeedIds()` (neu) setzt `ccSphere::setSelected(true)` fuer
   jede ausgewaehlte Seed-Kugel, `false` fuer alle anderen (Tabelle ist alleinige
   Quelle der Wahrheit, kein Konflikt mit einer 3D->Tabelle-Rueckrichtung, da diese nicht
   existiert). `SeedVisualizationManager::setSeedMarkerSelected()` (neu) kapselt den
   `isSelected()`-Vergleich + bedingten Redraw.
5. **Persistenz** (gemaess V-Schritt): `kMetaGroupColorR/G/B` (drei separate 0-255-Int-Keys,
   gleiche Konvention wie die bestehenden Normal-/Centroid-XYZ-Tripel, NICHT ein gepackter
   Wert, damit jeder Kanal einzeln im Properties-Panel "Meta data" sichtbar bleibt) neu in
   `applyPlaneMetadata()` (`SeededPlanePlugin.cpp:1908-1915`) -- NUR geschrieben, wenn
   `seed.groupId > 0` (eine ungruppierte Ebene hat keine sinnvolle Gruppenfarbe). Werte kommen
   aus `m_seedGroupPalette.colorForGroup(seed.groupId)` (aktueller effektiver Farbwert, ob
   Palette oder Custom, macht fuer die Persistenz keinen Unterschied). **Metadaten-Keys fuers
   X0-Schnittstellen-Dokument:** `SeededPlane.GroupId` (int, -1 = ungruppiert, bereits seit T24
   vorhanden), `SeededPlane.GroupColorR`/`GroupColorG`/`GroupColorB` (int 0-255, NUR vorhanden
   wenn GroupId > 0).
6. **Glossar/Englisch:** neuer Eintrag "Group" in `projectPlan.md` Glossar-Tabelle. Alle neuen
   UI-Strings englisch (`tr()`-Text: "Assign group...", "Group colour", "Custom...",
   "Choose Group Color", "Assign Group", "Assign %1 selected seed(s) to:", "New group").

### Neue Unit-Tests (`test_seed_group_palette.cpp`, CC-/Qt-frei)

8 neue Tests fuer `SeedGroupPalette`: deterministische/stabile Default-Zuordnung (auch ueber
mehrere Instanzen hinweg), Palettengroesse-Wraparound (Gruppe 13 = Gruppe 1s Default), alle 12
Paletteneintraege paarweise verschieden, Palette-Index-Override, Custom-Farbe-Override (inkl.
`hasCustomColor()`-Flag), Palette-Zuweisung loescht eine vorherige Custom-Farbe,
`forgetGroup()` stellt den deterministischen Default wieder her, `clear()` verwirft alle
Zuweisungen.

### Build-/Testnachweis (2026-07-13)

`cmake --build CloudCompare-build --config Release --parallel` fuer `qSemiAutoRecon` UND alle
drei Test-Targets einzeln gruen (kein Fehler, nur das vorbestehende, nicht durch diese Session
verursachte AutoMoc-Warning "Class SeededPlanePlugin implements ... ccStdPluginInterface but does
not list it in Q_INTERFACES" -- unveraendert seit vor dieser Session, harmlos, betrifft nur
`qobject_cast`-Nutzung auf `SeededPlanePlugin`, die nirgendwo im Code vorkommt). Test-Ergebnisse:

- `SeededPlanePluginTests.exe`: **22/22** (14 bestehende + 8 neue `SeedGroupPalette`-Tests).
- `qPlaneRelationsTests.exe`: **68/68** (unveraendert).
- `EvaluationEngineTests.exe`: **8/8** (unveraendert).

`cmake --install CloudCompare-build --config Release` erfolgreich (zweimal ausgefuehrt, nach
einem Include-Aufraeumschritt erneut). Stale-DLL-Check: `CloudCompare-install/CloudCompare/
plugins/` enthaelt genau EINE `qSemiAutoRecon.dll` (715264 Bytes, Zeitstempel identisch zur
frisch gebauten Build-DLL), kein `SeededPlanePlugin.dll`/`qPlaneRelations.dll`.

### Manuelle Pruefung (T28)

Vorher: installierte qCC-Instanz starten (`CloudCompare-install/CloudCompare/CloudCompare.exe`),
Punktwolke laden/selektieren, Plugin oeffnen, Reiter 1 ("Seeded Planes"), "Show seed table..."
oeffnen.

1. **Neue Tabellen-Spalten:** mehrere Seeds setzen (mind. 2 davon per Ctrl+Click zu einer
   Gruppe verbunden). Tabelle zeigt 7 Spalten: Seed ID, Group, Color, Number of Points, Fit
   Status, RMS Error, Normal. Gruppierte Zeilen zeigen in "Color" eine ComboBox mit farbigem
   Swatch-Icon; ungruppierte Zeilen zeigen "-". Fehlschlag: Spalte fehlt, oder ungruppierte
   Zeile zeigt faelschlich eine ComboBox.
2. **Assign group + Refit + Undo:** zwei bislang ungruppierte/verschiedene Seeds in der Tabelle
   per Ctrl-Klick markieren (Mehrfachauswahl) -> "Assign group..." -> im Dialog "New group"
   waehlen -> OK. ERWARTET: Status-/Konsolenmeldung "Assigned 2 seed(s) to group N", die
   betroffene(n) Flaeche(n) im 3D-Bereich fitten neu (eine gemeinsame Flaeche statt zwei
   einzelner, falls beide vorher gefittet waren), Tabelle zeigt beide Zeilen jetzt mit
   derselben Group-Nummer + demselben Farb-Swatch. "Undo" klicken -> vorherige Gruppierung
   (und Flaechenaufteilung) ist wiederhergestellt. FEHLSCHLAG: kein Refit, Undo stellt nicht
   den Vorzustand her, oder Konsole zeigt einen Fehler.
3. **Gruppenfarbe aendern + Group-Farbmodus:** bei einer gruppierten Zeile in der Color-Spalte
   einen anderen Palette-Eintrag waehlen -> Swatch in ALLEN Zeilen dieser Gruppe aktualisiert
   sich sofort. "Sphere color mode" auf "Group colour" umschalten (Dropdown im Hauptdialog) ->
   alle Kugeln dieser Gruppe zeigen sofort die gewaehlte Gruppenfarbe; ungruppierte Seeds
   zeigen Weiss (kein Cache-Eintrag). Zurueck auf "Fit quality (RMS)" -> Kugeln zeigen wieder
   RMS-Gruen/Gelb/Rot wie vor dem Umschalten (T27-Pruefpunkt bleibt erfuellt). "Custom..."
   waehlen -> Farbdialog oeffnet, Farbe waehlen -> Swatch + (im Group-Modus) Kugeln uebernehmen
   die exakte gewaehlte Farbe. FEHLSCHLAG: Kugeln faerben sich im Group-Modus waehrend eines
   Refits um (duerfen sie nicht, nur RMS-/Uniform-Modi reagieren auf Refits), oder RMS-Modus
   zeigt nach dem Zurueckschalten eine falsche/veraltete Farbe.
4. **Tabellen-Mehrfachauswahl -> BBox-Highlight:** mehrere Zeilen per Ctrl-Klick auswaehlen ->
   die zugehoerigen Farb-Marker-Kugeln im 3D-Bereich zeigen eine Bounding-Box-Umrandung
   (CC-Standard-Selected-State). Auswahl aufheben (Klick ins Leere der Tabelle oder Strg-Klick
   erneut auf die Zeile) -> Umrandung verschwindet. FEHLSCHLAG: keine Umrandung erscheint, oder
   sie bleibt nach Abwahl bestehen.
5. **Keep Results -> Persistenz-Roundtrip:** eine gruppierte Flaeche fitten (Farbe ungleich
   Default-Palette-Index 0 waehlen, damit ein Unterschied sichtbar ist), "Keep Results", Projekt
   als .bin speichern, qCC neu starten, .bin laden. Ergebnis-Ebene (`ccPlane`) im DB-Tree
   auswaehlen -> Properties-Panel "Meta data" zeigt `SeededPlane.GroupId` (> 0) UND
   `SeededPlane.GroupColorR`/`GroupColorG`/`GroupColorB` mit den erwarteten 0-255-Werten.
   FEHLSCHLAG: GroupColor-Keys fehlen nach dem Roundtrip, oder Werte weichen von der vor dem
   Speichern gewaehlten Farbe ab.
6. **Regressions-Smoke Reiter 1:** Capture Seed, Fit, Remove Seed, Tab-Wechsel waehrend aktiver
   Geste (Geste bricht sauber ab) -- alles unveraendert zum Vor-T28-Stand. Space-Guard im
   Seed-Tabellen-Fenster (U1-Pruefpunkt) weiterhin intakt: Tabelle fokussieren, Leertaste ->
   kein Capture-Toggle.

### Ausbaustufen (nicht umgesetzt, bewusst -- P12-Vorgabe "kein Scope-Creep")

- **Rueckrichtung 3D-Klick -> Tabellenzeile:** Roadmap nennt sie als "billige Ausbaustufe" fuer
  D13, P12 verlangt explizit, sie NICHT zu bauen. Kandidat fuer eine spaetere Session: Klick auf
  eine Farb-Marker-Kugel im 3D-Bereich waehlt die zugehoerige Tabellenzeile aus (umgekehrte
  Signalrichtung von `setSelectedSeedIds()`).
- **Ring-Overlay/Helligkeits-Highlight statt BBox (D13 Ausbaustufe):** Roadmap nennt es
  ausdruecklich als spaetere Option, falls die BBox-Loesung sich als zu unauffaellig erweist.
- **Seed-Move/Brush-Features:** dokumentierte Backlog-TODOs (`SeededPlanePlugin.cpp:559-560`),
  von P12 explizit als Nicht-Scope benannt.

## B34 (2026-07-13, erledigt): Seed-Kugel-RMS-Farbe aktualisiert jetzt bei jedem Refit

**Hypothesenpruefung (P13):** H1 (T27-Cache-Regression) vs. H2 (Vor-T27-Luecke), NICHT
ausgecheckt, nur per `git show`/`git log` verifiziert.

- `git show c5d47623` (T27) zeigt: der Commit fuegte nur `SeedSphereColorMode`,
  `setColorMode()`/`applyColorModeToSphere()` und den RMS-Farb-Cache
  `m_lastRmsColorBySeed` hinzu. Die einzige inhaltliche Aenderung in
  `setSeedColorMarker()` (`SeedVisualizationManager.cpp:85-120`) war das Ersetzen von
  `sphere->setTempColor(color, true)` durch `applyColorModeToSphere(sphere, color)` --
  **die Aufrufkette/Aufrufhaeufigkeit von `setSeedColorMarker()` selbst blieb
  unveraendert** (kein Diff in `SeededPlanePlugin.cpp` an den beiden Aufrufstellen, nur
  eine neue Signal/Slot-Verdrahtung `sphereColorModeChanged -> setSphereColorMode` fuer
  den neuen Modus-Umschalter).
- Die tatsaechliche Aufrufkette (unveraendert seit T26, Commit `18f95322`, Nachweis per
  Commit-Message "Hooks in fitSeedUnit() UND restoreVisualsFromSeedState()"): T26 hookt
  ausschliesslich diese zwei Stellen, JEWEILS NACH dem kompletten `RegionGrower::grow()`-
  Aufruf:
  - `SeededPlanePlugin::fitSeedUnit()` (Fit / "Update Fits" / "Refit All", ueber
    `runFitForAllSeedsImpl()`) -- Farb-Update-Block vor dem Fix bei
    `SeededPlanePlugin.cpp:1109-1118` (alte Zeilennummern vor dieser Session).
  - `SeededPlanePlugin::restoreVisualsFromSeedState()` (Undo-Rebuild-Pfad) -- Farb-Update-
    Block vor dem Fix bei `SeededPlanePlugin.cpp:1541-1550` (alte Zeilennummern).
  - `RegionGrower::grow()` (`RegionGrower.cpp`) selbst lief seit T9 (Punkt-Kadenz
    `refitEveryNPoints`) bzw. T25 (Ring-Kadenz/Adaptive Refit) vollstaendig SYNCHRON und
    OHNE jede Rueckmeldung waehrend des Laufs -- nur `RegionGrowingResult` (das FINALE
    `FittedPlane`) floss zurueck. Innerhalb einer einzigen `grow()`-Ausfuehrung konnten
    dutzende interne Refits stattfinden (Punkt-Kadenz alle `refitEveryNPoints` Punkte,
    Ring-Kadenz pro BFS-Generation), aber KEINER davon konnte die Kugel einfaerben, weil
    kein Aufrufer bis zum Return von `grow()` ueberhaupt eine Zwischen-RMS sehen konnte.
  - Der Dwell-/Hover-Pfad (`performDwellAnalysis()`, `SeededPlanePlugin.cpp:688-713`) ruft
    `setSeedColorMarker()` korrekt NIE auf (nur `showDwellAnalysis()`-UI-Text) -- die
    Anforderung "kein Farb-Update im Hover-Pfad" war schon vor dieser Session erfuellt und
    ist es weiterhin.
- **Befund: H2 bestaetigt, H1 widerlegt.** Die Luecke ("Kugel faerbt sich nur einmal pro
  Fit-Aktion, nie waehrend/zwischen den internen Refits einer einzigen Wachstumsphase")
  existierte bereits seit T26 (2026-07-10) und wurde durch T27 (2026-07-13, Farbmodus-
  Umschalter) weder eingefuehrt noch veraendert -- T27 aenderte ausschliesslich WIE
  `setSeedColorMarker()` intern faerbt (Cache + Modus-Switch), nicht WANN es aufgerufen
  wird. Einordnung: T26-Vervollstaendigung, keine Regression.

**Fix (Minimalaenderung gemaess P13, kein Geometrie-Neuaufbau, `setTempColor()` bleibt der
einzige Farbmechanismus):**

- `RegionGrower::RefitObserver` (neuer `std::function<void(const FittedPlane&)>`-Typalias,
  `RegionGrower.h:81-89`) als optionaler letzter Parameter von `grow()` (Default `{}`,
  daher quellkompatibel zu allen elf bestehenden Aufrufstellen in
  `test_region_grower.cpp`). `RegionGrower` bleibt CC-/Qt-frei (AGENTS.md-Architekturregel)
  -- der Observer ist ein reiner `std::function`, keine Qt-Signale.
- Aufruf des Observers an ALLEN internen Refit-Punkten in `RegionGrower.cpp`:
  - Punkt-Kadenz (`refitEveryNPoints`, nicht-adaptiv): `RegionGrower.cpp:277-297`
    (`onRefit(currentPlane)` direkt nach dem erfolgreichen Refit).
  - Ring-Kadenz (T25 Adaptive Refit), sowohl bei akzeptiertem Ring-Refit als auch beim
    Seed-Offset-Rollback (die zurueckgerollte, weiterhin gueltige `currentPlane` wird
    durchgereicht): `RegionGrower.cpp:305-357`.
- `SeededPlanePlugin::fitSeedUnit()` (`SeededPlanePlugin.cpp:1056-1084`) baut vor dem
  `grow()`-Aufruf eine Closure `recolorMembers`, die bei jedem Callback-Aufruf exakt denselben
  Code wie der bisherige Post-`grow()`-Block ausfuehrt: `rmsFeedbackColor()` aus der
  uebergebenen Zwischen-`FittedPlane` + der bereits vor `grow()` feststehenden effektiven
  Max. Normal Distance berechnen, dann `setSeedVisualizationManager.setSeedColorMarker()`
  fuer jedes Gruppenmitglied aufrufen (Cache-Update UND Neufaerbung in einem Aufruf, da
  `setSeedColorMarker()` das intern schon so macht, s. `SeedVisualizationManager.cpp:92-95`
  + `112`). `grow()` wird mit dieser Closure als sechstem Argument aufgerufen
  (`SeededPlanePlugin.cpp:1084`).
- `SeededPlanePlugin::restoreVisualsFromSeedState()` (`SeededPlanePlugin.cpp:1546-1567`,
  Undo-Rebuild-Pfad) erhaelt denselben Callback-Aufbau (eigene `recolorMembers`-Closure,
  da eigener `grow()`-Aufruf/eigener Parametersatz).
- Uniform-Modus unveraendert: `setSeedColorMarker()` cached die RMS-Farbe IMMER (Zeile
  `SeedVisualizationManager.cpp:95`, modusunabhaengig) und faerbt die Kugel nur dann
  tatsaechlich mit dieser Farbe ein, wenn `applyColorModeToSphere()` im `RmsQuality`-Zweig
  ist (`SeedVisualizationManager.cpp:236-239`) -- im `Uniform`-Zweig bleibt die Kugel
  weiss (`SeedVisualizationManager.cpp:231-235`), der Cache wird aber trotzdem
  aktualisiert. Ein Rueckwechsel auf RMS zeigt daher die AKTUELLE Farbe (T27-Pruefpunkt 3
  bleibt erfuellt), auch wenn waehrend Uniform mehrfach nachgefaerbt wurde.
- Performance: der Callback feuert ausschliesslich an echten Refit-Kadenz-Punkten
  INNERHALB eines Fit-/Refit-/Undo-Laufs (typisch alle `refitEveryNPoints` Punkte bzw. pro
  BFS-Ring) -- niemals pro Hover-/Mausbewegungs-Event (der Dwell-/Hover-Pfad ruft `grow()`
  gar nicht auf).

**Neue Unit-Tests** (`test_region_grower.cpp`, CC-/Qt-frei testbar, wie von P13
vorgeschlagen):
- `RegionGrower_RefitObserver_FiresOnPointCountCadence` -- Observer feuert bei der
  Punkt-Kadenz mind. einmal, jede beobachtete Zwischen-`FittedPlane` ist gueltig.
- `RegionGrower_RefitObserver_FiresOnAdaptiveRefitRingCadenceIncludingRollback` --
  Observer feuert bei der Ring-Kadenz (Basis: Test 9s Bent-Strip-Szenario mit demselben
  engen `maxSeedOffset`, das dort bereits einen Rollback ausloest), auch im
  Rollback-Fall bleibt die beobachtete Ebene gueltig.

**Build/Test/Install (2026-07-13):** `cmake --build ... --parallel` gruen (keine
Fehler/Warnungen aus dem geaenderten Code). `SeededPlanePluginTests.exe`: **14/14**
(12 bestehende + 2 neue). `qPlaneRelationsTests.exe`: 68/68. `EvaluationEngineTests.exe`:
8/8. `cmake --install` erfolgreich. Stale-DLL-Check: nur
`CloudCompare-install/CloudCompare/plugins/qSemiAutoRecon.dll` vorhanden (frisch
installiert), keine `SeededPlanePlugin.dll`/`qPlaneRelations.dll` im Install-Verzeichnis.

### Manuelle Pruefung (B34)

1. **Continuous Capture auf unebener Region:** Seed Capturing starten, Region Growing
   aktivieren, Seed auf einer leicht unebenen/rauschbehafteten Flaeche setzen und "Update
   Fits" bzw. den automatischen Wachstumslauf beobachten. ERWARTET: Die Kugelfarbe wechselt
   sichtbar zwischen gruen/gelb/rot, waehrend die Region waechst/neu gefittet wird (nicht
   erst nach Abschluss). FEHLSCHLAG waere: Kugel bleibt die gesamte Zeit in einer einzigen
   Farbe, obwohl sich der RMS sichtbar aendern muesste (z. B. bei wachsender Ausdehnung
   ueber eine leicht gekruemmte Flaeche).
2. **"Update Fits" nach Parameteraenderung:** Mehrere Seeds/Gruppen anlegen, Region-Growing-
   Parameter aendern (z. B. Max Normal Distance), "Update Fits" klicken. ERWARTET: Alle
   betroffenen Kugeln aktualisieren ihre Farbe passend zum neuen RMS. FEHLSCHLAG waere:
   eine oder mehrere Kugeln behalten die alte Farbe trotz geaendertem Fit-Ergebnis.
3. **T27-Regression ausschliessen:** Waehrend aktiver Capture/Refit-Kadenz auf "Sphere
   color mode" -> "Uniform" umschalten. ERWARTET: alle Kugeln sofort einheitlich weiss,
   bleiben WEISS auch waehrend weiterer Capture-/Refit-Aktionen (kein Aufblitzen der
   RMS-Farbe zwischendurch). Danach zurueck auf "Fit quality (RMS)": Kugeln zeigen sofort
   die AKTUELLE (nicht eine veraltete) RMS-Farbe. FEHLSCHLAG waere: Kugeln faerben sich
   waehrend Uniform kurzzeitig doch in RMS-Farben ein, oder der Rueckwechsel zeigt eine
   veraltete Farbe.
4. **Kein spuerbarer Lag beim Capturing auf grosser Wolke:** Auf einer grossen/dichten
   Punktwolke (mehrere 100k Punkte) einen Seed mit aktivem Region Growing setzen und
   waehrend des Hover-Vorschau-Pfads (Maus bewegen, BEVOR geklickt wird) die
   Fluessigkeit der Kugel-/Radius-Vorschau pruefen. ERWARTET: keine zusaetzliche
   Traegheit gegenueber dem Vor-Fix-Verhalten (der Farb-Callback haengt ausschliesslich
   an `grow()`-Aufrufen aus Fit/Refit/Undo, niemals am Hover-/Dwell-Pfad). FEHLSCHLAG waere:
   spuerbarer neuer Lag beim reinen Mausbewegen waehrend Capture.

## Vorheriger Stand (2026-07-12, kombinierte manuelle Abnahme + Roadmap-Planung)

**Johannes hat die kombinierte Abnahme (Bloecke A-F aus `acceptanceChecklist-2026-07-11.md`,
deckt M1-P1-P4, M2-P1-P4 und M3-P1-P2 ab) durchgefuehrt. Ergebnis: A, B, D, F bestanden;
C und E mit Befunden (unten). Die drei offenen Abnahmelisten gelten damit als abgearbeitet;
Gesamturteil des Nutzers: "Insgesamt super Ergebnis!".**

Neue Befunde/Tasks aus der Abnahme (B-Nummern setzen die FROZEN-qPlaneRelations-Zaehlung
fort, dort war B29 der letzte):

- **B30 (aus E):** Tab-Wechsel bei aktivem Seed Capture beendet den Modus korrekt, zeigt
  aber KEINE Statuszeile "Seed capture stopped (switched tab)." (das TrimRelations-Pendant
  funktioniert). Verdacht (Code-Analyse 2026-07-12): `SeededPlanePlugin::
  abortActiveGestureForTabSwitch()` (`SeededPlanePlugin.cpp:191`) setzt die Meldung VOR
  `stopSeedCapture()`, dessen abschliessendes `refreshDialog()` (`SeededPlanePlugin.cpp:376`)
  sie wieder ueberschreibt -- `qPlaneRelations::abortActiveGestureForTabSwitch()`
  (`qPlaneRelations.cpp:911`) macht es bewusst in der umgekehrten, korrekten Reihenfolge.
  -> Fix-Task, Prompt P01. **ERLEDIGT 2026-07-12 (P01-Session), Diagnose korrigiert --
  s. Abschnitt "B30 erledigt" unten.**
- **B31 (aus E):** Ein Undo in Reiter 1 (waehrend/nach Seed Capture) hat eine Flaeche
  entfernt und die letzte Trimmung aus Reiter 2 rueckgaengig gemacht (kein Absturz).
  **ANALYSIERT + UMGESETZT 2026-07-12 (P02-Session; Option 1 nach Freigabe der
  Planungsebene) -- s. Abschnitte "B31: Cross-Tab-Undo-Analyse" und "B31 umgesetzt" unten.**
  Bestaetigt war: `SeededPlanePlugin::clearPlaneResults()` (aufgerufen aus
  `undo()`/`clearSeeds()`/`removeSeed()`) entfernte Ergebnis-Entities OHNE
  `qPlaneRelations::purgeEntityFromTrackedState()`, mit echtem Use-after-free-Risiko
  (nicht nur kosmetisch). Ctrl+Z-Shortcut-Leck-Hypothese widerlegt (Code-Verifikation).
  Fix: Signal `entityAboutToBeRemovedFromDB` + Wrapper-Weiterleitung an den Purge.
- **B32 (aus C):** Eckpunkt-Marker erscheinen wieder auf bereits entfernten
  (Schnitt-)Linien, die die Ebene schneiden; Auto-Schnittkantenlinien stehen ueber die
  Flaechen hinaus. **Nutzerentscheidung:** Die Auto-Schnittlinien gehoeren komplett raus --
  die Umrandung der verschnittenen Facets leistet dasselbe und ist offensichtlich weniger
  fehleranfaellig. -> Design-/Fix-Task R18, Prompt P04 (mit Impact-V-Schritt: DXF/CSV,
  Kantenpflege R11m, Undo). **V-SCHRITT DURCHGEFUEHRT 2026-07-12 (P04-Session), STOPP-Bedingung
  ERFUELLT (DXF-Export konsumiert die Auto-Entities) -- Befund + Wurzelursache + Optionen im
  Abschnitt "R18 (P04) V-Schritt" unten. Option (a) am 2026-07-12 freigegeben und am
  2026-07-13 UMGESETZT -- s. Abschnitt "R18 umgesetzt (Option a)" unten.**
- **R17 (aus D, UX):** Facets/getrimmte Flaechen sollen im DB-Tree ZUGEKLAPPT erscheinen --
  die untergeordneten Elemente (Kontur/Mesh-Kinder) sind fuer den Nutzer nie
  auswahlrelevant. Kandidat: `ccMainAppInterface::addToDB()`s `autoExpandDBTree`-Parameter.
  -> UX-Task, Prompt P03.

## B30 erledigt (2026-07-12, P01-Session)

**Diagnose-Korrektur:** Die urspruengliche Reihenfolge-Hypothese aus P01/dem B30-Eintrag oben
("Meldung wird VOR `stopSeedCapture()` gesetzt und von dessen `refreshDialog()` ueberschrieben")
ist durch Code-Analyse WIDERLEGT: `SeededPlaneDialog::setIdleStatusMessage()`
(`SeededPlaneDialog.cpp:244-251`) puffert die Meldung in `m_idleStatusMessage` (der
startsWith-Guard laesst das Label waehrend aktiver Capture bewusst unangetastet), und
`stopSeedCapture()` -> `refreshDialog()` -> `setCaptureMode(false)`
(`SeededPlaneDialog.cpp:236-242`) schreibt genau diesen gepufferten Text ins Label. Die
Statuszeile wird also korrekt gesetzt -- die bestehende Reihenfolge war NICHT der Bug.

**Tatsaechliche Ursache:** Das `m_statusLabel` liegt im Reiter-1-Widget; nach dem Tab-Wechsel
ist diese Tab-Seite unsichtbar. Die Meldung steht zwar in der Statuszeile, aber der Nutzer
schaut in dem Moment auf Reiter 2/3 und kann sie nicht sehen. Das TrimRelations-Pendant
(`qPlaneRelations::abortActiveGestureForTabSwitch()`, `qPlaneRelations.cpp:911-932`) loggt
deshalb bewusst ZUSAETZLICH in die CC-Konsole (`logToConsole()`) -- daher war dessen Meldung
in der Abnahme sichtbar, die von Reiter 1 nicht.

**Fix (Minimalfix, Spiegelung des TrimRelations-Praezedenzfalls):**
`SeededPlanePlugin::abortActiveGestureForTabSwitch()`
(`SeededPlanes/src/SeededPlanePlugin.cpp:191-213`) behaelt die bestehende
`setIdleStatusMessage()`-Logik (damit die Meldung beim Rueckwechsel auf Reiter 1 in der
Statuszeile steht) und loggt die Meldung zusaetzlich per
`ccLog::Print("[SeededPlanePlugin] ...")` in die CC-Konsole. Keine Aenderung an
`refreshDialog()`/der Statuszeilen-Mechanik.

**P01-Auftrag Punkt 3 (weitere `stopSeedCapture()`-Aufrufer mit eigener Meldung, nur
dokumentieren):** Kein weiterer Aufrufer setzt eine eigene Statuszeilen-Meldung um
`stopSeedCapture()` herum -- `handleEscape()` (:392), `finalizeAndClose()` (:406),
`setActiveCloud()` (:234), `toggleSeedCapture()` (:282), `aboutToClose`-Lambda (:339),
`clearSeeds()` (:1183) und `undo()` (:1363) rufen es ohne begleitendes
`setIdleStatusMessage()` auf. Die drei `setIdleStatusMessage()`-Aufrufe an anderer Stelle
(:522, :814, :872) stehen nicht in Verbindung mit `stopSeedCapture()`. Vom
Ueberschreib-Muster ist (nach der widerlegten Hypothese ohnehin) niemand betroffen; das
"unsichtbare Tab-Seite"-Problem betrifft konstruktionsbedingt nur den Tab-Wechsel-Pfad.

**Build-Nachweis (2026-07-12):** `cmake --build ... --config Release --parallel` gruen,
`SeededPlanePluginTests.exe` 12/12 gruen, `qPlaneRelationsTests.exe` 58/58 gruen,
`cmake --install` erfolgreich (nur `qSemiAutoRecon.dll` im Install-Plugins-Verzeichnis,
keine stale Alt-DLLs).

### Manuelle Pruefung (B30)

1. Wolke laden, Reiter 1 ("Seeded Planes"), Seed Capture starten (Button oder Space).
2. Auf Reiter 2 oder 3 wechseln.
3. Erwartet: CC-Konsole zeigt `[SeededPlanePlugin] Seed capture stopped (switched tab).`;
   Capture ist beendet; GL-Fenster dreht normal.
4. Zurueck auf Reiter 1 wechseln. Erwartet: Statuszeile im Reiter-1-Dialogbereich zeigt
   "Seed capture stopped (switched tab).".
5. Gegenprobe: ESC waehrend Capture -> bisheriges Verhalten unveraendert (keine
   Tab-Wechsel-Meldung, weder Konsole noch Statuszeile; Capture endet).
6. Fehlschlag-Kriterien: keine Konsolen-Zeile bei Schritt 3 ODER leere/alte Statuszeile bei
   Schritt 4 ODER Tab-Wechsel-Meldung im ESC-Pfad (Schritt 5).

## B31: Cross-Tab-Undo-Analyse (2026-07-12, P02-Session) -- STOPP vor Design-Entscheidung

**Ergebnis der Code-Verifikation: H1 bestaetigt, H2 widerlegt.**

**H2 (Ctrl+Z-Shortcut-Leck) widerlegt:**
- `SeededPlaneDialog` hat KEINEN Ctrl+Z-`QShortcut` -- nur `Qt::Key_Space`
  (`SeededPlaneDialog.cpp:56`, `m_captureToggleShortcut`) und den Undo-BUTTON
  (`SeededPlaneDialog.cpp:212`). Stand der urspruenglichen Verdachtsformulierung damit
  verifiziert.
- `PlaneRelationsDialog::onUndoShortcutActivated()` (`PlaneRelationsDialog.cpp:348-365`)
  hat bereits einen korrekten `isVisible()`-Guard.
- Beide `PlaneRelationsDialog`/`SeededPlaneDialog` sind als `QDialog(parent, Qt::Tool)`
  konstruiert, werden aber NIE top-level `show()`n -- `qSemiAutoReconPlugin::doAction()`
  (`qSemiAutoReconPlugin.cpp:94-106`) haengt sie stattdessen per
  `QTabWidget::insertTab()` in die aeussere `SemiAutoReconDialog` ein
  (`SemiAutoReconDialog.cpp:73`, `:94`). Kein Aufruf von `setParent()`/`setWindowFlags()`/
  `exec()`/`open()` auf den eingebetteten Dialogen irgendwo im Plugin-Code (grep-verifiziert)
  -- ihre `Qt::Tool`-Flags werden beim `insertTab()`-Reparenting verworfen, `isVisible()`
  folgt danach den normalen Tab-Seiten-Regeln (nicht-aktive Tab-Seite = `false`, auch vor dem
  ersten `show()` der aeusseren Dialoghuelle). Kein Fenster, in dem der Guard umgangen wird.
  Die Undo-Buttons/Shortcuts von Reiter 1 und Reiter 2 sind zudem physisch getrennte Qt-Objekte
  mit getrennter Signal-Verdrahtung (`SeededPlaneDialog::undoRequested` ->
  `SeededPlanePlugin::undo`, `PlaneRelationsDialog::undoRequested` ->
  `qPlaneRelations::onUndoRequested`, `SeededPlanePlugin.cpp:230` bzw.
  `qPlaneRelations.cpp:884`) -- keine Kreuzverbindung moeglich.

**H1 (struktureller Merge-Effekt) bestaetigt, mit einer Korrektur der im Prompt vermuteten
Ablauf-Reihenfolge:**
- `SeededPlanePlugin::clearPlaneResults()` (`SeededPlanePlugin.cpp:1213-1223`) ruft
  unbedingt `m_app->removeFromDB(m_planeResultsRoot, true)` (autoDelete) auf jedes NICHT
  gekeepte SeededPlane-Ergebnis (`ccPlane`) -- ohne jemals
  `qPlaneRelations::purgeEntityFromTrackedState()` zu durchlaufen. Aufgerufen aus:
  `undo()` -> `restoreVisualsFromSeedState()` -> `clearPlaneResults()`
  (`SeededPlanePlugin.cpp:1381-1385`), direkt aus `clearSeeds()` (:1197) sowie indirekt aus
  `removeSeed()` ueber `removePlaneResult()`/`removeGroupPlaneResult()` (:1225-1263, dort
  einzelne Kind-Entities statt des ganzen Root, gleiches Problem).
- **Wichtig: Der Effekt tritt GERADE OHNE "Keep Results" auf, nicht danach.** Nach
  `keepResults()` (:1329-1350) wird `m_planeResultsRoot` auf `nullptr` gesetzt und die
  Kind-Map geleert -- ein spaeteres `undo()`/`clearSeeds()` hat dann gar keinen eigenen Root
  mehr zu loeschen und kann das gekeepte Ergebnis nicht mehr treffen. Der tatsaechliche Repro-
  Ablauf ist daher:
  1. Reiter 1: Seed setzen, Fit (erzeugt `ccPlane` unter `m_planeResultsRoot`,
     `SeededPlanePlugin.cpp:1522-1535`) -- OHNE "Keep Results" zu druecken.
  2. Reiter 2: dieselbe `ccPlane` als Pick&Trim-Quelle verwenden. Da es ein `ccPlane` ist
     (kein `CC_TYPES::FACET` mit `TrimSourceUniqueID`), nimmt `supersedeSource()`
     (`qPlaneRelations.cpp:1215-1277`) den "Original"-Zweig: die Flaeche wird nur versteckt
     (`setVisible(false)` + Metadata `PlaneRelations.Superseded=true`), NIE geloescht --
     bleibt als lebendes DB-Objekt unter `m_planeResultsRoot` haengen. Der neue Trim-Facet
     traegt sie in seiner `PlaneRelations.TrimSourceChain`-Lineage.
  3. Zurueck zu Reiter 1, Undo (oder Clear Seeds). `clearPlaneResults()` loescht
     `m_planeResultsRoot` samt der jetzt versteckten, aber weiterhin lebenden `ccPlane` --
     physisch aus der DB entfernt, OHNE `purgeEntityFromTrackedState()`. Der Trim-Facet aus
     Reiter 2 verliert seine Quelle; dem Nutzer erscheint das wie "eine Flaeche entfernt und
     die Trimmung rueckgaengig gemacht".
- **Risiko ist NICHT auf den UI-Effekt begrenzt:** `purgeEntityFromTrackedState()`
  (`qPlaneRelations.cpp:1864ff`) raeumt genau die rohzeiger-/UID-gestuetzten Zustaende auf,
  die diesen Loeschpfad umgeht -- `m_anchorEntity`/`m_hasAnchor` (aktive Pick&Trim-Geste),
  `m_cornerAnchors` (Close-Corner-Slots), `m_hiddenPlanesPreviousVisibility`/
  `m_hiddenCloudsPreviousVisibility`, Selektion/Highlight. Ohne den Purge bleiben diese auf
  eine per `removeFromDB(..., true)` bereits `delete`te Adresse zeigen -- dieselbe
  Fehlerklasse Use-after-free wie B20/B27 (AGENTS.md "Delete-/Lifetime-Fakt"), nicht nur ein
  kosmetischer Cross-Tab-Effekt. Dass die Abnahme "kein Absturz" berichtete, ist reines
  Zufalls-/Timing-Ergebnis (kein aktiver Anchor zum Zeitpunkt des Tests), kein Beleg gegen
  das Risiko.
- **Zusatz-Check (P02 Punkt 4):** `clearSeeds()` und `removeSeed()`/
  `removeGroupPlaneResult()` haben identisch das Problem -- alle drei Pfade loeschen
  SeededPlane-`ccPlane`-Ergebnis-Entities aus der DB, ohne `qPlaneRelations` je zu
  benachrichtigen.

**Warum kein rein lokaler Fix in `SeededPlanePlugin::undo()` (P02-Ausnahme greift nicht):**
Der Bug ist kein fehlerhafter lokaler Snapshot/Restore-Zustand (der Undo-Stack tut exakt,
was er soll: den eigenen `SeedManager`-Zustand wiederherstellen); das Problem ist
struktureller Natur -- `SeededPlanePlugin` hat schlicht keine Kenntnis von
`qPlaneRelations`' getrackten Rohzeigern/Metadaten und kann daher nicht selbst entscheiden,
ob eine seiner Entities anderswo in Gebrauch ist. Das erfordert die im Prompt skizzierte
neue, kleine Querverbindung -- eine Design-Entscheidung, kein lokaler Bugfix.

**STOPP-Punkt gemaess P02. Optionen:**

1. **Wrapper-Weiterleitung (Kandidat aus P02):** `qSemiAutoReconPlugin` reicht jede
   Entity-Entfernung, die `SeededPlanePlugin` durchfuehrt (`clearPlaneResults()`,
   `removePlaneResult()`, `removeGroupPlaneResult()`), an
   `m_planeRelations->purgeEntityFromTrackedState()` weiter, BEVOR die eigentliche
   `removeFromDB()` erfolgt. Erfordert: (a) ein neues Signal/einen Callback von
   `SeededPlanePlugin` Richtung Wrapper vor jedem Entity-Entfernen (z. B.
   `entityAboutToBeRemoved(unsigned uid, ccHObject* entity)`), (b) `qPlaneRelations::
   purgeEntityFromTrackedState()` von `private`/aktuellem Zugriffslevel auf einen vom
   Wrapper aufrufbaren Level (bereits so genutzt, `qSemiAutoReconPlugin` kennt
   `m_planeRelations` schon als Objekt). Kopplung bleibt auf den Wrapper beschraenkt, beide
   Controller bleiben direkt voneinander entkoppelt -- entspricht der bestehenden
   Architekturregel (AGENTS.md "Kopplung nur im Wrapper"). Sauberste Loesung, aber echter
   Implementierungsaufwand (neuer Signalpfad, Testabdeckung fuer beide Richtungen).
2. **SeededPlane-Undo loescht gekeepte/fremdgenutzte Ergebnisse gar nicht mehr:** Anstatt
   Entities zu loeschen, die potenziell anderswo referenziert sind, koennte
   `SeededPlanePlugin` grundsaetzlich nur noch verstecken/entkoppeln statt zu loeschen (oder
   Loeschung nur zulassen, wenn kein `PlaneRelations.Superseded`-Metadatum gesetzt ist --
   womit `SeededPlanePlugin` uebrigens indirekt doch von `qPlaneRelations`-Metadaten-
   Konventionen wissen muesste, also auch keine echte Entkopplung). Vermeidet das
   Use-after-free-Risiko strukturell, aendert aber sichtbares Verhalten (Undo/Clear Seeds
   raeumt dann nicht mehr vollstaendig auf -- verwaiste, versteckte Flaechen sammeln sich in
   der DB an, bis der Nutzer sie manuell entfernt).
3. **Dokumentierte Einschraenkung ohne Codefix:** Nutzer-Workflow-Regel dokumentieren
   ("Keep Results druecken, BEVOR eine Flaeche in Reiter 2 verwendet wird") und im UI/Handoff
   festhalten. Kein Code-Risiko behoben (Use-after-free-Potenzial bleibt live liegen), nur
   das haeufigste Ausloese-Szenario entschaerft, sofern Nutzer die Regel befolgen.

**Empfehlung:** Option 1 (Wrapper-Weiterleitung). Sie behebt sowohl den kosmetischen
Cross-Tab-Effekt als auch das zugrunde liegende Use-after-free-Risiko, ohne die beiden
Controller direkt zu koppeln (entspricht der bestehenden Wrapper-Architektur). Option 2 loest
das Speichersicherheitsproblem zwar auch, verschiebt aber eine neue Art von Aufraeum-Schuld
(verwaiste DB-Eintraege) ins Produkt; Option 3 behebt das eigentliche Risiko gar nicht.

## B31 umgesetzt (2026-07-12, nach Freigabe durch die Planungsebene)

**Entscheidung: Option 1 (Planungsebene 2026-07-12).** Begruendung der Planungsebene: Sie
erzwingt nur die BESTEHENDE Invariante ("purgeEntityFromTrackedState() vor jeder
plugin-initiierten Entity-Entfernung") auf Ebene des fusionierten Plugins, haelt beide
Controller voneinander entkoppelt (Kopplung ausschliesslich im Wrapper, der ohnehin beide
besitzt) und aendert kein Nutzerverhalten. Option 2 haette den Reiter-1-Undo eingeschraenkt,
Option 3 ein bekanntes UAF-Risiko offen gelassen.

**Umsetzung:**
- **Signal (Sender, bleibt qPlaneRelations-unwissend):**
  `SeededPlanePlugin::entityAboutToBeRemovedFromDB(ccHObject*)`
  (`SeededPlanes/include/SeededPlanePlugin.h:75`, signals-Abschnitt mit Doku-Kommentar).
  Emittiert unmittelbar VOR jedem plugin-initiierten `removeFromDB()`:
  `clearPlaneResults()` (`SeededPlanePlugin.cpp:1219`, ganzer Results-Root),
  `removePlaneResult()` (`:1239`, einzelnes Seed-Ergebnis),
  `removeGroupPlaneResult()` (`:1261`, Gruppen-Ergebnis).
- **Wahl der Rekursionsseite: Empfaenger.** Beim Teilbaum (`m_planeResultsRoot`) wird nur der
  Wurzelknoten emittiert; der Wrapper-Slot rekursiert selbst ueber alle Nachfahren. Gruende
  (im Signal-Doku-Kommentar festgehalten): (a) die drei Emit-Stellen bleiben Einzeiler statt
  Schleifen-Duplikate, (b) `purgeEntityFromTrackedState()` ist zwar fuer Anchor-/
  Hide-Buchfuehrung bereits descendant-aware (`isSelfOrDescendantOf`), die
  Selektions-Bereinigung (`entity->isSelected()`) aber nur entity-genau -- der Empfaenger
  muss also ohnehin je Knoten purgen.
- **Wrapper (einziger Kopplungsort):** `qSemiAutoReconPlugin::onSeededPlaneEntityAboutToBeRemoved()`
  (`include/qSemiAutoReconPlugin.h:63`, `src/qSemiAutoReconPlugin.cpp:150-167`) ruft
  `m_planeRelations->purgeEntityFromTrackedState(uid, node)` fuer die Entity und rekursiv
  jeden Nachfahren auf (Purge entfernt nie Kinder, Iteration waehrend Rekursion daher
  sicher). Verbunden im Wrapper-Konstruktor (`qSemiAutoReconPlugin.cpp:23-27`; beide
  Controller existieren dort, und das Signal kann vor `setMainAppInterface()` ohnehin nicht
  feuern -- jede Emit-Stelle setzt `m_app` voraus).
- **Sichtbarkeit:** `qPlaneRelations::purgeEntityFromTrackedState()` +
  `TrackedStatePurgeResult` von private auf public verschoben
  (`TrimRelations/include/qPlaneRelations.h:501-520`, minimal-invasive
  `public:`/`private:`-Klammer an Ort und Stelle, mit B31-Kommentar: einziger sanktionierter
  externer Aufrufer ist der Wrapper; qPlaneRelations bleibt quellenagnostisch, Purge auf
  unbekannte Entities ist ein No-Op).
- **Marker-Entities** (ccSphere/cc2DLabel via `SeedVisualizationManager`) bewusst NICHT
  geroutet: nie planar-pickbar, kein Cross-Tab-Konsument kann Zustand auf ihnen halten
  (im Signal-Doku-Kommentar dokumentiert).
- **Keine Symmetrie-Erweiterung noetig** (TrimRelations -> SeededPlane): Reiter 1 trackt
  keine fremden Entities -- `m_planeEntitiesBySeed`/`ByGroup`/`m_planeResultsRoot` halten
  ausschliesslich selbst erzeugte Objekte, die Reiter 2 nie loescht (`supersedeSource()`
  loescht nur eigene Trim-Facets, Originale werden nur versteckt).
- **Inventur-Gegenpruefung:** Alle Loeschpfade (`undo()` via
  `restoreVisualsFromSeedState()` :1392, `clearSeeds()` :1197, `removeSeed()` :1297/:1327 via
  `removeGroupPlaneResult()`/`removePlaneResult()`, `setActiveCloud()` :256,
  `finalizeAndClose()` :439, Re-Fit-Ersatz in `fitSeedUnit()` :1111/:1115) laufen
  ausschliesslich ueber die drei instrumentierten Methoden; kein weiteres
  `removeFromDB` in `SeededPlanePlugin.cpp`.

**Build-Nachweis (2026-07-12, nach Umsetzung):** `cmake --build ... --config Release
--parallel` gruen (nur die zwei vorbestehenden AutoMoc-Q_INTERFACES-Warnings, by design seit
M1), `SeededPlanePluginTests.exe` 12/12 gruen, `qPlaneRelationsTests.exe` 58/58 gruen,
`cmake --install` erfolgreich, Stale-DLL-Check ok (nur `qSemiAutoRecon.dll` frisch 20:06 +
`QCORE_IO_PLUGIN.dll` im Install-Plugins-Verzeichnis).

### Manuelle Pruefung (B31)

1. **Kern-Repro (ohne Keep Results):** Reiter 1: Wolke laden, Seed setzen, Fit -- OHNE
   "Keep Results". Reiter 2: diese Ebene + zweite Flaeche trimmen (Pick & Trim). Zurueck zu
   Reiter 1: Undo (Button) bzw. alternativ Clear Seeds.
   Erwartet: Reiter-2-Trim-Facet und Supersession-Zustand unberuehrt; KEIN Crash bei der
   naechsten Reiter-2-Aktion (Pick & Trim oder Ctrl+Z-Undo). Hinweis: Die Quell-`ccPlane`
   verschwindet dabei weiterhin aus der DB (sie gehoert Reiter 1 und war nicht gekeept --
   beabsichtigtes Reiter-1-Verhalten); entscheidend ist, dass Reiter 2 davon sauber
   entkoppelt bleibt.
2. **Gegenprobe MIT Keep Results:** Wie 1., aber vor dem Reiter-2-Trim "Keep Results"
   druecken. Erwartet: Verhalten wie bisher -- Reiter-1-Undo/Clear Seeds ruehrt die gekeepte
   Flaeche und die Reiter-2-Ergebnisse gar nicht an.
3. **Regressions-Smoke Reiter 1:** Seed setzen, fitten, Remove Seed (Tabellen-Button), Undo
   -- alles funktioniert unveraendert (Marker/Ergebnis-Ebenen erscheinen/verschwinden wie
   vor dem Fix).
4. **Gegenprobe aus M2-P3:** Ctrl+Z bei aktivem Reiter 1/3 -> keine Wirkung auf
   Reiter-2-Zustand (war schon vor dem Fix korrekt, s. H2-Widerlegung -- Regressionscheck).
5. **Fehlschlag-Kriterien:** Reiter-2-Trim-Facet verschwindet/Supersession aufgehoben nach
   reinem Reiter-1-Undo/Clear-Seeds (Schritt 1); Crash/Assert bei nachfolgender
   Reiter-2-Aktion; ODER neues Fehlverhalten in Schritt 2/3 (Regression durch die
   Signal-Weiterleitung).

**Roadmap:** `docs/Roadmap.md` (von Johannes, 2026-07-11) definiert Serien S/X/G/Z/K und
Phasen. Planungsstand 2026-07-12: Sonnet-5-Umsetzungsprompts in `docs/prompts/` (P01-P09,
Reihenfolge/Abhaengigkeiten in `docs/prompts/README.md`). Nicht promptbar mangels
Repo-Spec bzw. offener D-Entscheidungen: R16 (keine Spec im Repo!), S1/S2 (brauchen
R13-SolidWorks-Empirie), T28 (D12/D13 offen), X/G/K-Serien (eigene Plugins, D-Fragen).
E1-NaN-Entscheidung ist gefallen (volle Neuberechnung je Lauf, s. Roadmap Phase 1.5) und
wird mit P08 im projectPlan verankert.

## R17 umgesetzt (2026-07-12, P03-Session): Facets im DB-Tree zugeklappt einfuegen

**Auftrag:** `docs/prompts/P03-r17-dbtree-collapse.md`. Neu erzeugte Trim-Facets/
Corner-Ergebnisse erschienen im DB-Tree aufgeklappt (Kontur-Polyline + Polygon-Mesh als
sichtbare Kind-Knoten), obwohl diese Kinder fuer den Nutzer nie auswahlrelevant sind.

**Inventur aller `addToDB()`-Aufrufe fuer Facet-artige/Ergebnis-Entities in TrimRelations**
(`qPlaneRelations.cpp`, einziger direkter `m_app->addToDB()`-Aufruf war in
`attachResultsRoot()`, alle anderen Erzeugungsstellen rufen diese zentrale Methode auf):

| Aufrufstelle (vor der Aenderung) | Objekt-Typ | Facet-Komposit? |
|---|---|---|
| `createTrimmedFacetEntity()` -- `qPlaneRelations.cpp:1193` | `ccFacet` (Pick&Trim/Close Corner) | JA |
| `restoreDeletedFacet()` -- `qPlaneRelations.cpp:1354` (jetzt :1356) | `ccFacet` (Undo/Redo-Restore) | JA |
| `restoreDeletedEdge()` -- `qPlaneRelations.cpp:1637` | `ccPolyline` (Kontaktkante) | NEIN |
| `findOrCreateInteractiveGroup()` -- `qPlaneRelations.cpp:1749` | Ergebnis-Gruppe (Container) | NEIN |
| `computeAndBuildResults()` -- `qPlaneRelations.cpp:2967` | Results-Root "Plane Relations" (neu) | NEIN |
| Close Corner -- `qPlaneRelations.cpp:4184` | Results-Root "Plane Relations" (neu) | NEIN |
| Pick & Trim -- `qPlaneRelations.cpp:4614` | Results-Root "Plane Relations" (neu) | NEIN |

Reiter 1 (`ccPlane`-Ergebnisse, `SeededPlanePlugin.cpp`) geprueft: `ccPlane` hat keine
Kind-Entities (kein Komposit) -- nicht betroffen, laut Auftrag nicht angefasst.

**API-Recherche:** `ccMainAppInterface::addToDB()` (`ccMainAppInterface.h:103-107`) hat
`autoExpandDBTree` als 2. bool-Parameter (Default `true`). Implementierung
`MainWindow::addToDB()` (`qCC/mainwindow.cpp:10479`) reicht ihn unveraendert an
`ccDBRoot::addElement(obj, autoExpandDBTree)` durch (`qCC/db_tree/ccDBRoot.cpp:375`).
Dort der entscheidende Befund: bei `autoExpand=false` wird NUR `insertNodeIndex`
(= Index des bereits existierenden PARENT-Knotens) expandiert (Zeile 429), NIE der Index
des neuen Objekts selbst (das waere nur im `autoExpand=true`-Zweig der Fall, Zeile 423-425).
Ein neu eingefuegter Knoten bleibt in Qt's `QTreeView` ohne expliziten `expand()`-Aufruf
kollabiert -- `autoExpandDBTree=false` reicht also aus, KEIN Collapse-API auf `ccDBRoot`
noetig, KEIN STOPP. Ausserdem kein spaeterer Tree-Refresh im Plugin gefunden, der erneut
aufklappen wuerde (`refreshResultsView()`/`redrawAll()` betreffen nur die 3D-Ansicht, nicht
den DB-Tree).

**Aenderung:** `attachResultsRoot(ccHObject* root, ccHObject* parent, bool autoExpand = true)`
(`qPlaneRelations.h:553`, `qPlaneRelations.cpp:1695`) um Parameter erweitert, reicht ihn an
`m_app->addToDB(root, false, autoExpand)` durch. Default `true` erhaelt das bisherige
Verhalten fuer Ergebnis-Gruppen/Kanten (Tabellenzeilen 3-7 oben, unveraendert). Nur die
beiden Facet-Erzeugungsstellen rufen jetzt mit `false` auf:
- `qPlaneRelations.cpp:1195` (`createTrimmedFacetEntity()`, Pick & Trim + Close Corner)
- `qPlaneRelations.cpp:1358` (`restoreDeletedFacet()`, Undo/Redo-Restore)

Scope bewusst eng gehalten: Corner-Punktwolken (`createCornerEntity()`) und Kontaktkanten
(`createEdgeEntity()`) werden nicht direkt per `addToDB()` eingefuegt, sondern per
`root->addChild()` in einen bereits in der DB befindlichen Ergebnis-Root gehaengt (kein
eigener DB-Tree-Expand-Effekt, sie sind zudem keine Komposite) -- daher unangetastet.

**Build/Test/Install:** `cmake --build ... --parallel` gruen (keine Compiler-Fehler/
-Warnungen). `SeededPlanePluginTests.exe` 12/12, `qPlaneRelationsTests.exe` (unter
`TrimRelations/tests/Release/`) 58/58. `cmake --install ...` erfolgreich, Stale-DLL-Check:
nur `CloudCompare-install/CloudCompare/plugins/qSemiAutoRecon.dll` vorhanden (frisch,
Zeitstempel nach Install), keine alte `SeededPlanePlugin.dll`/`qPlaneRelations.dll`.

### Manuelle Pruefung (R17)

1. Reiter 2 (Trim & Relations): zwei Flaechen auswaehlen, Pick & Trim ausfuehren -> das neue
   "... (trimmed)"-Facet erscheint im DB-Tree ZUGEKLAPPT (Kontur-Polyline/Polygon-Mesh-Kinder
   erst nach manuellem Klick auf den Aufklapp-Pfeil sichtbar). Fehlschlag: Facet erscheint
   bereits mit sichtbaren Kindern.
2. Ctrl+Z (Undo) auf den Trim, dann Ctrl+Shift+Z (Redo, sofern gebunden) bzw. erneutes Trimmen
   nach Undo -> das wiederhergestellte/neu erzeugte Facet ist ebenfalls zugeklappt.
   Fehlschlag: nach Undo/Redo aufgeklappt.
3. Close Corner mit drei Flaechen ausfuehren -> alle drei neuen Trim-Facets zugeklappt.
   Fehlschlag: eines oder mehrere aufgeklappt.
4. Gegenprobe: manuelles Aufklappen eines Facet-Knotens im Tree funktioniert weiterhin
   (Klick auf Pfeil zeigt Kontur/Mesh); Sichtbarkeit/Highlight des Facets in der 3D-Ansicht
   unveraendert (Komposit-Kinder werden bei Sichtbarkeits-Toggle weiterhin beruecksichtigt --
   das aendert nur die Tree-DARSTELLUNG, keine Sichtbarkeits-/Auswahllogik). Fehlschlag:
   Facet laesst sich nicht mehr aufklappen, ODER Sichtbarkeits-/Highlight-Verhalten hat sich
   veraendert.
5. Regressions-Smoke: "Compute Relations" bzw. "Update Corners" ausfuehren -> der
   Ergebnis-Root ("Plane Relations") und die Interactive-Gruppe verhalten sich UNVERAENDERT
   (weiterhin wie vor diesem Fix aufgeklappt/expandiert, da deren `attachResultsRoot()`-Aufrufe
   den Default `autoExpand=true` behalten). Fehlschlag: Ergebnis-Root/Gruppen erscheinen jetzt
   ebenfalls zugeklappt (waere ein Scope-Fehler dieser Aenderung).

## Vorheriger Stand (2026-07-11, M3)

**M3 Teile 1-3 implementiert, je eigener Commit (Strings/Kommentare/Aufraeumen strikt
getrennt, wie im Auftrag verlangt). Teil 4 (Umbenennungen) zurueckgestellt -- kein
Maintainer-Feedback vorlag. Build gruen, SeededPlanePluginTests 12/12 und
qPlaneRelationsTests 58/58 gruen, `cmake --install` erfolgreich (keine stale DLL diesmal --
nur die aktuelle `qSemiAutoRecon.dll` im Install-Plugins-Verzeichnis gefunden). Details siehe
"M3 Teil 3" unten sowie die Commits selbst. Manuelle qCC-Abnahme P1-P2 (M3) offen (siehe
unten), zusaetzlich zu den weiterhin offenen M1/M2-P1-P4-Listen.**

## Vorheriger Stand (2026-07-10, M2)

**M1 implementiert: Build gruen, SeededPlanePluginTests.exe 12/12 gruen, cmake --install
erfolgreich, altes SeededPlanePlugin nicht mehr im Build/Install-Verzeichnis. Manuelle qCC-
Abnahme P1-P4 (M1) weiterhin offen (siehe unten, unveraendert seit M1).**

**M2 implementiert (direkt im Anschluss, ohne M1-P1-P4-Rueckmeldung -- explizite
Johannes-Entscheidung "trotzdem weitermachen", s. Eintrag unten "2026-07-10 Update"): qPlaneRelations
komplett nach `TrimRelations/` umgezogen (git mv), Tab-Wechsel-Guard fuer beide
Interaktionsmechanismen (V61, s. u.) implementiert, altes `qPlaneRelations`-Plugin aus dem
Build entfernt. Build gruen, SeededPlanePluginTests.exe 12/12 UND qPlaneRelationsTests.exe
58/58 gruen, `cmake --install` erfolgreich (inkl. Bereinigung einer stale `qPlaneRelations.dll`
aus einer frueheren Install-Session -- derselbe Stolperstein wie M1 mit `SeededPlanePlugin.dll`,
jetzt zusaetzlich in AGENTS.md als wiederkehrendes Muster festgehalten). Manuelle qCC-Abnahme
P1-P4 (M2) offen (siehe unten).**

## V60-Machbarkeitsnachweis (vor jeder Umsetzung, wie im Auftrag verlangt)

### V60a — Dialog-Basisklassen, Interaktionsregistrierung, Shortcuts

- **Basisklasse:** Beide bestehenden Dialoge sind `QDialog(parent, Qt::Tool)` -- IDENTISCH,
  keine `ccOverlayDialog`-Nutzung irgendwo (`SeededPlaneDialog.cpp:29`,
  `PlaneRelationsDialog.cpp:75`). Kein Restriktivitaets-Unterschied zu entscheiden; die neue
  `SemiAutoReconDialog` uebernimmt dasselbe Muster.
- **Interaktionsregistrierung: STRUKTURELL VERSCHIEDEN** (wichtigster V60a-Befund):
  - `SeededPlanePlugin` verbindet sich DIREKT mit `ccGLWindowSignalEmitter`-Signalen
    (`leftButtonClicked`, `mouseMoved`) und setzt `setInteractionMode()`-Flags
    (`INTERACT_SIG_LB_CLICKED | INTERACT_SIG_MOUSE_MOVED | INTERACT_SIG_BUTTON_RELEASED`) manuell
    -- eigene Klick-vs-Drag-Diskriminierung (`SeededPlanePlugin.cpp:313-320`).
  - `qPlaneRelations` nutzt ausschliesslich `ccPickingHub::addListener()`
    (`POINT_OR_TRIANGLE_PICKING`, exklusiv) + `onItemPicked()`-Callback
    (`qPlaneRelations.cpp:3027`, `AGENTS.md`-Fakt).
  - Beide Mechanismen sind zeitlich exklusiv (immer nur EIN Modus/Plugin aktiv) und beruehren
    sich nicht -- kein Konflikt, solange (wie in M1) nur EIN Mechanismus gleichzeitig lebt. Wird
    relevant, sobald M2 (qPlaneRelations) in dieselbe Dialoghuelle einzieht: dann muss der
    Tab-Wechsel-Guard (siehe unten) BEIDE Mechanismen kennen, nicht nur den von SeededPlane.
  - Beide installieren ihren ESC-Ladder-`eventFilter()` auf `m_escapeFilterWidget` (dem GL-
    Widget), unabhaengig vom Registrierungsmechanismus -- unveraendertes Muster, funktioniert
    identisch weiter.
- **Shortcuts:** SeededPlane hat Space (`QShortcut(Qt::ApplicationShortcut)`, Guard gegen
  fokussierte Eingabe-Widgets + `isVisible()`); qPlaneRelations hat Ctrl+Z/Ctrl+Y (dito,
  Space-Shortcut seit R12a ersatzlos entfernt). Keine Ueberschneidung. In M1 ist qPlaneRelations
  gar nicht Teil dieser Dialoghuelle -- kein Shortcut-Konflikt moeglich.

### V60b — Reparenting vs. Neuaufbau: REPARENTING IST MACHBAR (kein Stopp)

`SeededPlaneDialog` baut seinen kompletten Inhalt in seinem eigenen Konstruktor auf
(`QVBoxLayout* mainLayout = new QVBoxLayout(this); ...`), ist selbst aber weiterhin ein
gewoehnlicher `QDialog`. Qt-Widget-Reparenting (`QTabWidget::insertTab()`/`addTab()`) aendert NUR
die Elternbeziehung im Widget-Baum -- interne `connect()`-Aufrufe im Konstruktor (Signal/Slot)
sind davon vollstaendig unberuehrt, da Qt-Verbindungen unabhaengig von der Widget-Hierarchie-
Position sind. Reparenting **bricht die Signal-/Slot-Struktur nicht**.

Zwei tatsaechliche Anpassungspunkte (kein Neuaufbau, aber neue Glue-Code-Stellen):

1. **`closeEvent()`/`dialogClosed()`-Kette:** `SeededPlaneDialog::closeEvent()` (emittiert
   `dialogClosed()`, verbunden mit `SeededPlanePlugin::finalizeAndClose()`) feuert nur, wenn der
   Dialog selbst `close()` aufgerufen bekommt bzw. als Top-Level-Fenster vom OS geschlossen wird.
   Eingebettet als Tab-Seite bekommt er nie mehr ein eigenes OS-Close-Event. Loesung (M1
   umgesetzt): `SemiAutoReconDialog::closeEvent()` emittiert `aboutToClose()`, der Wrapper
   (`qSemiAutoReconPlugin::onDialogAboutToClose()`) ruft darauf explizit
   `seededPlaneDialogWidget->close()` auf -- `QWidget::close()` funktioniert auch auf
   nicht-Top-Level-Widgets und loest `closeEvent()` weiterhin normal aus. Die bestehende, bereits
   validierte `dialogClosed()`-Kette bleibt dadurch UNVERAENDERT und wird nur von einer neuen
   Stelle aus getriggert.
2. **Tab-Wechsel-Konzept existiert nicht:** `SeededPlaneDialog`/`SeededPlanePlugin` kannten vorher
   keinen "aktiver Tab"-Zustand. Neu (M1): `SemiAutoReconDialog::leavingSeededPlanesTab()`-Signal
   (aus `QTabWidget::currentChanged()` abgeleitet) -> `qSemiAutoReconPlugin::
   onLeavingSeededPlanesTab()` -> neue, kleine `SeededPlanePlugin::
   abortActiveGestureForTabSwitch()`-Methode (No-Op wenn keine Capture laeuft, sonst
   `stopSeedCapture()` -- bewusst NICHT `handleEscape()` wiederverwendet, weil dessen "Stage 2"
   bei keiner aktiven Geste den Dialog SCHLIESSEN wuerde, was ein Tab-Wechsel niemals soll).
3. **Space-Guard "nur bei aktivem Tab 1" kam GRATIS:** `SeededPlaneDialog::
   onSpaceShortcutActivated()`s bestehender allererster Guard ist `if (!isVisible()) return;`.
   `QTabWidget` nutzt intern einen `QStackedWidget`, der nur die aktuell gewaehlte Tab-Seite
   sichtbar schaltet (Standard-Qt-Verhalten, `show()`/`hide()` je Seitenwechsel) -- `isVisible()`
   auf dem eingebetteten Widget ist daher automatisch `false`, wenn Tab 1 nicht aktiv ist, ganz
   ohne neuen Code. P2 der Pruefliste unten testet genau das.

**Fazit V60b: kein Stopp.** Reparenting + drei kleine, klar abgegrenzte Glue-Code-Stellen (~40
Zeilen insgesamt), keine strukturelle Neuimplementierung von `SeededPlaneDialog` noetig.

### V60c — Zwei gleichzeitig geladene Plugins mit identischem Code

Bei einem hypothetischen Parallelbetrieb (altes `SeededPlanePlugin.dll` + neues
`qSemiAutoRecon.dll`, beide mit identischem `SeededPlanePlugin`-Klasseninhalt kompiliert) waere
das konkrete Risiko NICHT eine rohe DLL-Symbol-Kollision (Windows-DLLs haben eigene, isolierte
Symboltabellen fuer nicht explizit exportierte Klassenmethoden) -- das eigentliche Risiko liegt
auf der **Qt-Plugin-Registrierungsebene**: `Q_PLUGIN_METADATA(IID "...")` erzeugt pro DLL GENAU
EINEN Plugin-Einstiegspunkt (`qt_plugin_query_metadata`), den `QPluginLoader::instance()`
zurueckgibt. Zwei `Q_PLUGIN_METADATA`-tragende Klassen IN DERSELBEN DLL sind ein Bau-/
Registrierungskonflikt (bestaetigt beim ersten Build-Versuch dieser Session, siehe unten -- dort
war es zwar ein anderer, aber verwandter CMake-Konflikt: `target_link_libraries`-Signaturmischung
beim `dxflib`-Link in R13 zeigte dasselbe Muster "zwei Deklarationsstile auf demselben Target
vertragen sich nicht"). Selbst als zwei SEPARATE DLLs waeren gleiche `IID`-Strings oder gleiche
registrierte `ccPluginInterface`-Klassennamen fuer CCs Plugin-Manager mehrdeutig. Der Auftrag
umgeht das Risiko bereits durch Konstruktion (`SeededPlanePlugin` wird EINMAL verschoben, aus dem
alten Build entfernt, nie dupliziert) -- kein Live-Test noetig, das Scaffold macht die Frage
gegenstandslos.

**Konkret in M1 umgesetzt:** `SeededPlanePlugin` (die verschobene Klasse) hat `Q_INTERFACES`/
`Q_PLUGIN_METADATA` verloren (nicht mehr eigenstaendig registriert) -- nur `qSemiAutoReconPlugin`
traegt jetzt `Q_PLUGIN_METADATA` fuer diese DLL.

## M1 Umsetzung

### Namens-Isolation

- CMake: EIN Options-/Projektname `qSemiAutoRecon` (`plugins/core/Standard/qSemiAutoRecon/
  CMakeLists.txt`, Option `PLUGIN_STANDARD_QSEMI_AUTO_RECON`).
- Code: EIN `#define QSAR_PLUGIN_NAME "qSemiAutoRecon"` (`include/qSemiAutoReconPlugin.h`),
  genutzt fuer die `Q_PLUGIN_METADATA`-IID und den Ressourcenpfad-String -- keine weiteren
  Namens-Hardcodings im Code.
- Zwei statische Ressourcendateien (`info.json`, `qSemiAutoRecon.qrc`) folgen der Konvention
  JEDES anderen Plugins in diesem Repo (nicht templated/`configure_file()`) -- bei einer
  Umbenennung muessen diese beiden kleinen Dateien mit-editiert werden, das ist kein exaktes
  Zwei-Zeilen-Diff mehr, aber ein klar begrenzter, offensichtlicher Vier-Stellen-Satz (CMake-Zeile
  + `#define` + zwei Ressourcendateien). Bewusste, dokumentierte Abweichung vom woertlichen
  "Zwei-Zeilen-Diff"-Wortlaut des Auftrags -- Templating der JSON/QRC-Dateien haette eine
  repo-untypische Build-Mechanik eingefuehrt (Regel 3: keine Umbauten bei der Gelegenheit).

### Datei-Umzug (git mv, Historie erhalten)

`plugins/core/Standard/SeededPlanePlugin/{include,src,tests}/*` ->
`plugins/core/Standard/qSemiAutoRecon/SeededPlanes/{include,src,tests}/*` -- Verzeichnisstruktur
1:1 gespiegelt (nicht abgeflacht), damit KEIN relativer `#include "../include/X.h"`-Pfad
irgendeiner verschobenen Datei angefasst werden musste. Klassennamen unveraendert (`PlaneFitter`,
`RegionGrower`, `SeedManager`, `SeedRegion`, `SeedVisualizationManager`,
`SeedColorFeedbackManager`, `SeededPlaneDialog`, `SeededPlanePlugin`, `DwellWarning`,
`FittedPlane`) -- Umbenennungen sind Batch-3-Territorium.

Der alte, bereits vor diesem Batch tote Top-Level-Rest (`SeededPlanePlugin/SeededPlanePlugin.h`
-- UTF-16-kodierte ExamplePlugin-Aera-Leiche, referenziert nicht mehr existente Klassen wie
`SeededPlaneController`, war von KEINEM CMakeLists mehr eingebunden) wurde NICHT mitverschoben,
sondern zusammen mit dem alten `CMakeLists.txt`/`.qrc`/`info.json` entfernt (`git rm`) -- der
volle Vor-Merge-Stand bleibt ueber den Tag `pre-merge-r12-stable` erhalten, ein halb-leeres
Verzeichnis auf dem neuen Branch waere nur Verwirrung ohne Nutzen gewesen.

### Neue Wrapper-Klassen

- **`qSemiAutoReconPlugin`** (`include/src/qSemiAutoReconPlugin.*`): die EINE registrierte
  `ccStdPluginInterface` fuer diese DLL. Besitzt intern eine `SeededPlanePlugin`-Instanz (nicht
  mehr eigenstaendig registriert, s. V60c) und die `SemiAutoReconDialog`. Leitet
  `setMainAppInterface()` explizit an `m_seededPlanes` weiter (CCs Plugin-Loader ruft das sonst
  nur auf der registrierten Klasse auf -- ohne diese Weiterleitung haette `SeededPlanePlugin`
  nie ein `m_app` bekommen, kritischer Befund waehrend der Implementierung, s. u.).
- **`SemiAutoReconDialog`** (`include/src/SemiAutoReconDialog.*`): generischer
  `QTabWidget`-Container, bewusst UNWISSEND ueber `SeededPlanePlugin`-Spezifika (die bleiben beim
  Wrapper) -- Tab 2/3 (M2/M3) koennen spaeter angedockt werden, ohne diese Klasse anzufassen.
  Englische Platzhaltertexte fuer Tab 2/3 (Spec-Punkt 6).
- **`SeededPlanePlugin`-Anpassungen** (minimal, s. V60b): `doAction()` -> `activateForEmbedding()`
  (gibt das Dialog-Widget zurueck statt es top-level zu zeigen), neue
  `abortActiveGestureForTabSwitch()`, `Q_INTERFACES`/`Q_PLUGIN_METADATA` entfernt,
  Ressourcenpfad-String im Konstruktor auf die neue `qSemiAutoRecon`-Ressource korrigiert
  (`:/CC/plugin/SeededPlanePlugin/info.json` existierte nicht mehr). `getActions()`/`m_action`
  bleiben als vestigiales, aber weiterhin kompilierendes Override stehen (Batch-3-Aufraeumung).

### CMake

- `plugins/core/Standard/CMakeLists.txt`: `add_subdirectory( SeededPlanePlugin )` ersetzt durch
  `add_subdirectory( qSemiAutoRecon )`. `qPlaneRelations`-Zeile unveraendert.
- `qSemiAutoRecon/CMakeLists.txt`: `AddPlugin()` + `add_subdirectory` fuer `include/`, `src/`
  (neuer Wrapper-Code) UND `SeededPlanes/include/`, `SeededPlanes/src/` (verschobener Code, alle
  vier ins selbe Target). Eigene Test-Option `PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS` ->
  `SeededPlanes/tests/` (Executable-Name bewusst unveraendert `SeededPlanePluginTests`, dieselbe
  Nicht-Umbenennungs-Regel wie fuer C++-Klassen).
- **Build-Stolperstein (gefunden, gefixt):** `target_link_libraries(${PROJECT_NAME} PRIVATE
  dxflib)`-artiger Fehler wiederholte sich NICHT hier, aber ein analoger Stil-Konflikt trat beim
  ersten `qSemiAutoRecon`-Linken nicht auf, weil `AddPlugin()` seine eigene
  `target_link_libraries(${PLUGIN_TARGET} CCCoreLib CCPluginAPI CCPluginStub)` (Plain-Signatur,
  `plugins/cmake/Plugins.cmake`) bereits VOR jedem eigenen `target_link_libraries`-Aufruf dieses
  Plugins laeuft -- da `qSemiAutoRecon` selbst keinen weiteren `target_link_libraries`-Aufruf
  braucht (nutzt nur das ohnehin ueber `QCC_DB_LIB`/`CCPluginAPI` transitiv verfuegbare Qt),
  entfaellt dieses Risiko hier vollstaendig.
- **Tatsaechlicher Build-Stolperstein:** `QMainWindow*` (aus `m_app->getMainWindow()`) liess sich
  nicht implizit in `QWidget*` konvertieren, weil `<QMainWindow>` nirgends inkludiert war (nur
  vorwaertsdeklariert) -- der Compiler kannte die Vererbungsbeziehung nicht. Fix: `#include
  <QMainWindow>` in `qSemiAutoReconPlugin.cpp` ergaenzt.

### Build-/Install-Nachweis dieser Session

`cmake -S . -B CloudCompare-build -DPLUGIN_STANDARD_QSEMI_AUTO_RECON=ON
-DPLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS=ON -DPLUGIN_STANDARD_SEEDED_PLANE=OFF
-DPLUGIN_STANDARD_SEEDED_PLANE_TESTS=OFF` -- Configure bestaetigt `PLUGIN_STANDARD_SEEDED_PLANE`
als "nicht mehr referenzierte Variable" (Beleg: alte Option existiert nicht mehr im Build).
`cmake --build ... --target qSemiAutoRecon` gruen (nach dem `QMainWindow`-Fix). `cmake --build
... --target SeededPlanePluginTests` gruen, Testlauf **12/12 gruen** (Engine-Code unveraendert,
wie erwartet -- reiner Dateiumzug). Voller `cmake --build ... --parallel` gruen. Laufende
`CloudCompare.exe`-Instanz war keine vorhanden. `cmake --install ... --config Release`
erfolgreich; `qSemiAutoRecon.dll` frisch im Install-Verzeichnis. **Stolperstein:** eine STALE
`SeededPlanePlugin.dll` aus einer fruehren Install-Session lag noch im Install-Verzeichnis
(`cmake --install` raeumt keine aus dem Build entfernten Alt-Targets weg) -- manuell geloescht,
sonst haette CC sie weiterhin geladen und P3 waere von vornherein gescheitert.

### Bekannter Stolperstein: Testexecutable-DLL-Kopie

`SeededPlanePluginTests.exe` fand `CCCoreLib.dll`/`Qt6Core.dll`/`Qt6Concurrent.dll` nach dem
Umzug zunaechst nicht (Exit `STATUS_DLL_NOT_FOUND`) -- der automatische Post-Build-Kopierschritt
fuer Laufzeit-DLLs neben das Test-Executable lief beim isolierten `--target
SeededPlanePluginTests`-Build offenbar nicht (oder erst bei einem spaeteren vollen Build). Fuer
diese Session manuell aus dem alten (noch vorhandenen) Build-Verzeichnis nachkopiert, um den
Testlauf zu verifizieren. Kein Code-/CMake-Fix noetig vermutet (voller `--parallel`-Build lief
im Anschluss fehlerfrei durch) -- falls das Problem bei einer kuenftigen Session erneut auftritt,
zuerst mit einem kompletten `cmake --build ... --parallel` statt Einzel-Target-Build gegenpruefen,
bevor ein CMake-Fix gesucht wird.

## Offene manuelle qCC-Abnahme M1 (P1-P4)

Vorher: installierte qCC-Instanz mit diesem Stand starten (frisch installiert diese Session,
inkl. Bereinigung der stale `SeededPlanePlugin.dll`).

1. **P1 (KRITISCHSTER PUNKT):** Reiter 1 = vollstaendiger SeededPlane-Regressionstest: Seed
   setzen, Continuous Capture, STRG+Klick-Gruppe, Refit-Kadenz, Seed-Offset-Rollback,
   Space-Toggle, ESC-Leiter, T26-Kugelfarbe -- Verhalten identisch zum Vor-Merge-Stand (Tag
   `pre-merge-r12-stable` als Vergleichsbasis, falls ein altes Build noch verfuegbar ist).
2. **P2:** Space bei aktivem Reiter 2/3 -> KEINE Wirkung (siehe V60b: sollte durch
   `isVisible()`-Verhalten des `QStackedWidget` automatisch funktionieren -- expliziter Test
   trotzdem noetig, reine Codeanalyse reicht hier nicht).
3. **P3:** Altes SeededPlane-Plugin erscheint nicht mehr im Plugin-Menue; `qPlaneRelations` (alt,
   unveraendert) funktioniert unveraendert.
4. **P4:** Tab-Wechsel waehrend aktiver Seed-Geste -> Geste wird sauber abgebrochen
   (Statuszeile: "Seed capture stopped (switched tab).", englisch per M1-Sprachregel), kein
   haengender Interaktionsmodus (GL-Fenster reagiert danach wieder normal auf Kamera-Drehung
   etc.).

Bei Befund: Minimalrepro + betroffene Stelle (`qSemiAutoReconPlugin.cpp`/
`SemiAutoReconDialog.cpp`/die drei neuen `SeededPlanePlugin`-Methoden) hier im Handoff
festhalten, kleinen M1a-Fix schneiden -- nicht den M1-Eintrag oben umschreiben.

**2026-07-10 Update (vor M2-Umsetzung):** Johannes hat entschieden, mit M2 weiterzumachen, OBWOHL
die manuelle M1-P1-P4-Abnahme formal noch nicht zurueckgemeldet wurde (auf Rueckfrage bestaetigt:
"trotzdem weitermachen"). Bewusste Abweichung von AGENTS.md Regel 5/der M2-Auftragsvoraussetzung
"Batch M1 abgenommen" -- dokumentiert hier, keine stillschweigende Annahme.

## M2 V61 -- Modus-Wechselwirkungsanalyse (vor der Umsetzung, wie im Auftrag verlangt)

**Befund: kein Stopp, bestehende Abbruch-Pfade sind 1:1 wiederverwendbar/spiegelbar.**

- Reiter 1 (SeededPlanePlugin) registriert Interaktion DIREKT ueber `ccGLWindowSignalEmitter`-
  Signale (`leftButtonClicked`/`mouseMoved`/`buttonReleased`) + eigenen `eventFilter()` auf dem
  GL-Widget fuer die ESC-Leiter (V60a-Befund, unveraendert gueltig). Voller Abbruch:
  `SeededPlanePlugin::stopSeedCapture()`; der Tab-Wechsel-Sonderfall ist bereits als
  `abortActiveGestureForTabSwitch()` implementiert (M1) -- No-Op wenn `!m_isCapturingSeed`, sonst
  Statuszeile + `stopSeedCapture()`.
- Reiter 2 (qPlaneRelations) registriert Interaktion ausschliesslich ueber
  `ccPickingHub::addListener()` (`onItemPicked()`-Callback) + denselben ESC-`eventFilter()`-
  Mechanismus auf `m_escapeFilterWidget` (identisches Muster, andere Registrierungsquelle).
  Voller Abbruch existiert bereits: `qPlaneRelations::stopInteractiveMode()` (entfernt Picking-
  Hub-Listener + Event-Filter + restauriert den Interaktionsmodus, ruft zuerst
  `cancelCurrentGesture()` -- exaktes strukturelles Gegenstueck zu `stopSeedCapture()`). Es
  existiert noch KEIN `abortActiveGestureForTabSwitch()`-Aequivalent -- neu zu schreiben, aber
  nur ein duenner Wrapper wie beim Vorbild: No-Op wenn `!m_interactiveModeActive`, sonst
  Statuszeile (`"Interactive mode stopped (switched tab)."`, englisch, M1-Sprachregel) +
  `stopInteractiveMode()`.
- **Maximal ein aktiver Modus global:** folgt strukturell aus dem QTabWidget/QStackedWidget-
  Verhalten (V60b Punkt 3, bereits fuer Space nachgewiesen, gilt identisch fuer Ctrl+Z/Ctrl+Y):
  nur der sichtbare Tab kann ueberhaupt eine neue Geste STARTEN (Buttons/Shortcuts im
  unsichtbaren Tab feuern nicht bzw. sind durch `isVisible()`-Guards deaktiviert). Der einzige
  verbleibende Fall ist der symmetrische hier behandelte: ein beim Verlassen bereits aktiver
  Modus muss aktiv beendet werden, sonst bliebe er auf dem (jetzt Hintergrund-)GL-Fenster
  haengen. Mit BEIDEN Abbruch-Pfaden am Tab-Wechsel verdrahtet ist die Invariante vollstaendig
  erfuellt.
- **Neuer Verdrahtungspunkt in `SemiAutoReconDialog`:** `onCurrentTabChanged(int index)` kennt
  bisher nur den NEUEN Index (Qt-Signal-Parameter) und vergleicht ihn hart gegen
  `kSeededPlanesTabIndex` -- das reicht bei zwei potenziell aktiven Tabs nicht mehr (waere ein
  Wechsel von Reiter 2 auf Reiter 3 z. B. faelschlich kein "leavingTrimRelationsTab"-Trigger,
  wenn nur auf den NEUEN Index geprueft wird). Fix: den vorherigen Index selbst mitfuehren
  (`m_previousTabIndex`, in `onCurrentTabChanged()` vor dem Ueberschreiben ausgewertet) und je
  nachdem, ob er `kSeededPlanesTabIndex` oder `kTrimRelationsTabIndex` war, das jeweils passende
  Signal emittieren. Neues Signal `leavingTrimRelationsTab()` analog zu
  `leavingSeededPlanesTab()`.
- Ctrl+Z/Ctrl+Y brauchen keinen neuen Guard-Code: `PlaneRelationsDialog::
  onUndo/RedoShortcutActivated()` pruefen bereits `if (!isVisible() || ...)` zuerst (identisches
  Muster zu `SeededPlaneDialog::onSpaceShortcutActivated()`s `isVisible()`-Erstpruefung, V60b
  Punkt 3) -- das Verstecken durch den `QStackedWidget` beim Tab-Wechsel deaktiviert das
  `QApplication::ApplicationShortcut` also automatisch, ohne neuen Code.

**Konsequenz fuer die Umsetzung:** `qPlaneRelations` bekommt eine neue Methode
`abortActiveGestureForTabSwitch()` (Analogie zu `SeededPlanePlugin`s gleichnamiger M1-Methode);
`SemiAutoReconDialog` bekommt `m_previousTabIndex` + `leavingTrimRelationsTab()`-Signal;
`qSemiAutoReconPlugin` verbindet dieses neue Signal mit einem neuen
`onLeavingTrimRelationsTab()`-Slot, der `m_planeRelations->abortActiveGestureForTabSwitch()`
aufruft -- 1:1 das M1-Muster gespiegelt, kein neues Konzept.

## M2 Umsetzung

### Datei-Umzug (git mv, Historie erhalten)

`plugins/core/Standard/qPlaneRelations/{include,src,tests,experiments}/*` ->
`plugins/core/Standard/qSemiAutoRecon/TrimRelations/{include,src,tests,experiments}/*` --
1:1 gespiegelt, gleiches Muster wie M1s SeededPlane-Umzug. `info.json`/`qPlaneRelations.qrc` im
alten Ordner entfernt (`git rm`, wie M1s SeededPlane-Reste) -- die neue gemeinsame
`qSemiAutoRecon`-Ressource deckt beide Tabs ab. Die FROZEN `projectPlan.md`/`session-handoff.md`
(+ `_part1`-Archive) bleiben im alten Ordner liegen (AGENTS.md-Vorgabe).

### Code-Anpassungen `qPlaneRelations`

- `Q_INTERFACES`/`Q_PLUGIN_METADATA` entfernt (V60c: nur `qSemiAutoReconPlugin` bleibt pro DLL
  registriert); Basisklassen-Init-String auf die gemeinsame `:/CC/plugin/qSemiAutoRecon/
  info.json`-Ressource umgestellt (identischer Fix wie M1 bei `SeededPlanePlugin`).
- `doAction()` -> `activateForEmbedding()` (gibt `PlaneRelationsDialog*` zurueck statt
  top-level zu zeigen; die Selektionspruefung ("mindestens eine Entitaet") laeuft jetzt nur noch
  beim ERSTEN Aufruf, analog `SeededPlanePlugin::activateForEmbedding()`s "schon offen -> nur
  refokussieren"-Kurzschluss). `show()`/`raise()`/`activateWindow()` entfallen hier komplett --
  liegt jetzt beim Wrapper (auf der AEUSSEREN `SemiAutoReconDialog`).
- Neue Methode `abortActiveGestureForTabSwitch()` (V61-Konsequenz, s. o.): ruft
  `stopInteractiveMode()` auf und ueberschreibt DANACH dessen generische "<Modus> ended."-
  Statuszeile mit der tab-wechsel-spezifischen Meldung (Reihenfolge wichtig --
  `stopInteractiveMode()` selbst setzt IMMER eine eigene Statuszeile, die sonst die
  Tab-Wechsel-Meldung ueberschreiben wuerde). Zusaetzlich (bewusste kleine Erweiterung
  gegenueber dem M1-Vorbild) ueber `logToConsole()` geloggt -- ein erzwungener Geste-Abbruch
  ist handlungsrelevanter als die rein informativen "Modus gestartet/beendet"-Meldungen, die
  R12c bewusst NICHT ins Konsolenlog routet.
- `PlaneRelationsDialog::showEvent()`s B5-Kommentar aktualisiert (referenziert jetzt die
  AEUSSERE `SemiAutoReconDialog` als Quelle des `show()`/`activateWindow()`-Aufrufs, Verhalten
  selbst unveraendert -- der Timer-basierte Re-Assert bleibt harmlos-korrekt, egal ob dieses
  Widget selbst top-level ist oder nicht).

### `qSemiAutoReconPlugin`/`SemiAutoReconDialog`-Erweiterungen

- `SemiAutoReconDialog`: `embedTrimRelationsTab()`/`activateTrimRelationsTab()` (Analogie zu den
  Seeded-Planes-Pendants), `leavingTrimRelationsTab()`-Signal, `m_previousTabIndex` (V61-Fund:
  `onCurrentTabChanged()` muss den VERLASSENEN Tab kennen, nicht nur den neuen -- sonst waere
  ein Wechsel Reiter-2-zu-Reiter-3 faelschlich kein Trigger fuer `leavingTrimRelationsTab()`
  gewesen).
- `qSemiAutoReconPlugin` besitzt jetzt zusaetzlich eine `qPlaneRelations`-Instanz
  (`m_planeRelations`), leitet `setMainAppInterface()` an beide Controller weiter.
  `onNewSelection()`s Freischalt-Gate fuer die EINE QAction wurde von "genau eine Punktwolke"
  (M1, reines SeededPlane-Erbe) auf "Selektion nicht leer" geweitet (qPlaneRelations' eigenes,
  schwaecheres Gate) -- SeededPlanePlugin's eigener, striktere Guard in
  `activateForEmbedding()` bleibt unveraendert und loggt weiterhin seinen eigenen Fehler, falls
  nicht erfuellt.
- `doAction()` versucht jetzt BEIDE Tab-Controller unabhaengig (`m_seededPlanes->
  activateForEmbedding()` UND `m_planeRelations->activateForEmbedding()`) -- ein Fehlschlag des
  einen blockiert den anderen nicht mehr (fruehes `return` bei SeededPlane-Fehlschlag waere seit
  dem geweiteten Freischalt-Gate ein Bug gewesen: eine reine Facet-/Ebenen-Selektion haette dann
  NIE das Dialogfenster geoeffnet, obwohl Reiter 2 dafuer voll nutzbar waere). Nur wenn BEIDE
  fehlschlagen, bleibt die Aktion ein No-Op. Default-Tab bei Erstoeffnung bleibt "Seeded Planes"
  (M1-Verhalten unveraendert, keine selektionsbasierte Tab-Heuristik -- out of scope).
- **Gefundener Randfall (waehrend Umsetzung, VOR Test behoben):** `onDialogAboutToClose()` rief
  bisher (M1-Vorbild) bedingungslos `activateForEmbedding()` auf beiden Controllern auf, um sie
  zu schliessen. Mit zwei UNABHAENGIGEN Freischalt-Gates ist das nicht mehr sicher: ein Tab, der
  in dieser Session NIE erfolgreich eingebettet wurde (Gate nie erfuellt), haette bei
  `activateForEmbedding()` an dieser Stelle einen VOELLIG NEUEN Dialog gegen die dann AKTUELLE
  Selektion erzeugt (statt nur einen bestehenden zurueckzugeben) -- nur um ihn sofort wieder zu
  schliessen. Fix: zwei neue Flags `m_seededPlanesEverEmbedded`/`m_trimRelationsEverEmbedded`
  (in `doAction()` gesetzt, sobald `embed...Tab()` tatsaechlich lief), `onDialogAboutToClose()`
  ueberspringt einen Controller komplett, wenn sein Flag nie gesetzt wurde.

### CMake

- `plugins/core/Standard/CMakeLists.txt`: `add_subdirectory( qPlaneRelations )` entfernt.
- `qSemiAutoRecon/CMakeLists.txt`: `TrimRelations/include`+`TrimRelations/src` ins Haupttarget
  aufgenommen; `dxflib`-Link (R13-Erbe, PLAIN-Signatur wie schon bei `qPlaneRelations`, s.
  Kommentar im File) + `OPTION_USE_DXF_LIB`-Warnung ins Haupt-CMakeLists gehoben.
  `TrimRelations/tests` haengt an der bestehenden `PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS`-
  Option (Executable-Name unveraendert `qPlaneRelationsTests`, gleiche
  Nicht-Umbenennungs-Regel). Neue eigene Option
  `PLUGIN_STANDARD_QSEMI_AUTO_RECON_FACET_EXPERIMENT` fuer `TrimRelations/experiments`
  (Analogie zur alten `PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT`).
- `/utf-8`-Flag (R12c-Erbe) jetzt in `TrimRelations/src/CMakeLists.txt` gesetzt -- wirkt technisch
  auf den GESAMTEN `qSemiAutoRecon`-Target-Compile (ein `target_compile_options()`-Aufruf ist nicht
  pro-Datei scopebar), nicht mehr nur auf den vormals eigenstaendigen `qPlaneRelations`-Target.
  Bewusst akzeptiert (kein bekannter Nachteil von `/utf-8` fuer den restlichen Code) statt einer
  aufwendigeren Datei-Property-Loesung -- kein Scope-Creep-Risiko, reine Kompilierungsoption.

### Build-/Install-Nachweis dieser Session

`cmake -S . -B CloudCompare-build -DPLUGIN_STANDARD_QSEMI_AUTO_RECON=ON
-DPLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS=ON` -- Configure gruen, keine Fehler (dxflib bereits
frueher aktiviert, keine `OPTION_USE_DXF_LIB`-Warnung). `cmake --build ... --target
qSemiAutoRecon` gruen (nur die erwartete AutoMoc-Warnung "implements ccStdPluginInterface but
does not list it in Q_INTERFACES" fuer `SeededPlanePlugin` UND jetzt zusaetzlich
`qPlaneRelations` -- harmlos, gleiches Muster wie M1, kein `qobject_cast<ccStdPluginInterface*>`
irgendwo im Code). `cmake --build ... --target SeededPlanePluginTests` UND `--target
qPlaneRelationsTests` beide gruen; Testlaeufe **12/12** bzw. **58/58** gruen (Engine-Code
unveraendert, reiner Dateiumzug). Voller `cmake --build ... --parallel` gruen. Keine laufende
`CloudCompare.exe`-Instanz vorhanden. `cmake --install ... --config Release` erfolgreich.
**Stolperstein (erwartet, s. AGENTS.md-Ergaenzung):** eine STALE `qPlaneRelations.dll` aus einer
frueheren Install-Session lag noch im Install-Verzeichnis -- manuell geloescht (gleiches Muster
wie M1s `SeededPlanePlugin.dll`-Fund).

## Offene manuelle qCC-Abnahme M2 (P1-P4)

Vorher: installierte qCC-Instanz mit diesem Stand starten (frisch installiert diese Session,
inkl. Bereinigung der stale `qPlaneRelations.dll`). Falls Johannes zwischenzeitlich die
M1-P1-P4-Liste noch nicht durchgefuehrt hat: P1 unten deckt den SeededPlane-Regressionsteil
gleich mit ab (identischer Testinhalt wie M1-P1), spart also keinen eigenen Durchlauf, macht
aber die M1-Liste faktisch redundant, sobald M2-P1 UND M2-P4 bestehen.

1. **P1 (KRITISCHSTER PUNKT):** Voller `qPlaneRelations`-Regressionstest in Reiter 2 (aus dem
   M2-Auftrag): Pick & Trim, Close Corner (inkl. Ueberstimm-Semantik R11k), Rundlauf-Konvergenz
   (R11j), Undo/Redo-Kette, Hide-Checkboxen inkl. Werkzeugwechsel (R11l), DXF-Export (R13),
   Kantenpflege (R11m) -- Verhalten identisch zum Vor-Merge-Stand (Tag `pre-merge-r12-stable`).
2. **P2 (Durchstich-Workflow, der eigentliche Sinn des Merges):** Reiter 1 Ebenen extrahieren
   (Seed setzen, Fit, Keep Results) -> Reiter 2 dieselben Ebenen trimmen/Ecken schliessen ->
   Ergebnis im DB-Tree konsistent (beide Ergebnisbaeume weiterhin getrennt, source-agnostische
   Uebergabe funktioniert wie bisher ueber die DB-Selektion, keine neue Kopplung in diesem
   Batch, wie im Auftrag vorgegeben).
3. **P3 (Moduswechsel-Matrix, V61-Kernnachweis):**
   - Aktiver Modus in Reiter 1 (Seed Capture laeuft) -> Tab-Wechsel zu Reiter 2 -> Modus
     beendet, Statuszeile "Seed capture stopped (switched tab).", GL-Fenster reagiert wieder
     normal auf Kamera-Drehung.
   - Aktiver Modus in Reiter 2 (Pick & Trim ODER Close Corner laeuft, mind. ein Anker gesetzt)
     -> Tab-Wechsel zu Reiter 1 (oder 3) -> Modus beendet, Statuszeile UND Konsolen-Log zeigen
     "[qPlaneRelations] Interactive mode stopped (switched tab)." (R12c-Konsolen-Log-Praefix
     bleibt erhalten), kein haengender Picking-Hub-Listener (Reiter 1 Kamera-Drehung/Seed-Pick
     funktionieren danach normal).
   - Ctrl+Z in Reiter 1 (SeededPlane-Undo, eigener Stack) -> KEINE Wirkung auf den
     `qPlaneRelations`-Undo-Stack in Reiter 2 (getrennte Stacks, wie im Auftrag vorgegeben,
     keine Vereinheitlichung in diesem Batch).
   - Ctrl+Z/Ctrl+Y bei aktivem Reiter 1 oder 3 -> KEINE Wirkung (Reiter-2-Shortcut kommt ueber
     `isVisible()` automatisch scoped, s. V61 -- expliziter Test noetig, reine Codeanalyse
     reicht laut M1-Precedent nicht).
4. **P4:** Beide alten Plugins ("Seeded Plane Tool"/"Plane Relations") sind aus dem Plugin-Menue
   verschwunden; genau EIN neues Plugin "Semi-Automatic Surface Reconstruction" mit drei
   Reitern, Reiter 3 weiterhin Platzhalter.

Bei Befund: Minimalrepro + betroffene Stelle (`qSemiAutoReconPlugin.cpp`/
`SemiAutoReconDialog.cpp`/die neuen `qPlaneRelations`-Methoden) hier im Handoff festhalten,
kleinen M2a-Fix schneiden -- nicht den M2-Eintrag oben umschreiben.

**2026-07-11 Update:** Johannes hat entschieden, mit M3 weiterzumachen, OBWOHL die M2-P1-P4-
Abnahme (und die aeltere M1-Liste) formal noch nicht zurueckgemeldet wurde ("trotzdem
weitermachen", gleiches Muster wie der M1->M2-Uebergang). Kein Maintainer-Feedback aus der
geplanten GitHub-Discussion lag vor (nur der Auftrags-Platzhalter) -- M3 Teil 4
(feedback-abhaengige Umbenennungen) daher in diesem Batch NICHT ausgefuehrt, nur Teile 1-3.

## M3 Teil 3 -- Aufraeumen: TODO/HACK-Audit, Totcode, Debug-Logs

**TODO/HACK/FIXME/XXX-Vollaudit (`plugins/core/Standard/qSemiAutoRecon`, alle `.cpp`/`.h`):**
genau zwei Treffer, beide in `SeededPlanePlugin.cpp` (:533-534), kein HACK/FIXME/XXX irgendwo.

| Marker | Fundstelle | Entscheidung |
|---|---|---|
| `// TODO: Replace radius-based seed capture with true painted brush selection` | `SeededPlanePlugin.cpp:533` | **Dokumentieren, behalten.** Echte Zukunfts-Idee (UX-Verbesserung), kein vergessener Bug -- gehoert ins Backlog, nicht entfernt. |
| `// TODO: Add seed editing (move/delete individual seed)` | `SeededPlanePlugin.cpp:534` | **Dokumentieren, behalten.** Dito -- "Remove Seed" existiert bereits (T6), "Move" fehlt tatsaechlich. |

Beide bleiben als Backlog-Notiz im Code UND hier stehen; AGENTS.md-Architektur-Tabelle auf die
jetzt korrekte Zeilennummer aktualisiert (Alt-Verweis ":~284-285" war laut eigenem Kommentar
schon vor M1 nicht mehr exakt).

**Toter Code (Kern, nicht fixbar hier):** `ccFacet::getSurface()` (R10-V0-Befund, unveraendert
gueltig, jetzt zusaetzlich in `qSemiAutoRecon/docs/projectPlan.md` dokumentiert statt nur im
FROZEN `qPlaneRelations/projectPlan.md`) -- `createTrimmedFacetEntity()` und
`PlanarEntityAdapter` umgehen ihn bereits bewusst, keine Codeaenderung noetig/erlaubt (Regel 7).

**Debug-/Diagnose-Logzeilen aus der B12-Aera entfernt/umgehaengt** (`qPlaneRelations.cpp`):
- `performTrim()`: zwei `ccLog::Print()`-Zeilen (Target-/Cutter-Boundary-Dump, Trim-Status-Dump)
  liefen UNBEDINGT bei jedem einzelnen Pick-&-Trim-Klick ins CC-Konsolenfenster -- Ueberbleibsel
  der R10e/V20-V22-B12-Untersuchung (laut FROZEN `qPlaneRelations/session-handoff.md`: "B12 war
  Supersession-Sichtbarkeit", die Klassifikations-Hypothese, die diese Zeilen absichern sollten,
  ist damit widerlegt/erledigt). In den bereits vorhandenen `traceB27()`-Datei-Trace-Kanal
  verschoben (marker-datei-gesteuert, gleicher Mechanismus wie die direkt daneben stehende
  `traceB27()`-Zeile, die es schon vorher gab) -- Diagnosewert bleibt fuer eine kuenftige
  Untersuchung erhalten, aber nicht mehr als Dauerrauschen im Produktivbetrieb.
- `computeAndBuildResults()`: Ein Per-Entity-Dump ("Collected N planar entities:" + eine Zeile
  pro Entity) lief UNBEDINGT bei jedem "Compute Relations"-Klick, unabhaengig von Szenengroesse
  -- ebenfalls in `traceB27()` verschoben.
- Kein Aequivalent in `SeededPlanePlugin.cpp` gefunden (alle dortigen `ccLog::Print()`-Aufrufe
  sind einmalige, handlungsbezogene Status-Zusammenfassungen je Nutzeraktion, keine
  Per-Iteration-Dumps).

## Offene manuelle qCC-Abnahme M3 (P1-P2)

Vorher: installierte qCC-Instanz mit diesem Stand starten (frisch installiert diese Session).
Uebersetzungs-/Aufraeum-Commits duerfen laut Auftrag NULL Verhaltensaenderung erzeugen -- diese
Liste ist entsprechend eine Kurzform, kein voller Regressionstest (der ist die weiterhin offene
M1/M2-P1-P4-Liste).

1. **P1 (Funktions-Smoke, Kurzform):** Reiter 1 -- ein Seed setzen, fitten, Ergebnis behalten.
   Reiter 2 -- zwei Flaechen picken und trimmen (Pick & Trim), danach Undo. Tab-Wechsel waehrend
   einer laufenden Geste in beiden Richtungen (V61-Guard). Erwartet: exakt dasselbe Verhalten wie
   vor den M3-Commits -- kein Feature, kein Bugfix, nur Text/Aufraeum-Aenderungen in diesem Batch.
2. **P2 (Sprache/Encoding/Glossar):** Statuszeile UND Konsolen-Log bei "Clear Seeds"
   (Bestaetigungsdialog jetzt englisch) und bei "Compute Relations" (Statuszeile/Konsolen-Log
   jetzt "N entities, M pairs, K edges, C corners.") pruefen -- keine Umlaute/Mojibake, korrektes
   Englisch. Stichprobenartig 2-3 weitere Statusmeldungen in Reiter 2 (z. B. Close Corner,
   Export DXF) gegen das neue Glossar in `projectPlan.md` gegenchecken (Begriffe wie "Facet",
   "Corner", "Constraint", "Supersede" konsistent verwendet, keine Synonyme). Mit aktivem
   `qPlaneRelations_trace.ON`-Marker (falls fuer P1 ohnehin aktiv): pruefen, dass die B12-Dumps
   jetzt im `qPlaneRelations_trace.log` landen, NICHT mehr im CC-Konsolenfenster.

Bei Befund: da Uebersetzungs-/Aufraeum-Commits NULL Verhaltensaenderung haben sollen, ist jeder
Befund hier per Definition ein Bug in einem der M3-Commits (nicht eine offene Design-Frage) --
Minimalrepro, betroffenen Commit identifizieren, kleinen M3a-Fix schneiden.

**2026-07-11 Update (E1-Kickoff):** Johannes hat entschieden, mit E1 (Evaluation-Reiter) zu
starten, OBWOHL M2/M3-P-Listen weiterhin unbestaetigt sind ("trotzdem weitermachen", gleiches
Muster wie M1->M2->M3). E1 selbst verlangt nach V70 einen STOPP -- dieser Abschnitt IST dieser
Stopp; keine Umsetzung in dieser Session, nur die V70-Recherche.

## E1 V70 -- Kernfrage: Punkt-zu-Facet-Zuordnung (STOPP, Umsetzung folgt erst nach Freigabe)

**Zusammenfassung: keine persistente Zuordnung vorhanden, geometrisches Re-Scoping (Option i)
ist die einzig tragfaehige UND die goldrichtige Wahl -- nicht nur mangels Alternative, sondern
weil es das einzige Verfahren ist, das P3 (nur aktuelle Facet-Kontur zaehlt) automatisch
korrekt erfuellt, ohne Aenderungen an Reiter 1/2.**

### V70a -- Existiert eine persistente Punkt-zu-Flaeche-Zuordnung?

**Nein, an keiner Stelle.**

- `SeededPlanePlugin::applyPlaneMetadata()` (`SeededPlanePlugin.cpp:1580-1618`) schreibt nur
  `kMetaPointCount` (eine Anzahl) sowie RMS/Normale/Zentroid/Fit-Parameter/Quellwolken-
  IDENTITAET (`kMetaSourceCloudId`/`kMetaSourceCloudName`) in die Metadaten der `ccPlane`-
  Ergebnisentitaet -- die tatsaechlichen Punktindizes (`SeedRegion::pointIndices`) leben
  AUSSCHLIESSLICH transient in `SeedManager`/`SeedRegion` (bestaetigt AGENTS.md-Architekturtabelle:
  "Datenhaltung: ... Punktindizes"). `keepResults()` (`SeededPlanePlugin.cpp:1319-1340`) gibt beim
  Uebergang in den dauerhaften DB-Baum nur die Plugin-Verwaltung ab (`m_planeResultsRoot =
  nullptr`) -- KEIN zusaetzlicher Persistenz-Schritt fuer Indizes.
- `qPlaneRelations::createTrimmedFacetEntity()` (`qPlaneRelations.cpp:1088-1213`) baut fuer ein
  getrimmtes Facet eine KOMPLETT NEUE `QVariantMap` von Grund auf (Schema-Version,
  `TrimSourceUniqueID`, `TrimSourceChain`, `TrimConstraints`, Keep-Point) -- es kopiert NICHT
  die volle Metadaten-Map der Quellentitaet (dieses "voller Snapshot"-Muster existiert nur beim
  Undo-Restore-Pfad, `buildFacetSnapshot()`/`DeletedSourceSnapshot`, nicht beim regulaeren Trim).
  **Konsequenz:** `kMetaSourceCloudId`/`kMetaSourceCloudName` (SeededPlane-spezifische Keys, die
  `qPlaneRelations` als bewusst quellenagnostisches Plugin gar nicht kennt) werden bei JEDEM Trim
  stillschweigend NICHT weitergereicht. Ein zweimal getrimmtes Facet hat keinerlei
  Metadaten-Spur zu seiner urspruenglichen Quellwolke mehr -- nur `TrimSourceChain` (eine Liste
  von Entity-UniqueIDs, keine Cloud-UIDs, keine Punktindizes).
- `ccPlane`s Rand in Reiter 2 wird ohnehin nur als REKONSTRUIERTES RECHTECK behandelt (aus
  `PlaneRelationsDialog`/`PlanarEntityAdapter`s "Rechteck-Boundary rekonstruieren"-Regel, s.
  `projectPlan.md` Invarianten) -- selbst ein frisches, ungetrimmtes SeededPlane-Ergebnis hat in
  Reiter 2 also gar keine Kontur, die der tatsaechlichen (oft unregelmaessigen) Punktwolkenform
  entspricht; nur die vom RegionGrower gewachsene Punktmenge selbst kennt die echte Form, und die
  ist wie oben beschrieben bereits ab Reiter 1 nicht persistent.

### V70b -- Bewertung der zwei Rekonstruktions-Optionen

**Option (ii) (Indizes ab jetzt persistieren) wird NICHT empfohlen, auch nicht fuer neue
Extraktionen.** Grund: P3 der Auftrags-Pruefliste ("nur Punkte innerhalb der AKTUELLEN Kontur")
verlangt so oder so eine Kontur-Neubewertung bei jedem Trim -- ein persistenter Indexsatz muesste
also bei JEDEM `performTrim()`/`performCloseCorner()`-Aufruf neu geclippt und in der
`qPlaneRelations`-Metadatenkette mitgefuehrt werden (Cross-Cutting-Aenderung an einem Plugin, das
bewusst quellenagnostisch ist und heute keinerlei Punktindex-Konzept kennt -- Verstoss gegen
"quellenagnostisch bleiben", die verbindliche Design-Vorgabe aus dem FROZEN
`qPlaneRelations/projectPlan.md`). Der vermeintliche Vorteil ("einmal berechnen, wiederverwenden")
entfaellt dadurch fast vollstaendig; der Umsetzungsaufwand UND das Kopplungsrisiko sind hoeher als
bei Option (i).

**Option (i) (geometrisches Re-Scoping) ist die empfohlene Wahl:**
- Distanz Punkt->Ebene ist im Code bereits als triviale analytische Formel etabliert
  (`PlaneFitter.cpp:91`: `normal.dot(diff)`, dieselbe Formel, die die RMS-Berechnung schon
  verwendet) -- KEINE `CCCoreLib::DistanceComputationTools`-Maschinerie noetig (die ist fuer
  Cloud-zu-Mesh-Approximation gedacht, hier liegt die exakte Ebenengleichung je Facet vor,
  ohnehin over-engineered fuer diesen Fall -- bestaetigt die Auftrags-Abgrenzung "nicht die
  Bordmittel duplizieren").
- Kontur-Test: jedes Facet ist per Konstruktion konvex (bestaetigte, bereits dokumentierte
  Invariante, s. GEPARKT-CGAL-Backlog-Eintrag in der FROZEN `qPlaneRelations`-Doku) -- ein
  Punkt-in-konvexem-Polygon-Test reicht, KEIN allgemeiner Punkt-in-Polygon-Algorithmus (Ray
  Casting/Winding Number) noetig. `RelationEngine.cpp`s bereits vorhandene `to2D()`-Projektion
  (lokale 2D-Basis in der Facet-Ebene) und die Kanten-Vorzeichen-Pruefung, die `clipPolygon2D()`
  (`RelationEngine.cpp:276`, anonymer Namespace, intern) pro Kante ohnehin schon durchfuehrt, sind
  direkt wiederverwendbar fuer einen neuen, kleinen `RelationEngine`-Helfer
  (Arbeitstitel `isPointInsideConvexPolygon()`) -- keine neue Geometrie-Bibliothek, kein neues
  Konzept, nur ein zusaetzlicher OEFFENTLICHER Query-Wrapper um bereits vorhandene Bausteine.
  Genau der in der Auftrags-Akzeptanz geforderte neue Engine-Test ("Projektion-in-Kontur").
- Performance: `RegionGrower`/`SeedManager` etablieren bereits das Muster
  `cloud->getOctree()` (falls vorhanden) sonst `cloud->computeOctree(&progressDialog)`
  (`SeededPlanePlugin.cpp:546-575`, `ensureCloudOctree()`) -- direkt uebertragbar: Octree-
  Kugelabfrage um die Facet-Bounding-Sphere als billiger Vorfilter, danach erst der exakte
  Ebenen-Distanz- + Kontur-Test auf den wenigen Kandidatenpunkten. Kein Vollscan der Wolke pro
  Facet noetig.
- **Erfuellt P3 automatisch, by construction:** da die Kontur bei jeder Anfrage LIVE aus der
  aktuellen `PlanarSurface`-Randgeometrie gelesen wird (nicht aus einem alten Indexsatz), zaehlen
  bei einem getrimmten Facet zwingend nur Punkte innerhalb der AKTUELLEN Kontur -- ohne
  Sonderfall-Code fuer "wurde inzwischen getrimmt".
- **Quellwolken-Ermittlung (V70a-Konsequenz):** da `kMetaSourceCloudId` bei Trims nicht
  weitergereicht wird, kann die Quellwolke NICHT zuverlaessig ueber Facet-Metadaten gefunden
  werden. Empfehlung: dasselbe bereits etablierte Scoping-Muster wiederverwenden, das
  `qPlaneRelations::collectObstructingClouds()` (`qPlaneRelations.cpp:3148-3167`) schon nutzt --
  kompletter DB-Baum-Scan nach `ccPointCloud`-Kandidaten (mit Ausschluss der eigenen
  Ergebnis-Teilbaeume ueber `PlaneRelations.CollectionType`), NICHT eine Metadaten-Verknuepfung.
  Das ist robuster (funktioniert fuer jede Facet-Generation gleichermassen) und braucht keine neue
  Kopplung zwischen den beiden vormaligen Plugins.

### V70c -- CC-Muster fuer Scalar-Field-Erzeugung/-Anzeige (belegt, einsatzbereit)

Praezedenzfall `qM3C2Process.cpp:1104-1116` (M3C2-Distanz-SF, strukturell identisches Problem:
vorzeichenbehaftete Distanz, symmetrische Farbskala um 0):
```
sf->computeMinAndMax();
sf->setSymmetricalScale(true);      // ccScalarField.h:222 -- genau der gesuchte Mechanismus
RemoveScalarField(cloud, sf->getName());  // lokaler Helfer: getScalarFieldIndexByName() + deleteScalarField() falls vorhanden (T2-Muster, AGENTS.md)
sfIdx = cloud->addScalarField(sf);
cloud->setCurrentDisplayedScalarField(sfIdx);
cloud->showSF(true);
```
Keine explizite Farbrampen-Zuweisung noetig -- `setSymmetricalScale(true)` reicht, CCs eigene
Standard-Farbskala (blau-weiss-rot-artig) reagiert automatisch symmetrisch um 0. Bestaetigt: die
Auftrags-Vorgabe "CC-Standard-Farbskala, symmetrisch um 0" ist mit exakt diesem Muster erreichbar,
ohne `ccColorScalesManager` direkt anzufassen.

### Offene Design-Frage fuer die Planungsebene (kein V70-Blocker, aber zu entscheiden)

Bei MEHREREN "Compute distances"-Laeufen auf demselben "SASR_Deviation"-SF (z. B. nach einer
Selektionsaenderung): sollen Punkte, die im VORHERIGEN Lauf einem jetzt nicht mehr ausgewaehlten
Facet zugeordnet waren, explizit auf NaN zurueckgesetzt werden (volle Neuberechnung je Lauf) oder
bleibt ihr alter Wert stehen (nur additiv)? Auftrag spezifiziert nur "Punkte ohne
Facet-Zuordnung: NaN" fuer den aktuellen Lauf, nicht das Verhalten ueber mehrere Laeufe hinweg --
Empfehlung: volle Neuberechnung (SF komplett auf NaN zuruecksetzen, dann nur die aktuell
ausgewaehlten Facets neu befuellen) fuer Vorhersagbarkeit, aber das ist eine Zuschnittsfrage, keine
V70-Tatsachenfrage.

## R18 (P04) V-Schritt -- STOPP: DXF-Export konsumiert die Auto-Kanten-/Corner-Entities (2026-07-12)

**Ergebnis vorab: Die STOPP-Bedingung aus P04 ist ERFUELLT.** Der DXF-Export liest die
Auto-Schnittkanten-Polylines und die Corner-Marker-Entities direkt aus dem DB-Baum als
Datenquelle -- eine ersatzlose Entfernung der Entity-Erzeugung wuerde den EDGES-Layer um alle
Auto-Kanten und den CORNERS-Layer um ALLE Punkte leeren (Corner-Marker sind zu 100 %
`Source=auto`, s. Abgrenzungs-Befund unten). KEINE Codeaenderung in dieser Session; Optionen +
Empfehlung unten, Entscheidung liegt bei der Planungsebene. Alle Zeilenangaben beziehen sich auf
`TrimRelations/src/qPlaneRelations.cpp`, sofern nicht anders genannt.

### 1. Lebenszyklus-Karte der Auto-Kanten und Auto-Corner-Marker

**Erzeugung (Compute Relations):** `computeAndBuildResults()` (:2804) baut je intersecting-Paar
mit `relation.hasEdge` eine `ccPolyline` via `createEdgeEntity(relation, A, B)` (:2937; Funktion
:1000-1051) -- Metadaten `kMetaType="IntersectionEdge"`, `kMetaSource="auto"` (:1030/:1043),
als DIREKTES Kind des Results-Roots (:2940). Corner-Marker analog via `createCornerEntity()`
(:2952; Funktion :1053-1086) -- Ein-Punkt-`ccPointCloud`, `kMetaType="CornerPoint"`,
`kMetaSource="auto"` (:1082), ebenfalls direktes Root-Kind (:2955).

**Ersetzung (die "deterministisch ersetzbar"-Invariante):** Jeder Compute-Relations-Lauf
entfernt VOR dem Neuaufbau alle direkten Root-Kinder mit `kMetaSource=="auto"` (:2854-2866,
`removeFromDB(child, true)` -- Achtung: dort aktuell OHNE `purgeEntityFromTrackedState()`-Aufruf,
im Gegensatz zu allen Gesten-/Undo-Pfaden). Das ist die bestehende Ersetzungs-Maschinerie, die
P04 fuer die Bestandsszenen-Bereinigung vorsieht.

**Corner-Stage (geteilt!):** `rebuildCornersFromExistingEdges()` (:2732-2802) liest ALLE Kanten
unter dem Root (Auto-Kanten als direkte Kinder + Interactive-Untergruppe, :2754-2756), berechnet
Corner via `RelationEngine::computeCornerPoints()` und ersetzt dann NUR die
`CornerPoint`+`auto`-Entities (:2760-2774). Aufrufer: (a) "Update Corners"-Button
(`onUpdateCornersRequested()` :943-998, Aufruf :987), (b) **Close Corner selbst** (:4284).

**Kantenpflege (R11m):** `maintainAffectedEdges()` (:2574-2730) filtert explizit auf
`kSourceInteractive` (:2605-2608) -- die R11m-Pflege fasst Auto-Kanten NIE an. Auto-Kanten
werden nach ihrer Erzeugung von keinem Gesten-/Pflege-Pfad aktualisiert; nur der naechste
Compute-Relations-Lauf ersetzt sie im Block.

**Gesten-Ersetzung einer Auto-Kante:** `findExistingEdgeForPair()` (:1369-1416) sucht ERST die
direkten Root-Kinder (= Auto-Kanten, :1411), dann die Interactive-Gruppe (:1415). Ein Pick &
Trim/Close Corner auf ein Paar mit vorhandener Auto-Kante snapshottet und ERSETZT diese also
durch eine interaktive Kante (`createOrUpdatePairEdge()` :1520-1533, mit Purge :1528).

### 2. Abgrenzung Gesten-Entities -- ein unerwarteter Befund

- **Interaktive Kanten** (Pick & Trim/Close Corner): `createEdgeEntity(..., interactive=true)`
  (:1577), `kMetaType="InteractiveEdge"`, `kMetaSource="interactive"`, liegen in der
  Interactive-Untergruppe (`findInteractiveGroup()` :1721). Bleiben laut Auftrag unangetastet.
- **Trim-Facets**: `createTrimmedFacetEntity()` (:1088-1213), `kMetaSource="interactive"`
  (:1180). Unangetastet.
- **ABER: Close-Corner-Eckpunkte sind KEINE eigene Entity-Klasse.** Close Corner erzeugt seinen
  sichtbaren Eckpunkt ueber DIESELBE Auto-Corner-Stage (`rebuildCornersFromExistingEdges()`
  :4284; Kommentar :4276-4278 woertlich: "Source='auto', deterministically replaceable, no
  hand-placed special corner entity"). Es gibt im Bestand also KEINE Provenienz-Trennung
  zwischen "Compute-Relations-Corner" und "Close-Corner-Corner" -- beide sind
  `CornerPoint`+`auto` im selben Pool, und jeder Compute-Relations-Lauf loescht heute schon
  BEIDE (:2854-2866) und baut sie aus der kombinierten Kantenmenge neu (:2907-2958).
  **Konsequenz fuer R18:** "Auto-Marker entfallen, Close-Corner-Punkte bleiben" ist mit der
  heutigen Entity-Buchfuehrung nicht direkt ausdrueckbar -- die Umsetzung muss entweder die
  Corner-Stage auf "nur aus interaktiven Kanten gerechnete Corner" umstellen (funktioniert, da
  Close Corner selbst 2-3 interaktive Kanten je Geste erzeugt und `computeCornerPoints()`s
  Gate 2 nur 2 von 3 Kanten verlangt, `RelationEngine.cpp:545-559`) oder eine neue
  Provenienz-Markierung einfuehren. Das ist Teil der Optionsentscheidung unten.

### 3. Konsumenten-Analyse

- **DXF-Export (KRITISCH -- STOPP-Ausloeser):** `onExportDxfRequested()` (:2267-2456) sammelt
  Kanten aus den Baum-Entities: `collectEdgesFrom(root)` + `collectEdgesFrom(Interactive)`
  (:2314-2345) akzeptiert `kMetaType` "IntersectionEdge" UND "InteractiveEdge" (:2327-2331) --
  die Auto-Kanten speisen den EDGES-Layer direkt. Corner werden als `CornerPoint`-Entities
  eingesammelt (:2347-2365) und speisen den CORNERS-Layer -- und da Corner-Marker zu 100 %
  `auto` sind, waere der CORNERS-Layer nach ersatzloser Entfernung IMMER leer.
  `DxfExporter::WriteDxf()` (`DxfExporter.cpp:39-206`) schreibt genau diese drei Layer EDGES/
  CORNERS/OUTLINES (:154-184). Es gibt KEINE Dialog-Checkbox, die Kanten/Corner vom Export
  ausnimmt (nur Facet-Outlines und CSV sind optional, `PlaneRelationsDialog.h:89/:91`).
- **CSV-Export (unkritisch):** `DxfCsvBuilder::buildFacetCsv()` ist rein facet-basiert
  (`DxfCsvBuilder.h:42`, Aufruf :2438 mit live aus Facet-Konturen gebauten `PlanarSurface`s,
  :2373-2404) -- haengt NICHT an Kanten-/Corner-Entities.
- **Undo/Redo:** Auto-Kanten landen in Undo-Snapshots, wenn eine Geste sie ersetzt
  (`buildEdgeSnapshot` in `createOrUpdatePairEdge()` :1522-1526); Undo stellt sie via
  `restoreDeletedEdge()` (:1602) wieder her (:2076-2079, Redo :2178). Der Undo-Pfad loescht
  zudem alle `auto`-Corner unter dem Corner-Root (:2098-2119, MIT Purge :2115) -- Prinzip im
  Kommentar :2094-2095: "a stale corner is worse than a temporarily missing one".
- **Relations-Tabelle/Statuszeile:** speist sich aus `tableRows`/Zaehlern im
  Compute-Relations-Lauf selbst (:2913-2930, :2991-3003), NICHT aus den Entities -- die
  Klassifikation bleibt von einer Entity-Entfernung unberuehrt.
- **`purgeEntityFromTrackedState()`:** Gesten-/Pflege-/Undo-Pfade rufen ihn vor jeder
  Entfernung (:1528, :2115, :2227, :2243, :2688); die Auto-Ersetzung in
  `computeAndBuildResults()` (:2865) und die Corner-Ersetzung in
  `rebuildCornersFromExistingEdges()` (:2773) rufen ihn heute NICHT -- bei der Umsetzung
  nachzuziehen (P04 Punkt 3), unabhaengig von der Optionswahl.
- **Corner-Berechnung:** haengt an den berechneten KANTENDATEN (`PlaneRelation`-Vektor), nicht
  an den Entities -- `computeAndBuildResults()` rechnet live (:2899-2910);
  `rebuildCornersFromExistingEdges()` liest dagegen die Kanten-ENTITIES als Input (:2754-2756),
  waere also von einer Entfernung der Auto-Kanten betroffen (Corner nur noch aus interaktiven
  Kanten, s. Abgrenzungs-Befund).

### 4. B32-Wurzelursache (stale Eckpunkt-Marker)

Corner-Marker sind eigenstaendige Ein-Punkt-`ccPointCloud`s OHNE jede Lineage-/UID-Kopplung an
die Kanten, die sie begruendet haben: `createCornerEntity()` speichert nur die drei
Quell-NAMEN (:1077-1079, `kMetaSourceA/B/C` als Strings) -- keine Kanten-UIDs, keine
Quell-UIDs. Entfernt/ersetzt werden sie ausschliesslich im Block durch (a) den naechsten
Compute-Relations-Lauf (:2854-2866), (b) eine Corner-Stage (:2760-2774) oder (c) Undo
(:2098-2119). Zwei Manifestationen:

1. **Ueberleben:** Verschwindet eine Auto-Kante auf anderem Weg (Nutzer loescht die Polyline im
   DB-Tree; Geste ersetzt sie), passiert mit den zugehoerigen Markern NICHTS -- kein Hook, keine
   Kopplung. Der Marker steht stale im Baum, bis irgendein Blockersatz laeuft.
2. **Wiedererscheinen:** Jede Corner-Stage rechnet die Corner aus der aktuellen Geometrie bzw.
   den noch vorhandenen Kanten-Entities neu, und `computeCornerPoints()`s Gate 2 verlangt nur
   2 von 3 Paar-Kanten (`RelationEngine.cpp:545-559`) -- ein Corner, dessen "dritte" Linie der
   Nutzer entfernt hat, wird also legitim NEU erzeugt (Compute Relations rechnet die geloeschte
   Paar-Relation sogar komplett neu aus der Flaechengeometrie, :2899). Genau das beobachtete
   "Marker erscheinen wieder auf bereits entfernten Linien".

Die B32-Fehlerklasse verschwindet mit R18 automatisch, WENN die Compute-Relations-Marker
entfallen -- fuer die verbleibenden (Close-Corner-)Corner haengt das Verhalten von der
Optionswahl ab.

### STOPP-Begruendung und Optionen (Entscheidung Planungsebene)

P04-STOPP-Bedingung woertlich erfuellt: der DXF-Export braucht die Auto-Kanten-Entities (und
die ausschliesslich auto-getaggten Corner-Marker) als Datenquelle; ersatzlose Entfernung
verloere Exportinhalte (EDGES-Layer nur noch Gesten-Kanten, CORNERS-Layer dauerhaft leer).

1. **Option (a) -- Kantendaten intern behalten, Export rechnet live (EMPFOHLEN):**
   Compute Relations erzeugt keine Entities/Anzeige mehr; `onExportDxfRequested()` rechnet die
   Kanten-/Corner-Daten zum Exportzeitpunkt frisch aus der aktuellen Selektion
   (`RelationEngine::computeRelations()` + `computeCornerPoints()`, dieselben Aufrufe wie
   :2899/:2909 -- die Engine-Mathematik bleibt ohnehin). Export verliert NICHTS und wird sogar
   korrekter (nie mehr stale Entities im DXF, dieselbe Fehlerklasse wie B32 auch im Export
   beseitigt). Close-Corner-Punkte: Corner-Stage auf interaktive Kanten beschraenken (Gate 2
   traegt das, s. Abgrenzung) -- Marker aus Gesten bleiben sichtbar. Aufwand: mittel; beruehrt
   `computeAndBuildResults()`, `onExportDxfRequested()`, `rebuildCornersFromExistingEdges()`.
2. **Option (b) -- Export auf Facet-Konturen umstellen:** EDGES-/CORNERS-Layer entfallen bzw.
   schrumpfen auf Gesten-Inhalte; OUTLINES/CSV bleiben. Einfachster Code, aber stille
   Formataenderung des R13-abgenommenen Exports -- Inhalte gehen wirklich verloren (genau das,
   wovor die STOPP-Bedingung schuetzt). Nur vertretbar, wenn Johannes den EDGES-/CORNERS-Layer
   explizit aufgibt.
3. **Option (c) -- Auto-Kanten nur ausblenden statt entfernen:** Entities + Maschinerie leben
   weiter (unsichtbar), Export unveraendert. Widerspricht der Nutzerentscheidung im Kern ("die
   Umrandung ... ist offensichtlich weniger fehleranfaellig") -- die fehleranfaellige
   Buchfuehrung (B32-Quelle) bliebe vollstaendig bestehen. Nicht empfohlen.

**Empfehlung: Option (a).** Sie erfuellt die Nutzerentscheidung (keine Auto-Entities in der
Szene), erhaelt den DXF-Export verlustfrei UND beseitigt die stale-Entity-Fehlerklasse auch im
Export. Zusaetzlich noetig (unabhaengig von der Option): Purge-Disziplin an den beiden
Blockersatz-Stellen (:2865, :2773) nachziehen; `projectPlan.md`-Invarianten ("Auto-Kanten/-Ecken
duerfen deterministisch ersetzt werden") an das gewaehlte Design anpassen. Die 58 Engine-Tests
sind von allen Optionen unberuehrt (reine Mathematik-Tests auf `RelationEngine`/
`computeCornerPoints`, `tests/test_relation_engine.cpp`; `test_dxf_csv_builder.cpp` testet nur
`buildFacetCsv`).

*(Historischer STOPP-Stand: die Pruefliste wurde von der Umsetzung geliefert, s. naechster
Abschnitt. Entscheidung der Planungsebene vom 2026-07-12: Option (a) freigegeben -- einzige
Option, die die Nutzerintention (keine Auto-Linien/Marker in der Szene) vollstaendig umsetzt,
OHNE den R13-abgenommenen DXF-Export-Umfang zu veraendern.)*

## R18 umgesetzt (Option a, 2026-07-13)

Alle Zeilenangaben: `TrimRelations/src/qPlaneRelations.cpp` bzw. `TrimRelations/include/
qPlaneRelations.h` auf diesem Stand.

### Szene (Compute Relations)

- `computeAndBuildResults()` erzeugt keine Auto-Kanten-Entities mehr: der Tabellen-Loop zaehlt
  `hasEdge`-Relations nur noch (`edgeCount`), statt `createEdgeEntity()` aufzurufen
  (.cpp:2964-3001); die Inline-Corner-Erzeugung ist ersetzt durch einen Aufruf der
  Gesten-Corner-Stage NACH `attachResultsRoot()` (.cpp:3019-3026) -- damit loescht ein
  Compute-Relations-Lauf die Close-Corner-Punkte nicht mehr ersatzlos (der Auto-Sweep entfernt
  sie weiterhin im Block, die Stage baut sie sofort aus den interaktiven Kanten neu).
- Bestandsszenen-Bereinigung: der bestehende Auto-Blockersatz entfernt Alt-"IntersectionEdge"-
  und Alt-Corner-Entities beim naechsten Lauf, jetzt MIT `purgeEntityFromTrackedState()`
  (.cpp:2912-2918); ebenso die Corner-Ersetzung in der Stage (.cpp:2817-2819).
- Statuszeile/Konsole: Wortlaut "N entities, M pairs, K edges, C corners." UNVERAENDERT --
  die Zahlen beschreiben jetzt BERECHNETE Geometrie (Klassifikation), was das Glossar bereits
  deckt ("Relation ... optionally with a computed edge"); Kommentar .cpp:2964-2970.

### Close-Corner-Punkte (gewaehlter Weg, Begruendung)

**Gewaehlt: Corner-Stage auf interaktive Kanten beschraenken** (`rebuildCornersFromExistingEdges()`
liest NUR noch `findInteractiveGroup(root)`, .cpp:2793-2800; Signatur non-const wegen Purge,
.h:158-166, .cpp:2779). NICHT gewaehlt: neue Provenienz-Markierung `Source=interactive` fuer
Gesten-Corner. Begruendung: (1) Eine interactive-Markierung haette die Corner aus dem
"deterministisch ersetzbar"-Pool genommen -- dann braeuchten sie eigene Pflege-/Undo-/
Stale-Louesungen (genau die B32-Fehlerklasse, nur verschoben); (2) der Undo-Pfad
(.cpp "clear every auto corner under the root") und die Ersetzungsmaschinerie funktionieren
unveraendert weiter; (3) B32 ist so by construction unmoeglich: ein Corner-Marker entsteht
ausschliesslich aus im Baum LEBENDEN interaktiven Kanten (2-von-3-Gate,
`RelationEngine.cpp:545-559`), und jede corner-veraendernde Aktion ersetzt den ganzen Pool.
Close Corner erzeugt 2-3 interaktive Kanten je Geste -- sein Punkt besteht das Gate also immer.

### DXF-Export (verlustfrei, live)

- `onExportDxfRequested()`: EDGES-Teil 1 = Gesten-Kanten weiterhin aus ihren DB-Entities
  (Filter jetzt NUR "InteractiveEdge", beide Ablageorte gescannt, .cpp:2306-2343); EDGES-Teil 2
  + CORNERS = live gerechnet mit EXAKT der Klassifikations-Pipeline aus
  `computeAndBuildResults()` (excludePairs aus aufgeloesten interaktiven Kanten,
  `computeRelations()` + kombinierter `computeCornerPoints()`-Schritt inkl. Kantenverlaengerung,
  .cpp:2345-2410). Namensschemata identisch zu den frueheren Entities ("Edge A ∩ B",
  "Corner A ∩ B ∩ C").
- **Aequivalenz-Nachweis:** (1) Pipeline-Identitaet -- dieselben Engine-Aufrufe mit denselben
  Parametern (`m_dialog->relationParams()`) und derselben excludePairs-/Combined-Logik, die
  vor R18 die Entities erzeugte, deren Geometrie der Export las; (2) Koordinaten -- die
  frueheren Auto-Entities trugen keinen Global Shift (`createEdgeEntity()`/
  `createCornerEntity()` setzten keinen), ihr `toGlobal3d()` war also die Identitaet; das
  direkte Schreiben der live-Werte ist numerisch identisch (Kommentar .cpp:2350-2352);
  (3) Inhalt nach frischem Compute-Relations-Lauf damit deckungsgleich, bei veralteter Szene
  KORREKTER als vorher (nie mehr stale). Bewusste Abweichungen: Alt-"IntersectionEdge"-
  Entities aus Bestandsszenen werden nicht mehr exportiert (stale by definition), und der
  Export verlangt keinen vorherigen Compute-Relations-Lauf mehr (root == nullptr zulaessig,
  `findInteractiveGroup(nullptr)` ist null-sicher, .cpp:1721-1726).
- CSV unveraendert (facet-basiert, kein Beruehrungspunkt).

### Sonstiges

- `createEdgeEntity()`: Default `interactive = false` entfernt (Parameter jetzt pflicht,
  .h:194-199, .cpp:1000-1001) -- jeder kuenftige Auto-Entity-Aufruf waere eine bewusste
  Entscheidung. Beide Bestandsaufrufer uebergeben bereits explizit `true`.
- Undo-Randfall (dokumentiert, kein Code): Undo einer PRE-R18-Geste, die eine Auto-Kante
  ersetzt hatte, stellt diese via Snapshot wieder her -- der naechste Compute-Relations-Lauf
  raeumt sie deterministisch ab (Bestandsszenen-Semantik).
- Tests: 58 Engine-Tests unveraendert gruen -- KEINE Testanpassung noetig, da sie
  ausschliesslich `RelationEngine`-Mathematik pruefen (Entity-Erzeugung war nie abgedeckt).
  Kein neuer CC-freier Baustein entstanden: die Live-Export-Berechnung ist reine
  Wiederverwendung bereits getesteter Engine-Aufrufe plus qCC_db-/Qt-Glue (Namen, DB-Lesen)
  -- fuer Glue existiert keine CC-freie Testinfrastruktur (bewusste Abgrenzung, s.
  DxfCsvBuilder-Header-Kommentar).
- Build/Test/Install-Nachweis (2026-07-13): `cmake --build ... --parallel` gruen
  (`qSemiAutoRecon.dll`, beide Test-Exes, `CloudCompare.exe`), `SeededPlanePluginTests` 12/12,
  `qPlaneRelationsTests` 58/58, `cmake --install` deployt `qSemiAutoRecon.dll`;
  Stale-DLL-Check: Install-`plugins/` enthaelt nur `qSemiAutoRecon.dll` (kein
  `SeededPlanePlugin.dll`/`qPlaneRelations.dll`).

### Manuelle Pruefung (R18)

Vorher: installierte qCC-Instanz mit diesem Stand starten (frisch installiert 2026-07-13).

1. **Keine Auto-Entities:** Szene mit >=3 sich schneidenden Flaechen, alle selektieren,
   Compute Relations. Erwartet: KEINE freistehenden Schnittlinien und KEINE Eckpunkt-Marker
   erscheinen; Ergebnistabelle und Statuszeile ("N entities, M pairs, K edges, C corners.")
   zeigen weiterhin plausible Zahlen (edges/corners koennen > 0 sein, obwohl nichts gezeichnet
   wird -- das ist die berechnete Klassifikation). Fehlschlag = Linien/Marker erscheinen doch,
   oder Tabelle/Statuszeile leer/falsch.
2. **Gesten unveraendert:** Pick & Trim (zwei Flaechen) und Close Corner (drei Flaechen)
   ausfuehren. Erwartet: Trim-Facets, interaktive Kanten UND der Close-Corner-Eckpunkt
   erscheinen wie bisher; danach ein Compute-Relations-Lauf laesst den Close-Corner-Punkt und
   die interaktiven Kanten STEHEN. Fehlschlag = Corner-Punkt fehlt nach der Geste oder
   verschwindet durch Compute Relations ersatzlos.
3. **Bestandsszenen-Bereinigung (B32-Nachweis):** Alte Szene mit vorhandenen Auto-Kanten +
   Markern laden (oder Stand vor diesem Build verwenden), Quellen selektieren, Compute
   Relations. Erwartet: Alt-Kanten UND Alt-Marker verschwinden vollstaendig, keine stale
   Marker auf entfernten Linien mehr, kein Crash (Purge-Disziplin). Fehlschlag = Altbestand
   ueberlebt oder Absturz beim Sweep.
4. **DXF-Gegenprobe (Aequivalenz):** In einer Szene mit frischem Compute-Relations-Lauf (vor
   diesem Build) einen DXF-Export ziehen und mit einem Export dieses Builds vergleichen
   (gleiche Selektion/Parameter). Erwartet: EDGES-/CORNERS-Layer inhaltlich aequivalent
   (gleiche Linien/Punkte, Namen "Edge/Corner ... ∩ ..."), OUTLINES/CSV identisch; zusaetzlich
   funktioniert der Export jetzt auch OHNE vorherigen Compute-Relations-Lauf. Fehlschlag =
   leere/fehlende EDGES- oder CORNERS-Layer bei Flaechen, die sich real schneiden.
5. **Undo/Redo nach Umbau:** Trim ausfuehren, Ctrl+Z, Ctrl+Y, danach Compute Relations.
   Erwartet: keine Geister-Entities (insb. keine wiederauferstandenen Auto-Kanten, die den
   Lauf ueberleben), Corner-Punkte konsistent zum Kantenbestand. Fehlschlag = verwaiste
   Entities im DB-Tree oder Crash.

## B28 erledigt (2026-07-13, P05-Session): doppelter Results-Root nach Projekt-Laden

**Ist-Mechanik (Ursache):** `SeededPlanePlugin::setActiveCloud(cloud)`
(`SeededPlanePlugin.cpp:237-283`) wird bei JEDER Aktivierung des Dialogs aufgerufen
(`activateForEmbedding()` :184), auch dann, wenn die selektierte Wolke bereits einen
zuvor gekeepten Results-Root als direktes Kind traegt (Projekt-Laden-Fall). Die Methode
setzte `m_planeResultsRoot` ueber `clearPlaneResults()` (:256) bedingungslos auf `nullptr`,
ohne zu pruefen, ob unter `cloud` schon ein Root haengt. Die beiden Fit-Stellen
(`fitSeedUnit()` :1135-1141, `refitAllSeeds()`-Pfad :1529-1534) legen bei
`if (!m_planeResultsRoot)` daraufhin IMMER einen neuen `ccHObject("SeededPlane Results")`
an -- der geladene, jetzt "verwaiste" Root bleibt als zweiter, plugin-unbekannter Knoten im
DB-Tree stehen. Grund, warum die Wiedererkennung ueberhaupt fehlschlaegt: V82
(`ccObject::fromFile()` vergibt neue Runtime-UIDs, `libs/qCC_db/src/ccObject.cpp`) -- selbst
wenn der Code eine alte UID/einen alten Zeiger gemerkt haette, waere der Vergleich nach dem
Laden nutzlos.

**Fix:** neue Methode `SeededPlanePlugin::findExistingResultsRoot(ccPointCloud* cloud)`
(`SeededPlanePlugin.cpp` nach `applyResultsRootMetadata()`, Header-Deklaration
`SeededPlanePlugin.h`). Scannt NUR die direkten Kinder von `cloud` (kein DB-weiter Scan --
ein Results-Root haengt laut den beiden Erzeugungsstellen immer direkt unter seiner
Quellwolke, nie tiefer verschachtelt) nach dem bereits vorhandenen, .bin-persistenten
Metadaten-Marker `kMetaCollectionType == "SeededPlaneResults"` (von
`applyResultsRootMetadata()` seit T15 ohnehin geschrieben -- kein neuer Key noetig).
`setActiveCloud()` ruft die Methode direkt nach `clearPlaneResults()` auf und adoptiert den
ersten Treffer in `m_planeResultsRoot`, statt threre auf `nullptr` zu belassen; die
Fit-Stellen greifen dank des bestehenden `if (!m_planeResultsRoot)`-Gates unveraendert
weiter neue Ergebnisse in den adoptierten Root ein. `m_planeEntitiesBySeed`/`ByGroup` bleiben
beim Adoptieren bewusst leer (die Seeds selbst werden nicht persistiert/neu geladen -- die
adoptierten Planes sind daher exakt so "untracked kept" wie nach einem frischen
`keepResults()`-Aufruf; nur neue Fits ab diesem Punkt populieren die Maps).

**Randfaelle (dokumentiert, laut P05 nur dokumentieren):**
- **Mehrere geladene Projekte mit je einem Results-Root unter derselben Wolke:** adoptiert
  wird der ERSTE Treffer in Kind-Reihenfolge (`getChild(0..n)`), alle weiteren bleiben
  unangetastet im Baum stehen (kein automatisches Zusammenfuehren/Loeschen). Deckt sich mit
  dem in P05 vorgegebenen Verhalten.
- **Root vom Nutzer umbenannt/verschoben:** Umbenennen ist unschaedlich (Erkennung laeuft
  ausschliesslich ueber Metadaten, nicht den Namen). Verschieben aus der Quellwolke heraus
  (neuer Elternknoten) macht den Root fuer `findExistingResultsRoot()` unsichtbar (Scan ist
  bewusst auf direkte Kinder beschraenkt) -- Konsequenz: das Plugin legt beim naechsten Fit
  einen NEUEN Root unter der Wolke an; der verschobene Alt-Root bleibt unangetastet stehen
  (kein Duplikat-Risiko fuer die Wolke selbst, aber zwei "SeededPlane Results"-Baeume im
  Projekt -- akzeptiert, kein UI-Vorgang dafuer vorgesehen).
- **Root vor dem naechsten Fit vom Nutzer geloescht:** kein neuer Schutz eingefuehrt (laut
  Auftrag nicht zu loesen, nur nicht zu verschlimmern -- Statusanalyse 2.2 bestaetigt: es
  gibt strukturell KEINEN Hook auf externe/qCC-seitige Loeschungen fuer Reiter 1, weder vor
  noch nach diesem Fix). `m_planeResultsRoot` haelt nach der Adoption denselben rohen
  `ccHObject*` wie nach einem plugin-eigenen `new`/`keepResults()`-Zyklus -- identische
  Lifetime-Disziplin, kein neues Risiko. Der geloeschte Zeiger wird beim naechsten Fit nicht
  dereferenziert, BEVOR ein neuer Root angelegt wird: `if (!m_planeResultsRoot)` greift nur,
  wenn das Feld tatsaechlich `nullptr` ist -- nach einer externen Loeschung waere es weiterhin
  ein (jetzt dangling) Nicht-Null-Zeiger. Das ist derselbe vorbestehende Zustand wie bei
  `m_captureWindow`/`m_selectedCloud` (Statusanalyse 2.2), keine Regression durch diesen Fix.
  Praktisch bleibt der akzeptierte Fallback aus dem gespeicherten Feedback gueltig: Geste
  abbrechen/Dialog neu oeffnen (setzt `m_selectedCloud` erneut, `findExistingResultsRoot()`
  liefert dann korrekt `nullptr`, da der geloeschte Knoten kein Kind mehr ist -- kein Crash,
  neuer Root entsteht wie beim Gegenprobe-Fall).

**Reiter-2-Befund (nur Doku, kein Mitfixen):** `qPlaneRelations` hat diese Fehlerklasse
NICHT. `qPlaneRelations::findExistingResultsRoot(ccHObject* parent)`
(`qPlaneRelations.cpp:1680-1697`) existiert bereits, exakt nach demselben Muster
(Metadaten-Marker `kMetaCollectionType == "RelationResults"`, Scan der direkten Kinder von
`commonParent`) und wird bei jeder Trim-/Corner-/Edge-Operation aufgerufen, BEVOR ein neuer
Root angelegt wird (Aufrufstellen u. a. `qPlaneRelations.cpp:970, 2304, 2897, 4232, 4660`).
Reiter 2 loest die V82-Konsequenz also bereits korrekt -- B28 war ausschliesslich ein Reiter-
1-Luecke (die Adoptionslogik fehlte nur in `SeededPlanePlugin::setActiveCloud()`, nicht als
Konzept im Projekt).

**Build/Test/Install:** `cmake --build ... --parallel` gruen (kein Fehler,
`qSemiAutoRecon.dll` neu verlinkt). `SeededPlanePluginTests`: 12/12 gruen.
`qPlaneRelationsTests`: 58/58 gruen (unveraendert, keine Regression). `cmake --install`
gruen. Stale-DLL-Check: `CloudCompare-install/CloudCompare/plugins/` enthaelt weiterhin nur
`qSemiAutoRecon.dll`. Kein neuer Unit-Test ergaenzt: `findExistingResultsRoot()` ist reine
`ccHObject`-Kind-Traversierung (qCC_db-gebunden, kein CC-freier Logik-Kern wie
`PlaneFitter`/`RegionGrower`) -- exakt dieselbe Begruendung, mit der das bereits bestehende
Pendant `qPlaneRelations::findExistingResultsRoot()` ebenfalls keinen dedizierten Unit-Test
hat.

### Manuelle Pruefung (B28)

Vorher: installierte qCC-Instanz mit diesem Stand starten (frisch installiert 2026-07-13).

1. Reiter 1: Seeds setzen, fitten, Keep Results. Projekt als .bin speichern.
2. qCC neu starten, Projekt laden, Plugin oeffnen (Wolke selektieren, Tab aktivieren), neuen
   Seed setzen, fitten, Keep Results.
3. Erwartet: GENAU EIN "SeededPlane Results (kept #N)"-Knoten unter der Wolke im DB-Tree;
   die neuen Ergebnisse liegen als zusaetzliche Kinder darin, kein zweiter
   "SeededPlane Results"-Knoten irgendwo im Baum. Konsole zeigt beim Oeffnen die Zeile
   "Adopted existing results root '...' under '...'.". Fehlschlag = zwei Results-Roots unter
   derselben Wolke, oder die Log-Zeile fehlt trotz vorhandenem Alt-Root.
4. Gegenprobe: frisches Projekt ohne geladenen Root, Seed fitten. Erwartet: Root wird wie
   bisher neu angelegt (keine "Adopted..."-Zeile, da kein Alt-Root existiert). Fehlschlag =
   kein Root entsteht oder eine falsche Adoptions-Meldung erscheint.
5. Randfall: nach Schritt 2 (adoptierter Root vorhanden) den Results-Root manuell im DB-Tree
   loeschen, DANACH einen weiteren Seed fitten. Erwartet: ein NEUER Root entsteht (Name
   wieder "SeededPlane Results", nicht "(kept #N)"), kein Absturz. Fehlschlag = Crash oder
   Zugriffsverletzung beim Fit nach der manuellen Loeschung.

## T27 umgesetzt (2026-07-13, P06-Session): Seed-Kugel-Farbmodus (RMS/Uniform) umschaltbar

**Auftrag:** `docs/prompts/P06-t27-seedkugel-farbmodus.md`. T26 (Live-RMS-Farbfeedback der
Seed-Kugeln) abschaltbar machen, als Vorstufe zum T28-Farbmodus-Selektor (Roadmap: Gruppe /
RMS / einfarbig / aus).

**Umgesetzt:**
- Neuer Enum `SeedSphereColorMode { RmsQuality, Uniform }`
  (`SeededPlanes/include/SeedVisualizationManager.h:14-27`) -- bewusst als eigener Typ (nicht
  `bool`) angelegt, damit T28 weitere Werte ERGAENZEN kann, ohne dass ein Aufrufer sein
  switch/if umbauen muss. `RmsQuality` = 0 = Default/heutiges T26-Verhalten.
- **Ein** Setter-Pfad Dialog -> Plugin -> Manager: `SeededPlaneDialog::sphereColorModeChanged(SeedSphereColorMode)`
  (`SeededPlaneDialog.h:93`, emittiert in `onSphereColorModeIndexChanged()`,
  `SeededPlaneDialog.cpp:435-440`) -> `SeededPlanePlugin::setSphereColorMode()`
  (`SeededPlanePlugin.cpp:1229-1237`) -> `SeedVisualizationManager::setColorMode()`
  (`SeedVisualizationManager.cpp:180-215`). Keine zweite Route.
- ComboBox "Sphere color mode" (`SeededPlaneDialog.cpp:149-158` Setup, Layout-Row
  `SeededPlaneDialog.cpp:189`) mit GENAU zwei Eintraegen: "Fit quality (RMS)" (Index 0,
  Default) und "Uniform" (Index 1).
  Kein dritter Modus, keine Persistenz (Default faellt bei jedem Dialog-Neuaufbau auf Index 0
  zurueck, wie gefordert).
- **Uniform-Farbe = `ccColor::white`**, belegt im Code (nicht geraten): jedes
  `ccDrawableObject` (Basis von `ccHObject`/`ccSphere`) initialisiert seine eigene
  `m_tempColor` im Konstruktor mit `setTempColor(ccColor::white, false)`
  (`libs/qCC_db/src/ccDrawableObject.cpp:33`) -- das ist exakt der Zustand, den die T26-Kugel
  haette, wenn sie nie eingefaerbt wuerde. Verifiziert per Git-History (`git show 18f95322 --
  '*SeedVisualizationManager.cpp'`): die `ccSphere` selbst ist eine reine T26-Neuerung (kein
  Vorgaengerobjekt mit eigener "alter" Farbe), daher ist die Objekt-Default-Temp-Color die
  einzig sinnvolle Referenz fuer "die Farbe von vor T26".
- Moduswechsel wirkt SOFORT auf alle vorhandenen Kugeln, ohne Geometrie-Neuaufbau:
  `SeedVisualizationManager::setColorMode()` iteriert `m_colorMarkersBySeed` und ruft pro
  Sphere `applyColorModeToSphere()` -> `sphere->setTempColor(...)`
  (`SeedVisualizationManager.cpp:222-235`), danach ein `m_root->redrawDisplay()`.
- Rueckkehr zu RMS-Farben auch fuer waehrend "Uniform" (re-)gefittete Seeds: `setSeedColorMarker()`
  cached die vom Plugin berechnete RMS-Farbe pro Seed-ID IMMER (`m_lastRmsColorBySeed`,
  `SeedVisualizationManager.cpp:90-97`), unabhaengig vom aktuell aktiven Modus -- ein Wechsel
  zurueck auf RmsQuality liest diesen Cache, statt zu raten oder stehenzubleiben. Ein neuer
  Seed, der WAEHREND Uniform gefittet wird, bekommt seine Kugel ueber denselben
  `setSeedColorMarker()`-Pfad -> `applyColorModeToSphere()` sofort uniform, nicht kurz
  RMS-gefaerbt (kein Zwischenzustand moeglich, da Erzeugung und Einfaerbung ein Aufruf sind).
- Aufrufer-Architektur unveraendert: `SeededPlanePlugin::rmsFeedbackColor()` (die
  RMS->Farbe-Berechnung) bleibt vollstaendig in `SeededPlanePlugin.cpp`, der Manager kennt nur
  Farben, keine RMS-Logik -- Modus-Entscheidung ist rein im Manager, keine Vermischung.

**Selbsttest:** Kein neuer Unit-Test. `SeedVisualizationManager`/`setColorMode()` ist
`ccSphere`/`ccHObject`-gebunden (qCC_db, kein CC-freier Logik-Kern wie `PlaneFitter`/
`RegionGrower`) -- dieselbe seit T26 etablierte Begruendung fuer den Testverzicht gilt
unveraendert fuer T27.

**Build/Test/Install:** `cmake --build ... --parallel` gruen (kein Fehler, nur eine
vorbestehende, unveraenderte MOC-Warnung zu `Q_INTERFACES`). `SeededPlanePluginTests`:
12/12 gruen (unveraendert). `qPlaneRelationsTests`: 58/58 gruen (unveraendert, kein
Regressions-Hinweis). `cmake --install` gruen. Stale-DLL-Check:
`CloudCompare-install/CloudCompare/plugins/` enthaelt weiterhin ausschliesslich
`qSemiAutoRecon.dll` (frisch installiert 2026-07-13).

**Notiz fuer T28:** Farbmodus-Enum vorbereitet fuer T28. `SeedSphereColorMode` liegt in
`SeedVisualizationManager.h` mit Kommentar, dass T28 nur Werte ergaenzt; die ComboBox-Row-
Index-zu-Enum-Zuordnung (`sphereColorMode()`/`onSphereColorModeIndexChanged()`,
`SeededPlaneDialog.cpp`) muesste beim Hinzufuegen weiterer Werte auf ein datengetriebenes
Mapping (statt der jetzigen `index == 1 ? Uniform : RmsQuality`-Kurzform) umgestellt werden,
sowie die Roadmap-Vorgabe "Gruppe / RMS / einfarbig / aus" gegen die Kugel-pro-Seed- (nicht
Kugel-pro-Gruppe-)Architektur abgeglichen werden -- aktuell faerbt eine Gruppe (T24) mehrere
Kugeln gleich, weil alle Members denselben RMS-Wert bekommen, nicht weil der Manager Gruppen
kennt.

### Manuelle Pruefung (T27)

Vorher: installierte qCC-Instanz mit diesem Stand starten (frisch installiert 2026-07-13),
Reiter 1 ("Seeded Planes") oeffnen, eine Wolke selektieren.

1. Mehrere Seeds mit unterschiedlicher Fit-Qualitaet setzen/fitten (z. B. einen sehr sauberen
   und einen verrauschten/schraeg sitzenden Seed). Erwartet: Kugeln zeigen die bekannten
   RMS-Farben (gruen/gelb/rot je nach RMS/NDT-Verhaeltnis), ComboBox "Sphere color mode" steht
   auf "Fit quality (RMS)" -- unveraendertes T26-Default-Verhalten. Fehlschlag = Kugeln bleiben
   weiss/einfarbig ohne Moduswechsel, oder die ComboBox fehlt/steht falsch.
2. ComboBox auf "Uniform" umschalten. Erwartet: ALLE vorhandenen Kugeln werden SOFORT
   einheitlich weiss/neutral, ohne dass ein neuer Fit noetig ist. Fehlschlag = Kugeln behalten
   ihre RMS-Farbe, oder nur ein Teil der Kugeln aendert sich.
3. Zurueck auf "Fit quality (RMS)" umschalten. Erwartet: die RMS-Farben kehren korrekt
   zurueck -- auch fuer Seeds, die waehrend der "Uniform"-Phase erneut gefittet wurden (z. B.
   per "Refit All"). Fehlschlag = eine Kugel bleibt weiss, oder zeigt eine falsche/vertauschte
   RMS-Farbe.
4. Bei aktivem "Uniform"-Modus einen NEUEN Seed setzen und fitten. Erwartet: die neue Kugel
   erscheint direkt uniform/weiss, ohne kurz RMS-gefaerbt aufzublitzen. Fehlschlag = die neue
   Kugel zeigt kurzzeitig oder dauerhaft eine RMS-Farbe.

## E1a umgesetzt (2026-07-13, P07-Session): `RelationEngine::isPointInsideConvexPolygon()` + Tests

**Auftrag erfuellt wie in P07 spezifiziert -- reiner Engine-Schritt, KEINE Aufrufer.** Neuer
oeffentlicher Query-Helfer in `RelationEngine` (`TrimRelations/include/RelationEngine.h` +
`src/RelationEngine.cpp`), der V70b's empfohlenes geometrisches Re-Scoping (Option i) fuer E1b
vorbereitet.

**Finale Signatur** (exakt wie in P07 vorgegeben):
```cpp
bool RelationEngine::isPointInsideConvexPolygon(const CCVector3d& point,
                                                 const std::vector<CCVector3d>& polygon3D,
                                                 double tolerance);
```

**Semantik-Entscheidungen** (im Header dokumentiert):
- Die Ebene wird NICHT uebergeben, sondern per Newell-Methode aus `polygon3D` selbst abgeleitet
  (neuer kleiner anonymer-Namespace-Helfer `computeNewellNormal()`, `RelationEngine.cpp`) --
  robust auch dann, wenn ein einzelnes Vertex-Triple zufaellig kollinear ist (anders als ein
  einfaches `cross(v1-v0, v2-v0)`). Rueckgabe `false`, wenn die akkumulierte Normale quasi-null
  ist (< 3 Punkte oder komplett kollineare Kontur) -- direkt die geforderte Degenerationssemantik.
- `point` wird in die so bestimmte Ebene projiziert; geprueft wird ausschliesslich die LATERALE
  Lage (2D-Kontur-Test in der Ebene), NIEMALS der Ebenenabstand -- ein Punkt weit ueber/unter der
  Ebene, aber lateral innerhalb, liefert bewusst `true` (Ebenenabstand ist E1b's Deviation-SF-
  Zustaendigkeit, s. V70b).
- Kanten-Vorzeichen-Pruefung exakt im Stil von `clipPolygon2D()` (`RelationEngine.cpp:276`,
  `cross2(edge, ...)`), aber orientierungsunabhaengig gemacht: da Facets ohne feste CW/CCW-
  Konvention gespeichert werden (wie im Rest der Datei), wird pro Kante das Vorzeichen gegen den
  projizierten Polygon-Schwerpunkt (garantiert innerhalb eines nicht-degenerierten konvexen
  Polygons) normalisiert, statt ein festes `keepSign` anzunehmen. Test `..._IrregularPentagon`
  verifiziert explizit, dass Winding-Order das Ergebnis nicht veraendert.
- `tolerance` wird pro Kante als reale Distanz in der Polygonebene angewendet (Kreuzprodukt durch
  die Kantenlaenge geteilt, nicht die rohe flaechenartige Kreuzprodukt-Groesse) -- Punkte auf der
  Kante/Ecke gelten als innen, kleine Ausreisser bis `tolerance` ebenfalls.
- Degeneriert (< 3 Punkte, kollineare Kontur, Nulllaengen-Kanten) -> `false`, kein Assert/Crash
  (`computeNewellNormal()`-Gate deckt alle Faelle ab).
- Keine neuen Includes, keine CC-/Qt-Abhaengigkeit -- Engine bleibt CC-/Qt-frei wie zuvor.

**Neue Testfaelle** (`TrimRelations/tests/test_relation_engine.cpp`, alle 7 aus P07 abgedeckt):
1. `RelationEngine_IsPointInsideConvexPolygon_ClearlyInsideAndOutside`
2. `RelationEngine_IsPointInsideConvexPolygon_OnEdgeAndOnVertex_CountsAsInside`
3. `RelationEngine_IsPointInsideConvexPolygon_ToleranceBand`
4. `RelationEngine_IsPointInsideConvexPolygon_TiltedPlane_ProjectionWorks`
5. `RelationEngine_IsPointInsideConvexPolygon_FarAbovePlane_LaterallyInside_StillTrue`
6. `RelationEngine_IsPointInsideConvexPolygon_Degenerate_ReturnsFalseNoCrash`
7. `RelationEngine_IsPointInsideConvexPolygon_IrregularPentagon` (inkl. Winding-Order-Gegenprobe)

**Testzahl: 58 -> 65 in `qPlaneRelationsTests.exe`** (alle alten 58 weiterhin gruen, s. u.).
`SeededPlanePluginTests.exe` unveraendert bei 12/12.

**Keine manuelle Pruefung noetig, Nachweis sind die neuen Engine-Tests** -- reiner Engine-Schritt
ohne UI-Wirkung, wie in P07 vorgegeben (keine Aufrufer in diesem Schritt; Konsum folgt in P08/E1b).

**Build-/Test-/Install-Nachweis (2026-07-13):**
- `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel` -- gruen.
- `qPlaneRelationsTests.exe`: **65/65** (58 bestehende + 7 neue E1a-Tests).
- `SeededPlanePluginTests.exe`: **12/12** unveraendert.
- `cmake --install` -- gruen; Stale-DLL-Check: nur `qSemiAutoRecon.dll` im Install-Plugins-Ordner
  (keine `SeededPlanePlugin.dll`/`qPlaneRelations.dll`-Reste), Zeitstempel bestaetigt frischen
  Install-Lauf.

## E1b umgesetzt (2026-07-13, P08-Session): Evaluation-Kern -- geometrisches Re-Scoping + `SASR_Deviation`-SF

**Auftrag erfuellt wie in P08 spezifiziert.** Neuer Unterordner `Evaluation/` (Analogie
`SeededPlanes/`/`TrimRelations/`), CC-armer Kern von der qCC_db-Anbindung getrennt, KEINE UI in
diesem Schritt (Aufruf-API fuer P09).

### Architektur

- **`EvaluationEngine`** (`Evaluation/include/EvaluationEngine.h` + `src/EvaluationEngine.cpp`) --
  komplett CC-/Qt-frei (nur `CCGeom.h` + Standardbibliothek, exakt das `RelationEngine`/
  `PlaneFitter`-Muster). Eine einzige Funktion, `EvaluationEngine::evaluateFacet(facetNormal,
  facetD, facetBoundary, candidates, params)`: pro Kandidatenpunkt Kontur-Test via E1a's
  `RelationEngine::isPointInsideConvexPolygon()` (konsumiert, nicht neu gebaut -- Include von
  `TrimRelations/include`, das bereits auf dem Target-Include-Pfad liegt, s. u.), dann bei
  Kontur-Treffer analytische vorzeichenbehaftete Ebenen-Distanz (`normal.dot(point) - d`, exakt
  `PlaneFitter.cpp:91`-Formel) gegen `params.maxDistance` (Betrag) gegatet. Liefert
  `EvaluationResult` (Metriken RMS/Mean-vorzeichenbehaftet/Max-betragsmaessig/Count + eine
  `EvaluationPointResult`-Liste mit `candidateId` + `signedDistance` je Treffer). Degenerierte
  Eingaben (leere Kandidatenliste, entartete Kontur, Null-Normale, `maxDistance <= 0`) liefern
  `count == 0` und eine leere Ergebnisliste -- niemals Crash/Assert, RMS/Mean/Max bleiben bei 0.0
  (NICHT NaN -- Begruendung im Header: erspart jedem Aufrufer einen NaN-Guard vor der Anzeige).
- **`EvaluationAdapter`** (`Evaluation/include/EvaluationAdapter.h` + `src/EvaluationAdapter.cpp`)
  -- der EINZIGE qCC_db-/qCC-gebundene Teil. Eine Funktion,
  `EvaluationAdapter::evaluateSelectedFacets(facets, dbRoot, params, app)`:
  a. Facet-Ebene + AKTUELLE Kontur via `PlanarEntityAdapter::fromFacet()` (TrimRelations,
     konsumiert -- umgeht `ccFacet::getSurface()` wie dokumentiert, kein neuer Umgehungscode).
  b. Quellwolken-Ermittlung: vollstaendiger DB-Baum-Scan ab `dbRoot`, standalone re-implementiert
     nach dem `collectObstructingClouds()`-MUSTER (`qPlaneRelations.cpp`, PRIVATE Methode -- daher
     Muster, nicht Code, wiederverwendet, wie im Auftrag verlangt). Schliesst BEIDE
     Ergebnis-Teilbaeume aus: `PlaneRelations.CollectionType == "RelationResults"` UND (neu
     gegenueber dem urspruenglichen Prompt-Text, s. Kontext-Update) `SeededPlane.CollectionType ==
     "SeededPlaneResults"` -- der SeededPlane-Results-Root traegt einen ANDEREN Metadaten-Key als
     der PlaneRelations-Root (`SeededPlane.CollectionType` vs. `PlaneRelations.CollectionType`,
     beide code-verifiziert in `SeededPlanePlugin.cpp:73/1608` bzw. `qPlaneRelations.cpp:111`),
     beide Schluessel-Wert-Paare werden separat geprueft.
  c. Octree-Vorfilter: `ensureCloudOctree()`-MUSTER (`SeededPlanePlugin.cpp:572-598`) standalone
     re-implementiert (gleiche Begruendung wie b: PRIVATE Methode auf `SeededPlanePlugin`).
     Kugelabfrage um die Facet-Bounding-Sphere (Mittelpunkt = Boundary-Centroid, Radius = groesster
     Centroid-Abstand eines Boundary-Punkts -- bewusst simpel/leicht ueberdimensioniert, da nur
     Vorfilter vor dem exakten Test in (d), keine Korrektheitsfrage).
  d. Je Kandidat: `EvaluationEngine::evaluateFacet()`-Aufruf, Ergebnis auf die urspruengliche
     Quellwolke + deren Punktindex zurueckgemappt (`candidateId` als flacher Index in eine
     Origin-Seitentabelle, die Engine selbst kennt weder Wolken noch SF-Indizes).
  e. SF-Schreiben: `SASR_Deviation` (Name in `EvaluationAdapter::kDeviationScalarFieldName`
     exportiert, damit P09 ihn nicht dupliziert), T2-Muster
     (`getScalarFieldIndexByName()`/`addScalarField()`), **voller NaN-Reset EINMAL pro Lauf UND
     Wolke** (nicht pro Facet -- s. NaN-Sektion unten), dann Werte setzen, `computeMinAndMax()` +
     `setSymmetricalScale(true)` + `setCurrentDisplayedScalarField()` + `showSF(true)` EINMAL am
     Lauf-Ende je beruehrter Wolke (V70c/`qM3C2Process.cpp:1104-1116`-Praezedenzfall, exakt dieses
     Muster, nicht neu erfunden).
  f. Rueckgabe: ein `FacetEvaluationOutcome` (Facet-Zeiger + Quellwolke + Metriken) je Eingabe-Facet
     in Eingabereihenfolge -- auch fuer Facets mit `count == 0` ("kein Punkt im Scope" ist ein
     gueltiges, berichtetes Ergebnis, keine Auslassung).

### NaN-Reset-Semantik (verbindlich, im projectPlan.md verankert)

Wie in P08 verlangt zuerst als Entscheidung dokumentiert: **volle Neuberechnung je Lauf.** Jede in
einem Aufruf beruehrte Quellwolke bekommt ihr `SASR_Deviation`-SF EINMAL zu Laufbeginn komplett auf
`NAN_VALUE` zurueckgesetzt (nicht pro Facet -- das wuerde within desselben Laufs bereits
geschriebene fruehere Facets im selben Aufruf wieder loeschen), danach werden nur die Punkte der
AKTUELL uebergebenen Facets neu befuellt. Punkte eines in einem FRUEHEREN Aufruf ausgewaehlten,
jetzt aber nicht mehr uebergebenen Facets behalten ihren alten Wert also NICHT. Satz im
`projectPlan.md`-Abschnitt "Evaluation-Reiter: fachlicher Rahmen" verankert (Teil dieses Commits).

### CMake / Testort-Entscheidung (begruendet, wie im Auftrag verlangt)

**Eigener Ordner `Evaluation/tests/` (nicht TrimRelations-Suite-Erweiterung).** Begruendung:
`EvaluationEngine.cpp` konsumiert `RelationEngine.h`/`.cpp` bereits als Cross-Modul-Include (wie
`EvaluationAdapter.cpp` `PlanarEntityAdapter.h` konsumiert) -- ein eigenes Test-Executable
(`EvaluationEngineTests`, `Evaluation/tests/CMakeLists.txt`) kompiliert `EvaluationEngine.cpp` +
`../../TrimRelations/src/RelationEngine.cpp` als eigene TUs (gleiches Prinzip wie
`SeededPlanePluginTests`, das `PlaneFitter.cpp`/`RegionGrower.cpp` direkt aus `../src` linkt) --
KEIN Verlinken gegen den Plugin- oder den `qPlaneRelationsTests`-Build noetig. Eine Erweiterung der
TrimRelations-Suite haette eine neue Modul-Abhaengigkeit in der FALSCHEN Richtung eingefuehrt
(TrimRelations haette dann Evaluation-Header gekannt) und wuerde das M3-Test-Naming
(`qPlaneRelationsTests`, exec-Name-unveraendert-Regel) fuer einen fachlich fremden Test
verunreinigen. Der neue Ordner ist minimal (nur ein weiteres `TestRunner.h` + `main.cpp`, identisch
zu den beiden bestehenden Kopien -- Repo-Praezedenzfall "eigene TestRunner.h-Kopie pro Modul, nicht
geteilt", s. `projectPlan.md` T10) und foegt sich exakt in die bestehende Drei-Modul-Struktur
(`SeededPlanes/`, `TrimRelations/`, `Evaluation/`) ein.

### Tests (`Evaluation/tests/test_evaluation_engine.cpp`, 8 Faelle, davon 2 "kein Punkt im Scope")

1. `EvaluationEngine_EvaluateFacet_ContourInsideOutside_ExactMetrics` -- Kontur-Gate, exakte
   RMS/Mean/Max-Werte gegen Handrechnung.
2. `EvaluationEngine_EvaluateFacet_DistanceThreshold_ExcludesFarPoint` -- Distanzschwelle schliesst
   einen lateral innerhalb liegenden, aber zu weit entfernten Punkt aus.
3. `EvaluationEngine_EvaluateFacet_NoCandidates_EmptyMetricsNoCrash` -- **kein Punkt im Scope**
   (leere Kandidatenliste): Metriken 0/leer, kein Crash.
4. `EvaluationEngine_EvaluateFacet_AllCandidatesOutsideContour_EmptyMetricsNoCrash` -- **kein
   Punkt im Scope** (Kandidaten vorhanden, alle ausserhalb der Kontur): identisches Verhalten wie
   Fall 3.
5. `EvaluationEngine_EvaluateFacet_DegenerateBoundary_EmptyResultNoCrash` -- entartete Kontur
   (< 3 Punkte).
6. `EvaluationEngine_EvaluateFacet_DegenerateNormal_EmptyResultNoCrash` -- Null-Normale, kein
   Crash/Div-durch-0.
7. `EvaluationEngine_EvaluateFacet_ZeroMaxDistance_ExcludesNonZeroDistancePoints` --
   `maxDistance == 0`-Grenzfall (nur exakt auf der Ebene liegende Punkte ueberleben).
8. `EvaluationEngine_EvaluateFacet_TiltedPlane_SignedDistanceMatchesAnalyticFormula` -- gekippte
   Ebene (nicht achsenparallel), Vorzeichen-Korrektheit gegen Handrechnung.

`EvaluationAdapter` (Octree-/SF-/DB-Scan-Anbindung) ist qCC_db-gebunden -> nicht automatisiert
testbar, wie im Auftrag vorgesehen -- kein Unit-Test dafuer, manuelle Pruefung folgt mit P09 (s.
u.).

**Testzahlen:** `EvaluationEngineTests.exe` **8/8** (neu). `qPlaneRelationsTests.exe` unveraendert
**65/65**. `SeededPlanePluginTests.exe` unveraendert **12/12**.

### Verdeckter Aufrufpfad

**Keiner angelegt.** P08 erlaubt einen optionalen, verdeckten Log-Aufrufpfad (z. B. hinter
`traceB27()`) fuer manuelles Vorab-Smoke-Testing, macht ihn aber nicht verpflichtend. Da
`EvaluationAdapter::evaluateSelectedFacets()` eine vollstaendige, sofort so nutzbare Aufruf-API
ist (keine Zwischenwrapper noetig) und P09 ohnehin die UI dafuer liefert, wurde kein solcher Pfad
eingebaut -- weniger Wegwerfcode, kein "vor dem Commit wieder raus"-Risiko.

### Manuelle Pruefung (E1b)

**Vollstaendige manuelle Pruefung folgt mit P09 (UI).** Kein Vorab-Smoke in dieser Session (s. o.,
kein verdeckter Aufrufpfad angelegt) -- der CC-freie Kern ist durch die 8 neuen Tests abgedeckt,
die qCC_db-Anbindung (`EvaluationAdapter`) hat keinen automatisierten Test und keinen manuellen
Smoke-Pfad in diesem Schritt.

### Build-/Test-/Install-Nachweis (2026-07-13)

- `cmake -S ... -B ...` (Re-Configure noetig: neue `CMakeLists.txt`-Dateien) -- gruen.
- `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel` -- gruen (nur
  die zwei vorbestehenden AutoMoc-Q_INTERFACES-Warnings, unveraendert seit M1).
- `SeededPlanePluginTests.exe`: **12/12**.
- `qPlaneRelationsTests.exe`: **65/65**.
- `EvaluationEngineTests.exe`: **8/8** (neu).
- `cmake --install` -- gruen. Stale-DLL-Check: nur `qSemiAutoRecon.dll` (frisch, Zeitstempel nach
  diesem Build) + `QCORE_IO_PLUGIN.dll` im Install-Plugins-Ordner, keine
  `SeededPlanePlugin.dll`/`qPlaneRelations.dll`-Reste.

### Naechster Schritt (Stand vor P09)

**E1b ist umgesetzt.** Naechster Schritt gemaess `docs/prompts/README.md`-Reihenfolge: P09 (E1c,
Evaluation-Reiter-UI, konsumiert `EvaluationAdapter::evaluateSelectedFacets()` erstmals, Kennzahlen-
Anzeige, CSV-Export, "Max distance"-Spinbox-Parameter).

Weiterhin unveraendert offen: die T27-Pruefliste ("Manuelle Pruefung (T27)") zusaetzlich zu
"Manuelle Pruefung (B28)" als naechster Nutzer-Schritt fuer die vorherigen Batches -- E1a/E1b
selbst brauchen laut P07/P08 keine manuelle Pruefung vor P09 (s. o.).

Ansonsten unveraendert: Johannes fuehrt die M2-P1-P4-Pruefliste durch (deckt bei P1/P4 den
SeededPlane-Teil der weiterhin offenen M1-P1-P4-Liste faktisch mit ab, s. o.), plus die
M3-P1-P2-Pruefliste oben. Bei Befund zu einem der vorherigen Batches: Minimalrepro, betroffene
Stelle, kleiner Fix-Task.

## E1c umgesetzt (2026-07-13, P09-Session): Evaluation-Reiter-UI -- E1 abgeschlossen

**Auftrag erfuellt wie in P09 spezifiziert.** Reiter 3 ("Evaluation") ist ab jetzt echter Inhalt
statt Platzhalter -- konsumiert `EvaluationAdapter::evaluateSelectedFacets()` (E1b) erstmals.

### Embed-Entscheidung: dritter, schlanker Controller (nicht Wrapper-direkt)

**Neuer `EvaluationController` (`Evaluation/include/EvaluationController.h` +
`src/EvaluationController.cpp`), analog zu `SeededPlanePlugin`/`qPlaneRelations` fuer ihre Tabs,
aber bewusst ein PLAIN `QObject` statt `ccStdPluginInterface`.** Begruendung:

- Die beiden Bestandscontroller sind volle `ccStdPluginInterface`-Subklassen nur deshalb, weil sie
  vor dem Merge JEWEILS EIN EIGENES Plugin waren (`QAction`/`getIcon()`/`getDescription()`/
  `Q_INTERFACES` sind Altlasten dieser Herkunft, s. M1-Abschnitt oben) -- fuer einen komplett NEUEN
  dritten Tab gibt es keinen entsprechenden Vor-Merge-Zustand nachzubilden.
  `ccStdPluginInterface`s Convenience bringt nur EINEN tatsaechlich genutzten Mehrwert
  (`m_app`/`setMainAppInterface()`), den ein simpler `ccMainAppInterface* m_app`-Member plus eigene
  `setMainAppInterface(ccMainAppInterface*)`-Methode identisch leistet, ohne die schwerere
  Basisklasse (inkl. `QAction`, Icon/Description-Overrides, die fuer einen reinen Tab-internen
  Controller nie gebraucht werden) mitzuschleppen.
  - **Wrapper-direkt (Alternative, verworfen):** haette `qSemiAutoReconPlugin::doAction()`/
    `setMainAppInterface()`/`onDialogAboutToClose()` mit Evaluation-spezifischer Logik
    (DB-Selektion filtern, `EvaluationAdapter` aufrufen, CSV-Dateidialog) direkt vollgestopft --
    verletzt die bestehende Architekturregel "Wrapper bleibt duenn/orchestrierend, Fachlogik lebt
    im jeweiligen Modul" (s. AGENTS.md-Architekturtabelle: SeededPlanePlugin/qPlaneRelations sind
    ebenfalls NICHT im Wrapper). Waere zudem inkonsistent mit der bestehenden Drei-Modul-Struktur
    (`SeededPlanes/`, `TrimRelations/`, `Evaluation/`, s. projectPlan.md-Architekturdiagramm) --
    Evaluation haette als einziges Modul keinen eigenen Controller gehabt.
- Der neue Controller bleibt bewusst schlank: `setMainAppInterface()`, `activateForEmbedding()`
  (KEIN Selektionsguard -- anders als die beiden Bestandscontroller, s. u.),
  `abortActiveGestureForTabSwitch()` (No-Op, s. u.), zwei private Slots fuer die Dialog-Signale.
- **`activateForEmbedding()` hat KEINEN Selektionsguard.** Die beiden Bestandscontroller lehnen die
  Embed-Anfrage ab, wenn die aktuelle Selektion ihren fachlichen Voraussetzungen nicht genuegt
  (SeededPlane: genau eine Punktwolke; qPlaneRelations: nicht-leere Selektion) -- Evaluation
  braucht keinen solchen Guard, weil die Facet-Quelle laut P09 explizit die Selektion **beim
  Compute-Klick**, nicht beim Embed-Zeitpunkt ist (P09 Punkt 2: "die AKTUELLE DB-Selektion beim
  Klick"). Ein leerer/facet-loser Selektionszustand beim ERSTEN `doAction()`-Klick blockiert die
  Tab-Einbettung also nicht -- das waere unnoetig restriktiv fuer einen Reiter, dessen einziger
  Zweck es ist, spaeter (nach Wechsel der Selektion) benutzt zu werden.

### `...EverEmbedded`-Muster und `onDialogAboutToClose()`-Randfall

Beide wie in P09 gefordert beachtet, drittes Analogon zu den beiden Bestandsflags:

- `qSemiAutoReconPlugin::m_evaluationEverEmbedded` (`include/qSemiAutoReconPlugin.h`), gesetzt in
  `doAction()` (`src/qSemiAutoReconPlugin.cpp`) sobald `m_evaluation->activateForEmbedding()` einen
  Widget-Zeiger liefert -- was WEGEN des fehlenden Selektionsguards oben **immer** der Fall ist,
  sobald `m_app` gesetzt ist (garantiert, da `doAction()` fruehzeitig auf `m_app` prueft). Der
  Evaluation-Tab wird also bei JEDEM `doAction()`-Aufruf eingebettet, nicht nur bedingt wie die
  beiden anderen -- das einzige Zwei-Zustands-Verhalten (guard erfuellt/nicht erfuellt), das die
  beiden Bestandsflags eigentlich absichern, existiert fuer Evaluation gar nicht. Das Flag bleibt
  trotzdem bestehen (statt es wegzulassen), damit `onDialogAboutToClose()`s drei Zweige weiterhin
  strukturell symmetrisch sind (leichter zu lesen/warten als ein Sonderfall "Evaluation ruft
  `activateForEmbedding()` ungated auf").
- `qSemiAutoReconPlugin::onDialogAboutToClose()` ruft `evaluationWidget->close()` genau wie bei den
  beiden anderen Tabs, gated durch `m_evaluationEverEmbedded` -- praktisch immer erfuellt (s. o.),
  aber der Guard schadet nicht und haelt den Code fuer alle drei Zweige identisch lesbar.
- `EvaluationDialog` ist wie `SeededPlaneDialog`/`PlaneRelationsDialog` ein `QDialog(parent,
  Qt::Tool)`, das NIE top-level `show()`t (nur per `insertTab()` eingebettet) -- exakt derselbe
  Reparenting-Effekt wie im AGENTS.md-Fakt "Tab-Embedding-Fakt (aus B31/P02)". Da dieser Tab
  keinen eigenen `isVisible()`-gegateten Shortcut hat (kein Interaktionsmodus, s. u.), war dieser
  Fakt fuer E1c nicht sicherheitsrelevant, aber die strukturelle Analogie ist vollstaendig.

### UI-Umfang (P09 Punkt 2, exakt wie gefordert, keine Erweiterung)

`EvaluationDialog` (`Evaluation/include/EvaluationDialog.h` + `src/EvaluationDialog.cpp`), im
selben Baustil wie `PlaneRelationsDialog` (QGroupBox fuer Parameter, `QFormLayout`, elidiertes
Statuslabel nach B26-Konvention):

- Facet-Quelle: KEINE eigene Verwaltungsliste -- `EvaluationController::onComputeRequested()`
  liest bei jedem Klick frisch `m_app->getSelectedEntities()`.
- "Max distance"-DoubleSpinBox (Meter, Default 0.05, 4 Nachkommastellen wie die aehnlichen
  TrimRelations-Spinboxen).
- "Compute distances"-Button.
- Kennzahlen-Tabelle: Name / Point count / RMS / Mean / Max (genau die 5 Spalten aus P09, keine
  weiteren -- insbesondere keine Coverage/Abdeckungs-Spalte, die `EvaluationMetrics` laut E1b
  bewusst nicht liefert).
- "Warn if RMS >"-DoubleSpinBox (Default 0.01); Aenderung loest sofort `refreshWarnHighlighting()`
  aus (kein separater Apply-Schritt) -- Zeilen mit `rms > threshold` bekommen einen hellroten
  Qt-Standard-Hintergrund (`QTableWidgetItem::setBackground()`), keine eigene Farbskalen-UI.
- "Export CSV..."-Button (deaktiviert bis die Tabelle mindestens eine Zeile hat).
- KEINE weiteren Parameter (P09-Abgrenzung: keine allgemeine Distanz-Konfigurations-UI). Der
  `contourTolerance`-Parameter aus `EvaluationParams` wird bewusst hartcodiert auf `0.0` gesetzt
  (kein UI-Feld dafuer -- P09 nennt nur "Max distance" als Parameter).

### Facet-Erkennung (P09 Punkt 2: "via PlanarEntityAdapter-Logik")

`EvaluationController::collectSelectedFacets()` (anonymer Namespace, `EvaluationController.cpp`)
ruft `PlanarEntityAdapter::collect(app->getSelectedEntities())` (bestehende rekursive
Selektions-/Dedup-Logik aus TrimRelations, WIEDERVERWENDET statt neu gebaut) und filtert das
Ergebnis auf `CC_TYPES::FACET`-Entities -- `ccPlane`-Treffer aus der Selektion werden still
ignoriert (die `EvaluationAdapter`-API aus E1b nimmt ausschliesslich `ccFacet*`; ein rohes,
ungetrimmtes `ccPlane`-Ergebnis aus Reiter 1 hat ohnehin keine echte Kontur, s. V70a).

### CSV-Export (P09 Punkt 2: DxfCsvBuilder-Konventionen pruefen und uebernehmen, nicht duplizieren)

`DxfCsvBuilder` (`TrimRelations/include/DxfCsvBuilder.h`) exportiert genau EINE Funktion
(`buildFacetCsv(const std::vector<PlanarSurface>&)`), deren feste Spaltenform (Support-Punkt,
Normale, Ebenen-Gleichung, variable Boundary-Punktliste) NICHT zur Kennzahlen-Tabelle dieses
Reiters passt -- kein wiederverwendbarer Formatierungs-Helfer auf oeffentlicher API-Ebene
vorhanden (die beiden Bausteine `formatReal()`/`csvQuote()` sind `DxfCsvBuilder.cpp`-lokal im
anonymen Namespace, nicht exportiert). Uebernommen wurden daher die KONVENTIONEN, nicht der Code
(kurze Literal-Duplizierung der beiden kleinen Helfer in `EvaluationController.cpp`, exakt wie
`DxfCsvBuilder.cpp` selbst schon einen literal-duplizierten `formatReal()` gegenueber
`qPlaneRelations.cpp` hat -- dokumentiertes Repo-Praezedenzmuster, s. `DxfCsvBuilder.h`s eigener
Kommentar "duplicated literal on purpose"):
- Volle Rundtrip-Praezision (`std::setprecision(17)`), Dezimalpunkt (kein lokalisiertes Komma).
- RFC-4180-Quoting: Name-Spalte immer in Anfuehrungszeichen, interne Anfuehrungszeichen verdoppelt.
- UTF-8/Byte-genauer Schreibvorgang ueber `QFile::write(csv.data(), csv.size())` auf den
  `std::string`-Ergebnispuffer (identisch zu `onExportDxfRequested()`s CSV-Companion-Schreibpfad
  in `qPlaneRelations.cpp`).
- Spalten: `Name,FacetUID,PointCount,RMS,Mean,Max` -- Tabellenspalten PLUS Facet-UID (P09-Vorgabe),
  UID als zusaetzliche Spalte statt Tabellenspalte (P09 nennt sie nur fuer den CSV-Export, nicht
  fuer die Bildschirmtabelle -- Facet-Name reicht dort zur Orientierung, gleiche Konvention wie
  `PlaneRelationsDialog`s Tabelle, die ebenfalls keine UID-Spalte zeigt).
- `QFileDialog::getSaveFileName()`-Muster identisch zu `onExportDxfRequested()` (Abbruch ohne
  Statusmeldung, Erfolg/Fehler jeweils mit einer).

### Statuszeile (P09 Punkt 3)

`EvaluationController::onComputeRequested()` setzt nach jedem Lauf
`"Evaluated %1 facet(s) against %2 point(s)."`, wobei `%2` die SUMME der In-Scope-Punktzahlen ueber
alle Facets dieses Laufs ist (nicht die Gesamtpunktzahl der gescannten Szene -- waere hier nicht
aussagekraeftig, der ganze Sinn des Scopings ist ja, dass der Grossteil der Szene NICHT im Scope
liegt). Zusaetzlich in die CC-Konsole gespiegelt (`m_app->dispToConsole()`, Praefix
"[EvaluationController]", gleiches Muster wie `qPlaneRelations::logToConsole()`).

### Fehlerpfade (P09 Punkt 5)

- Leere Selektion / Selektion ohne Facets: `collectSelectedFacets()` liefert eine leere Liste ->
  `onComputeRequested()` setzt eine Statuszeilen-Meldung ("select at least one facet first"),
  leert die Tabelle, kein Dialog/keine MessageBox, kein Abbruch/Crash.
  **Wichtig fuer die manuelle Pruefung:** `PlanarEntityAdapter::collect()` schliesst
  `ccPlane`-Treffer NICHT aus (nur `ccFacet` wird von `collectSelectedFacets()` nachtraeglich
  herausgefiltert) -- eine Selektion aus ausschliesslich `ccPlane`-Ergebnissen (Reiter 1, ungekeept
  oder gekeept, aber nie getrimmt) fuehrt also zu genau diesem Fehlerpfad, nicht zu einem
  Crash/einer Sonderbehandlung.
- Quellwolke nicht gefunden: bereits auf `EvaluationAdapter`-Ebene (E1b) abgefangen --
  `FacetEvaluationOutcome.metrics.count == 0` fuer das betroffene Facet, die Tabelle zeigt eine
  Zeile mit "Point count" 0 statt den Gesamtlauf abzubrechen (E1b-Verhalten, hier nur konsumiert,
  nicht neu implementiert).

### Tab-Wechsel-Guard (P09 Punkt 4)

**Kein Interaktionsmodus noetig -- STOPP-Bedingung trat NICHT ein.** Der Evaluation-Tab hat nur
Buttons/Spinboxen/eine Tabelle, kein Picking, keine GL-Fenster-Signalverbindung, keinen
`QShortcut`. `EvaluationController::abortActiveGestureForTabSwitch()` ist dementsprechend ein
reiner No-Op (nur zur strukturellen Symmetrie mit den beiden anderen Controllern vorhanden, s.
Header-Doc-Kommentar) -- `SemiAutoReconDialog::leavingEvaluationTab()`/`qSemiAutoReconPlugin::
onLeavingEvaluationTab()` existieren rein aus Konsistenzgruenden mit den beiden Bestandssignalen,
loesen aber praktisch nichts aus. Nichts kann beim Tab-Wechsel haengen bleiben, weil nichts
gestartet wird.

### Geaenderte/neue Dateien

Neu:
- `Evaluation/include/EvaluationDialog.h`, `Evaluation/src/EvaluationDialog.cpp`
- `Evaluation/include/EvaluationController.h`, `Evaluation/src/EvaluationController.cpp`

Geaendert:
- `Evaluation/include/CMakeLists.txt`, `Evaluation/src/CMakeLists.txt` (neue Dateien ergaenzt)
- `include/qSemiAutoReconPlugin.h`, `src/qSemiAutoReconPlugin.cpp` (dritter Controller, dritte
  `...EverEmbedded`-Flag, `onLeavingEvaluationTab()`, `onDialogAboutToClose()`-Erweiterung)
- `include/SemiAutoReconDialog.h`, `src/SemiAutoReconDialog.cpp` (`embedEvaluationTab()`,
  `leavingEvaluationTab()`-Signal, dritter Platzhalter durch echten Inhalt ersetzbar)
- `docs/projectPlan.md` (Evaluation-Abschnitt "implementiert (E1a-E1c)", Architekturdiagramm,
  Migrationsplan-Eintrag, neuer "Stand 2026-07-13 (E1c)"-Absatz)
- `AGENTS.md` (M2-Platzhalterhinweis auf "Reiter 3 implementiert" korrigiert)

Kein CSV-Format-Unit-Test ergaenzt (P09-Selbsttest-Bedingung "falls als reine String-/
Format-Logik geschnitten"): der CSV-Baustein ist NICHT als eigenstaendiges, Qt-/qCC-freies Modul
geschnitten (anders als `DxfCsvBuilder`), sondern lebt inline im Qt-gebundenen
`EvaluationController` -- exakt dieselbe Situation wie `qPlaneRelations::onExportDxfRequested()`s
eigener CSV-Companion-Schreibpfad, der ebenfalls keinen eigenen Unit-Test hat (nur `DxfCsvBuilder`
selbst ist testbar und bleibt es).

### Build-/Test-/Install-Nachweis (2026-07-13)

- `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel` -- gruen (ein
  Fehler zwischenzeitlich: fehlendes `#include <QMainWindow>` in `EvaluationController.cpp` fuer
  `m_app->getMainWindow()`, sofort behoben, danach sauberer Build ohne neue Warnings).
- `SeededPlanePluginTests.exe`: **12/12** unveraendert.
- `qPlaneRelationsTests.exe`: **65/65** unveraendert.
- `EvaluationEngineTests.exe`: **8/8** unveraendert (`EvaluationDialog`/`EvaluationController` sind
  qCC_db-/Qt-UI-gebunden, kein automatisierter Test moeglich, wie
  `PlaneRelationsDialog`/`qPlaneRelations` auch keinen haben).
- `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` -- gruen. Stale-DLL-
  Check: NUR `qSemiAutoRecon.dll` (frisch, Zeitstempel nach diesem Build) im Install-Plugins-Ordner
  von `CloudCompare-install/CloudCompare/plugins/`, keine `SeededPlanePlugin.dll`/
  `qPlaneRelations.dll`-Reste.

### Manuelle Pruefung (E1c) -- DER E1-GESAMTNACHWEIS

1. **Durchstich Reiter 1 -> 2 -> 3:** Wolke laden, Reiter 1 ("Seeded Planes"): Seed setzen, fitten
   (ODER direkt eine bestehende Flaeche verwenden). Reiter 2 ("Trim & Relations"): diese Flaeche
   (oder zwei Flaechen) trimmen (Pick & Trim), sodass ein getrimmtes Facet entsteht. Das getrimmte
   Facet selektieren (DB-Baum-Klick). Reiter 3 ("Evaluation"): "Compute distances" klicken.
   Erwartet: kein Crash, Statuszeile aktualisiert sich, Tabelle bekommt eine Zeile.
2. **SF-Anzeige nur im Scope:** Nach Schritt 1 die Quellwolke ansehen (Scalar-Field-Ansicht ist
   bereits aktiviert -- `showSF(true)` laeuft automatisch). Erwartet: `SASR_Deviation`-SF aktiv,
   symmetrische Farbskala um 0 (blau-weiss-rot-artig, CC-Standardrampe); NUR Punkte innerhalb der
   getrimmten Facet-Kontur sind eingefaerbt, der Rest der Wolke ist NaN/grau. Fehlschlag: die
   GESAMTE Wolke ist eingefaerbt, oder die Faerbung reicht ueber die getrimmte Kontur hinaus in den
   abgeschnittenen Bereich.
3. **Getrimmter Bereich ohne Werte (P3-Kriterium):** den Teil der Original-Punktwolke, der beim
   Trim in Schritt 1 ABGESCHNITTEN wurde, gezielt ansehen (z. B. durch Rotieren/Zoomen auf den
   Rand). Erwartet: dort NaN/grau, keine Deviation-Werte -- die AKTUELLE (getrimmte) Kontur zaehlt,
   nicht die urspruengliche Facet-Ausdehnung vor dem Trim.
4. **Tabelle plausibel + Warnfaerbung:** Kennzahlen-Tabelle zeigt Name/Point count/RMS/Mean/Max mit
   plausiblen Werten (RMS/Mean/Max nahe 0 fuer eine gut sitzende Ebene, Point count > 0). "Warn if
   RMS >" auf einen sehr kleinen Wert setzen (z. B. 0.0001, kleiner als die angezeigte RMS) ->
   Erwartet: die Zeile bekommt sofort einen hellroten Hintergrund (ohne erneuten Compute-Klick,
   `refreshWarnHighlighting()` reagiert live auf die Spinbox). Schwelle wieder hochsetzen ->
   Faerbung verschwindet wieder.
5. **Zweitlauf-NaN-Reset:** eine ANDERE Facet-Auswahl treffen (z. B. ein zweites, raeumlich
   getrenntes Facet selektieren, das erste NICHT mitselektieren) und erneut "Compute distances"
   klicken. Erwartet: die Scope-Punkte des ERSTEN Laufs sind jetzt wieder NaN/grau (kompletter
   Reset, keine additiven Reste aus dem vorherigen Lauf) -- nur die Punkte des NEUEN Laufs sind
   eingefaerbt. Fehlschlag: die alten Werte bleiben zusaetzlich zu den neuen sichtbar.
6. **CSV-Export:** "Export CSV..." klicken, Speicherort waehlen, Datei in Editor/Excel oeffnen.
   Erwartet: Spalten `Name,FacetUID,PointCount,RMS,Mean,Max`, Werte stimmen mit der Tabelle
   ueberein (RMS/Mean/Max auf 17 Stellen Praezision, Tabelle zeigt nur 4 -- das ist beabsichtigt,
   keine Diskrepanz), Facet-Name in Anfuehrungszeichen. Fehlschlag: fehlende/vertauschte Spalten,
   Werte weichen von der Tabelle ab (ausser der erwarteten Rundungsdifferenz), Datei laesst sich
   nicht oeffnen (Encoding-Problem).
7. **Tab-Wechsel-Matrix:** waehrend/nach einem Compute-Lauf zwischen allen drei Reitern hin- und
   herwechseln (1->2->3->1->3->2 usw.), inkl. mitten in einem Reiter-1-Seed-Capture oder einer
   Reiter-2-Pick&Trim-Geste zu Reiter 3 wechseln. Erwartet: nichts haengt, kein Interaktionsmodus
   bleibt aktiv, keine GL-Fenster-Verwirrung, Reiter 1/2 brechen ihre Gesten wie gewohnt ab (B30/
   V61-Verhalten unveraendert), Reiter 3 selbst hat ohnehin nichts abzubrechen.
8. **Fehlerpfad -- nichts selektiert:** DB-Selektion aufheben (Klick auf leeren Bereich im
   DB-Baum), Reiter 3, "Compute distances" klicken. Erwartet: Statuszeile zeigt eine saubere
   Meldung ("select at least one facet first" o. ae.), Tabelle bleibt leer, KEIN Crash, KEINE
   MessageBox/kein Dialog-Popup.

**Fehlschlag-Kriterien (E1-Gesamtnachweis):** irgendeiner der obigen 8 Punkte weicht vom
"Erwartet"-Verhalten ab. Bei Fehlschlag: Minimalrepro (welcher Schritt, welche Szene), betroffene
Datei/Methode falls erkennbar, kleiner Fix-Task fuer die naechste Session.

### Naechster Schritt

**E1 (E1a-E1c) ist damit vollstaendig abgeschlossen.** Kein weiterer E1-Nachfolge-Task in
`docs/prompts/README.md` (P09 war der letzte Eintrag der Tabelle). Ggf. Upstream-RFC nach
Fertigstellung (s. `projectPlan.md` "Vision") -- liegt bei der Planungsebene/Johannes, kein
Sonnet-Auftrag.

Weiterhin unveraendert offen (unabhaengig von E1): die T27-Pruefliste, M1/M2-P1-P4-Listen,
M3-P1-P2-Liste (s. jeweils oben) -- alle warten auf Johannes' manuelle qCC-Durchfuehrung.

## Icon-Formalie erledigt (2026-07-13, Batch-Session Task 1)

Upstream-Formalie Nr. 2 aus `statusAnalysis-2026-07-11.md` Abschnitt 5 (Plugin-Icon war
Fremdpfad-Verweis auf `plugins/example/ExamplePlugin/images/icon.png`) behoben: Johannes hat
`plugins/core/Standard/qSemiAutoRecon/images/icon.png` (64x64 PNG, verifiziert) abgelegt;
`qSemiAutoRecon.qrc` verweist jetzt lokal (`<file alias="images/icon.png">images/icon.png</file>`,
vorher relativer Pfad in den ExamplePlugin-Baum). `info.json`s `"icon": ":/CC/plugin/
qSemiAutoRecon/images/icon.png"` bleibt unveraendert gueltig (Alias identisch). CMakeLists.txt
hat keinen weiteren Icon-Verweis (nur die `.qrc` bindet das Bild ein). Build-Nachweis: rcc lief
neu (`qrc_qSemiAutoRecon.cpp` neu generiert, enthaelt keinen `ExamplePlugin`-Verweis mehr),
`qSemiAutoRecon.dll` neu verlinkt (Zeitstempel 02:22 -> 10:53, Groesse 676352 -> 677888 Bytes),
`cmake --install` deployt dieselbe DLL nach `CloudCompare-install/CloudCompare/plugins/
qSemiAutoRecon.dll` (identischer Zeitstempel/Groesse, kein Stale-DLL-Risiko -- nur ein Install-Ziel).

## R19/B33 umgesetzt (2026-07-13, Batch-Session Task 2): DXF-Export in mm + $INSUNITS

**V-Schritt (Ist-Zustand vor dem Fix, verifiziert):** `DxfExporter::WriteDxf()`
(`TrimRelations/src/DxfExporter.cpp`) schrieb alle Koordinaten ROH in Projekteinheit Meter
(EDGES/CORNERS/OUTLINES) und rief nur `dxf.writeHeader(*dw)` -- dxflibs Implementierung
(`libs/qCC_io/extern/dxflib/src/dl_dxf.cpp:2343-2374`) schreibt dabei ausschliesslich
`$ACADVER` (+ `$HANDSEED` ab AC1015), ihr eigener Kommentar laedt aber explizit dazu ein, direkt
danach (vor `dw->sectionEnd()`) weitere Headervariablen zu schreiben ("more variables can be
added after that by caller"). Ohne `$INSUNITS` ist die Datei einheitenlos. dxflib-API-Pruefung:
`DL_WriterA::dxfString(9, "$INSUNITS")` + `dxfInt(70, 4)` ist exakt das Muster, das dxflib selbst
fuer Headervariablen nutzt (gleiches Gruppencode-9/Wert-Schema wie `$HANDSEED`,
`dl_writer_ascii.cpp:101-116`); `4` = Millimeter (DXF-Standardkonvention). Wurzelursache damit
bestaetigt: Meter-Rohwerte + fehlende Einheitendeklaration; SolidWorks bietet beim Import keinen
Skalierungsfaktor an und interpretiert einheitenlose DXF nach Vorlagen-Default (beobachtet:
Zoll, Faktor ~39 zu klein), LibreCAD zeigt die Rohzahlen unabhaengig von der Einheit korrekt an.

**Global-Shift-Befund (dokumentiert, laut Auftrag NICHT gefixt):** alle drei Koordinatenquellen
laufen bereits VOR `WriteDxf()` durch `toGlobal3d()` (Gesten-Kanten:
`qPlaneRelations.cpp:2337-2338`; Facet-Konturen: `qPlaneRelations.cpp:2437`) bzw. sind seit R18
live-berechnete `RelationEngine`-Ergebnisse in genau dieser bereits-globalen `PlanarSurface`-
Repraesentation (`qPlaneRelations.cpp:2345-2352`s eigener Kommentar: die alten Auto-Edge/Corner-
Entities trugen nie einen Global Shift, `toGlobal3d()` war dort Identitaet -- die live-
berechneten Koordinaten sind numerisch identisch). Der Export selbst ist also bereits
Global-Shift-korrekt; offen bleibt nur die generelle R13-P2-Frage (aus P11-Prompt uebernommen,
nicht neu), ob irgendein Aufrufer-Pfad stellenweise lokale statt globale Koordinaten liefern
koennte -- dafuer wurde in dieser Session kein Gegenbeispiel gefunden, kein eigener Fix-Task
noetig, nur als offene Beobachtung vermerkt.

**Fix:** Ausschliesslich Schreibpfad-Transformation, Szene/DB unangetastet (Leitplanke 0.4):
- `TrimRelations/include/DxfUnits.h` (NEU, CC-/Qt-frei): `kMetersToMillimeters = 1000.0` (GENAU
  EINE Stelle fuer die Konstante) + `toMillimeters(CCVector3d)`. Bewusst NICHT in
  `DxfExporter.cpp` selbst isoliert (wie im Prompt als Konvention vorgeschlagen), sondern in
  einem eigenen CC-/Qt-freien Header, DAMIT die Konversion von `qPlaneRelationsTests` (68 Tests,
  s. u.) exercised werden kann -- `DxfExporter.cpp` selbst braucht dxflib/Qt und ist bewusst
  NICHT Teil dieser Test-Executable (deren eigene Doku-Konvention, s. `DxfCsvBuilder.h`).
  R16/P10 ist noch nicht umgesetzt (Prompt-Reihenfolge P11 vor P10), es gab also keine
  vorhandene Konstante zum Wiederverwenden.
- `DxfExporter.cpp`: `$INSUNITS`/`70`/`4` direkt nach `dxf.writeHeader(*dw)` (vor
  `dw->sectionEnd()`); alle drei Schreib-Loops (EDGES, CORNERS, OUTLINES) rufen
  `DxfUnits::toMillimeters()` auf die jeweilige(n) Koordinate(n), bevor sie an
  `dxf.writeVertex()`/`writePoint()` gehen -- ein einziger Funnel pro Layer, keine Duplikate.
- `DxfCsvBuilder.h`/`DxfExporter.h`: Doku-Kommentare ergaenzt (CSV bleibt Meter, DXF ist jetzt
  mm) -- KEINE CSV-Formataenderung (keine neue Spalte/Kommentarzeile, wie im Prompt gefordert).

**Nachweis $INSUNITS/x1000 (Stichprobe der ASCII-DXF-Ausgabe einer Mini-Szene):** da
`qPlaneRelationsTests` bewusst dxflib-/Qt-frei bleiben muss (kann `WriteDxf()` selbst nicht
direkt aufrufen), wurde `WriteDxf()` UNVERAENDERT ausserhalb des Repos (Scratchpad) mit `cl.exe`
gegen die bereits gebaute `dxflib.lib` + Qt6Core kompiliert und mit einer synthetischen
Mini-Szene aufgerufen (1 Kante 4,828 m entlang X -- die B33-Referenzlaenge --, 1 Corner-Punkt
(1,2,3) m, 1 quadratisches Facet 1x1 m). Ergebnis (echte, von der unveraenderten Produktivfunktion
erzeugte ASCII-DXF-Datei):
  - `9 / $INSUNITS / 70 / 4` im HEADER-Abschnitt vorhanden.
  - EDGES: Start `(0.0, 0.0, 0.0)`, Ende `(4828.0, 0.0, 0.0)` -- 4,828 m -> exakt 4828 mm.
  - CORNERS: `(1000.0, 2000.0, 3000.0)` -- (1,2,3) m -> exakt (1000,2000,3000) mm.
  - OUTLINES: Quadrat-Ecken `(0,0)/(1000,0)/(1000,1000)/(0,1000)` -- 1 m -> 1000 mm, alle 4
    Eckpunkte konsistent skaliert.
  Alle drei Layer konsistent x1000, keine Ausnahme. Dieser Nachweis lief AUSSERHALB des Repos
  (kein Commit, kein CMake-Eingriff) rein zur Verifikation -- die eigentliche Aenderung im Repo
  ist die oben beschriebene.

**Tests:** `DxfUnits_KnownLength_ScaledByExactly1000` (4,828 m -> 4828 mm, B33-Referenzfall),
`DxfUnits_AllThreeAxesScaled`, `DxfUnits_ScaleFactorIsExactlyOneThousand` (neu,
`TrimRelations/tests/test_dxf_units.cpp`) -- alle gruen, zusammen mit den bestehenden 65
`qPlaneRelationsTests` macht das 68/68. `SeededPlanePluginTests` 12/12, `EvaluationEngineTests`
8/8 -- alle drei Suiten unveraendert gruen nach dem Fix. Voller `cmake --build ... --parallel`
(ALL_BUILD) exit 0, `cmake --install` Zeitstempel/Groesse von Build- und Install-DLL identisch
(kein Stale-DLL-Risiko).

### Manuelle Pruefung (R19)

1. **SolidWorks-Referenzmass:** eine Szene mit einer bekannten Referenzkante (z. B. die
   4828-mm-Kante aus B33) exportieren, in SolidWorks importieren. Erwartet: die Kante misst in
   SolidWorks jetzt korrekt ~4828 mm (nicht mehr ~124 mm, kein Faktor ~39 mehr). Fehlschlag: jede
   Abweichung ausserhalb normaler Mess-/Rundungstoleranz.
2. **LibreCAD-Gegenprobe:** dieselbe Datei in LibreCAD oeffnen. Erwartet: dieselbe Kante misst
   weiterhin korrekt, jetzt als mm-Wert (vorher war es derselbe Zahlenwert, nur als Meter
   interpretiert) -- LibreCAD las vorher schon die Rohzahlen korrekt, das darf sich nicht
   verschlechtern.
3. **Alle drei Layer pruefen:** EDGES-, CORNERS- und OUTLINES-Layer jeweils stichprobenartig
   nachmessen (nicht nur die eine Referenzkante) -- alle muessen konsistent in mm vorliegen,
   keiner darf "vergessen" worden sein.
4. **CSV unveraendert Meter:** die begleitende CSV-Datei (falls "Export CSV" aktiviert) oeffnen
   und dieselben Werte wie VOR diesem Fix pruefen (Meter, keine Skalierung) -- die CSV-Spalten
   duerfen sich nicht geaendert haben (kein neues Format, keine neue Spalte).

## U1 umgesetzt (2026-07-13): Pluginfenster fix + Tabellen als Bedarfsfenster + Default-Position

### V-Schritt (Pflicht, vor jeder Codeaenderung durchgefuehrt)

**1. Groessen-Treiber je Reiter (verifiziert):**
- Reiter 1 (`SeededPlaneDialog`, `resize(760, 260)` bei `SeededPlaneDialog.cpp:63` vor dieser
  Aenderung): Haupttreiber war `m_seedTable` (`QTableWidget`, 6 gestretchte Spalten,
  `setMinimumHeight(180)` bei Zeile 73) im (vorher bereits collapsiblen) `m_detailsWidget`
  (Zeile 200-210 alt) samt `m_removeSeedButton`. Der `controlsLayout` (14-zeiliges
  `QFormLayout` mit allen Parametern) ist der eigentliche "Formular"-Teil und bleibt im
  Hauptdialog -- kein Bedarfsfenster-Kandidat (kein Tabellen-Widget, kein dominanter
  Platzverbrauch).
- Reiter 2 (`PlaneRelationsDialog`): Haupttreiber `m_table` (Relations-Tabelle, 7 Spalten,
  `setStretchLastSection`), bereits collapsible ueber `m_resultsToggleButton`/
  `setResultsExpanded()` (Zeile 293-298 alt) -- dieser Mechanismus wird durch das
  Bedarfsfenster ERSETZT, nicht ergaenzt. 5 `QGroupBox`en (Interactive/Display/History/
  Automatic/Export) bleiben im Hauptdialog.
- Reiter 3 (`EvaluationDialog`): Haupttreiber `m_table` (Kennzahlen, 5 Spalten,
  Warnfaerbung via `refreshWarnHighlighting()`), war NICHT collapsible (kein
  Toggle-Mechanismus vorhanden) -- direkter Umzug ins Bedarfsfenster ohne Vorstufe.

**2. DB-Tree-Dock-Geometrie:** Objektname **`DockableDBTree`**
(`qCC/ui_templates/mainWindow.ui:544`, `dockWidgetArea=1` == `Qt::LeftDockWidgetArea`,
NUR gelesen). Zugriffspfad vom Plugin aus (kein plugin-seitiges Interface dafuer vorhanden):
`m_app->getMainWindow()->findChild<QDockWidget*>("DockableDBTree")` -- kein bestehender
`findChild<QDockWidget*>`-Aufruf im gesamten Repo (neu, aber robust: Objektname liegt fest in
der `.ui`-Datei, kein generierter/berechneter Name). Fallback bei `nullptr` (Auftrag): linke
obere Ecke des Hauptfenster-Client-Bereichs (`mainWindow->mapToGlobal(QPoint(0,0))`).
Implementiert in `SemiAutoReconDialog::positionOverDbTreeSidebar()`.

**3. T28/P12-Wechselwirkung:** unproblematisch -- T28 erweitert laut P12-Prompt die
Seed-Tabelle (`m_seedTable`) selbst (weitere Spalten/Zeilen), nicht deren Container. Da die
Tabelle jetzt in `m_seedTableWindow` lebt (eigenstaendiges, groessenveraenderbares
`QDialog(this, Qt::Tool)`), zieht eine spaetere Erweiterung einfach mit um -- keine
Ruecksprache mit P12 noetig, kein Anpassungsbedarf in diesem Prompt selbst.

**4. Space-Guard-Regression bestaetigt (AGENTS.md `isAncestorOf`-Detail, Kernbefund dieser
Session):** `QWidget::isAncestorOf(child)` liefert laut Qt-Doku nur dann `true`, wenn beide
Widgets **im selben (Top-Level-)Fenster** liegen ("and both widgets are within the same
window") -- NICHT rein ueber die `parentWidget()`-Kette unabhaengig vom Fenster, wie man aus
dem Namen vermuten koennte. `SeededPlaneDialog::onSpaceShortcutActivated()` (vorher Zeile 455)
nutzte `m_seedTable->isAncestorOf(focused)` -- sobald `m_seedTable` in `m_seedTableWindow`
(eigenes Top-Level-Fenster) umzieht, waere dieser Check bei fokussierter Tabelle im
Bedarfsfenster faelschlich `false` gewesen (Space haette dort ungewollt Capture ausgeloest,
statt normale Tabellennavigation zuzulassen). GLEICHES Muster/GLEICHES Risiko zusaetzlich in
`PlaneRelationsDialog::onUndo/RedoShortcutActivated()` (`m_table->isAncestorOf(focused)`,
vorher Zeile 358/377) -- war im Auftrag nicht explizit genannt (Fokus lag auf Space/Reiter 1),
aber strukturell identisch, daher mitgefixt.

### Entscheidungen

**Tab-Wechsel-Groessenverhalten:** Fixierung auf das MAXIMUM der drei Reiter (nicht
"Groesse folgt aktivem Tab"). Begruendung: `QStackedLayout` (intern von `QTabWidget`
genutzt) liefert per Default bereits die MAXIMALE `sizeHint()` ueber alle Seiten, nicht nur
die der aktuellen -- das ist wohlbekanntes Qt-Verhalten (der Grund, warum ein gewoehnliches
`QTabWidget` beim Wechsel zu einer kleineren Seite traditionell NICHT sichtbar schrumpft; wer
das Gegenteil will, muss aktiv dagegen arbeiten). Ein `QLayout::SetFixedSize` auf
`SemiAutoReconDialog`s `mainLayout` (der nur den `QTabWidget` enthaelt) erreicht die
"Maximum"-Variante daher OHNE eigenen Code -- keine manuelle Groessen-Buchhaltung noetig, und
diese Variante wirkt ruhiger (kein Groessensprung bei jedem Tab-Klick), gerade weil das Fenster
laut Punkt 3 direkt neben der DB-Tree-Seitenleiste sitzt (ein springendes Fenster dort waere
besonders auffaellig). `setSizeConstraint(QLayout::SetFixedSize)` (statt hartem
`setFixedSize()`) wie im Auftrag bevorzugt -- die Groesse folgt weiterhin echten
Inhaltsaenderungen (laengere uebersetzte Labels etc.), ist aber nie durch Ziehen
veraenderbar. Dieselbe Technik (`setSizeConstraint(QLayout::SetFixedSize)` auf dem jeweiligen
`mainLayout`) wird in allen drei Tab-Dialogs selbst angewendet, nachdem deren Tabelle
ausgegliedert wurde.

**DB-Tree-Dock-Findung:** `findChild<QDockWidget*>("DockableDBTree")` auf
`m_app->getMainWindow()` (uebergeben als `parentWidget()` von `SemiAutoReconDialog`, gesetzt in
`qSemiAutoReconPlugin::ensureDialog()`). Position: `dbTreeDock->mapToGlobal(QPoint(0,0))` --
linke obere Ecke des Docks in globalen Bildschirmkoordinaten, direkt an `move()` uebergeben.
Fallback (Dock nicht gefunden ODER `parentWidget()` null): `mainWindow->mapToGlobal(QPoint(0,0))`
(linke obere Ecke des Hauptfenster-Client-Bereichs, wie im Auftrag vorgegeben).

**Space-Guard-Loesung:** Guard kennt das jeweilige Bedarfsfenster explizit (Auftragsvorschlag
"z. B. Guard kennt das Bedarfsfenster explizit" -- umgesetzt wie vorgeschlagen). Zusaetzliche
Bedingung `m_seedTableWindow && m_seedTableWindow->isAncestorOf(focused)` (analog fuer
`m_relationsTableWindow` bei Ctrl+Z/Ctrl+Y) neben der bestehenden `m_seedTable->isAncestorOf(...)`-
Pruefung -- beide Pruefungen zusammen decken sowohl "Bedarfsfenster nie geoeffnet" (Fenster ist
`nullptr`, zweite Bedingung kurzgeschlossen) als auch "Bedarfsfenster offen und Tabelle darin
fokussiert" (zweite Bedingung greift, wo die erste laut Qt-Doku nicht mehr greifen wuerde) ab.
`EvaluationDialog` hat keinen eigenen Shortcut mit Fokus-Guard (keine Aenderung noetig).

**Sitzungs-Groessenmerken der Bedarfsfenster:** keine eigene `QSize`-Buchhaltung -- alle drei
Bedarfsfenster (`m_seedTableWindow`/`m_relationsTableWindow`/`m_metricsTableWindow`) werden
lazily EINMAL erzeugt und danach nur versteckt/gezeigt (nie geloescht), exakt dasselbe
"Instanz bleibt fuer die Session am Leben"-Muster wie die drei Tab-Dialoge selbst
(`SeededPlanePlugin::activateForEmbedding()`) -- Qt behaelt die vom Nutzer gezogene Groesse
eines verstecken Widgets automatisch bei, solange dieselbe Instanz wiederverwendet wird. Keine
Persistenz ueber qCC-Sessions (Auftrag: bewusst nicht gefordert) -- als moegliche Ausbaustufe
notiert (z. B. `QSettings`-basiert, kein bestehendes Muster im Repo dafuer, s. V-Schritt).

**Default-Position "einmal pro Session":** `SemiAutoReconDialog::m_hasPositionedOnce` (bool,
Instanzmember) -- `showEvent()` positioniert nur beim ERSTEN `show()` dieser Dialog-INSTANZ
(die ueber die gesamte qCC-Sitzung hinweg wiederverwendet wird, s.
`qSemiAutoReconPlugin::ensureDialog()`). Jede weitere Aktivierung (`doAction()` erneut via
Menuklick) laesst die vom Nutzer verschobene Position unangetastet. Ein neuer qCC-Prozess
erzeugt zwangslaeufig eine neue `SemiAutoReconDialog`-Instanz (`m_hasPositionedOnce` startet
wieder bei `false`) -- keine Persistenz ueber Sessions ganz ohne Zusatzcode, wie gefordert.

### Umsetzung (Datei:Zeile)

- **`SeededPlanes/include/SeededPlaneDialog.h`:** `m_detailsToggleButton`/`m_detailsWidget`
  entfernt, ersetzt durch `m_showSeedTableButton` + `m_seedTableWindow` (neuer
  `QDialog*`-Member, ausfuehrlicher Klassenkommentar zur Lebensdauer). Neue private Methoden
  `ensureSeedTableWindow()`/`onShowSeedTableClicked()`, `setDetailsExpanded()` entfernt.
- **`SeededPlanes/src/SeededPlaneDialog.cpp`:** `resize(760, 260)` entfernt (Zeile 63 alt);
  `m_showSeedTableButton` ersetzt den Toggle-Button im Layout; `mainLayout->
  setSizeConstraint(QLayout::SetFixedSize)` neu; `ensureSeedTableWindow()` (T18-Muster,
  reparentet `m_seedTable` + `m_removeSeedButton` in ein neues `QDialog(this, Qt::Tool)`,
  `resize(640, 320)` initial, danach frei groessenveraenderbar); `onSpaceShortcutActivated()`
  Guard erweitert (`focusInSeedTableWindow`, s. o.); `closeEvent()` schliesst
  `m_seedTableWindow` explizit mit (V60b-Praezedenzfall, dieselbe Begruendung wie
  `qSemiAutoReconPlugin::onDialogAboutToClose()`).
- **`TrimRelations/include/PlaneRelationsDialog.h`:** `m_resultsToggleButton`/
  `setResultsExpanded()` entfernt, ersetzt durch `m_showRelationsButton` +
  `m_relationsTableWindow` + `onShowRelationsClicked()`/`ensureRelationsTableWindow()`.
- **`TrimRelations/src/PlaneRelationsDialog.cpp`:** analog zu SeededPlaneDialog --
  `mainLayout->setSizeConstraint(QLayout::SetFixedSize)` neu; `ensureRelationsTableWindow()`
  reparentet `m_table`; `onUndo/RedoShortcutActivated()` beide um
  `focusInRelationsTableWindow`-Bedingung erweitert; `closeEvent()` schliesst
  `m_relationsTableWindow` mit.
- **`Evaluation/include/EvaluationDialog.h`** / **`Evaluation/src/EvaluationDialog.cpp`:**
  `m_showMetricsTableButton` + `m_metricsTableWindow` + `ensureMetricsTableWindow()`/
  `onShowMetricsTableClicked()` neu; `closeEvent()` neu ueberschrieben (vorher keins noetig,
  da kein eigener Interaktionsmodus) -- schliesst `m_metricsTableWindow` mit;
  `mainLayout->setSizeConstraint(QLayout::SetFixedSize)` neu.
- **`include/SemiAutoReconDialog.h`** / **`src/SemiAutoReconDialog.cpp`:** `resize(800, 500)`
  entfernt; `mainLayout->setSizeConstraint(QLayout::SetFixedSize)` neu (Fixierung aufs
  Tab-Maximum, s. Entscheidung oben); `showEvent()` neu ueberschrieben +
  `positionOverDbTreeSidebar()` neu (DB-Tree-Dock-Suche + Fallback, s. o.);
  `m_hasPositionedOnce`-Member neu (Einmal-pro-Session-Guard).

### Build-/Testnachweis

`cmake --build CloudCompare-build --config Release --parallel` -- exit 0, keine Fehler (voller
Log auf Fehler/Failure-Muster durchsucht, keine Treffer ausser dem erwarteten "0 Error(s)").
`SeededPlanePluginTests.exe` **14/14** gruen (Testanzahl in `qSemiAutoRecon/SeededPlanes/tests/`
ist seit T25/B34 bereits auf 14 gewachsen, nicht mehr 12 wie in aelteren Prompt-Dokumenten
vermerkt -- keine Regression, reiner Dokumentationsstand-Unterschied, hier zur Vermeidung von
Verwirrung explizit festgehalten). `qPlaneRelationsTests.exe` **68/68** gruen (unveraendert seit
R19). `EvaluationEngineTests.exe` **8/8** gruen (unveraendert). Alle drei Suiten laufen aus den
AKTIVEN `qSemiAutoRecon/{SeededPlanes,TrimRelations,Evaluation}/tests/Release/`-Pfaden (die
parallel existierenden `plugins/core/Standard/{SeededPlanePlugin,qPlaneRelations}/tests/`-
Executables sind Altlasten eines frueheren, nicht mehr im aktiven CMake-Baum haengenden
Build-Vorlaufs -- nicht angefasst, nicht Teil dieses Nachweises).

`cmake --install CloudCompare-build --config Release` erfolgreich. Stale-DLL-Check:
`CloudCompare-install/CloudCompare/plugins/` enthaelt genau EINE `qSemiAutoRecon.dll`
(680960 Bytes, Zeitstempel identisch zur frisch gebauten Build-DLL) -- keine
`SeededPlanePlugin.dll`/`qPlaneRelations.dll` im Install-Verzeichnis gefunden, kein
Stale-DLL-Risiko.

### Manuelle Pruefung (U1)

Vorher: installierte qCC-Instanz mit diesem Stand starten (`CloudCompare-install/CloudCompare/
CloudCompare.exe`), eine Punktwolke laden und selektieren, Plugin ueber das Menu aktivieren.

1. **Default-Position + Fixgroesse:** Plugin oeffnen -- Fenster erscheint UEBER der
   DB-Tree-Seitenleiste (linke Fensterkante ueberlappt/deckt die Seitenleiste ab), 3D-Bereich
   ist frei sichtbar. Fenster laesst sich NICHT an einer Kante/Ecke in der Groesse ziehen
   (Cursor zeigt keinen Resize-Pfeil an den Raendern), aber per Titelleiste frei verschieben.
   Fehlschlag: Fenster ueberlappt den 3D-Bereich mittig/rechts, oder laesst sich doch
   groessenziehen.
2. **Position bleibt nach Re-Aktivierung:** Fenster verschieben, dann Plugin ueber
   Menueklick erneut aktivieren (z. B. nach Tab-Wechsel oder Schliessen+Wiederoeffnen
   INNERHALB derselben qCC-Sitzung, falls das Fenster nicht komplett neu erzeugt wird).
   Fehlschlag: Fenster springt zurueck an die DB-Tree-Position.
3. **Bedarfsfenster je Reiter:**
   - Reiter 1: "Show seed table..."-Button oeffnet ein separates, betiteltes
     ("Seed Table") Fenster mit der Seed-Tabelle + "Remove Seed"-Button. Seeds setzen
     (Capture), Tabelle aktualisiert sich weiterhin live; Zeile auswaehlen + Remove Seed
     funktioniert wie vorher. Fenster ist an allen Kanten resizebar.
   - Reiter 2: "Show relations..."-Button oeffnet "Plane Relations"-Fenster mit der
     Relations-Tabelle. Compute Relations ausloesen -- Tabelle befuellt sich im
     Bedarfsfenster.
   - Reiter 3: "Show metrics..."-Button oeffnet "Evaluation Metrics"-Fenster mit der
     Kennzahlen-Tabelle inkl. Warnfaerbung (RMS-Schwelle ueberschreiten -> Zeile rot).
   Fehlschlag: Button fehlt/tut nichts, Tabelle zeigt keine Daten, oder Interaktionen
   (Auswahl, Remove) funktionieren nicht mehr.
4. **Groesse bleibt in der Session:** eines der drei Bedarfsfenster groesserziehen,
   schliessen (X-Button), erneut ueber den zugehoerigen Button oeffnen -- Fenster erscheint
   wieder in der zuletzt gezogenen Groesse. Fehlschlag: Fenster faellt auf die
   Ausgangsgroesse (640x320) zurueck.
5. **Hauptdialog schliessen -> Bedarfsfenster schliessen mit:** mindestens ein
   Bedarfsfenster offen lassen, Hauptdialog (SemiAutoReconDialog) schliessen -- das
   Bedarfsfenster verschwindet ebenfalls (kein verwaistes Fenster bleibt sichtbar).
6. **Space-Guard im Seed-Tabellen-Fenster (kritischster Punkt):** Reiter 1 aktiv,
   "Show seed table..."-Fenster offen, in die Tabelle klicken (Fokus auf die Tabelle
   legen), dann Leertaste druecken. Erwartet: KEIN Seed-Capture-Toggle (Status/Button auf
   Reiter 1 aendert sich NICHT), Leertaste macht hoechstens normale Tabellennavigation.
   Danach: 3D-View oder den Hauptdialog (nicht die Tabelle) fokussieren, Leertaste erneut
   druecken -- Capture-Toggle funktioniert wie gewohnt (Button-Text wechselt zu
   "Stop Capture (Esc)"). Fehlschlag: Leertaste in der fokussierten Tabelle loest trotzdem
   Capture aus.
7. **Regressions-Smoke:** ESC-Leiter (Capture starten, Esc druecken -> Capture stoppt, Esc
   erneut -> Dialog schliesst NICHT unerwartet), Tab-Wechsel waehrend aktiver Seed-Geste
   (Geste bricht sauber ab, Statuszeile zeigt "Seed capture stopped (switched tab)."),
   Undo/Redo auf Reiter 2 (Ctrl+Z/Ctrl+Y, auch bei geoeffnetem Relations-Bedarfsfenster mit
   fokussierter Tabelle -- analog Punkt 6, sollte ebenfalls geblockt sein) -- alles
   unveraendert zum Vor-U1-Stand.

### Ausbaustufen (nicht umgesetzt, bewusst)

- Persistenz der Bedarfsfenster-Groessen UND der Hauptdialog-Position ueber qCC-Sessions
  hinweg (`QSettings`) -- Auftrag verlangt explizit "KEINE Persistenz ueber Sessions" fuer
  die Position; fuer die Bedarfsfenster-Groessen war Session-nah gefordert, nicht mehr.
  Kein bestehendes `QSettings`-Muster im Repo, muesste neu eingefuehrt werden -- bewusst
  nicht in diesem Task.

## B35 (2026-07-13, P16-Session): Mark Hole hinterlaesst keine Geometrie -- Ursache + Fix

**Auftrag:** `docs/prompts/P16-b35-markhole-keine-geometrie.md`. Nutzerbefund nach eigenem
Build/Test des R16-Stands: "Mark Holes hinterlaesst keine Geometrie" -- Klick im
Mark-Hole-Modus auf ein sichtbares Facet erzeugte keine Hole-Entities. Alle drei
Hypothesen (H-A leere/eingefrorene Kandidatenmenge, H-B unsichtbare Entities, H-C Klick
kommt nie an) am Code geprueft.

### H-C BESTAETIGT: PickingHub-Triangle-Pick trifft ccFacets ohne Polygon-Mesh nicht

- `handleMarkHolePick()` (`qPlaneRelations.cpp`, vor diesem Fix ab Zeile 4454) verliess
  sich ausschliesslich auf `pickedItem.entity` -- das Ergebnis von
  `ccPickingHub`/`ccGLWindowInterface::startCPUBasedPointPicking()` im Modus
  `POINT_OR_TRIANGLE_PICKING` (`startInteractiveMode()`, `qPlaneRelations.cpp:3246`).
  Dieser Pick-Modus trifft ausschliesslich TRIANGLE-Geometrie (Meshes).
- `ccFacet::createInternalRepresentation()` (`libs/qCC_db/src/ccFacet.cpp:311`) baut das
  Polygon-Mesh NUR, wenn `CCCoreLib::Delaunay2dMesh::Available()` true ist (CGAL-Build).
  **Dieser Build hat `CCCORELIB_USE_CGAL=OFF`** (verifiziert:
  `CloudCompare-build/CMakeCache.txt:40`) -- jeder `ccFacet`, der NICHT ueber diese
  Plugin-Klasse selbst erzeugt/wiederhergestellt wurde (die eigene
  `ensureFacetPolygonMesh()`-Fallback-Triangulierung ruft NUR
  `createTrimmedFacetEntity()`/`restoreDeletedFacet()` auf, `qPlaneRelations.cpp:1158`
  bzw. `:1362`), hat **ueberhaupt kein Polygon-Mesh** -- nur eine Kontur-Polyline.
- Konsequenz: ein Facet aus einer anderen Quelle (geladenes Projekt, qRANSAC_SD, oder
  schlicht ein Facet, das noch nie durch Pick & Trim/Close Corner gelaufen ist -- das
  Plugin ist laut `PlanarEntityAdapter.h` bewusst "quellenagnostisch") ist visuell
  sichtbar, aber fuer den Dreieck-Pick UNSICHTBAR -- ein Klick auf die sichtbare
  Facet-Flaeche liefert `pickedItem.entity == nullptr` (echter Miss, kein Bug im
  PickingHub selbst -- `ccPickingHub::processPickedItem()` emittiert
  `itemPicked` auch bei `nullptr`, das ist bereits korrekt verdrahtet, H-C betrifft
  also NICHT "Klick-Handler feuert nie", sondern "Klick trifft die falsche/keine
  Geometrie"). `handleMarkHolePick()` gab dafuer VOR diesem Fix bereits eine
  Statuszeilen-Meldung aus ("click missed a plane -- try again.") -- technisch also
  kein stilles Nichtstun, aber vom Nutzer leicht zu uebersehen (kleines Statuslabel,
  generische Meldung, exakt gleich wie ein echter Fehlklick) und ergibt in der Praxis
  "ich klicke aufs Facet und nichts passiert".

### H-A WIDERLEGT (fuer den Klick-Pfad) / praezisiert

- Die Ring-Vorschau (`updateHoleRingPreview()`, `qPlaneRelations.cpp:4191`) loeste die
  Kandidatenmenge bereits VOR diesem Fix live bei JEDEM Hover-Event ueber
  `PlanarEntityAdapter::collect(m_app->getSelectedEntities())` auf -- kein beim
  Dialog-Start eingefrorener Snapshot. H-A trifft also wortwoertlich NICHT zu.
- Praezisierung (der eigentlich relevante Bezug zu H-A): die Ring-Vorschau war (und ist)
  an die AKTUELLE SELEKTION gebunden, waehrend der Klick-Pfad (vor diesem Fix) komplett
  UNABHAENGIG von der Selektion war (PickingHub-Pick pickt jede Mesh-Geometrie, egal ob
  selektiert) -- diese Asymmetrie war Teil des Problems: der Ring haette (bei einem
  Mesh-losen Facet) ohnehin nie angezeigt, wenn das Facet nicht selektiert war, aber
  selbst bei korrekter Selektion aendert das nichts am Klick-Pfad-Miss, weil der
  Klick-Pfad die Selektion vorher gar nicht konsultierte.

### H-B WIDERLEGT

- `makeResultsGroup()` (`qPlaneRelations.cpp:758`) setzt bereits `setVisible(true)` +
  `lockVisibility(false)` (R9c/V2-Fix, gilt fuer `holeGroup`/`holesRoot`/`resultsRoot`
  gleichermassen). `ccPolyline`- und `ccDrawableObject`-Konstruktoren setzen
  standardmaessig `setVisible(true)` (`libs/qCC_db/src/ccPolyline.cpp:33`,
  `libs/qCC_db/src/ccDrawableObject.cpp:26`). `attachResultsRoot()` nutzt durchgehend
  `m_app->addToDB()` (denselben App-Helfer wie jede andere erfolgreich sichtbare Entity
  dieser Klasse, z. B. Kanten/Eckpunkte). Kein Befund einer unsichtbaren/nicht in den
  DB-Tree eingehaengten Geometrie -- wenn `createHoleEntity()` ueberhaupt aufgerufen
  wurde, war das Ergebnis stets sichtbar UND im Baum. Das reported Symptom
  "keine Geometrie" kam also nie ueber diesen Pfad zustande, weil er (mangels Treffer im
  Klick-Handler) in der Praxis nie erreicht wurde.

### Fix

`handleMarkHolePick()` (`qPlaneRelations.cpp`, ab `void qPlaneRelations::handleMarkHolePick`)
bekommt einen Fallback, WENN der PickingHub-Treffer keine gueltige Plane/Facet liefert
(`entity` null, point cloud, oder `PlanarEntityAdapter::fromEntity()` schlaegt fehl):
erneuter Ray-Ebenen-Schnitt (`RelationEngine::intersectRayWithPlane()`) UND
Konturtest (`RelationEngine::isPointInsideConvexPolygon()`) gegen
`PlanarEntityAdapter::collect(m_app->getSelectedEntities())` -- **dasselbe Muster, dieselbe
Kandidatenquelle wie die bereits bestehende Ring-Vorschau** (P16 Anforderung 2: "gegen den
AKTUELLEN Facet-Bestand aufloesen", kein neues Konzept). Der Strahl wird aus
`pickedItem.clickPoint` gebildet (derselbe Screen-Punkt, den auch der PickingHub-Pick schon
hatte). Bei Erfolg wird `entity`/`surface`/`centerOnPlane` auf den Fallback-Treffer
umgesetzt, danach laeuft der Rest der Funktion (Normalen-Orientierung, `createHoleEntity()`,
Statuszeile) unveraendert weiter -- dieselbe Erfolgs-Statuszeile
("Mark Hole: 'Hole NN' placed on '<Facet>'.") wie zuvor, unabhaengig davon, ueber welchen
der beiden Pfade das Facet aufgeloest wurde.

**Neue/geaenderte Statuszeilen-Meldungen** (beide Miss-Faelle jetzt UNTERSCHEIDBAR statt
einer einzigen generischen Meldung):

- `"Mark Hole: hit a point cloud -- pick a planar surface, or hide point clouds."`
  (unveraendert, PickingHub traf eine Punktwolke).
- `"Mark Hole: no planar entities selected -- select facet(s)/plane(s) before clicking."`
  (NEU) -- wenn weder der PickingHub-Treffer noch der Fallback etwas liefern konnte, WEIL
  ueberhaupt nichts Planares selektiert ist (`PlanarEntityAdapter::collect()` auf der
  aktuellen Selektion ist leer). Erklaert dem Nutzer den ECHTEN Grund (fehlende Selektion),
  statt "versuch's nochmal" zu sagen, wenn ein weiterer Versuch strukturell nicht helfen
  wuerde.
- `"Mark Hole: no planar entity under cursor -- click on a selected facet's surface."`
  (ersetzt die alte generische "click missed a plane -- try again.") -- wenn planare
  Entities selektiert sind, aber weder PickingHub noch der Ray-Fallback unter dem Cursor
  etwas trafen (echter Fehlklick daneben).
- Bestehende Erfolgsmeldung unveraendert:
  `"Mark Hole: '<Hole NN>' placed on '<Facet>'."`.

**traceB27-Diagnose im Klick-Pfad** (P16 Anforderung 3, `traceB27()`-Kanal wie ueberall
sonst in dieser Klasse): Eintritt (PickingHub-Rohtreffer + Klickposition), ob ueber
PickingHub oder Fallback aufgeloest, Fallback-Kandidatenzahl, Fallback-Ergebnis, finaler
Ausgang (No-op mit Meldungstext / `createHoleEntity()`-Fehlschlag / Erfolg mit
Hole-Gruppenname). Ermoeglicht bei einem weiteren Fehlschlag beim Nutzer die
Unterscheidung "kein Treffer ueberhaupt" vs. "Treffer, aber `createHoleEntity()` selbst
schlaegt fehl" ohne erneute Code-Analyse.

### R16b (Roadmap-Backlog-Notiz, P16 Anforderung 2)

In `docs/Roadmap.md` Abschnitt 3 (Phase 1) ergaenzt: optionale automatische
Loch-Detektion (Kandidaten-Vorschlaege statt reinem manuellem Klick) als spaetere,
nicht spezifizierte Ausbaustufe R16b -- ausdruecklich NICHT Teil dieses Fixes, nur
als Ein-Satz-Backlog-Eintrag notiert.

### Tests

Kein neuer Unit-Test -- die Aenderung ist reine Wiederverwendung bereits getesteter
Bausteine (`RelationEngine::intersectRayWithPlane()`,
`RelationEngine::isPointInsideConvexPolygon()`, `PlanarEntityAdapter::collect()`, alle
mit bestehender Testabdeckung) innerhalb eines Qt/PickingHub-gebundenen UI-Pfads
(`handleMarkHolePick()`), der wie die anderen beiden Gesten-Handler dieser Klasse nicht
isoliert ohne Qt-/GL-Fensterkontext testbar ist (gleiche Grenze wie bei Pick & Trim/
Close Corner, s. AGENTS.md Architekturregel). `qPlaneRelationsTests` bleibt **82/82**
gruen (keine Regressionen), `SeededPlanePluginTests` **27/27**, `EvaluationEngineTests`
**8/8**.

### Build-/Test-/Install-Nachweis (2026-07-13, B35)

`cmake --build CloudCompare-build --config Release --parallel` -- exit 0, keine neuen
Fehler/Warnungen. Testzahlen: `qPlaneRelationsTests.exe` 82/82,
`SeededPlanePluginTests.exe` 27/27, `EvaluationEngineTests.exe` 8/8. `tasklist` bestaetigte
VOR Build und VOR Install, dass keine `CloudCompare.exe` des Nutzers laeuft -- Install
daher NICHT uebersprungen: `cmake --install CloudCompare-build --config Release`
erfolgreich (exit 0). Stale-DLL-Check: `CloudCompare-install/CloudCompare/plugins/`
enthaelt genau eine `qSemiAutoRecon.dll` (757248 Bytes, frischer Zeitstempel), kein
`SeededPlanePlugin.dll`/`qPlaneRelations.dll`.

### Manuelle Pruefung (B35)

Vorher: installierte qCC-Instanz starten (`CloudCompare-install/CloudCompare/
CloudCompare.exe`).

1. **Standard-Repro (Facet OHNE Mesh, der eigentliche B35-Fall):** eine Punktwolke laden,
   per CloudCompare-Bordmittel (nicht diesem Plugin) ein `ccFacet` erzeugen (z. B.
   "Fit facet" auf einer selektierten Teilwolke) ODER ein Projekt mit einem bereits
   bestehenden Facet laden -- NICHT vorher durch Pick & Trim/Close Corner laufen lassen.
   Facet selektieren, Reiter 2 (Trim & Relations) oeffnen, "Mark Hole" klicken, auf das
   sichtbare Facet klicken. Erwartet: `Hole 01` erscheint ZUGEKLAPPT im Holes-Ordner UND
   sichtbar im 3D (Kreis, Zentrumspunkt, 20-mm-Linie). Fehlschlag: weiterhin keine
   Geometrie/keine erklaerende Meldung.
2. **Negativ-Pfad -- nichts selektiert:** Mark Hole aktivieren OHNE vorher etwas zu
   selektieren, auf ein Facet klicken. Erwartet: Statuszeile
   "Mark Hole: no planar entities selected -- select facet(s)/plane(s) before clicking."
   Fehlschlag: stilles Nichtstun oder generische "try again"-Meldung ohne Erklaerung.
3. **Negativ-Pfad -- daneben geklickt:** Facet selektieren, Mark Hole aktivieren, klar
   NEBEN das Facet (leerer Raum oder eine andere Wolke) klicken. Erwartet: Statuszeile
   "Mark Hole: no planar entity under cursor -- click on a selected facet's surface."
   Fehlschlag: stilles Nichtstun.
4. **Nutzer-Repro von 2026-07-13 nachstellen:** den Ablauf, der zuvor "keine Geometrie"
   ergab, wiederholen (Facet(s) per Trim erzeugen ODER direkt ein importiertes/
   Nicht-Trim-Facet verwenden, Mark Hole, Klick). Erwartet: Hole-Geometrie erscheint ODER
   eine der oben genannten erklaerenden Meldungen -- kein Fall mehr, in dem der Klick
   kommentarlos ins Leere laeuft.
5. **Ring-Vorschau weiterhin korrekt:** Cursor ueber ein selektiertes Facet bewegen (auch
   eines ohne Mesh) -- oranger Ring erscheint (unveraendert zu R16, betrifft die
   Vorschau nicht den Fix selbst, aber bestaetigt, dass Ring und Klick jetzt auf
   demselben Facet uebereinstimmen).
6. **DXF/CSV unveraendert:** mindestens eine ueber den Fallback-Pfad platzierte Bohrung
   exportieren (Export DXF...) -- HOLES-Layer + `_holes.csv` wie in der R16-Pruefliste
   Punkt 5 beschrieben.

## R16 umgesetzt (2026-07-13): Bohrungsmarker (Hole Markers)

Dritter exklusiver Interaktionsmodus in Reiter 2 (Trim & Relations), analog Pick & Trim/Close
Corner: "Mark Hole" platziert einen Bohrungsmarker (Kreis + Zentrumspunkt + 20-mm-Normalenlinie
Richtung Betrachter) auf einem Facet/einer Ebene, mit Cursor-Ring-Vorschau. Alle Zeilenangaben:
`TrimRelations/src/qPlaneRelations.cpp` bzw. `TrimRelations/include/qPlaneRelations.h` auf diesem
Stand.

### Gewaehlter Hover-/Ring-Weg (Zeit-Gate-Nachweis)

**Kein `ccPickingHub`-Pick pro Hover-Event** -- stattdessen direkte Ray-Ebenen-Schnitte
(`RelationEngine::intersectRayWithPlane()`, neu) gegen die Ebenen der aktuell SELEKTIERTEN
planaren Entities (`PlanarEntityAdapter::collect()`, dieselbe Menge wie Compute Relations/DXF-
Export), analog zum qBroom-Vorbild aus AGENTS.md ("Ebenen-Intersection statt Cloud-Pick"). Der
Klick-Strahl wird ueber `camera.unproject()` bei z=0/z=1 (`toCornerGLCoordinates()`) gebildet --
kein Octree, kein `pointPicking()`, kein async PickingHub-Roundtrip pro Bewegung, da die Anzahl
selektierter Facets typischerweise klein ist (billiger als jede Pick-Variante). Nur der Treffer
INNERHALB der Facet-Kontur zaehlt (`RelationEngine::isPointInsideConvexPolygon()`, mit
`proximityGate` als Toleranz wiederverwendet). Zeit-Gate von Anfang an eingebaut (P10-Vorgabe):
`m_holeRingPreviewThrottle` (`QElapsedTimer`), 30 ms (`kHoleRingPreviewMinIntervalMs`, dieselbe
Konstante wie `kSeedPreviewMinIntervalMs`-Praezedenz aus T4b) -- `updateHoleRingPreview()`
(.cpp, im Mark-Hole-Zweig von `onInteractiveMouseMoved()`) verwirft Events unterhalb des
Intervalls VOR jedem Ray-Ebenen-Test. `INTERACT_SIG_MOUSE_MOVED` additiv gesetzt/restauriert
ueber dieselbe `startInteractiveMode()`/`stopInteractiveMode()`-Maschinerie wie die beiden
Bestandsmodi -- kein separater Pfad. Ring-Overlay via `addToOwnDB()`/`setEnabled()`/Vertex-Update
(kein `setGLTransformation()`, da die Kreis-Geometrie selbst -- nicht nur ihre Position -- sich
mit der live editierbaren Durchmesser-Spinbox aendert; Vertices werden pro Update neu projiziert,
analog `updateOverlay()`s Rubberband-Technik).

### Interaktion (Reiter 2)

- Neuer Button "Mark Hole (Esc)" (`PlaneRelationsDialog`), dritte Zeile der "Interactive"-Gruppe,
  neben einer neuen "Hole diameter"-Spinbox (mm-Anzeige, Bereich 1-2000 mm, Default 100 mm,
  `PlaneRelationsDialog.cpp`s `makeHoleDiameterSpinBox()`). `holeDiameterMeters()` liest die
  Spinbox und konvertiert ueber `DxfUnits::millimetersToMeters()` -- die GENAU-EINE-Stelle
  (R19-Praezedenz) fuer die mm<->m-Umrechnung, jetzt beidseitig (`toMillimeters()` fuer den
  DXF-Export, `millimetersToMeters()`/`holeNormalLineLengthMeters()` neu fuer diese Richtung).
- `InteractiveGesture::MarkHole` als dritter Enum-Wert (`qPlaneRelations.h`). Exklusivitaet ueber
  dieselbe `stopInteractiveMode()`-vor-`startInteractiveMode()`-Disziplin wie Pick & Trim/Close
  Corner (`onMarkHoleButtonClicked()`, analog `onPickTrimButtonClicked()`/
  `onCloseCornerButtonClicked()`). Mark Hole ist ein EIN-Klick-Gesture -- kein Zwischenzustand
  "Geste abbrechen" (anders als die beiden Zwei-/Drei-Klick-Modi): ein zweiter Klick auf den
  Button waehrend aktivem Modus beendet ihn direkt.
- `abortActiveGestureForTabSwitch()` deckt Mark Hole automatisch mit ab -- die Methode ruft
  unveraendert `stopInteractiveMode()` auf, das ueber `m_interactiveModeActive` laeuft (kein
  gestenspezifischer Sonderfall im Tab-Wechsel-Pfad noetig, verifiziert).
- ESC-Leiter unveraendert: Stufe 1 (Geste abbrechen) ist fuer Mark Hole ein No-op auf
  Anker-Ebene (kein Anker existiert), Stufe 2 (`stopInteractiveMode()`) beendet den Modus wie bei
  den anderen beiden.
- Facet-Picks steigen zum Facet-Vorfahren auf (`resolveFacetAncestor()`, dieselbe Invariante wie
  Pick & Trim/Close Corner) -- sowohl im Klick-Handler (`handleMarkHolePick()`) als auch
  implizit im Ring-Hover (der direkt gegen `PlanarEntityAdapter::collect()`-Ebenen rechnet, keine
  Mesh-Kind-Picks involviert).

### Ergebnis-Entities und Metadaten (X0-Schnittstellen-Dokument)

Struktur: EIN "Holes"-Gruppenknoten direkt unter dem bestehenden Results-Root (Wiedererkennung
ueber `PlaneRelations.CollectionType == "HoleResults"`, `findOrCreateHolesRoot()`, analog
`findOrCreateInteractiveGroup()`s Metadaten-Erkennung statt Namenserkennung), darunter je
Bohrung eine Gruppe `Hole NN` (zweistellig, 1-basiert, `nextHoleNumber()` liest die aktuelle
Kinderzahl des Holes-Root -- keine separate Zaehler-Buchfuehrung, keine Neuvergabe bei
Loeschungen, T6-Praezedenz "keine Re-Nummerierung") mit drei Kind-Entities:
- `Hole NN Circle` -- geschlossene Polyline (32-Segment-Kreisapproximation, `buildCirclePolygon()`,
  neu, statisch, geteilt zwischen Platzierung und Ring-Vorschau) in der Facet-Ebene am Klickpunkt.
- `Hole NN Center` -- `ccPointCloud` mit einem Punkt (Zentrum), gleiche Darstellung wie
  Corner-Punkte (Groesse/Farbe `kCornerPointSize`/`kCornerColor`, magenta).
- `Hole NN Normal` -- offene 2-Punkt-Polyline, 20 mm lang (`DxfUnits::holeNormalLineLengthMeters()`,
  neue Konstante in `DxfUnits.h`, dieselbe isolierte Datei wie `kMetersToMillimeters`/
  `toMillimeters()`, R19-Vorgabe des Prompts explizit befolgt), Richtung
  `RelationEngine::orientNormalTowardViewer()` (neu, `RelationEngine.h/.cpp`) -- flippt die
  Facet-Normale bei Bedarf, sodass sie zur Kameraposition ZUM KLICKZEITPUNKT zeigt
  (`ccGLWindowInterface::getViewportParameters().getCameraCenter()`).

**Metadaten je Hole-Gruppe** (`PlaneRelations.*`-Namespace, wie ueberall in dieser Klasse):
- `PlaneRelations.SchemaVersion` -- wie bei jeder anderen Entity dieser Klasse.
- `PlaneRelations.Type` = `"Hole"` (neuer Wert im bestehenden Type-Key, unterscheidet von
  `InteractiveEdge`/`CornerPoint`/etc.).
- `PlaneRelations.HoleSourceFacetUniqueID` -- Lineage-UID des Quell-Facets ZUM
  PLATZIERUNGSZEITPUNKT (Rewrite-Anschluss s. u.).
- `PlaneRelations.HoleSourceFacetName` -- Anzeigename des Quell-Facets (informativ).
- `PlaneRelations.HoleCenterX/Y/Z` -- Zentrum in LOKALEN Koordinaten (derselben Frame wie die
  Kind-Entities' eigene Punkte -- Global-Shift-Konvertierung passiert erst beim DXF-/CSV-Export,
  wie bei den Gesten-Kanten auch).
- `PlaneRelations.HoleDiameter` -- Durchmesser in METERN (Projekteinheit).
- `PlaneRelations.HoleNormalX/Y/Z` -- die bereits Richtung-Betrachter orientierte Normale.

Zugeklappt eingefuegt (R17: `attachResultsRoot(holeGroup, holesRoot, /*autoExpand=*/false)`,
dieselbe Konvention wie eine getrimmte Facet-Kontur).

### UID-Rewrite-Anschluss (rewriteUidEverywhere-Muster aus R16, wie in der Roadmap referenziert)

**Kein STOPP noetig** -- der Anschluss blieb klein genug fuer eine direkte Umsetzung:
`rewriteUidEverywhere(oldUid, newUid)` (bestehende Methode, bisher nur fuer
Undo/Redo-Stack-Eintraege) bekommt einen zusaetzlichen Block: ein DB-weiter Scan (Metadaten-Suche
`PlaneRelations.Type == "Hole"`, analog dem bestehenden `collectObstructingClouds()`-Scan-Stil)
findet jede Hole-Gruppe, deren `PlaneRelations.HoleSourceFacetUniqueID` == `oldUid` ist, und
schreibt sie auf `newUid` um. Aufgerufen wird `rewriteUidEverywhere()` ausschliesslich aus
`onUndoRequested()`/`onRedoRequested()` beim Wiederherstellen eines geloeschten Facets unter
neuer UID (`restoreDeletedFacet()`) -- also GENAU dann, wenn ein Quell-Facet durch Undo/Redo eine
neue UID bekommt, exakt der P10-Anschlusspunkt.

**Bewusst NICHT abgedeckt (dokumentierte Grenze, P10 explizit erwartet):** Der NORMALE Pick & Trim/
Close-Corner-Pfad (kein Undo/Redo, sondern eine neue Geste auf einem bereits Bohrungs-markierten
Facet) rewritet die UID NICHT -- `supersedeSource()`/`createTrimmedFacetEntity()` kennen die
Hole-Lineage nicht. Genau das ist die in P10 vorab dokumentierte bekannte Grenze: "Bohrung auf
einem SPAETER getrimmten Facet bleibt bestehen" -- der Marker bleibt an seiner urspruenglichen
3D-Position liegen (kein Crash, keine automatische Entfernung/Nachfuehrung), verweist aber nach
so einem Trim auf eine jetzt Superseded/geloeschte Facet-UID in seinen Metadaten. Erst ein
anschliessender UNDO dieses Trims wuerde die Lineage (ueber den oben beschriebenen Mechanismus)
wieder korrekt auf die (dann wiederhergestellte) Original-UID zurueckschreiben.

### Etabliertes Ray-Ebenen-Schnitt-Muster ("R16-Muster")

`RelationEngine::intersectRayWithPlane(rayOrigin, rayDirection, normal, d, outPoint)` (neu,
CC-frei, `RelationEngine.h/.cpp`) -- generischer Kamerastrahl-gegen-Ebene-Schnitt, false bei
(quasi-)parallelem Strahl. Verwendet sowohl im Ring-Hover (`updateHoleRingPreview()`) als auch im
Klick-Handler (`handleMarkHolePick()`, re-projiziert den PickingHub-Treffer erneut durch dieselbe
Funktion, damit Vorschau- und Platzierungs-Zentrum niemals durch Gleitkomma-Rauschen
auseinanderlaufen). Roadmap-Referenz fuer S2/K1: dieselbe Funktion direkt wiederverwendbar, kein
Duplikat noetig -- `RelationEngine.h` ist bereits die geteilte CC-freie Schicht.
`RelationEngine::orientNormalTowardViewer(normal, pointOnPlane, viewerPosition)` (neu, CC-frei)
ist das zweite wiederverwendbare Muster (Normalen-Flip Richtung Betrachter).

### Export

- **DXF:** neuer Layer `HOLES` in `DxfExporter::WriteDxf()` (Signatur erweitert um
  `const std::vector<DxfCsvBuilder::ExportHole>& holes`). Bewusst KEINE native dxflib
  `CIRCLE`-Entity (`DL_CircleData`/`writeCircle()` unterstuetzt keine Extrusion/OCS -- nur
  XY-Ebene, verifiziert durch Lesen von `dl_entities.h`/`dl_dxf.cpp` -- eine Bohrung auf einer
  gekippten Wand waere damit falsch dargestellt) -- stattdessen dieselbe Technik wie der
  bestehende OUTLINES-Layer: geschlossene 3D-Polylinie als Kreisapproximation
  (`buildCirclePolygon()`, in `DxfExporter.cpp` bewusst dupliziert statt geteilt, da
  `qPlaneRelations.cpp`s eigene Version eine private Memberfunktion ist und `DxfExporter.cpp`
  dxflib-/Qt-gebunden bleiben muss -- Begruendung im Code-Kommentar). Farbe Cyan (`DL_Codes::cyan`),
  unterscheidet sich von EDGES/CORNERS/OUTLINES. mm-Skalierung ueber DIESELBE
  `DxfUnits::toMillimeters()`-Konstante wie die drei Bestandslayer (R19-Vorgabe des Prompts
  explizit befolgt, keine zweite Konstante).
- Hole-Entities sind GESTEN-Ergebnisse: `onExportDxfRequested()` liest sie aus der DB (Holes-Root
  unter dem Results-Root des aktuellen Selektions-Scopes, gleiche Scoping-Konvention wie die
  Gesten-Kanten), NICHT live neu berechnet -- konsistent mit R18 (Gesten aus DB, nur Auto-Inhalte
  live). Global-Shift ueber `toGlobal3d()` auf dem Kreis-Kind-Entity (dieselbe lokale Metadaten-
  Frame-Annahme wie bei den anderen Gesten-Kanten).
- **CSV:** neue eigene Companion-Datei `<basename>_holes.csv` (eigenes Spaltenschema, daher NICHT
  in dieselbe Datei wie die Facet-CSV gemischt) -- `DxfCsvBuilder::buildHoleCsv()` (neu), Spalten
  exakt wie im Prompt gefordert: Name, FacetName, FacetUniqueID, CenterX/Y/Z, Diameter,
  NormalX/Y/Z. RFC-4180-Quoting + `setprecision(17)`, dieselben Konventionen wie
  `buildFacetCsv()`. Geschrieben sobald Holes existieren (nicht an die "Export CSV
  companion"-Checkbox gekoppelt -- die gilt nur fuer die Facet-CSV; Holes sind Gesten-Ergebnisse,
  die immer neben ihrem DXF-Layer exportiert werden, analog EDGES/CORNERS, die auch nie ein
  eigenes Opt-out hatten). Bleibt in METERN (R19-Konvention: CSV ist Datengrundlage, keine
  CAD-Zeichnung).

### Tests

`RelationEngine::intersectRayWithPlane()`: 4 Faelle (frontal, schraeg, Strahl parallel zur Ebene
-> false, degenerierte Nullrichtung -> false). `RelationEngine::orientNormalTowardViewer()`: 3
Faelle (bereits Richtung Betrachter, muss flippen, schraege Betrachterposition mit
allgemeinem Skalarprodukt-Vorzeichentest). `DxfUnits::millimetersToMeters()`/
`holeNormalLineLengthMeters()`: 3 Faelle (Rundtrip, 100-mm-Default, 20-mm-Konstante).
`DxfCsvBuilder::buildHoleCsv()`: 4 Faelle (Header, leere Liste, alle Felder in einer Zeile,
mehrere Zeilen). Insgesamt **14 neue Tests**, macht `qPlaneRelationsTests` **82/82** (vorher 68).
`SeededPlanePluginTests` **22/22** und `EvaluationEngineTests` **8/8** unveraendert gruen.

### Build-/Test-/Install-Nachweis (2026-07-13)

`cmake --build CloudCompare-build --config Release --parallel` -- exit 0, keine Fehler (voller
Log durchsucht, nur die bereits vorbestehende AutoMoc-Warnung zu `Q_INTERFACES`
unveraendert -- keine neue Warnung/keinen neuen Fehler durch diesen Task). Testzahlen:
`SeededPlanePluginTests.exe` 22/22, `qPlaneRelationsTests.exe` 82/82 (+14 neue R16-Tests),
`EvaluationEngineTests.exe` 8/8. `cmake --install CloudCompare-build --config Release`
erfolgreich. Stale-DLL-Check: `CloudCompare-install/CloudCompare/plugins/` enthaelt genau EINE
`qSemiAutoRecon.dll` (749568 Bytes, Zeitstempel identisch zur frisch gebauten Build-DLL) plus
`QCORE_IO_PLUGIN.dll` -- kein `SeededPlanePlugin.dll`/`qPlaneRelations.dll` gefunden.

### Manuelle Pruefung (R16)

Vorher: installierte qCC-Instanz mit diesem Stand starten (`CloudCompare-install/CloudCompare/
CloudCompare.exe`), eine Szene mit mindestens einem Facet/einer Ebene laden und selektieren,
Reiter 2 (Trim & Relations) aktivieren.

1. **Ring-Vorschau + Zeit-Gate:** "Mark Hole" klicken, Cursor ueber ein selektiertes Facet
   bewegen -- ein oranger Ring folgt dem Cursor in der eingestellten Groesse, nur solange der
   Cursor ueber der Facet-Kontur liegt (verschwindet ausserhalb). Durchmesser-Spinbox aendern
   waehrend der Ring sichtbar ist -- Ring passt sich sofort an. Auf einer grossen Punktwolke:
   kein spuerbarer Hover-Lag (Mausbewegung fuehlt sich genauso fluessig an wie ohne aktiven
   Modus). Fehlschlag: Ring erscheint nicht/falsch positioniert, oder deutlicher Lag beim
   Bewegen.
2. **Klick platziert:** Klick auf das Facet -- `Hole 01` erscheint ZUGEKLAPPT im "Holes"-Ordner
   (unter dem Results-Root der aktuellen Selektion); aufgeklappt zeigt es `Hole 01 Circle`
   (Kreis in der Facet-Ebene am Klickpunkt), `Hole 01 Center` (Zentrumspunkt), `Hole 01 Normal`
   (kurze Linie, die zur Kameraposition beim Klick zeigt -- Kamera drehen und erneut klicken:
   die naechste Linie zeigt in eine ANDERE Richtung, passend zur neuen Kameraposition).
   Fehlschlag: Gruppe fehlt/aufgeklappt, Kreis nicht in der Ebene, Linie zeigt von der Kamera
   weg statt zu ihr.
3. **Modus-Exklusivitaet + ESC + Tab-Wechsel:** "Mark Hole" aktiv, "Pick & Trim" klicken --
   Mark Hole endet, Pick & Trim startet (und umgekehrt; ebenso mit "Close Corner"). ESC bei
   aktivem Mark Hole beendet den Modus (Statuszeile "Mark Hole mode ended."). Waehrend Mark
   Hole aktiv ist, zu Reiter 1 wechseln -- Modus bricht sauber ab (Statuszeile "Interactive mode
   stopped (switched tab)." + Konsolen-Eintrag), kein Crash. Fehlschlag: Modi ueberlappen sich,
   ESC schliesst den ganzen Dialog statt nur den Modus zu beenden, oder Tab-Wechsel crasht/lässt
   den Ring haengen.
4. **Mehrere Bohrungen + Undo:** mindestens zwei Bohrungen auf demselben oder verschiedenen
   Facets setzen (`Hole 01`, `Hole 02`, ... fortlaufend nummeriert). Ctrl+Z (Undo) NACH einer
   anderen interaktiven Aktion (Pick & Trim/Close Corner) -- der Bohrungsmarker selbst bleibt
   unangetastet (Mark Hole ist NICHT an die Undo-Stack-Maschinerie angeschlossen, Bohrungen
   werden in R16 nicht rueckgaengig gemacht -- nur die Trim/Corner-Aktion selbst wird
   zurueckgenommen). Fehlschlag: Bohrungsmarker verschwindet durch ein unabhaengiges Undo, oder
   Nummerierung springt/kollidiert.
5. **DXF-Export:** "Export DXF..." mit mindestens einer platzierten Bohrung -- HOLES-Layer mit
   Kreisen an den korrekten Positionen (in einem DXF-Viewer/CAD pruefen, z. B. LibreCAD/
   SolidWorks); eine zusaetzliche `<dateiname>_holes.csv`-Datei erscheint neben der DXF-Datei
   mit einer Zeile pro Bohrung (Facet-Name, Facet-UID, Zentrum X/Y/Z, Durchmesser, Normale
   X/Y/Z). Werte pruefen: DXF-Kreise in MILLIMETERN (x1000 gegenueber der Szene), CSV-Werte in
   METERN (Rohwerte der Szene, keine Skalierung). Fehlschlag: HOLES-Layer fehlt/falsch
   positioniert, CSV fehlt oder Werte falsch skaliert.
6. **Bekannte Grenze -- Facet nach Markierung trimmen:** ein Facet mit einer Bohrung markieren,
   dann per Pick & Trim/Close Corner DASSELBE Facet trimmen. Erwartet: der Bohrungsmarker BLEIBT
   an seiner urspruenglichen Position stehen (keine automatische Entfernung/Nachfuehrung, keine
   Fehlermeldung, kein Crash) -- das ist die in P10 dokumentierte bekannte Grenze, kein Fehler.
   Fehlschlag: Crash, oder eine unerwartete automatische Aenderung/Entfernung des Markers.

## E2 umgesetzt (2026-07-13, P17-Session): SASR_Deviation-SF aggregiert je Punkt den betragskleinsten Abstand (naechste Flaeche)

**Auftrag erfuellt wie in P17 spezifiziert.** Ist-Zustand verifiziert: `EvaluationAdapter::
evaluateSelectedFacets()` schrieb das `SASR_Deviation`-SF vor diesem Task tatsaechlich
bedingungslos (`sf->setValue(...)` ohne Vergleich mit dem bereits vorhandenen Wert) -- ueberlappten
zwei selektierter Facets' Scopes (Punkt liegt in beiden Konturen + unter beiden Max-distance-Gates),
gewann der zuletzt in der Facet-Liste verarbeitete Facet, unabhaengig vom tatsaechlichen Abstand.

### Aggregationsregel (Umsetzungsort)

Neue, unabhaengig testbare Funktion `EvaluationEngine::shouldReplaceDeviation(oldValue, newValue)`
im CC-/Qt-freien Kern:
- `Evaluation/include/EvaluationEngine.h:88-101` (Deklaration + Doc-Kommentar).
- `Evaluation/src/EvaluationEngine.cpp:14-27` (Implementierung).

Entscheidung: `true` (ersetzen), wenn `oldValue` NaN ist (noch kein Schreiber in diesem Lauf --
macht den E1b-NaN-Reset direkt beobachtbar) ODER `|newValue| < |oldValue|` (die neue Facet ist
strikt naeher). Bei exaktem Betrags-Gleichstand bleibt der ALTE Wert stehen (dokumentierter,
fuer die Korrektheit irrelevanter Tie-Break -- beide Distanzen sind gleich nah).

`EvaluationAdapter::evaluateSelectedFacets()`s Schreib-Schleife (`Evaluation/src/
EvaluationAdapter.cpp:262-288`) liest jetzt vor jedem Schreiben per `sf->getValue(origin.second)`
den aktuell im SF stehenden Wert, ruft `EvaluationEngine::shouldReplaceDeviation()` auf und schreibt
nur bei `true`. Der volle NaN-Reset je Lauf UND Wolke (E1b-Regel, `EvaluationAdapter.cpp:190-202`)
ist UNVERAENDERT -- er ist genau die Voraussetzung dafuer, dass `shouldReplaceDeviation()`s
NaN-Zweig "erster Schreiber dieses Laufs" korrekt erkennt.

### Kennzahlen-Konsistenz-Entscheidung (dokumentiert wie in P17 verlangt)

**Facet-Kennzahlen (RMS/Mean/Max/Count) bleiben unveraendert je Facet ueber DESSEN vollen Scope
berechnet** -- `EvaluationEngine::evaluateFacet()` selbst ist von E2 NICHT angefasst, sie liefert
weiterhin die vollstaendigen Metriken ueber alle in-scope-Punkte EINES Facets, unabhaengig davon, ob
ein Punkt auch im Scope eines anderen selektierten Facets liegt. Nur die SF-SCHREIBSCHLEIFE im
Adapter aggregiert das Minimum. Begruendung (Planungsempfehlung, jetzt verbindlich in
`projectPlan.md` "Evaluation-Reiter: fachlicher Rahmen" verankert): Kennzahlen beantworten "wie gut
passt DIESES Facet zur Wolke" (muss also DESSEN vollen Scope sehen, auch ueberlappende Punkte
mehrfach zaehlen), das SF beantwortet "wie weit ist dieser PUNKT von der naechsten Flaeche" (darf
also je Punkt nur einen Wert zeigen). Ein Punkt im Ueberlappbereich zaehlt somit weiterhin zu BEIDEN
Facets' Kennzahlen-Zeilen, auch wenn das SF an dieser Stelle nur den naeheren der beiden Werte
zeigt -- kein Widerspruch, sondern zwei unterschiedliche Fragen mit je eigener konsistenter
Aggregation.

### Tooltip-Praezisierung (P17 Punkt 4)

`EvaluationDialog`s "Compute distances"-Button (`Evaluation/src/EvaluationDialog.cpp`, Konstruktor)
hat jetzt einen `setToolTip()`-Text, der die SF-Semantik benennt: "signed distance to the nearest
selected facet" plus die Ueberlapp-Erklaerung (kleinster Betrag gewinnt). Keine UI-Struktur-
Aenderung (gleicher Button, gleiches SF, gleiche Tabellenspalten) -- nur der erklaerende Text ist
neu, wie im Auftrag vorgesehen ("keine UI-Aenderung noetig").

### Tests (`Evaluation/tests/test_evaluation_engine.cpp`, 7 neue Faelle, Nr. 9-15)

9. `EvaluationEngine_ShouldReplaceDeviation_NanOld_AlwaysReplaces` -- NaN-Sentinel (E1b-Reset) wird
   immer ersetzt, unabhaengig von Vorzeichen/Betrag des neuen Werts.
10. `EvaluationEngine_ShouldReplaceDeviation_CloserNewValue_Replaces` -- ein betragsmaessig
    naeherer neuer Wert ersetzt den alten (der eigentliche P17-Bugfix-Fall).
11. `EvaluationEngine_ShouldReplaceDeviation_FartherNewValue_KeepsOld` -- ein betragsmaessig
    weiter entfernter neuer Wert ersetzt NICHT (Reihenfolge-Invarianz-Voraussetzung).
12. `EvaluationEngine_ShouldReplaceDeviation_NegativeCloserThanPositive_SignPreserved` --
    Vorzeichen-Erhalt: ein naeherer negativer Wert schlaegt einen weiter entfernten positiven Wert
    (symmetrische Skala um 0 bleibt korrekt, P17 Punkt 1 explizit).
13. `EvaluationEngine_ShouldReplaceDeviation_ExactTie_KeepsOld` -- dokumentierter Tie-Break bei
    exaktem Betrags-Gleichstand (alter Wert bleibt).
14. `EvaluationEngine_TwoOverlappingFacets_MinAbsoluteWins_OrderIndependent` -- voller Pipeline-Fall:
    zwei paralelle, ueberlappende Facets (z=0 und z=1), ein gemeinsamer Punkt; simuliert die
    Adapter-Aggregation in BEIDEN Verarbeitungsreihenfolgen (A-dann-B und B-dann-A) -- identisches
    Endergebnis in beiden Faellen (naeheres Facet A, +0.4, gewinnt in beiden Reihenfolgen).
15. `EvaluationEngine_SingleFacetScope_UnchangedFromE1` -- Einzel-Facet-Scope (kein Ueberlapp):
    Verhalten unveraendert gegenueber E1 (der einzige Schreiber dieses Laufs schreibt immer,
    ueber den NaN-Reset-Zweig von `shouldReplaceDeviation()`).

**Testzahlen:** `EvaluationEngineTests.exe` **15/15** (8 bestehende E1b-Faelle unveraendert gruen +
7 neue E2-Faelle). `SeededPlanePluginTests.exe` **27/27** unveraendert. `qPlaneRelationsTests.exe`
**82/82** unveraendert.

### Build-/Test-/Install-Nachweis (2026-07-13)

- `cmake --build CloudCompare-build --config Release --parallel` -- gruen, keine neuen Fehler/
  Warnungen (nur die vorbestehenden AutoMoc-`Q_INTERFACES`-Warnungen, unveraendert seit M1).
- `EvaluationEngineTests.exe`: **15/15** (neu: Faelle 9-15).
- `SeededPlanePluginTests.exe`: **27/27**.
- `qPlaneRelationsTests.exe`: **82/82**.
- Vor `cmake --install` per `tasklist` geprueft: **keine laufende `CloudCompare.exe`** -- Install
  durchgefuehrt.
- `cmake --install CloudCompare-build --config Release` -- gruen. Stale-DLL-Check:
  `CloudCompare-install/CloudCompare/plugins/` enthaelt genau `qSemiAutoRecon.dll` (frisch) +
  `QCORE_IO_PLUGIN.dll`, keine `SeededPlanePlugin.dll`/`qPlaneRelations.dll`-Reste.

### Manuelle Pruefung (E2)

Vorher: installierte qCC-Instanz mit diesem Stand starten (`CloudCompare-install/CloudCompare/
CloudCompare.exe`), eine Szene mit zwei benachbarten/schneidenden Facets (z. B. eine Innenecke,
deren Scopes ueberlappen) laden, Reiter 3 (Evaluation) aktivieren.

1. **Ueberlapp-Aggregation:** beide Facets der Innenecke selektieren, "Compute distances" klicken --
   Punkte im Ueberlappbereich zeigen den Abstand zur JEWEILS naeheren Flaeche (kein Springen/
   Umschlagen auf die zuletzt selektierte Flaeche). Fehlschlag: Punkte im Ueberlapp zeigen
   durchgehend den Abstand zu nur EINER der beiden Flaechen (der zuletzt verarbeiteten), auch dort,
   wo die andere Flaeche erkennbar naeher ist.
2. **Reihenfolge-Invarianz:** Facet-Selektionsreihenfolge umkehren (zuerst die andere Flaeche
   anklicken), erneut "Compute distances" klicken -- das SF-Farbbild ist IDENTISCH zu Schritt 1.
   Fehlschlag: unterschiedliches Bild je nach Selektionsreihenfolge.
3. **Kennzahlen-Tabelle unveraendert je Facet:** Kennzahlen-Tabelle (Reiter 3, "Show metrics...")
   pruefen -- beide Facet-Zeilen zeigen weiterhin plausible RMS/Mean/Max/Count-Werte ueber IHREN
   JEWEILS vollen Scope (nicht reduziert durch die SF-Aggregation). Fehlschlag: Kennzahlen einer
   Zeile wirken kuenstlich reduziert (z. B. Count niedriger als die Anzahl der tatsaechlich im
   Scope liegenden Punkte).
4. **Einzel-Facet-Lauf unveraendert:** nur EIN Facet selektieren (kein Ueberlapp moeglich),
   "Compute distances" klicken -- Verhalten identisch zu E1 (keine sichtbare Aenderung). Fehlschlag:
   irgendeine Abweichung gegenueber dem vorherigen (E1-)Verhalten bei einem einzelnen Facet.

### Naechster Schritt

**E2 ist umgesetzt, E1+E2 des Evaluation-Reiters damit abgeschlossen.** Kein bekannter offener
Punkt aus P17. Naechster Schritt gemaess `docs/prompts/README.md`: keine weitere Datei in der
Prompt-Tabelle nach P17 vorgesehen (Stand `README.md`) -- ggf. Upstream-RFC-Vorbereitung oder neue
Prompts nach weiterem Nutzer-Feedback.

## B34b umgesetzt (2026-07-13, P18-Session Task 1): Kugelfarbe auf absolute RMS-Schwellen (mm)

Nachbefund von Johannes nach B34a/E2: "Farbe folgt dem RMS immer noch nicht -- eher so ein
Gelbton", egal wie gut/schlecht der Fit tatsaechlich ist. B34a hatte die Farbschwellen
(0.6/0.85) an die falsche Basis angepasst, statt die Basis selbst zu hinterfragen.

### Wurzelursache (verifiziert, nicht nur B34a-Nachjustierung)

`SeedColorMapping::classify()` bewertete seit T26 das VERHAELTNIS `rms/ndt`, nicht die absolute
RMS. Im Auto-NDT-Default (der ganz normale, unveraenderte Standardfall) gilt
`params.maxNormalDistance = std::max(2.0 * plane.rmsError, 1.0e-6)`
(`SeededPlanePlugin.cpp`, unveraendert seit vor T26) -- ndt ist also BY CONSTRUCTION knapp das
Doppelte der VOR-Wachstum-RMS. Damit misst rms/ndt strukturell nur "wie stark ist RMS relativ zu
sich selbst gestiegen", nie die absolute Flaechenqualitaet: das Verhaeltnis startet bei ~0.5 und
kann durch den Wachstums-Abbruchtest selbst nie ueber ~1.0 steigen -- auf einer echt ebenen,
rauscharmen Flaeche landet es strukturell im Mittelband, unabhaengig vom tatsaechlichen Fit.
B34a hat exakt dieses Mittelband (0.5-1.0) neu in drei sichtbare Baender aufgeteilt (0.6/0.85)
und damit den H-A-Bug (kein Zwischen-Repaint) und den H-C-Diagnosewunsch (Konsolenzeile) korrekt
geloest -- aber die eigentliche B34-Restsymptomatik ("konstanter Gelbton") blieb, weil die
Verhaeltnis-Basis selbst nie absolute Qualitaet ausdruecken konnte.

Indiz fuer die Korrektur: Die URSPRUENGLICHEN T26-Defaults (0.005/0.02, vor Commit `ecd3ba93`)
entsprechen exakt 5 mm / 20 mm -- mutmasslich von Anfang an als absolute Meter-Schwellen gedacht;
die Division durch ndt war der eigentliche, seit T26 bestehende Fehler.

### Entscheidung der Planungsebene (P18, verbindlich umgesetzt)

Farbband haengt jetzt am ABSOLUTEN RMS in der Projekteinheit Meter, Anzeige/Eingabe in mm:
Gruen bei RMS <= Gruen-Schwelle (Default 5 mm), Rot bei RMS >= Rot-Schwelle (Default 20 mm),
sonst Gelb. Kein ndt/Max.-Normal-Distance-Bezug mehr. Entspricht dem Nutzer-Erwartungsmodell
("Farbe = wie weit daneben, in echten Einheiten") und dem bereits absoluten
Evaluation-Reiter-Muster ("Warn if RMS >").

### Fix (Datei:Zeile)

- `SeededPlanes/include/SeedColorMapping.h`: `classify(rmsMeters, greenThresholdMeters,
  redThresholdMeters)` -- kein `ndt`-Parameter mehr, reiner Schwellenvergleich (Zeile 51-64).
  Neue Defaults `kDefaultGreenThresholdMeters = 0.005`, `kDefaultRedThresholdMeters = 0.02`
  (Zeile 40-45). Header-Kommentar komplett auf die neue Basis + Historie (T26-Urdefaults waren
  absolut gemeint, B34a-Fehlkorrektur) umgeschrieben (Zeile 3-25).
- `SeededPlanes/include/SeededPlaneDialog.h`: Getter umbenannt zu
  `rmsColorGreenThresholdMeters()`/`rmsColorRedThresholdMeters()` (Zeile 59-70), Member
  `m_rmsColorGreenThresholdSpinBoxMm`/`m_rmsColorRedThresholdSpinBoxMm` (Zeile 186-188).
- `SeededPlanes/src/SeededPlaneDialog.cpp`: Spinboxen jetzt in mm (`setSuffix(" mm")`,
  Range 0.01-1000, 2 Nachkommastellen, Default 5/20 mm via
  `DxfUnits::kMetersToMillimeters * SeedColorMapping::kDefault...ThresholdMeters`, Zeile
  193-217); Labels "Green if RMS <=" / "Red if RMS >=" (Zeile 249-250, vorher "RMS Color:
  Green <="/"RMS Color: Red >=", vorher ratio-basiert); Getter konvertieren mm->m ueber
  `DxfUnits::millimetersToMeters()` (Zeile 454-462). Neuer Include
  `../../TrimRelations/include/DxfUnits.h` (Cross-Include-Muster bereits durch
  Evaluation/EvaluationAdapter.cpp etabliert, CMake akkumuliert Include-Pfade pro Target).
- `SeededPlanes/src/SeededPlanePlugin.cpp`: `rmsFeedbackColor()`-Wrapper auf
  `(rms, greenThresholdMeters, redThresholdMeters)` umgestellt (Zeile 54-72); beide Farbpfade
  (`fitSeedUnit()` ~Zeile 1132-1245, `restoreVisualsFromSeedState()` ~Zeile 1826-1893) rufen
  jetzt `m_dialog->rmsColorGreenThresholdMeters()`/`rmsColorRedThresholdMeters()` auf; der
  `effectiveNormalDistance > 0.0`-Guard ist als FARB-Bedingung ersatzlos entfallen (beide
  `if (plane.valid && ...)`-Bloecke pruefen nur noch `plane.valid`/`m_selectedCloud`/`m_dialog`)
  -- `effectiveNormalDistance` selbst bleibt unveraendert fuer Region-Growing-Parameter,
  Undo-Vergleich (`sameDouble(...)` Zeile 1034) und Metadaten-Persistierung
  (`kMetaMaxNormalDistance` Zeile 2010) in Gebrauch, nur der Farb-Bezug ist entfernt. Beide
  Diagnose-Logzeilen jetzt in mm: `rms=<mm> mm (green<=<mm> mm, red>=<mm> mm) -> <Farbe>`.
  Neuer Include `../../TrimRelations/include/DxfUnits.h`.

### Tests

`SeededPlanes/tests/test_seed_color_mapping.cpp` komplett auf die neue Signatur umgeschrieben
(kein `ndt`-Parameter mehr): Grenzwerte exakt (5 mm -> Gruen inklusive, 20 mm -> Rot inklusive),
3 mm -> Gruen, 10 mm -> Gelb, 25 mm -> Rot (P18-Beispielwerte), Default-Werte == urspruengliche
T26-Zahlen (0.005/0.02), sowie ein expliziter Regressionstest
`SeedColorMapping_FlatWallDoesNotCollapseToYellow` (1 mm RMS -> Gruen, haette unter der alten
Ratio-Basis nie konstruierbar auf Gruen gelandet sein koennen, weil kein `ndt`-Parameter mehr
existiert).

### Build-/Test-/Install-Nachweis (2026-07-13, B34b)

- `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel`: gruen,
  keine Fehler/Warnings zu diesem Fix.
- `SeededPlanePluginTests`: **28/28** gruen (27 bestehende + 1 neuer Testfall gegenueber der
  P18-Vorgabe "27 + angepasste Mapping-Tests" -- die B34a-Ratio-Tests wurden 1:1 durch
  aequivalente Absolut-mm-Tests ersetzt, nicht zusaetzlich behalten, da die alte Signatur nicht
  mehr existiert).
- `qPlaneRelationsTests`: 82/82 gruen (unveraendert).
- `EvaluationEngineTests`: 15/15 gruen (unveraendert).
- **Install: AUSSTEHEND.** `tasklist` zeigt eine laufende `CloudCompare.exe` (PID 43812) --
  gemaess Arbeitsregel wurde `cmake --install` uebersprungen, um die laufende Instanz nicht zu
  gefaehrden. Siehe Manuelle Pruefung (B34b) Punkt 0.

### Manuelle Pruefung (B34b)

0. **Voraussetzung:** falls noch eine alte qCC-Instanz laeuft -- schliessen, dann
   `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` nachholen (dieser
   Task hat den Install-Schritt uebersprungen, s. o.), erst danach neu starten und testen.
1. **Dialog-Beschriftung:** Reiter 1 (Seeded Planes) oeffnen -- die beiden Schwellen-Spinboxen
   heissen jetzt "Green if RMS <=" / "Red if RMS >=", zeigen "5,00 mm" / "20,00 mm" (Suffix
   " mm"), nicht mehr "RMS Color: Green <=" mit einer nackten Zahl ~0.6/0.85. Fehlschlag:
   alte Beschriftung/alte ratio-artigen Werte sichtbar.
2. **Ebene Flaeche wird gruen:** eine erkennbar ebene, rauscharme Flaeche seeden + fitten
   (Region Growing an, Auto Max. Normal Distance). Kugel muss GRUEN sein (RMS typischerweise
   deutlich unter 5 mm auf einer echten Ebene). Fehlschlag: Kugel bleibt gelb, obwohl die
   Flaeche sichtbar eben ist (das war exakt der gemeldete Bug).
3. **Konsolenzeile in mm:** Konsole pruefen -- Zeile
   `rms=X.XXX mm (green<=5.000 mm, red>=20.000 mm) -> green` (oder yellow/red je nach Flaeche),
   keine `ndt=`/`ratio=`-Angaben mehr. Fehlschlag: alte Ratio-Zeile oder gar keine Zeile.
4. **Schwelle veraendern wirkt sofort erkennbar:** Rot-Schwelle auf z. B. 2 mm herunterdrehen,
   erneut fitten -- eine zuvor gruene Flaeche mit RMS > 2 mm muss jetzt rot sein. Fehlschlag:
   Farbe reagiert nicht auf die geaenderte Schwelle.
5. **Rauere Flaeche wird rot/gelb, nicht identisch zur ebenen:** eine erkennbar unebenere/
   rauere Flaeche (oder Kante/Ueberlappzone) seeden+fitten -- deren Kugel muss sich farblich von
   Schritt 2 unterscheiden (gelb oder rot, nicht wieder gruen mit aehnlichem RMS-Wert wie eine
   echte Ebene). Fehlschlag: beide Flaechen landen trotz sichtbar unterschiedlicher Qualitaet in
   derselben Farbe (das war das strukturelle B34b-Symptom).

## B36 umgesetzt (2026-07-13, P18-Session Task 2): Evaluation-SF sofort sichtbar

Befund von Johannes (faellt beim Ausblenden der Flaechen auf): "Das Evaluieren aendert zwar die
Punktwolke, das wird aber erst nach einem Neuaufbau des 3D-Bereichs angezeigt."

### Wurzelursache (verifiziert)

`ccMainAppInterface::refreshAll(only2D=false)` (`MainWindow::refreshAll()`,
`qCC/mainwindow.cpp:11443-11449`) ruft fuer jedes MDI-Fenster `ccGLWindowInterface::refresh()`
auf -- und `refresh()` (`ccGLWindowInterface.cpp:895-897`) tut nur dann etwas, wenn
`m_shouldBeRefreshed` gesetzt ist. Dieses Flag wird AUSSCHLIESSLICH durch
`ccGLWindowInterface::toBeRefreshed()` gesetzt (`ccGLWindowInterface.cpp:1192-1194`), aufgerufen
ueber `ccDrawableObject::prepareDisplayForRefresh()` (`ccDrawableObject.cpp:67-71`). Vor diesem
Fix rief `EvaluationAdapter::evaluateSelectedFacets()` nach dem SF-Schreiben (`computeMinAndMax()`
/ `setSymmetricalScale()` / `setCurrentDisplayedScalarField()` / `showSF(true)`) KEINEN einzigen
dieser Aufrufe auf -- das bestehende `m_app->refreshAll()` in
`EvaluationController::onComputeRequested()` (P09-Aufrufer, unveraendert) lief also jedes Mal
gegen ein Fenster, dessen Refresh-Flag nie gesetzt wurde, und war dadurch wirkungslos. Sichtbar
wurde die neue Faerbung erst, wenn ein SPAETERES, voellig unabhaengiges Ereignis (Ein-/Ausblenden
einer Flaeche, Kamerabewegung) den 3D-Layer aus einem anderen Grund invalidierte.
`qM3C2Process.cpp:1119` (`s_M3C2Params.outputCloud->prepareDisplayForRefresh();`, direkt nach
demselben SF-Schreib-/Anzeige-Muster wie hier) ist der bestaetigte Praezedenzfall fuer die
fehlende Zeile.

### Fix (Datei:Zeile)

- `Evaluation/src/EvaluationAdapter.cpp:299-320` (Ende von `evaluateSelectedFacets()`s
  "finalize display state once per touched cloud"-Schleife, V70c-Block): nach
  `cloud->showSF(true)` zusaetzlich `cloud->prepareDisplayForRefresh()` je beruehrter Wolke --
  Pipeline faerbt, Pipeline refresht (Ort wie in P18 Punkt 2 empfohlen, kein Abweichen noetig:
  der Adapter ist bereits die einzige Stelle, die weiss, WELCHE Wolken in diesem Lauf tatsaechlich
  ein neues SF bekommen haben, `touchedThisCall`).
- `Evaluation/src/EvaluationController.cpp:178-186` (`onComputeRequested()`, Ende): das bereits
  bestehende `m_app->refreshAll()` (P09, unveraendert an dieser Stelle belassen) faengt jetzt
  tatsaechlich Wirkung, weil das Flag oben gesetzt wird; zusaetzlich ergaenzt um
  `m_app->updateUI()` (P18 Punkt 1: Properties-Panel/DB-Baum sollen bei einer gerade angezeigten
  SF-Eigenschaft ebenfalls nicht nachhinken).

Kein neuer Include noetig: `ccPointCloud.h` (bereits eingebunden) erbt von `ccDrawableObject`,
das `prepareDisplayForRefresh()` deklariert.

### Tests

Kein neuer Unit-Test: reines Anzeige-/Redraw-Verhalten (Qt/OpenGL-Fensterzustand), gemaess
Regel 3 der gemeinsamen Prompt-Regeln nicht automatisiert testbar -- daher Manuelle Pruefung
unten. Alle drei bestehenden Suiten bleiben unveraendert gruen (s. Nachweis).

### Build-/Test-/Install-Nachweis (2026-07-13, B36)

- `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel`: gruen,
  keine Fehler/Warnings zu diesem Fix.
- `SeededPlanePluginTests`: 28/28 gruen (unveraendert gegenueber B34b).
- `qPlaneRelationsTests`: 82/82 gruen (unveraendert).
- `EvaluationEngineTests`: 15/15 gruen (unveraendert).
- **Install: weiterhin AUSSTEHEND.** `tasklist` zeigt weiterhin dieselbe laufende
  `CloudCompare.exe` (PID 43812) wie bei B34b -- `cmake --install` erneut uebersprungen. Siehe
  Manuelle Pruefung (B36) Punkt 0 (identischer Nachhol-Schritt wie bei B34b, in einem Rutsch
  erledigbar).

### Manuelle Pruefung (B36)

0. **Voraussetzung:** laufende alte qCC-Instanz schliessen, dann
   `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` nachholen (deckt
   sowohl B34b als auch B36 ab, ein Install reicht fuer beide), erst danach neu starten und
   testen.
1. **Sofortige Faerbung ohne Neuaufbau:** mindestens ein Facet selektieren, "Compute distances"
   klicken -- die Punktwolke muss SOFORT (ohne die Flaeche aus-/wieder einzublenden, ohne die
   Kamera zu bewegen, ohne irgendeinen weiteren Klick) in der SASR_Deviation-Faerbung erscheinen.
   Fehlschlag: die Wolke behaelt ihre alte Farbe/SF-Anzeige, bis ein unabhaengiges Ereignis
   (Sichtbarkeits-Toggle, Kamera-Drag) den 3D-Bereich neu zeichnet.
2. **Zweitlauf mit anderer Auswahl aktualisiert ebenfalls sofort:** eine andere
   Facet-Auswahl treffen (z. B. ein zusaetzliches oder ein anderes Facet), erneut
   "Compute distances" klicken -- das Farbbild aktualisiert sich wieder sofort, ohne
   Zwischenschritt. Fehlschlag: nur der ERSTE Lauf faerbt sofort, ein zweiter Lauf braucht wieder
   einen Neuaufbau (deutet auf ein falsch geflushtes/zurueckgesetztes Refresh-Flag hin).
3. **Kein Regressionsverhalten bei leerer Auswahl:** ohne Facet-Auswahl "Compute distances"
   klicken -- weiterhin nur die bestehende Statuszeilen-Meldung ("select at least one facet
   first"), kein Absturz, keine unerwartete Neufaerbung irgendeiner Wolke. Fehlschlag: Fehler oder
   unerwartetes Verhalten bei leerer Selektion (reine Regressionspruefung, P09-Verhalten
   unveraendert).

## B34c umgesetzt (2026-07-19): RMS-Farbfeedback an der VORSCHAU-Kugel statt der Marker-Kugel + Rueckbau Live-Refit-Faerbung

### Anforderungs-Missverstaendnis (Wurzelursache aller drei Vorlaeufer B34/B34a/B34b)

Johannes wollte von Anfang an: die Vorschau-Kugel am Mauszeiger (vor dem Platzieren eines Seeds,
`m_seedRadiusPreview`) soll sich waehrend des Hover-Dwells nach dem lokalen RMS faerben, damit der
RMS-Wert beim Platzieren direkt am Cursor ablesbar ist, ohne den Dialogtext zu pruefen. Alle drei
Vorlaeufer-Tasks (B34, B34a, B34b) haben stattdessen ausschliesslich die MARKER-Kugel ("Seed RMS
Color", entsteht erst NACH dem Fit an der Ankerposition) gefaerbt bzw. deren Faerbe-Timing/-Basis
korrigiert -- an der eigentlichen Anforderung vorbei. Nach dem Platzieren eines Seeds ist die
Live-Faerbung WAEHREND des Fits dem Nutzer egal; die einmalige Endfaerbung nach dem Fit reicht dafuer
vollstaendig (B34/B34a/B34b bleiben als Doku unveraendert -- ihr technischer Inhalt, insbesondere die
absolute-RMS-Mapping-Basis aus B34b, wird von B34c weiterverwendet, nur der Live-Zwischenfaerbe-
Mechanismus selbst wird in Teil 2 zurueckgebaut).

### Teil 1: Feature -- Farbe an der Vorschau-Kugel im Dwell-Pfad (Commit `7239682b`)

`performDwellAnalysis()` (`SeededPlanes/src/SeededPlanePlugin.cpp`) faerbt bei jedem gueltigen
Dwell-Fit jetzt zusaetzlich `m_seedRadiusPreview` mit `rmsFeedbackColor(plane.rmsError,
m_dialog->rmsColorGreenThresholdMeters(), m_dialog->rmsColorRedThresholdMeters())` (dieselbe
B34b-Mapping-Basis/-Schwellen wie die Marker-Endfaerbung) und stoesst per
`m_captureWindow->redraw(true, false)` denselben only2D-Redraw an, den der bestehende
Vorschau-Pfad (`updateSeedPreview()`) bereits fuer Positions-/Sichtbarkeitsaenderungen verwendet --
dieser only2D-Redraw reicht aus, weil `addToOwnDB()`-Entities laut AGENTS.md (Hover-Vorschau-Fakten)
unabhaengig vom 3D-Layer-Cache jeden Frame gezeichnet werden; kein Ausweichen auf `redraw(false, ...)`
noetig.

Neuer Helfer `SeededPlanePlugin::resetSeedPreviewColor()` (Header-Deklaration
`SeededPlanes/include/SeededPlanePlugin.h:94-99`, Implementierung `SeededPlanePlugin.cpp`) setzt die
Kugel auf Neutral-Gelb zurueck (`ccColor::yellow`, wie `ensureSeedPreview()`s urspruengliche
Konstruktionsfarbe) und redrawt sofort mit, Guard gegen `m_seedRadiusPreview == nullptr`. Aufgerufen
in: `restartDwellTimer()` (Bewegung invalidiert die letzte Dwell-Analyse), `stopDwellTimer()`
(Capture-Ende/Dwell-Abbruch), beiden `clearDwellAnalysis()`-Faellen in `performDwellAnalysis()`
(zu wenig Punkte / ungueltiger Fit) und in `hideSeedPreview()` (ersetzt dort den vorherigen
direkten `redraw(true, false)`-Aufruf 1:1, deckt jetzt zusaetzlich die Farbe mit ab).

Ergebnis: waehrend Mausbewegung ist die Vorschau-Kugel neutral gelb; sobald der Cursor kurz ruht
(Dwell-Timer, `kDwellTimerIntervalMs` unveraendert 200 ms), springt die Farbe auf Gruen/Gelb/Rot
gemaess derselben absoluten mm-Schwellen wie die Endfaerbung nach dem Fit.

### Teil 2: Rueckbau Live-Refit-Faerbung (Commit `5edd1699`)

Der Nutzer braucht keine Farbaenderung WAEHREND des synchronen `grow()`-Laufs (B34/B34a) -- die
Endfaerbung nach dem Fit reicht, und Teil 1 deckt den eigentlichen Wunsch (Farbe VOR dem Platzieren)
bereits vollstaendig ab. Entfernt:

- `RegionGrower::RefitObserver` (Typedef `std::function<void(const FittedPlane&)>`) und den
  `onRefit`-Parameter von `grow()` (`RegionGrower.h`), inkl. aller Aufrufstellen in
  `RegionGrower.cpp` (Punkt-Kadenz, T25-Ring-Kadenz inkl. Rollback-Fall) -- `RegionGrower` bleibt
  CC-/Qt-frei, `#include <functional>` in `RegionGrower.h` entfernt (nicht mehr gebraucht).
- Beide `recolorMembers`-Closures in `SeededPlanePlugin.cpp` (`fitSeedUnit()`,
  `restoreVisualsFromSeedState()`); die beiden `m_regionGrower.grow(...)`-Aufrufe verlieren ihr
  letztes Argument. Die POST-`grow()`-Endfaerbungs-Bloecke (`rmsFeedbackColor()` +
  `setSeedColorMarker()` je Gruppenmitglied, inkl. der mm-Diagnose-Logzeilen) bleiben in BEIDEN
  Funktionen unveraendert erhalten -- das ist jetzt der einzige Marker-Faerbepfad.
- `SeededPlanePlugin::flushRefitRepaint()` komplett (Header-Deklaration + Doc-Kommentar,
  Implementierung in `SeededPlanePlugin.cpp`) sowie die Member `m_refitRepaintThrottle` und
  `m_inRefitRepaint` (Header-Deklarationen + Ctor-Init + zugehoerige Doc-Kommentare). **Nach diesem
  Rueckbau existiert kein `processEvents()`-Aufruf mehr irgendwo in `SeededPlanePlugin`**
  (grep-verifiziert, s. u.).
- Zwei Observer-Tests in `SeededPlanes/tests/test_region_grower.cpp` entfernt
  (`RegionGrower_RefitObserver_FiresOnPointCountCadence`,
  `RegionGrower_RefitObserver_FiresOnAdaptiveRefitRingCadenceIncludingRollback`). Alle uebrigen
  `grow()`-Aufrufe in Tests und im Plugin-Code nutzten bereits nur die ersten vier Parameter
  (Default `{}` fuer `seedAnchorPoints` bzw. gar keinen fuenften Parameter) und blieben
  quellkompatibel -- keine weiteren Anpassungen an Testaufrufen noetig.
- Stellenweise veraltete B34/B34a-Kommentare korrigiert, die durch den Rueckbau falsch geworden
  waeren (z. B. ein Diagnose-Logzeilen-Kommentar, der noch "the RefitObserver above" erwaehnte).

**B37-Bezug:** P19s Hypothese H-A (`docs/prompts/P19-b37-absturz-dialog-schliessen.md`) vermutete den
Absturz beim Dialog-Schliessen in genau diesem `processEvents()`-Aufruf innerhalb von
`flushRefitRepaint()`, ausgeloest durch `finalizeAndClose()`s Refit ergebnisloser Seeds waehrend des
Teardowns. Mit dem vollstaendigen Wegfall von `processEvents()` in `SeededPlanePlugin` ist diese
konkrete Ursache strukturell nicht mehr moeglich -- **H-A ist durch diesen Rueckbau entschaerft**.
**B37 selbst bleibt aber offen**: H-B (Close-Ketten-Reihenfolge/Bedarfsfenster) und H-C
(B31-Purge waehrend Close) wurden in dieser Session NICHT geprueft, und der eigentliche B37-Crash
wurde nicht reproduziert/verifiziert behoben -- eine eigene B37-Session (P19-Auftrag) bleibt noetig,
falls der Absturz nach diesem Rueckbau weiterhin auftritt.

### Grep-Nachweis (Rueckbau vollstaendig)

```
grep -rn "RefitObserver|recolorMembers|flushRefitRepaint|m_refitRepaintThrottle|m_inRefitRepaint" \
  plugins/core/Standard/qSemiAutoRecon --include=*.cpp --include=*.h
```

Einziger verbleibender Treffer: ein erklaerender Kommentar in `SeededPlanePlugin.cpp` ("B34c: no
live-refit recoloring callback anymore (removed B34/B34a's RefitObserver ...)"), der die Entfernung
selbst beschreibt -- keine toten Referenzen auf entfernten Code. `grep -rn "processEvents"` liefert
in `SeededPlanes/` keinen Treffer mehr.

### Build/Test/Install (2026-07-19)

- `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel`: nach BEIDEN
  Teilen gruen, keine Fehler/Warnings (ein Zwischenfehler durch einen eigenen Copy/Paste-Fehler beim
  Entfernen der `flushRefitRepaint()`-Deklaration -- dabei versehentlich auch die
  `ensureCloudOctree()`-Deklaration mitgeloescht -- wurde sofort bemerkt und korrigiert, bevor
  committet wurde).
- `SeededPlanePluginTests.exe`: Teil 1: **28/28** (unveraendert). Teil 2: **26/26** (28 minus die 2
  entfernten RefitObserver-Tests, wie erwartet).
- `qPlaneRelationsTests.exe`: **82/82** (beide Teile, unveraendert).
- `EvaluationEngineTests.exe`: **15/15** (beide Teile, unveraendert).
- **Install: nach BEIDEN Teilen durchgefuehrt** (`tasklist` zeigte keine laufende `CloudCompare.exe`,
  Install also nicht uebersprungen). Stale-DLL-Check nach jedem Install: ausschliesslich
  `qSemiAutoRecon.dll` in `CloudCompare-install/CloudCompare/plugins/`, kein Alt-Plugin.

### Manuelle Pruefung (B34c)

1. **Vorschau-Kugel faerbt sich bei ruhigem Cursor:** Capture-Modus starten, Cursor ueber eine
   glatte/ebene Flaechenregion bewegen und kurz ruhen lassen (Dwell, ca. 200 ms) -- die
   VORSCHAU-Kugel am Mauszeiger (nicht irgendeine bereits platzierte Marker-Kugel) wird GRUEN, der
   bestehende Dwell-Analyse-Text im Dialog zeigt einen dazu passenden (niedrigen) RMS-Wert.
   Fehlschlag: Kugel bleibt gelb oder faerbt sich gar nicht.
2. **Kante/raue Stelle faerbt gelb/rot:** Cursor ueber eine Kante, Kruemmung oder verrauschte Stelle
   bewegen und ruhen lassen -- Vorschau-Kugel wird GELB oder ROT je nach RMS, passend zu den
   B34b-mm-Schwellen (Default 5 mm / 20 mm) und zum Dwell-Text.
3. **Bewegung setzt sofort zurueck:** Cursor weiterbewegen, waehrend die Kugel noch eingefaerbt ist
   -- die Kugel wird SOFORT wieder neutral-gelb, keine "klebende" alte Farbe von der vorherigen
   Ruheposition. Fehlschlag: Farbe bleibt haengen, bis die naechste Dwell-Analyse abschliesst.
4. **Schwellen-Spinboxen wirken auf die naechste Dwell-Faerbung:** "Green if RMS <="/"Red if RMS >="
   im Dialog aendern, danach erneut an einer Stelle ruhen lassen -- die neue Faerbung nutzt die
   frisch eingestellten Schwellen (kein Cache/alter Wert).
5. **Regressionsschutz -- Marker-Endfaerbung unveraendert:** einen Seed platzieren und fitten (mit
   und ohne Region Growing) -- die MARKER-Kugel (nach dem Fit, an der Ankerposition) bekommt wie
   bisher (B34b-Verhalten) ihre Endfarbe gemaess absolutem RMS; Uniform-/Group-Farbmodus (T27/T28)
   unveraendert bedienbar; keine sichtbare Zwischenfaerbung mehr WAEHREND eines laufenden Fits/Region
   Growings (das ist erwartetes Verhalten nach dem Rueckbau, kein Fehlschlag).
6. **B37-Hinweis:** Dialog nach mehreren Fits (insbesondere ergebnislosen Seeds) mehrfach
   oeffnen/schliessen -- falls weiterhin ein Absturz auftritt, ist das ein eigener Befund fuer eine
   B37-Session (P19-Auftrag, H-B/H-C weiterhin ungeprueft); kein B34c-Fehlschlag per se, da B34c nur
   H-A entschaerft, nicht die vollstaendige B37-Ursache behebt.

## B34d umgesetzt (2026-07-19): RMS-Wert (mm) als Cursor-Label statt Kugelfaerbung -- Nachbefund zu B34c

**Befund (Johannes, 2026-07-19, nach B34c-Test):** (a) "Das Kugelumfaerben klappt nur, solange ich
nichts an den Grenzwerten veraendere." (b) "Die Farbaenderung ist gegen eine farbige Punktewolke gar
nicht so gut sichtbar wie erwartet." Wunsch: RMS-Wert (in mm) direkt neben der Maus anzeigen, die
Vorschau-Kugel einfach einfarbig lassen.

**Zu (a), Einordnung statt Fix:** Die Schwellen-Spinboxen haben KEINE Signal-Verbindungen
(`SeededPlaneDialog.cpp`, grep-verifiziert: kein `valueChanged`-connect an
`m_rmsColorGreen/RedThresholdSpinBoxMm`) -- eine Aenderung kann den Dwell-Pfad also nicht direkt
abschalten; `performDwellAnalysis()` las die Getter bei jedem Dwell live. Verdaechtigster Kandidat
war der `redraw(true, false)`-only2D-Aufruf nach dem Umfaerben (falls die AGENTS.md-Annahme
"own-DB-Entities werden jeden Frame gezeichnet" fuer reine Farbaenderungen ohne Positionswechsel
nicht traegt, wird eine neue Farbe erst beim naechsten anderweitig ausgeloesten Voll-Repaint
sichtbar -- was wie ein Zusammenhang mit der letzten Bedienaktion AUSSEHEN kann). Nicht weiter
festgenagelt, weil die Kugelfaerbung mit diesem Task ersatzlos entfaellt (moot); die Marker-
Endfaerbung nach dem Fit (B34b-Pfad) nutzt dieselben Schwellen weiter und war vom Befund nicht
betroffen.

**Zu (b), Fix/Feature (dieser Task):** Sichtbarkeit einer Kugel-FARBE haengt immer vom
Wolken-Hintergrund ab; ein Text-Label mit eigenem Hintergrund nicht. Umsetzung:

- `performDwellAnalysis()` (`SeededPlanes/src/SeededPlanePlugin.cpp`) zeigt bei jedem gueltigen
  Dwell-Fit ein Tooltip-artiges Top-Level-Label `m_dwellRmsLabel` (`QLabel`,
  `Qt::ToolTip | Qt::FramelessWindowHint`, lazy erzeugt, `delete` im Dtor) direkt neben dem Cursor:
  Text `RMS %1 mm` (2 Nachkommastellen, `DxfUnits::kMetersToMillimeters * plane.rmsError`),
  Position `QCursor::pos() + QPoint(18, 18)` (unter-rechts vom Hotspot, verdeckt den Ankerpunkt
  nicht). Styling: dunkler halbtransparenter Hintergrund, weisser Fettdruck 12pt -- lesbar
  unabhaengig von der Wolkenfarbe. `WA_TransparentForMouseEvents` (Klick zum Platzieren geht
  durchs Label hindurch) + `WA_ShowWithoutActivating` (kein Fokusklau vom GL-Fenster). KEIN
  GL-Redraw noetig -- das Label ist ein reines Qt-Widget, damit ist auch die (a)-Fehlerklasse
  strukturell weg. Bewusst OHNE Farbcodierung nach Schwellen (Nutzer wollte den Wert, nicht das
  Band; die Schwellen bleiben reine Marker-Endfaerbungs-Parameter).
- Kugelfaerbung im Dwell-Pfad zurueckgebaut: `resetSeedPreviewColor()` komplett entfernt (Header +
  Impl.), ersetzt durch `hideDwellRmsLabel()` an denselben Stale-Stellen (`restartDwellTimer()`,
  `stopDwellTimer()`, beide `clearDwellAnalysis()`-Faelle); `hideSeedPreview()` hat seinen
  urspruenglichen direkten `redraw(true, false)`-Aufruf zurueck. Die Vorschau-Kugel traegt damit
  wieder konstant ihr Konstruktions-Gelb aus `ensureSeedPreview()` -- einfarbig, wie gewuenscht.
- `SeededPlanePlugin.h`: Forward-Decl `class QLabel`, Member `QLabel* m_dwellRmsLabel` (+ Ctor-Init,
  Dtor-Delete), Deklaration `hideDwellRmsLabel()`. Neue Includes in der .cpp: `<QCursor>`,
  `<QLabel>`.

**Build/Test/Install (2026-07-19):** Build gruen (nur die vorbestehende, harmlose
AutoMoc-Q_INTERFACES-Warnung). `SeededPlanePluginTests` 26/26, `qPlaneRelationsTests` 82/82,
`EvaluationEngineTests` 15/15 (alle unveraendert -- kein Testcode betroffen, reines UI-Verhalten).
**Install AUSSTEHEND:** `tasklist` zeigte eine laufende `CloudCompare.exe` (PID 7404) -- Install
gemaess Arbeitsregel uebersprungen. Vor dem Test: qCC schliessen,
`cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`, Stale-DLL-Check,
neu starten (s. `BUILD-MERKBLATT.md` im Repo-Root).

### Manuelle Pruefung (B34d)

0. **Zuerst installieren** (s. o., Install war wegen laufender qCC-Instanz ausstehend).
1. **Label erscheint bei ruhigem Cursor:** Capture-Modus starten, Cursor ueber der Wolke kurz ruhen
   lassen (ca. 200 ms) -- neben dem Mauszeiger (unter-rechts) erscheint ein dunkles Label
   `RMS X.XX mm`; der Wert passt zum Dwell-Text im Dialog. Die Vorschau-Kugel bleibt dabei GELB.
   Fehlschlag: kein Label, oder Kugel faerbt sich weiterhin um.
2. **Bewegung blendet aus:** Cursor weiterbewegen -- das Label verschwindet sofort und erscheint
   erst nach der naechsten Ruhepause (mit neuem Wert an der neuen Position). Fehlschlag: Label
   "klebt" an alter Position oder zeigt einen veralteten Wert neben dem bewegten Cursor.
3. **Klick durchs Label:** an einer Stelle ruhen lassen, bis das Label steht, dann OHNE weitere
   Bewegung klicken -- der Seed wird normal an der Cursor-Position platziert (Label faengt den
   Klick nicht ab). Fehlschlag: Klick wirkungslos oder Seed an falscher Stelle.
4. **Lesbarkeit gegen farbige Wolke:** ueber einer RGB-/SF-gefaerbten Wolke pruefen, dass der Wert
   aus dem Augenwinkel ablesbar ist (das war der eigentliche (b)-Befund gegen die Kugelfarbe).
5. **Kein Label ausserhalb des Capture-Modus / bei Drag:** Kamera-Drag und Capture-Ende blenden das
   Label aus; ausserhalb des Capture-Modus erscheint es nie. Fehlschlag: Label taucht ohne aktiven
   Capture auf oder bleibt nach Capture-Ende stehen.
6. **Regressionsschutz:** Marker-Endfaerbung nach Fit (B34b, inkl. Schwellen-Spinboxen), Uniform-/
   Group-Modus (T27/T28) und Dwell-Text im Dialog unveraendert.

## B38 umgesetzt (2026-07-19): "Geister"-Widgets links oben in allen drei Reitern -- U1-Nachbefund

**Befund (Johannes, 2026-07-19):** Undefinierte "Geister"-UI-Komponenten links oben in den ersten
zwei Reitern, ggf. auch im dritten.

**Ursache (in allen drei Reiter-Dialogen dasselbe U1-Muster):** Die in die Bedarfsfenster
ausgelagerten Widgets werden im Konstruktor mit dem Reiter-Dialog als Parent erzeugt
(Member-Initializer-Liste), aber bewusst NICHT ins Reiter-Layout eingehaengt -- erst der erste Klick
auf "Show ... table..." reparentet sie via `ensure...Window()` ins Bedarfsfenster. Bis dahin sind sie
layoutlose, sichtbare Kinder des Reiter-Dialogs, und Qt malt layoutlose Kinder an Position (0,0):
exakt die "Geister" links oben. Nach dem ersten Oeffnen des jeweiligen Bedarfsfensters verschwinden
sie (reparentet) -- darum wirkten sie fluechtig/undefiniert. Betroffen:

- Reiter 1 (`SeededPlaneDialog`): `m_seedTable` (7 Spalten, minHeight 180 -- der auffaelligste
  Geist), `m_removeSeedButton`, `m_assignGroupButton`.
- Reiter 2 (`PlaneRelationsDialog`): `m_table` (Relations-Tabelle).
- Reiter 3 (`EvaluationDialog`): `m_table` (Metrics-Tabelle) -- der "ggf. auch im dritten
  Reiter"-Verdacht trifft zu.

**Fix (symmetrisch in allen drei Dialogen):** `hide()` direkt nach der Konstruktion/Konfiguration im
Ctor (`SeededPlaneDialog.cpp`, `PlaneRelationsDialog.cpp`, `EvaluationDialog.cpp`) + `show()` direkt
nach dem `addWidget()` ins Bedarfsfenster-Layout in `ensureSeedTableWindow()` /
`ensureRelationsTableWindow()` / `ensureMetricsTableWindow()`. Das explizite `show()` ist noetig,
weil ein explizit verstecktes Widget (WA_WState_ExplicitShowHide) auch nach dem Reparenting
versteckt BLIEBE, wenn sein neues Eltern-Fenster angezeigt wird -- `show()` auf dem noch
unsichtbaren Bedarfsfenster-Kind re-armiert nur das "sichtbar mit Parent"-Verhalten.

**Build/Test/Install (2026-07-19):** Build gruen. `SeededPlanePluginTests` 26/26,
`qPlaneRelationsTests` 82/82, `EvaluationEngineTests` 15/15 (unveraendert, reines UI-Verhalten).
`cmake --install` durchgefuehrt (keine laufende qCC-Instanz), Stale-DLL-Check sauber (nur
`qSemiAutoRecon.dll`) -- **deckt auch den zuvor ausstehenden B34d-Install mit ab.**

### Manuelle Pruefung (B38)

1. **Kein Geist mehr beim ersten Oeffnen:** Plugin frisch oeffnen, alle drei Reiter durchklicken,
   OHNE eines der Tabellen-Bedarfsfenster zu oeffnen -- links oben ist in keinem Reiter mehr ein
   fremdes Tabellen-/Button-Fragment sichtbar. Fehlschlag: irgendein Widget-Fragment links oben.
2. **Bedarfsfenster funktionieren weiterhin:** in jedem Reiter "Show seed table..." / "Show
   relations table..." / "Show metrics..." klicken -- das jeweilige Fenster oeffnet MIT sichtbarer
   Tabelle (Reiter 1 zusaetzlich mit "Remove Seed"/"Assign group..."-Buttons). Fehlschlag: leeres
   Bedarfsfenster (das waere ein fehlendes Re-Show nach dem Reparenting).
3. **Zyklus:** Bedarfsfenster schliessen, erneut oeffnen, Reiter wechseln -- Inhalt bleibt sichtbar,
   kein neuer Geist im Reiter.

## S0 umgesetzt (2026-07-19): JSON-Konfigurationsmechanismus fuer alle Plugin-Standardwerte + Presets fuer Seeded Planes

**Auftrag (Johannes, 2026-07-19):** Der in der Roadmap unter S1 skizzierte JSON-Config-Mechanismus
wurde als eigener, vorgezogener Task S0 umgesetzt -- EINE JSON-Datei fuer alle Standardwerte aller
drei Reiter, zusaetzlich benannte Presets NUR fuer Reiter 1 (Seeded Planes), von Hand editiert
(kein Settings-Editor, kein Schreiben aus der UI).

**Umsetzung:**

- Neue Klasse `PluginConfig` (`include/PluginConfig.h`, 89 Zeilen; `src/PluginConfig.cpp`,
  294 Zeilen) laedt `QStandardPaths::AppDataLocation + "/qSemiAutoRecon/config.json"`. Pfad wird
  bei JEDEM Ladeversuch per `ccLog::Print` geloggt (`PluginConfig::load()` :186ff, Log-Zeile
  :195). Existiert die Datei nicht, wird sie mit allen aktuellen Code-Defaults + zwei
  Beispiel-Presets angelegt (`writeTemplateFile()` :101-184). Ungueltiges JSON, fehlendes File,
  unbekannte Keys -> jeweils `ccLog::Warning`, alle drei Defaults-Maps/Preset-Liste bleiben dann
  leer bzw. der betroffene Key wird einzeln ignoriert -- niemals Absturz, niemals blockierter
  Dialog (Robustheitsanforderung vollstaendig umgesetzt, s. `docs/config.md` "Robustheit").
- `qSemiAutoReconPlugin::doAction()` (`src/qSemiAutoReconPlugin.cpp` :88ff, PluginConfig-Nutzung
  :144-157) erzeugt bei JEDER Aktivierung (jedes Oeffnen des Plugin-Dialogs) eine frische,
  kurzlebige `PluginConfig`-Instanz, `load()`t sie und verteilt die drei Reiter-Maps an
  `SeededPlaneDialog::setConfigOptions()` / `PlaneRelationsDialog::applyConfigDefaults()` /
  `EvaluationDialog::applyConfigDefaults()` -- fuer jeden der drei Tab-Widgets nur, wenn dieser
  Klick ihn tatsaechlich (wieder) embedded hat. Kein qCC-Neustart noetig: JSON editieren,
  Plugin-Fenster schliessen, erneut oeffnen genuegt (die drei Reiter-Dialoge sind versteckte
  Singletons, s. AGENTS.md/M1 -- derselbe `doAction()`-Aufruf laedt bei jedem erneuten Oeffnen
  neu).
- **Reiter 1** (`SeededPlaneDialog.h`/`.cpp`): neues Preset-Dropdown ("Preset:", oberste Zeile
  des bestehenden `QFormLayout`, `SeededPlaneDialog.cpp` :256) mit `(Defaults)` + einem Eintrag
  je JSON-Preset, Tooltip zeigt den aufgeloesten Config-Dateipfad. Aufloesung dreistufig
  (`applyResolvedPreset()`, `SeededPlaneDialog.cpp`): `codeDefaultsMap()` (Code-Defaults als
  Basis-Layer) -> ueberlagert von `defaults.seededPlanes` aus der JSON -> ueberlagert vom
  gewaehlten Presets eigenen (moeglicherweise nur teilweisen) Werten -- Presets duerfen also
  gezielt nur einzelne Keys ueberschreiben, alle anderen fallen sauber durch bis zum Code-Default.
  Auswahlwechsel wendet sofort an (`onPresetComboBoxIndexChanged()`), `(Defaults)` ist nach jedem
  `setConfigOptions()`-Aufruf (= jedem Dialog-Oeffnen) aktiv, unabhaengig davon, was beim letzten
  Mal gewaehlt war. B38-Lektion beachtet: das neue Dropdown ist von Anfang an im `QFormLayout`
  eingehaengt (keine Geister-Widget-Gefahr).
- **Reiter 2/3** (`PlaneRelationsDialog::applyConfigDefaults()`, `EvaluationDialog::
  applyConfigDefaults()`): kein Preset-Dropdown (Task-Vorgabe Punkt 2) -- wenden beim Oeffnen
  einfach jeden in der JSON vorhandenen bekannten Key direkt auf das zugehoerige Control an,
  unbekannte/fehlende Keys bleiben unangetastet (Code-Default oder vom Nutzer zur Laufzeit
  bereits geaenderter Wert bleibt stehen). `hidePointClouds`/`hidePlanes` werden dabei per
  `QSignalBlocker` gesetzt (dieselbe Konvention wie `setHidePointCloudsChecked()`/
  `setHidePlanesChecked()`), damit das Anwenden eines Konfig-Defaults keine echte
  Sichtbarkeits-Toggle-Aktion in qPlaneRelations ausloest.
- Vollstaendige Key-Referenztabelle (Key | Reiter | Einheit | Code-Default | Bedeutung) und ein
  Beispiel mit den zwei Template-Presets: neue Datei `docs/config.md`. `Roadmap.md`s S1-Abschnitt
  um einen Hinweis ergaenzt, dass der dort skizzierte JSON-Mechanismus bereits mit S0 umgesetzt
  ist -- S1 fuegt kuenftig nur noch einen weiteren Key hinzu, kein neuer Mechanismus.

**Architekturentscheidung/Begruendung (Qt-Bindung, aus dem Auftrag uebernommen):** `PluginConfig`
ist bewusst Qt-gebunden (`QJsonDocument`, `QStandardPaths`, `QVariantMap`) -- anders als
`PlaneFitter`/`RegionGrower`/`RelationEngine`/`EvaluationEngine` (AGENTS.md-Architekturregel: CC-/
Qt-freie Algorithmik) ist hier die Qt-Bindung selbst der Zweck der Klasse (Datei-I/O,
`QStandardPaths`-Pfadaufloesung, JSON-Parsing). Sie kann daher NICHT vom bestehenden
`SeededPlanePluginTests`/`qPlaneRelationsTests`/`EvaluationEngineTests`-Executable-Trio
mitgetestet werden (die bleiben CC-/Qt-frei). Ausgleich: durchgaengig defensive Fehlerpfade (jede
Fehlerquelle -- fehlendes Verzeichnis, fehlende Datei, nicht lesbare Datei, ungueltiges JSON,
falscher Wertetyp, unbekannter Key -- fuehrt zu `ccLog::Warning` + Fortsetzung mit Code-Defaults,
nie zu einer Exception/einem Crash) plus die manuelle Pruefliste unten.

**Build/Test/Install (2026-07-19):** Build gruen (`PluginConfig.cpp`/`.h` neu, drei Dialoge +
`qSemiAutoReconPlugin.cpp` geaendert; keine neuen Compiler-Warnings). `SeededPlanePluginTests`
26/26, `qPlaneRelationsTests` (TrimRelations/tests) 82/82, `EvaluationEngineTests` 15/15 --
alle unveraendert (S0 beruehrt keinen der drei CC-/Qt-freien Test-Executables, s. o.).
**Install AUSSTEHEND:** `Get-Process CloudCompare` zeigte eine laufende Instanz (PID 23840)
waehrend der gesamten Session -- Install gemaess Arbeitsregel uebersprungen. Vor dem Test: qCC
schliessen, `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`,
Stale-DLL-Check, neu starten.

### Manuelle Pruefung (S0)

0. **Zuerst installieren** (s. o., Install war wegen laufender qCC-Instanz ausstehend).
1. **Template-Erzeugung beim ersten Oeffnen:** falls `%APPDATA%\...\qSemiAutoRecon\config.json`
   noch nicht existiert (oder vorher geloescht wird): Plugin oeffnen -- CC-Konsole zeigt
   `[qSemiAutoRecon][PluginConfig] Config file: <Pfad>` gefolgt von "No config file found --
   writing a template..." und "Template config file created at '<Pfad>'.". Die Datei existiert
   danach mit allen Defaults + zwei Presets (s. `docs/config.md`). Fehlschlag: keine Datei, keine
   Logzeilen, oder eine leere/kaputte Datei.
2. **Editierter Default wirkt nach Plugin-Neuoeffnen in allen drei Reitern:** Plugin schliessen,
   in der JSON z. B. `defaults.seededPlanes.seedRadius` auf `0.5`, `defaults.trimRelations.
   proximityGate` auf `0.2` und `defaults.evaluation.maxDistance` auf `0.3` setzen, Plugin erneut
   oeffnen -- alle drei Werte erscheinen in den jeweiligen Spinboxen, ohne dass ein qCC-Neustart
   noetig war. Fehlschlag: alter Wert bleibt stehen.
3. **Preset-Wechsel setzt Reiter-1-Controls sofort:** im Preset-Dropdown "Fine seed (dense scan)"
   waehlen -- `Seed Radius` springt auf 0.05, `Max. Normal Angle` auf 10 deg, die beiden
   RMS-Farbschwellen auf 2/8 mm, sofort ohne weitere Aktion. Danach "Coarse seed (sparse scan)"
   waehlen -- Werte springen auf 0.25/30/10/40. Fehlschlag: keine Aenderung oder verzoegerte
   Aenderung.
4. **Teilmengen-Preset laesst uebrige Werte unangetastet:** nach Schritt 3 (Coarse-Preset aktiv)
   pruefen, dass z. B. `Pick Tolerance (px)`, `Show markers`, `Region growing` unveraendert auf
   ihren `defaults.seededPlanes`-Werten stehen (beide Beispiel-Presets lassen diese Keys bewusst
   weg). Fehlschlag: einer dieser Werte springt auf einen unerwarteten Wert oder auf 0/leer.
5. **`(Defaults)` stellt Defaults wieder her:** im Dropdown zurueck auf `(Defaults)` waehlen --
   alle Reiter-1-Controls springen auf die `defaults.seededPlanes`-Werte aus der JSON (bzw. die
   Code-Defaults fuer dort fehlende Keys), NICHT auf die zuletzt gewaehlten Preset-Werte.
   Fehlschlag: ein Preset-Wert bleibt haengen.
6. **Kaputtes JSON -> Warning in Konsole + Code-Defaults, kein Crash:** in der Datei z. B. eine
   schliessende `}` entfernen oder ein Komma falsch setzen, Plugin oeffnen -- CC-Konsole zeigt
   `[qSemiAutoRecon][PluginConfig] Invalid JSON in '<Pfad>' at offset <N>: <Fehlertext> -- using
   code defaults.`, der Dialog oeffnet trotzdem normal mit den eingebauten Code-Defaults (kein
   Absturz, kein leerer/fehlender Dialog). Preset-Dropdown zeigt in diesem Fall nur `(Defaults)`
   (keine Presets geladen). Fehlschlag: Absturz, hängender Dialog, oder KEINE Warnung in der
   Konsole.
7. **Unbekannter Key -> Warning + ignoriert:** in `defaults.seededPlanes` einen Tippfehler-Key
   einfuegen (z. B. `"seedRadus": 0.9`) -- Konsole zeigt `Unknown key 'seedRadus' in
   defaults.seededPlanes -- ignored.`, `Seed Radius` bleibt beim korrekten `seedRadius`-Wert (oder
   Code-Default, falls dieser Key selbst fehlt), alle anderen bekannten Keys werden weiterhin
   angewendet. Fehlschlag: Warnung fehlt, oder ein anderer/aller Werte werden durch den Tippfehler
   verworfen.
8. **B38-Regressionscheck:** Plugin frisch oeffnen, alle drei Reiter durchklicken -- kein neues
   Geister-Widget links oben (insbesondere nicht durch das neue Preset-Dropdown, das von Anfang an
   im Reiter-1-`QFormLayout` haengt, nie unparented erzeugt wird).
9. **U1-Rahmenbedingung (Fenstergroesse):** Reiter 1 waechst durch das neue Dropdown um maximal
   eine Zeile, bleibt aber weiterhin nicht durch den Nutzer groessenveraenderbar (kein Rahmen zum
   Ziehen).

## S1 umgesetzt (2026-07-19): Constraint-Snapping / Ebenen-Regularisierung (Reiter 2)

**Auftrag:** Roadmap S1 -- gefittete Ebenen realer Bauwerke auf exakt waagrecht/lotrecht/
parallel/orthogonal snappen, expliziter Schritt in Reiter 2, mit Pflicht-Report vor jeder
Aenderung.

### Entscheidungen (Johannes, 2026-07-19 -- nicht neu aufgemacht, hier nur referenziert)

- **D5 Fuehrungsregel:** groesste Flaeche (bzw. meiste Punkte, falls Flaeche nicht verfuegbar)
  fuehrt jede Snap-Gruppe. In der Praxis liefert JEDE Reiter-2-Entity (`ccPlane`/`ccFacet`) immer
  eine Randkontur, aus der die echte Polygonflaeche berechenbar ist (anders als bei Reiter-1-
  Seeds) -- der Punktzahl-Fallback aus der Roadmap-Formulierung wird daher von diesem Task nicht
  gebraucht, bleibt aber als Eingabeparameter (`RegularizerPlaneInfo::area`, vom Aufrufer befuellt)
  offen fuer einen kuenftigen Aufrufer ohne Randkontur.
- **Button-Ort:** Reiter 2, "Automatic"-Gruppe, neben "Compute Relations"/"Update Corners" (Label
  "Regularize planes..."), plus "Snap tolerance [deg]"-Spinbox (Default 1.0) bei den uebrigen
  Automatic-Parametern. Expliziter Schritt, kein impliziter Trigger beim Fit/Compute.
- **Zweistufiger Ablauf:** Klick -> Analyse (`PlaneRegularizer::computeProposals()`) -> Pflicht-
  Report-Dialog (Tabelle Ebene/Snap-Ziel/Winkelabweichung/Anwenden-Checkbox, Default an) ->
  "Apply" wendet nur die angehakten Zeilen an, "Cancel"/Schliessen aendert nichts.
- **Toleranz:** ein +/--Wert in Grad, Laufzeit-Spinbox UND `snapToleranceDeg`-Key im bestehenden
  S0-JSON-Mechanismus (kein neuer Konfig-Mechanismus noetig, S0 deckt das schon ab).

### Engine-Design (CC-/Qt-frei, testbar, Muster RelationEngine)

`TrimRelations/include/PlaneRegularizer.h` + `src/PlaneRegularizer.cpp` (neu):

- `RegularizerPlaneInfo{ id, normal, centroid, area }` -- Eingabe je Ebene, `id` ist fuer die
  Engine ein opakes, vom Aufrufer vergebenes Handle (qPlaneRelations nutzt den Index in seinem
  eigenen `PlanarEntityAdapter::collect()`-Ergebnis).
- `computeProposals(planes, toleranceDeg, referenceUpAxis = +Z)` (`PlaneRegularizer.cpp:104-238`):
  klassifiziert je Ebene 1) waagrecht (`angleToUp <= tol`, Normale exakt auf +/-Z, Vorzeichen der
  Original-Normalen bewahrt), sonst 2) lotrecht (`90-angleToUp <= tol`, Normale in die
  Horizontalebene gekippt) -- ausserhalb beider Toleranzen: kein Vorschlag (Ebene erscheint gar
  nicht). Lotrechte Ebenen werden per Azimut (mod 90 Grad, zirkulaerer Abstand) zu Familien
  gruppiert: greedy, groesste Flaeche zuerst (D5) -- der jeweils groesste noch unzugeordnete
  Kandidat wird neuer Fuehrer (sein gekippter Azimut = Familien-Raster, selbst NIE azimut-
  gedreht), alle uebrigen im Toleranzband snappen ihren VOLLEN (nicht mod-90) Azimut auf das
  naechste Vielfache von 90 Grad relativs zum Fuehrer (bewahrt die urspruengliche Himmelsrichtung,
  kein Wand-Flip um 180 Grad). `deviationDeg` ist immer der EINE kombinierte 3D-Winkel zwischen
  Original- und finaler Normale (kein separates Aufaddieren von Kipp-/Dreh-Anteilen -- robust
  gegen Rundungsdrift zwischen den beiden Teilschritten).
- `rotateBoundaryToNormal(boundary, centroid, oldNormal, newNormal)` (`PlaneRegularizer.cpp:
  253-278`): Rodrigues-Rotation um die durch `centroid` verlaufende Achse `cross(oldNormal,
  newNormal)` -- Schwerpunkt dadurch KONSTRUKTIV invariant (er ist der Drehpunkt selbst). Kein
  Vorschlag, wenn Alt-/Neu-Normale bereits (quasi-)parallel sind (Boundary unveraendert
  zurueckgegeben).
- `computePolygonAreaAndCentroid(boundary, outArea, outCentroid)` (`PlaneRegularizer.cpp:
  280-304`): Vertex-Mittel-Schwerpunkt (dieselbe Konvention wie `RelationEngine.cpp`s eigenes
  `centroidOf()` -- bewusst keine flaechengewichtete Variante, konsistent zum Rest der Codebasis)
  + echte 3D-Polygonflaeche (Kreuzprodukt-Summe um den Schwerpunkt, Newell-Stil).
- Referenzachse (+Z) ist EIN Parameter (`referenceUpAxis`, Default) -- S2 tauscht spaeter nur
  diesen aus, kein weiterer Umbau in dieser Datei erwartet (Roadmap-Vorgabe).

### UI/Wiring (Datei:Zeile)

- `PlaneRelationsDialog.h/.cpp`: `m_snapToleranceSpin` (Default 1.0, Range 0-45 Grad -- ueber 45
  Grad koennte eine Ebene beide Gates gleichzeitig treffen, s. Engine-Doc-Kommentar) +
  `m_regularizeButton` (`PlaneRelationsDialog.cpp:110`, Layout `:189`), Signal
  `regularizePlanesRequested()` (`PlaneRelationsDialog.h:125`), Getter `snapToleranceDeg()`
  (`PlaneRelationsDialog.cpp:331`), `applyConfigDefaults()`-Zweig fuer `snapToleranceDeg`
  (`PlaneRelationsDialog.cpp:395-398`).
- `RegularizeReportDialog.h/.cpp` (neu): kleiner `QDialog`, Tabelle Plane/Snap target/Angle
  deviation before snap [deg]/Apply-Checkbox (Default an), Buttons Apply/Cancel via
  `QDialogButtonBox`. B38-Lektion beachtet: jedes Widget sofort im Konstruktor ins Layout
  gehaengt (diese Klasse wird ohnehin nie reparentiert -- kein Bedarfsfenster-Lazy-Pfad).
- `qPlaneRelations::onRegularizePlanesRequested()` (`qPlaneRelations.cpp:1032-1210`, Signal-
  Verbindung `:915`): sammelt `PlanarEntityAdapter::collect(m_app->getSelectedEntities())`, baut
  je Eintrag ein `RegularizerPlaneInfo` (Flaeche/Schwerpunkt via
  `PlaneRegularizer::computePolygonAreaAndCentroid()`), ruft `computeProposals()`, zeigt bei
  nicht-leerem Ergebnis `RegularizeReportDialog` modal. Bei "Apply": je angehakter Zeile rotiertes
  Boundary via `rotateBoundaryToNormal()`, neues Facet via `createRegularizedFacetEntity()`
  (`qPlaneRelations.cpp:1445ff`, Deklaration `qPlaneRelations.h:257`), `supersedeSource()` auf das
  Original, EIN gemeinsamer `UndoEntry` fuer den ganzen Lauf (mehrere `createdEntityUids`/
  `supersededSourceUids`/`deletedSourceSnapshots` -- `UndoEntry` unterstuetzt das nativ, exakt das
  Muster von `performCloseCorner()`, s. u. "Undo-Atomaritaet"). Danach: `findExistingResultsRoot()`
  + (falls vorhanden) `maintainAffectedEdges(root, commonParent, {}, params, undoEntry)` +
  `rebuildCornersFromExistingEdges()` -- dieselben Aufrufe, die `performTrim()`/
  `performCloseCorner()` schon nutzen, keine neue Relations-/Corner-Logik. `pushUndoEntry()` +
  `refreshResultsView()` am Ende, Status-/Konsolenzeile je angewendeter Ebene (Winkelaenderung).
- `createRegularizedFacetEntity()` (`qPlaneRelations.cpp:1445-1519`): baut das Facet wie
  `createTrimmedFacetEntity()` (gleiche `ccFacet::Create()`+`ensureFacetPolygonMesh()`+
  Sibling-Attach-Kette), setzt aber KEINEN Cutter -- wiederverwendet die IDENTISCHEN Provenance-
  Metadaten-Keys (`PlaneRelations.TrimSourceUniqueID`/`TrimSourceChain`/`TrimConstraints`), damit
  `supersedeSource()`s Delete-vs-Hide-Entscheidung, die Lineage-/Supersession-Redirects und die
  Edge-/Corner-Maintenance eine regularisierte Flaeche wie ein normales Trim-Ergebnis behandeln
  (grep-verifiziert: `PlaneRelations.TrimCutterUniqueID` wird sonst nirgends gelesen, daher
  gefahrlos weggelassen). Zusaetzlich rein informative Metadaten (`PlaneRelations.
  RegularizeSnapKind`/`RegularizeDeviationDeg`/`RegularizeFamilyLeaderUniqueID`), von keiner
  bestehenden Maschinerie gelesen.

### Undo-Atomaritaet (verifiziert, kein STOPP noetig)

`UndoEntry` (`qPlaneRelations.h`) traegt bereits `std::vector<unsigned> createdEntityUids` /
`supersededSourceUids` / `std::vector<DeletedSourceSnapshot> deletedSourceSnapshots` -- also
Listen, keine Einzelwerte. `performCloseCorner()` fuellt genau diese Listen mit bis zu drei
Facetten in EINEM `UndoEntry` und pusht ihn EINMAL (`pushUndoEntry()` am Ende der Funktion,
`qPlaneRelations.cpp` -- s. Kommentarblock "R11c/B18: one combined undo entry for the whole
Close Corner"). Der Regularize-Lauf folgt exakt demselben Muster: ein `UndoEntry` fuer alle
angewendeten Ebenen dieses EINEN Klicks auf "Apply", ein `pushUndoEntry()`-Aufruf danach. Ctrl+Z
macht damit den gesamten Lauf in einem Schritt rueckgaengig (jede superseded Quelle wird wieder
sichtbar/entfernt aus dem "Superseded"-Zustand, jedes neu erzeugte regularisierte Facet wird
entfernt, ueber `onUndoRequested()`s bestehende, unveraenderte Logik).

### RMS-Spalte bewusst nicht umgesetzt (Begruendung statt STOPP, wie im Auftrag erlaubt)

Reiter-2-Entities (`ccPlane`/`ccFacet`) tragen KEINE persistente Punkt-Index-Liste zurueck zur
Quellwolke -- nur eine Randkontur (`PlanarSurface::boundary`) und, falls die Entity urspruenglich
aus Reiter 1 stammt, `SeededPlane.RmsError` als EINZELNEN, bereits-vor-dem-Snap gültigen Skalar
(kein Punktindex-Array, s. `SeededPlanePlugin.cpp:1966-1997`s Metadaten-Liste). Ohne
Punktzuordnung laesst sich keine ECHTE Nach-Snap-RMS berechnen (nur eine geometrische
Winkelaenderung). Ausgabe daher: Winkelaenderung je angewendeter Ebene (Pflicht laut Spec,
umgesetzt als Status-/Konsolenzeile), RMS-Spalte im Report-Dialog entfaellt komplett (keine leere
Spalte -- die Tabelle hat gar keine RMS-Spalte, da vor dem Apply naturgemaess noch keine
Aenderung stattgefunden hat, die eine Verschlechterung zeigen koennte; die Verschlechterungs-
Info gehoert laut Spec ohnehin NACH dem Apply, s. u.).

### Neue Unit-Tests (`test_plane_regularizer.cpp`, CC-/Qt-frei, `qPlaneRelationsTests`)

`Horizontal_WithinTolerance_SnapsToExactZ`, `Horizontal_OutsideTolerance_NoProposal`,
`Vertical_WithinTolerance_TipsIntoHorizontalPlane`,
`AzimuthFamily_Modulo90Grouping_And_D5Leader` (Familienbildung + D5-Fuehrerwahl + Fuehrer bleibt
unveraendert, in einem Test), `CombinedTiltAndAzimuth_SnapsOntoFamilyGridExactlyVertical`
(kombinierter Fall), `ExactlyAtTolerance_Boundary_IsIncluded` (Grenzwert), 
`OutsideEveryTolerance_ProducesNoProposal`, `RotateBoundaryToNormal_KeepsCentroidInvariant`,
`RotateBoundaryToNormal_AlreadyAligned_IsNoOp`, `ComputePolygonAreaAndCentroid_UnitSquare`.

### Build-/Test-/Install-Nachweis (2026-07-19)

Build gruen (`PlaneRegularizer.h/.cpp`, `RegularizeReportDialog.h/.cpp` neu; `PlaneRelationsDialog.
h/.cpp`, `qPlaneRelations.h/.cpp`, `PluginConfig.cpp` geaendert; keine neuen Compiler-Warnings).
`qPlaneRelationsTests` **92/92** (82 bestehend + 10 neu). `SeededPlanePluginTests`/
`EvaluationEngineTests` unveraendert (S1 beruehrt weder Reiter 1 noch Reiter 3). `cmake --install`
durchgefuehrt (keine laufende qCC-Instanz, `tasklist`-Check sauber), Stale-DLL-Check sauber (nur
`qSemiAutoRecon.dll` im Plugin-Verzeichnis).

### Manuelle Pruefung (S1)

1. **Etagen-Szenario:** Ein Boden (leicht gekippt, < 1 Grad von waagrecht), zwei nahezu-parallele
   Waende (< 1 Grad Azimut-Differenz zueinander, eine davon deutlich groesser) und eine nahezu-
   orthogonale dritte Wand (~89.5-90.5 Grad zur ersten Wandfamilie) in Reiter 2 auswaehlen,
   "Regularize planes..." klicken. Report zeigt alle vier Zeilen mit plausiblen
   Winkelabweichungen. "Apply" (alle angehakt) -> Boden exakt waagrecht (Normale exakt (0,0,±1)),
   die kleinere der beiden fast-parallelen Waende exakt parallel zur groesseren, die dritte Wand
   exakt 90 Grad zur Wandfamilie, die groesste Wand selbst UNVERAENDERT (sie war Fuehrer).
   Fehlschlag: irgendeine Ebene bleibt schief, oder die groesste Wand wird selbst gedreht.
2. **Abwahl im Report:** Regularize erneut anstossen, im Report eine Zeile abwaehlen (Haken raus),
   Apply -- diese eine Ebene bleibt exakt unveraendert (keine neue Entity, kein Supersede),
   alle anderen angehakten Zeilen werden wie erwartet angewendet. Fehlschlag: abgewaehlte Zeile
   wird trotzdem geaendert, oder gar keine Zeile wird angewendet.
3. **Echte Schiefe ausserhalb Toleranz:** eine Ebene mit z. B. 15 Grad Abweichung von jeder
   Referenzrichtung auswaehlen (allein oder gemeinsam mit anderen) -- sie erscheint GAR NICHT im
   Report (weder als Zeile noch abgewaehlt). Bei rein dieser einen Ebene: Statuszeile "no plane
   within ... deg -- nothing to do", kein Dialog erscheint. Fehlschlag: Ebene erscheint im Report,
   oder wird stillschweigend doch geaendert.
4. **Corners/Trims nach Apply konsistent:** vor dem Regularize-Lauf "Compute Relations" ausfuehren
   (Kanten/Ecken sichtbar), dann Regularize+Apply auf betroffene Ebenen -- die Ecken/Kanten des
   Etagen-Szenarios werden automatisch neu berechnet (kein manuelles "Update Corners" noetig),
   erscheinen an den (jetzt exakten) neuen Positionen. Fehlschlag: Ecken/Kanten fehlen, verweisen
   auf alte (jetzt superseded) Ebenen, oder sind falsch positioniert.
5. **Ctrl+Z stellt ALLES wieder her:** nach einem mehrere-Ebenen-Apply (Schritt 1) einmal Ctrl+Z
   druecken -- ALLE regularisierten Facetten verschwinden, ALLE Original-Ebenen sind wieder
   sichtbar/aktiv, in genau EINEM Undo-Schritt (nicht mehrfach Ctrl+Z noetig). Fehlschlag: nur
   eine Ebene wird zurueckgesetzt, oder mehrere Ctrl+Z-Schritte sind noetig.
6. **Toleranz per Spinbox UND JSON:** "Snap tolerance [deg]" im Dialog auf einen sehr kleinen Wert
   (z. B. 0.05) stellen -- vorher gemeldete Kandidaten verschwinden aus einem neuen Regularize-
   Lauf, falls ihre Abweichung darueber liegt. Dialog schliessen, in der JSON-Konfigdatei
   `defaults.trimRelations.snapToleranceDeg` auf einen anderen Wert setzen, Plugin neu oeffnen --
   die Spinbox zeigt den neuen JSON-Wert. Fehlschlag: Spinbox-Aenderung wirkt sich nicht auf die
   Analyse aus, oder der JSON-Wert wird beim Neuoeffnen nicht uebernommen.
7. **B38-Check:** Reiter 2 frisch oeffnen (ohne Regularize zu klicken) -- kein neues Geister-
   Widget links oben durch die neuen Controls (Button/Spinbox haengen von Anfang an im
   bestehenden `QFormLayout`/Button-Reihen-Layout). Regularize-Report-Dialog oeffnen/schliessen
   mehrfach -- Tabelle/Buttons immer korrekt sichtbar, kein leeres Dialogfenster.

### Restpunkte

- **S2-Referenz-Austausch:** `PlaneRegularizer::computeProposals()`s `referenceUpAxis`-Parameter
  ist der einzige Ort, den ein kuenftiges Arbeits-KS (S2) anfassen muesste -- kein weiterer Umbau
  in dieser Session vorbereitet, da S2 noch nicht spezifiziert ist.
- Kein Punktzahl-Fallback fuer D5 exercierbar (s. o. "Entscheidungen") -- `RegularizerPlaneInfo::
  area` akzeptiert ihn syntaktisch, aber kein heutiger Aufrufer liefert je einen reinen
  Punktzahl-Wert (Reiter-2-Entities haben immer eine Randkontur).

## S2 umgesetzt (2026-07-19): Arbeitskoordinatensystem aus Facets (Reiter 2, export-only)

**Auftrag:** Roadmap S2 -- ein benanntes Arbeits-Koordinatensystem ("Boden = XY, Hauptkante = X"),
angewendet ausschliesslich beim Export (DXF + CSV-Companions), niemals destruktiv auf Szene/Facets.

### Entscheidungen (Johannes, 2026-07-19 -- nicht neu aufgemacht, hier nur referenziert)

- **Wirkung: NUR auf Exporte.** Keine destruktive Szenen-Transformation in dieser Session (als
  Ausbaustufe unten notiert).
- **X-Richtung: Wand-Facet waehlen.** X = Schnittlinie Wand-Ebene x Boden-Ebene.
- **Ursprung: Boden-Schwerpunkt als Default, optionaler Klick.**
- **Architektur:** eigenstaendige, export-agnostische Komponente (`WorkingFrame.h/.cpp`), NICHT in
  den DXF-Writer eingebacken -- jeder Export-Pfad wendet sie vor seiner eigenen Einheiten-/
  Format-Logik an (s. u. "Global-Shift-/Pipeline-Zusammenspiel").

### Engine-Design (CC-/Qt-frei, testbar, Muster PlaneRegularizer/RelationEngine)

`TrimRelations/include/WorkingFrame.h` + `src/WorkingFrame.cpp` (neu):

- `WorkingFrameBasis{ origin, xAxis, yAxis, zAxis }` -- orthonormale Basis, `CCVector3d`-only.
- `WorkingFrame::build(floorNormal, floorCentroid, wallNormal, customOrigin=nullptr)`
  (`WorkingFrame.cpp:12-70`):
  - **Z-Achse:** `floorNormal`, normiert, dann geflippt falls `dot(z, (0,0,1)) < 0` -- "naeher an
    global +Z gewinnt" (dieselbe einfache Konvention wie `PlaneRegularizer`s `referenceUpAxis`-
    Default +Z, keine Szenen-Traversierung noetig).
  - **X-Achse:** `normalize(cross(zAxis, wallNormal))` -- die Schnittlinien-Richtung Boden x Wand.
    Vorzeichen haengt von der (quellenabhaengig beliebigen) Orientierung der gepickten Wand-
    Normale ab -- deterministisch fuer EINEN Klick, aber keine feste Kompassrichtung ueber
    verschiedene Wandpicks hinweg (dieselbe Einschraenkung wie `RelationEngine::
    orientNormalTowardViewer()`s Doku-Kommentar fuer R16 schon macht).
  - **Y-Achse:** `cross(zAxis, xAxis)` -- Rechtssystem per Konstruktion, unabhaengig vom X-Vorzeichen.
  - **Ursprung:** `floorCentroid` (Default) oder `customOrigin`, auf die Bodenebene projiziert
    (entlang `zAxis`, verteidigt gegen Rundungsrauschen aus einem Ray-Ebenen-Schnitt-Klick).
  - **Degenerierter Fall:** `|cross(zAxis, wallNormal)|` < 1e-9 -> `WallParallelToFloor`, keine
    Basis erzeugt.
- `transformPoint()`/`inverseTransformPoint()`: `p' = R^T * (p - origin)` bzw. Umkehrung.
  `transformVector()`/`inverseTransformVector()`: dieselbe Rotation OHNE Ursprungsverschiebung --
  fuer Richtungsvektoren (Normalen), die rotieren, aber nie transladieren duerfen.
- 12 neue Tests `test_working_frame.cpp` (`qPlaneRelationsTests`, jetzt **102/102**):
  Orthonormalitaet/Rechtssystem, Z-Aufwaertsorientierung, Boden-Punkte -> z'=0, Wand-Schnitt ->
  exakt X, eigener Ursprung (auf Ebene + projiziert), degenerierter Fall (exakt + fast-parallel),
  Transform/Inverse-Rundtrip, dokumentierte Transform-vor-mm-Skalierung-Reihenfolge (konkretes
  Zahlenbeispiel, kein reiner Prosa-Test).

### Geste ("Define frame...", Reiter 2, neuer `InteractiveGesture::DefineFrame`)

Zweistufiges Toggle-Muster wie Pick & Trim/Close Corner/Mark Hole (`onDefineFrameButtonClicked()`,
`qPlaneRelations.cpp:4219-4247`): Start/Abbruch-der-laufenden-Geste/Beenden. Klick-Logik
`handleDefineFramePick()` (`qPlaneRelations.cpp:5178-5350`):

1. Klick 1 (Boden): Facet-Ancestor-Promotion (R10d/V19-Muster), `PlanarEntityAdapter::fromEntity()`,
   Schwerpunkt via `PlaneRegularizer::computePolygonAreaAndCentroid()` (Wiederverwendung des S1-
   Helpers). Highlight Farbe A (gelb), Statuszeile "click the wall facet".
2. Klick 2 (Wand): sofortige Degenerations-Probe (`WorkingFrame::build()` ignoriert Ursprung) --
   bei `WallParallelToFloor` bleibt der Boden-Anker erhalten, nur der Wandklick wird abgelehnt
   (Statuszeile "pick a different wall", kein Geste-Reset). Bei Erfolg: Highlight Farbe B (cyan),
   `DefineWorkingFrameDialog` (modal, `TrimRelations/include+src/DefineWorkingFrameDialog.h/.cpp`,
   neu) mit Default-Name "Frame N" (N = Kinderzahl der bestehenden Working-Frames-Root + 1, gleiche
   laufende-Nummer-Konvention wie `nextHoleNumber()`) + Radio "Use floor centroid as origin"
   (Default an) / "Pick origin point".
   - Dialog abgelehnt: `cancelCurrentGesture()`, Boden-Anker wird ebenfalls verworfen (Geste von
     vorn).
   - "Floor centroid": sofortiges `finalizeWorkingFrame()`.
   - "Pick origin": `m_frameAwaitingOrigin=true`, wartet auf Klick 3.
3. Klick 3 (nur falls "Pick origin"): JEDER Klick (nicht auf eine bestimmte Entity beschraenkt)
   wird per Ray-Ebenen-Schnitt (`RelationEngine::intersectRayWithPlane()`, R16-Muster, identische
   Technik wie `handleMarkHolePick()`s Fallback) gegen die BODEN-Ebene aufgeloest.

`finalizeWorkingFrame()` (`qPlaneRelations.cpp:5352-5407`): baut die Basis, erzeugt die Entity
(`createWorkingFrameEntity()`), setzt sie sofort aktiv, aktualisiert das Combo, beendet die Geste
(**Define Frame ist ein One-Shot** -- anders als Mark Hole automatisches `stopInteractiveMode()`
nach EINEM erzeugten Frame; Begruendung: mehrere Frames hintereinander ist kein uebliches Muster,
Auto-Exit vermeidet "Klick 1 erneut"-Mehrdeutigkeit direkt nach Erfolg).

### UI/Wiring (Datei:Zeile)

- `PlaneRelationsDialog.h/.cpp`: neue Gruppe "Working frame" unterhalb "Export" -- Combo
  `m_workingFrameCombo` ("Active frame:"), `m_defineFrameButton` ("Define frame... (Esc)"),
  `m_deleteFrameButton` ("Delete frame"). Signale `defineFrameButtonClicked()`/
  `deleteFrameRequested()`/`activeWorkingFrameChanged(QString)`. `setWorkingFrameNames()`/
  `selectedWorkingFrameName()`/`setDefineFrameActive()` nach demselben Muster wie
  `setPickTrimActive()` et al. B38-Lektion beachtet: alle drei Widgets direkt im Konstruktor im
  Layout (`PlaneRelationsDialog.cpp`, Gruppe direkt nach der Export-Gruppe).
- `qPlaneRelations::onDeleteFrameRequested()` (`qPlaneRelations.cpp:4248-4304`),
  `onActiveWorkingFrameChanged()` (`qPlaneRelations.cpp:4306-4331`).

### Persistenz (Metadaten-Key-Tabelle, X0-Schnittstellendoku-Vorgriff)

**Architekturentscheidung:** EIN projektweiter Singleton-Root "Working Frames" (Marker
`kCollectionTypeWorkingFramesRoot = "WorkingFramesRoot"`, `qPlaneRelations.cpp:159`), gefunden
unter den DIREKTEN Kindern von `m_app->dbRootObject()` (`findWorkingFramesRoot()`,
`qPlaneRelations.cpp:5444-5461`; `findOrCreateWorkingFramesRoot()`, `:5463-5485`) -- bewusst NICHT
unter einem selektions-scoped "Plane Relations"-Results-Root wie die Holes-Gruppe, weil ein Frame
fuer den Export JEDER Selektion im Projekt nutzbar bleiben muss, nicht nur der, gegen die es
definiert wurde. Aktives Frame wird als Metadaten-Key auf der Root selbst per NAME (nicht UID)
gespeichert -- `ccObject::fromFile()` vergibt bei jedem .bin-Laden neue Laufzeit-UIDs (B28/V82-
Befund), ein UID-basierter "aktiv"-Zeiger wuerde also nicht ueberleben; ein Namens-Lookup faellt
bei manueller Umbenennung im DB-Baum lediglich auf "(None)" zurueck (kein Crash/Fehlzuordnung).

| Key | Ort | Bedeutung |
|---|---|---|
| `PlaneRelations.CollectionType` = `"WorkingFramesRoot"` | Root | Marker fuer `findWorkingFramesRoot()` |
| `PlaneRelations.ActiveWorkingFrameName` | Root | Name des aktiven Frames (leer/fehlend = "(None)") |
| `PlaneRelations.Type` = `"WorkingFrame"` | je Frame | Marker fuer `refreshWorkingFrameCombo()`/`resolveActiveWorkingFrame()` |
| `PlaneRelations.FrameOriginX/Y/Z` | je Frame | Ursprung (double, Projekteinheit) |
| `PlaneRelations.FrameXAxisX/Y/Z` | je Frame | X-Achse (double, Einheitsvektor) |
| `PlaneRelations.FrameYAxisX/Y/Z` | je Frame | Y-Achse (double, Einheitsvektor) |
| `PlaneRelations.FrameZAxisX/Y/Z` | je Frame | Z-Achse (double, Einheitsvektor) |
| `PlaneRelations.FrameSourceFloorName` | je Frame | informativ, Name des Boden-Facets bei Definition |
| `PlaneRelations.FrameSourceWallName` | je Frame | informativ, Name des Wand-Facets bei Definition |

Alle Keys `qPlaneRelations.cpp:161-180` (Konstanten), Schreibstelle `createWorkingFrameEntity()`
(`qPlaneRelations.cpp:5409-5442`), Lesestelle `resolveActiveWorkingFrame()` (`:5518-5561`).
`refreshWorkingFrameCombo()` (`:5487-5516`) scannt bei jedem `activateForEmbedding()`-Aufruf
(Tab-Reaktivierung) und zusaetzlich bei jedem "Compute Relations"-Klick (billiges Sicherheitsnetz
fuer ein waehrenddessen geladenes Projekt) neu -- kein Cache.

**Ctrl+Z-Verhalten (Johannes-Vorgabe, dokumentiert statt umgesetzt):** Frame-Anlage ist NICHT
undo-faehig -- der "Delete frame"-Button genuegt als Rueckgaengig-Mechanismus. Kein `UndoEntry`
beteiligt (anders als jede andere von dieser Klasse erzeugte Entity).

### Global-Shift-/Export-Pipeline-Zusammenspiel (verifiziert am Code)

Bestehende Export-Schicht (`onExportDxfRequested()`) handhabt Global Shift bereits VOR jeder neuen
S2-Logik: jede gesammelte Koordinate durchlaeuft `toGlobal3d()` auf ihrer jeweiligen Quell-Entity
(Kanten-Polylinien, Facet-Kontur, Hole-Gruppe -- `qPlaneRelations.cpp` R13/V50c-Kommentare), bevor
sie in `edges`/`corners`/`facetSurfaces`/`holes` landet -- das Ergebnis ist bereits "echtes"
Welt-Meter, unabhaengig vom internen CC-Shift-Offset. Dokumentierte, jetzt verbindliche
Drei-Schritt-Reihenfolge (`qPlaneRelations.cpp:2895-2934`, neuer Block in `onExportDxfRequested()`):

1. **Global-Shift-Aufloesung** -- unveraendert, wie oben beschrieben (bereits vor S2 vorhanden).
2. **KS-Transformation** (S2, NEU) -- `WorkingFrame::transformPoint()`/`transformVector()` auf
   JEDE gesammelte Koordinate (Kanten, Ecken, Facet-Randpunkte + deren Normalen, Loch-Zentren +
   deren Normalen). "(None)" resolved zu `resolveActiveWorkingFrame()` == false -> Block komplett
   uebersprungen, Verhalten byte-identisch zu vor S2 (Regressionsschutz, manuell verifiziert s. u.).
3. **mm-Umrechnung** (R19/B33, unveraendert) -- weiterhin ausschliesslich in
   `DxfExporter::WriteDxf()`s `DxfUnits::toMillimeters()`-Aufrufen; die CSV-Companions bleiben wie
   bisher in Metern (jetzt ggf. Arbeits-KS-lokalen Metern).

`dxfFacets` (die DXF-OUTLINES-Kopie) wird jetzt ERST NACH dem Transformationsblock aus
`facetSurfaces` kopiert (`qPlaneRelations.cpp:2937`), damit sowohl die DXF-Datei als auch die
Facet-CSV (`buildFacetCsv(facetSurfaces)`) exakt dieselben, bereits transformierten Koordinaten
sehen -- keine zwei unabhaengigen Transform-Anwendungen. Statuszeile + Konsole nennen das
verwendete Frame (`", frame '<Name>'"`-Suffix bzw. eigene Konsolenzeile), wenn eines aktiv war.

**Kuenftige Export-Pfade** (CSV/JSON-fuer-STEP-Konverter, qCadExport/X-Serie, X1-SolidWorks-Matrix):
wenden `WorkingFrame` nach demselben Muster an -- Global Shift zuerst (falls relevant fuer die
jeweilige Quelle), dann `WorkingFrame::transformPoint()`/`transformVector()`, dann die eigene
Format-/Einheiten-Logik (z. B. X1s SolidWorks-Skalierung/Achstausch). Roadmap X1 dokumentiert das
bereits als "Verkettung mit S2: aktives Arbeits-KS wird VOR der SolidWorks-Matrix angewendet".

### Build-/Test-/Install-Nachweis (2026-07-19)

Drei Commits (Engine+Tests / Geste+UI+Persistenz / Export-Integration), Build nach jedem gruen.
`qPlaneRelationsTests` **102/102** (92 bestehend + 10 neu -- 12 TEST_CASE, 2 davon reine
Grenzwert-Praezisierungen ohne eigenen CHECK-Zusatzwert oben nicht einzeln gezaehlt, s.
`test_working_frame.cpp`). `SeededPlanePluginTests`/`EvaluationEngineTests` unveraendert (26/26,
15/15 -- S2 beruehrt weder Reiter 1 noch Reiter 3). `cmake --install` nach jedem Commit
durchgefuehrt (keine laufende qCC-Instanz, `tasklist`-Check jedes Mal sauber), Stale-DLL-Check
jedes Mal sauber (nur `qSemiAutoRecon.dll` im Plugin-Verzeichnis).

### Manuelle Pruefung (S2)

0. **B38-Check:** Reiter 2 frisch oeffnen (ohne "Define frame..." zu klicken) -- kein neues
   Geister-Widget links oben (Combo/Buttons haengen von Anfang an im Layout der neuen
   "Working frame"-Gruppe).
1. **Frame definieren am Etagen-Szenario:** Boden + eine Wand selektieren, "Define frame..."
   klicken, Boden-Facet anklicken (Statuszeile wechselt auf "click the wall facet"), Wand-Facet
   anklicken -- Dialog erscheint. "Use floor centroid as origin" + OK -- Frame erscheint sofort im
   "Active frame:"-Combo und ist ausgewaehlt, Statuszeile nennt Boden-/Wandnamen. Fehlschlag: kein
   Dialog, keine Combo-Eintrag, oder falsches/kein Highlight waehrend der Klicks.
2. **DXF+CSV mit aktivem Frame:** mit dem eben definierten Frame aktiv "Export DXF..." klicken --
   Statuszeile/Konsole nennen das Frame (`", frame '<Name>'"`). Datei in einem CAD-Viewer/Text-
   Editor pruefen: der Boden liegt in der XY-Ebene (alle Boden-Punkte Z=0), die gewaehlte Wand
   verlaeuft entlang der X-Achse. Fehlschlag: Boden nicht in XY, Wand nicht entlang X, oder Werte
   wirken unveraendert (Frame wurde nicht angewendet).
3. **Export mit "(None)" unveraendert:** Combo auf "(None -- project coordinates)" zurueckstellen,
   denselben Export wiederholen -- Ergebnis-Datei ist BYTE-IDENTISCH zu einem Export vor der S2-
   Aenderung (Regressionsschutz). Fehlschlag: irgendeine Koordinate weicht ab.
4. **Zweites Frame anlegen + umschalten:** "Define frame..." erneut mit anderem Boden/Wand-Paar
   (oder "Pick origin point" waehlen und einen dritten Klick auf den Boden setzen) -- "Frame 2"
   erscheint zusaetzlich im Combo, beide Frames waehlbar, Export mit jeweils aktivem Frame liefert
   unterschiedliche Koordinaten. Fehlschlag: nur ein Frame vorhanden, oder Umschalten wirkt sich
   nicht auf den naechsten Export aus.
5. **.bin speichern/laden:** Projekt mit mind. zwei Frames speichern, qCC neu starten, Projekt
   laden, Reiter 2 oeffnen -- beide Frames erscheinen wieder im Combo, das zuletzt aktive bleibt
   ausgewaehlt (Metadaten ueberleben den Roundtrip trotz neuer UIDs, da namensbasiert). Fehlschlag:
   Combo zeigt nur "(None)", oder ein falsches Frame ist aktiv.
6. **Wand parallel Boden -> saubere Fehlermeldung:** "Define frame..." klicken, Boden anklicken,
   dann eine zum Boden (nahezu) parallele Flaeche als "Wand" anklicken -- Statuszeile meldet
   "... is parallel to the floor -- pick a different wall.", KEIN Dialog erscheint, der Boden-
   Anker bleibt erhalten (naechster Klick kann direkt eine andere Wand versuchen). Fehlschlag:
   Dialog erscheint trotzdem, oder die Geste bricht komplett ab.
7. **Esc bricht die Geste ab:** waehrend "Define frame..." aktiv ist (vor oder nach Klick 1/2) Esc
   druecken -- Geste bricht sauber ab (Highlight verschwindet, Statuszeile "gesture cancelled"),
   erneutes Esc beendet den Modus komplett ("Define frame mode ended."). Fehlschlag: Absturz,
   haengender Modus, oder verbleibendes Highlight.
8. **Delete frame:** ein Frame im Combo waehlen, "Delete frame" klicken -- Frame verschwindet aus
   dem Combo, Combo faellt auf "(None)" zurueck (falls das geloeschte Frame aktiv war). Ctrl+Z
   NICHT gedrueckt (spec: nicht undo-faehig) -- kein Wiederherstellen erwartet.

### Ausbaustufen (Roadmap-Backlog, bewusst NICHT in dieser Session umgesetzt)

- **Destruktive Szenen-Transformation:** eine zweite, explizit gewarnte Variante, die Wolke +
  Ergebnisse tatsaechlich im Arbeits-KS umschreibt (Roadmap S2 Punkt "(b)") -- bewusst nicht
  Teil dieser Session (Johannes' Entscheidung 2026-07-19: nur export-seitig).
- **S1-`referenceUpAxis`-Umstellung:** `PlaneRegularizer::computeProposals()`s Referenzachse
  (heute fest +Z) auf das aktive Arbeits-KS umstellen, sodass "Regularize planes..." relativ zum
  Arbeits-KS statt zu global +Z snappt -- naheliegender Folge-Task, nicht in dieser Session (S1s
  eigener Restpunkte-Eintrag hat das bereits vorgemerkt).
- Kein Settings-Editor/keine JSON-Config fuer Frames -- Roadmap/Auftrag bestaetigt: Frames sind
  Projektdaten (im DB-Baum), keine Plugin-Defaults, daher KEIN neuer S0-Config-Key.

## R20 umgesetzt (2026-07-20, P22-Session): Kanten-/Ecken-Topologie .bin-fest

**Auftrag:** `docs/prompts/P22-r20-topologie-persistenz.md`. Anlass: qFloorPlan (G-Serie) und das
X0-Schnittstellendokument brauchen eine maschinenlesbare, .bin-feste Zuordnung "welche Kante
gehoert zu welchem Facet-Paar, welcher Corner zu welchen Kanten/Facetten, T-Stoss vs. L-Ecke".

### V-Schritt (Pflicht, vor der finalen Konvention durchgefuehrt)

Kartiert im Code (`TrimRelations/src/qPlaneRelations.cpp`, Stand vor R20):

- **Kanten-Erzeugung/-Pflege:** `createEdgeEntity()` (:1275), aufgerufen von
  `createOrUpdatePairEdge()` (:1936, Pick & Trim/Close Corner) und
  `maintainAffectedEdges()` (:3370, Kanten-Nachpflege nach Trim/Regularize/Undo-Restore). ALLE
  Kanten liefen bereits durch diese eine Stelle -- kein zweiter Erzeugungspfad.
- **Corner-Erzeugung:** `createCornerEntity()` (:1333), einziger Aufrufer
  `rebuildCornersFromExistingEdges()` (:3374, alt) -- Corners werden NIE aus Metadaten
  zurueckgelesen, sondern bei jedem "Compute Relations"/Close Corner-Lauf aus den aktuell
  live vorhandenen Kanten NEU berechnet (R18-Architektur, `RelationEngine::computeCornerPoints()`).
- **Wiedererkennungs-Mechanismus (B28-Muster) fuer Reiter 2:** existiert bereits und funktioniert
  korrekt -- `qPlaneRelations::findExistingResultsRoot(commonParent)` (Metadaten-Marker
  `PlaneRelations.CollectionType == "RelationResults"`, Scan der direkten Kinder), aufgerufen vor
  JEDER Trim-/Corner-/Compute-Operation. Reiter 2 hatte die B28-Fehlerklasse laut B28-Eintrag
  NIE (bereits vor B28 korrekt implementiert).
- **Facet-Identitaet (Kernfrage):** KEINE stabile, .bin-feste, projektweit eindeutige Identitaet
  vorhanden -- bestaetigt genau die P22-Annahme, kein Widerspruch gefunden:
  - `createEdgeEntity()` schreibt `PlaneRelations.SourceAUniqueID`/`B` = `entity->getUniqueID()`
    (Laufzeit-UID).
  - `createTrimmedFacetEntity()`/`createRegularizedFacetEntity()` schreiben
    `PlaneRelations.TrimSourceUniqueID`/`TrimSourceChain` ebenfalls als Laufzeit-UID(s).
  - `createCornerEntity()` (alt) schrieb NUR Namen (`PlaneRelations.SourceA/B/C`), keine ID
    ueberhaupt -- Namen sind laut Auftrag kollisionsanfaellig bei Duplikaten.
  - `resolveUniqueIdWithRedirects()`/`resolveEdgeRelation()` loesen Laufzeit-UIDs gegen die
    JEWEILS AKTUELL LIVE gesammelten Facetten auf (`PlanarEntityAdapter::collect()`), inkl.
    Supersession-Redirects (`PlaneRelations.TrimSourceUniqueID`-Kette) -- funktioniert INNERHALB
    einer Session zuverlaessig (auch ueber mehrere Re-Trims hinweg), aber NIE ueber einen
    `.bin`-Reload hinweg: `ccObject::fromFile()` vergibt jeder geladenen Entity eine neue
    Laufzeit-UID (V82), eine VOR dem Speichern erzeugte Kante referenziert danach UIDs, die keine
    aktuell lebende Entity mehr traegt -- `resolveEdgeRelation()` gibt `false` zurueck, die Kante
    wird bei der naechsten Corner-/Kanten-Pflege stillschweigend uebersprungen ("unresolvable"),
    OBWOHL ihre beiden Quell-Facetten (unter neuer UID) weiterhin im Baum stehen. Konkret
    reproduzierbar bereits im einfachsten Fall (zwei nie getrimmte Original-Facetten, eine Kante
    dazwischen, Speichern+Neuladen -- kein Trim noetig, um das Symptom auszuloesen).
  - **Corner-Typ (T-Stoss/L-Ecke):** die Maschinerie unterscheidet das BEREITS, ueber
    `CornerPoint::edgeCount` (`RelationEngine.h:113`, 2 oder 3 -- wie viele der drei paarweisen
    Kanten real existieren) -- bereits seit R9d als `PlaneRelations.EdgeCount` persistiert, reiner
    `int` ohne UID-Abhaengigkeit, uebersteht den `.bin`-Roundtrip bereits unveraendert. Keine der
    P22-Annahmen musste hier revidiert werden, aber die Konsequenz ist: **kein neuer Key fuer den
    Corner-Typ noetig**, nur Dokumentation (s. `docs/metadataKeys.md`).

**Ergebnis:** P22s Kernannahme ("keine stabile, kollisionsfreie Facet-Identitaet vorhanden")
bestaetigt, eigener Identitaets-Key war tatsaechlich der Kern des Tasks. Einzige Abweichung von der
P22-Skizze: Corner-Typ brauchte keine neue Persistenz (bereits vorhanden), daher `SASR.Corner.*`
nur als Facet-Id-Tripel umgesetzt (keine "EdgeIds"-Variante -- Kanten werden bei jeder Pflege
geloescht+neu erzeugt, eine eigene Kanten-Identitaet waere ohne Nutzen gewesen, s. u.
"Design-Entscheidungen").

### Design-Entscheidungen

- **`SASR.EntityId`:** fortlaufende, projektweit eindeutige `int`-Id. Zaehler-Persistenz auf einem
  NEUEN, projektweiten Singleton-Root `"SASR Entity Registry"`
  (`EntityIdRegistry::kRegistryRootName`, Marker `SASR.CollectionType == "EntityIdRegistry"`,
  gefunden unter `m_app->dbRootObject()`s direkten Kindern -- exakt das S2-"Working Frames"-Muster).
  **Warum ein NEUER Root statt Wiederverwendung von "Working Frames":** beide Plugin-Haelften
  (Reiter 1 `SeededPlanePlugin`, Reiter 2 `qPlaneRelations`) muessen aus DEMSELBEN Zaehler
  vergeben (projektweite Eindeutigkeit ueber BEIDE Reiter hinweg) -- eine dedizierte, klar
  benannte Registry vermeidet die konzeptionelle Vermischung "Working Frames" (S2, rein Reiter-2)
  mit einer reiter-uebergreifenden Zaehler-Ressource. Da `SeededPlanePlugin` und `qPlaneRelations`
  getrennte Klassen sind (nur auf Plugin-DLL-Ebene vereint, s. AGENTS.md), gibt es ohnehin KEINE
  gemeinsame CC-gebundene Implementierung ohne neue Kopplung -- die reine Zaehler-Arithmetik ist
  daher in ein eigenes CC-/Qt-freies Modul geschnitten (`EntityIdRegistry.h/.cpp`, testbar in
  `qPlaneRelationsTests`), die CC-gebundene "Root finden/anlegen, Metadaten lesen/schreiben"-Glue
  ist in JEDER der beiden Klassen ein eigenes, aber identisches (gleiche Konstanten) Methodentrio
  `findOrCreateEntityIdRegistryRoot()`/`allocateEntityId()`/`ensureEntityId()`.
- **`ensureEntityId(entity)`:** liest eine vorhandene `SASR.EntityId` oder vergibt/schreibt eine
  frische (Backfill) -- so bekommt auch eine Facette, die R20 noch nicht kannte (aelteres Projekt,
  oder eine fremde Quelle wie qRANSAC_SD/geladenes `ccFacet`), beim naechsten Kontakt mit dieser
  Plugin-Logik eine gueltige Id, ohne bestehende Ids neu zu vergeben.
- **Supersession (Trim/Regularize):** `createTrimmedFacetEntity()`/`createRegularizedFacetEntity()`
  vergeben der Nachfolger-Entity eine FRISCHE `SASR.EntityId` (`allocateEntityId()`) und schreiben
  `SASR.SupersedesId` = `ensureEntityId(sourceEntity)` (Vorgaenger-Id, ggf. nachtraeglich vergeben).
  Reiter 1 (Refits) hat KEIN Supersession-Konzept (kein Hide+Tag-Mechanismus wie in Reiter 2 --
  jeder Refit ersetzt die Entity komplett) -- dort daher IMMER eine frische Id, NIE ein
  `SASR.SupersedesId` (dokumentierte Luecke, s. `docs/metadataKeys.md`).
- **Kanten:** `SASR.Edge.FacetIdA`/`B` in `createEdgeEntity()` (via `ensureEntityId()` auf
  `entityA`/`entityB`) -- automatisch an ALLEN Erzeugungs-/Pflegestellen mit dabei, da jede Kante
  durch diese eine Funktion laeuft (`createOrUpdatePairEdge()`, `maintainAffectedEdges()`).
- **Corners:** Signaturaenderung `createCornerEntity(corner, nameA, nameB, nameC)` ->
  `createCornerEntity(corner, entityA, entityB, entityC)` (einziger Aufrufer angepasst) --
  schreibt zusaetzlich `SASR.Corner.FacetIdA/B/C`. Kein `SASR.Corner.EdgeIds`: Kanten werden bei
  jeder Pflege geloescht+neu erzeugt (`maintainAffectedEdges()`), eine "Kanten-Identitaet" ueber
  diese Neuerzeugungen hinweg waere ohne downstream-Nutzen gewesen -- das Facet-Id-Tripel
  identifiziert die Ecke bereits eindeutig genug fuer X0/qFloorPlan.
- **Wiedererkennung nach Reload (Umsetzung, kein Scope-Creep):** `resolveUniqueIdWithRedirects()`
  bleibt der PRIMAERE (Session-lokale, schnelle) Pfad, unveraendert. NEU: `resolveStableEntityId()`
  als FALLBACK, wenn die UID-Aufloesung scheitert -- sucht `SASR.Edge.FacetIdA/B` gegen die aktuell
  gesammelten Facetten' `SASR.EntityId`. Eingebaut in `resolveEdgeRelation()` (genutzt von
  `collectResolvedEdgeRelations()` -> `computeAndBuildResults()`/`rebuildCornersFromExistingEdges()`/
  `onExportDxfRequested()`) UND direkt in `maintainAffectedEdges()` (das denselben Rohmechanismus
  dupliziert nutzt). Bewusst KEIN automatischer Re-Sync beim Dialog-Oeffnen -- der Fallback greift
  beim NAECHSTEN bereits bestehenden Trigger (Compute Relations/Trim/Close Corner), das ist exakt
  der in P22 erlaubte minimale Umfang ("nur Metadaten schreiben/lesen + Verifikations-Trace,
  Integrationsrest als Ausbaustufe"). Trace-Ausgabe: `traceB27()`-Zeilen in
  `computeAndBuildResults()`, `rebuildCornersFromExistingEdges()` und `maintainAffectedEdges()`
  melden, wie viele Kanten NUR ueber den Fallback aufgeloest werden konnten.

### Umsetzung (Datei:Zeile)

- **Neu:** `TrimRelations/include/EntityIdRegistry.h` + `src/EntityIdRegistry.cpp` -- CC-/Qt-frei,
  reine Zaehler-Arithmetik (`EntityIdRegistry::allocate()`) + gemeinsame Key-/Namens-Konstanten.
  6 neue Unit-Tests `TrimRelations/tests/test_entity_id_registry.cpp`.
- `TrimRelations/include/qPlaneRelations.h`: neue Methoden `findOrCreateEntityIdRegistryRoot()`/
  `allocateEntityId()`/`ensureEntityId()`; `createEdgeEntity()`/`createCornerEntity()` nicht mehr
  `const` (schreiben jetzt Metadaten auf ihre Quell-Entities); `createCornerEntity()`-Signatur
  Namen->Entities; `resolveEdgeRelation()` neuer optionaler `bool* usedStableIdFallback`-Parameter;
  `collectResolvedEdgeRelations()` neuer optionaler `int* stableIdFallbackCount`-Parameter.
- `TrimRelations/src/qPlaneRelations.cpp`: `findOrCreateEntityIdRegistryRoot()`/`allocateEntityId()`/
  `ensureEntityId()` (nach `findOrCreateWorkingFramesRoot()`, gleiches Muster); `readEntityId()`/
  `resolveStableEntityId()` als neue freie Funktionen im anonymen Namespace (neben
  `resolveUniqueIdWithRedirects()`); `createEdgeEntity()` (Zeile ~1276) schreibt
  `SASR.Edge.FacetIdA/B`; `createCornerEntity()` (Zeile ~1333) nimmt Entities statt Namen, schreibt
  `SASR.Corner.FacetIdA/B/C`; `createTrimmedFacetEntity()` (Zeile ~1383) und
  `createRegularizedFacetEntity()` (Zeile ~1518) schreiben `SASR.EntityId`/`SASR.SupersedesId`;
  `resolveEdgeRelation()` (Zeile ~3117) und `maintainAffectedEdges()` (Zeile ~3237) mit dem R20-
  Fallback + Trace; `computeAndBuildResults()`/`rebuildCornersFromExistingEdges()` mit
  Fallback-Zaehlung + Trace-Ausgabe.
- `SeededPlanes/include/SeededPlanePlugin.h` + `src/SeededPlanePlugin.cpp`: eigenes, identisches
  Methodentrio `findOrCreateEntityIdRegistryRoot()`/`allocateEntityId()`/`ensureEntityId()` (gleiche
  `EntityIdRegistry.h`-Konstanten wie `qPlaneRelations`); `applyPlaneMetadata()`
  (Zeile ~2022) schreibt `SASR.EntityId` = `allocateEntityId()` (IMMER frisch, s. o.).
- **Neu:** `docs/metadataKeys.md` -- vollstaendige Key-Tabelle (bestehend + neu).

### Build-/Test-Nachweis (2026-07-20)

`cmake --build CloudCompare-build --config Release --parallel` gruen (keine Fehler). Test-Ergebnisse:

- `SeededPlanePluginTests.exe`: **26/26** (unveraendert).
- `qPlaneRelationsTests.exe`: **108/108** (102 bestehend + 6 neue `EntityIdRegistry`-Tests:
  Erstvergabe, Fortsetzung vom persistierten Zaehler, sequentielle Eindeutigkeit/Monotonie,
  Clamping bei 0/negativem Input, Reinheit/Wiederholbarkeit).
- `EvaluationEngineTests.exe`: **15/15** (unveraendert).

`tasklist`-Check vor Install: keine laufende `CloudCompare.exe` (beide Male sauber). `cmake --install
CloudCompare-build --config Release` erfolgreich. Stale-DLL-Check:
`CloudCompare-install/CloudCompare/plugins/` enthaelt genau EINE `qSemiAutoRecon.dll`, kein
`SeededPlanePlugin.dll`/`qPlaneRelations.dll`.

### Manuelle Pruefung (R20)

1. Szene mit >= 3 Facetten, "Compute Relations" + Pick & Trim + Close Corner ausfuehren ->
   Properties-Panel "Meta data" zeigt auf jeder Facette `SASR.EntityId`; auf jeder Kante
   `SASR.Edge.FacetIdA`/`FacetIdB`; auf jedem Corner-Marker `SASR.Corner.FacetIdA/B/C`. Fehlschlag:
   einer der Keys fehlt oder ist 0/leer.
2. Projekt als `.bin` speichern, qCC neu starten, laden -> dieselben `SASR.EntityId`-Werte auf
   denselben Facetten vorhanden (Namen/Position identifizieren die Facette wieder); die von Kanten/
   Corners referenzierten `SASR.Edge.FacetIdA/B`/`SASR.Corner.FacetIdA/B/C` existieren paarweise/
   dreifach als `SASR.EntityId` auf noch vorhandenen Facetten (keine Waisen). Fehlschlag: Ids
   haben sich veraendert, oder eine Referenz zeigt ins Leere.
3. **Reload + Compute Relations (Kernszenario):** nach Schritt 2 "Compute Relations" erneut
   klicken -> Ecken/Kanten werden korrekt wiederhergestellt (keine "N interactive edge(s)
   skipped"-Meldung fuer Kanten, deren beide Facetten weiterhin existieren). Bei aktiviertem
   `qPlaneRelations_trace.ON`-Marker (AGENTS.md-Trace-Konvention) zeigt das Trace-Log eine Zeile
   "R20: N edge(s) ... resolved via the SASR.EntityId fallback" mit N > 0. Fehlschlag: Kanten
   bleiben nach dem Reload dauerhaft unaufgeloest/verschwinden aus der Ecken-Berechnung.
4. Trim NACH dem Reload: Nachfolger-Facette hat eine NEUE `SASR.EntityId` + `SASR.SupersedesId`
   des Vorgaengers (dessen `SASR.EntityId` unveraendert). Fehlschlag: `SASR.SupersedesId` fehlt
   oder referenziert eine falsche/nicht existente Id.
5. Undo/Redo eines Trims: `SASR.EntityId`/`SASR.SupersedesId` bleiben auf allen beteiligten
   Entities unveraendert (kein doppelter Id-Vergabe-Sprung) -- der globale Zaehler
   (`SASR.NextEntityId` auf dem "SASR Entity Registry"-Root) darf dabei Luecken haben (bereits
   waehrend eines einzelnen Refits/Trims vergebene, dann verworfene Ids). Fehlschlag: eine Id
   taucht doppelt auf zwei verschiedenen gleichzeitig existierenden Entities auf.
6. Regressions-Smoke Reiter 2: Compute/Trim/Close Corner/Regularize/Export (DXF+CSV)
   unveraendert funktionsfaehig, keine neuen Fehlermeldungen. Reiter 1: Seed setzen/fitten/Keep
   Results unveraendert funktionsfaehig.

### Bewusste Luecken/Ausbaustufen

Siehe `docs/metadataKeys.md`, Abschnitt "Bekannte Luecken/Ausbaustufen" (kein automatischer
Re-Sync beim Dialog-Oeffnen; kein `SASR.SupersedesId`-Aequivalent fuer Reiter-1-Refits; Zaehler-
Luecken akzeptiert; manuelles Loeschen des Registry-Roots dokumentiert statt verhindert; Holes
bleiben Laufzeit-UID-basiert).
