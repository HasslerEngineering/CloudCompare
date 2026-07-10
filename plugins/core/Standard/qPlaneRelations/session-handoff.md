> **FROZEN (2026-07-10)** — weiterentwickelt als `qSemiAutoRecon`, siehe
> `plugins/core/Standard/qSemiAutoRecon/docs/session-handoff.md`. Stand M1: der `qPlaneRelations`-
> CODE ist noch unveraendert aktiv (Migration erst M2); die offene R12/R13-P1-P4-Abnahme unten
> bleibt gueltig und wird weiterhin gegen DIESES Plugin gefahren, nicht gegen `qSemiAutoRecon`.
> Diese Datei bleibt unveraendert als Referenz stehen.

# Session-Handoff: qPlaneRelations (kompakt)

Original-Log: `session-handoff_part1.md`. Dieses Dokument ist die verdichtete Arbeitsfassung
fuer neue Agenten. Repo-Regeln stehen in `AGENTS.md`; fachliche Wahrheit/Backlog in
`projectPlan.md`.

## Aktueller Stand

R11 komplett (R11f/R11g/R11h/R11i/R11j/R11k/R11l/R11m) und **R12a/R12b/R12c** weiterhin
umgesetzt; neu dazugekommen sind **R14-diag**, **R14-diag2** und jetzt **R15**. Stand dieser
Session (2026-07-07):
`qPlaneRelations` Release-Target gebaut, Engine-Tests `qPlaneRelationsTests.exe`
**53/53 gruen**, `cmake --install` erfolgreich. In derselben Session musste vor
Build/Test/Install zusaetzlich `Env:PATH` im aufrufenden Prozess entfernt werden
(`Path`+`PATH`-Kollision, sonst MSBuild `MSB6001`). Manuelle qCC-Abnahme fuer
**R15/B27** ist jetzt vorrangig; die offene R12-P1-P5-Liste bleibt darunter
weiterhin relevant.

### R14-diag / R14-diag2: absturzfeste Trace-Instrumentierung + Delete-Audits fuer B27

Umgesetzt:
- marker-gesteuerter Crash-Trace `qPlaneRelations_trace.log` (Append, Zeitstempel mit
  Millisekunden, `flush` + `_commit` nach jeder Zeile) ueber `qPlaneRelations_trace.ON` im
  selben Verzeichnis wie `CloudCompare.exe`; Fallback fuer die **Logdatei** nach `%TEMP%`, falls
  neben der EXE nicht geschrieben werden kann.
- feingranulare Trace-Punkte im Klick-3-/`performCloseCorner()`-Pfad: Eintritt, Alive-Guards,
  `computeThreePlaneCorner()` inkl. Determinante und abgeschaetzter Konditionszahl,
  Constraint-/Expand-Status je Flaeche, Trim-Status je verkettetem Trim, Facet-Erzeugung,
  Kanten-Erzeugung, Kantenpflege-Schleife, Supersede/Delete, Undo-Push, `refreshResultsView()`,
  Austritt.
- grobere Parallel-Instrumentierung in `performTrim()` (Eintritt, Trim-/Constraint-Status,
  Kantenpflege Eintritt/Austritt, Austritt), falls derselbe Defektpfad dort ebenfalls steckt.
- Diagnose-Guards in den iterativen Schleifen von `maintainAffectedEdges()`,
  `expandConvexPolygonToPoint()` / `applyTrimConstraints()` sowie dem internen
  `clipPolygon2D()`; ein Guard-Treffer schreibt `GUARD TRIPPED: ...` in den Trace und bricht die
  laufende Operation kontrolliert mit Statusmeldung ab statt weiterzuhangen.
- R14-diag2 zusaetzlich: Delete-Zweig-Subtraces in `supersedeSource()` und der
  R11m-Kantenloeschung, Restore-Subtraces in `restoreDeletedFacet()` /
  `restoreDeletedEdge()`, Klick-3-Klassifikation `isTrimFacet yes/no` je Input sowie
  Dialog-Open-Inventar aller vorhandenen Results-Roots (Anzahl + UIDs).

**B27-Repro jetzt deterministisch (synthetische Minimalszene):**
`Frisches Projekt -> Wuerfel aus Primitive Factory -> nachsamplen -> Seed-Ebenen auf den Flaechen erzeugen -> Close Corner an Ecke A (drei Original-Ebenen, "Trim all" an) -> Close Corner an Ecke B, die EINES der eben erzeugten Trim-Facets wiederverwendet -> Crash.`

**Trace-/Crash-Befundstand:**
- Hidden-Zweig-Supersedes laufen vollstaendig durch; auch gemischte Laeufe mit zwei Hidden-
  Zweigen sind ok.
- Der Crash liegt exakt am **ERSTEN Delete-Zweig-Supersede** (Input = plugin-eigenes
  Trim-Facet). Die Geometrie ist dabei unauffaellig; im Wuerfel-Repro `det=-1`, `cond=1`.
- Trace beweist den dangling-pointer-Zustand direkt: `purgeEntityFromTrackedState()` deckte die
  Close-Corner-Gesten-Slots **nicht** ab (`cornerAnchorsStillRefer=yes` im alten R14-diag2-
  Trace), und Selektion-/Highlight-Bereinigung existierten im Delete-Zweig nicht
  (`NO-CLEANUP-PATH`).
- Entfernungs-API selbst ist korrekt (`removeFromDB(autoDelete=true)`, Tree-Modell informiert;
  V80 entlastet). Der Crash lag damit **nicht** im Entfernen selbst, sondern im UAF-Fenster
  danach.
- Der letzte deterministische Trace-Befund vor R15: Crashfenster zwischen `Supersede/Delete:
  exit` des **zweiten** Delete-Zweigs und dem `entry` des **dritten** Supersede-Zweigs.
- Fehlerklasse ist damit dieselbe Familie wie B20, aber hier die Dereferenzierung **im selben
  Klick-3-Durchlauf**. Das erklaert auch die damals bestandene R11-P4-Abnahme: Use-after-free
  auf noch warmem Speicher manifestiert nicht zuverlaessig.
- Ereignisanzeige aus frueheren Laeufen: `0xC0000005` in `QCC_DB_LIB.dll` bzw.
  `CloudCompare.exe`, zusaetzlich expliziter Hinweis auf moegliche Heap-Beschaedigung.
  Fehlerklasse daher aktuell: **Use-after-free / Double-Delete / stale GUI-model pointer**,
  Manifestation teils sofort, teils verzoegert (z. B. erst beim Rotieren).
- Zusatzbeobachtung (V81): In allen Crash-Faellen war das zu loeschende Facet eines der drei
  **soeben gepickten** Entities. CC-Selektion/Pick-Zustand und der aktive Dialog-
  Gestenzustand/Highlight sind daher Top-Verdaechtige.
- Historischer Hinweis: Das Szenario entspricht P4 der frueheren R11f-R11i-Abnahme, die damals
  bestand. Entweder spaetere Regression (am ehesten R11m/R12-Zeitfenster) oder damals schon
  stille Korruption mit gluecklicher Nicht-Manifestation.

**Abnahmeergebnis P1-P5 (R11j/R11k/R11m/R11l-Runde): VOLLSTAENDIG BESTANDEN.** Alle Pruefpunkte
positiv, insbesondere das Rundlauf-Szenario (P1) konvergiert wie erwartet. R11 ist damit
vollstaendig abgeschlossen.

### R12: Pick Pair entfernt, Dialog neu gruppiert, Encoding abgesichert

Design-Entscheidungen (Johannes, nach der R11-Abnahme):
1. **Pick Pair entfaellt ersatzlos** (Button + Gestenmodus) -- Pick & Trim und Close Corner
   decken den Nutzen ab.
2. **Space-Shortcut entfaellt ERSATZLOS**, kein Rebind -- bei zwei gleichwertigen Modi (Pick &
   Trim, Close Corner) ist ein einzelner Toggle mehrdeutig.
3. **Ergebnistabelle einklappbar, Default eingeklappt**; Compute Relations/Update Corners/
   Parameter bleiben sichtbar.
4. **Trim-Checkboxen fest bei den Buttons** (kein separater Bereich).
5. **Stippling-Optik bleibt** (kein Opaque-facets-Umbau jetzt); "Opaque facets" bleibt Backlog,
   Wiedervorlage-Trigger: DXF-Export oder Kunden-Screenshots verlangen es.

Umgesetzt, je ein Commit:
- **R12a** (`6c4f2901`): Pick Pair (Button, Gestenmodus, `InteractiveGesture::PickPair`) und das
  Space-`QShortcut` vollstaendig entfernt. Code-Nachweis (V42) vorab: `createOrUpdatePairEdge()`,
  die Source=interactive-Metadatenlogik und der "Interactive"-Unterordner werden auch von
  Pick & Trim/Close Corner genutzt und blieben unangetastet; excludePairs (Compute Relations)
  funktioniert unveraendert weiter. AGENTS.md ergaenzt (R9i-Fakt: Muster bleibt gueltig, kein
  Space-Binding mehr in qPlaneRelations).
- **R12b** (`68332483`): Dialog in vier `QGroupBox`-Bereiche gegliedert (Interactive/Display/
  History/Automatic); Ergebnistabelle hinter einem "Results"-Toggle-Button (SeededPlaneDialog::
  setDetailsExpanded()-Muster 1:1 uebernommen), Default eingeklappt. Parameter-Spinboxen auf
  90px Maximalbreite begrenzt. Reine Layout-Umsortierung, keine Verhaltensaenderung.
- **R12c** (`c28fb095`): Ursachenrecherche (V44) ergab, dass aktuell KEIN Statuszeilen-Literal
  Umlaute enthaelt (einzige deutsche Zeile war bereits per ASCII-Notbehelf "Entitaeten"
  geschrieben) -- auf Rueckfrage bestaetigt Johannes, dass es sich um eine praeventive Sorge
  handelt (deutschsprachige Arbeitsumgebung), nicht einen konkret beobachteten Bug. Fix:
  `/utf-8` fuer MSVC, beschraenkt auf das qPlaneRelations-Target (`src/CMakeLists.txt`, kein
  repo-weiter Eingriff); die "Entitaeten"-Stelle testweise auf "Entitäten" zurueckgesetzt.
  Neue `logToConsole()`-Hilfsmethode: jede handlungsrelevante Statusmeldung geht jetzt
  zusaetzlich mit "[qPlaneRelations] "-Praefix ins CC-Konsolen-Log; rein informative
  Zustandsanzeigen (Modus gestartet/beendet, Klick-Fuehrung waehrend laufender Geste) bleiben
  aussen vor.
- **R12b-Ergaenzung/B26** (`80b74e5e`): vor der R12b-Abnahme nachgetragen -- Statuszeile darf
  die Dialogbreite nie treiben. `m_statusLabel` bekommt horizontale SizePolicy `Ignored`, Text
  wird bei Ueberlaenge per `QFontMetrics::elidedText()` (`ElideMiddle`) auf die aktuelle
  Label-Breite gekuerzt, volle Meldung als Tooltip; `resizeEvent()` elidiert bei jeder
  Dialoggroessenaenderung neu. Zusammen mit dem R12c-Konsolen-Log geht keine Information
  verloren.

**Abnahmeergebnis P1-P6 (R11f-R11i-Runde, vorherige Runde):** P1, P4, P5, P6 **bestanden**. P2
und P3 mit Befund (siehe unten) -- daraus R11j/R11k/R11m/R11l geschnitten, alle vier jetzt
implementiert, je ein Commit:
- **R11j** (`330c2c9b`): `RelationEngine::applyTrimConstraints()` -- normale Trims (Pick & Trim)
  respektieren jetzt fruehere Trim-Constraints auch im Verlaengern-Zweig; atomarer Abbruch bei
  Vollblockade, Kontaktsegment aus Nach-Clip-Geometrie.
- **R11k** (`9bc85325`): Close Corner ueberstimmt verletzte fruehere Trims statt abzubrechen
  (Design revidiert); `ExpandStatus::CornerBehindPriorTrim` entfaellt, Statuszeile + Konsolen-Log,
  ueberstimmte Constraints aus dem neuen Facet-Chain gestrichen.
- **R11m** (`6b559c3c`): `createOrUpdatePairEdge()` unioniert nicht mehr mit Alt-Endpunkten;
  neuer Pflege-Schritt `maintainAffectedEdges()` nach jedem Trim/Close Corner aktualisiert/loescht
  Kanten anderer Paare, deren Flaeche sich seither geaendert hat.
- **R11l** (`43d5555f`): `stopInteractiveMode()` restauriert Hide-point-clouds nicht mehr bei
  jedem Werkzeug-/Modenwechsel -- nur noch `onDialogClosingWhileActive()` (Dialog-Schliessen) und
  die Checkbox selbst steuern den Zustand.

## Neue Befunde aus der P1-P6-Abnahme

- **B24:** "Hide point clouds" wird beim Wechsel des Werkzeugs/Modus (Pick & Trim <-> Close
  Corner) bzw. bei Gesten-Reset zurueckgesetzt, statt nur beim Schliessen des Plugin-Dialogs.
  Erwartet waere: Zustand bleibt bis Dialog-Schliessen bestehen. -> Fix-Task **R11l**.
- **B25:** Kanten schrumpfen nie mit. Altkanten reichen ueber die Grenzen laengst getrimmter
  Facets hinaus, weil die R11e-Kanten-Vereinigungslogik nur wachstums-only ist (Hard-Clamp
  existiert bisher nur im Corner-Pfad, R11i). -> Fix-Task **R11m**.
- **B27:** Close Corner stuerzt ungefaehr um den dritten Klick ab. Beobachteter Ablauf:
  kurzes Einfrieren (~1 s), dann Prozessabsturz. Nach dem Absturz waren Gesten-Marker und Linie
  noch sichtbar; daraus folgt: Crash **vor** `refreshResultsView()`, also im Klick-3-
  Rechenpfad (`handleCloseCornerPick()` -> `performCloseCorner()`). Repro jetzt
  deterministisch (siehe R14-diag2 oben); Crash exakt am ersten Delete-Zweig-Supersede eines
  wiederverwendeten Trim-Facets. R15 fixiert jetzt genau diese Halter-Bereinigung; die
  Trace-Instrumentierung bleibt fuer die Abnahme aktivierbar.
- **B29:** "Originalflaechen erneut pickbar" ist **kein Bug**. Ursache war ein zwischenzeitlich
  ausgefuehrtes Undo; damit waren die Originale korrekt wieder im Spiel. Befund geschlossen.
- **B28:** doppelter SeededPlane-Results-Root nach Projekt-Laden bleibt offen, ist von B27
  unabhaengig und in der SeededPlane-Doku separat weiterzufuehren (kein Fix hier).

**Einordnung P2 (kein Implementierungsfehler, Spec-Luecke):** R11i hat nur die Corner-Expansion
gegen fruehere Trim-Constraints abgesichert. Der Verlaengern-Zweig eines *normalen* Trims
(`trimConvexPolygon()` im Pick-&-Trim-Pfad, nicht Close Corner) blieb constraint-blind und kann
ueber fruehere echte Trims hinauswachsen. -> Fix-Task **R11j**.

**Einordnung P3 (Implementierung wie spezifiziert, Design bewusst revidiert):** Die urspruengliche
Regel "fruehere Trims sind Zusagen, Close Corner bricht atomar ab, wenn der Eckpunkt dahinter
liegt" (R11i, B21) wird ersetzt durch: "Close Corner ueberstimmt explizit verletzte fruehere
Trims" (bewusste Nutzerentscheidung) -> Fix-Task **R11k**.

## Vorherige Abnahme (bestanden, R11f-R11i-Runde -- Referenz)

1. **P1 R11f/B20 -- BESTANDEN:** Pick & Trim starten, ersten Anker setzen, `Trim both` mehrfach
   umschalten, zweiten Klick setzen. Erwartet: korrekter Trim mit dem zuletzt gesetzten Flag,
   kein Absturz. Auch Close Corner mit `Trim all` nach Klick 1 und nach Klick 2 getestet.
2. **P2 R11i/B21 -- BEFUND, s. B21-Rest oben:** Eine Flaeche zuerst an einer unbeteiligten Ebene
   trimmen, danach eine Ecke schliessen, an der diese Flaeche beteiligt ist. Erwartet war: kein
   Zurueckwachsen ueber den alten Schnitt. Tatsaechlich: der Verlaengern-Zweig normaler Trims
   ignoriert fruehere Constraints -> behoben in R11j.
3. **P3 R11i/B21 -- BEFUND, Design revidiert:** Ecke schliessen, deren Eckpunkt hinter einem
   frueheren Trim auf der verworfenen Seite liegt. Bisheriges Verhalten (atomarer Abbruch) durch
   R11k ersetzt (Ueberstimmen mit Statusmeldung).
4. **P4 R11h/B23 -- BESTANDEN:** Trim -> Close Corner mit Wiederverwendung derselben Flaeche ->
   Pick-Pair-Kante, dann komplette Undo-Kette rueckwaerts. Keine Wiederganger oder Duplikate im
   DB-Tree, exakter Vorzustand. Redo mehrfach per Ctrl+Y/Button getestet; Trim -> Undo -> Redo ->
   Undo stimmte nach jedem Schritt exakt. Neue Aktion nach Undo leerte den Redo-Stack.
5. **P5 R11g/B22 -- BESTANDEN:** Dieselbe Flaeche 5x nacheinander getrimmt. Genau ein
   ` (trimmed)`-Suffix im Namen, keine Suffix-Stapel.
6. **P6 Regression -- BESTANDEN:** Close-Corner-Standardfall mit `Trim all` an, Dachsparren-Fall
   mit `Trim all` aus, Pick Pair, beide Hide-Checkboxen, Space-Toggle, ESC-Leiter.

## Wichtigste offene Abnahme (R12a/R12b/R12c -- NEU, diese Runde)

Vorher alle laufenden `CloudCompare.exe`-Instanzen schliessen und sicherstellen, dass die
installierte Version R12a+R12b+R12c enthaelt.

1. **P1 (R12b, wichtigster Punkt):** Dialog oeffnen -> schmales Panel, Tabelle eingeklappt; Tabelle
   aus-/einklappen -> Dialog waechst/schrumpft korrekt; alle vier Gruppen (Interactive/Display/
   History/Automatic) klar erkennbar; Spinboxen schmal.
   **5. Statuszeile (B26):** Die Statuszeile darf die Dialogbreite NIEMALS treiben. Pruefpunkt:
   Trim mit absichtlich lang benannter Flaeche (Name >100 Zeichen) durchfuehren -> Dialogbreite
   bleibt konstant, Statuszeile elidiert (ElideMiddle), Tooltip auf der Statuszeile zeigt die
   volle Meldung, dieselbe volle Meldung erscheint zusaetzlich im CC-Konsolen-Log (R12c).
2. **P2 (R12a):** Kein Pick-Pair-Button; Space hat KEINE Wirkung mehr (weder im Dialog noch in der
   3D-Ansicht); Pick & Trim und Close Corner starten/arbeiten wie bisher; ESC-Leiter unveraendert
   (Stage 1 Geste, Stage 2 Modus).
3. **P3 (R12a):** Compute Relations nach mehreren interaktiven Trims -> keine Duplikat-Kanten fuer
   interaktiv abgedeckte Paare (excludePairs intakt).
4. **P4 (R12c):** Statusmeldungen mit Umlauten (falls vorhanden, z. B. Entitaeten-Zeile oder
   Namen mit Umlauten) korrekt in Statuszeile UND Konsolen-Log ("[qPlaneRelations]"-Praefix); ein
   absichtlich provozierter No-Op (z. B. vollstaendig blockierter Trim) erscheint im Log.
5. **P5 (Regression):** Standard-Raumecke, Dachsparren-Fall, Rundlauf-Szenario (Konvergenz!),
   Undo/Redo-Kette, beide Hide-Checkboxen inkl. Werkzeugwechsel (B24-Fix darf nicht regressieren).

## Vorherige Abnahme (bestanden, R11j/R11k/R11m/R11l-Runde -- Referenz)

1. **P1 (KRITISCHSTER PUNKT, R11j) -- BESTANDEN:** Rundlauf-Szenario -- Close Corner OHNE
   `Trim all` auf die Referenzflaeche, danach reihum normale Trims. Kein Zurueckwachsen, die
   Sequenz konvergiert.
2. **P2 (R11k) -- BESTANDEN:** Getrimmtes Facet erneut trimmen, dann Close Corner mit diesem
   Facet -> Facet waechst zur Ecke zu, Statuszeile UND CC-Konsolen-Log meldeten ueberstimmte
   Trims.
3. **P3 (R11m) -- BESTANDEN:** Nach mehreren Trims enden alle Kanten an den aktuellen
   Facet-Grenzen; ein vollstaendig verschwundener Kontakt liess die Kante aus dem Tree
   verschwinden (nicht nur versteckt).
4. **P4 (R11l) -- BESTANDEN:** "Hide point clouds" aktiviert, Pick & Trim <-> Close Corner
   gewechselt, Gesten per ESC abgebrochen, Trims ausgefuehrt -> Wolken blieben durchgehend
   ausgeblendet; erst Dialog-Schliessen stellte sie wieder her.
5. **P5 (Regression) -- BESTANDEN:** komplette Undo/Redo-Kette inkl. Kanten-Schrumpfung/-Loeschung,
   Standard-Raumecke, Dachsparren-Fall, Space-Toggle, ESC-Leiter -- alles exakt.

## Implementierter Funktionsumfang

- **RelationEngine:** Auto-Kanten, Eckpunkte, Kantenverlaengerung, Abschattungs-Gate,
  `trimConvexPolygon()`, `expandConvexPolygonToPoint()`, `applyTrimConstraints()`.
- **Pick & Trim:** Klick 1 = Zielflaeche, Klick 2 = Schneidflaeche, `Trim both` optional,
  atomarer Abbruch bei Nicht-Success, Kontaktkante wird erzeugt/aktualisiert. Einziges
  Zwei-Klick-Gestenmodus seit R12a (Pick Pair entfernt); ESC erst Geste dann Modus, kein
  Space-Shortcut mehr.
- **Close Corner:** Drei Flaechen picken, optional `Trim all`; verkettete Trims werden bis zum
  gemeinsamen Eckpunkt expandiert, Constraints aus frueheren Trims begrenzen die Expansion
  (verletzte Constraints werden seit R11k ueberstimmt statt abgebrochen).
- **Undo/Redo:** Ctrl+Z und Ctrl+Y/Button, snapshot-basiert, kein Recompute. UID-Rewrites halten
  aeltere Undo-/Redo-Eintraege nach wiederhergestellten Objekten konsistent.
- **Sichtbarkeit:** `Hide point clouds` traversiert den DB-Baum und ueberspringt RelationResults,
  uebersteht seit R11l Werkzeug-/Modenwechsel (nur Checkbox/Dialog-Schliessen setzen zurueck).
  `Hide planes` wirkt auch auf `ccFacet`-Kompositkinder. Restore respektiert Superseded-Status.
- **Dialog (R12b):** vier `QGroupBox`-Bereiche (Interactive/Display/History/Automatic),
  Ergebnistabelle einklappbar (Default eingeklappt, SeededPlaneDialog-Muster).
- **Konsolen-Log (R12c):** jede handlungsrelevante Statusmeldung zusaetzlich ueber
  `logToConsole()` mit "[qPlaneRelations] "-Praefix im CC-Konsolenfenster.

## Zentrale Invarianten

- Results-Roots sind nach gemeinsamem Vorfahren der aktuellen Quellen gescoped. Ein Lauf ersetzt
  nur den passenden Root, nicht fremde Szenen/Wolken.
- Kanten enthalten Source-Namen und Source-UniqueIDs. Aufloesung erfolgt ueber UniqueIDs plus
  Supersession-Redirects, nicht ueber Anzeigenamen.
- Plugin-eigene Zwischen-Facets duerfen bei Supersession geloescht werden; Originalquellen
  bleiben nicht-destruktiv erhalten und werden ausgeblendet.
- Getrimmte Facets tragen Provenienz (`TrimSourceChain`) und Trim-Constraints
  (`PlaneRelations.TrimConstraints`). Beim Wiederherstellen Metadaten wortwoertlich
  mitsichern, keine Feld-fuer-Feld-Kopie, sonst gehen neue Felder verloren.
- `ccFacet` ist ein Komposit: sichtbare Geometrie liegt in Kontur/Polygon-Mesh-Kindern.
  Sichtbarkeit, Highlight und Display-Zuweisung muessen diese Kinder mitbehandeln.
- Facet-Picks koennen als Mesh-Kind eintreffen; Pick-Handling muss zum Facet-Vorfahren
  aufsteigen.
- `createOrUpdatePairEdge()` ersetzt/aktualisiert Kanten entlang der Lineage statt Duplikate
  anzulegen. Bei Close Corner dient der Eckpunkt als harte Klammer gegen falsches Ueberwachsen.
- Neue interaktive Aktionen nach Undo muessen den Redo-Stack leeren. Redo selbst darf nicht ueber
  `pushUndoEntry()` gehen, sonst wuerde der restliche Redo-Stack geloescht.
- ` (trimmed)` darf am Facet-Namen maximal einmal trailing stehen.

## Kurzhistorie der letzten Befunde/Fixes

- **R14-diag / R14-diag2 / B27 (2026-07-07):** absturzfeste Dateitraces fuer den
  Close-Corner-Klick-3-Pfad und `performTrim()` eingebaut, plus Diagnose-Guards in
  Kantenpflege-/Constraint-Schleifen. Aktivierung: Marker-Datei `qPlaneRelations_trace.ON`
  neben `CloudCompare-install/CloudCompare/CloudCompare.exe` anlegen; Log landet bevorzugt
  daneben als `qPlaneRelations_trace.log`, faellt bei Schreibproblemen auf
  `%TEMP%\\qPlaneRelations_trace.log` zurueck. Neu in diag2: Delete-/Restore-Subtraces,
  Klick-3-Trim-Facet-Kennzeichnung und Dialog-Open-Results-Root-Inventar. Keine
  Geometrie-/Fix-Aenderung ausser Guard-Abbruch im Ausnahmefall.
- **R15 / B27 (2026-07-07):** Delete-Fix auf drei Schichten: `purgeEntityFromTrackedState()`
  bereinigt jetzt Selection/Highlight/Gestenhalter vor jeder Plugin-Loeschung; aktive
  Close-Corner-Slots speichern nur noch UIDs; Pick-&-Trim/Close-Corner beenden die Geste
  **vor** dem Rechen-/Supersede-Block, sodass im Delete-/Undo-/Kantenpflege-Pfad konstruktiv
  keine Gesten-Rohzeiger mehr existieren. Die R14-Trace-Zeilen bleiben marker-gesteuert drin.
- **R12c:** Umlaut-Vorsorge -- kein aktuelles Literal betroffen, aber `/utf-8` (MSVC, nur
  qPlaneRelations-Target) + `logToConsole()`-Vervollstaendigung als praeventiver Fix.
- **R12b:** Dialog neu gruppiert (vier QGroupBox), Ergebnistabelle einklappbar (Default
  eingeklappt), reine Layout-Umsortierung.
- **R12a:** Pick Pair + Space-Shortcut ersatzlos entfernt (Design-Entscheidung: Pick & Trim/
  Close Corner decken den Nutzen ab).
- **B24/R11l:** Hide-point-clouds wurde bei jedem Werkzeug-/Modenwechsel zurueckgesetzt statt nur
  beim Dialog-Schliessen. Fix: `restoreObstructingClouds()`/Checkbox-Reset aus
  `stopInteractiveMode()` entfernt (das ist der gemeinsame Pfad fuer Moduswechsel UND
  Modus-Ende); Dialog-Schliessen hat ihre eigene, unveraenderte Restore-Logik.
- **B25/R11m:** Kanten schrumpften nie, weil `createOrUpdatePairEdge()` neue Kontaktsegmente mit
  den ALTEN Endpunkten unionierte. Fix: Union entfernt, neuer Pflege-Schritt
  `maintainAffectedEdges()` nach jedem Trim/Close Corner aktualisiert/loescht auch Kanten anderer
  Paare anhand aktueller Geometrie (`RelationEngine::computePairRelation()`, strikt/gegatet).
- **P3-Design/R11k:** Close Corner brach urspruenglich (R11i) atomar ab, wenn der Eckpunkt hinter
  einem frueheren Trim lag. Design revidiert: ueberstimmt jetzt explizit (Statuszeile + Konsolen-
  Log), streicht den ueberstimmten Constraint aus dem neuen Facet-Chain.
- **P2/R11j:** Der Verlaengern-Zweig normaler Trims (`trimConvexPolygon()`, Pick & Trim) war
  constraint-blind und konnte ueber fruehere echte Trims hinauswachsen. Fix:
  `RelationEngine::applyTrimConstraints()`, in `performTrim()` je Seite gegen die eigenen
  Constraints (ausser der aktuellen Schnittebene) geclippt.
- **B20/R11f:** Absturz nach Checkbox-Toggle waehrend Geste. Es gibt keinen Toggle-Handler;
  defensiver Fix prueft alte Anker mit `isEntityAlive()` vor Dereferenzierung.
- **B21/R11i:** Close Corner konnte ueber fruehere Trims hinauswachsen oder Kanten falsch
  verlaengern. Fix: Trim-Constraints, Constraint-Gate/-Clip, harte Eckpunkt-Klammer fuer Kanten.
- **B23/R11h:** Undo liess wiederhergestellte Generationen mit neuen UIDs im Baum zurueck.
  Fix: Original-UID in Snapshots, `rewriteUidEverywhere()`, Redo-Stack aus Snapshots.
- **B22/R11g:** Facet-Namen stapelten ` (trimmed)`. Fix: trailing Suffixe strippen und genau
  einmal neu anhaengen.
- **R11c/d/e:** Close Corner erweitert Flaechen bis zum Eckpunkt; Provenienzketten wurden
  geflattet; Kanten werden anhand von Lineage aktualisiert statt dupliziert.
- **R10d-g/h:** Facet-Mesh-Fallback, Display-Propagation, Facet-Ancestor-Picking,
  Komposit-Sichtbarkeit/Highlight und Supersession-Hide-Fix.
- **R9/R10 Basis:** Scope-getrennter Results-Root, Update Corners, Hide-Checkboxen, Pick & Trim
  (Pick Pair und der Space-Shortcut aus dieser Basis wurden in R12a wieder entfernt).

## Bekannte Stolperstellen

- Ohne echte qCC-Interaktion bleiben die UI-/DB-Tree-Pfade nur per Codeanalyse abgesichert.
  Engine-Tests decken qCC_db-/Picking-/Undo-Baumlogik nicht vollstaendig ab.
- Bei install fehlgeschlagen zuerst laufende `CloudCompare.exe` suchen; die DLL war mehrfach
  durch offene Instanzen gesperrt.
- In dieser Session war ein zusaetzlicher Build-/Install-Stolperstein die lokale Windows-
  Umgebung: gleichzeitige `Path`- und `PATH`-Variablen liessen MSBuild mit `MSB6001` scheitern.
  Workaround fuer agentische Builds: vor `cmake --build` / Tests / Install `Env:PATH` im
  aufrufenden Prozess entfernen.
- Keine blinde Reparatur an `trimConvexPolygon()`/Adapter-Winding: fruehere Hypothesen dazu
  wurden durch Tests/Experimente widerlegt; B12 war Supersession-Sichtbarkeit.
- `ccPickingHub` ist der Plugin-Weg fuer Picking; direkter `startPicking()`-Zugriff ist
  `protected`.
- `ccPointCloud`-Farbe braucht `setColor()` plus `showColors(true)`; Polyline-TempColor ist
  separat und funktioniert direkt.

## R13-Kickoff (2026-07-07 Folgesession): V50-Bestandsaufnahme DXF-Export

**Ergebnis: NICHT stoppen — Direktanbindung an `dxflib`, nicht an `DxfFilter::saveToFile()`.**

V50a — `qCC_io`-Filter (`libs/qCC_io/src/DxfFilter.cpp`) untersucht: schreibt `ccPolyline` als
DXF-POLYLINE (Flag Bit 8 = 3D, falls `!is2DMode()`), `ccMesh` als 3DFACE, `ccPointCloud` als
POINT — alles mit echten 3D-Vertices, kein 2D-Downgrade. ABER: Layer werden PRO ENTITY
automatisch vergeben (`POLYLINE_001`, `POLYLINE_002`, ... `saveToFile()` ca. Zeile 864-918),
nicht aus dem Objektnamen abgeleitet — expliziter TODO-Kommentar im Code: "would be better to
use the polyline name!". Kategorie-Layer (EDGES/CORNERS/OUTLINES) sind damit über den
gemeinsamen Filter-Entry-Point NICHT erreichbar, ohne `libs/qCC_io` zu aendern (verboten,
Regel 7).

V50b — Aufrufbarkeit aus einem Plugin: **Praezedenzfall gefunden**, `qSRA`-Plugin
(`plugins/core/Standard/qSRA/src/dxfProfilesExporter.cpp`) nutzt NICHT den `DxfFilter`, sondern
bindet die vendorte `dxflib` (`libs/qCC_io/extern/dxflib`, eigenes CMake-Target) direkt ein
(`#include <dl_dxf.h>`, `DL_Dxf`, `DL_Attributes`) und baut Header/Tables/Layer/Entities
selbst — inklusive frei waehlbarer, kategorie-basierter Layer (`PROFILE_LAYER`,
`LEGEND_LAYER`, `VERT_PROFILE_LAYER_%1` etc., `dxfProfilesExporter.cpp:41-44`). `dxflib` ist ein
regulaeres CMake-Target mit `target_compile_definitions( dxflib PUBLIC CC_DXF_SUPPORT )`
(`libs/qCC_io/extern/dxflib/CMakeLists.txt:20`) — ein Plugin muss es nur selbst linken, um
`CC_DXF_SUPPORT` und die dxflib-Header zu bekommen (kein Eingriff in `libs/qCC_io` noetig).

V50c — Global-Shift: `DxfFilter::saveToFile()` schreibt durchgehend ueber
`entity->toGlobal3d(P)` (z. B. Polylinien-Vertices, Mesh-Vertices, Punktwolken-Punkte) —
also immer echte Weltkoordinaten, nie die lokal geshifteten. Dasselbe Muster wird fuer den
eigenen Writer uebernommen.

**Entscheidung:** R13 bindet `dxflib` direkt in `qPlaneRelations` ein (analog `qSRA`,
CMake-Link + `#ifdef CC_DXF_SUPPORT`-Guard) statt den gemeinsamen `DxfFilter` aufzurufen. Damit
sind ECHTE Kategorie-Layer erreichbar (besser als der im Auftrag vorgesehene Fallback
"eindeutige Namenspraefixe"), Global-Shift-Korrektheit wird 1:1 vom bestehenden Filter-Muster
uebernommen, und `libs/qCC_io` bleibt unangetastet (Regel 7).

### R13: Umsetzung (2026-07-07 Folgesession, direkt nach V50)

**Implementiert, Build+Tests gruen, Installation erfolgreich. Manuelle qCC-Abnahme P1-P4 offen
(siehe unten).**

Neue Dateien (CC-frei/testbar getrennt von qCC_db-/dxflib-Anbindung, gleiches Muster wie
`RelationEngine`):
- `include/DxfCsvBuilder.h` + `src/DxfCsvBuilder.cpp`: CC-/Qt-freier CSV-Builder
  (`buildFacetCsv(const std::vector<PlanarSurface>&)`), Teil von `qPlaneRelationsTests.exe`.
  Eine Zeile je Facet: Name (RFC-4180-quoted), Stuetzpunkt (= erster Randpunkt), Normale,
  [a,b,c,d] -- `d` wird GEGEN DEN EXPORTIERTEN STUETZPUNKT NEU BERECHNET, nicht aus dem
  Aufrufer-`PlanarSurface::d` uebernommen (das koennte aus einem anderen Koordinatenrahmen
  stammen, V50c) --, PointCount, dann alle Randpunkte in Umlaufreihenfolge.
- `include/DxfExporter.h` + `src/DxfExporter.cpp`: dxflib-Anbindung (`#ifdef CC_DXF_SUPPORT`,
  analog `qSRA/src/dxfProfilesExporter.cpp`), NICHT Teil der CC-freien Testsuite. Layer nur fuer
  tatsaechlich genutzte Kategorien angelegt: `EDGES` (offene 3D-Polylinien), `CORNERS`
  (POINT-Entities), `OUTLINES` (geschlossene 3D-Polylinien, ein Facet-Rand je Polylinie).
  Boilerplate (Header/Tables/Blocks/Objects/EOF) 1:1 aus `DxfFilter.cpp` uebernommen (bewaehrtes
  Muster, kein Neuerfinden).
- Neue Dialog-Gruppe "Export" (R12b-Stil, fuenfte `QGroupBox`): Checkboxen "Include facet
  outlines" (Default an) und "Export CSV companion" (Default an), Button "Export DXF...".
  Getter `includeFacetOutlines()`/`exportCsvCompanion()`, Signal `exportDxfRequested()` --
  gleiches Muster wie `trimBothSides()`/`trimAllSurfaces()`.
- `qPlaneRelations::onExportDxfRequested()`: gleiches Scoping wie `onUpdateCornersRequested()`
  (aktuelle Selektion -> gemeinsamer Vorfahre -> dessen Results-Root fuer Kanten/Ecken).
  Facet-Konturen werden NICHT aus dem Results-Root, sondern aus der GESAMTEN Selektion via
  `PlanarEntityAdapter::collect()` gesammelt (Facets liegen als Geschwister ihrer Quelle, nicht
  unter dem Root) und auf `entity->isVisible()` gefiltert (Superseded ist durch `collect()`
  bereits ausgeschlossen). Alle Koordinaten (Kanten, Ecken, Facet-Konturen) werden ueber
  `toGlobal3d()` auf dem jeweiligen `ccPolyline`/`ccPointCloud` in echte Weltkoordinaten
  umgerechnet (V50c-Muster) -- NICHT die bereits im DB-Baum liegenden, ggf. lokal geshifteten
  `PlanarSurface`-Randpunkte aus `PlanarEntityAdapter` direkt wiederverwendet. Öffnet
  `QFileDialog::getSaveFileName()` selbst; schreibt DXF ueber `DxfExporter::WriteDxf()`,
  CSV-Companion (falls angehakt und Facets vorhanden) als `<dxf-basisname>.csv` daneben;
  Statuszeile + Konsolen-Log (R12c-Muster) melden Anzahl Kanten/Ecken/Konturen + Zieldateien.
- CMake: `dxflib` wird PLAIN (nicht PRIVATE/PUBLIC) gelinkt -- `AddPlugin()` linkt
  `qPlaneRelations` bereits mit der Plain-Signatur (`CCCoreLib`/`CCPluginAPI`/`CCPluginStub`,
  `plugins/cmake/Plugins.cmake`), CMake verbietet das Mischen von Plain- und Keyword-Signatur
  auf demselben Target -- erster Build-Anlauf schlug genau daran fehl, Fix: `target_link_libraries(
  qPlaneRelations dxflib )` ohne PRIVATE-Keyword. Guard analog `qSRA`, falls
  `OPTION_USE_DXF_LIB` aus ist (Warning, `DxfExporter::IsSupported()==false`, sauberer
  Statuszeilen-Abbruch statt Absturz).
- Tests: neue `tests/test_dxf_csv_builder.cpp` (5 Faelle: Header-Zeile, leere Liste,
  Degenerierte Facets uebersprungen, CSV-Quoting + d-Neuberechnung, PointCount/Randpunkte).
  `qPlaneRelationsTests.exe` **58/58 gruen** (53 vorher + 5 neu; die im Auftrag genannte Zahl
  "50/50" war bereits vor dieser Session veraltet, siehe Abschnitt oben -- 53 war der Stand vor
  R13).

Build/Install-Nachweis dieser Session: `cmake -S . -B CloudCompare-build` (Rekonfigurieren fuer
die neuen Quelldateien) -> `cmake --build ... --target qPlaneRelations` gruen im ersten Anlauf
nach dem CMake-Fix -> `cmake --build ... --target qPlaneRelationsTests` gruen,
`qPlaneRelationsTests.exe` 58/58 -> `cmake --build ... --parallel` (voller Release-Build) gruen
-> laufende `CloudCompare.exe`-Instanz vor Install geschlossen (AGENTS.md-Vorgabe) ->
`cmake --install ... --config Release` erfolgreich, `qPlaneRelations.dll` frisch im
Install-Verzeichnis nachgewiesen.

**Offene manuelle qCC-Abnahme P1-P4 (siehe unten, "Naechste Arbeit").**

## 2026-07-06 — Backlog-Triage (Johannes) + Merge-Vision

Reine Doku-Session (kein Code): Johannes hat das Backlog gemeinsam mit dem SeededPlane-Backlog
triagiert und eine Merge-Vision festgelegt. Kurzfassung, Details in `projectPlan.md` (Backlog +
neuer Abschnitt "Ausblick: Plugin-Fusion"):

- CAD-/DXF-Export: neu auf HOECHSTE PRIORITAET, wird Task **R13** (spezifiziert, Kickoff liegt
  bei Johannes). Ziel SolidWorks-Importierbarkeit ueber DXF-3D-Drahtmodell + CSV-Companion.
- RelationGraph-Persistenz/inkrementelle Updates: aus dem Backlog GESTRICHEN (Workflow ist
  interaktiv, Persistenz ohne praktischen Mehrwert; war nie sitzungsuebergreifendes Undo).
- Treppenerkennung: GEPARKT.
- Makro-UIX (Filter, Tabelle-zu-3D, Slider/Live, CSV-Export): GESTRICHEN. CSV-Teilaspekt geht
  in R13 bzw. den geplanten Evaluation-Reiter auf.
- Hover-Highlight waehrend Move-Phase: bleibt NICE TO HAVE.
- Gummiband-Strichelung: GESTRICHEN, ersetzt durch neuen NICE-TO-HAVE-Punkt "Persistente
  Visualisierung der ersten Auswahl beim Close Corner" (niedrige Prioritaet).
- Opaque-facets-Option: bleibt NICE TO HAVE, neuer Wiedervorlage-Trigger (DXF-Export-
  Nachbearbeitung oder Kunden-Screenshots).
- CGAL-Buildpfad: bleibt GEPARKT, Trigger praezisiert (T22-Konturtreue bzw. Oeffnungs-Handling).
- Neu: Abschnitt "Ausblick: Plugin-Fusion" — beide Plugins werden zu einem Plugin
  "Semi-Automatic Surface Reconstruction" (Arbeitstitel qSemiAutoRecon) mit drei Reitern
  (Seeded Planes / Trim & Relations / Evaluation) fusioniert, `qPlaneRelations` wird Reiter 2.
  Identischer Abschnitt steht auch in der SeededPlane-Doku (Repo-Root).

Abgleich mit evtl. vorher gelaufenen R13-Kickoffs: R13 war vor dieser Session noch nicht
eingetragen (Volltextsuche in `projectPlan.md`, `session-handoff.md`, `projectPlan_part1.md`,
`session-handoff_part1.md` zeigte keine bestehende R13-Spezifikation) — der obige Eintrag ist
Neueintrag, kein Duplikat.

## Offene manuelle Abnahme R13 (DXF-/CSV-Export) -- NEU, vorrangig vor der R15-Liste unten

Vorher: installierte qCC-Instanz mit dem R13-Stand starten (frisch installiert diese Session).

1. **P1 (KRITISCHSTER PUNKT):** Standard-Raumecke (drei Waende + Boden o. ae., Compute Relations
   gelaufen) exportieren (Export-Gruppe -> "Export DXF...", beide Checkboxen an) -> DXF-Datei in
   SolidWorks importieren (3D-Skizze). Erwartet: drei Kanten + Eckpunkt + Konturen vorhanden auf
   den Layern EDGES/CORNERS/OUTLINES; ein bekanntes Mass in SolidWorks nachmessen -- muss
   mm-genau mit der CC-Messung uebereinstimmen.
2. **P2:** Szene mit echtem Global Shift (TLS-/grosse-UTM-Koordinaten) exportieren -> Koordinaten
   in der DXF sind ECHTE Weltkoordinaten, kein sichtbarer Shift-Offset (V50c-Anspruch).
3. **P3:** CSV-Companion (gleicher Dateiname, `.csv`) oeffnen -> Ebenenparameter plausibel
   (Normale normiert, Stuetzpunkt liegt sichtbar auf der Ebene, D passt zu Normale*Stuetzpunkt),
   Konturpunkte vollstaendig und in sinnvoller Umlaufreihenfolge.
4. **P4:** Szene mit superseded Zwischenstaenden (mehrfach getrimmt) exportieren -> nur die
   AKTUELLE, sichtbare Geometrie landet in DXF/CSV, keine ausgeblendeten Zwischen-Facets.

Bei Befund: Minimalrepro + betroffene Stelle (DxfExporter.cpp/DxfCsvBuilder.cpp/
qPlaneRelations.cpp::onExportDxfRequested()) im Handoff festhalten, kleinen R13a/R13b-Fix
schneiden -- nicht den R13-Eintrag oben umschreiben.

## Naechste Arbeit nach Johannes' Rueckmeldung

1. **R15 zuerst manuell abnehmen:**
   1. **P1 (kritischster Punkt):** Wuerfel-Rezept exakt wie dokumentiert, mehrfach
      (mind. 5 Durchlaeufe, alle acht Ecken ueber zwei Sessions): Ecke A schliessen -> Ecke B
      mit Wiederverwendung von Trim-Facets schliessen -> kein Crash, kein Freeze. Mit
      aktivem Trace muessen die Delete-Zeilen `selectionCleanup/highlightCleanup/slotsCleared`
      passend zeigen; fuer den echten B27-Fall ist `slotsCleared=yes`/`highlightCleanup=yes`
      der Zielbeleg.
   2. **P2:** Das urspruengliche Scandaten-Szenario (zwei getrimmte + eine ungetrimmte
      Flaeche, beide Trim-all-Varianten) -> kein Crash; danach Ansicht ausgiebig rotieren
      (verzoegerter Crash-Pfad) -> stabil.
   3. **P3 Regression:** volle Undo/Redo-Kette ueber einen Close-Corner-Lauf mit
      Delete-Zweig -> korrekte Wiederherstellung, keine Wiederganger.
   4. **P4 Regression:** Pick & Trim mit Trim-Facet als Ziel, B20-Szenario (Checkbox-Toggle
      waehrend Geste), ESC-Leiter, Werkzeugwechsel mit Hide-Checkboxen.
2. Wenn R15 gruen ist: Handoff fortschreiben und erst dann die offene R12-P1-P5-Liste
   weiter abarbeiten oder den naechsten Backlog-Punkt schneiden.

## R14-diag2 Audits (Code-Beweise, KEIN Fix)

1. **V80 - Entfernungs-API / Modellbenachrichtigung:** Der Delete-Zweig in
   `supersedeSource()` entfernt plugin-eigene Trim-Facets ueber
   `m_app->removeFromDB(source, true)` (`src/qPlaneRelations.cpp`, `supersedeSource()`).
   `MainWindow::removeFromDB()` delegiert das an `m_ccRoot->removeElement(obj)` und
   `ccDBRoot::removeElement()` kapselt die Entfernung modellsauber in
   `beginRemoveRows()` / `parent->removeChild()` / `endRemoveRows()` (`qCC/mainwindow.cpp`,
   `qCC/db_tree/ccDBRoot.cpp`). Dasselbe Muster nutzt auch die R11m-Kantenloeschung.
   Fazit: kein plugin-seitiges "delete am Modell vorbei". Referenzabweichung: andere Plugins
   nutzen teils ebenfalls `removeFromDB()` (modellsauber) oder bei bewusstem Umhaengen
   `removeFromDB(obj, false)`/temporaires Aushaengen (`qCompass`, `MainWindow::
   removeObjectTemporarilyFromDBTree()`).
2. **V81 - Rohe-Zeiger-Lebensdauer zur Loeschzeit:** `purgeEntityFromTrackedState()` raeumt
   nur `m_hiddenPlanesPreviousVisibility`, `m_hiddenCloudsPreviousVisibility` und defensiv
   `m_anchorEntity`/`m_hasAnchor` auf (`src/qPlaneRelations.cpp`, `purgeEntityFromTrackedState()`;
   Header-Kommentar in `include/qPlaneRelations.h` jetzt korrigiert). Es raeumt **nicht**
   `m_cornerAnchors`, **nicht** CC-Selektion und **nicht** Highlight-/Dialogzustand. Im
   Close-Corner-Klick-3-Pfad werden die drei `CornerAnchor`s nach den Alive-Guards in lokale
   Kopien uebernommen, `performCloseCorner()` ausgefuehrt und **erst danach**
   `cancelCurrentGesture()` aufgerufen (`handleCloseCornerPick()`). Damit bleiben beim
   Delete-Zweig mindestens die lokale `third`/`first`/`second`-Kopie und die Mitgliedsliste
   `m_cornerAnchors` auf das soeben geloeschte Facet zeigend. `cancelCurrentGesture()` wuerde
   spaeter ueber genau diese Zeiger `clearPlanarHighlight(anchor.entity)` laufen. Das ist
   aktuell der staerkste UAF-Kandidat. Zusatz: `source->isSelected()` ist im Delete-Zweig
   moeglich, aber ein explizites `setSelectedInDB(..., false)` vor dem Loeschen existiert nicht.
3. **V81 - Highlight-/Relations-/Undo-/Provenienzhalter:** `setPlanarHighlight()` speichert
   keine eigene Persistenzstruktur; es faerbt nur die aktuell von
   `collectVisibilityRelevantNodes()` gefundenen Knoten (`src/qPlaneRelations.cpp`).
   Relations-Tabelle enthaelt nur Wertdaten, keine Objektzeiger. Redirect-/Provenienzdaten
   liegen als UIDs/Metadaten vor (`TrimSourceChain`, `SourceA/BUniqueID`, etc.), nicht als rohe
   Zeiger. Undo/Redo-Snapshots speichern ebenfalls UIDs, Geometrie und Metadaten, keine
   Live-Zeiger. Verdachtsschwerpunkt bleibt daher der aktive Gesten-/Selektionskontext, nicht
   Provenienz oder Undo.
4. **V82 - UID-Persistenz ueber .bin:** `ccObject::toFile()` serialisiert die aktuelle
   UniqueID explizit. `ccObject::fromFile()` liest die gespeicherte UID und mappt sie in
   `oldToNewIDMap` auf die bereits beim Objektkonstruktor neu vergebene Runtime-UID
   (`libs/qCC_db/src/ccObject.cpp`). `setUniqueID()` hebt den globalen Generator bei Bedarf auf
   das Maximum an (`libs/qCC_db/include/ccObject.h`). Konsequenz: qPlaneRelations-Metadaten, die
   rohe UIDs serialisieren (`TrimSourceChain`, `TrimConstraints` indirekt nicht, aber
   `TrimSourceUniqueID`, `SourceA/BUniqueID`, `supersededSourceUids` in Snapshots) ueberleben
   einen .bin-Roundtrip **nicht** als direkte Runtime-Zeiger; sie brauchen nach dem Laden immer
   die jeweilige old->new-Aufloesung oder werden als historische Provenienz lesbar, aber nicht
   direkt dereferenzierbar. Das ist fuer Upstream-/Persistenzarbeit und auch B28 relevant, aber
   vom akuten B27-Crashpfad entkoppelt.
5. **V84 - exakter UAF-Fundort im Code:** Zwischen `supersedeSource(second, ...)` und
   `supersedeSource(third, ...)` dereferenzierte `performCloseCorner()` den gerade eventuell
   geloeschten Rohzeiger **sofort wieder** -- zuerst in den nachgelagerten Trace-Zeilen
   (`second.entity->getUniqueID()`, `hasMetaData(...)` im alten R14-diag2-Stand), danach
   potentiell erneut in `findCommonAncestor({ first.entity, second.entity, third.entity })`.
   Der Fundort liegt damit im Aufruferblock selbst, nicht in Redirect-/Provenienz-Maps
   (diese sind UID-basiert) und nicht primaer im Tree-Modell.

## Aktuelles Hypothesen-Ranking fuer B27 (nur dokumentiert, NICHT gefixt)

1. **Durch R15 adressiert:** Use-after-free ueber aktiven Gestenzustand / unmittelbare
   Nach-Deref im `performCloseCorner()`-Aufruferblock.
2. **Durch R15 mitadressiert:** stale Selection-/Highlight-Zustand fuer das geloeschte,
   zuvor gepickte Facet.
3. **Restrisiko nur falls P1/P2 weiter scheitern:** Folgeeffekt in R11m-Kantenpflege oder einem
   spaeteren Tree-/Refresh-Pfad trotz bereinigter Halter.
