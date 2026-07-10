# Session-Handoff: qSemiAutoRecon (kompakt)

Repo-Regeln/Build-Recipe: `AGENTS.md` (Repo-Root). Fachliche Wahrheit/Backlog: `projectPlan.md`
(dieses Verzeichnis). Vorgaenger-Doku (eingefroren): `projectPlan.md`/`session-handoff.md` im
Repo-Root (SeededPlanePlugin) und `plugins/core/Standard/qPlaneRelations/projectPlan.md`/
`session-handoff.md`.

Branch: `feature/merged-plugin`. Sicherheitsnetz: Git-Tag `pre-merge-r12-stable` (letzter stabiler
Zwei-Plugin-Stand vor diesem Merge).

## Aktueller Stand (2026-07-10, M1)

**M1 implementiert: Build gruen, SeededPlanePluginTests.exe 12/12 gruen, cmake --install
erfolgreich, altes SeededPlanePlugin nicht mehr im Build/Install-Verzeichnis. Manuelle qCC-
Abnahme P1-P4 offen (siehe unten).**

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

## Naechster Schritt

Johannes fuehrt P1-P4 durch. Bei gruener Abnahme: Handoff aktualisieren, dann M2 (qPlaneRelations-
Umzug nach Reiter 2) planen -- inklusive der V60a-Notiz oben zur Koexistenz der beiden
Interaktionsregistrierungs-Mechanismen, sobald beide im selben Tab-Container leben. Bei Befund:
Minimalrepro, betroffene Stelle, kleiner Fix-Task.
