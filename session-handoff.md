# session-handoff.md — SeededPlanePlugin

Wird am Ende **jeder** Arbeitssession aktualisiert (neuester Eintrag oben).
Zweck: Ein neuer Agent (oder Mensch) kann ohne Chatverlauf weiterarbeiten.
Roadmap: `projectPlan.md` · Agentenregeln: `AGENTS.md`

---

## Eintrag 2026-07-04 — Batch-Session: T23 + T24 + T25

**Wichtig:** Drei Tasks, je eigener Commit, Build nach jedem Task grün. **Keine manuelle
qCC-Validierung in dieser Session** — Prüfliste P1-P5 unten ist vollständig offen für Johannes.

### Erledigt
- Schritt 0a (Doku): T23-T25 gemäß Spec in `projectPlan.md` Abschnitt 4 aufgenommen; T21/T22
  und Presets bleiben unverändert im "Später"-Backlog geparkt.
- Schritt 0b (Doku-Lücke Auto-Normal-Schwelle, reiner Verifikationsauftrag, kein Code): Fakt
  in `projectPlan.md` Abschnitt 3 dokumentiert (Tabellenzeile "Auto-Normal-Distance-Schwelle").
  Kurzfassung: Größe = RMS-Fehler des PCA-Fits über die Original-Region (bei T24-Gruppen: über
  die Vereinigung); Faktor `max(2×RMS, 1e-6)`; Wirkverhalten korrekt pro Einheit, aber das
  Dialog-Label "Last used normal distance" zeigt nur den Wert der ERSTEN Einheit eines Laufs,
  die über ihre Capture-Region hinausgewachsen ist — kein Bug, aber bislang nicht dokumentiert.
- T23: `QShortcut(Space, ApplicationShortcut)` auf `SeededPlaneDialog`, feuert
  `captureSeedRequested()` (derselbe Signalpfad wie der Capture-Button). Guard: kein Auslösen
  bei unsichtbarem Dialog oder fokussiertem Eingabe-Widget (Spinbox/Tabelle). Commit `e19149d4`.
- T24: `SeedRegion`/`FittedPlane` bekommen `groupId` (-1 = ungruppiert). STRG+Klick hängt den
  neuen Seed an die Gruppe des zuletzt gesetzten Seeds (state-abgeleitet aus der letzten
  Vektorposition in `SeedManager`, kein separater Zähler → robust gegen Undo).
  `runFitForAllSeedsImpl()` verarbeitet Seeds jetzt einheitenweise über die neue
  `fitSeedUnit()`: eine Gruppe wird als Vereinigung ihrer Original-Regionen an
  `RegionGrower::grow()` übergeben (ein Fit, ein `FittedPlane`, ein `ccPlane`
  "Seed Group N Plane"); Replace-Semantik (T14) und T20-Close-Prinzip
  (`onlyResultlessSeeds`) wirken automatisch gruppenweise. Separates
  `m_planeEntitiesByGroup`-Tracking verhindert Doppel-Free über die geteilte Entity.
  Seed-Marker/Plane-Namen und eine neue Debug-Tabellen-Spalte zeigen die Gruppe; neue
  Metadaten `SeededPlane.GroupId`. Remove Seed auf ein Gruppenmitglied verwirft das
  gemeinsame Ergebnis und erzwingt Refit der Restgruppe (Design-Entscheidung, über die
  Akzeptanzkriterien hinaus, siehe Befunde). Commit `4c57f3f0`.
- T25: V1-Verifikation zuerst (siehe Befunde) — die Auftragsannahme "Erst-Fit-Ebene konstant"
  war falsch, `RegionGrower` refittete bereits seit T9 alle `refitEveryNPoints` (Default 50)
  akzeptierte Punkte. Neue `RegionGrowingParams`-Felder `adaptiveRefit` (Default aus, alte
  Punktzahl-Kadenz bit-identisch) und `maxSeedOffset` (0 = aus). Bei an: Refit einmal pro
  abgeschlossener BFS-Ringgeneration statt pro Punktzahl; überschreitet danach ein
  Seed-Ankerpunkt (einer je beitragendem Seed, bei Gruppen also je Mitglied) den
  `maxSeedOffset`-Abstand zur neu gefitteten Ebene, wird nur dieser Refit zurückgerollt
  (letzte stabile Ebene bleibt, bereits akzeptierte Ring-Punkte bleiben in der Region) und
  das Wachstum endet dort. Dialog-Checkbox "Adaptive refit" + Feld "Max. Seed Offset".
  Zusammenspiel mit T24 ohne Sonderfall (`fitSeedUnit()` reicht alle Gruppenmitglieder-Anker
  durch). Zwei neue automatisierte Tests statt nur manueller qCC-Prüfung (siehe unten).

### Automatisch validiert
- `SeededPlanePlugin`-Release-Target nach jedem der drei Tasks grün gebaut.
- `SeededPlanePluginTests.exe`: 10/10 Bestandstests nach T23/T24 weiterhin grün (T23/T24
  berühren `PlaneFitter`/`RegionGrower` nicht). Nach T25: **12/12 grün** — zwei neue Tests:
  - `RegionGrower_BentStrip_SeedOffsetStopsGrowthOnCurvature` (neuer Synthetic-Cloud-Helfer
    `appendBentStrip()`, eine Facettenkette mit 8°-Dieder pro Segment als
    Zylindermantel-Näherung): mit `maxSeedOffset=0.03` stoppt das Wachstum nachweislich früher
    als mit `maxSeedOffset=0` (deaktiviert) bei sonst identischen Parametern, und der
    Seed-Ankerpunkt bleibt innerhalb der 3-fachen Toleranz zur finalen (zurückgerollten)
    Ebene.
  - `RegionGrower_AdaptiveRefitDefaultOff_MatchesPreT25Idempotency`: Default-Werte-Check
    (`adaptiveRefit==false`, `maxSeedOffset==0.0`) plus Wiederholung des T9-Idempotenz-Szenarios.
  - Negativ-Nachweis für den Seed-Offset-Test nicht separat durchgeführt (die
    Vergleichsstruktur restricted-vs-unrestricted in derselben Testfunktion belegt die
    Wirkung bereits empirisch: ohne funktionierenden Rollback wären beide Ergebnisse gleich
    groß).

### Befunde
- **V1 (T25):** `RegionGrower::grow()` refittete bereits vor T25 periodisch
  (`refitEveryNPoints`, Default 50 akzeptierte Punkte, seit T9 im Code, nie UI-konfigurierbar)
  gegen die akkumulierte Region — es gab nie eine Wachstumsphase gegen eine eingefrorene
  Erst-Ebene. Die Auftragsannahme war deshalb falsch; siehe `projectPlan.md` Abschnitt 3 für
  die vollständige Einordnung und die daraus resultierende Neuinterpretation von T25 (Kadenz-
  Alternative + echtes neues Sicherheitsnetz statt "erstmalige" Refit-Fähigkeit).
- **Auto-Normal-Schwelle (Schritt 0b):** Wirkverhalten ist pro Einheit (Seed/Gruppe) korrekt;
  das Anzeige-Label zeigt nur die erste Einheit eines Laufs mit tatsächlichem Wachstum. Kein
  Bug, aber bislang nicht dokumentierte Einschränkung — jetzt in `projectPlan.md` festgehalten.
- **T24 × Remove Seed (Design-Entscheidung über die Akzeptanzkriterien hinaus):** Da eine
  Gruppe EIN gemeinsames Ergebnis mit EINEM getrackten `ccPlane*` hat, würde das Entfernen
  eines einzelnen Mitglieds über den alten Seed-ID-basierten Lösch-Codepfad entweder denselben
  Pointer doppelt freigeben (mehrere Karten-Einträge zeigen auf dieselbe Entity) oder einen
  Dangling-Pointer bei den verbleibenden Mitgliedern hinterlassen. Entschieden: das gemeinsame
  Ergebnis wird bei Mitglieder-Entfernung komplett verworfen und alle verbleibenden Mitglieder
  als ungefittet markiert (erzwingt Refit beim nächsten Update Fits); schrumpft die Gruppe auf
  1, wird der Rest automatisch entgruppt. Das ist eine konservative, sichere Wahl, aber nicht
  Teil der ursprünglichen T24-Spec — bei Bedarf (z. B. "Restgruppe soll ihr voriges Ergebnis
  möglichst behalten") in einer Folgesession verfeinern.
- **T25-Metadaten:** `SeededPlane.AdaptiveRefit`/`SeededPlane.MaxSeedOffset` neu, analog zu den
  T15-Growing-Parametern; bei Default-AUS immer `false`/`0.0`, also für alle bestehenden
  Ergebnisse (vor T25 gefittet, nach T25 neu gefittet) unauffällig.

### Offen
- **T23/T24/T25 sind noch nicht manuell in der installierten qCC-Instanz validiert** — Prüfliste
  P1-P5 unten ist der komplette Umfang dieser Session.
- Das ursprüngliche T25-Akzeptanzkriterium "verrauschte große Ebene, Seed nahe Rand wächst
  wegen Mittelung über die Region weiter" ist wegen des widerlegten V1-Befundes nicht sinnvoll
  automatisiert nachweisbar (die referenzierte alte Situation "nur lokale Seed-Normale, kein
  Refit" existierte in dieser Codebasis nie). Für die manuelle Prüfung P4 unten wurde die
  Erwartung entsprechend auf den tatsächlich neuen, demonstrierbaren Effekt (Ring- vs.
  Punktzahl-Kadenz + Seed-Offset-Stop auf gekrümmten Flächen) umformuliert.

### Kompakte qCC-Prüfliste für Johannes

**P1 — Space-Toggle (T23):** Dialog öffnen, Fokus in der 3D-Ansicht: Space startet Capture
(Button-Text wechselt zu "Stop Capture (Esc)"), erneutes Space stoppt es wieder. Fokus in eine
Spinbox oder die (aufgeklappte) Seed-Tabelle setzen: Space darf dort NICHT Capture toggeln
(normales Feld-/Tabellenverhalten bleibt erhalten). ESC-Leiter (Capture stoppen → Dialog
schließen) weiterhin unverändert korrekt.

**P2 — STRG-Ketten-Szenario (T24, kritischster Punkt):** Capture starten. Drei Seeds auf
DERSELBEN Ebene setzen, dabei Seed 2 und 3 mit gehaltener STRG-Taste klicken (Seed 1 normal).
Seed-Marker sollten "Seed 2 (Group G)"/"Seed 3 (Group G)" heißen (Debug-Details aufklappen,
Group-Spalte prüfen), Seed 1 bleibt ungruppiert bis zum zweiten Klick, wird dann aber
rückwirkend ebenfalls "Seed 1 (Group G)". Danach EINEN weiteren Seed auf einer ANDEREN Ebene
OHNE STRG setzen. "Update Fits" klicken → **genau 2 Ergebnisflächen** im Baum ("Seed Group G
Plane" deckt sichtbar alle 3 Regionen der ersten Ebene ab; "Seed N Plane" für den Einzel-Seed).
Erneutes "Update Fits": keine Duplikate (weiterhin genau 2 Flächen, Log zeigt "kept" für beide
Einheiten). Tool schließen (ESC-ESC oder X): Close-Prinzip wirkt gruppenweise (kein Doppel-Fit
der Gruppe). Zur Kontrolle: STRG+Klick als allererster Seed einer neuen Sitzung sollte wie ein
normaler Klick wirken plus einen kurzen Statushinweis zeigen ("Ctrl+Click had no previous
seed...").

**P3 — Adaptive refit AUS = Bestandsverhalten (Regressions-Szene):** "Adaptive refit"
unangehakt lassen (Default). Eine bekannte Regressions-Szene aus T9/T12 (z. B. der
Kantentest Wand/Boden oder die Primitive-Factory-Ebene) mit Region Growing fitten — Ergebnis
(Punktzahl, RMS, Ausdehnung) muss identisch zum vorherigen Verhalten vor dieser Session sein.

**P4 — Adaptive refit AN (angepasste Erwartung, siehe Befunde/Offen oben):** Auf einer realen
SLAM-Wand oder einer sichtbar leicht gekrümmten Fläche (z. B. Blech, gebogenes Profil) mit
Region Growing + "Adaptive refit" AN, "Max. Seed Offset" zunächst auf 0/Off lassen: prüfen, ob
sich das Wachstumsverhalten gegenüber AUS spürbar unterscheidet (andere Punktzahl/Ausdehnung
ist möglich, aber kein Muss — die Kadenzänderung allein muss keinen dramatischen Unterschied
machen). Dann "Max. Seed Offset" auf einen kleinen, plausiblen Wert setzen (z. B. 2-3× der
Punktwolken-Rauschamplitude) und auf einer sichtbar gekrümmten Fläche (Rohr, Zylinder,
gewölbtes Blech) erneut fitten: Wachstum sollte spürbar früher enden als mit Max. Seed Offset
= 0/Off, statt beliebig weit um die Krümmung herumzulaufen; die resultierende Ebene sollte den
Seed-Punkt optisch plausibel "unter sich" haben (kein sichtbarer Ausreißer).

**P5 — Regression T14-T20 (Produktions-UI):** Klick-vs-Drag (T16), ESC-Leiter (T17),
Single-Instance-Guard (T19), kein Duplikat beim Schließen nach Keep Results (T20),
Update-Fits/Refit-All-Sprache (T14), Undo (T13) — alle unverändert wie zuletzt bestätigt.
Besonders: Undo nach einem STRG-Ketten-Capture (T24) sollte die Gruppenzugehörigkeit korrekt
wiederherstellen (Marker-Labels, Debug-Tabellen-Spalte).

### Nächster Schritt
- Johannes führt die Prüfliste P1-P5 in der installierten qCC-Instanz durch (Build-Recipe
  siehe `AGENTS.md`, Plugin-Flag `PLUGIN_STANDARD_SEEDED_PLANE=ON` plus
  `PLUGIN_STANDARD_SEEDED_PLANE_TESTS=ON` für die automatisierten Tests).
- Bei bestandener Abnahme: nächster Roadmap-Punkt laut `projectPlan.md` Abschnitt 4 "Später"
  (T21/T22 reaktivieren, Presets, oder SurfaceModel/Batch-Auswertung) — noch nicht spezifiziert.

---

## Eintrag 2026-07-04 — Einzeltask-Session T20

### Erledigt
- Schritt 0: T18/T19 nach manueller qCC-Abnahme durch Johannes als erledigt markiert.
  Duplikat-Rätsel aus T19 geklärt (Ursache: Semantik-Konflikt T6b × T17, nicht
  Dialog-Instanzen) und in der Roadmap dokumentiert. T20 spezifiziert und aufgenommen.
  Commit `cbada92c`.
- T20: `runFitForAllSeedsImpl()` bekommt den neuen Parameter `onlyResultlessSeeds`
  (Default `false`, ändert keinen bestehenden Aufrufer). Ist er `true` (nur vom T17-
  Close-Pfad genutzt), reduziert sich die Skip-Bedingung auf `seed.fitted` allein —
  `paramsMatch` und der `m_planeEntitiesBySeed`-Lookup entfallen für diesen Modus
  komplett. Die Buttons "Update Fits"/"Refit All" laufen unverändert über die alte
  Bedingung. `finalizeAndClose()` ruft jetzt `runFitForAllSeedsImpl(false,
  /*onlyResultlessSeeds=*/true)`. Commit `25e69e53`.

### Automatisch validiert
- `SeededPlanePlugin`-Release-Target nach T20 grün gebaut.
- `SeededPlanePluginTests.exe` erneut ausgeführt (Regressionscheck, da `PlaneFitter`/
  `RegionGrower` von T20 nicht berührt werden): weiterhin 10/10 grün.

### Befunde — T11 × Keep-Interaktion (Kern des Duplikat-Rätsels)
- **`keepResults()` (T6b) berührt die T11-Fit-Zustände nicht:** Es setzt nur
  `m_planeResultsRoot = nullptr` und leert `m_planeEntitiesBySeed`
  (`SeededPlanePlugin.cpp`, `keepResults()`). `seed.fitted`, `seed.fitParameters`
  (beide T11, pro Seed in `SeedRegion`) und das Plugin-Member `m_fittedPlanes` bleiben
  nach Keep unverändert stehen — aus fachlicher Sicht korrekt (die Seeds *haben*
  weiterhin ein gültiges Ergebnis, es gehört dem Plugin nur nicht mehr).
- **Die alte Skip-Bedingung in `runFitForAllSeedsImpl()` verwechselte "hat Ergebnis" mit
  "Plugin trackt eine lebende Entity dafür":** Sie verlangte zusätzlich zu
  `seed.fitted && paramsMatch`, dass `m_planeEntitiesBySeed.find(seed.id)` einen Treffer
  liefert. Nach Keep ist diese Map für **alle** Seeds leer, obwohl deren Ergebnisse
  weiterhin im Baum sichtbar sind (nur eben umbenannt und aus der Plugin-Verwaltung
  entlassen). Der T17-Close-Pfad interpretierte das als "alle Seeds ergebnislos" und
  fittete sie komplett neu — daraus entstand der zweite, identische Ebenensatz.
- **Zwei fachlich unterschiedliche Fragen wurden über dieselbe Bedingung beantwortet:**
  (a) "Muss dieser Seed für die Buttons Update-Fits/Refit-All neu gefittet werden?"
  (Antwort hängt an `paramsMatch` und Entity-Tracking, weil diese Buttons aktualisierte
  Parameter tatsächlich anwenden sollen) vs. (b) "Braucht dieser Seed beim Schließen
  überhaupt einen ersten Fit?" (Antwort hängt nur an `seed.fitted`, weil der Close-Pfad
  laut T20-Design-Entscheidung explizit KEINE Parameteränderungen mehr nachziehen soll).
  T20 trennt beide Fragen über den neuen Modus-Parameter, statt eine dritte Bedingung in
  dieselbe Fallunterscheidung zu quetschen.
- **`m_fittedPlanes` (Member) ist der Schlüssel zur Lösung:** Es überlebt `keepResults()`
  unverändert und enthält weiterhin die zuletzt gültige `FittedPlane` pro Seed-ID. Der
  neue `onlyResultlessSeeds`-Zweig nutzt exakt dieselbe `previousPlaneIt`-Suche wie der
  alte Skip-Pfad, nur ohne die zusätzlichen (für diesen Zweck irreführenden) Bedingungen
  — kein neuer Zustand, keine zweite Datenstruktur nötig (Vorgabe "kein paralleles
  Flag-System" eingehalten).
- **Warum die T19-Analyse trotzdem korrekt bleibt:** T19 hatte den Zwei-Dialog-Pfad über
  `doAction()`/`ensureDialog()` untersucht und widerlegt — das ist ein komplett anderer
  Mechanismus als der hier gefundene. Beide Befunde schließen sich nicht gegenseitig aus;
  das Duplikat entstand ausschließlich im Fit-/Keep-Zustand einer einzigen Plugin-Instanz,
  nie durch eine zweite Instanz.

### Offen
- **T20 ist noch nicht manuell in der installierten qCC-Instanz validiert** — siehe
  Prüfliste unten.
- `finalizeAndClose()` ruft `pushUndoSnapshot()` weiterhin unverändert am Anfang von
  `runFitForAllSeedsImpl()` (auch im `onlyResultlessSeeds`-Modus) — harmlos, da
  `m_undoStack.clear()` direkt danach im Close-Pfad läuft, aber technisch unnötige Arbeit.
  Nicht behoben (Regel "minimal-invasiv", kein Scope-Creep über die Akzeptanzkriterien
  hinaus).

### Kompakte qCC-Prüfliste für Johannes (entlang der vier T20-Akzeptanzfälle)
1. **Kern-Reproduktion (muss jetzt verschwunden sein):** Mehrere Seeds fitten (Update
   Fits), "Keep Results" klicken, Tool schließen — einmal über ESC-ESC, einmal separat
   über X (neu öffnen dazwischen). In beiden Fällen: genau EIN Ebenensatz im Baum (der
   gekeepte), kein zweiter "SeededPlane Results (kept #…)"-Knoten, keine Log-Zeile über
   erneutes Fitten der bereits gekeepten Seeds.
2. **Neuer Seed nach Keep:** Fitten → Keep → einen weiteren Seed setzen (nicht fitten) →
   Schließen. Der gekeepte Satz bleibt unverändert (Anzahl Ebenen, Namen); ein neuer
   Results-Knoten entsteht und enthält ausschließlich die Ebene des neuen Seeds.
3. **Parameteränderung ohne Update Fits:** Fitten → im Dialog einen Region-Growing-
   Parameter ändern (z. B. Growth Radius) → "Update Fits" NICHT klicken → Schließen.
   Die sichtbaren Ebenen entsprechen exakt dem Stand vor der Parameteränderung; kein
   Refit mit den neuen Werten.
4. **Normalfall ohne Keep:** Fitten → direkt schließen (kein Keep dazwischen). Verhalten
   wie bisher: ein Ebenensatz entsteht/bleibt bestehen und wird beim Schließen gekeept.
5. **Regression:** T17-ESC-Leiter (Capture-Stop vs. Tool-Schließen) weiterhin korrekt;
   T13-Undo weiterhin funktionsfähig; T11 "Update Fits" (überspringt unveränderte Seeds)
   und "Refit All" (erzwingt alle) unverändert; T19-Guard (zweites Öffnen der Action holt
   denselben Dialog nach vorn, kein neuer State) weiterhin korrekt.

### Nächster Schritt
- Johannes validiert T20 anhand der Prüfliste oben (Punkt 1 ist der eigentliche
  Regressionsnachweis für das gemeldete Duplikat-Problem).
- Bei bestandener Abnahme: nächster Roadmap-Punkt laut `projectPlan.md` Abschnitt 4
  "Später" (SurfaceModel/Batch-Auswertung oder Pinsel-Selektion) — noch nicht spezifiziert.

---

## Eintrag 2026-07-04 — Batch-Session: T18 + T19

### Erledigt
- Schritt 0: T16/T17 als in qCC validiert markiert, die zwei neuen Befunde dokumentiert
  und T18/T19 in die Roadmap aufgenommen. Commit `4c796326`.
- T18: `SeededPlaneDialog` wird jetzt wie die qCC-Referenzwerkzeuge als
  `QDialog(parent, Qt::Tool)` erzeugt. Dadurch bleibt der nicht-modale Werkzeugdialog in
  der Owner-Z-Order über dem Hauptfenster, auch wenn Undo DB-Baum und GL-Anzeige neu baut.
  Commit `3c14d66c`.
- T19: `doAction()` besitzt jetzt einen expliziten Early-Return für einen bereits sichtbaren
  Dialog: nur `raise()` + `activateWindow()`, keine erneute Selection-/Cloud-/Refresh-Logik.
  Der vorhandene Dialogzustand einschließlich Seeds, Results und Undo bleibt unangetastet.

### Automatisch validiert
- `SeededPlanePlugin` Release-Target nach T18 grün gebaut.
- `SeededPlanePlugin` Release-Target nach T19 erneut grün gebaut.
- `git diff --check` ohne Befund.

### Befunde
- T18-Ursache: Der Undo-Pfad enthält kein `hide()`, `close()`, `setFocus()`,
  `activateWindow()` oder `raise()`. Er führt synchrone `removeFromDB`/`addToDB`- und
  Redraw-Aufrufe aus. Der Dialog blieb logisch sichtbar; als normales `QDialog(parent)`
  durfte er unter Windows aber hinter sein Hauptfenster geraten. qCC-Werkzeugdialoge
  verwenden konsistent `Qt::Tool`; das ist der passende strukturelle Fix statt eines
  Undo-spezifischen Timers oder Pollings.
- T18-Sichtbarkeit konnte in dieser nicht-interaktiven Session nicht zur Laufzeit vor/nach
  Undo geloggt werden. Statisch existiert im kompletten Undo-/Rebuild-Pfad keine Änderung
  der Visibility; der beobachtete App-Fokuswechsel passt zur Z-Order-Ursache.
- T19-Reproduktionsergebnis: Der vermutete Zwei-Dialog-Pfad ließ sich bereits im alten
  Codepfad nicht bestätigen. `ensureDialog()` allokiert ausschließlich bei
  `m_dialog == nullptr`; `WA_DeleteOnClose` ist aus, und Results-Root sowie Undo-Stack sind
  einzelne Member derselben Plugin-Instanz. Ein zweites `doAction()` verwendete daher schon
  vorher denselben Dialog. Der neue Early-Return macht diese Garantie explizit und verhindert
  zusätzlich jede erneute State-/Cloud-Verarbeitung bei offenem Tool.
- Der einmalig beobachtete doppelte Ebenensatz ist damit nicht erklärt und bleibt bislang
  nicht reproduziert. Insbesondere ist die Hypothese zweier paralleler Dialoginstanzen über
  die normale Plugin-Action durch den Code widerlegt; manuelle Beobachtung bleibt nötig.

### Offen
- T18/T19 sind noch nicht manuell in der installierten qCC-Instanz validiert.
- Falls doppelte Ebenen erneut auftreten, vor weiteren Änderungen die beiden Results-Roots
  inklusive Namen, `SeededPlane.KeptIndex`, Plane-SeedIds und genaue Action-/Save-Sequenz
  dokumentieren; nicht pauschal einen zweiten Dialog als Ursache annehmen.

### Kompakte qCC-Prüfliste für Johannes
1. Mehrere Seeds und Fits erzeugen, Undo mehrfach direkt hintereinander klicken: Dialog
   bleibt durchgehend sichtbar, im Vordergrund und bedienbar.
2. Clear bestätigen und Undo ausführen: Seeds/Marker/SF/Results kommen zurück, Dialog bleibt
   sichtbar. Danach Undo während aktivem Capture prüfen; Capture-Teardown und ESC-Leiter
   bleiben korrekt.
3. Tool offen lassen und Plugin-Action erneut auslösen: kein zweiter Dialog; der bestehende
   kommt nach vorn, Seed-/Result-/Undo-Zustand bleibt exakt unverändert.
4. Im erneut gehobenen Dialog Seeds fitten, Tool über ESC-Leiter schließen und Projekt
   speichern: pro Seed nur eine Ebene im erwarteten kept Results-Root, keine zusätzliche
   verwaltete Root und keine doppelten Ebenen.
5. Tool nach vollständigem Schließen erneut öffnen: frischer Plugin-Zustand; neue Fits
   erzeugen und wieder schließen/speichern. Bereits gekeepte Ergebnisse bleiben erhalten,
   der neue Satz erscheint genau einmal.
6. Regression: Update Fits, Refit All, Undo, kontinuierliches Capture, Drag-Unterdrückung,
   zweimal ESC und Schließen per X kurz gegenprüfen.

### Nächster Schritt
- Johannes validiert T18/T19 gesammelt in der installierten qCC-Instanz anhand der Liste.

---

## Eintrag 2026-07-04 — Doku-Sync vor T18/T19

### Erledigt
- T16 und T17 nach manueller qCC-Abnahme als erledigt markiert.
- Zwei Validierungsbefunde aufgenommen: Dialog nach Undo optisch verdeckt bis zum
  App-Fokuswechsel; einmalig doppelte Fit-Ebenen nach erneutem Plugin-Start und Speichern,
  bislang nicht reproduziert.
- T18 (Undo/Dialog-Z-Order) und T19 (Single-Instance-/Duplikatpfad) in die Roadmap
  aufgenommen.

### Validiert
- Reiner Dokumentationsnachzug auf Basis der qCC-Abnahme durch Johannes.

### Offen
- T18 analysieren, minimal beheben, bauen und separat committen; danach T19.

### Nächster Schritt
- Im T18-Undo-Pfad Dialogsichtbarkeit, Window-Flags/-Parent und potenziell aktivierende
  DB-/Redraw-Aufrufe vor jeder Änderung verifizieren.

---

## Eintrag 2026-07-04 — Batch-Session: Doku-Sync + T16 + T17

### Erledigt
- Doku-Sync: T14/T15 als in qCC validiert markiert, Metadaten-Fakt ergänzt und T16/T17
  aufgenommen. Commit `e7635663`.
- T16: Seed-Capture vom Mouse-Press auf Release verzögert. Ein Pending-Klick wird bei
  Linksbewegung ab `QApplication::startDragDistance()` verworfen; Rotation erzeugt damit
  keinen Seed. Hover/Dwell und das 30-ms-Gate blieben unverändert. Commit `d1eff65b`.
- T17: Capture bleibt nach jedem Seed aktiv; der Button toggelt Start/Stop und zeigt aktiv
  `Stop Capture (Esc)`. ESC im Dialog oder GL-Fenster stoppt zuerst Capture, ein weiteres
  ESC schließt das Tool. Der Close-Pfad für ESC und X aktualisiert Fits inkrementell, keept
  den aktuellen Results-Root mit T15-Metadaten und entfernt anschließend Seeds, Marker,
  Seed-SF sowie Undo-Zustand.

### Automatisch validiert
- `SeededPlanePlugin` Release-Target nach T16 grün gebaut.
- `SeededPlanePlugin` Release-Target nach T17 grün gebaut; nach der Fokuskorrektur erneut
  grün gebaut.
- `git diff --check` ohne Befund.

### Befunde
- `ccGLWindowInterface::leftButtonClicked(x,y)` wird beim Press emittiert. Das interne
  `m_mouseMoved` wird erst später gesetzt und kann die Press-Emission nicht unterdrücken.
- `buttonReleased()` liefert weder Position noch Button; die Press-Position muss daher im
  Plugin gespeichert und über `mouseMoved(x,y,buttons)` invalidiert werden.
- Für die geforderte ESC-Leiter bei GL-Fokus darf der Event-Filter nicht bereits beim
  ersten ESC entfernt werden. Er bleibt am zuletzt verwendeten GL-Widget bis zum Schließen
  des Tools installiert; Interaktionsmodus, Preview und Dwell werden trotzdem sofort beim
  Capture-Ende restauriert bzw. entfernt.

### Offen
- T16/T17 sind noch nicht manuell in der installierten qCC-Instanz validiert.
- Kein Algorithmus-Code (`PlaneFitter`, `RegionGrower`) wurde verändert.

### Gesammelte qCC-Prüfliste für Johannes
1. Capture starten, echten Klick ohne Bewegung ausführen: exakt ein Seed mit Marker,
   Seed-SF und einem Undo-Schritt entsteht; Capture bleibt aktiv.
2. Drei echte Klicks nacheinander: drei Seeds ohne erneuten Buttonklick; Tabelle/Marker/SF
   aktualisieren sich live, Undo entfernt weiterhin jeweils nur den letzten Seed.
3. Links auf der Wolke drücken und deutlich ziehen: Kamera rotiert, kein Seed und kein
   zusätzlicher Undo-Schritt entstehen. Kleine unabsichtliche Bewegung unter Qt-Schwelle
   gilt weiter als Klick.
4. Während Capture Hover und Dwell prüfen: Vorschau folgt flüssig, verschwindet beim Drag,
   30-ms-Gate bleibt praxistauglich; Radiusänderung wirkt live.
5. Capture-Button im aktiven Zustand zeigt `Stop Capture (Esc)`; erneuter Klick stoppt den
   Modus, entfernt Preview/Dwell und stellt normale Kamera-Interaktion wieder her.
6. Capture erneut starten und mit Fokus im GL-Fenster ESC drücken: nur Capture endet,
   Dialog bleibt offen. Ohne Fokuswechsel erneut ESC drücken: Dialog schließt.
7. Vor dem zweiten ESC mindestens einen ungefitteten oder parameterveralteten Seed haben:
   nach dem Schließen stehen die Ebenen unter einem kept Results-Root mit
   `SeededPlane.Kept=true`, `KeptIndex` und Plane-Metadaten im DB-Baum.
8. Nach dem Schließen prüfen: keine Seed-Marker, kein `Seed ID`-SF, ursprünglicher
   Cloud-Anzeigezustand restauriert und beim erneuten Öffnen kein Undo verfügbar.
9. Punkte 6–8 über den X-Knopf statt zweitem ESC wiederholen; Ergebnis muss identisch sein.
10. Regressionen kurz prüfen: Clear-Bestätigung, manuelles Keep Results, Update Fits,
    Refit All, Remove Seed, Show Markers, Undo sowie T16-Drag im Dauermodus.

### Nächster Schritt
- Johannes validiert T16/T17 gesammelt in der installierten qCC-Instanz anhand der Liste.

---

## Eintrag 2026-07-04 — Doku-Sync vor T16/T17

### Erledigt
- T14 und T15 nach manueller qCC-Abnahme als erledigt markiert.
- T14-Validierungsbefund dokumentiert: Der Beginn einer Links-Drag-Rotation erzeugt im
  Capture-Modus fälschlich einen Seed; vermutlich seit T4b latent.
- Den vorhandenen T15-Metadatenpfad als verbindlichen technischen Fakt in
  `projectPlan.md` Abschnitt 3 ergänzt. `AGENTS.md` enthielt denselben Fakt bereits.
- T16 (Klick-vs-Drag) und T17 (kontinuierlicher Capture-Modus mit ESC-Leiter und
  Übernahme beim Schließen) in die Roadmap aufgenommen.

### Validiert
- Reiner Dokumentationsstand; keine Code- oder Build-Validierung.

### Offen
- T16 und danach T17 gemäß Roadmap umsetzen, jeweils separat bauen und committen.

### Nächster Schritt
- Für T16 zuerst die Core-Signalemission und vorhandene Drag-Unterdrückung verifizieren.

---

## Eintrag 2026-07-03 — Batch-Session: Schritt 0 + T14 + T15

### Erledigt
- Schritt 0: Doku-Stand nach manueller qCC-Abnahme von T11/T12/T13 nachgezogen.
  Commit `c651f34a` (`Docs: record T11-T13 validation and next tasks`).
- T14: Production-UI bereinigt. "Run Fit For All Seeds" heißt jetzt **"Update Fits"**,
  normaler Lauf meldet/loggt **`updated N, kept M`**, `Refit All` bleibt separat. Die
  Seed-Tabelle samt Remove-Seed-Funktion liegt jetzt in einem standardmäßig eingeklappten
  **"Debug Details"**-Bereich; der Hauptdialog startet sichtbar kompakter. Dwell-Text auf
  kürzere "Hover pause"-Sprache reduziert, Warnungen bleiben klar sichtbar.
  Commit `70f25937`.
- T15: Ergebnis-`ccPlane`s und der aktuelle Results-Root tragen jetzt ein stabiles
  `SeededPlane.*`-Metadata-Schema. Planes bekommen SchemaVersion, EntityType, SourcePlugin,
  SourceKind, SeedId, PointCount, RmsError, NormalX/Y/Z, CentroidX/Y/Z,
  GrowingEnabled, MaxNormalDistance, MaxNormalDistanceAuto, GrowthRadius, MaxArea,
  MaxNormalAngleDeg sowie optional SourceCloudName und SourceCloudUniqueId. Der Results-Root
  bekommt SchemaVersion, CollectionType und SourcePlugin; Keep Results ergänzt `Kept=true`
  und `KeptIndex`. Undo/Rebuild setzt dieselben Metadaten beim Neuaufbau erneut.

### Automatisch validiert
- `SeededPlanePlugin` Release-Target nach T14 grün gebaut.
- `SeededPlanePlugin` Release-Target nach T15 erneut grün gebaut.
- Für die Build-Aufrufe musste die Prozessumgebung lokal normalisiert werden
  (`Remove-Item Env:PATH; $env:Path=$env:Path`), weil MSBuild sonst mit `MSB6001`
  an doppelten `Path`/`PATH`-Einträgen der Tool-Umgebung scheitert, bevor `CL.exe`
  startet. Das ist ein Build-Umgebungsproblem, kein Plugin-Codefehler.

### Nicht automatisch validiert
- `cmake --install ... --config Release` scheiterte in dieser Session an einer gesperrten
  Datei im Install-Ziel (`CloudCompare-install\\CloudCompare\\CC_FBO_LIB.dll`,
  "Permission denied"). Das betrifft den Deploy-Schritt, nicht den erfolgreichen
  Plugin-Build.
- Manuelle qCC-Validierung von T14 und T15 steht vollständig aus.

### Befunde
- CloudCompare-Metadaten sind direkt über `ccObject::setMetaData(...)` / `QVariantMap`
  nutzbar; kein eigenes Serialisierungsformat nötig.
- qCC zeigt `metaData()` im Properties-Panel automatisch als Abschnitt **"Meta data"** an
  und konvertiert `QVariant`-Werte zu Strings. Numerische/boolesche Werte sind daher ohne
  zusätzliche UI sichtbar/prüfbar.
- Für Root und Planes wird derselbe Metadatenpfad sowohl im normalen Fit als auch im
  Undo-Rebuild genutzt; dadurch gibt es keinen "nur beim ersten Fit gesetzt"-Pfad.
- Semantik der T15-Werte:
  - `MaxNormalDistance = 0` nur dann, wenn Growing aus war oder kein effektiver Wert
    angewendet wurde.
  - `MaxArea = 0` bedeutet unbegrenzt.
  - `MaxNormalAngleDeg = 0` bedeutet Gate aus.

### Manuelle qCC-Prüfliste
1. T14 Startzustand: Dialog öffnen; **Debug Details** ist eingeklappt, der Dialog wirkt
   deutlich niedriger als vorher. Sichtbar bleiben Active cloud, Radius/Toleranz, Show
   markers, Region growing + Parameter, Last used normal distance, Capture Seed,
   Update Fits, Refit All, Clear Seeds, Keep Results, Undo sowie der kompakte Status /
   Hover-pause-Hinweis.
2. T14 Details: **Debug Details** aufklappen; Seed-Tabelle ist vollständig benutzbar und
   Remove Seed funktioniert weiter über die Tabellenselektion. Wieder einklappen und
   bestätigen, dass die Hauptoberfläche ruhig bleibt.
3. T14 Update-Sprache: Mehrere Seeds fitten, danach einen Seed ergänzen und **Update Fits**
   ausführen. Status/Log sollen sinngemäß `updated 1, kept M` melden; unveränderte
   Ergebnisse bleiben bestehen.
4. T14 Refit/Regression: **Refit All** erzwingt weiter alle Fits; danach kurz Clear+Undo,
   Keep Results sowie Hover/Dwell regressionsprüfen.
5. T15 Einzelprüfung: Seed erzeugen, Update Fits, Ergebnis-Plane auswählen. Im Properties-
   Panel sollte unter **Meta data** das `SeededPlane.*`-Schema sichtbar sein.
6. T15 Mehrere Seeds: Jede Plane hat ihre eigene `SeededPlane.SeedId`, `PointCount`,
   `RmsError` und Normale/Zentroid-Werte.
7. T15 Update/Refit: Nach Parameteränderung oder Refit werden die Plane-Metadaten passend
   aktualisiert, nicht nur der Name oder die Geometrie.
8. T15 Keep/Clear/Undo: Keep Results erhält die Metadaten am kept Root und an seinen
   Planes; Clear löscht nur verwaltete Results; Undo nach Clear rekonstruiert Ergebnis-
   Ebenen samt Metadaten neu.

### Offen
- Keine weiteren Feature-Tasks begonnen. Offen ist nur die manuelle qCC-Prüfung von T14/T15
  anhand der Checkliste oben.

### Nächster Schritt
- Johannes führt die kombinierte qCC-Checkliste für T14/T15 durch; besonders
  Properties-Panel-Metadaten, Keep Results und Undo-Rebuild prüfen.

---

## Eintrag 2026-07-03 — Schritt 0: Doku-Sync nach manueller qCC-Abnahme von T11/T12/T13

### Erledigt
- `projectPlan.md` und `session-handoff.md` auf den tatsächlichen Abnahmestand gebracht.
- T11, T12 und T13 als manuell in qCC validiert markiert.
- Neue Folge-Tasks T14 (Production UI Cleanup) und T15 (Plane Result Metadata) in die
  Roadmap aufgenommen.
- Architektur-/Später-Teil präzisiert: Verschnitt/RelationGraph voraussichtlich als
  eigenes Folge-Plugin; SeededPlanePlugin und qRANSAC_SD sind nur Zulieferer planarer
  Entitäten, das spätere Plugin konsumiert diese quellenagnostisch und ohne Kopplung an
  SeededPlane-interne Datenstrukturen.

### Validiert
- Keine neue Code-Validierung; dies ist reiner Doku-Nachzug auf Basis der bereits
  erfolgten manuellen qCC-Abnahme durch Johannes.

### Befunde
- T11 ist fachlich korrekt validiert, aber die UI-Sprache war missverständlich:
  "Run Fit For All Seeds" suggeriert Voll-Refit, obwohl der normale Lauf seit T11 nur
  neue/geänderte Seeds aktualisiert und unveränderte Ergebnisse behält. T14 bereinigt
  Button- und Statustexte.
- Praxiswert für "Max. Normal Angle": Auf glatten Holzflächen mit SLAM-/MLS-Rundung kann
  deutlich strenger als der Default sinnvoll sein; **5°** war im aktuellen Fall passend.
- Erfasster Scanner-/Filter-Kontext der Validierung: SLAM-Scanner ungefähr ±1,5 cm
  Ungenauigkeit; MLS-Filter mit 5 cm Suchradius, voraussichtlich hätten 3 cm gereicht.

### Offen
- Nächster Implementierungsschritt ist T14, danach T15, jeweils mit eigenem Commit und
  grünem Build.

### Nächster Schritt
- T14 gemäß aktualisierter Roadmap umsetzen; danach Build, Commit, Handoff aktualisieren.

---

## Eintrag 2026-07-03 — Batch-Session: T12 + T11 + T13 + T10b

**Wichtig:** Alle vier Tasks wurden einzeln committet und ihre betroffenen Targets nach
jedem Task grün gebaut. **T11, T12 und T13 sind inzwischen manuell in qCC abgenommen.**
T10b und die T12-Algorithmik sind automatisch abgedeckt.

### Erledigt

- Schritt 0: T9 als vollständig in qCC validiert markiert; T11–T13 spezifiziert;
  RelationGraph/Verschnitt quellenagnostisch festgelegt; Stab-/Profil-Tool als separates
  künftiges Plugin notiert. Commit `0461499f`.
- T12: `RegionGrower` prüft jede bereits abgefragte Front-Nachbarschaft höchstens einmal
  per Patch-PCA. Weniger als 3 Punkte, orientierungsfreier Normalenwinkel über dem neuen
  Dialogwert (Default 20°, 0 = beide Gates aus) oder Eigenwertverhältnis über 0,05 stoppen
  die Expansion dieses Frontpunkts. Fälle 7 (60°-Schnitt) und 8 (170°-Knick, Gate an/aus)
  ergänzt. Commit `bc3e5a95`.
- T11: `SeedRegion` speichert den verwendeten Fit-Parametersatz inklusive Auto-Flag und
  effektivem Normalabstand. Normaler Run überspringt gültige, unveränderte Seeds samt
  bestehender Ergebnis-Ebene; geänderte/neue Seeds werden einzeln ersetzt. Neuer Button
  "Refit All", Log `fitted N, skipped M`. Commit `b327705b`.
- T13: Clear-Bestätigung bei N > 0; plugin-interner `SeedManager`-Snapshotstack Tiefe 10
  vor Capture/Remove/Clear/Fit/Refit; Undo-Button und vollständiger Visual-Rebuild aus
  Snapshot und gespeicherten effektiven Fitparametern. Cloud-Wechsel leert den Stack;
  gekeepte Results-Knoten werden nie angefasst. Commit `826ca7b7`.
- T10b: Produktive Dwell-Warnentscheidung nach `DwellWarning.h` extrahiert, Schwellen
  unverändert (0,15 × Radius / Eigenwertverhältnis 0,05). Einzel- und Zwei-Ebenen-Test
  ergänzt. Commit `d5f47074`.

### Automatisch validiert

- `SeededPlanePlugin` und `SeededPlanePluginTests` Release-Targets grün.
- 10/10 Tests grün: perfekte Ebene, verrauschte Ebene, Dwell-Einzelebene ohne Warnung,
  Dwell-Zwei-Ebenen mit Warnung, parallele Ebenen, 90°-Kante, Flächenlimit, Idempotenz,
  60°-Schnittlinien-Gate und 170°-Knick mit Gate-an/Gate-aus.
- T12-Negativ-Nachweis: Patch-Gate-Bedingung probeweise komplett deaktiviert → Fälle 7
  und 8 schlugen fehl (6/8); Änderung zurückgenommen → 8/8, nach T10b 10/10 grün.
- Globaler ALL-Build kompilierte Plugin, qCC und ccViewer, scheiterte anschließend nur in
  deren unverändertem Postbuild beim Entfernen gesperrter `deployqt`-Verzeichnisse. Die
  Task-relevanten Targets wurden danach gezielt grün gebaut; laufende Benutzerprozesse
  wurden nicht ungefragt beendet.

### Manuell in qCC validiert (nachträglich abgenommen)

- T11: Inkrementelles Update funktioniert fachlich korrekt; der einzige fachliche Befund
  war missverständliche UI-Sprache. "Run Fit For All Seeds" klingt nach Voll-Refit, obwohl
  der normale Lauf nur neue/geänderte Seeds aktualisiert und unveränderte Ergebnisse
  behält.
- T12: Wachstumsgates funktionieren im Zielkontext; auf glatten Holzflächen mit
  SLAM-/MLS-Rundung war ein deutlich strengerer Wert als der Default sinnvoll, konkret
  **Max. Normal Angle = 5°**.
- T12 Kontextnotiz zur Datengrundlage: SLAM-Scanner ungefähr ±1,5 cm Ungenauigkeit;
  MLS-Filter lief mit 5 cm Suchradius, vermutlich wären 3 cm ausreichend gewesen.
- T13: Clear-Schutz und Snapshot-Undo wurden im qCC-Workflow bestätigt; kein zusätzlicher
  fachlicher Befund über die bereits dokumentierte Funktion hinaus.

### Kombinierte manuelle Prüf-Checkliste (qCC)

1. T12 Nutzer-Reproduktion: Schnittlinie zweier deutlich unterschiedlich orientierter
   Flächen, Seed nahe der Linie, großer Growth Radius und großzügiger Normalabstand. Mit
   Max. Normal Angle 20° darf die Region nicht auf die Fremdfläche kriechen.
2. Dieselbe Szene mit Max. Normal Angle = 0/Off: Gate ist nachweislich deaktiviert; bei
   ausreichend großzügigem Normalabstand darf der bisherige Übergang wieder auftreten.
3. T11 neue Seeds: mehrere Seeds fitten, danach einen Seed nachlegen und normalen Run
   starten. Log muss `fitted 1, skipped M` zeigen; bestehende Ebenen bleiben unverändert.
4. T11 Parameteränderung: Growth Radius, Normalabstand, Fläche oder Winkel ändern. Alle
   dadurch betroffenen Seeds werden neu gefittet; unveränderte Seeds werden übersprungen.
5. T11 `Refit All`: ohne Parameteränderung erzwingt der Button Fit aller Seeds; Log zeigt
   `skipped 0`. Normaler Run direkt danach überspringt wieder alle.
6. T13 Clear: bei Seeds erscheint exakt die Bestätigung mit Anzahl und Ergebnis-Hinweis;
   No lässt alles unverändert, Yes leert Seeds und aktuell verwaltete Ergebnisse. Ohne
   Seeds erscheint keine Abfrage.
7. T13 Undo nach Clear: Seeds, stabile IDs, Tabelle, Marker, Seed-ID-Farbfeld und gültige
   Ergebnis-Ebenen werden vollständig rekonstruiert; gekeepte Knoten bleiben unberührt.
8. T13 Undo nach Remove: gelöschter Seed samt Marker/Farbe/Ebene kehrt zurück, andere
   Seeds bleiben korrekt. Undo nach Capture entfernt nur den zuletzt erfassten Seed.
9. Mehrere Mutationen rückwärts prüfen (bis zu 10); Undo ist bei leerem Stack deaktiviert.
   Cloud wechseln und bestätigen, dass keine Snapshots der alten Cloud angeboten werden.
10. Regression: Single-Shot, Keep Results, Show Markers, Hover und Dwell-Anzeige kurz prüfen.

### Offen / nächster Schritt

- T14 (Production UI Cleanup): UI-Sprache an T11 anpassen, Debug-Tabelle einklappen,
  Dialog kompakter machen, Dwell-Hinweis beruhigen.
- T15 (Plane Result Metadata): stabiles namespaced Metadata-Schema auf Ergebnis-Planes und
  Results-Root, inklusive Keep-Results- und Undo/Rebuild-Pfaden.
- Für einen global grünen ALL-Build ggf. laufende qCC/ccViewer-Instanzen schließen und das
  dokumentierte Build+Install-Recipe erneut ausführen. Kein weiterer Feature-Task begonnen.

---

## Eintrag 2026-07-03 — Batch-Session: T9 (Region-Growing-Parameter-Rework) + T10 (Unit-Tests)

**Wichtig:** Batch-Session gemäß `AGENTS.md` Regel 1. Beide Tasks einzeln committet,
Build nach jedem Task grün. **T9 ist manuell in qCC noch unvalidiert** (Checkliste
unten). T10 hat ausnahmsweise seine eigene Selbst-Validierung (Testlauf lokal grün +
Negativ-Nachweis) anstelle von qCC.

### Erledigt

**Schritt 0 (Doku):** Vorherige Session hatte `AGENTS.md`/`projectPlan.md`/
`session-handoff.md` bereits im Arbeitsverzeichnis aktualisiert (T6/T7-Validierung
nachgetragen, T9/T10 spezifiziert), aber nicht committet — nachgeholt.
Commit `c412b72d`.

**T9 (Region-Growing-Parameter-Rework):**
- **(a) Wachstumsradius entkoppelt:** Neues Dialogfeld "Growth Radius" (0 = Seed-Radius
  verwenden), eigener `RegionGrowingParams::growthRadius`-Wert statt hart an
  `seedRadius()` gekoppelt.
- **(b) Umbenennung:** `distanceThreshold` → `maxNormalDistance` durchgängig (Struct,
  Dialog-Getter `regionGrowingMaxNormalDistance()`, UI-Label "Max. Normal Distance").
  Semantik unverändert (Punkt-zu-Ebene-Abstand entlang der Normalen).
- **(c) Max. Fläche statt Max. Punkte:** Neues `RegionGrowingParams::maxArea` (0 =
  unbegrenzt), UI-Feld "Max. Area" ersetzt das alte Max-Points-Feld. `RegionGrower.cpp`
  bekam einen kleinen CC-freien Ebenen-Frame-Builder (Gram-Schmidt aus der Normalen,
  bewusst *nicht* identisch mit `createPlaneEntity()`s `ccGLMatrix::FromToRotation` —
  siehe Befunde) plus eine laufend mitgeführte 2D-Bounding-Box: bei jedem Refit
  vollständig aus allen Regionspunkten neu aufgebaut (Ebenen-Frame dreht sich),
  zwischen Refits inkrementell erweitert. Wachstum stoppt hart, sobald ein Kandidat
  die Fläche über das Limit heben würde (Kandidat wird verworfen, Front-Schleife endet).
  Interner `maxPoints`-Hardcap bleibt als Sicherheitsnetz im Struct, ist aber nicht
  mehr UI-gebunden. Neue statische Hilfsfunktion
  `RegionGrower::projectedBoundingBoxArea()` (auch von T10-Tests genutzt).
- **(d) Idempotenz:** `SeedRegion` bekam `originalPoints`/`originalPointIndices`
  (in `SeedManager::addSeed()` einmalig neben `points`/`pointIndices` gesetzt, nie
  mutiert). `runFitForAllSeeds()` setzt `seed.points`/`seed.pointIndices` bei jedem
  Durchlauf zuerst auf die Original-Region zurück, bevor gefittet/gewachsen wird —
  wiederholtes "Run Fit" liefert dadurch identische Ergebnisse statt kumulativ zu
  wachsen.
- **(e) Auto-Schwellen-Anzeige:** `setDefaultDistanceThreshold()` (schrieb in das
  Eingabefeld zurück) ersetzt durch `setLastUsedNormalDistance()` (aktualisiert nur
  ein separates Label "Last used normal distance: …"); Eingabefeld bleibt bei jedem
  Seed auf 0/Auto, erbt also nicht mehr stillschweigend den Wert eines vorherigen Seeds.
- Dateien: `include/RegionGrower.h`, `src/RegionGrower.cpp`, `include/SeedRegion.h`,
  `src/SeedManager.cpp`, `include/SeededPlaneDialog.h`, `src/SeededPlaneDialog.cpp`,
  `src/SeededPlanePlugin.cpp`. Commit `558312fb`.

**T10 (Unit-Tests):**
- Neue CMake-Option `PLUGIN_STANDARD_SEEDED_PLANE_TESTS` (Default OFF), unabhängig von
  `PLUGIN_STANDARD_SEEDED_PLANE` auswertbar (nur `CCCoreLib` als Bibliotheksziel nötig,
  das immer verfügbar ist, da `libs/` unabhängig von Plugin-Flags verarbeitet wird).
- Neues Verzeichnis `tests/`: `TestRunner.h` (minimaler selbstregistrierender
  Test-Runner, kein externes Framework — `TEST_CASE`/`CHECK`-Makros, Rückgabecode),
  `SyntheticClouds.h` (Gitter-Punktwolken-Generator inkl. Rauschen, `seedPatch()`-Helfer
  für einen mehrpunktigen Seed-Ausschnitt), `test_plane_fitter.cpp` (Fälle 1+2),
  `test_region_grower.cpp` (Fälle 3–6), `main.cpp`.
- Kompiliert `PlaneFitter.cpp`/`RegionGrower.cpp` direkt in ein eigenständiges
  Test-Executable (`SeededPlanePluginTests`), verlinkt nur `CCCoreLib` — kein Qt-Header,
  kein qCC-Header in den Testdateien selbst.
- Alle 6 spezifizierten Fälle umgesetzt und lokal grün (siehe Befunde für die genauen
  Szenarien, insbesondere Fall 4 = T9-Kantentest).
- **Negativ-Nachweis (Akzeptanzkriterium):** `maxNormalDistance` im Kantentest
  probeweise von 0.02 auf 0.15 (über den Grid-Abstand 0.1 hinaus) gelockert → Test
  schlägt korrekt fehl (`RegionGrower_PerpendicularEdge_NoCrossContamination`,
  5/6 statt 6/6) → zurückgestellt, erneut grün gebaut, dann committet.
- Dateien (neu): `tests/CMakeLists.txt`, `tests/TestRunner.h`, `tests/SyntheticClouds.h`,
  `tests/main.cpp`, `tests/test_plane_fitter.cpp`, `tests/test_region_grower.cpp`.
  Geändert: `CMakeLists.txt` (Plugin-Root). Commit `8781ffd3`.

### Validiert

**T9:** Nur Build-Grün (Release, beide Optionen an) — **manuelle qCC-Validierung steht
komplett aus**, siehe Checkliste unten.

**T10:** Vollständig selbst-validiert (ersetzt hier ausnahmsweise die manuelle
qCC-Prüfung, wie im Auftrag vorgesehen): `SeededPlanePluginTests.exe` lokal gebaut und
ausgeführt, 6/6 grün; Negativ-Nachweis (siehe oben) bestätigt, dass die Tests echte
Regressionen erkennen, nicht nur immer grün sind.

### Kombinierte manuelle Prüf-Checkliste T9 (nächste Session/Mensch)

Build & Install gemäß `AGENTS.md`-Recipe (mit `-DPLUGIN_STANDARD_SEEDED_PLANE=ON`),
dann in qCC:

1. **Kantentest Wand/Boden:** Seed auf einer Wand nahe dem Boden capturen. "Growth
   Radius" groß setzen (deutlich größer als "Seed Radius", z. B. 5×), "Max. Normal
   Distance" eng lassen (klein, z. B. 0.02–0.05 je nach Wolkenmaßstab). "Run Fit" —
   die gewachsene Region darf **nicht** auf den Boden überspringen, muss sauber an der
   Kante enden. Vergleich: mit "Growth Radius" = 0/Seed-Radius sollte die Region viel
   kleiner bleiben (alte Kopplung).
2. **Flächenlimit:** "Max. Area" auf einen kleinen Wert setzen (kleiner als die
   sichtbare Fläche der Testfläche) — Wachstum muss dort hart stoppen, die resultierende
   `ccPlane`-Ausdehnung sollte spürbar kleiner sein als ohne Limit.
3. **Idempotenz-Doppelklick:** "Run Fit For All Seeds" zweimal hintereinander klicken
   (ohne Seeds zu ändern) — Punktzahl in der Tabelle darf sich beim zweiten Klick
   **nicht** ändern (vorher: wuchs bei jedem Klick weiter).
4. **Single-Shot-Regression:** "Region growing"-Häkchen entfernen, "Run Fit" klicken —
   Verhalten muss exakt dem alten Single-Shot-Fit entsprechen (Punktzahl = Capture-Radius-
   Nachbarschaft, keine Vergrößerung). Wieder anhaken, erneut fitten — Wachstum muss
   wieder einsetzen (bestätigt, dass die Idempotenz-Änderung den Non-Growing-Pfad nicht
   kaputt gemacht hat).
5. **Anzeige-Label statt Rückschreibung:** Zwei Seeds mit unterschiedlicher initialer
   RMS capturen und fitten (regionGrowing an, "Max. Normal Distance" auf 0/Auto lassen).
   Nach dem Fit: Das Eingabefeld "Max. Normal Distance" muss weiterhin 0/Auto anzeigen
   (nicht auf einen konkreten Wert springen); stattdessen zeigt das Label darunter
   ("Last used normal distance: …") den zuletzt automatisch bestimmten Wert an.
6. **Regressionscheck:** T1–T8-Kernfunktionalität (Capture, Clear, Remove Seed, Keep
   Results, Hover-Vorschau, Dwell-Analyse) stichprobenartig unverändert.

### Kurzanleitung: T10-Tests selbst bauen und starten

```
cmake -S C:\AI\CloudCompare -B C:\AI\CloudCompare\CloudCompare-build ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.11.1\msvc2022_64 ^
  -DPLUGIN_STANDARD_SEEDED_PLANE_TESTS=ON

cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel --target SeededPlanePluginTests
```

Das Test-Executable liegt danach unter
`CloudCompare-build\plugins\core\Standard\SeededPlanePlugin\tests\Release\SeededPlanePluginTests.exe`.
**Laufzeit-Stolperfalle:** `CCCoreLib.dll` (in diesem Fork gegen `Qt6Core.dll`/
`Qt6Concurrent.dll` gelinkt, siehe Befunde) muss zusammen mit diesen beiden Qt-DLLs
auf dem PATH liegen bzw. neben die `.exe` kopiert werden, sonst bricht der Start mit
"DLL not found" ab (kein Testcode-Problem, reine Laufzeit-Pfadfrage):

```
copy C:\AI\CloudCompare\CloudCompare-build\libs\qCC_db\extern\CCCoreLib\Release\CCCoreLib.dll <exe-Ordner>
copy C:\Qt\6.11.1\msvc2022_64\bin\Qt6Core.dll <exe-Ordner>
copy C:\Qt\6.11.1\msvc2022_64\bin\Qt6Concurrent.dll <exe-Ordner>
```

Danach `SeededPlanePluginTests.exe` einfach ausführen; Ausgabe ist `[PASS]`/`[FAIL]`
pro Testfall plus Summenzeile, Exitcode 0 bei Erfolg. Die Option ist unabhängig von
`PLUGIN_STANDARD_SEEDED_PLANE` nutzbar (kein Qt-Header im Testcode, nur eine
Laufzeit-DLL-Abhängigkeit von `CCCoreLib` selbst).

### Befunde

- **`CCCoreLib.dll` ist in diesem Fork nicht Qt-frei** (linkt gegen `Qt6Core.dll`,
  `Qt6Concurrent.dll`, vermutlich für QtConcurrent-basierte Parallelisierung an anderer
  Stelle in `CCCoreLib`) — widerspricht auf den ersten Blick der als "verbindlich"
  dokumentierten Aussage "PlaneFitter/RegionGrower sind CC-/Qt-frei". Kein Widerspruch
  bei genauerem Hinsehen: Diese Aussage bezieht sich auf den **Quellcode** von
  `PlaneFitter`/`RegionGrower` (keine `ccXxx`/Qt-Header, kein Qt-Symbol referenziert) —
  das stimmt weiterhin und wurde durch den erfolgreichen Test-Executable-Build ohne
  ein einziges Qt-Include in `tests/*.cpp` bestätigt. Nur die **Laufzeit-Abhängigkeit**
  der Bibliothek `CCCoreLib` selbst (in die `PlaneFitter.cpp`/`RegionGrower.cpp`
  hineinkompiliert werden) zieht Qt-DLLs nach sich. Für T10 folgenlos (Test-Executable
  läuft, sobald die Qt-DLLs neben der .exe liegen), aber wichtig für die
  Wiederaufnahme: **"CC-/Qt-frei" gilt für den Quellcode/die Architektur, nicht für
  die Laufzeit-Dependency-Chain von CCCoreLib.**
- `CCCoreLib::DgmOctree` ist nicht kopier-/verschiebbar (enthält ein
  `std::atomic<bool>`-Member) — Testcode muss den Octree in-place bauen
  (`DgmOctree octree(&cloud); octree.build();`), keine Factory-Funktion mit
  Rückgabe-by-value.
- `CCCoreLib::PointCloud` (aus `PointCloud.h`) ist die richtige konkrete
  `GenericIndexedCloudPersist`-Implementierung für synthetische Testwolken — kein
  Grund, eine eigene Cloud-Klasse zu bauen (Hinweis aus dem Auftrag bestätigt).
- `RegionGrower::grow()` verlangt mindestens 3 Seed-Punkte (früher Ausstieg bei
  `seedPointIndices.size() < 3`, da `PlaneFitter::fitPlane()` ohnehin mindestens 3
  Punkte braucht) — Tests müssen ein kleines Punkt-Patch (`seedPatch()`, Default 3×3)
  statt eines Einzelpunkts als Seed übergeben.
- Für das Flächenlimit (T9c) wurde bewusst **kein** Versuch unternommen, den
  RegionGrower-internen Ebenen-Frame bit-genau mit `createPlaneEntity()`s
  `ccGLMatrix::FromToRotation`-Konvention abzugleichen (das hätte eine Rodrigues-
  Rotationsformel dupliziert, die einzige praktische Alternative wäre ein zusätzlicher
  CC-Header-Import gewesen, was der Architekturregel "RegionGrower CC-frei halten"
  widerspricht). Beide sind unabhängig konstruierte, aber gültige orthonormale
  In-Ebene-Frames derselben Ebene — die projizierte Bounding-Box-*Fläche* der beiden
  Frames kann sich um bis zu ~40% unterscheiden (Rotation der Achsen gegeneinander),
  bei nicht-kreisförmigen Punktverteilungen. Für den praktischen Zweck (Nutzer gibt
  eine ungefähre Flächen-Obergrenze vor) ausreichend, aber kein exaktes Versprechen,
  dass die finale `ccPlane`-Fläche exakt dem Limit entspricht — bei Bedarf in einer
  späteren Session durch eine gemeinsame Frame-Hilfsfunktion (CC-frei, in
  `RegionGrower` implementiert und von `createPlaneEntity()` mitgenutzt) angleichen.
- Build-Erkenntnis: `PLUGIN_STANDARD_SEEDED_PLANE_TESTS` funktioniert unabhängig von
  `PLUGIN_STANDARD_SEEDED_PLANE`, da `libs/` (inkl. `CCCoreLib`) immer prozessiert wird,
  unabhängig von Plugin-Flags — kein `AddPlugin()`-Aufruf oder Qt-MOC-Infrastruktur
  nötig für das Test-Target.

### Offen

- **T9-Checkliste oben (5 Punkte) — komplett unvalidiert**, höchste Priorität für die
  nächste Session.
- Frame-Diskrepanz zwischen `RegionGrower`s Flächenberechnung und
  `createPlaneEntity()`s tatsächlicher `ccPlane`-Ausdehnung (siehe Befunde) — kein
  Blocker, aber Kandidat für spätere Angleichung, falls Nutzer eine exaktere
  Flächen-Entsprechung braucht.
- T10b (Dwell-Warnschwellen aus T5 als Testfall #7) nicht umgesetzt — laut Auftrag nur
  bei Restbudget > 20 % vorgesehen, aus Vorsicht in dieser Session nicht begonnen.
  `kDwellRmsWarningFactor`/`kDwellEigenRatioWarningThreshold` bleiben ungetunt.

### Nächster Schritt

1. **Sofort:** T9-Checkliste oben durchgehen (Build + qCC), besonders Punkt 1
   (Kantentest) und Punkt 3 (Idempotenz) — das sind die beiden Punkte mit dem höchsten
   Risiko für stille Fehler.
2. Falls Checkliste durchläuft: T10b (Dwell-Warnschwellen-Tests) als kleiner
   Nachfolge-Task, dann Warnschwellen-Tuning testgestützt statt manuell.
3. Danach: nächster Roadmap-Punkt laut `projectPlan.md` "Später"-Abschnitt
   (SurfaceModel/Batch-Auswertung oder Pinsel-Selektion) — noch nicht als konkreter
   Task spezifiziert, vorher neu planen.

---

## Eintrag 2026-07-03 — Validierung der Batch-Session + Planung T9/T10 (kein Code geändert)

### Erledigt
- **Manuelle qCC-Validierung der kompletten Batch-Session durch den Menschen:** alle
  18 Checklistenpunkte (Tuning, T6, T6b, T7 inkl. Zwei-Wände-Kernfall Punkt 11 und
  SF-Rebuild-Kernfall Punkt 3) bestanden. T6/T6b/T7 sind damit voll validiert
  (in `projectPlan.md` nachgezogen).
- Doku-Sync (Planungssession, extern): vier Drift-Punkte behoben — AGENTS.md
  Throttle-Absatz (stand fälschlich noch auf "50 ms aktuell", Code ist seit `1710c204`
  auf 30 ms), projectPlan.md Abschnitt 5 Regel 1 (Batch-Regel angeglichen),
  T5-"Offen"-Hinweis (Throttle erledigt), Abschnitt 2 als historisch markiert.
- Neue Tasks **T9** (Region-Growing-Parameter-Rework nach Nutzerfeedback:
  Wachstumsradius entkoppeln, Schwelle als "Max. Normalabstand" benennen, Max. Fläche
  statt Max. Punkte, Idempotenz via Original-Capture-Indizes, Auto-Schwelle als Anzeige
  statt Rückschreibung) und **T10** (Unit-Tests PlaneFitter/RegionGrower, CC-frei)
  in `projectPlan.md` spezifiziert.

### Validiert
- Siehe oben — gesamte Batch-Session in qCC bestätigt.

### Befunde
- Nutzerfeedback aus der T7-Praxis: In-Ebene-Suchradius und Normalabstand müssen
  getrennt steuerbar sein (Kanten-Sauberkeit bei großem Suchradius); Flächenlimit ist
  die praxisgerechtere Wachstumsgrenze als Punktzahl. → T9-Spec.

### Offen
- T9 und T10 (nächste Batch-Session).
- Dwell-Warnschwellen (T5) weiterhin ungetunt — nach T10 per Test justierbar.

### Nächster Schritt
- Batch-Session T9 → T10 gemäß `projectPlan.md` Abschnitt 4.

---

## Eintrag 2026-07-03 — Batch-Session: Tuning, T6, T6b, T7 (Region Growing)

**Wichtig:** Dies ist eine Batch-Session gemäß der neuen Arbeitsregel in `AGENTS.md`
(Regel 1). Jeder Task wurde einzeln committet und gebaut (grün), aber die **manuelle
qCC-Validierung steht für alle vier Tasks noch komplett aus** — siehe kombinierte
Checkliste unten. Das ist der wichtigste Punkt für die nächste Session/den Menschen.

### Erledigt

**Schritt 0 (Doku):** `AGENTS.md` Arbeitsregeln erweitert (Batch-Modus erlaubt, "Fakten
sind verbindlicher Startpunkt, Widersprüche korrigieren statt stillschweigend abweichen",
Kontextbudget-Stopp-Regel bei <7 %). `projectPlan.md`: T6b/T7-Specs eingearbeitet.
Commit `fd02b265`.

**Tuning:** `kSeedPreviewMinIntervalMs` 50 → 30 ms (Nutzer-Feedback aus der T5-Session:
mit Dwell-Timer-Last fühlte sich 30 ms besser an als 50 ms). Commit `1710c204`.

**T6 (Seed löschen):** Button "Remove Seed" (nur bei Tabellenselektion aktiv).
`SeedManager::removeSeedById()` (keine Re-Nummerierung). `SeedVisualizationManager`
trackt Marker jetzt per Seed-ID in `std::map<int, cc2DLabel*>` für gezieltes
`removeSeedMarker()` (`m_app->removeFromDB(label, true)` — Default-`addChild`-Flags
löschen das Objekt tatsächlich). Plugin trackt `seedId → ccPlane*`
(`m_planeEntitiesBySeed`), entfernt die passende Ergebnis-Ebene mit; wird der
Results-Knoten dadurch leer, wird er komplett entfernt. "Seed ID"-SF wird nach jedem
Löschen komplett aus den verbleibenden Seeds neu aufgebaut (`rebuildSeedColorFeedback()`)
statt nur die gelöschten Punkte zu invalidieren (wegen "letzter gewinnt" bei Überlappung).
Dateien: `SeedManager.h/.cpp`, `SeedVisualizationManager.h/.cpp`, `SeededPlaneDialog.h/.cpp`,
`SeededPlanePlugin.h/.cpp`. Commit `f7d3f72`.

**T6b (Keep Results):** Button "Keep Results" (nur bei vorhandenen Ergebnissen aktiv)
benennt den Results-Knoten um (`SeededPlane Results (kept #<n>)`) und setzt
`m_planeResultsRoot`/`m_planeEntitiesBySeed` zurück — Clear/Re-Fit fassen ihn danach nicht
mehr an. Dateien: `SeededPlaneDialog.h/.cpp`, `SeededPlanePlugin.h/.cpp`. Commit `75e008cb`.

**T7 (Region Growing):** Vorab-Check bestätigt: `PlaneFitter` war schon CC-/Qt-frei (nur
CCCoreLib). Neue Klasse `RegionGrower` (`include/RegionGrower.h`, `src/RegionGrower.cpp`)
im selben Stil: nimmt `CCCoreLib::DgmOctree*` entgegen (Aufrufer übergibt `ccOctree*`
direkt, da `ccOctree : public QObject, public CCCoreLib::DgmOctree`). Algorithmus:
initialer PCA-Fit → FIFO-Front über Octree-Kugelnachbarschaften um unverarbeitete
Regionspunkte → Aufnahme bei Abstand < Distanzschwelle zur (alle `refitEveryNPoints`
neu gefitteten) Ebene → Abbruch bei leerer Front, Max-Punktzahl oder Max-Iterationen.
Dialog: Checkbox "Region growing" (Default an, ohne Häkchen = altes Single-Shot-Verhalten
unverändert), Distanzschwelle-Feld (0/"Auto" = `max(2×initiales RMS, 1e-6)`, wird nach
erstem Wachstum als konkreter Wert zurückgeschrieben), Max-Punkte-Feld (0 = unbegrenzt).
Bei Erfolg ersetzen die gewachsenen Punkte/Indizes `seed.points`/`seed.pointIndices`
direkt — Tabellenpunktzahl, "Seed ID"-Farb-SF (erneutes `applySeed()`) und
`ccPlane`-Ausdehnung (`createPlaneEntity()` unverändert) spiegeln automatisch die
gewachsene Region. Dateien (neu): `RegionGrower.h/.cpp`. Geändert: `SeededPlaneDialog.h/.cpp`,
`SeededPlanePlugin.h/.cpp`, beide `CMakeLists.txt`. Commit `d427deac`.

**Cleanup:** Totes `#include <ReferenceCloud.h>` in `SeededPlanePlugin.cpp` entfernt
(Rest aus dem ursprünglichen Milestone-2.5-Commit, nie referenziert). `QMainWindow`
bewusst behalten — beim Entfernen schlug der Build fehl (`getMainWindow()`-Rückgabewert
braucht die vollständige Typdefinition für die `QWidget*`-Konvertierung). Commit `8f2aba47`.

**Docs:** `projectPlan.md`/`AGENTS.md` final für T6/T6b/T7 aktualisiert (T6/T6b/T7 als
erledigt markiert mit "Validierung ausstehend"-Hinweis; neue Fakten-Abschnitte
"Seed-Entfernen-Fakten" und "Region-Growing-Fakten"). Commit `1f1f9cdb`.

### Validiert

**Nichts davon wurde in qCC manuell getestet** — nur Build-Grün nach jedem Task
(explizit erlaubt/vorgesehen durch die Batch-Arbeitsregel). Siehe Checkliste unten.

### Kombinierte manuelle Prüf-Checkliste (nächste Session/Mensch)

Build & Install gemäß `AGENTS.md`-Recipe, dann in qCC:

**Tuning:**
1. Hover-Vorschau bei 30 ms erneut auf großer Wolke prüfen — sollte flüssig sein
   (Ausgangspunkt der Änderung war Nutzer-Feedback, aber nie mit dem finalen 30-ms-Wert
   gegengetestet in Kombination mit T6/T7-Änderungen).

**T6 (Seed löschen):**
2. Mehrere Seeds capturen, einen in der Tabelle auswählen, "Remove Seed" klicken — Zeile,
   Marker und (nach "Run Fit") die zugehörige `ccPlane` verschwinden; andere Seeds/Ebenen
   bleiben unberührt.
3. Zwei überlappende Seeds capturen (Farbfeld überlappt), den **älteren** löschen — die
   Farbe im Überlappungsbereich muss weiterhin die des **verbleibenden** Seeds zeigen
   (Kernfall für den SF-Rebuild).
4. Ohne Tabellenauswahl: "Remove Seed" ist deaktiviert.
5. Letzten verbliebenen Seed mit Ergebnis-Ebene löschen — der "SeededPlane Results"-Knoten
   verschwindet komplett (nicht nur die Ebene), da er leer würde.
6. Seed-IDs nach dem Löschen prüfen: neu erfasste Seeds bekommen weiterhin aufsteigende,
   nie wiederverwendete IDs.

**T6b (Keep Results):**
7. Nach "Run Fit" auf "Keep Results" klicken — Knoten heißt jetzt
   "SeededPlane Results (kept #1)". Danach "Clear Seeds" und neu capturen + fitten —
   der gekeepte Knoten bleibt unangetastet im Baum, ein neuer "SeededPlane Results"-Knoten
   entsteht separat.
8. "Keep Results" zweimal nacheinander (nach jeweils neuem Fit) — Nummerierung zählt hoch
   (`#1`, `#2`, ...).
9. Ohne vorhandene Ergebnisse ist "Keep Results" deaktiviert.

**T7 (Region Growing) — wichtigster Test:**
10. Auf einer einzelnen flachen Fläche einen Seed capturen, "Region growing" angehakt
    lassen, "Run Fit" klicken — Konsolen-Log zeigt "region growing X -> Y points"; Tabelle
    zeigt die höhere (gewachsene) Punktzahl; SF-Farbe und `ccPlane`-Ausdehnung sind
    entsprechend größer als der ursprüngliche Seed-Radius.
11. **Kernfall:** Seed auf einer Wand nahe einer zweiten, parallelen Wand (Abstand kleiner
    als das Doppelte des Seed-Radius) capturen und fitten — die gewachsene Ebene darf
    **nicht** auf die Rückwand überspringen; sie muss sauber auf der vorderen Wand bleiben.
    Falls doch: Distanzschwelle im Dialog manuell verkleinern und erneut testen (Auto-Default
    könnte für diesen Fall zu großzügig sein).
12. "Region growing"-Häkchen entfernen, "Run Fit" erneut klicken — Verhalten muss exakt
    dem alten Single-Shot-Fit entsprechen (keine Vergrößerung, Punktzahl bleibt wie beim
    Capture).
13. Max-Punkte auf einen kleinen Wert setzen (z. B. 50) — Wachstum muss dort hart stoppen.
14. Distanzschwelle manuell auf einen konkreten Wert setzen, erneut fitten — der Wert darf
    **nicht** durch den Auto-Default überschrieben werden (nur bei Feldwert 0/"Auto" greift
    die Automatik).

**Regressionschecks (stichprobenartig, T0–T5):**
15. Klick-Capture, "Run Fit For All Seeds", "Clear Seeds" funktionieren wie gewohnt.
16. Hover-Vorschau (Kugel folgt Cursor, verschwindet bei Drag/leerem Raum) unverändert.
17. "Show markers"-Toggle schaltet weiterhin alle Marker sichtbar/unsichtbar.
18. Dwell-Analyse (Stillstand → Punktanzahl/RMS/Eigenwertverhältnis) erscheint weiterhin.

### Befunde

- `ccHObject::addChild()`s Default-Flag `DP_PARENT_OF_OTHER` sorgt dafür, dass
  `removeFromDB(kind, true)` einzelne, gezielt getrackte Kinder tatsächlich löscht — kein
  Bedarf, den Elternknoten anzufassen. Voraussetzung: eigenes Tracking nach Schlüssel
  (hier Seed-ID), da es keine eingebaute robuste "Kind nach ID finden"-Suche gibt.
- `PlaneFitter` war schon vor T7 vollständig CC-/Qt-frei — keine Core/Shell-Trennung nötig.
- `ccOctree : public QObject, public CCCoreLib::DgmOctree` erlaubt `RegionGrower`, komplett
  CC-frei zu bleiben: Aufrufer übergeben `ccOctree*` direkt als `DgmOctree*` (implizites
  Upcast). Punktzugriff über `octree->associatedCloud()->getPoint(index)` (Methode heißt
  `associatedCloud()`, nicht `getAssociatedCloud()`).
- `CCCoreLib::DgmOctree::NeighboursSet` ist ein `std::vector<PointDescriptor>` — direkt
  range-for-fähig.
- "Kein Wachstum mehr" als Abbruchkriterium fällt ohne Sonderfall-Code aus einer leerlaufenden
  FIFO-Front heraus.
- `ccPolyline::setForeground()` (aus T4b) war für `RegionGrower`/T7 nicht relevant — kein
  neues Vorschau-3D-Objekt in diesem Task.

### Offen

- **Alle 18 Checklistenpunkte oben** — komplett unvalidiert, höchste Priorität für die
  nächste Session.
- Auto-Default für die Distanzschwelle (`max(2×initiales RMS, 1e-6)`) ist ungetestet an
  einer echten Zwei-Wände-Szene — evtl. zu großzügig, siehe Checkpunkt 11.
- Warnschwellen aus T5 (`kDwellRmsWarningFactor`, `kDwellEigenRatioWarningThreshold`)
  weiterhin ungetunt.
- Kein Nachbarschaftspunkte-Highlighting (T5, als optional zurückgestellt).
- `SeededPlanePlugin.cpp`-TODO-Kommentare (Pinsel-Selektion, Seed-Editing außer Löschen)
  weiterhin offen, Zeilenangabe in `AGENTS.md` nicht mehr exakt gepflegt (hat sich durch
  T6/T7 verschoben).

### Nächster Schritt

1. **Sofort:** Kombinierte Checkliste oben komplett durchgehen (Build + qCC), besonders
   Punkt 11 (Zwei-Wände-Kernfall) und Punkt 3 (SF-Rebuild bei Überlappung) — das sind die
   beiden Punkte mit dem höchsten Risiko für stille Fehler.
2. Falls Checkliste durchläuft: nächster Roadmap-Punkt ist (noch offen in `projectPlan.md`
   "Später"-Abschnitt) SurfaceModel/Batch-Auswertung oder Pinsel-Selektion — noch nicht als
   konkreter Task spezifiziert, vorher neu planen.
3. Falls Punkt 11 fehlschlägt: Distanzschwelle-Heuristik in `RegionGrower`/Dialog-Default
   überarbeiten, bevor an weiteren Features gearbeitet wird — das ist das fachliche
   Kernversprechen von T7.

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
