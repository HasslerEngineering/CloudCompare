# Statusanalyse qSemiAutoRecon (2026-07-11)

Unabhängige Bestandsaufnahme des Plugin-Projekts auf Branch `feature/merged-plugin`
(HEAD `046acc1f`, 9 Commits seit Tag `pre-merge-r12-stable`). Grundlage: `AGENTS.md`,
`docs/projectPlan.md`, `docs/session-handoff.md`, `CONTRIBUTING.md` sowie direkte
Code-Verifikation der zentralen Doku-Behauptungen (keine Codeänderungen). Dieses Dokument
ist als Ausgangsbasis für die weitere Entwicklung gedacht; es ersetzt weder Plan noch
Handoff, sondern konsolidiert deren Stand gegen die Code-Realität.

---

## 1. Fortschritt: Doku vs. tatsächlicher Code

**Gesamtbefund: Die Dokumentation ist ungewöhnlich verlässlich.** Alle stichprobenartig
verifizierten Behauptungen aus `session-handoff.md` stimmen mit dem Code überein — inklusive
exakter Zeilennummern. Im Einzelnen:

| Doku-Behauptung | Code-Realität | Status |
|---|---|---|
| M1/M2: Wrapper `qSemiAutoReconPlugin` + `SemiAutoReconDialog`, beide Controller eingebettet | `src/qSemiAutoReconPlugin.cpp` (171 Zeilen), `src/SemiAutoReconDialog.cpp` (129 Zeilen) — exakt wie beschrieben, inkl. `m_seededPlanesEverEmbedded`/`m_trimRelationsEverEmbedded`-Flags und dem dokumentierten Randfall-Fix in `onDialogAboutToClose()` | ✅ |
| Nur EIN `Q_PLUGIN_METADATA` pro DLL (V60c) | Nur `include/qSemiAutoReconPlugin.h:27`; beide Controller-Header dokumentieren die Entfernung explizit | ✅ |
| Tab-Wechsel-Guard für BEIDE Interaktionsmechanismen (V61) | `SeededPlanePlugin::abortActiveGestureForTabSwitch()` (`SeededPlanePlugin.cpp:191`), `qPlaneRelations::abortActiveGestureForTabSwitch()` (`qPlaneRelations.cpp:911`); `m_previousTabIndex`-Logik in `SemiAutoReconDialog::onCurrentTabChanged()` exakt wie im V61-Befund beschrieben (wertet den VERLASSENEN Tab aus) | ✅ |
| M3 TODO-Audit: genau zwei TODOs, `SeededPlanePlugin.cpp:533-534` | Repo-weites Grep bestätigt: genau diese zwei, kein HACK/FIXME/XXX | ✅ |
| B12-Debug-Logs hinter `traceB27()`-Kanal | Marker-Datei-Mechanismus vorhanden (`qPlaneRelations.cpp:811-851`), 86 `traceB27()`-Aufrufe | ✅ |
| E1: nur V70-Recherche, keine Implementierung | Kein `Evaluation/`-Verzeichnis, kein `isPointInsideConvexPolygon()` im Code — konsistent mit dem dokumentierten STOPP | ✅ |
| Commit-Disziplin (Regel 4) | 9 Commits seit Tag, sauber je Task/Batch getrennt (M1 Schritt 0, M1, M2, M2-Doku, M3 Teil 1/2/3, M3-Doku, E1 V70) | ✅ |

**Umfang des Bestands:** ~8 700 Zeilen in den fünf Hauptquellen (`qPlaneRelations.cpp` 4 698,
`SeededPlanePlugin.cpp` 1 666, `RelationEngine.cpp` 1 410, zwei Dialoge ~900), dazu Wrapper,
Tests (12 + 58 Testfälle laut Handoff, in dieser Analyse nicht neu ausgeführt) und das
Facet-Experiment.

**Fortschritts-Fazit:** M1–M3 sind code-seitig vollständig und deckungsgleich mit der Doku
umgesetzt. Der dritte Reiter ist ein reiner Platzhalter (`SemiAutoReconDialog.cpp:45-48`,
englischer Text kündigt den geplanten Umfang korrekt an). Was der Doku-Stand als "offen"
deklariert, ist tatsächlich offen; was sie als "implementiert" deklariert, ist implementiert.

---

## 2. Risiko und technische Schulden

### 2.1 Größtes Einzelrisiko: drei Milestones ohne manuelle Abnahme

M1-P1–P4, M2-P1–P4 und M3-P1–P2 sind **alle** offen (dokumentierte, bewusste
Nutzerentscheidung — dreimal "trotzdem weitermachen"). Das heißt konkret: **Kein einziges
Verhalten des fusionierten Plugins wurde bisher in einer laufenden qCC-Instanz von einem
Menschen bestätigt.** Build/Tests grün und `cmake --install` erfolgreich sind belegt, aber
die kritischsten Eigenschaften des Merges sind naturgemäß nur zur Laufzeit prüfbar:

- die Tab-Wechsel-Guards (M2-P3-Matrix) — genau die Klasse von Interaktions-Lifecycle-Bugs,
  die in der Projekthistorie schon zweimal zu Use-after-free führte (B20/B27),
- das `isVisible()`-basierte Shortcut-Scoping (Space, Ctrl+Z/Ctrl+Y) über den
  `QStackedWidget` — Doku selbst betont zweimal: "reine Codeanalyse reicht hier nicht",
- die `closeEvent()`-Umleitung über `aboutToClose` → `QWidget::close()` auf eingebetteten
  Nicht-Top-Level-Widgets.

Die Handoff-Notiz, dass M2-P1/P4 die M1-Liste faktisch mitabdecken, ist korrekt — die
effektive Schuld ist also *eine* kombinierte Session (M2-P1–P4 + M3-P1–P2), nicht drei.
Sie sollte **vor** E1-Implementierungsbeginn abgetragen werden (Begründung in Abschnitt 4).

### 2.2 Interaktions-Guards und Lifetime: Ist-Zustand solide, aber asymmetrisch

Verifiziert im Code:

- **Teardown-Pfade sind vollständig:** `stopSeedCapture()` restauriert den
  `setInteractionMode()`-Vorzustand (`SeededPlanePlugin.cpp:360`), `stopInteractiveMode()`
  entfernt Picking-Hub-Listener und Event-Filter (`qPlaneRelations.cpp:3104/3113`). Beide
  Guards sind No-Ops ohne aktiven Modus — mehrfaches Feuern ist harmlos.
- **Lifetime-Absicherung Trim & Relations:** `purgeEntityFromTrackedState()` ist an allen 8
  plugin-initiierten Entfernungsstellen verdrahtet; Entity-Zugriffe laufen konsequent über
  UID-Re-Resolution (`m_app->dbRootObject()->find(uid)`) statt über gehaltene Rohzeiger.
- **Asymmetrie als Restrisiko:** `SeededPlanePlugin` hält `m_captureWindow`
  (`ccGLWindowInterface*`) und `m_selectedCloud` (`ccPointCloud*`) als **Rohzeiger**
  (`SeededPlanePlugin.h:130-131`; nur `m_escapeFilterWidget` ist `QPointer`). Wird die
  3D-Ansicht geschlossen oder die Quellwolke im DB-Tree gelöscht, während eine Capture
  läuft, gibt es keinen dem `purgeEntityFromTrackedState()`-Muster entsprechenden zentralen
  Schutz auf Reiter 1. Das ist kein neuer Merge-Bug (Zustand wie vor dem Merge), aber die
  bekannte B20/B27-Fehlerklasse existiert auf Reiter 1 strukturell weiter. Akzeptierter
  Fallback laut Projekt-Feedback: Geste abbrechen und neu starten ist als Fix für
  Anker-Validitäts-Bugs zulässig — ein billiger Kandidat wäre ein Guard am Capture-Einstieg
  plus Abbruch bei Verlust des Fensters/der Wolke.
- **Externe Löschungen generell:** Der Schutz ist "UID-Lookup schlägt fehl → Pfad bricht
  sauber ab", nicht "Plugin wird aktiv benachrichtigt". Es gibt keinen Hook auf
  qCC-seitige Löschungen (kein `dbRootObject`-Signal-Abonnement). Für Reiter 2 ist das durch
  die konsequente UID-Auflösung tragfähig; für E1 (Reiter 3) muss dieselbe Disziplin von
  Anfang an gelten (Facet-/Cloud-Referenzen nie roh halten).

### 2.3 Kleinere, dokumentierte und akzeptierte Schulden

- **Fehler-Log-Rauschen bei Aktivierung:** Wenn nur ein Tab-Gate erfüllt ist, loggt der
  andere Controller einmalig seinen "wrong selection"-Fehler (Kommentar in
  `qSemiAutoReconPlugin.cpp:85-93` — bewusst akzeptiert, "one-time-per-tab annoyance").
- **`/utf-8` wirkt auf das Gesamt-Target** statt nur auf TrimRelations (dokumentiert,
  unkritisch).
- **AutoMoc-Warnung** ("implements ccStdPluginInterface but does not list it in
  Q_INTERFACES") für beide Controller — harmlos, aber bei einem Upstream-PR erklärungsbedürftig.
- **`qPlaneRelations.cpp` mit 4 698 Zeilen** ist ein Monolith. Für die interne Arbeit
  beherrschbar (die Doku kompensiert), für ein Upstream-Review ein Lesbarkeits-Malus.
  Kein Refactoring "bei Gelegenheit" (Regel 3), aber als Reviewer-Einwand einplanen.
- **Zwei Backlog-TODOs** (`SeededPlanePlugin.cpp:533-534`, Brush-Selektion, Seed-Move) —
  auditiert, bewusst belassen.

---

## 3. Doku-Konsistenz

Gesamtnote: hoch. Die drei Dokumente (AGENTS.md, projectPlan.md, session-handoff.md)
verweisen korrekt aufeinander, das FROZEN-Konzept ist sauber umgesetzt (alte Doku committed
und unangetastet). Gefundene Inkonsistenzen, alle klein, aber korrekturwürdig:

1. **AGENTS.md M2-Hinweis veraltet bzgl. Reiter 3:** "dritter Reiter 'Evaluation' noch
   Platzhalter, **Batch M3**" (AGENTS.md:17) — M3 ist inzwischen der
   Internationalisierungs-/Aufräum-Batch geworden; Evaluation heißt jetzt E1. Gleiches
   Muster im Architekturdiagramm des projectPlan: `Evaluation/  # M3: neu` — das
   Verzeichnis **existiert nicht** (korrekt, da E1 gestoppt), aber das Diagramm suggeriert
   es als vorhanden und etikettiert es falsch.
2. **"Kein deutsches UI-Text-Residuum" stimmt — aber Kommentar-Residuen existieren:**
   Alle nutzersichtbaren Strings sind englisch (verifiziert per Umlaut-/Vokabel-Grep über
   alle `.cpp`/`.h`). Drei deutsche Kommentar-Reste verbleiben, außerhalb des
   M3-Teil-2-Scopes ("nur Teil-1-Dateien"), also kein Doku-Widerspruch, aber
   Upstream-relevant:
   - `TrimRelations/include/RelationEngine.h:325` — B21-Zitat („Fläche in Bereichen
     hinzugefügt, die zuvor bereits weggetrimmt waren")
   - `TrimRelations/include/PlaneRelationsDialog.h:37` — „Debug-Bereich noetig"
   - `TrimRelations/src/qPlaneRelations.cpp:922` — „handlungsrelevanter" mitten im
     englischen Satz
3. **Vier FROZEN-`_part1`-Archive sind NICHT committed** (untracked laut `git status`):
   `plugins/core/Standard/qPlaneRelations/{projectPlan,session-handoff}_part1.md` und
   `seedplane_{projectPlan,session-handoff}_part1.md` im Repo-Root. Die Haupt-FROZEN-Dateien
   sind committed, die Archive nicht — sie gehen bei einem Clone/Worktree-Wechsel verloren.
   Entweder committen (als FROZEN-Referenz) oder bewusst verwerfen; der Schwebezustand
   widerspricht dem eigenen FROZEN-Anspruch ("bleiben als historische Referenz liegen").
4. **Build-Artefakte im Arbeitsverzeichnis:** `CloudCompare-build/` und
   `CloudCompare-install/` sind untracked und nicht in `.gitignore` — vor einem Upstream-PR
   aufräumen bzw. ignorieren.

---

## 4. Nächste sinnvolle Schritte — und Bewertung der V70-Empfehlung

### 4.1 Ist die V70-Empfehlung (geometrisches Re-Scoping) schlüssig? Ja.

Die Argumentationskette wurde gegen den Code geprüft und hält:

- **V70a (keine persistente Punkt-zu-Facet-Zuordnung) stimmt:** `kMetaSourceCloudId` wird
  nur in `SeededPlanePlugin.cpp:1614` geschrieben; `qPlaneRelations` referenziert den Key
  nirgends — die Metadaten-Kette reißt beim ersten Trim tatsächlich ab. Punktindizes leben
  nur transient in `SeedManager`/`SeedRegion`.
- **Die Bausteine für Option (i) existieren wie behauptet:** `clipPolygon2D()`
  (`RelationEngine.cpp:276`, interner Namespace) liefert die Kanten-Vorzeichen-Mathematik;
  `collectObstructingClouds()` (`qPlaneRelations.cpp:3148`) liefert das
  DB-Scan-Muster zur Quellwolken-Ermittlung; das Octree-Muster (`ensureCloudOctree()`)
  existiert auf Reiter 1. Der geplante neue öffentliche Engine-Helfer
  (`isPointInsideConvexPolygon()`) existiert noch nicht — konsistent mit dem STOPP.
- **Die Ablehnung von Option (ii) (Index-Persistenz) ist stichhaltig:** Das P3-Kriterium
  (nur AKTUELLE Kontur zählt) erzwingt ohnehin eine Kontur-Neubewertung je Trim; ein
  persistenter Indexsatz müsste durch die gesamte quellenagnostische
  Trim-/Undo-/Restore-Maschinerie von Reiter 2 durchgeschleift werden — das wäre genau die
  Cross-Cutting-Kopplung, die das Design bisher konsequent vermeidet. Re-Scoping erfüllt P3
  by construction.
- **V70c (SF-Muster nach `qM3C2Process.cpp`-Präzedenzfall)** deckt sich mit den etablierten
  T2-Skalarfeld-Fakten in AGENTS.md; keine neuen Mechanismen nötig.

**Ergänzung zur offenen Design-Frage** (NaN-Verhalten über mehrere Läufe): Der
Handoff-Empfehlung — volle Neuberechnung, SF je Lauf komplett auf NaN zurücksetzen —
ist zuzustimmen. Ein additives SF wäre ein versteckter Zustand über Läufe hinweg, der bei
zwischenzeitlichen Trims stillschweigend veraltete Werte stehen ließe; genau die Art
Überraschung, die der Evaluation-Reiter vermeiden soll. Diese Entscheidung sollte vor
E1-Start explizit im projectPlan festgehalten werden.

### 4.2 Empfohlene Reihenfolge

1. **Kombinierte manuelle Abnahme zuerst** (M2-P1–P4 + M3-P1–P2, deckt M1 faktisch mit ab).
   Begründung: E1 baut direkt auf der Konturgeometrie von Reiter 2 und auf dem
   Tab-Wechsel-/Guard-Gerüst auf. Jeder dort schlummernde Befund würde E1-Arbeit entwerten;
   umgekehrt vergrößert jeder weitere Batch auf unvalidierter Basis die Bisektions-Distanz
   im Fehlerfall. Aufwand: eine qCC-Session mit den beiden Checklisten aus dem Handoff.
2. **E1-Zuschnitt freigeben** (Planungsebene): V70-Empfehlung annehmen, NaN-Frage
   entscheiden, dann Umsetzung wie im Handoff skizziert — `Evaluation/`-Unterordner,
   zuerst `RelationEngine`-Erweiterung + Tests (reine Engine-Logik, qCC_db-frei), danach
   UI/SF-Verdrahtung je eigenem Commit.
3. **Upstream-RFC (GitHub Discussion) früh posten**, nicht erst nach E1: M3 Teil 4
   (Umbenennungen) wartet ausschließlich auf Maintainer-Feedback und blockiert sonst am Ende
   die PR-Vorbereitung. Name, Klassen-/Dateinamen-Konventionen und Qt-Zielversion sind
   Fragen, die Maintainer beantworten können, ohne E1 zu kennen — die Wartezeit läuft
   parallel zur E1-Arbeit statt danach.
4. **Doku-Kleinkram im nächsten regulären Batch mitnehmen** (kein eigener Batch nötig):
   AGENTS.md-/projectPlan-Korrektur "Evaluation = E1, nicht M3" (Abschnitt 3.1), Entscheidung
   über die `_part1`-Archive (3.3), `.gitignore` für Build-/Install-Ordner (3.4).

---

## 5. Upstream-Reife (Ziel: PR ins CloudCompare-Projekt)

Gemessen an `CONTRIBUTING.md` und den Gepflogenheiten der `plugins/core/Standard`-Nachbarn.
Kurzfassung: **funktional nah dran, formal noch fünf klare Lücken** — alle bekannt oder
klein, keine strukturellen Überraschungen:

| # | Lücke | Schwere | Zuordnung |
|---|---|---|---|
| 1 | **Offizielle Datei-Header fehlen komplett.** CONTRIBUTING verlangt den GPL/LGPL-Kopf in jeder `.h`/`.cpp`; keine einzige Plugin-Datei hat ihn (verifiziert an vier Stichproben quer durch alle Teilbäume). | Hoch (harte PR-Anforderung) | Mechanischer Batch, jederzeit möglich |
| 2 | **Icon ist das ExamplePlugin-Icon**, per relativem Pfad aus `plugins/example/` eingebunden (`qSemiAutoRecon.qrc:3`). Ein Upstream-PR mit dem Beispiel-Icon wirkt unfertig; der Fremdpfad-Verweis ist zudem fragil. | Mittel | Eigenes Icon + `images/`-Ordner |
| 3 | **`info.json`-Platzhalter:** Autor/Maintainer = "CloudCompare Plugin Developer". | Mittel | Vor PR mit echten Daten füllen |
| 4 | **Namenskonventionen:** CONTRIBUTING erwartet Prefix-Konventionen (`cc`/`q...`); `SeededPlanePlugin`, `SemiAutoReconDialog`, `RelationEngine`, `PlaneFitter` etc. folgen ihnen nicht. Bewusst zurückgestellt (M3 Teil 4, wartet auf Maintainer-Feedback) — die Namens-Isolation (Vier-Stellen-Satz) hält den Umbenennungsaufwand klein. | Mittel, absichtlich offen | M3 Teil 4 nach RFC-Feedback |
| 5 | **Deutsche Kommentar-Reste** (drei Stellen, Abschnitt 3.2) und die deutschsprachige Projektdoku (`docs/`, AGENTS.md). Die Doku selbst muss nicht in den PR, aber die Code-Kommentare schon. | Niedrig | Mini-Batch (drei Zeilen) |

Zusätzlich als PR-Strategie zu bedenken (keine Lücken, aber Entscheidungen):

- **Test-Executables** heißen weiterhin `SeededPlanePluginTests`/`qPlaneRelationsTests`
  und hängen an einer plugin-eigenen CMake-Option — upstream haben Standard-Plugins
  üblicherweise keine eigenen Test-Executables. Klären (idealerweise im RFC), ob die Tests
  in den PR gehören oder als Fork-Extra verbleiben.
- **Branch-Historie:** 9 saubere, aber deutschsprachig kommentierte Migrations-Commits plus
  die gesamte Vorgeschichte. Für den PR ist eine kuratierte/gesquashte Historie mit
  englischen Commit-Messages realistisch — die detaillierte Historie bleibt im Fork erhalten.
- **`experiments/`-Ordner** (Facet-Fidelity, eigene CMake-Option): für den PR vermutlich
  ausklammern.
- Die **AutoMoc-Warnung** (Abschnitt 2.3) vor dem PR entweder beheben (Q_INTERFACES auf den
  Controllern wieder deklarieren, ohne Q_PLUGIN_METADATA) oder im PR-Text vorab erklären.

**Reifegrad-Einschätzung:** Nach (a) bestandener kombinierter manueller Abnahme,
(b) E1-Umsetzung, (c) Maintainer-Feedback samt M3-Teil-4-Umbenennungen und (d) dem
Formalien-Batch (Header, Icon, info.json, Kommentar-Reste) ist der Stand PR-fähig. Die
Architektur (CC-/Qt-freie Engine-Kerne, ein registriertes Plugin, saubere
Namens-Isolation) ist bereits jetzt upstream-tauglich angelegt.
