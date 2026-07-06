# Session-Handoff: qPlaneRelations

Regeln: siehe `AGENTS.md` im Repo-Root (gilt repo-weit) und `projectPlan.md` in diesem
Ordner (fachliche Wahrheit für dieses Plugin). Jede Arbeitssession hängt hier einen
Eintrag an: Erledigt / Automatisch validiert / Befunde / Offen / Nächster Schritt.
Befunde-Abschnitte sind das wichtigste Signal für die Planungsebene.

---

## Eintrag 2026-07-06 — Abnahmeergebnis R11c/R11d/R11e (Johannes) + Befunde B20-B23, Kickoff R11f/R11g/R11h/R11i

### Abnahmeergebnis R11c/R11d/R11e-Prüfliste (Johannes)
P1, P2, P3, P5, P6 bestanden. P4 (Undo-Kette) mit Befund -- siehe B23.

### Vier neue Befunde

**B20 (Absturz, kritisch):** Pick & Trim, erste Fläche gepickt, dann "Trim both"-Checkbox
umgeschaltet, dann zweite Fläche gepickt → CloudCompare stürzt ab. Siehe R11f unten.

**B21 (Geometrie):** Close Corner erzeugt gelegentlich überflüssige Linien/Kanten;
Kanten-/Flächen-Verlängerung wächst gelegentlich in die Gegenrichtung und fügt Fläche in
Bereichen hinzu, die zuvor bereits weggetrimmt waren. Siehe R11i unten.

**B22 (Namen):** Facet-Namen akkumulieren "(trimmed)"-Suffixe (Screenshot: bis zu 9×) --
gewünscht: maximal EIN "(trimmed)". Siehe R11g unten.

**B23 (aus P4):** Nach Undo wachsen im DB-Tree Elemente desselben Seed-Ursprungs an --
getrimmte Flächen scheinen weiterzuexistieren. Zusätzlich gewünscht: Redo (Ctrl+Y). Siehe
R11h unten.

### Nächster Schritt
R11f → R11i → R11h → R11g gemäß Kickoff-Prompt, je ein Commit, Reihenfolge verbindlich.

---

## Eintrag 2026-07-06 — Einzeltask-Session: R11f (Absturz bei Checkbox-Toggle waehrend Geste, B20)

### V32 (Code-Nachweis)
Erschöpfende Suche (`grep -rn "trimBothCheck\|trimAllCheck"`) bestätigt: **weder
`m_trimBothCheck` noch `m_trimAllCheck` haben eine `toggled`-Signalverbindung** --
`PlaneRelationsDialog.cpp` erzeugt beide Checkboxen, setzt den Default-Zustand, das war's.
Beide werden ausschließlich on-demand beim Gesten-Abschluss gelesen
(`trimBothSides()`/`trimAllSurfaces()`, aufgerufen in `onItemPicked()`/
`handleCloseCornerPick()`), nie zwischengespeichert. **Die Hypothese "Toggle-Handler räumt
Gesten-Zustand ab" ist damit widerlegt** -- es gibt schlicht keinen Handler, der das könnte.

Das Umschalten selbst ist also bereits by construction sicher (Umsetzungspunkt 1 der Spec
war strukturell schon erfüllt, jetzt zusätzlich per Kommentar an der Konstruktionsstelle
dokumentiert, damit das nicht erneut angezweifelt wird).

**Der tatsächliche Absturz-Mechanismus bleibt ohne Live-Repro (Debugger/Stacktrace) nicht
abschließend lokalisierbar** -- plausibelste Hypothese: der Fokuswechsel zur Dialog-Checkbox
und zurück zur 3D-Ansicht ist der eigentliche Auslöser (nicht der Toggle-Wert selbst), der
irgendeinen Zustand invalidiert, den `m_anchorEntity` danach als Raw-Pointer voraussetzt.
`purgeEntityFromTrackedState()` (R10h/V26) nullt `m_anchorEntity` bislang ausschließlich bei
Entfernungen, die das PLUGIN SELBST auslöst (Undo, `supersedeSource()`,
`createOrUpdatePairEdge()`) -- jeder andere Pfad, der den Anker-Entity aus dem Baum entfernt
(inkl. denkbarer, heute nicht bekannter Fälle), hinterließe einen dangling Pointer, der beim
nächsten Klick-2-Dereferenzieren crasht. Nicht weiter spekuliert (Spec-Vorgabe: Code-Pfad
lückenlos belegen statt raten) -- stattdessen die in Umsetzungspunkt 2 verlangte defensive
Absicherung umgesetzt, die GENAU diese Klasse von Bug abfängt, unabhängig vom exakten Trigger.

### Umsetzung
Neuer Helper `qPlaneRelations::isEntityAlive(ccHObject*) const` (V28-Muster:
`m_app->dbRootObject()->find(uid) == entity`) -- an jeder Stelle aufgerufen, die einen ÄLTEREN
(nicht den soeben gepickten) Anker dereferenziert: `onItemPicked()`s Klick-2-Pfad (vor dem
ersten `m_anchorEntity->...`-Zugriff) und `handleCloseCornerPick()`s Klick-3-Auflösung (für
`first.entity`/`second.entity`, `third.entity` ist der soeben gepickte, immer gültig). Bei
ungültigem Anker: `cancelCurrentGesture()` + Statusmeldung, kein Absturz.

### Erledigt
- **R11f:** `isEntityAlive()`, Guards in `onItemPicked()`/`handleCloseCornerPick()`,
  dokumentierender Kommentar an den Checkbox-Konstruktionsstellen. Build grün, 48/48
  Engine-Tests grün (Engine unberührt).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 48/48 grün (unverändert).

### Nicht automatisch validiert
- Manuelle qCC-Validierung von R11f steht aus -- siehe die kombinierte P1-P6-Prüfliste am
  Ende der R11f/R11g/R11h/R11i-Session (folgt nach R11i/R11h/R11g).

### Nächster Schritt
R11i (Geometrie: Expansion respektiert frühere Trims, B21).

---

## Eintrag 2026-07-06 — Einzeltask-Session: R11i (Expansion respektiert frühere Trims, B21)

### V33 (Engine-Test, B21-Reproduktion, `RelationEngine_ExpandConvexPolygonToPoint_V33_CornerBehindPriorTrim_Refused`)
Fläche A wird ZUERST an einer vierten, unbeteiligten Ebene D echt gekreuzt getrimmt (behält die
Hälfte WEG vom künftigen Eckpunkt), DANN läuft die normale Close-Corner-Kette (Trim gegen B, C)
und `expandConvexPolygonToPoint()` Richtung Eckpunkt. Ohne Constraint-Wissen expandiert die
Funktion erfolgreich und erreicht den Eckpunkt -- der aber exakt auf der von D VERWORFENEN Seite
liegt (B21 reproduziert: "Fläche in Bereichen hinzugefügt, die zuvor bereits weggetrimmt waren").
Mit dem D-Constraint übergeben: `ExpandStatus::CornerBehindPriorTrim`, kein Ergebnis.

### V34 (Kanten-Seite, Zahlenbeispiel)
`createOrUpdatePairEdge()`s ursprüngliche (R11e-)Segment-Vereinigung nahm einfach `unionSegmentOnLine()`
über {Altkante-Endpunkte, neue Kontaktpunkte, Eckpunkt P}. Konkretes Bruchszenario: Altkante
liegt bei Parameter t=[-5,2] auf der Paar-Linie (Rest eines früheren, weiter entfernten
Kontakts); der aktuelle Trim liefert nur Kontakte bei t=[0,1]; P sitzt bei t=1 (dem "oberen"
Ende). Die naive Vereinigung {-5,-... ,2,1,0} ergibt t=[-5,2] -- die Kante reicht 3 Einheiten
über P HINAUS in die falsche Richtung (t=2 statt bei P=1 zu enden), exakt B21s
Kanten-Symptom ("Kanten-Verlängerung wächst gelegentlich in die Gegenrichtung"). Behoben: P ist
jetzt ein HARTER Klammer-Endpunkt (`hardClampPoint`-Parameter) -- das "obere" Ende wird bei
max(1, 2)=2 nur dann erweitert, wenn 2 auf DERSELBEN Seite wie P liegt (hier: ja, 2>1, konsistent);
das Gegenbeispiel (Altkante bei t=[-5,-3], vollständig JENSEITS von P auf der falschen Seite)
wird jetzt gar nicht mehr angefasst (Statushinweis, Kante bleibt unverändert) statt sie
stillschweigend zu kürzen.

### Umsetzung
1. `TrimConstraint`/`ExpandStatus`/`ExpandToPointResult` (RelationEngine.h, Datei-Scope wie
   `TrimResult`/`TrimStatus`). `expandConvexPolygonToPoint()` gated zuerst `point` gegen jeden
   Constraint (`CornerBehindPriorTrim` bei Verstoß), clippt danach die expandierte Hülle
   zusätzlich gegen jeden Constraint (Sutherland-Hodgman, neuer `clipPolygon2D()`-Helper,
   R10a-Muster aus `trimConvexPolygon()`s Crossing-Zweig extrahiert -- dieser selbst bleibt
   unangetastet, R9a-Präzedenzfall).
2. `PlaneRelations.TrimConstraints`-Metadaten (Kette, analog `TrimSourceChain`):
   `createTrimmedFacetEntity()` schreibt `constraints(sourceEntity) + appliedConstraints`;
   `PlanarEntityAdapter::readTrimConstraints()` liest sie (Alt-Facets ohne Feld: leere Liste).
3. `performTrim()`/`performCloseCorner()` bauen die Constraints aus der jeweiligen
   Schnittebene + Behalten-Punkt (`makeConstraint()`); Close Corner prüft `ExpandStatus` je
   Fläche und bricht atomar mit Statusmeldung ab, bevor irgendein Facet erzeugt wird.
4. `createOrUpdatePairEdge()` erhält optionalen `hardClampPoint`-Parameter (nur von
   `performCloseCorner()` gesetzt, `nullptr` bei `performTrim()` -- unverändertes R11e-Verhalten
   dort); Klammer-Logik gemäß V34.

### Erledigt
- **R11i:** `TrimConstraint`/`ExpandStatus`/`ExpandToPointResult`, `clipPolygon2D()`,
  Constraint-Gate+Clip in `expandConvexPolygonToPoint()`; `PlaneRelations.TrimConstraints`
  (Schreiber `createTrimmedFacetEntity()`, Leser `PlanarEntityAdapter::readTrimConstraints()`);
  `makeConstraint()`; Wiring in `performTrim()`/`performCloseCorner()`; `hardClampPoint` in
  `createOrUpdatePairEdge()`. Build grün, 50/50 Engine-Tests grün (2 neu: V33 + Negativ-Test
  "bereits erfüllter Constraint ändert nichts").

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 50/50 grün (48 Bestand + 2 neu).

### Nicht automatisch validiert
- Manuelle qCC-Validierung von R11i (und der Kanten-Klammer-Logik) steht aus -- siehe
  kombinierte P1-P6-Prüfliste am Ende dieser Session (folgt nach R11h/R11g).

### Nächster Schritt
R11h (Undo-Rückstände B23 + Redo).

---

## Eintrag 2026-07-06 — Session-Ende nach R11f/R11i (Kontextbudget), R11h/R11g offen

R11f und R11i sind committet, build-/testgrün (50/50), manuelle qCC-Validierung für beide
noch offen (siehe Prüflisten in den jeweiligen Einträgen oben). **R11h (Undo-Rückstände B23 +
Redo) und R11g (Namens-Suffix B22) sind gemäß Kickoff-Vorgabe abtrennbar und wurden in dieser
Session NICHT begonnen** -- R11h insbesondere (V35-Untersuchung + Fix + vollständiger
Redo-Stack mit Schnappschüssen/UID-Nachzug) ist ein eigenständig substantieller Task, der ein
frisches Kontextbudget verdient, statt am Ende dieser Session überstürzt (und damit
fehleranfällig) umgesetzt zu werden.

### Wiedereinstiegspunkt für die nächste Session
1. **R11h** gemäß Kickoff-Prompt oben: V35 zuerst (P4-Szenario aus der R11c/d/e-Abnahme
   reproduzieren -- Corner/Trim-Folge, dann Undo-Kette -- und exakt protokollieren, welche
   Objekte übrig bleiben/sich vermehren und aus welchem Code-Pfad). Verdächtige Stellen, noch
   nicht geprüft: `restoreDeletedFacet()`/`restoreDeletedEdge()` (R11d/R11e) erzeugen neue UIDs
   -- prüfen, ob spätere Undo-Einträge im selben Stack noch auf die ALTEN UIDs zeigen und daher
   beim eigenen Abruf ins Leere laufen (Symptom: "übrig bleiben" statt "verschwinden"); ebenso
   `supersededSourceUids`-Restore (setzt Sichtbarkeit unconditional auf `true`, ohne zu prüfen,
   ob inzwischen eine NEUERE Generation existiert, die diese Quelle bereits wieder ersetzt hat).
2. Dann Redo (zweiter Stack, Schnappschuss-basiert, kein Recompute) gemäß Spec.
3. **R11g** danach (klein, unabhängig): Basisnamen-Normalisierung in
   `createTrimmedFacetEntity()` -- Zeile mit `sourceEntity->getName() + " (trimmed)"` durch
   Suffix-Strip+Re-Append ersetzen.
4. Abschließend: kombinierte P1-P6-Prüfliste (siehe Kickoff-Prompt) für R11f/R11g/R11h/R11i
   zusammen an Johannes.

### Automatisch validiert (Gesamtstand dieser Session)
- `qPlaneRelations`-Release-Target grün gebaut (R11f, R11i einzeln).
- `qPlaneRelationsTests.exe`: 50/50 grün.
- `cmake --install` nach jedem Task ausgeführt (installierte Version enthält R11f+R11i).

---

## Eintrag 2026-07-06 — Einzeltask-Session (Fortsetzung): R11h (Undo-Rückstände B23 + Redo)

### V35 (Root-Cause, ohne Live-Repro -- Code-Analyse)
Konkretes Bruchszenario (LIFO-Undo-Reihenfolge ist der Kern des Problems): Trim erzeugt F1
(UID 100) aus Original A. Close Corner verwendet F1 als eine der drei Flächen -- da F1 ein
plugin-eigenes Trim-Facet ist, wird es GELÖSCHT (R11d `supersedeSource()`), F2 entsteht;
Close Corners eigener Undo-Eintrag bekommt `DeletedSourceSnapshot{originalUid wäre gewesen,
aber R11d/R11e speicherten diese UID bislang GAR NICHT}` -- Trims eigener Undo-Eintrag bleibt
unverändert mit `createdEntityUids = [100]`.

Undo-Reihenfolge ist LIFO: Close Corner wird ZUERST rückgängig gemacht (später erzeugt, zuerst
zurückgenommen), Trim DANACH. Close Corners Undo ruft `restoreDeletedFacet()` auf und erzeugt
F1' unter einer NEUEN UID (z. B. 300) -- unvermeidbar (dokumentiert seit R11d). **Trims EIGENER
Undo-Eintrag kennt aber immer noch nur die ALTE UID 100** -- wenn er als nächstes an der Reihe
ist, `dbRoot->find(100)` liefert `nullptr` (100 existiert nicht mehr), das Facet wird als
"already gone, skipped" gezählt -- **aber F1' (UID 300) existiert weiterhin im Baum und wird
NIE entfernt.** Das ist exakt B23: "Elemente desselben Seed-Ursprungs wachsen an" -- ein
Wiedergänger, den kein Undo-Schritt je bereinigt, weil die UID-Kette zwischen den beiden
Undo-Einträgen nie nachgezogen wurde.

### Umsetzung
1. `DeletedSourceSnapshot`/`UpdatedEdgeSnapshot` erhalten `originalUid` (UID vor dem Löschen)
   UND speichern jetzt volle, wörtliche Metadaten (`QVariantMap metadata`, via
   `ccObject::metaData()`) statt einzelner Felder -- Nebenbefund: die alte
   `DeletedSourceSnapshot::trimSourceChain`-Umsetzung verlor beim Wiederherstellen die in R11i
   neu hinzugekommenen `PlaneRelations.TrimConstraints`-Metadaten (Feld-für-Feld-Kopie kennt
   neue Felder nicht) -- durch die wörtliche Kopie jetzt automatisch behoben.
2. Neuer Helper `rewriteUidEverywhere(oldUid, newUid)`: nach jedem `restoreDeletedFacet()`/
   `restoreDeletedEdge()`-Aufruf (in `onUndoRequested()` UND `onRedoRequested()`) durchsucht er
   ALLE noch ausstehenden Einträge in `m_undoStack` UND `m_redoStack` und ersetzt jedes
   Vorkommen der alten UID -- schließt die V35-Lücke unabhängig davon, wie viele Generationen
   dazwischenliegen.
3. `buildFacetSnapshot()`/`buildEdgeSnapshot()`: aus den bisherigen Inline-Schnappschuss-Blöcken
   in `supersedeSource()`/`createOrUpdatePairEdge()` herausgezogene, wiederverwendbare Helper --
   werden jetzt auch von `onUndoRequested()` (Snapshot VOR dem Entfernen erzeugter Entities, für
   Redo) und `onRedoRequested()` (Snapshot VOR dem erneuten Löschen) genutzt.
4. Redo: zweiter Stack `m_redoStack` (`RedoEntry`, spiegelbildlich zu `UndoEntry`).
   `onUndoRequested()` baut WÄHREND des Rückgängigmachens einen `RedoEntry` (Schnappschüsse der
   entfernten Entities, UIDs der wiederhergestellten/erneut zu löschenden Entities, UIDs der
   wieder sichtbar gemachten Originale) und schiebt ihn auf `m_redoStack`. `onRedoRequested()`
   spielt daraus einen frischen `UndoEntry` zurück auf `m_undoStack` -- rein aus Schnappschüssen,
   keine Neuberechnung. `pushUndoEntry()` (neue Aktion) leert `m_redoStack`
   (Standard-Semantik); `onRedoRequested()` selbst pusht direkt auf `m_undoStack` (NICHT über
   `pushUndoEntry()`, das würde den Rest des Redo-Stacks fälschlich mitlöschen).
5. V36: `grep` nach `Key_Y` in `qCC`/`libs` -- keine Treffer, frei. Ctrl+Y-`QShortcut` nach
   R9i/R11a-Muster (`Qt::ApplicationShortcut`, dieselben Eingabe-Widget-Guards). Neuer
   "Redo (Ctrl+Y)"-Button neben "Undo (Ctrl+Z)".

### Erledigt
- **R11h:** `originalUid`-Felder, wörtliche Metadaten-Schnappschüsse, `rewriteUidEverywhere()`,
  `buildFacetSnapshot()`/`buildEdgeSnapshot()`, `RedoEntry`/`m_redoStack`/`onRedoRequested()`,
  Redo-Button + Ctrl+Y-Shortcut (Dialog). Build grün, 50/50 Engine-Tests grün (Engine
  unberührt -- reine qCC_db-/UI-Logik, kein automatisierter Test möglich, wie R9d/R10f/R11d/R11e).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 50/50 grün (unverändert).
- `cmake --install` erfolgreich (nach Schließen einer noch laufenden qCC-Instanz, die die DLL
  gesperrt hatte).

### Nicht automatisch validiert
- Komplette manuelle qCC-Validierung von R11h (insbesondere das V35-Bruchszenario und die
  Undo/Redo/Undo-Kette) steht aus -- siehe kombinierte P1-P6-Prüfliste (folgt nach R11g).

### Nächster Schritt
R11g (Namens-Suffix, B22) -- letzter offener Task dieser Kickoff-Reihe.

---

## Eintrag 2026-07-06 — Einzeltask-Session (Fortsetzung): R11g (Namens-Suffix max. 1x, B22)

### Umsetzung
Neuer Helper `stripTrimmedSuffix()` (Anonymous Namespace, `qPlaneRelations.cpp`): entfernt
wiederholt jedes trailing " (trimmed)"-Suffix. `createTrimmedFacetEntity()` ruft ihn auf dem
Quellnamen auf, BEVOR genau ein Suffix neu angehängt wird -- "Seed 1 Plane (trimmed)" bleibt
über beliebig viele Generationen "Seed 1 Plane (trimmed)" statt sich zu
"... (trimmed) (trimmed) (trimmed)..." aufzustapeln. Undo-/Redo-Schnappschüsse (R11h,
`DeletedSourceSnapshot`/`UpdatedEdgeSnapshot`) speichern den Namen weiterhin wörtlich wie
vorgefunden -- keine Migration von Alt-Namen mit Mehrfach-Suffix.

### Erledigt
- **R11g:** `stripTrimmedSuffix()` + Anwendung in `createTrimmedFacetEntity()`. Build grün,
  50/50 Engine-Tests grün (Engine unberührt).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 50/50 grün (unverändert).
- `cmake --install` erfolgreich.

### Nicht automatisch validiert
- Manuelle qCC-Validierung von R11g steht aus -- siehe Prüfliste P1-P6 unten (Punkt P5).

### Kombinierte manuelle qCC-Prüfliste für Johannes (R11f + R11g + R11h + R11i)

Vorher: alle laufenden `CloudCompare.exe`-Instanzen schließen (bereits für den Install dieser
Session nötig), dann `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
falls noch nicht geschehen (in dieser Session bereits ausgeführt).

**P1 (kritischster Punkt, R11f/B20):** Anker setzen (Pick & Trim), "Trim both" mehrfach
umschalten, dann zweiten Klick setzen → korrekter Trim mit dem ZULETZT eingestellten
Flag-Wert, kein Absturz. Mehrere Reihenfolgen probieren (Toggle vor/nach dem zweiten Klick),
auch bei Close Corner mit "Trim all" nach Klick 1 und nach Klick 2.

**P2 (R11i/B21):** Fläche an einer unbeteiligten Ebene trimmen, dann eine Ecke schließen, an
der diese Fläche beteiligt ist → kein Zurückwachsen über den alten Schnitt hinaus; Kanten
enden im Eckpunkt, keine überflüssigen/überlangen Linien.

**P3 (R11i/B21):** Ecke schließen, deren Eckpunkt hinter einem früheren Trim liegt (auf der
verworfenen Seite) → Statusmeldung, keine Szenenänderung (kein Facet/keine Kante entsteht).

**P4 (R11h/B23, wichtigster Undo-Punkt):** Das P4-Szenario der letzten Abnahme wiederholen
(Trim → Close Corner, die dieselbe Fläche wiederverwendet → Pick-Pair-Kante), dann komplette
Undo-Kette rückwärts → keine Wiedergänger/Duplikate im DB-Tree, exakter Vorzustand. Danach
Redo-Kette testen: Redo (Ctrl+Y oder Button) mehrfach → Aktionen kehren in der richtigen
Reihenfolge zurück; Trim → Undo → Redo → Undo: Endzustand nach jedem Schritt exakt korrekt.
Neue interaktive Aktion nach einem Undo → Redo-Button/Ctrl+Y wird wieder deaktiviert (Redo-Stack
geleert).

**P5 (R11g/B22):** Dieselbe Fläche 5× hintereinander (ver)trimmen → Name trägt genau EIN
"(trimmed)"-Suffix, ein Facet im Tree (keine Stapel, siehe auch R11d/B18-Nachweis).

**P6 (Regression):** Close-Corner-Standardfall (Raumecke, EIN Lauf, "Trim all" an →
geschlossene Ecke, drei Kanten, ein Eckpunkt), Dachsparren ("Trim all" aus), Pick Pair, beide
Hide-Checkboxen, Space-Toggle, ESC-Leiter (Stage 1: Geste abbrechen; Stage 2: Modus
verlassen).

### Nächster Schritt
1. **Johannes führt P1-P6 durch**, meldet Befunde zurück.
2. Bei Befunden: kleine Nachbesserungs-Tasks spezifizieren (R11j, R11k, ... je nach Umfang).

---

## Eintrag 2026-07-06 — Batch-Session: R11c/R11d/R11e (B17/B18/B19)

### V30 (Engine-Test, B17-Reproduktion, siehe `RelationEngine_CloseCorner_ObliquePlanes_ChainedTrimAloneMissesCorner`)
Die bestehende R11b-Testfixture (drei mutuell orthogonale, achsenparallele Ebenen durch den
Ursprung) erreicht den gemeinsamen Eckpunkt IMMER "geschenkt": jede paarweise Schnittlinie
liegt exakt auf einer Koordinatenachse, und der Verlängern-Zweig pinnt die neue Kante beim
ERSTEN Trim bereits exakt auf den Wert, den der ZWEITE Trim braucht -- eine Struktureigenschaft
dieser speziellen Fixture, kein allgemeiner Beweis. Reproduktion brauchte generische (nicht
achsenparallele) Ebenen; per Konstruktion muss die Offset-Richtung jedes Testpolygons einen
signifikanten Anteil entlang BEIDER Schnittlinien-Richtungen haben (Winkelhalbierende der
beiden Schnittlinien-Richtungen, nicht z. B. die Summe der Cutter-Normalen -- Letzteres landete
empirisch wiederholt zufällig exakt auf einer der beiden Linien, was den Bug nicht reproduzierte).
Mit dieser Konstruktion: alle drei Flächen erreichen den Eckpunkt NICHT (Bug reproduziert,
Test bleibt dauerhaft in der Suite als Beleg + Regressionswächter).

### R11c-Fix
`expandConvexPolygonToPoint()` (konvexe Hülle aus Polygon + Punkt, R10a-`convexHull2D()`
wiederverwendet) nach den beiden verketteten Trims je Fläche in `performCloseCorner()`
angewendet; Kontaktkanten erhalten den Eckpunkt zusätzlich als `unionSegmentOnLine()`-Kandidat.
48/48 Tests grün (2 neu + 1 Hilfstest für den Unverändert-Fall).

### Provenienzketten-Flattening-Nachweis (R11d)
Konkretes V25-Bruchszenario (aus dem R10h-Eintrag) jetzt gelöst: Plane A --Trim--> F1 --Retrim-->
F2. Vor R11d hätte das Löschen von F1 (Zwischen-Facet) die einzige Belegstelle für den Hop
"A → F1" unwiederbringlich zerstört. Mit R11d trägt F2 `PlaneRelations.TrimSourceChain = [A,
F1]` (gesetzt beim ERZEUGEN von F2, VOR F1s Löschung) -- `collectSupersessionRedirects()`
mappt jetzt sowohl `A → F2` als auch `F1 → F2` direkt aus F2s eigenen Metadaten, unabhängig
davon, ob F1 noch im Baum existiert. Manueller/experimenteller Nachweis: Code-Pfad
nachvollzogen (kein qCC-Live-Test in dieser Session, siehe "Nicht automatisch validiert"
unten) -- `supersedeSource()` erkennt F1 als plugin-eigenes Trim-Facet (`TrimSourceUniqueID`
vorhanden) und löscht statt versteckt; Originale (ccPlane/Fremd-Facet) bleiben wie bisher
ausgeblendet.

### V31 (Kanten-Akkumulation bei Wiederholung, B18-Rest)
`hasExistingEdgeForPair()` (vor R11e) verglich ausschließlich exakte UniqueIDs -- eine Kante,
die gegen Generation N eines Paars erzeugt wurde, wurde bei Generation N+1 (neue Facet-UIDs
nach jedem Re-Trim/Close-Corner) NIE wiedererkannt, weil die Redirect-Map zwar für die
Eckpunkt-/Kanten-AUFLÖSUNG existierte (R10f), aber nicht für den Duplikat-Check selbst benutzt
wurde -- jeder Corner-Lauf auf derselben Ecke erzeugte daher eine weitere Kante UND (vor R11d)
ein weiteres sichtbares Facet pro Fläche, exakt der B18-Screenshot-Befund. Behoben durch
`findExistingEdgeForPair()` (Paar-Identität über `lineageUids()`, d. h. eigene UID + gesamte
`TrimSourceChain`) + `createOrUpdatePairEdge()` (ersetzt statt dupliziert).

### R11e-Fix
Gemeinsamer Helper `createOrUpdatePairEdge()` ersetzt performTrim()s und performCloseCorner()s
duplizierte Kantenerzeugungs-Blöcke; B19 (Undo entfernte Eckpunkte nicht) behoben über
`UndoEntry.cornerRootUid` + Cleanup-Schritt in `onUndoRequested()`.

### Erledigt
- **R11c:** `expandConvexPolygonToPoint()` (Engine) + Wiring in `performCloseCorner()`.
- **R11d:** `PlaneRelations.TrimSourceChain`, `supersedeSource()` (Delete-vs-Hide, konsolidiert),
  `restoreDeletedFacet()`, `DeletedSourceSnapshot`.
- **R11e:** `findExistingEdgeForPair()`/`lineageUids()`, `createOrUpdatePairEdge()`,
  `restoreDeletedEdge()`/`UpdatedEdgeSnapshot`, `UndoEntry.cornerRootUid`-Cleanup.

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut (alle drei Tasks einzeln).
- `qPlaneRelationsTests.exe`: 48/48 grün (45 Bestand + 3 neu, R11c; R11d/R11e sind reine
  qCC_db-Logik, kein automatisierter Test möglich, wie schon bei R9d/R10f).

### Nicht automatisch validiert
Komplette manuelle qCC-Validierung von R11c/R11d/R11e steht aus -- Prüfliste unten (nach
Schließen aller `CloudCompare.exe`-Instanzen und `cmake --install ... --config Release`,
bereits ausgeführt in dieser Session).

### Kompakte qCC-Prüfliste für Johannes (R11c + R11d + R11e)

**P1 (kritischster Punkt):** Raumecke, EIN Close-Corner-Lauf, "Trim all" an → geschlossene
Ecke (hineinzoomen!), drei Kanten enden im Eckpunkt, ein Eckpunkt-Marker.

**P2:** Denselben Corner-Lauf 3× wiederholen → Tree bleibt sauber: ein Facet je Fläche, drei
Kanten, keine Stapel/Duplikate.

**P3:** Ketten-Trim: Zwischen-Facet gelöscht, Original ausgeblendet erhalten; Update Corners
nach der Kette liefert Ecken (Flattening-Nachweis).

**P4:** Undo-Kette rückwärts (Corner, Trim, Pick-Pair-Kante) → Endzustand exakt wie am Anfang,
inkl. Eckpunkte (Cleared-Meldung beachten) und wiederhergestellter Zwischen-Facets.

**P5:** Dachsparren ("Trim all" aus): Fläche 3 unangetastet, Ecke der beiden Seitenflächen
trotzdem geschlossen (P-Inklusion wirkt auf Fläche 1+2).

**P6:** Regression: Pick & Trim einzeln, Verlängern, Pick Pair, beide Hide-Checkboxen, Space,
ESC-Leiter, Redraw.

### Nächster Schritt
1. **Johannes führt P1-P6 durch**, meldet Befunde zurück.
2. Bei Befunden: kleine Nachbesserungs-Tasks spezifizieren.

---

## Eintrag 2026-07-05 — Abnahmeergebnis R11a/R11b (Johannes) + Befunde B17/B18/B19, Kickoff R11c/R11d/R11e

### Abnahmeergebnis R11a/R11b-Prüfliste (Johannes)
P3 (Undo-Mechanik), P4, P5 bestanden.

### Drei Befunde

**B17 (aus P1/P2, kritisch):** Close Corner schließt die Ecke nicht — Lücke bleibt;
wiederholte Ausführung nähert sich dem Ideal nur asymptotisch an. Root-Cause: Der
Verlängern-Zweig von `trimConvexPolygon()` erreicht die Schnittlinie nur über die
projizierte Breite des Polygons; der Eckpunkt liegt außerhalb des Kontaktsegments und
wird nie erreicht. Behoben durch R11c (`expandConvexPolygonToPoint()`).

**B18 (aus P1, Screenshots):** Wiederholte Corner-Läufe hinterlassen sichtbar gestapelte
Facet-Generationen und akkumulierte Kanten — DB-Tree-Vermüllung. Nutzer-Entscheidung:
Zwischen-Facets MÜSSEN gelöscht werden (Delete-Backlog aus R10h wird umgesetzt, inkl. der
dort benannten Voraussetzung Provenienzketten-Flattening). Behoben durch R11d (Löschen)
und R11e (Kanten-Hygiene bei Wiederholung).

**B19 (aus P3):** Undo entfernt die bei der Aktion entstandenen Eckpunkte nicht. Behoben
durch R11e (Undo-Ecken-Cleanup über Root-UID).

### Nächster Schritt
R11c → R11d → R11e gemäß Kickoff-Prompt, je ein Commit, Reihenfolge verbindlich.

---

## Eintrag 2026-07-05 — Abnahmeergebnis R10h (Johannes) + Befunde B15/B16, Kickoff R11a/R11b

### Abnahmeergebnis R10h-Prüfliste (Johannes)
**Komplette Prüfliste P1-P5 bestanden.** B12 vollständig geschlossen -- Ketten-Trims sind
jetzt sofort sichtbar korrekt, superseded Quellen bleiben (ausgeblendet) erhalten.

Zwei neue Wünsche aus derselben Abnahme:

**B15:** Undo für interaktive Aktionen (Trims, Pick-Pair-Kanten) -- aktuell kein Weg,
einen einzelnen interaktiven Schritt gezielt zurückzunehmen außer manuellem Aufräumen im
DB-Baum. Siehe R11a unten.

**B16:** Ecken bleiben nach paarweisen Trims offen -- eine Fläche wird durch Pick & Trim
immer nur bis zu EINER Schnittlinie verlängert/getrimmt, eine echte Raumecke (drei
Flächen) bleibt daher unvollständig geschlossen, bis alle drei Paare einzeln getrimmt
wurden (und selbst dann ohne Garantie auf denselben Eckpunkt). Gewünscht: ein
Drei-Flächen-Modus, der eine Ecke in einem Zug vollständig schließt. Siehe R11b unten.

### Nächster Schritt
R11a → R11b gemäß Kickoff-Prompt, je ein Commit, Reihenfolge verbindlich.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R11a (Undo für interaktive Aktionen, B15)

### V27 (Shortcut-Kollision)
`grep` über `qCC/` und `libs/` nach `Key_Z`, `QKeySequence::Undo`, `actionUndo`: **keine
Treffer** -- Ctrl+Z ist repo-weit unbenutzt. Frei zum Binden, kein Umbelegungsrisiko.
Ctrl+Z-`QShortcut` nach dem R9i-Muster umgesetzt (`Qt::ApplicationShortcut`-Kontext,
dieselben Eingabe-Widget-Guards wie `onSpaceShortcutActivated()`), siehe
`PlaneRelationsDialog::onUndoShortcutActivated()`.

### V28 (UID-Auflösung zur Laufzeit)
`ccHObject::find(unsigned uniqueID) const` (`libs/qCC_db/include/ccHObject.h:166`,
Implementierung `ccHObject.cpp:445-460`) sucht rekursiv ab `this` (Eigenprüfung zuerst,
dann alle Kinder) und liefert `nullptr`, wenn nichts gefunden wird. Aufgerufen als
`m_app->dbRootObject()->find(uid)` -- deckt den gesamten DB-Baum ab, unabhängig davon,
unter welchem Parent eine Entity inzwischen hängt. Undo-Einträge speichern also
ausschließlich `unsigned`-UIDs (nie `ccHObject*`), exakt die V26-Lehre aus dem
R10h-Eintrag angewendet.

### Umsetzung
1. `qPlaneRelations::UndoEntry` (privates Nested-Struct, `qPlaneRelations.h`):
   `description`, `createdEntityUids` (entfernt bei Undo), `supersededSourceUids`
   (Superseded-Tag entfernt + Sichtbarkeit wiederhergestellt bei Undo). `m_undoStack`
   (`std::vector<UndoEntry>`, LIFO, unbegrenzte Tiefe).
2. `pushUndoEntry()`/`updateUndoButtonState()`: Button (`PlaneRelationsDialog::
   m_undoButton`, "Undo (Ctrl+Z)") enabled genau dann, wenn der Stack nicht leer UND kein
   Anker gesetzt ist (`!m_hasAnchor`) -- `updateUndoButtonState()` wird nach jedem
   Push/Pop UND an jeder `m_hasAnchor`-Änderungsstelle aufgerufen
   (`startInteractiveMode()`, `setAnchor()`, `cancelCurrentGesture()`).
3. `purgeEntityFromTrackedState(ccHObject* entity)`: neuer Helper, wendet das
   V26-Inventar aus dem R10h-Eintrag tatsächlich an -- entfernt aus
   `m_hiddenPlanesPreviousVisibility` jeden Eintrag, dessen `node` ODER `guard`
   `entity` oder einer seiner Nachfahren ist (`isSelfOrDescendantOf()`, neuer Helper:
   läuft von `node`/`guard` über `getParent()` nach oben), aus
   `m_hiddenCloudsPreviousVisibility` analog, und setzt defensiv `m_anchorEntity`/
   `m_hasAnchor` zurück, falls der Anker zufällig `entity` referenzieren sollte (laut
   Spec praktisch unerreichbar, da Klick 2 die Geste immer vor `performTrim()` beendet --
   trotzdem abgesichert, kein stillschweigendes Vertrauen auf diese Invariante).
   Aufgerufen VOR jedem `removeFromDB()` in `onUndoRequested()`.
4. `onUndoRequested()`: Stack-Pop, dann für jede `createdEntityUids`-UID:
   `dbRootObject()->find(uid)` -- nicht mehr auflösbar (nutzerseits manuell gelöscht) →
   zählen, überspringen (Rest des Eintrags läuft trotzdem weiter); sonst
   `purgeEntityFromTrackedState()` dann `removeFromDB(obj, true)`. Für jede
   `supersededSourceUids`-UID analog: `removeMetaData(kMetaSuperseded)`, dann
   `collectVisibilityRelevantNodes()` (R10g/R10h-Helper) + `setVisible(true)` auf jedem
   Knoten -- unconditional auf sichtbar, nicht auf einen gemerkten Vorzustand (Spec:
   Quellen waren beim Picken immer sichtbar). `refreshResultsView()` am Ende, Statuszeile
   nennt die `description` des Eintrags plus ggf. die Zahl übersprungener (bereits
   gelöschter) Objekte.
5. Push-Stellen: `onItemPicked()`s Pick-Pair-Erfolgspfad (ein Eintrag,
   `createdEntityUids = { edge-UID }`, kein superseded); `performTrim()` (ein Eintrag pro
   abgeschlossenem Trim, `createdEntityUids` = Zielfacette + ggf. Schneidfacette + ggf.
   neu erzeugte Kontaktkante -- NICHT enthalten, wenn die Kante schon vorher existierte,
   sonst würde Undo eine fremde Kante entfernen; `supersededSourceUids` = Ziel- und ggf.
   Schneid-Quelle).
6. Stack-Hygiene: `onDialogClosingWhileActive()` leert `m_undoStack` und ruft
   `updateUndoButtonState()` -- der Stack ist an die Dialog-Sitzung gebunden, wie die
   Hide-Merklisten.

### Erledigt
- **R11a:** `UndoEntry`/`m_undoStack`, `pushUndoEntry()`/`updateUndoButtonState()`/
  `purgeEntityFromTrackedState()`/`onUndoRequested()` (`qPlaneRelations.h/.cpp`);
  `m_undoButton` + `undoRequested`-Signal + Ctrl+Z-`QShortcut` (`PlaneRelationsDialog.h/.cpp`).
  Push-Stellen in Pick Pair und Pick & Trim verdrahtet. Build grün, 43/43 Engine-Tests
  grün (Engine unberührt -- R11a ist reine qCC_db-/UI-Logik).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 43/43 grün (unverändert).

### Nicht automatisch validiert
- Komplette manuelle qCC-Validierung von R11a steht aus -- wird zusammen mit R11b
  geprüft (siehe Prüfliste am Ende des R11b-Eintrags, P3 ist der direkte Undo-Ketten-Nachweis).

### Nächster Schritt
R11b (Close Corner) gemäß Kickoff-Prompt.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R11b (Modus "Close Corner", B16)

### V29 (Zustandsautomat-Erweiterung, vor der Umsetzung)
Der bestehende Zwei-Klick-Automat (`m_hasAnchor`, `m_anchorEntity`, `m_anchorPoint3D`,
Overlay-Entities, ESC-Leiter, PickingHub-Listener) ist bereits modusunabhängig (V13,
R10b) -- die einzige modusspezifische Stelle war bisher `m_isTrimMode` an genau zwei
Auswertungspunkten in `onItemPicked()`. Für ein drittes, DREI-Klick-Gestenmodus wurden
zwei Optionen abgewogen: (a) `m_anchorEntity`/`m_hasAnchor` auf eine generische
N-Anker-Liste verallgemeinern, oder (b) eine separate, kleine Liste NUR für Close Corner
einführen, während die bereits validierten Zwei-Klick-Pfade unangetastet bleiben.
**Entscheidung: (b).** Begründung:
- Geringeres Regressionsrisiko am bereits durch R9-R10h validierten Code (R9a/R10a-Präzedenzfall
  "nicht refaktorieren, was funktioniert").
- `m_anchorPoint3D` lässt sich unverändert weiterverwenden: das Gummiband soll laut Spec
  "mindestens vom letzten Anker zur Maus" reichen -- exakt das, was der bestehende
  Einzelpunkt-Mechanismus (`updateOverlay()`, projiziert IMMER nur den einen gespeicherten
  3D-Punkt) ohnehin tut, wenn man ihn bei jedem neuen Corner-Klick auf den LETZTEN Klick
  aktualisiert. Keine neue Overlay-Mechanik nötig.
- Volle Dreiecks-Visualisierung (alle drei Kanten des entstehenden Dreiecks) WÄRE mit der
  bestehenden Mechanik nicht ohne echten Mehraufwand machbar (bräuchte mind. zwei
  zusätzliche Polylines/eine Dreieckskontur samt Reprojektion pro Frame) -- daher bewusst
  NICHT umgesetzt (Spec-Vorgabe: "nur, falls ohne neue Mechanik machbar, Befund
  dokumentieren, nicht erzwingen"). Umgesetzt: Gummiband vom letzten Anker zur Maus (Pflicht
  erfüllt) plus Highlight ALLER bereits geklickten Flächen (`setPlanarHighlight()`, R10g) --
  das macht den Fortschritt der Geste optisch vollständig nachvollziehbar, auch ohne
  Dreieckskontur.
- Neue Struktur: `qPlaneRelations::CornerAnchor { ccHObject* entity; CCVector3 point3D; }`,
  `std::vector<CornerAnchor> m_cornerAnchors` (0-3 Einträge). `m_gesture` (neues
  `enum class InteractiveGesture { PickPair, PickTrim, CloseCorner }`, ersetzt das alte
  `bool m_isTrimMode` 1:1 an allen bisherigen Stellen) steuert, welcher Pfad
  `onItemPicked()` nimmt: bei `CloseCorner` wird sofort in einen eigenen Handler
  (`handleCloseCornerPick()`) verzweigt, der Rest von `onItemPicked()` (Zwei-Klick-Pfad)
  bleibt strukturell unverändert.

### Umsetzung
1. Dialog: neuer Button "Close Corner (Esc)" + Checkbox "Trim all" (Default an), gleiches
   Muster wie Pick & Trim/"Trim both". Gegenseitiger Ausschluss über dieselbe
   Drei-Wege-`m_gesture`-Prüfung in allen drei Button-Handlern
   (`onPickPairButtonClicked()`/`onPickTrimButtonClicked()`/`onCloseCornerButtonClicked()`).
   Space bleibt exklusiv an `pickPairButtonClicked()` gebunden (unverändert).
2. `handleCloseCornerPick()`: Doppel-Pick derselben Entity zählt nicht als Klick
   (Statushinweis, Geste läuft weiter). Jede neue, valide Fläche wird gehighlightet
   (eigene Farbe, unterscheidbar von Pick-Pair/Trim-Farben A/B) und an `m_cornerAnchors`
   angehängt; `m_anchorPoint3D`/`m_hasAnchor` werden auf den jeweils LETZTEN Klick gesetzt
   (Gummiband-Ziel, s. V29). Nach dem dritten Klick sofortiger Aufruf von
   `performCloseCorner()`, danach unconditional `cancelCurrentGesture()` (räumt alle drei
   Highlights + `m_cornerAnchors` + Overlay ab, unabhängig von Erfolg/Fehlschlag --
   identisches Muster zu Pick Pair/Pick & Trim).
3. `performCloseCorner()`: Degeneriertheits-Vorprüfung über die neue
   `RelationEngine::computeThreePlaneCorner()` (s. u.); danach für Fläche 1/2 (immer) und
   Fläche 3 (nur `trimAll`) je zwei verkettete `trimConvexPolygon()`-Aufrufe aus der
   ORIGINAL-Geometrie (nicht der bereits getrimmten anderer Flächen) gegen die beiden
   jeweils anderen Ebenen; jeder Nicht-Success-Status bricht die GESAMTE Operation ab
   (nichts erzeugt). Bei Erfolg: Ergebnis-Facets über `createTrimmedFacetEntity()`
   (identisch Pick & Trim), Supersession über dieselbe komposit-bewusste
   `collectVisibilityRelevantNodes()`-Logik wie `performTrim()`s `supersede`-Lambda
   (dupliziert, R9a-Präzedenzfall). Kontaktkanten für alle drei Paare, die noch keine
   haben (`hasExistingEdgeForPair()` inkl. R10f-Redirects über die normale
   Auflösungskette), Kontaktsegment via `unionSegmentOnLine()` -- bei `trimAll` aus enthält
   das Segment für Paare mit Fläche 3 nur den Kontaktanteil der GETRIMMTEN Fläche (1 oder
   2), da Fläche 3 selbst nicht angefasst wird. Eckpunkt über
   `rebuildCornersFromExistingEdges()` (derselbe Kern wie "Update Corners", Source="auto",
   kein Sonder-Eckpunkt). EIN kombinierter Undo-Eintrag für die gesamte Operation
   (Facetten + neue Kanten -- bewusst OHNE die Eckpunkt-Entity, da diese pro Aufruf ALLE
   Auto-Ecken unter dem Root neu berechnet/ersetzt, nicht nur die aus dieser einen Aktion --
   ein präziser Undo dafür bräuchte den kompletten Vor-Aktion-Eckenzustand, den die Spec
   nicht verlangt; die Ecken korrigieren sich beim nächsten Corner-Lauf ohnehin von selbst).
4. Neue Engine-Funktion `RelationEngine::computeThreePlaneCorner()` (CC-frei,
   `RelationEngine.h/.cpp`): eigenständige Drei-Ebenen-Schnittpunkt-Berechnung, exakt
   dieselbe Determinanten-/Cramer-Formel wie `computeCornerPoints()`s Stufe-1-Gate, aber
   OHNE dessen topologisches/Abstands-/Schattierungs-Gate (die brauchen einen bereits
   existierenden Relations-/Kantengraphen, den es beim Vor-Trim-Check noch nicht gibt).
   Neue Engine-Tests (CC-frei, `test_relation_engine.cpp`):
   `RelationEngine_CloseCorner_ThreeOrthogonalPlanes_AllContainSharedCorner` (R5-Fixtures
   Boden/wallSide/wallOther wiederverwendet, alle drei je zweimal verkettet getrimmt,
   Ergebnis konvex + enthält den gemeinsamen Eckpunkt auf dem Rand) und
   `RelationEngine_CloseCorner_QuasiParallelPair_NoCorner` (zwei identische Normalen im
   Tripel → Determinante exakt 0 → sauberer Abbruch).

### Erledigt
- **R11b:** `computeThreePlaneCorner()` (Engine) + 2 neue Engine-Tests; Dialog-Button/
  Checkbox; `InteractiveGesture`-Enum (ersetzt `m_isTrimMode`); `CornerAnchor`/
  `m_cornerAnchors`; `handleCloseCornerPick()`/`performCloseCorner()`. Build grün,
  45/45 Engine-Tests grün (43 Bestand + 2 neue).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 45/45 grün.

### Nicht automatisch validiert
- Komplette manuelle qCC-Validierung von R11a UND R11b steht aus -- Prüfliste unten.

### Kompakte qCC-Prüfliste für Johannes (R11a + R11b)

Vorher: alle laufenden `CloudCompare.exe`-Instanzen schließen, dann
`cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` ausführen.

**P1 (kritischster Punkt):** Raumecke schließen (Wand/Wand/Boden), "Trim all" an → alle
drei Flächen terminieren an der Ecke, geschlossenes Bild, drei Kanten + ein Eckpunkt;
Undo stellt alle drei Quellen wieder sichtbar her, alle drei neuen Facetten + alle neuen
Kanten verschwinden.

**P2:** Dachsparren-Ecke ("Trim all" aus, Klick 3 = Dachfläche): Seitenflächen schließen
an Dach UND aneinander, Dachfläche selbst bleibt unangetastet (nicht superseded, nicht
getrimmt).

**P3 (Undo-Kette):** Trim (Pick & Trim), Corner-Close (Close Corner), Pick-Pair-Kante --
in dieser Reihenfolge erzeugen, dann dreimal Undo (Ctrl+Z oder Button) in umgekehrter
Reihenfolge → Endzustand exakt wie vor allen drei Aktionen (alle Quellen wieder sichtbar,
keine neuen Facetten/Kanten übrig).

**P4 (Fehlerfälle):** dritter Klick auf eine bereits geklickte Fläche (Statushinweis,
Klick zählt nicht, Geste läuft weiter); drei (quasi-)parallele/coplanare Flächen →
Meldung, keine Szenenänderung.

**P5 (Regression):** Pick & Trim einzeln (Trim both an/aus), Pick Pair, Update Corners
(inkl. R10f-Redirects nach einem Trim), beide Hide-Checkboxen, Space-Toggle, ESC-Leiter
(Stage 1: Geste abbrechen: alle bisherigen Corner-Anker highlights verschwinden; Stage 2:
Modus verlassen).

### Nächster Schritt
1. **Johannes führt P1-P5 durch** (nach Schließen aller qCC-Instanzen + Neuinstallation),
   meldet Befunde zurück.
2. Bei Befunden: kleine Nachbesserungs-Tasks spezifizieren.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R10h (B12 GEKLÄRT — Supersession-Hide-Lücke)

### B12: GEKLÄRT (Live-Diagnose Johannes, performTrim()-Logzeilen aus R10e)
Beide Trims liefen in der gemeldeten Repro-Szene korrekt (status=0=Success; Punktzahlen
4→5 und 5→6, geometrisch plausibel für die jeweiligen Schnitte). **Das doppelt getrimmte
Facet existierte und war korrekt — es wurde vom ALTEN, größeren Facet überdeckt.**

**Root Cause:** `performTrim()`s Supersession-Block (`auto supersede = [...]`) rief bislang
nur `source->setVisible(false)` auf dem Entity-Objekt selbst auf. Bei einem `ccFacet` ist
das wirkungslos — identisch zur B14/R10g-Komposit-Lücke (die tatsächlich gezeichnete
Geometrie liegt in Enkelkindern mit eigenem `m_visible`-Zustand, siehe R10g-Eintrag). Der
R10g-Helper `collectVisibilityRelevantNodes()` wurde auf diesem Pfad bislang nicht
verwendet (R10g deckte nur die "Hide planes"-Checkbox und den Anker-Highlight ab, nicht
diesen dritten, unabhängigen Aufrufer derselben Sichtbarkeitslücke). **Erklärt alle
Symptome lückenlos:** ein Plane-Trim "verschwindet" korrekt (eine `ccPlane` hat keine
Komposit-Kinder, `setVisible(false)` wirkt direkt), ein Facet-Re-Trim "tut scheinbar
nichts" (das neue, kleinere Facet entsteht korrekt, aber das alte bleibt sichtbar und
überragt es optisch), Verlängerungen "funktionieren" (das neue Facet ist GRÖSSER als das
alte und überragt es dadurch sichtbar, unabhängig vom Hide-Bug).

Die R10e-Diagnose-Infrastruktur (V20/V22/V22b-Tests, `performTrim()`-Logzeile) hat ihren
Zweck vollständig erfüllt -- **bleibt dauerhaft in der Suite/im Code**, auch wenn B12
selbst jetzt geklärt ist (die Tests dokumentieren weiterhin die widerlegte
Klassifikations-Hypothese und sind billige Regressionswächter).

### Design-Entscheidung (Johannes, vor der Umsetzung)
Plugin-eigene Zwischen-Facets sollen beim Re-Trim GELÖSCHT statt ausgeblendet werden;
ursprüngliche Quellflächen bleiben ausgeblendet erhalten (nicht-destruktiv gegenüber
Nutzerdaten, aufgeräumt gegenüber Plugin-eigenen Zwischenartefakten).

### V24 (Code-Nachweis)
Bestätigt wie oben beschrieben: `qPlaneRelations.cpp`s `performTrim()`, `supersede`-Lambda
(vor diesem Fix: `source->setVisible(false); ...setMetaData(Superseded=true)`, keine
Rekursion). `collectVisibilityRelevantNodes()` (R10g, gleiche Datei, anonymer
Namensraum) ist an dieser Stelle direkt aufrufbar (gleiche Übersetzungseinheit).

### V25 (kritisch) — Abhängigkeit vom Objekt selbst gefunden, Delete-Teil GESTOPPT
`PlanarEntityAdapter::collectSupersessionRedirects()` liest pro Facet ausschließlich dessen
EIGENE `TrimSourceUniqueID`-Metadaten (ein einziger Hop: `redirects[eigeneQuelleUID] =
diesesFacetUID`) -- **wird dieses Facet aus dem Baum entfernt, ist sein Beitrag zur
Redirect-Map für IMMER verloren**, weil `collectRedirectsRecursive()` nur noch existierende
Baumknoten traversiert. Konkretes Bruchszenario: Plane A --Trim--> F1 (bleibt ausgeblendet,
`TrimSourceUniqueID=A`). Eine Kante wird gegen A ODER F1 erzeugt (Pick Pair oder Auto), *bevor*
F1 erneut getrimmt wird. F1 --Retrim--> F2 (`TrimSourceUniqueID=F1`). Würde F1 jetzt GELÖSCHT
(statt ausgeblendet), ginge der einzige Beleg für den Hop "A → F1" unwiederbringlich
verloren (F2 kennt nur "F1 → F2", nicht "A → F1"). Eine Kante, die A oder F1 referenziert,
könnte nach F1s Löschung nicht mehr über die Kette bis F2 aufgelöst werden --
`resolveUniqueIdWithRedirects()` bräche an genau dieser Stelle ab.
**Konsequenz (Spec-Vorgabe befolgt): Der Delete-Teil (Umsetzungspunkt 1a) wird in dieser
Session NICHT implementiert.** Nur der Hide-Fix (Punkt 1b, s.o.) wurde umgesetzt -- er ist
unabhängig von dieser Abhängigkeit sicher und behebt B12 bereits vollständig. Eine spätere
Delete-Umsetzung müsste die Provenienzkette VOR dem Löschen flach auf den Nachfolger kopieren
(z. B. eine Liste statt eines Einzel-UIDs, oder rekursives Nachziehen aller Vorfahren-UIDs),
sonst bricht sie ältere Kanten-Auflösung. Nicht spekulativ vorab umgesetzt -- neuer
Backlog-Kandidat, siehe `projectPlan.md`.

### V26 (Rohzeiger-Inventar, für eine künftige Delete-Umsetzung vorbereitet)
Da der Delete-Teil nicht umgesetzt wird, war keine Bereinigung nötig -- die Inventur bleibt
als Vorarbeit dokumentiert:
- `m_hiddenPlanesPreviousVisibility` (`HiddenPlaneEntry`: `node` UND `guard`) -- beide Felder
  sind rohe `ccHObject*` auf potenziell zu löschende Facets/deren Komposit-Kinder.
- `m_hiddenCloudsPreviousVisibility` -- hält nur Punktwolken-Zeiger, vom Plugin nie gelöscht,
  aber zur Vollständigkeit mitgeprüft (kein Risiko, da Wolken keine Trim-Ziele sind).
- `m_anchorEntity` -- während `performTrim()` läuft, zeigt `m_anchorEntity` noch auf
  `targetEntity` (Klick 2 löst erst NACH `performTrim()`s Rückkehr `cancelCurrentGesture()`
  aus, welches `m_anchorEntity` erst dann auf `nullptr` setzt). Bei einer künftigen
  Delete-Umsetzung, die `targetEntity` innerhalb von `performTrim()` löscht, wäre
  `m_anchorEntity` für dieses kurze Fenster ein dangling pointer -- müsste VOR dem
  tatsächlichen Löschen auf `nullptr` gesetzt werden (`entity == m_anchorEntity`-Check in
  `onItemPicked()` verhindert zwar ein Retrimmen des Ankers gegen sich selbst, schützt aber
  nicht vor diesem zeitlichen Fenster).
- `m_resultsRoot` -- zeigt nie auf eine trimmbare Quelle/ein Facet, sondern auf den
  Ergebnis-Root; nicht betroffen.
- Lokale `collected`/`supersessionRedirects`-Vektoren in `onComputeRequested()`/
  `onUpdateCornersRequested()` -- pro Aufruf neu gebaut, keine über Aufrufe hinweg
  gehaltenen Zeiger, kein Risiko.

### Umsetzung (nur Hide-Fix, Delete-Teil zurückgestellt)
`performTrim()`s `supersede`-Lambda nutzt jetzt `collectVisibilityRelevantNodes()` (exakt
das R10g-Muster) statt nur `source->setVisible(false)` -- deckt sowohl `ccPlane`-Quellen
(unverändertes Verhalten, keine Komposit-Kinder) als auch `ccFacet`-Quellen (der
eigentliche B12-Fall) ab. Diagnose-Log ergänzt: `performTrim()` protokolliert nach jedem
`supersede()`-Aufruf Name und Anzahl der ausgeblendeten Sichtbarkeitsknoten.

### Erledigt
- **R10h:** Hide-Fix in `performTrim()`s `supersede`-Lambda, Diagnose-Log-Erweiterung.
  Delete-Teil (Plugin-Facets löschen statt ausblenden) bewusst NICHT umgesetzt (V25-Befund,
  Spec-Vorgabe befolgt) -- als Backlog-Kandidat mit klarer Voraussetzung
  (Provenienzketten-Flattening vor dem Löschen) vermerkt.

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 43/43 grün (Engine unberührt).

### Nicht automatisch validiert
- Manuelle qCC-Validierung steht aus. Da der Delete-Teil nicht umgesetzt wurde, sind die
  Kickoff-Akzeptanzkriterien, die auf "Facet A ist aus dem Tree VERSCHWUNDEN" abzielen,
  NICHT erfüllbar/nicht zutreffend -- stattdessen gilt: Facet A bleibt (wie jede
  superseded-Quelle) ausgeblendet im Baum erhalten, exakt wie eine getrimmte `ccPlane`.
  Aktualisierte Prüfliste unten spiegelt das.

### Aktualisierte manuelle Prüfliste (ersetzt die Kickoff-P1/P4, da Delete zurückgestellt)
Vorher: alle laufenden `CloudCompare.exe`-Instanzen schließen, dann `cmake --install
C:\AI\CloudCompare\CloudCompare-build --config Release` ausführen.

**P1 (kritischster Punkt, B12-Nachweis):** Ketten-Trim (Plane → Facet A → Facet B) -- jede
Stufe ist SOFORT sichtbar korrekt (kleiner bei kreuzendem Schnitt, größer bei Verlängerung);
Facet A ist NICHT mehr sichtbar (ausgeblendet, nicht gelöscht) sobald Facet B existiert; die
Original-Plane bleibt ebenfalls ausgeblendet erhalten. Konsole zeigt für jeden Trim-Schritt
die neue "superseded (hidden, N visibility node(s))"-Logzeile mit `N >= 2` für ein Facet
(sich selbst + Kontur + Mesh) bzw. `N == 1` für eine Plane.

**P2:** "Update Corners" nach Ketten-Trim: Ecken erscheinen, keine Skip-Meldung für die
Ketten-Kanten (R10f-Redirect greift weiterhin, unverändert durch R10h).

**P3:** Hide planes / Hide point clouds vor, während und nach einem Ketten-Trim: kein
Absturz, Restore exakt (unverändert durch R10h -- betrifft nur `performTrim()`s eigenen
Supersession-Pfad, nicht die Hide-Checkboxen selbst).

**P4:** Verlängern-Fall am Facet: altes Zwischen-Facet nicht mehr sichtbar (ausgeblendet),
neues größeres Facet sichtbar.

**P5:** Regression: Erst-Trim Plane→Plane, Trim both aus, Pick Pair, Space, ESC-Leiter,
R9d-Schutz.

Danach steht weiterhin die komplette Rest-Abnahme aus der R10e-R10g-Liste aus (siehe
vorheriger Eintrag), soweit oben nicht abgedeckt -- insbesondere P2/P3 von dort (B13-Nachweis).

### Nächster Schritt
1. **Johannes führt die obige Prüfliste durch**, meldet insbesondere P1 zurück (B12 sollte
   jetzt vollständig sichtbar behoben sein).
2. Falls das Löschen von Plugin-Zwischen-Facets weiterhin gewünscht ist: neuer Task, der
   zuerst die Provenienzketten-Flattening-Frage löst (V25-Befund), dann erst löscht --
   nicht ohne diesen Vorbau umsetzen.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R10g (Hide planes fuer Komposit-Entities, B14)

### Befund (Code-Nachweis vor der Umsetzung)
`ccFacet::drawMeOnly()` (`libs/qCC_db/src/ccFacet.cpp:399-418`) zeichnet ausschließlich den
optionalen Normalenvektor-Pfeil -- die tatsächlich sichtbare Geometrie (Kontur-Polyline,
2D-Polygon-Mesh) liegt in Enkelkindern (`facet -> contourVertices -> {contourPolyline,
polygonMesh}`, siehe `ensureFacetPolygonMesh()`/R10d und `ccFacet::
createInternalRepresentation()`), die beim normalen `ccHObject::draw()`-Rekursionsdurchlauf
JEWEILS ihren EIGENEN `m_visible`/Temp-Color-Zustand prüfen -- unabhängig vom Facet-Objekt
selbst. `setVisible(false)`/`setTempColor()` auf dem Facet-Objekt hat daher **keinerlei
Effekt** auf das tatsächlich Gezeichnete. Bestätigt B14 exakt. **Punkt 2 des Kickoffs
(Highlight-Lücke) ebenfalls bestätigt:** dieselbe Analyse trifft 1:1 auf
`setTempColor()`/`enableTempColor()` zu -- der Pick-Pair-/Pick-&-Trim-Anker-Highlight auf
einem Facet (`setAnchor()`, `onItemPicked()`s zweiter Klick) war vor diesem Fix ebenfalls
unsichtbar (Mesh/Kontur rendern in ihrer eigenen, ungetönten Farbe), da beide Mechanismen
(Sichtbarkeit, Temp-Color) auf demselben Komposit-Muster beruhen.

### Umsetzung
1. Neuer gemeinsamer Helper `collectVisibilityRelevantNodes()` (`qPlaneRelations.cpp`,
   anonymer Namensraum): liefert `entity` selbst plus, falls `ccFacet`, dessen
   `getContour()`- und `getPolygon()`-Kinder (die `contourVertices`-Datenhalter-Wolke
   selbst bleibt bewusst ausgenommen -- immer unsichtbar by design, V14). Für eine
   `ccPlane` (kein Komposit) einfach `{ entity }`.
2. `hidePlanarCandidates()`/`restorePlanarCandidates()`: `m_hiddenPlanesPreviousVisibility`
   von `std::vector<std::pair<ccHObject*,bool>>` auf einen neuen `HiddenPlaneEntry`-Typ
   (`qPlaneRelations.h`) erweitert -- `node` (das tatsächlich getoggelte Objekt), `previousVisibility`,
   `guard` (die Top-Level-Kandidaten-Entity für den Superseded-Check). Hide-Pfad iteriert
   jetzt über `collectVisibilityRelevantNodes()` je Kandidat statt nur über den Kandidaten
   selbst; Restore prüft den Superseded-Guard weiterhin (unveraendert gegenüber R10b/R9g),
   aber jetzt korrekt gegen die Top-Level-Entity (ein Mesh-/Kontur-Kind trägt die
   `Superseded`-Metadaten nie selbst).
3. Neue Helper `setPlanarHighlight()`/`clearPlanarHighlight()` (dieselbe
   `collectVisibilityRelevantNodes()`-Basis) ersetzen alle direkten
   `entity->setTempColor()`/`enableTempColor()`-Aufrufe für Anker-/Zweitklick-Highlights
   (`setAnchor()`, `cancelCurrentGesture()`, `onItemPicked()`s drei Stellen). Die
   Overlay-Entities (Gummiband, Anker-Marker) bleiben unverändert -- eigenständige
   Polylines, kein Facet-Komposit-Problem.

### Erledigt
- **R10g:** `collectVisibilityRelevantNodes()`, `setPlanarHighlight()`/
  `clearPlanarHighlight()`, `HiddenPlaneEntry`-Struktur (Header), Hide-Planes- und
  Highlight-Pfade umgestellt. Build grün, 43/43 Engine-Tests grün (Engine unberührt --
  R10g ist reine qCC_db-Logik).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 43/43 grün (unverändert).

### Nicht automatisch validiert
- Komplette manuelle qCC-Validierung von R10e-R10g steht aus -- siehe aktualisierte
  Prüfliste P1-P5 unten (P4 ist der direkte B14-Nachweis inkl. Highlight-Punkt 2).

### Aktualisierte manuelle Prüfliste (R10e-R10g, nach Neuinstallation)
Vorher: alle laufenden `CloudCompare.exe`-Instanzen schließen, dann
`cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` ausführen.

**P1 (B12, kritischster Punkt):** Ergebnis-Facet erneut kreuzend trimmen (Pick & Trim an
einer dritten Fläche) → Facet wird sichtbar KLEINER; Kontaktkante korrekt. **Bitte bei
diesem Test die neue `[qPlaneRelations] performTrim(): ...`-Logzeile aus der Konsole
mitschicken** (B12 ist noch ungeklärt, siehe R10e-Eintrag -- die Logzeile ist die
vorgesehene nächste Datenquelle).

**P2 (B13):** Trim-Workflow (Wand/Boden/Drittfläche, "Trim both"), danach Facets/gemeinsamen
Parent selektieren, "Update Corners" → Ecken erscheinen an den Trim-Kanten; Konsole zeigt
plausibles "Collected N"; Skip-Meldung ("N edge(s) skipped: source not in selection") nur,
wenn wirklich etwas übersprungen wurde.

**P3 (B13):** Vor dem Trim per Pick Pair gesetzte Kante überlebt den Trim ihrer Flächen und
fließt weiter in die Ecken ein (Redirect greift, "Update Corners" nach dem Trim).

**P4 (B14):** "Hide planes" erfasst Facets vollständig (keine Restfüllung, keine
Restkontur); Restore exakt (inkl. Superseded-Facets bleiben ausgeblendet). Zusätzlich:
Pick-Pair-/Pick-&-Trim-Anker auf einem Facet ist jetzt sichtbar highlighted (vorher
unsichtbar, siehe Befund oben).

**P5:** Regression: Einfach-Trim (Plane→Plane), Verlängern, Trim both aus (Dachsparren),
Pick Pair, Space, ESC-Leiter, R9d-Schutz.

### Nächster Schritt
1. **Johannes führt P1-P5 durch** (nach Schließen aller qCC-Instanzen + Neuinstallation),
   meldet insbesondere die P1-Logzeile zurück (B12-Diagnose) und das P2/P3-Ergebnis
   (B13-Fix-Nachweis).
2. Bei weiteren Befunden: kleine Nachbesserungs-Tasks spezifizieren.
3. B12 bleibt bis zur P1-Logzeilen-Rückmeldung offen -- keine weitere Spekulation vorher.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R10f (Kanten-Provenienz nach Supersession, B13)

### V23 (Code-Nachweis vor der Umsetzung)
`resolveEdgeRelation()` (`qPlaneRelations.cpp`) löst eine gespeicherte Kante ausschließlich
über `kMetaSourceAUniqueId`/`kMetaSourceBUniqueId` gegen `collected` auf --
`PlanarEntityAdapter::collect()` schließt Superseded-Entities aber vollständig aus
(`collectRecursive()` bricht bei `kMetaSuperseded==true` sofort ab). Eine VOR einem Trim
per Pick Pair erzeugte Kante referenziert also nach dem Trim ihrer Fläche(n) eine
UniqueID, die in `collected` nie wieder auftaucht -- `resolveEdgeRelation()` gibt `false`
zurück, die Kante wird stillschweigend übersprungen (kein Log, kein Hinweis vor R10f).
Bestätigt B13 exakt wie vermutet. **Zusatzbefund:** Die Trim-Kontaktkante selbst
(`performTrim()`, Zeilen um `uidTarget`/`uidCutter`) referenziert bereits seit R10b die
ERGEBNIS-Entities (`newTarget` immer, `cutterForEdge = trimBoth ? newCutter :
cutterEntity`) -- Spec-Punkt 1 ("neue Trim-Kontaktkanten referenzieren die
Ergebnis-Entities") war also bereits erfüllt, keine Änderung dort nötig. Der eigentliche
Bug betraf ausschließlich ÄLTERE Kanten (Pick-Pair oder Auto, vor dem Trim erzeugt).

### Umsetzung
1. Neue Funktion `PlanarEntityAdapter::collectSupersessionRedirects()`
   (`PlanarEntityAdapter.h/.cpp`): traversiert die Selektion OHNE den
   Superseded-Filter (eigener `collectRedirectsRecursive()`, paralleler Traversal-Pfad zu
   `collectRecursive()`) und liest `PlaneRelations.TrimSourceUniqueID` von jedem Facet
   (superseded oder nicht) -- liefert die Map `supersededUniqueID -> replacingFacetUniqueID`.
   Dieselbe Duplizierungs-Konvention wie `kMetaSuperseded` (eigenes Literal, kein
   Cross-Layer-Include auf `qPlaneRelations.cpp`s private Konstanten).
2. `resolveEdgeRelation()`/`collectResolvedEdgeRelations()`/
   `rebuildCornersFromExistingEdges()` erhalten einen zusätzlichen
   `supersessionRedirects`-Parameter. Neuer Helper `resolveUniqueIdWithRedirects()`: sucht
   zuerst direkt in `collected`; scheitert das, folgt er der Redirect-Map iterativ (Kette:
   Facet eines Facets), begrenzt auf `kMaxSupersessionRedirectDepth = 16` (Zyklen sind
   strukturell unmöglich -- jede neue Facet-UniqueID entsteht erst NACH der Quelle, die sie
   ersetzt -- die Tiefenbegrenzung ist reine Vorsicht gegen künftige Invarianten-Verletzung).
3. Beide Aufrufer (`computeAndBuildResults()`, `onUpdateCornersRequested()`) bauen die
   Redirect-Map einmalig aus `m_app->getSelectedEntities()` und reichen sie durch.
4. Sichtbares Feedback (Spec-Punkt 3): beide bestehenden Skip-Meldungen ("Update Corners"
   und die interaktive-Kanten-Meldung in "Compute Relations") nennen jetzt den konkreten
   Grund ("source not in selection") statt des vagen "legacy/unresolvable" -- B13 war auch
   ein Feedback-Problem (stilles Nichtstun), jetzt zumindest benannt.

### Erledigt
- **R10f:** `collectSupersessionRedirects()` (Adapter), Redirect-Parameter durch
  `resolveEdgeRelation()`/`collectResolvedEdgeRelations()`/
  `rebuildCornersFromExistingEdges()`, Skip-Meldungen präzisiert. Build grün,
  43/43 Engine-Tests grün (Engine unberührt, R10f ist reine qCC_db-Logik -- kein
  automatisierter Test möglich, wie schon bei R9d, siehe dortige Begründung).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 43/43 grün (unverändert gegenüber R10e).

### Nicht automatisch validiert
- Komplette manuelle qCC-Validierung von R10f steht aus -- siehe aktualisierte P1-P5-Liste
  am Ende dieses Dokuments (P2/P3 sind der direkte Nachweis für B13).

### Nächster Schritt
1. R10g (Hide planes für Komposit-Entities, B14).
2. Danach gesammelte manuelle qCC-Abnahme R10e-R10g (siehe Prüfliste unten).

---

## Eintrag 2026-07-05 — Einzeltask-Session: R10e (Klassifikations-Hypothese B12 widerlegt)

### V20 (Engine-Test, direkt in trimConvexPolygon())
`RelationEngine_TrimConvexPolygon_V20_WindingAndNormalIndependence`
(`tests/test_relation_engine.cpp`): dasselbe MidCross-Rechteck-Szenario (genuine kreuzende
Cutter-Ebene, erwartet Success + 4-Eck + Fläche 4.0) gegen vier Varianten desselben
Punktesatzes gefahren -- CCW-Winding/+Normale, CW-Winding/+Normale, CCW-Winding/-Normale
(Normale UND d gemeinsam invertiert, bleibt dieselbe Ebene), CW-Winding/-Normale. **Alle
vier Varianten clippen korrekt (43/43 Tests grün).** Analytisch nachvollzogen (siehe
Code-Kommentar am Test): Die Klassifikation (`minSigned`/`maxSigned` über alle Vertices)
ist eine reine Mengenoperation über Punkte, unabhängig von deren Array-Reihenfolge; ein
gemeinsames Vorzeichen-Flip von Normale+d spiegelt das gesamte 2D-Bezugssystem
(`buildPlaneFrame`) symmetrisch, kürzt sich in `s = signedSide(p) * keepSign` heraus.
**Hypothese "Klassifikations-/Winding-Bug in trimConvexPolygon() selbst" bereits auf
Formelebene widerlegt, jetzt auch empirisch bestätigt.**

### V22/V22b (Adapter-Pfad, `qPlaneRelationsFacetExperiment`)
Da V20 die Engine selbst freispricht, wurde geprüft, ob der **tatsächliche
`ccFacet::Create()`-Roundtrip** (wie ihn `createTrimmedFacetEntity()`/`fromFacet()` in der
Praxis durchlaufen) etwas anderes liefert als ein direkt konstruierter Testfall --
`ccFacet::createInternalRepresentation()` rekonstruiert die Kontur-Punkte über eine
INTERN von `Yk.projectPointsOn2DPlane()` berechnete 2D-Basis (`m_center`, `X`, `Y`), die
das explizit übergebene `planeEquation` NICHT für diese Rekonstruktion heranzieht (nur für
`m_planeEquation` selbst) -- ein potenzieller Diskrepanzpunkt, der in V20 nicht abgedeckt war.
- **V22** (`runV22FacetRetrimReproduction()`, neu in `experiments/facet_experiment.cpp`):
  Rechteck x,y in [-2,2]x[-1,1] mit explizitem `planeEquation=(0,0,1,0)` (wie in
  `createTrimmedFacetEntity()`) durch `ccFacet::Create()` geschickt, Kontur zurückgelesen
  (`fromFacet()`-Logik inline nachgebaut), gegen denselben MidCross-Cutter erneut
  getrimmt. **Ergebnis: Success, Fläche 4.0 -- korrekt geklippt.**
- **V22b** (`runV22bChainedFacetRetrimReproduction()`): realistischere Verkettung --
  Rechteck → erster Trim (Diagonal-Cutter, 5-Eck) → Roundtrip durch `ccFacet::Create()`
  (identisch zu `createTrimmedFacetEntity()`) → zweiter Trim an einem echten kreuzenden
  Cutter (y=0, obere Hälfte behalten). **Ergebnis: Success, 4-Eck, alle Punkte y>=0 --
  korrekter, sichtbarer Shrink.** Genau der B12-Workflow ("Ergebnis-Facet erneut
  kreuzend trimmen"), headless nachgebaut, funktioniert einwandfrei.
- Neue CMake-Verdrahtung für die Reproduktion: `experiments/CMakeLists.txt` kompiliert jetzt
  zusätzlich `../src/RelationEngine.cpp` mit ins Experiment (CC-frei, gleiches Muster wie
  `tests/CMakeLists.txt`), damit das Experiment `trimConvexPolygon()` direkt aufrufen kann,
  ohne die qCC_db-freie Testsuite zu verletzen.

### Fazit: B12-Hypothese "Klassifikationsbug beim Trimmen von Facet-Polygonen" widerlegt
Weder die Engine selbst (V20) noch der reale `ccFacet::Create()`-Roundtrip (V22/V22b, auch
verkettet) reproduzieren den gemeldeten Fehler. Gemäß Kickoff-Spec ("Falls ALLE Varianten
korrekt clippen: Hypothese widerlegt → stoppen") wurde **keine Änderung an
`trimConvexPolygon()` oder `PlanarEntityAdapter` vorgenommen** -- eine Kanonisierungs-
"Lösung" hätte hier keinen realen Defekt behoben, nur Code-Rauschen erzeugt.

**Statt Blindflug:** ein dauerhafter Diagnose-Log in `performTrim()`
(`qPlaneRelations.cpp`, Präfix `"[qPlaneRelations]"`) protokolliert bei jedem Pick & Trim
den Boundary-Punktezahl von Ziel/Cutter, den Trim-Status und die resultierende
Polygongröße -- damit der nächste reale B12-Repro-Versuch in qCC direkt zeigt, ob (a) die
tatsächlich eingelesene Zielkontur überhaupt so viele Punkte hat wie sichtbar, (b) der
Status wirklich `Success` ist, und (c) die Ausgabegröße kleiner als die Eingabegröße ist
(ein unveränderter Output bei "Success" wäre der eigentliche Hinweis, dass die Engine den
Extend-statt-Clip-Zweig nimmt -- was headless nicht reproduzierbar war, könnte an einer
Eigenheit der REALEN Szene liegen: Maßstab/Einheiten, tatsächliche Nicht-Konvexität der
Kontur durch Toleranz-Rauschen, ein falsch aufgelöstes Picking-Ziel/-`keepPoint`, oder
etwas Session-lokales). **B12 bleibt offen, aber nicht mehr blind** -- die Diagnose-Zeile
ist die vorgesehene nächste Datenquelle, keine weitere Spekulation vor dem nächsten
qCC-Repro-Versuch.

### Erledigt
- **R10e:** V20 (Test, dauerhaft in der Suite), V22/V22b (Experiment-Erweiterung, dauerhaft),
  Diagnose-Log in `performTrim()`. Kein Engine-/Adapter-Code geändert (Befund: kein
  Defekt dort gefunden). Build grün, 43/43 Tests grün.

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut (inkl. Diagnose-Log).
- `qPlaneRelationsTests.exe`: 43/43 grün (42 Bestand + 1 neuer V20-Test).
- `qPlaneRelationsFacetExperiment.exe`: headless ausgeführt, V22/V22b-Ausgabe wie oben
  dokumentiert (beide Male korrekter Shrink, kein Bug reproduziert).

### Nicht automatisch validiert / offen
- B12 selbst bleibt ungeklärt -- die nächste qCC-Sitzung muss den Pick-&-Trim-Vorgang, der
  B12 auslöste, wiederholen und die neue `[qPlaneRelations] performTrim(): ...`-Logzeile
  aus der Konsole mitschicken/zurückmelden. Ohne diese Live-Daten ist eine weitere
  Diagnose reine Spekulation.

### Nächster Schritt
1. R10f (Kanten-Provenienz nach Supersession, B13) wie im Kickoff spezifiziert.
2. R10g (Hide planes für Komposit-Entities, B14) danach.
3. B12: bei Gelegenheit der nächsten qCC-Sitzung die Diagnose-Zeile aus einer echten
   Re-Trim-Reproduktion einsammeln, dann gezielt weiterverfolgen -- nicht vorher raten.

---

## Eintrag 2026-07-05 — Abnahmeergebnis R10d (Johannes) + Befunde B12-B14, Kickoff R10e-R10g

### Abnahmeergebnis R10d-Prüfliste (Johannes)
**P1/P2/P3/P8 bestanden.** P7 spec-konform bestätigt. **P4-Klärung:** `WouldVanish` ist
interaktiv strukturell unerreichbar — der Behalten-Punkt liegt beim Pick & Trim immer auf
dem Zielpolygon selbst, daher kann das Zielpolygon nie vollständig auf der
Wegschneide-Seite liegen. Der Engine-Test (`trimConvexPolygon` direkt) deckt den
`WouldVanish`-Status bereits ab; P4 wird aus der manuellen Prüfliste gestrichen und gilt
als "erfüllt by design" (kein interaktiver Nachweis nötig/möglich).

Drei neue Befunde:

**B12 (aus P5):** Ein Ergebnis-Facet wird beim erneuten Trimmen nie kleiner — kreuzende
Schnitte verändern es nicht (nur die Kontaktkante erscheint zusätzlich), Verlängerungen
funktionieren dagegen. Arbeitshypothese: Klassifikations-Bug beim Trimmen von
Facet-Konturen (Winding/Normalenrichtung), siehe R10e unten.

**B13 (aus P6):** "Compute Relations"/"Update Corners" nach Trims erzeugt nichts (keine
spürbare Rechenzeit, keine Ecken). Verdacht: Alt-Kanten referenzieren die UniqueIDs der
inzwischen Superseded-Quellen und sind nicht mehr auflösbar; zusätzlich könnte die
Selektion des Users noch die alten Quellen umfasst haben (`collect()` dadurch leer). Siehe
R10f unten.

**B14:** "Hide planes" blendet ccPlanes aus, Trim-Facets jedoch nicht — deren sichtbare
Geometrie (Polygon-Mesh, Kontur-Polyline) sind Kinder des Facets, und Sichtbarkeit vererbt
sich in CC nicht automatisch auf Kinder (kein rekursives `setVisible`). Siehe R10g unten.

**Beobachtung (kein Bug):** Facets rendern gestippelt/transparent — das ist die
reproduzierte ccFacet-Standardoptik (`enableStippling` im nachgebauten Mesh-Pfad, siehe
R10d). Als Doku-Notiz festgehalten; eine "Opaque facets"-Option wandert in den Backlog
(`projectPlan.md`).

### Nächster Schritt
R10e → R10f → R10g gemäß Kickoff-Prompt, je ein Commit, Reihenfolge verbindlich.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R10d (Mesh-Füllung + Pickbarkeit der Trim-Facets)

### Abnahmebefund R10c (Johannes, Ausgangslage dieser Session)
**B11 (P1, weiterhin Blocker):** Nach dem R10c-Fix sind die KONTUREN der getrimmten Facets
sichtbar, die Flächenfüllung (Mesh) jedoch nicht -- kein Weg gefunden, sie einzublenden.
Folgeproblem: Ergebnis-Facets sind nicht pickbar, erneutes Verschneiden (P5) ist damit
unmöglich. Eigenschaften-Reiter zeigt `Surface=0` (bekannter Totcode-Befund aus R10-V0,
kein Diagnosesignal) und einen plausiblen RMS (~4.5e-08) -- die Facet-Konstruktion an sich
lief also durch.

### Verifikationsbefunde V17-V19 (vor jeder Umsetzung erhoben)

**V17 (Experiment-Erweiterung, empirisch):** `qPlaneRelationsFacetExperiment` um
`printMeshAndChildStatus()` erweitert (Mesh-Zeiger + Dreiecksanzahl, Kontur-Zeiger +
Punktzahl, je Kind/Enkelkind `className`/`visible`/`enabled`/`display`). Headless-Lauf,
alle drei R10-V0-Szenarien: **`polygon mesh = NULLPTR` in allen drei Szenarien**,
Kontur-Polyline dagegen immer vorhanden und korrekt (`visible=1 enabled=1`). Facet selbst
`visible=1 enabled=1`, Kontur-Punkte-Wolke bewusst `visible=0` (Datenhalter, keine
Regression). **Bestätigt die B11-Arbeitshypothese direkt:** Die R10-V0-Spec hatte nie
geprüft, ob ein Mesh überhaupt entsteht -- nur Kontur-Treue. Rohausgabe (Auszug,
Szenario 1):
```
polygon mesh = NULLPTR
contour polyline = present (5 point(s))
facet itself: visible=1 enabled=1 display=0000000000000000
  child[0] 'Contour points' (className=class ccPointCloud): visible=0 enabled=1 display=...
    grandchild[0] 'Contour' (className=class ccPolyline): visible=1 enabled=1 display=...
```

**V18 (Build-Flag + Code-Pfad):** `CloudCompare-build/CMakeCache.txt`:
`CCCORELIB_USE_CGAL:BOOL=OFF` in diesem Build. `Delaunay2dMesh::Available()`
(`libs/qCC_db/extern/CCCoreLib/src/Delaunay2dMesh.cpp:36-43`) ist direkt an
`CC_CORE_LIB_USES_CGAL_LIB` gekoppelt (nur gesetzt, wenn `CCCORELIB_USE_CGAL=ON` --
`libs/qCC_db/extern/CCCoreLib/CMakeLists.txt:179-203`) und liefert ohne CGAL `false`.
`ccFacet::createInternalRepresentation()` (`ccFacet.cpp:310`) prüft
`if (!hullPointsVector.empty() && CCCoreLib::Delaunay2dMesh::Available())` -- bei `false`
wird der **gesamte** Mesh-Bau-Block übersprungen, **ohne jegliches Log/Warning**
(bestätigt "stiller Teilerfolg", keine Fehlerrückgabe von `Create()` selbst). Bewusst
**nicht** als Teil dieses Tasks behoben: Build auf CGAL umzustellen hat
Deployment-Implikationen (zusätzliche Laufzeitabhängigkeit, Lizenzfragen je nach
CGAL-Komponente) -- als Option im Backlog vermerkt, nicht umgesetzt.

**V19 (Picking-Codepfad):** `ccGLWindowInterface::startCPUBasedPointPicking()`
(`libs/qCC_glWindow/src/ccGLWindowInterface.cpp:2625-2647`): im
`ent->isKindOf(CC_TYPES::MESH)`-Zweig wird bei einem Treffer `nearestEntity = mesh;`
gesetzt -- **das `ccMesh`-Kind selbst**, nicht dessen Eltern-`ccFacet`. Ein Pick auf die
gefüllte Fläche eines Facets liefert also `PickedItem::entity` = die `ccMesh`-Instanz;
`qPlaneRelations::onItemPicked()`s bisherige `isKindOf(PLANE) || isA(FACET)`-Prüfung
verwirft das als ungültig -- **bestätigt B11s Pickbarkeits-Folgeproblem** unabhängig vom
Mesh-Fehlen selbst (auch mit CGAL-Mesh wäre ein Klick auf die Flächenfüllung ohne
Eltern-Aufstieg gescheitert, nur ein Klick exakt auf die Kontur-Polyline hätte zufällig
funktioniert, da `ccPolyline`-Treffer denselben Mechanismus über den `LABEL_2D`/Punkt-Zweig
nicht durchlaufen -- in der Praxis aber unzuverlässig).

### Umsetzung (gewählter Weg, mit Begründung)
1. **Mesh-Fix (Fall A bestätigt):** `ccFacet` bietet einen öffentlichen Setter
   `setPolygon(ccMesh*)` (`ccFacet.h:154-157`, reiner Zeiger-Setter, kein `addChild()`/keine
   Display-/Sichtbarkeits-Logik) -- genutzt statt einer selbstgebauten Nebenstruktur, damit
   `getPolygon()` für jeden Aufrufer (Adapter, spätere Sessions) konsistent bleibt. Neuer
   Helper `ensureFacetPolygonMesh()`: Fächer-Triangulation (`0,i,i+1`) über
   `facet->getContourVertices()` -- exakt, weil `trimConvexPolygon()`s Ausgabepolygon per
   Konstruktion konvex ist. Baut Normalen-/Sichtbarkeits-/Lock-Zustand identisch zum
   CGAL-eigenen Pfad in `ccFacet::createInternalRepresentation()` nach (ein gemeinsames
   Dreiecks-Normal über `ccNormalVectors::GetNormIndex()`, `enableStippling`, `showNormals`,
   `contourVertices->addChild(mesh)`), No-op falls bereits ein Mesh existiert (CGAL-Build --
   ersetzt nie ein vorhandenes Mesh). Aufgerufen in `createTrimmedFacetEntity()` direkt nach
   `ccFacet::Create()`, VOR dem später folgenden `setDisplay_recursive()`-Aufruf (R10c) --
   das neue Mesh-Kind existiert dadurch bereits, wenn die Display-Propagation läuft, keine
   zusätzliche Display-Sonderbehandlung nötig.
2. Fall B (Mesh vorhanden) trat nicht ein -- V17 bestätigte eindeutig Fall A, kein
   Rendering-spezifischer Fix nötig.
3. **Picking-Fix:** neuer Helper `resolveFacetAncestor()` -- begrenzter Eltern-Aufstieg
   (`kFacetAncestorSearchDepth = 3`, deckt `mesh -> contourVertices -> facet` ab) bis zum
   nächsten `isA(FACET)`-Vorfahren. In `onItemPicked()` direkt nach dem Lesen von
   `pickedItem.entity` angewendet, bevor `validPlanar`/`hitPointCloud` geprüft werden --
   der 3D-Pickpunkt (`p3D`) bleibt unverändert der originale Treffer­punkt (nur `entity`
   wird ggf. auf den Facet-Vorfahren angehoben).
4. **`PlanarEntityAdapter::fromFacet()`-Verifikation:** geprüft, nicht angenommen -- die
   Funktion liest ausschließlich `facet->getContour()` (Polyline) und
   `facet->getPlaneEquation()`; beide sind vom Mesh-Fehlen/-Vorhandensein komplett
   unabhängig und funktionierten bereits vor diesem Fix korrekt. Kein Code-Änderungsbedarf
   -- der P5-Blocker war ausschließlich das Picking-Problem (V19), nicht der Adapter.
5. Die V17-Mesh-/Kind-Statusprüfungen bleiben dauerhaft im Experiment-Target (Lehre aus der
   R10-V0-Spec-Lücke: Mesh-Existenz künftig immer mitprüfen, nicht nur Kontur-Treue).

### Erledigt
- **R10d:** `ensureFacetPolygonMesh()` + `resolveFacetAncestor()` implementiert (siehe oben),
  `qPlaneRelationsFacetExperiment` um `printMeshAndChildStatus()` erweitert (bleibt
  dauerhaft). Build grün, 42/42 Engine-Tests grün (Engine unberührt). Commit `19288e22`
  (Doku-Commit für B11 separat: `e3b86d02`).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsFacetExperiment` neu gebaut, headless ausgeführt: bestätigt
  `polygon mesh = NULLPTR` vor dem Fix (V17-Rohausgabe oben) -- **nach** dem Fix nicht
  erneut per Experiment gegengeprüft (der Fix sitzt in `qPlaneRelations.cpp`, nicht in
  `ccFacet` selbst, das Experiment testet nur `ccFacet::Create()` pur; die Wirksamkeit des
  Fixes ist daher ausschließlich über die anstehende manuelle qCC-Prüfliste nachweisbar,
  nicht per Experiment).
- `qPlaneRelationsTests.exe`: 42/42 grün (Engine unberührt).

### Nicht automatisch validiert / Blocker
- Komplette manuelle qCC-Validierung von R10d steht aus -- **die komplette P1-P8-Prüfliste
  aus dem R10b-Eintrag unten bleibt unverändert gültig** und ist nach diesem Fix
  vollständig zu durchlaufen (P1 zuerst als direkter Nachweis, dass die Facets jetzt
  gefüllt/sichtbar UND pickbar sind; danach insbesondere P5 -- Re-Trim eines
  Ergebnis-Facets -- als direkter Nachweis des Picking-Fixes).
- Vor der Abnahme: **alle laufenden `CloudCompare.exe`-Instanzen schließen**, dann
  `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` erneut
  ausführen (derselbe Blocker wie in den beiden vorherigen Einträgen -- Datei kann durch
  laufende Prozesse gesperrt sein).

### Offen
- P1-P8 (siehe R10b-Eintrag unten) komplett offen, jetzt mit dem R10d-Fix erneut
  durchzuführen.
- CGAL-Umstieg als Alternative zur Fächer-Triangulation bewusst nicht umgesetzt (siehe
  V18) -- Backlog-Kandidat, falls künftig konkav zu triangulierende Facets nötig werden
  (unsere Trim-Polygone sind aber immer konvex, Fächer bleibt exakt).

### Nächster Schritt
1. **Johannes schließt alle qCC-Instanzen, installiert neu, führt P1-P8 durch** (P1 zuerst,
   dann besonders P5 als Nachweis für den Picking-Fix).
2. Bei weiteren Befunden: kleine Nachbesserungs-Tasks spezifizieren.

---

## Eintrag 2026-07-05 — Einzeltask-Session: R10c (Sichtbarkeits-Fix für Trim-Facets)

### Abnahmebefund R10b (Johannes, Ausgangslage dieser Session)
**B10 (P1, Blocker):** Nach Pick & Trim ("Trim both") verschwinden die Quellflächen
erwartungsgemäß und die Kontaktkante erscheint korrekt, aber die neuen getrimmten Facets
sind unsichtbar -- im DB-Tree vorhanden, jedoch weder über den Tree-Haken noch über die
Visible-Property einblendbar (die Quellfläche lässt sich über Visible einblenden, das
Facet nicht). Restliche Prüfpunkte P2-P8 der R10b-Prüfliste wurden deshalb zurückgestellt.

### Verifikationsbefunde V14-V16 (vor jeder Umsetzung erhoben)

**V14 (Sichtbarkeits-/Lock-Zustand von ccFacet::Create()):** Am Code geprüft
(`libs/qCC_db/src/ccFacet.cpp`): Der `ccFacet`-Konstruktor selbst setzt bereits
`setVisible(true); lockVisibility(false);` (`ccFacet.cpp:48-49`) -- die R10b-eigenen,
redundanten Aufrufe derselben Setter in `createTrimmedFacetEntity()` sind also unschädlich,
aber überflüssig (keine Regression, kein Fix-Beitrag). `createInternalRepresentation()`
setzt zudem `m_contourPolyline->setVisible(true)` (`ccFacet.cpp:273`) und
`m_polygonMesh->setVisible(true)` (`ccFacet.cpp:328`) explizit -- **die eigentlich
sichtbare Geometrie (Kontur-Polyline, 2D-Mesh) ist von Haus aus visible=true, nicht
gesperrt.** Nur die beiden Träger-Wolken (`m_contourVertices`, `m_originPoints`) sind
bewusst `setVisible(false)`/`setEnabled(false)` -- das ist Absicht (reine Datenhalter, sollen
nie selbst sichtbar sein), kein Bug. **Ergebnis: Die B10-Arbeitshypothese ("dieselbe
Bug-Klasse wie V2/R9c", also gesperrte Sichtbarkeit) ist durch den Code widerlegt** -- weder
das Facet selbst noch seine sichtbarkeitsrelevanten Kinder sind gesperrt oder unsichtbar
initialisiert.

**V15 (qFacets-Referenzmuster):** `qFacets.cpp` erzeugt alle Facets einzeln per
`ccFacet::Create()` und hängt sie per `ccGroup->addChild(facet)` in eine noch **nicht** in
die DB eingehängte Gruppe (`qFacets.cpp:595`); **erst danach, ein einziges Mal für die
gesamte fertige Gruppe**, folgt `m_app->addToDB(group)` (`qFacets.cpp:344`). Zu diesem
Zeitpunkt hat `group` noch kein Display (`getDisplay() == nullptr`, sie wurde nie zuvor
angehängt) -- `MainWindow::addToDB()`s eigener Fallback
(`if (!obj->getDisplay()) obj->setDisplay_recursive(activeWin);`, `mainwindow.cpp:10557-10563`)
greift daher für den **kompletten** Teilbaum (Gruppe + alle Facets + deren Mesh/Kontur/
Wolken-Kinder) in einem Rutsch.

**V16 (Display-Vererbung über den R10b-`addChild`-Pfad, DER tatsächliche Befund):**
`ccHObject::addChild()` (`ccHObject.cpp:409-427`) setzt Display **nur einstufig**:
`if (!child->getDisplay()) child->setDisplay(getDisplay());` -- **nicht**
`setDisplay_recursive()`. R10bs `createTrimmedFacetEntity()` hängt das frisch erzeugte
Facet über `attachResultsRoot(facet, sourceEntity->getParent())` in einen Parent ein, der
bereits ein Display besitzt (die Szene ist ja bereits offen) -- `addChild()` setzt dadurch
das Display **nur auf das Facet-Objekt selbst**, NICHT rekursiv auf dessen bereits VOR dem
Einhängen existierende Kinder (`m_contourPolyline`, `m_polygonMesh`, `m_contourVertices`,
ggf. `m_originPoints` -- die `ccFacet::Create()` beim Bau bereits angelegt hat, *bevor* das
Facet selbst je ein Display hatte). Direkt danach ruft `attachResultsRoot()` noch
`m_app->addToDB(facet)` auf -- deren eigener rekursiver Fallback
(`if (!obj->getDisplay())`) greift aber **nicht mehr**, weil das Facet durch `addChild()`
bereits ein (nicht-null) Display hat. Ergebnis: Facet selbst zeichnet (der Draw-Aufruf
erreicht es), aber seine tatsächlich sichtbare Geometrie (Kontur-Polyline, 2D-Mesh) bleibt
mit `m_currentDisplay == nullptr` zurück. `ccHObject::draw()`s Sichtbarkeits-Gate
(`ccHObject.cpp:766`: `drawInThisContext = ((m_visible || m_selected) &&
m_currentDisplay == context.display)`) verwirft die Kinder deshalb **unabhängig vom
`m_visible`-Wert** -- exakt der beobachtete Effekt (Tree-Haken/Visible-Property ändern
`m_visible`, das reicht aber nicht, weil `m_currentDisplay` nie mit dem Fenster
übereinstimmt). **Erklärt zugleich, warum die Kontaktkante (ein einzelnes
`ccPolyline`-Objekt ohne separat gezeichnete Kind-Geometrie -- es zeichnet seine eigenen
Punkte direkt aus der internen Vertex-Referenz, die Kind-Wolke wird nicht separat
durchlaufen) korrekt erscheint, während das zusammengesetzte Facet (Mesh + Kontur als
eigenständig traversierte Kind-`ccHObject`s) es nicht tut.**

**Korrigierte Diagnose (Regel 8, AGENTS.md):** Kein Sichtbarkeits-/Lock-Bug (V14), sondern
ein **Display-Propagations-Bug**, verursacht durch die Kombination aus R10bs
"erst parenten, dann addToDB()"-Muster (`attachResultsRoot()`, eigentlich für leere
Ergebnis-Gruppen gedacht, siehe R9c/`makeResultsGroup()`) und `ccFacet::Create()`s
Eigenheit, seinen Kind-Teilbaum bereits VOR jeder Display-Zuweisung fertig aufzubauen --
im Gegensatz zu qFacets' Muster (V15), das den gesamten Teilbaum unangehängt lässt, bis ein
einziger `addToDB()`-Aufruf am Ende die rekursive Zuweisung übernimmt.

### Erledigt
- **R10c:** `createTrimmedFacetEntity()` ruft nach `attachResultsRoot(facet, ...)`
  zusätzlich `facet->setDisplay_recursive(sourceEntity->getDisplay())` auf (nur falls
  `sourceEntity` ein Display hat -- praktisch immer der Fall, da die Quellfläche bereits
  gepickt werden konnte). Schließt exakt die in V16 gefundene Lücke, ohne
  `attachResultsRoot()` selbst anzufassen (die leeren Ergebnis-/Interactive-Gruppen sind
  von diesem Bug nicht betroffen, siehe V16 -- kein Sichtbarkeits-/Lock-Loop nötig, V14
  zeigt bereits korrekten Zustand). Kein Redundant-Fix an Trim-Geometrie, Superseded-Logik
  oder Kantenerzeugung (Befund bestätigt: diese Teile funktionieren bereits). Commit
  folgt (siehe unten).

### Automatisch validiert
- `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 42/42 grün (Engine unberührt).

### Nicht automatisch validiert
- Komplette manuelle qCC-Validierung von R10c steht aus -- die **komplette P1-P8-Prüfliste
  aus dem vorherigen R10b-Eintrag unten bleibt unverändert gültig** und muss nach diesem
  Fix vollständig durchlaufen werden (P1 zuerst, da B10 dort auftrat).
- Vor der Abnahme: **alle laufenden `CloudCompare.exe`-Instanzen schließen**, dann
  `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` erneut
  ausführen (derselbe Blocker wie im vorherigen Eintrag -- Datei war beim letzten Versuch
  durch laufende Prozesse gesperrt).

### Offen
- P1-P8 (siehe R10b-Eintrag unten) komplett offen, jetzt mit dem R10c-Fix erneut
  durchzuführen.

### Nächster Schritt
1. **Johannes schließt alle qCC-Instanzen, installiert neu, führt P1-P8 durch** (P1 zuerst
   als direkter Nachweis, dass B10 behoben ist).
2. Bei weiteren Befunden: kleine Nachbesserungs-Tasks spezifizieren.

---

## Eintrag 2026-07-05 — Batch-Session: Schritt 0 + R9l + R10a + R10b (Fortsetzung, Abschluss)

### Erledigt
- **R9l:** Eintritts-Zähler-Log (`onComputeRequested() entry #N`) samt
  `m_computeRequestCounter` und Doku-Kommentar entfernt. Ergebnis-Zusammenfassung
  (`computeAndBuildResults() done: ...`) bleibt als regulärer Log ohne
  `"[PlaneRelations]"`-Diagnose-Präfix (jetzt `"[qPlaneRelations]"`, konsistent mit den
  übrigen Logs der Klasse). Build grün, 32/32 Tests grün. Commit `1eff61bb`.
- **R10a (`RelationEngine::trimConvexPolygon()`, CC-frei):** Neue Funktion + `TrimStatus`/
  `TrimResult` in `RelationEngine.h`. Fallunterscheidung exakt nach Spec (Clip via
  Sutherland-Hodgman gegen eine Halbebene; Verlängern via Projektion der
  linienrichtungs-extremalen Punkte + 2D-Konvexhülle/Monotone-Chain; WouldVanish;
  Parallel; AmbiguousSide). 10 neue Tests (Mid-Cross beide Seiten, Diagonal-Cross
  Pentagon/Dreieck, Verlängern, WouldVanish, Parallel, AmbiguousSide, Retrim, Quad→Dreieck),
  alle 32 Bestandstests unverändert grün (42/42 gesamt). Negativ-Nachweis: AmbiguousSide-Gate
  probeweise deaktiviert (`if (false && ...)`) → genau der zugehörige Test schlägt fehl
  (41/42) → zurückgestellt, wieder 42/42, dann committet. Commit `6e53cb5e`.
- **R10b (Interaktiver Modus "Pick & Trim"):** V13 zuerst verifiziert (siehe Befunde).
  Neuer Button "Pick & Trim (Esc)" + Checkbox "Trim both" (Default an), gegenseitiger
  Ausschluss mit Pick Pair (Aktivieren des einen beendet den anderen sauber via
  `stopInteractiveMode()` + `startInteractiveMode(trimMode)`), Space bleibt exklusiv Pick
  Pair. Gemeinsamer Zustandsautomat (`m_isTrimMode`-Flag) für Anker/Highlight/Gummiband/
  ESC-Leiter/PickingHub-Listener -- `onItemPicked()` verzweigt nur beim Gesten-Abschluss
  (Klick 2) zwischen `computeForcedEdge()` (Pick Pair) und der neuen `performTrim()` (Pick &
  Trim). `performTrim()`: beide Trims aus den Original-Geometrien (Reihenfolge-unabhängig),
  atomarer Abbruch bei jedem Nicht-Success-Status (keine Szenenänderung), `ccFacet::Create()`
  je getrimmter Fläche (Plan A, R10-V0, expliziter `planeEquation`-Parameter statt Refit),
  Platzierung als Geschwister der Quelle (`attachResultsRoot()` wiederverwendet), Quelle
  `setVisible(false)` + `PlaneRelations.Superseded=true` (nie gelöscht). Kontaktkante:
  vereinigtes Segment beider Trims (`unionSegmentOnLine()`), nur wenn für das Paar (nach
  UniqueID, in beide Richtungen) noch keine existiert. Superseded-Handling:
  `PlanarEntityAdapter::collect()` überspringt Superseded-Entities (ein Fix an einer
  einzigen Stelle deckt automatisch sowohl "Compute Relations"/"Update Corners" als auch
  beide Hide-Checkboxen ab, da alle denselben `collect()`-Pfad nutzen); zusätzlich
  `restorePlanarCandidates()` überspringt beim Wiederherstellen Einträge, die inzwischen
  Superseded sind (Schutz gegen den in der Spec benannten Checkbox-Konflikt, siehe Befunde).
  Build grün, 42/42 Tests grün (Engine unverändert). Commit `4585d4a7`.

### Automatisch validiert
- Nach R9l/R10a/R10b jeweils `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe`: 42/42 grün nach jedem der drei Tasks (32 Bestand + 10 neue
  R10a-Tests).
- R10a-Negativ-Nachweis erbracht (siehe oben).

### Nicht automatisch validiert / Blocker
- **`cmake --install` in dieser Session fehlgeschlagen** (`Permission denied` beim Kopieren
  von `qPlaneRelations.dll`) -- zwei `CloudCompare.exe`-Prozesse liefen zum Zeitpunkt des
  Installationsversuchs (PIDs 26008/37256), die die DLL gesperrt hielten. Kein Code-Fehler.
  **Johannes muss vor der manuellen Abnahme alle laufenden qCC-Instanzen schließen und dann
  `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` erneut
  ausführen.**
- Komplette manuelle qCC-Validierung von R10a/R10b steht aus -- siehe Prüfliste P1-P8 unten.
  Insbesondere P1 (Wand/Boden, Trim both) und P4 (Fehlklick-Schutz) sind die fachlich
  kritischsten Nachweise.

### Befunde

**V13 (Pick-Pair-Zustandsautomat, Struktur für den zweiten Modus):** Der bestehende
Zustandsautomat (`m_interactiveModeActive`, `m_hasAnchor`, `m_anchorEntity`,
`m_anchorPoint3D`, Overlay-Entities, `m_escapeFilterWidget`, `m_interactiveWindow`,
`m_previousInteractionMode`) ist bereits vollständig modusunabhängig: Anker/Highlight/
Gummiband/ESC-Leiter/PickingHub-Listener kennen den fachlichen Zweck der Geste nicht, nur
`onItemPicked()`s Erfolgspfad (Klick 2) enthält modus-spezifische Logik. Ein zweites,
paralleles Membersatz-Set hätte reine Duplikation bedeutet. Gewählt: **ein einziges
`bool m_isTrimMode`-Flag**, das `startInteractiveMode(bool trimMode)` setzt und das
`onItemPicked()` erst ganz am Ende (Gesten-Auflösung) abfragt -- exakt die in der Aufgabe
vorgeschlagene "gemeinsamer Listener mit Modus-Flag"-Struktur. Zusätzlicher Bonus: der
Anker-Klick-Punkt (`m_anchorPoint3D`, ohnehin für das Gummiband gespeichert) ist für Pick &
Trim bereits exakt der benötigte Behalten-Punkt der Zielfläche -- kein zusätzlicher
Zustand nötig.

**R10a-Numerik-Entscheidungen (dokumentiert, nicht erneut herzuleiten):**
- Quasi-parallel-Gate: identisch zu `computePairRelation()`/`computeForcedEdge()`
  (`params.parallelAngleToleranceDeg` auf den gefalteten Normalenwinkel) -- das ist die in
  der Spec gemeinte "bestehende Degeneriertheits-Schwelle", keine neue Konstante.
  Bewusst dupliziert statt refaktoriert (R9a-Präzedenzfall: validierten Code nicht
  anfassen).
- AmbiguousSide-Gate und Crossing-Erkennung (Fall a vs. b vs. c) nutzen beide
  `kExtensionEpsilon` (bereits vorhandene "liegt exakt auf der Grenze"-Toleranz aus R5/R7,
  1e-9 in realen Längeneinheiten) -- keine neue Toleranzkonstante eingeführt.
- Verlängern (Fall b): die zwei linienrichtungs-extremalen Polygonpunkte werden über ihren
  Linienparameter-**Wert** (nicht über einen bestimmten Vertex-Index) bestimmt --
  Gleichstände (z. B. eine Kante exakt parallel zur Schnittlinie) sind dadurch
  unproblematisch, da die projizierte Position nur vom t-Wert abhängt, nicht davon, welcher
  gebundene Vertex ihn geliefert hat. Neue Punkte werden per 2D-Konvexhülle (Andrew
  Monotone Chain) mit dem Ursprungspolygon vereinigt; kollineare Punkte (z. B. ein
  Originalpunkt, der nach der Verlängerung auf der neuen Kante liegt) werden dabei
  automatisch aus der Vertexliste entfernt -- geometrisch weiterhin "enthalten" (auf der
  Kante), nur kein eigener Eckpunkt mehr (mit `polygonBoundaryContainsPoint()` statt
  `polygonContainsPointNear()` in den betroffenen Tests geprüft).
- Degenerierte Ergebnisse (< 3 verbleibende Vertices nach Duplikat-Bereinigung, oder < 2
  Kontaktpunkte) werden auf `WouldVanish` abgebildet -- dokumentierte Vereinfachung, kein
  eigener Statuscode für "geometrisch nichts Sinnvolles übrig".
- `ccFacet::Create()` erhält den expliziten `planeEquation`-Parameter (Quellflächen-Normale/
  -d) statt eines Refits -- das Polygon liegt bereits exakt in dieser Ebene (Plan A,
  R10-V0), ein Refit wäre unnötiges Rauschen. `transferOwnership=true` (qFacets-Muster,
  `qFacets.cpp:540`) statt `false` wie im R10-V0-Experiment -- Produktivcode muss die Cloud
  nicht selbst verwalten.

**R10b Superseded/Hide-Checkbox-Konflikt (Spec-Punkt 5, geprüft):** Ein Konflikt ist
denkbar, wenn eine Fläche VOR dem Trim bereits über "Hide planes" ausgeblendet und in
`m_hiddenPlanesPreviousVisibility` gemerkt wurde (mit `previousVisibility=true`) und DANACH
getrimmt/superseded wird -- ein bloßes Herausfiltern in `collect()` hätte das bereits
gemerkte Listenelement nicht betroffen, und ein späteres Abwählen der Checkbox hätte die
Quelle fälschlich wieder sichtbar gemacht. Behoben durch einen zusätzlichen Guard direkt in
`restorePlanarCandidates()` (überspringt Einträge, deren Entity inzwischen
`Superseded==true` trägt), nicht nur durch den `collect()`-Filter allein. `hideObstructingClouds()`/
`restoreObstructingClouds()` (Punktwolken) brauchen keinen analogen Guard -- nur Flächen/
Facets werden je superseded, nie Punktwolken.

### Offen
- Manuelle qCC-Abnahme von R9l/R10a/R10b komplett offen -- Prüfliste P1-P8 unten.
- Kosmetik-Backlog aus früheren Sessions (Statuszeilen-Umlaute, Gummiband-Strichelung,
  Makro-UIX) weiterhin zurückgestellt, unverändert durch diese Session.

### Kompakte qCC-Prüfliste für Johannes (R9l/R10a/R10b)

Vorher: **alle laufenden `CloudCompare.exe`-Instanzen schließen** (siehe Blocker oben),
dann `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` ausführen
(`PLUGIN_STANDARD_QPLANE_RELATIONS=ON` muss gesetzt sein).

**P1 (kritischster Punkt):** Wand/Boden-Szenario, "Trim both" an -- beide Flächen
terminieren an der Linie, Behalten-Seiten entsprechen den Markern, sofort sichtbar ohne
Zoom.

**P2:** Dachsparren-Fall -- "Trim both" aus, Seitenfläche→Dachfläche: Dachfläche
unangetastet, mehrere Seitenflächen nacheinander an derselben Dachfläche trimmen.

**P3:** Verlängern -- zwei Flächen mit Lücke (Linie außerhalb beider): beide wachsen bis
zur Linie.

**P4:** Fehlklick-Schutz -- Behalten-Marker so setzen, dass die Fläche komplett
verschwinden würde: Meldung, keine Änderung.

**P5:** Ergebnis-Facet erneut an dritter Fläche trimmen.

**P6:** Nach Trims "Compute Relations" + "Update Corners": alte Quellen bleiben draußen
(Superseded), Facets nehmen teil, Kanten aus Trims fließen in die Ecken ein.

**P7:** Hide-Checkboxen: Trim-ausgeblendete Quellen kehren durch Checkbox-Toggles NICHT
zurück.

**P8:** Regression: Pick Pair, Space-Toggle, ESC-Leiter, R9d-Schutz, Redraw-Verhalten
(R9k).

### Nächster Schritt
1. **Johannes führt P1-P8 durch** (nach Schließen aller qCC-Instanzen + Neuinstallation),
   meldet Befunde zurück.
2. Bei Befunden: kleine Nachbesserungs-Tasks spezifizieren, nicht rückwirkend R9l/R10a/R10b
   umschreiben.
3. Danach: nächste Schritte laut `projectPlan.md` Abschnitt 5 "Später" (Export Richtung CAD,
   RelationGraph-Persistenz, Treppenerkennung) -- noch nicht spezifiziert.

---

## Eintrag 2026-07-05 — Batch-Session: Schritt 0 + R9k + R10-V0

### Abnahmeergebnis R9k-Prüfliste (Johannes, Ausgangslage dieser Session)
**P1-P4 bestanden.** B9 behoben (Eckpunkt erscheint nach "Update Corners" sofort, ohne
Viewport-Änderung). **B5 GESCHLOSSEN:** Die P3-Diagnose ergab **Fall A in beiden
Szenarien** (frisch geöffneter Dialog UND zuvor Fokus auf dem GL-Fenster) — der
`[PlaneRelations] onComputeRequested() entry #N`-Logblock erscheint bereits beim ersten
Klick, das Ergebnis ist sofort sichtbar. B5s Root-Cause war damit identisch zu B9 (das
fehlende Redraw beim Root-Wiederverwendungspfad), nicht die in R9f untersuchte
Fensteraktivierung. Diese Session baut das damit überflüssige Diagnose-Logging zurück
(R9l) und spezifiziert/implementiert R10 (Trimmen) als R10a (Engine) + R10b
(interaktiver Modus "Pick & Trim").

---

## Eintrag 2026-07-05 — Batch-Session: Schritt 0 + R9k + R10-V0

### Abnahmeergebnis R9f-R9i-Prüfliste (Johannes, Ausgangslage dieser Session)
**P3-P8 bestanden** (Nur-manuell-Workflow/Update Corners fachlich, Auto+interaktive
Eck-Union, Hide-planes-Toggle im Modus, R9j-Wolkenerfassung, Space-Toggle, Regressionen).
Zwei Befunde:
- **B9 (aus P2):** Nach "Update Corners" erscheint der Eckpunkt erst, wenn sich der
  Viewport ändert (Zoom oder anderweitige Canvas-Änderung) — die Ergebnisse werden
  erzeugt, aber nicht neu gezeichnet.
- **B5 (aus P1, weiterhin offen):** Der Compute-Button braucht in BEIDEN Szenarien
  (frisch geöffneter Dialog UND Fokus zuvor auf dem GL-Fenster) zwei Klicks. Die
  R9f-Fensteraktivierungs-Hypothese ist damit **geschwächt** (sie hätte höchstens das
  erste Szenario erklärt, und auch dessen Absicherung hat das Verhalten nicht geändert).
  Neue Arbeitshypothese: B5 könnte dieselbe Wurzel wie B9 haben — der erste Klick
  rechnet bereits, zeichnet aber nicht neu, wirkt also wie "nichts passiert"; der
  zweite Klick läuft in den Root-Wiederverwendungspfad und macht das Ergebnis (durch
  irgendeinen Seiteneffekt oder schlicht durch den zweiten Lauf) sichtbar. R9k baut
  dafür die Klick-Diagnose ein (Logblock pro Slot-Eintritt), damit die nächste Abnahme
  zwischen "Slot erreicht, Redraw fehlte" und "echtes Klick-Schlucken" unterscheiden kann.

### Erledigt (R9k + R10-V0)
- **R9k:** V11/V12 zuerst verifiziert (siehe Befunde unten). Neuer zentraler
  Abschluss-Helper `refreshResultsView()` (`m_app->redrawAll(false)`), aufgerufen am Ende
  von `computeAndBuildResults()` UND `rebuildCornersFromExistingEdges()`, unabhängig davon,
  ob der Results-Root neu erzeugt oder wiederverwendet wurde. Diagnose-Logging (Präfix
  `"[PlaneRelations]"`, bewusst im Commit): laufender Zähler beim Eintritt in
  `onComputeRequested()` (geloggt VOR dem `m_dialog`-Nullcheck) und Ergebniszahlen
  (Relationen, Kanten, Ecken, Root neu/wiederverwendet) am Ende von
  `computeAndBuildResults()`. Commit `2040ba18`.
- **R10-V0:** Eigenständiges Experimental-Target `qPlaneRelationsFacetExperiment`
  (Option `PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT`, Default OFF, eigener
  Ordner `experiments/`, verlinkt nur `QCC_DB_LIB`), drei Szenarien gegen
  `ccFacet::Create()` gefahren. Ergebnis: **"Plan A Facet bestätigt"**, siehe
  `projectPlan.md` Abschnitt "R10-Vorentscheidungen" für die Messwerte. Commit `9c0fce08`.

### Automatisch validiert
- `qPlaneRelations`-Release-Target nach R9k grün gebaut.
- `qPlaneRelationsTests.exe` nach R9k erneut ausgeführt (Regressionscheck, R9k berührt die
  `RelationEngine` nicht): weiterhin **32/32 grün**.
- `qPlaneRelationsFacetExperiment`-Target manuell gebaut und ausgeführt (Konsolenausgabe
  ausgewertet, siehe Befunde unten und `projectPlan.md`).

### Nicht automatisch validiert
- **Komplette manuelle qCC-Validierung von R9k steht aus** — siehe Prüfliste P1-P4 unten.
  R10-V0 selbst braucht keine qCC-Validierung (reines Verifikationsexperiment, kein
  Produktivcode, Ergebnis bereits in `projectPlan.md` festgehalten).
- Kein `cmake --install` in dieser Session ausgeführt; Johannes muss vor der P1-P4-Abnahme
  installieren (Build-Flag `PLUGIN_STANDARD_QPLANE_RELATIONS=ON` genügt für die Abnahme;
  `PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT` ist für die normale Nutzung
  irrelevant und muss nicht gesetzt sein).

### Befunde

**V11 (Code-Nachweis, wer zeichnet nach `computeAndBuildResults()`/
`rebuildCornersFromExistingEdges()` neu?):**
- `attachResultsRoot()` ruft `m_app->addToDB(root)` mit **allen Default-Parametern**, darunter
  `autoRedraw = true` (`ccMainAppInterface.h:107`) — dieser Pfad zeichnet also neu, aber
  **ausschließlich**, wenn `attachResultsRoot()` überhaupt aufgerufen wird.
- `computeAndBuildResults()` ruft `attachResultsRoot()` nur `if (isNewRoot)` — also nur beim
  allerersten Lauf für einen gegebenen Scope (gemeinsamer Eltern-Knoten). Jeder Folgelauf
  (Root existiert bereits) hängt neue Kanten/Eckpunkte nur per `root->addChild(edge)` bzw.
  `root->addChild(cornerEntity)` an, **ohne** je `m_app->addToDB()` für die einzelnen
  Kind-Entities aufzurufen (anders als z. B. SeededPlanePlugin, das jedes neue Kind einzeln
  mit `addToDB(..., false,false,false,false)` einhängt) und ohne sonst irgendein Redraw.
- `rebuildCornersFromExistingEdges()` (Update Corners) arbeitet **per Definition immer** auf
  einem bereits existierenden Root (früher `return 0` via `if (!root)` in
  `onUpdateCornersRequested()`, falls keiner gefunden wird) — dieser Pfad hat also **nie**
  ein Redraw ausgelöst, exakt der B9-Befund.
- `removeFromDB(child, true)` (Entfernen alter "auto"-Kinder vor dem Neuaufbau) wurde
  geprüft: kein Seiteneffekt-Redraw ersichtlich (reine Baum-/Speicher-Operation in diesem
  Aufrufmuster) — die Hypothese "removeFromDB zeichnet evtl. als Seiteneffekt" ist damit
  widerlegt, nicht bestätigt.
- **Fazit:** Die Hypothesen aus der Spec waren beide korrekt: "nur der isNewRoot-addToDB-Pfad
  zeichnet" und "Root-Wiederverwendung/Update Corners zeichnen nicht" stimmen exakt mit dem
  Code überein.

**V12 (Repo-übliches Refresh-Muster):**
`m_app->redrawAll(false)` ist in **derselben Klasse** bereits das etablierte Muster für einen
Refresh nach einer programmatischen Szenen-Änderung — `hideObstructingClouds()`,
`restoreObstructingClouds()`, `hidePlanarCandidates()`, `restorePlanarCandidates()` (alle
R9e/R9g) rufen es bereits genauso auf. Kein Rätselraten nötig, kein neues Muster eingeführt;
`refreshResultsView()` übernimmt exakt denselben Aufruf.

**R10-V0-Ergebnis (Kurzfassung, Messwerte in `projectPlan.md`):**
- Szenario 1 (exaktes konvexes 5-Eck, gekippte Ebene): Kontur behält alle 5 Punkte, jeder
  Konturpunkt liegt ≤ 1.7e-7 vom nächsten Eingabepunkt entfernt (Reihenfolge rotiert/
  gespiegelt, Punktmenge deckungsgleich). Normalenabweichung 0.0198° (Float-Rauschen).
- Szenario 2 (±1e-6 Rauschen): Abweichung zum nächsten Originalpunkt bleibt in der
  Größenordnung der Störung selbst (≤ 1.3e-6, keine Verstärkung); `RMS ≈ 1.0e-6` spiegelt
  die Störamplitude korrekt.
- Szenario 3 (Viereck → Dreieck): `Create()` liefert unverändert 3 Konturpunkte, kein
  Absturz, keine Sonderbehandlung nötig.
- **Nebenbefund:** `ccFacet::getSurface()` liefert in allen drei Szenarien `0.0` —
  `m_surface` wird in `ccFacet.cpp` an keiner Stelle gesetzt (kein Setter im Header, kein
  Zuweisungsort im `.cpp`). Toter Code, keine Regression, aber eine Falle für R10: Fläche
  muss selbst berechnet werden (z. B. Shoelace über bekannte (u,v)-Koordinaten), nicht über
  diesen Getter.
- **Entscheidung: "Plan A Facet bestätigt."** Ein Halbebenen-Schnittpolygon kann direkt als
  `ccFacet::Create()`-Eingabe dienen, inklusive des Dreiecks-Randfalls. Plan B (Mesh +
  gruppierte Kontur-Polyline) ist nicht nötig.

### Offen
- **Komplette manuelle qCC-Abnahme von R9k** — Prüfliste P1-P4 unten, höchste Priorität
  (insbesondere P1/P2 als direkter Nachweis, dass B9 behoben ist, und P3 als Diagnose für
  den weiterhin unklaren B5-Fall).
- R10 (Trimmen) selbst bleibt geparkt/unspezifiziert — R10-V0 liefert nur die
  Entscheidungsgrundlage (Facet-Weg bestätigt), keine Umsetzung.
- Diagnose-Logging (Präfix `"[PlaneRelations]"`) ist bewusst noch im Code — wird nach
  bestandener P3-Abnahme in einem kleinen Folge-Task entfernt oder auf Debug-Level gestellt
  (nicht in dieser Session, siehe Doc-Kommentar an `m_computeRequestCounter`).

### Kompakte qCC-Prüfliste für Johannes

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release` ausführen
(`PLUGIN_STANDARD_QPLANE_RELATIONS=ON` muss beim Configure gesetzt sein).

**P1 (kritischster Punkt):** Nur-manuell-Workflow wie zuletzt (drei Flächen, Pick Pair
dreimal für die drei Kantenpaare, dann "Update Corners") → der Eckpunkt muss **SOFORT**
erscheinen, ohne Zoom oder sonstige Viewport-Änderung.

**P2:** "Compute Relations" zweimal hintereinander klicken (ohne Selektion zu ändern) →
beide Läufe sind sofort sichtbar (auch der zweite, der den Root wiederverwendet); in der
qCC-Konsole erscheint pro Klick genau **ein** Logblock (eine `[PlaneRelations]
onComputeRequested() entry #N`-Zeile plus eine `[PlaneRelations] computeAndBuildResults()
done: ...`-Zeile, `N` steigt bei jedem Klick um genau 1).

**P3 (B5-Diagnose, bitte das Ergebnis exakt rückmelden):** Beide B5-Szenarien einzeln
reproduzieren — (A) Dialog frisch öffnen, direkt "Compute Relations" klicken; (B) zuvor kurz
in die 3D-Ansicht klicken/Fokus auf das GL-Fenster legen, dann "Compute Relations" klicken.
In JEDEM der beiden Szenarien: **genau einmal** klicken (nicht zweimal!) und die
qCC-Konsole prüfen:
- **Fall A — der `[PlaneRelations] onComputeRequested() entry #N`-Logblock erscheint sofort
  beim ersten Klick:** B5 war das Redraw-Problem und ist mit R9k miterledigt (Ergebnis
  sollte jetzt auch direkt sichtbar sein, ohne zweiten Klick).
- **Fall B — kein Logblock nach dem ersten Klick, erst nach einem zweiten:** echtes
  Klick-Schlucken auf Fensterebene, unabhängig vom Redraw-Fix. Bitte exakt zurückmelden, in
  welchem der beiden Szenarien (A, B oder beide) das auftritt — dann folgt gezieltes
  Fenster-/Fokus-Debugging, keine weitere Spekulation vorab.

**P4 (Regression):**
- R9d-Replace-Schutz: interaktive Kanten überleben einen "Compute Relations"-Lauf
  unverändert.
- "Update Corners" lässt Kanten unangetastet (nur Eckpunkte werden ersetzt).
- Beide Hide-Checkboxen ("Hide point clouds", "Hide planes") funktionieren wie zuvor.
- Space-Toggle (R9i) startet/beendet den Pick-Pair-Modus weiterhin korrekt.
- ESC-Leiter (Geste abbrechen vs. Modus beenden) weiterhin korrekt.

### Nächster Schritt
1. **Johannes führt P1-P4 durch**, meldet insbesondere das P3-Ergebnis (Fall A oder Fall B,
   und in welchem der beiden Szenarien) möglichst präzise zurück.
2. Bei Fall A (häufigster erwarteter Ausgang): kleiner Folge-Task, der das
   Diagnose-Logging wieder entfernt/auf Debug-Level stellt.
3. Bei Fall B: neuer, gezielter Task für Fenster-/Fokus-Debugging auf Basis der exakten
   Rückmeldung, keine Spekulation vorab.
4. Danach: R10 (Trimmen) auf Basis der jetzt getroffenen R10-Vorentscheidung
   ("Plan A Facet bestätigt") neu spezifizieren — noch nicht begonnen.

---

## Eintrag 2026-07-04 — Projektstart (Planungsebene)

### Erledigt
- M1-Planung abgeschlossen: `projectPlan.md` angelegt (Vision, F1–F5-Faktenbasis,
  Architektur, Roadmap R0–R4 mit verbindlichen Testfällen).
- Architekturentscheidungen: Geometrie-only-Eingangsvertrag (Metadaten nur Anreicherung),
  CC-freie RelationEngine nach PlaneFitter/RegionGrower-Muster, Schnittkanten-Semantik
  mit Intervall-Clipping + Nähe-Gate, Replace-Semantik für Ergebnisse.

### Offen
- R0–R4 vollständig unimplementiert; es existiert noch kein Plugin-Ordner-Code.
- Toleranz-Defaults (Gate 0.05, Parallel 2°, Koplanar 0.02, ε 0.01) sind Erstannahmen
  für SLAM-Daten (±1,5 cm) — Feinjustierung über die R1-Testsuite und Praxis-Feedback.

### Nächster Schritt
- Batch-Session R0 → R1 → R2 → R3 → R4 gemäß Kickoff-Prompt; manuelle qCC-Abnahme
  gesammelt nach R4 durch Johannes.

---

## Eintrag 2026-07-04 — Batch-Session: Schritt 0 + R0 + R1 + R2 (Zwischenstand, R3/R4 offen)

**Wichtig:** Dieser Eintrag dokumentiert einen Zwischenstopp der laufenden Batch-Session
(Modellwechsel des Menschen), nicht das Sessionende. **R3 und R4 sind noch nicht
begonnen** — R3 war beim Schreiben dieses Eintrags mittendrin (ccPolyline-Konstruktion
aus `ccFacet.cpp:265-269` gerade gegengelesen, aber noch kein Code dafür geschrieben).

### Erledigt
- **Schritt 0 (Docs):** Repo-Root `projectPlan.md` (SeededPlane), Abschnitt "Später", um
  Verweis ergänzt, dass das SurfaceModel-/Verschnitt-Vorhaben als `qPlaneRelations`
  gestartet ist. Repo-Root `AGENTS.md` um Hinweis ergänzt, dass das Repo zwei betreute
  Plugins enthält (SeededPlanePlugin: Doku im Root; qPlaneRelations: Doku im
  Plugin-Ordner) und die Arbeitsregeln für beide gelten. Commit `f65d4f74`.
- **R0 (Plugin-Skelett):** Ordnerstruktur, `CMakeLists.txt`, `info.json`, `.qrc` nach
  Vorbild `SeededPlanePlugin`. CMake-Flag `PLUGIN_STANDARD_QPLANE_RELATIONS` (Default
  OFF), zusätzlich `PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS` (Default OFF, analog
  SeededPlane-T10-Muster) gleich mit angelegt. `qPlaneRelations`-Klasse
  (`ccStdPluginInterface`), `onNewSelection()` schaltet die Action bei nicht-leerer
  Selektion frei (bewusst günstige Prüfung, siehe Befunde), minimaler
  `PlaneRelationsDialog` mit Statuszeile. Release-Target baut grün. Commit `2cf1392c`.
- **R1 (RelationEngine + Testsuite):** CC-/Qt-freie `RelationEngine` (nur `CCGeom.h` aus
  CCCoreLib + Standardbibliothek) implementiert Klassifikation
  (koplanar/parallel/schneidend, orientierungsfrei) und die verbindliche
  Schnittkanten-Semantik aus `projectPlan.md` Abschnitt 4: gemeinsame
  Geraden-Parametrisierung beider Flächen, pro Fläche ein Parameterintervall über
  Kanten-Schnittpunkte des Randpolygons (bei ≥1 Schnittpunkt) bzw. Segment-Gerade-Abstand
  + Nähe-Gate (bei 0 Schnittpunkten), Kante = Schnitt beider Intervalle. Eigenes
  Test-Executable (`qPlaneRelationsTests`, verlinkt nur `CCCoreLib`, kein Qt/qCC).
  Testfall 4 (Gerade durchs Polygon-Innere) und Testfall 3 (Gate-Positiv/Negativ-Paar)
  wie vorgegeben zuerst geschrieben, dann alle 10 Spec-Fälle (9 Testfunktionen, Fall 3
  deckt das Positiv/Negativ-Paar in einer Funktion ab) plus BB-Vorfilter-Pfad.
  **Negativ-Nachweis erbracht:** Koplanar-Toleranz probeweise 0.02 → 0.005 gesetzt →
  `RelationEngine_Coplanar_WithinTolerance` schlägt korrekt fehl (8/9, Exit 1) →
  zurückgestellt, wieder 9/9 grün, dann committet. Commit `61e0b527`.
- **R2 (PlanarEntityAdapter + Eingabe-Sammlung):** Einzige qCC_db-Grenzschicht.
  `fromPlane()` rekonstruiert das Rechteck exakt nach `ccPlane::buildUp()`s
  Eckenkonvention (A B C D = (-x,-y) (-x,+y) (+x,+y) (+x,-y) lokal) und transformiert die
  vier Ecken mit `plane->getTransformation()`. `fromFacet()` übernimmt
  `facet->getContour()` (die `ccPolyline`) punktweise als Boundary. Rekursive Sammlung
  (`isKindOf(CC_TYPES::PLANE)` / `isA(CC_TYPES::FACET)`) mit Pointer-Dedupe über
  `std::unordered_set<ccHObject*>`. `doAction()` sammelt und loggt nur (Name, Typ,
  Boundary-Punktzahl je Entität) — noch keine Relationsberechnung im Plugin-Pfad selbst
  (das kommt mit R3). Commit `e594a981`.

### Automatisch validiert
- Nach jedem Task (R0, R1, R2) `qPlaneRelations`-Release-Target grün gebaut
  (`cmake --build ... --target qPlaneRelations`).
- R1: `qPlaneRelationsTests.exe` lokal gebaut und ausgeführt, 9/9 grün; Negativ-Nachweis
  (siehe oben) bestätigt, dass die Tests echte Regressionen erkennen.
- **Laufzeit-Stolperfalle bestätigt (wie schon bei SeededPlane-T10 dokumentiert):**
  `CCCoreLib.dll`, `Qt6Core.dll`, `Qt6Concurrent.dll` mussten neben die Test-.exe kopiert
  werden, sonst „DLL not found" beim Start. Kein neuer Befund, nur erneut bestätigt.

### Nicht automatisch validiert
- **Keine manuelle qCC-Validierung in dieser Zwischen-Session** — laut Roadmap ist die
  gesammelte Abnahme erst nach R4 vorgesehen. R0–R2 sind also nur build-grün, nicht in
  qCC geöffnet/geklickt.
- R2 hat keine Unit-Tests (laut Plan/Akzeptanzkriterium bewusst so: „Unit-testbar ist
  hier wenig, qCC_db-gebunden" — Logging genügt für R2, siehe `projectPlan.md` Abschnitt 5/R2).

### Befunde
- **`onNewSelection()`-Gate bewusst grob (R0/R2-Grenzfläche):** Die Action schaltet
  bereits bei irgendeiner nicht-leeren Selektion frei, nicht erst bei ≥2 planaren
  Entitäten (das wäre erst nach rekursiver Sammlung bekannt, die laut Plan absichtlich
  erst bei `doAction()` läuft, nicht in `onNewSelection()`). `doAction()` selbst warnt und
  bricht die Relationsberechnung ab (aktuell nur Log, siehe R2-Code in
  `qPlaneRelations.cpp`), falls nach der Sammlung weniger als 2 Entitäten übrig bleiben.
  Das ist die im Plan explizit vorgesehene Zweiteilung ("Action aktiv, sobald die
  Sammlung ≥ 2 planare Entitäten ergäbe … exakte Zählung erst beim Start").
- **`ccGenericPrimitive::applyTransformationToVertices()`/`getTransformation()`:**
  `ccPlane::getTransformation()` liefert die volle kumulierte Transformation
  (`m_transformation`, geerbt aus `ccGenericPrimitive`), nicht nur die initiale
  Konstruktions-Pose — Rotationen/Verschiebungen der Ebene nach der Erzeugung (z. B.
  durch Undo/Rebuild oder manuelle Transformation in qCC) werden von
  `PlanarEntityAdapter::fromPlane()` automatisch mit erfasst, weil `local * trans`
  angewendet wird und nicht mit dem Erzeugungszeitpunkt gearbeitet wird. Kein
  gesonderter Code nötig, aber gut zu wissen, falls ein Nutzer eine SeededPlane-Ebene in
  qCC von Hand verschiebt, bevor er qPlaneRelations aufruft.
- **`ccFacet::getPlaneEquation()`** liefert `[a,b,c,d]` mit Konvention `ax+by+cz=d`
  (nicht `+d=0`) — exakt dieselbe Konvention wie `PlanarSurface::d` in `RelationEngine.h`
  (`normal . x = d`), daher direkte Übernahme ohne Vorzeichenumkehr in
  `PlanarEntityAdapter::fromFacet()`. Für `ccPlane` dagegen wird `d` selbst aus
  `normal.dot(center)` berechnet (kein `getPlaneEquation()`-Äquivalent mit ccPlane
  benutzt, da `getEquation()` dieselbe `N.P + constVal = 0`-Konvention hat, also mit
  umgekehrtem Vorzeichen zu `PlanarSurface::d` — deshalb wurde bewusst `getNormal()` +
  `getCenter()` statt `getEquation()` verwendet, um die Vorzeichenverwirrung zu
  vermeiden).
- **`ccFacet::getContour()` kann `nullptr` sein** (laut Header-Kommentar "if any") —
  `PlanarEntityAdapter::fromFacet()` prüft das und lehnt den Facet ab (kein Crash, kein
  Log — stiller Ausschluss aus der Sammlung; könnte bei Bedarf in R4 als Warnung
  sichtbar gemacht werden).
- **Noch nicht verifiziert (R3 unterbrochen):** Die exakte `ccPolyline`-Konstruktion für
  die Ergebnis-Kanten wurde gegen `ccFacet.cpp:265-269` gegengelesen (`new
  ccPolyline(vertexCloud)` → `reserve()` → `addPointIndex(0, count)` → `setClosed(true)`),
  aber für eine offene 2-Punkt-Kante (keine geschlossene Kontur!) muss `setClosed(false)`
  verwendet werden — das ist eine Abweichung von der `ccFacet`-Vorlage (die baut eine
  geschlossene Kontur), keine 1:1-Übernahme. Bei der Implementierung in der nächsten
  Session beachten.

### Offen
- **R3 (Ergebnis-Erzeugung) unterbrochen, kein Code geschrieben:** ccPolyline-Kanten pro
  schneidendem Paar mit Edge, Benennung `"Edge <A> ∩ <B>"`, Results-Knoten
  `"Plane Relations"`, `PlaneRelations.*`-Metadaten auf Kanten und Root (Schema siehe
  `projectPlan.md` Abschnitt 4), Replace-Semantik beim erneuten Lauf. Noch zu klären bei
  Wiederaufnahme: `setClosed(false)` statt `true` für die 2-Punkt-Kante (siehe Befunde).
- **R4 (Dialog) nicht begonnen:** 4 Parameterfelder mit Defaults, Relationstabelle,
  Statuszeile.
- **Manuelle qCC-Abnahme komplett offen** (alle 6 Punkte aus `projectPlan.md` Abschnitt 5
  "Manuelle qCC-Abnahme"), da laut Plan erst nach R4 gesammelt.
- `qPlaneRelations.cpp`s `doAction()` ruft aktuell **noch keine** `RelationEngine`-Berechnung
  auf (nur Sammlung + Logging aus R2) — das ist der zentrale Anschlusspunkt für R3.

### Nächster Schritt
1. **R3 fortsetzen:** `doAction()` um den eigentlichen `RelationEngine::computeRelations()`-
   Aufruf auf der R2-Sammlung erweitern; pro Relation mit `hasEdge` eine `ccPolyline`
   erzeugen (**offene 2-Punkt-Linie, `setClosed(false)`**, nicht die `ccFacet`-Vorlage
   1:1 kopieren), Metadaten-Schema aus `projectPlan.md` Abschnitt 4 setzen, Results-Knoten
   `"Plane Relations"` mit Replace-Semantik (alten Knoten vor neuem Lauf entfernen).
2. Danach R4 (Dialog: 4 Parameterfelder, Relationstabelle, Statuszeile).
3. Nach R4: gesammelte manuelle qCC-Abnahme (6 Punkte aus `projectPlan.md` Abschnitt 5)
   an Johannes übergeben; Handoff dafür final aktualisieren (Erledigt/Validiert/Befunde/
   Offen/Prüfliste).

---

## Eintrag 2026-07-04 — Batch-Session: R3 + R4 (Fortsetzung, M1 vollständig implementiert)

**Wichtig:** Fortsetzung der durch Modellwechsel unterbrochenen Session (siehe Eintrag
oben). R3 und R4 sind jetzt implementiert und build-grün. **Manuelle qCC-Abnahme steht
für die komplette Roadmap R0–R4 noch aus** — siehe gesammelte Prüfliste unten.

### Erledigt
- **R3 (Ergebnis-Erzeugung):** `qPlaneRelations::doAction()` ruft jetzt
  `computeAndBuildResults()` auf, die die R2-Sammlung durch
  `RelationEngine::computeRelations()` schickt. Pro Relation mit `hasEdge == true`
  entsteht eine `ccPolyline`-Kante über `createEdgeEntity()`: eigene 2-Punkt-
  `ccPointCloud`, `ccPolyline` als Parent (`edge->addChild(vertices)`),
  `addPointIndex(0, 2)`, **`setClosed(false)`** (offene Linie — bewusste Abweichung von
  der geschlossenen `ccFacet.cpp:265-269`-Kontur-Vorlage, siehe Befund im vorherigen
  Eintrag und jetzt zusätzlich in `projectPlan.md` Abschnitt 3 festgehalten). Name
  `"Edge <A> ∩ <B>"`. Metadaten `PlaneRelations.SchemaVersion/Type/AngleDeg/Orthogonal/
  Length/SourceA/SourceB/DirX/DirY/DirZ` je Kante; Results-Root `"Plane Relations"` trägt
  `PlaneRelations.SchemaVersion/CollectionType/SourcePlugin/EntityCount/PairCount`.
  Replace-Semantik: `m_resultsRoot` wird vor jedem Lauf per `m_app->removeFromDB(...,
  true)` entfernt, bevor der neue Knoten via `m_app->addToDB()` eingehängt wird;
  Quell-Entitäten werden nie angefasst. Commit `d11ed2df`.
- **R4 (Dialog):** `PlaneRelationsDialog` um vier `QDoubleSpinBox`-Felder erweitert
  (Defaults exakt aus `projectPlan.md` Abschnitt 4: Nähe-Gate 0.05, Parallel-
  Winkeltoleranz 2.0°, Koplanar-Abstandstoleranz 0.02, Min. Kantenlänge 0.01),
  `relationParams()` liest sie in ein `RelationParams` zurück. Button "Compute Relations"
  emittiert `computeRequested()`, verbunden mit `qPlaneRelations::onComputeRequested()`
  → erneuter `computeAndBuildResults()`-Lauf mit den aktuellen Dialogwerten (nicht mehr
  nur beim ersten Öffnen mit Engine-Defaults). Relationstabelle (`QTableWidget`, 7 Spalten:
  A, B, Type, Angle [deg], Distance, Edge Length, Orthogonal) zeigt **alle** Paare, nicht
  nur die mit tatsächlicher Kante (Distance/Edge Length zeigen `-` wo nicht anwendbar).
  Statuszeile im Spec-Wortlaut `"N Entitaeten, M Paare, K Kanten"` (ASCII statt Umlaute,
  siehe Befunde). Kein Debug-Bereich (T14-Lehre: die Tabelle ist das Produkt).
  **Zusätzlich angewendet:** `QDialog(parent, Qt::Tool)` statt `QDialog(parent)` — der in
  `AGENTS.md` dokumentierte SeededPlane-T18-Fakt (nicht-modaler Werkzeugdialog mit
  Hauptfenster-Parent kann sonst hinter dem Hauptfenster verschwinden), hier zum ersten
  Mal in `qPlaneRelations` angewendet, nicht neu erforscht. Commit `ba8371c9`.
- **Doku:** Neuer Abschnitt "Implementierungsbefunde R0–R4" in `projectPlan.md` Abschnitt 3
  nachgetragen (ccPlane/ccFacet-Vorzeichenkonventionen, ccPolyline-Konstruktionsmuster
  offen vs. geschlossen, Qt::Tool-Fakt, onNewSelection-Gate-Zweiteilung).

### Automatisch validiert
- Nach R3 und nach R4 jeweils `qPlaneRelations`-Release-Target grün gebaut.
- Nach R4 zusätzlich `qPlaneRelationsTests.exe` erneut ausgeführt (Regressionscheck, da
  R3/R4 die `RelationEngine` selbst nicht anfassen): weiterhin 9/9 grün.
- Kein neuer Negativ-Nachweis nötig (R1s Negativ-Nachweis bleibt gültig, da die Engine
  unverändert ist).

### Nicht automatisch validiert
- **Komplette manuelle qCC-Validierung für R0–R4 steht aus** — bisher nur Build-Grün nach
  jedem Task, nie in qCC geöffnet/geklickt. Siehe gesammelte Prüfliste unten.
- Kein `cmake --install` in dieser Session ausgeführt (nicht angefordert; nur
  `cmake --build --target qPlaneRelations` nach jedem Task). Für die manuelle
  qCC-Validierung muss Johannes vor dem Start `cmake --install ...` laufen lassen, sonst
  lädt qCC die alte DLL. Siehe `AGENTS.md`-Build-Recipe (gilt für beide Plugins).

### Befunde
- **ccPlane-Vorzeichenkonvention:** `ccPlane::getEquation()` nutzt `N.P + constVal = 0`
  (Vorzeichen invertiert gegenüber `PlanarSurface::d = normal.dot(x)`). Um das nicht in
  jedem Aufrufer neu bedenken zu müssen, verwendet `PlanarEntityAdapter::fromPlane()`
  bewusst `getNormal()`+`getCenter()` statt `getEquation()`. Bei künftigen ccPlane-
  Konsumenten in diesem Plugin (falls je nötig) dieselbe Wahl treffen, nicht `getEquation()`
  direkt mit `PlanarSurface::d` mischen.
- **ccFacet-Konvention passt direkt:** `ccFacet::getPlaneEquation()` liefert `[a,b,c,d]`
  mit `ax+by+cz=d` — identisch zu `PlanarSurface::d`. Keine Vorzeichenumkehr in
  `fromFacet()` nötig (anders als bei ccPlane).
- **Offene vs. geschlossene ccPolyline — zwei unterschiedliche Referenzmuster im
  Code, nicht verwechselbar:**
  - `ccFacet.cpp:265-273` baut eine **geschlossene** Kontur: Vertices-Cloud ist
    *Parent*, Polyline ist *Kind* (`m_contourVertices->addChild(m_contourPolyline)`),
    `setClosed(true)`. Passend für Flächenkonturen, **nicht** für offene Linien.
  - `ccTracePolylineTool.cpp:159-161` baut eine **offene** Linie im Standalone-Muster:
    Polyline ist *Parent*, Vertices-Cloud ist *Kind* (`newPoly->addChild(newVertices)`),
    implizit `setClosed(false)` (Default). **Dieses Muster hat `createEdgeEntity()`
    übernommen**, nicht das ccFacet-Muster.
- **`QDialog(parent, Qt::Tool)`:** Erster produktiver Einsatz des in `AGENTS.md`
  dokumentierten SeededPlane-T18-Fakts außerhalb von SeededPlane selbst — bestätigt, dass
  der Fakt allgemeingültig für CC/Qt ist (nicht SeededPlane-spezifisch), wie in der
  Roadmap-Anweisung vorausgesetzt.
- **Statuszeilen-Text ASCII statt Umlaute:** `"N Entitaeten, M Paare, K Kanten"` (nicht
  "Entitäten") verwendet, um Encoding-Unsicherheiten in Sourcedateien zu vermeiden (das
  Repo hat an anderen Stellen bereits BOM-/Encoding-Fallstricke gezeigt, siehe
  `SeededPlanePlugin.h`-Korruption in einer früheren Session). Rein kosmetisch, kein
  fachlicher Unterschied; bei Bedarf in einer UI-Politur-Session auf echte Umlaute mit
  garantiertem UTF-8 ohne BOM umstellen.
- **Tabelle zeigt alle Paare, nicht nur Kanten:** Bewusste Interpretation von "Relations-
  tabelle (Spalten: A, B, Typ, Winkel, Abstand, Kantenlänge)" — auch parallele/koplanare
  Paare und schneidende Paare ohne Kante (Gate/Intervall verworfen) erscheinen als Zeile,
  mit `-` in den nicht anwendbaren Spalten. Alternative wäre gewesen, nur Paare mit
  tatsächlicher Kante zu zeigen — das hätte aber den fachlichen Wert der Tabelle als
  vollständige Paarübersicht (Winkel/Klassifikation aller Paare) verloren. Kandidat für
  Nutzer-Feedback in der qCC-Abnahme.

### Offen
- **Komplette manuelle qCC-Abnahme (R0–R4)** — siehe Prüfliste unten, höchste Priorität.
- Kein Trimmen, keine Drei-Ebenen-Eckpunkte, kein CAD-Export, keine Persistenz — alles
  laut Plan bewusst "Später" (Abschnitt 5, nach M1).
- Statuszeilen-Umlaute (siehe Befunde) — kosmetisch, kein Blocker.
- Tabellen-Scope (alle Paare vs. nur Kanten, siehe Befunde) — zur Diskussion bei der
  Abnahme, kein bekannter Bug.

### Gesammelte manuelle qCC-Prüfliste (Basis: `projectPlan.md` Abschnitt 5 "Manuelle
qCC-Abnahme", konkretisiert um das tatsächlich Gebaute)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen (Plugin-Flag `PLUGIN_STANDARD_QPLANE_RELATIONS=ON` muss beim Configure gesetzt
sein — ist es bereits, siehe `CloudCompare-build`). qCC starten, Plugin sollte als
"Plane Relations"-Action im Menü/Toolbar erscheinen.

1. **R0 Grundfunktion:** Ohne Selektion ist die Action deaktiviert. Irgendein Objekt
   selektieren (auch ohne Ebenen darin) → Action wird aktiv (bewusst grobes Gate, siehe
   Befunde oben). Klick öffnet den `PlaneRelationsDialog`.
2. **R2/R3 SeededPlane-Szene:** Eine SeededPlane-Ergebnis-Ebene (oder den gekeepten
   Results-Knoten) plus eine zweite Ebene selektieren, "Compute Relations" klicken.
   Konsolen-Log zeigt die gesammelten Entitäten (Name, Typ, Boundary-Punktzahl) und
   danach `"N Entitaeten, M Paare, K Kanten"`. Tabelle füllt sich mit einer Zeile für
   das Paar.
3. **R3 Kante sichtbar + Metadaten:** Bei einem schneidenden Paar mit realem Kontakt
   (z. B. Wand/Boden) erscheint unter "Plane Relations" im DB-Baum eine
   `"Edge <A> ∩ <B>"`-Polyline. Im Properties-Panel unter **Meta data** sollten
   `PlaneRelations.AngleDeg`, `.Orthogonal`, `.Length`, `.SourceA/.SourceB`,
   `.DirX/Y/Z` sichtbar sein. Den `"Plane Relations"`-Root selbst anklicken:
   `PlaneRelations.EntityCount`/`.PairCount`/`.CollectionType`/`.SourcePlugin` sichtbar.
4. **R3 Replace-Semantik:** "Compute Relations" ein zweites Mal klicken (ohne Selektion
   zu ändern) — der alte `"Plane Relations"`-Knoten verschwindet, ein neuer (identischer)
   entsteht; keine Duplikate im Baum. Quell-Ebenen bleiben unverändert.
5. **qRANSAC_SD-Szene (Quellenagnostik-Nachweis):** Eine qRANSAC_SD-"Ransac Detected
   Shapes"-Gruppe (oder einzelne `ccPlane`-Kinder daraus) selektieren, "Compute
   Relations" klicken. Da qRANSAC_SD keine Metadaten setzt (F1-Fakt), muss die
   Berechnung trotzdem korrekt laufen (reine Geometrie) — Nachweis, dass der
   Geometrie-only-Vertrag hält.
6. **Gemischte Selektion:** SeededPlane-Ebenen + qRANSAC-Gruppe gemeinsam selektieren →
   ein konsistentes Ergebnis über beide Quellen hinweg (Dedupe darf keine Duplikate
   erzeugen, falls dieselbe Ebene über zwei Selektionspfade erreichbar wäre).
7. **R1-Kernfall in echten Daten — Nähe-Gate:** Wand/Boden-Paar mit sichtbarem
   SLAM-Rauschen am Übergang (Kontaktkante nicht exakt auf der theoretischen
   Schnittgeraden) → Kante entsteht trotzdem (Default-Gate 0.05), verschwindet aber,
   wenn "Proximity gate" im Dialog auf 0 gesetzt und neu gerechnet wird.
8. **R1-Kernfall — Phantom-Kanten-Vermeidung:** Szene mit mehreren, teils weit
   voneinander entfernten Ebenen (z. B. Dachstuhl-artige Struktur) → **keine**
   Phantom-Kanten zwischen Ebenen ohne realen Kontakt, obwohl deren Ebenen sich
   mathematisch schneiden würden.
9. **Parallel/Koplanar real:** Zwei gegenüberliegende, etwa parallele Wände
   selektieren → Tabelle zeigt Typ "Parallel" mit Abstand ≈ Raummaß (`-` in der
   Kantenlänge-Spalte). Zwei nahezu deckungsgleiche Ebenen (z. B. zwei separate Fits
   derselben Wand) → Typ "Koplanar".
10. **R4 Parameter-Reaktivität:** Parallel-Winkeltoleranz im Dialog erhöhen (z. B. auf
    10°) und erneut rechnen — ein vorher als "Intersecting" mit kleinem Winkel gelistetes
    Paar kippt nachvollziehbar auf "Parallel" um.
11. **R4 Dialogverhalten:** Dialog schließen und über die Action erneut öffnen — Dialog
    bleibt vor dem Hauptfenster sichtbar (Qt::Tool-Fakt), verschwindet nicht dahinter bei
    DB-Baum-Updates. Parameterfelder behalten ihre zuletzt eingegebenen Werte innerhalb
    einer qCC-Sitzung (kein Reset beim erneuten Öffnen, da derselbe Dialog wiederverwendet
    wird).
12. **Regressionscheck SeededPlane:** SeededPlanePlugin bleibt von dieser Session
    unberührt (Repo-Root-Doku wurde absichtlich nicht angefasst) — stichprobenartig
    prüfen, dass SeededPlane weiterhin normal funktioniert (Capture, Fit, Keep Results).

### Nächster Schritt
1. **Johannes führt die Prüfliste oben durch** (nach `cmake --install`). Besonders
   Punkte 7/8 (Nähe-Gate, Phantom-Kanten-Vermeidung) und Punkt 3 (Metadaten im
   Properties-Panel) sind die fachlich kritischsten.
2. Bei Befunden aus der Abnahme: kleine Nachbesserungs-Tasks (R5, R6, …) spezifizieren,
   nicht rückwirkend R0–R4 umschreiben.
3. Danach: nächste Schritte laut `projectPlan.md` Abschnitt 5 "Später" (Drei-Ebenen-
   Eckpunkte, Trimmen, CAD-Export, RelationGraph-Persistenz) — noch nicht spezifiziert,
   vorher neu planen.

---

## Eintrag 2026-07-04 — Batch-Session: Meilenstein 2 (R5 + R6, Drei-Ebenen-Eckpunkte + Kantenverlängerung)

**Wichtig:** M1 (R0–R4) wurde zwischenzeitlich von Johannes vollständig in qCC abgenommen
(Praxisszene 10 Entitäten/45 Paare/4 Kanten). Diese Session baut Meilenstein 2 darauf auf.
**Manuelle qCC-Abnahme von R5/R6 steht komplett aus** — siehe Prüfliste unten.

### Erledigt
- **Schritt 0 (Doku):** qPlaneRelations-`projectPlan.md`: R0–R4 als in qCC validiert
  markiert (inkl. Praxisbefund "Kanten enden am Region-Growing-Rand der Quellflächen,
  nicht an der realen Flächengrenze" als Motivation für R5/R6), R5/R6-Spec in
  Abschnitt 4/5 integriert. Repo-Root `projectPlan.md` (SeededPlane, additiv): T20 als
  validiert markiert, Backlog-Einträge T21 (schmale Flächen, geparkt) und
  Parameter-Presets ergänzt. Commit `ea6c3d7f`.
- **R5 (RelationEngine: Eckpunkte + Kantenverlängerung):** Neue
  `RelationEngine::computeCornerPoints()`. Stufe 1: Drei-Ebenen-Eckpunkt je Tripel via
  Cramer-Regel über Kreuzprodukte, drei Gates (Determinante ≥ 0.01, Topologie ≥2 reale
  Kanten, Abstands-Sanity ≤ `MaxCornerDistance` gegen jede existierende Kante des
  Tripels). Stufe 2 (Flag `extendEdges`, Default an): Kanten werden pro Ende zum
  nächstgelegenen akzeptierten Eckpunkt jenseits dieses Endes verlängert, nie verkürzt.
  `PlaneRelation` trägt neu `extendedStart`/`extendedEnd`/`clippedLength`. 9 neue
  Testfälle E1–E9 plus dedizierter Negativ-Testfall, alle 9 bestehenden M1-Testfälle
  unverändert grün (19/19 gesamt). Negativ-Nachweis zusätzlich durch probeweise
  Default-Verschärfung erbracht (`maxCornerDistance` 1.0→0.2 → E7 schlägt korrekt fehl,
  18/19 → zurückgestellt). Commit `f6ca1610`.
- **R6 (Ergebnis-Entitäten + Dialog):** `computeAndBuildResults()` ruft
  `computeCornerPoints()` vor dem Bau der `ccPolyline`-Kanten auf (damit die evtl.
  verlängerte Geometrie tatsächlich gebaut wird). Pro akzeptiertem Eckpunkt eine
  1-Punkt-`ccPointCloud` (`"Corner <A> ∩ <B> ∩ <C>"`, Punktgröße 8, Magenta,
  `showColors(true)`) unter dem `"Plane Relations"`-Root. Metadaten
  `PlaneRelations.Type="CornerPoint"`/`.SourceA-C`/`.EdgeCount`. Kanten-Metadaten um
  `.Extended`/`.ClippedLength` erweitert (`.Length` bleibt final/ggf. verlängert). Root
  zusätzlich `.CornerCount`. Dialog: Spinbox "Max. corner distance" (Default 1.0),
  Checkbox "Extend edges to corners" (Default an), Statuszeile um `", C Ecken"`
  erweitert. Replace-Semantik unverändert. Commit `b8164aaa`.
- **Doku:** Neuer Abschnitt "Implementierungsbefunde R5/R6" in `projectPlan.md`
  Abschnitt 3 nachgetragen (Cramer-Regel-Formel, Determinante als kombiniertes Gate,
  Extension ohne gespeicherten Linien-Ursprung, `ccPointCloud`-Sichtbarkeits-API,
  Aufrufreihenfolge).

### Automatisch validiert
- Nach R5 und nach R6 jeweils `qPlaneRelations`-Release-Target grün gebaut.
- `qPlaneRelationsTests.exe` nach R5 (19/19) und erneut nach R6 (19/19, Regressionscheck
  — R6 rührt die Engine selbst nicht an) lokal gebaut und ausgeführt.
- Negativ-Nachweis für R5 erbracht (siehe oben).

### Nicht automatisch validiert
- **Komplette manuelle qCC-Validierung von R5/R6 steht aus** — siehe Prüfliste unten.
  Insbesondere die visuelle Erscheinung der Eckpunkt-Marker (Punktgröße/Farbe) und die
  Dialog-Controls wurden nur im Code, nie in qCC geprüft.
- Kein `cmake --install` in dieser Session ausgeführt (nur `cmake --build --target
  qPlaneRelations`/`qPlaneRelationsTests`); Johannes muss vor der Abnahme installieren.

### Befunde
- **Determinante als kombiniertes Degeneriertheits-Gate:** `det(N_A,N_B,N_C)` (skalares
  Tripelprodukt) erkennt sowohl exakt parallele Normalenpaare (E4) als auch drei
  lediglich koplanare Normalen ohne paarweise Parallelität (E3, "Buchseiten" mit
  gemeinsamer Schnittgerade) über denselben Schwellenwert — kein Sonderfall-Code für
  "zwei parallel" nötig, die lineare Algebra deckt beide Fälle ab.
- **Topologisches Gate ist unabhängig vom Determinanten-Gate, nicht nachgeordnet:** E4
  zeigt explizit, dass ein Tripel mit zwei validen Kanten (topologisches Gate würde
  passieren) trotzdem am Determinanten-Gate scheitert, wenn zwei der drei Normalen
  parallel sind. Beide Gates sind unabhängige, notwendige Bedingungen (AND-verknüpft),
  keine Rangfolge zwischen ihnen.
- **Eckpunkt-Projektion auf die Kante braucht keinen gespeicherten Linien-Ursprung:**
  Da `PlaneRelation` keinen `linePoint`/`tMin`/`tMax` persistiert, projiziert die
  Extension relativ zu `edgeStart`/`edgeDirection` — mathematisch identisch zur
  ursprünglichen Parametrisierung, weil Eckpunkte laut Konstruktion exakt auf der
  Paar-Schnittgeraden liegen. Kein zusätzlicher Zustand im `PlaneRelation`-Datentyp
  nötig, obwohl Stufe 1 und Stufe 2 als getrennte Funktionsteile implementiert sind.
- **`ccPointCloud`-Sichtbarkeit braucht drei Aufrufe, nicht einen:** `setColor()` allein
  füllt nur die RGBA-Tabelle, aktiviert aber nicht deren Anzeige — `showColors(true)`
  ist zusätzlich nötig (analog zu SF, wo `showSF()`/`setCurrentDisplayedScalarField()`
  getrennt vom Setzen der Werte sind, siehe SeededPlane-T2-Fakt in `AGENTS.md`). Dritter
  Baustein `setPointSize()` ist unabhängig von Farbe/Anzeige.
- **Testfixtures für Eckpunkt-Fälle sind geometrisch sensibel:** Ob ein Eckpunkt als
  "interior point" einer Kante (kein Extend) oder "beyond one end" (Extend) einlädt,
  hängt an der exakten Positionierung der Testflächen relativiv zueinander — beim
  Handentwurf der E1–E9-Fixtures musste mehrfach nachgerechnet werden, welche Paare
  tatsächlich Kanten bilden (abhängig vom Default-`proximityGate`) und wo genau der
  Eckpunkt relativ zu den resultierenden Kantenintervallen liegt. Alle 9 Fixtures beim
  ersten Durchlauf ohne Nacharbeit grün — die Vorabrechnung hat sich gelohnt.

### Offen
- **Komplette manuelle qCC-Abnahme von R5/R6** — siehe Prüfliste unten, höchste
  Priorität.
- Kein Trimmen, kein CAD-Export, keine RelationGraph-Persistenz — weiterhin "Später"
  (Abschnitt 5 des Plans, nach Meilenstein 2).
- Eckpunkt-Marker-Erscheinungsbild (Punktgröße 8, Magenta) ist ein Erstentwurf ohne
  Praxis-Feedback — evtl. bei der Abnahme anzupassen (z. B. falls Magenta mit
  SeededPlane-Seed-Markern kollidiert, die ebenfalls Magenta sind, siehe
  SeededPlane-Historie T3).

### Gesammelte manuelle qCC-Prüfliste für Johannes (Meilenstein 2, Basis: Kickoff-Vorgabe)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen.

1. **Würfelecken-Fall in echter Szene:** Raumecke Wand/Wand/Boden selektieren (drei
   reale Flächen mit vollem Kontakt) → "Compute Relations" → ein Eckpunkt sichtbar
   (magenta, deutlich größerer Punkt) genau an der Raumecke; alle drei beteiligten
   Kanten laufen bis zur Ecke (nicht nur bis zum jeweiligen Polygonrand).
2. **Unvollständig gewachsene Wand:** Szene mit einer Wand, deren Region-Growing (aus
   SeededPlane oder qRANSAC_SD) klar vor der eigentlichen Raumecke endet → nach
   "Compute Relations" läuft die betroffene Kante jetzt bis zur Ecke durch (statt am
   Polygonrand zu enden); im Properties-Panel dieser Kante ist `PlaneRelations.Extended
   = true` und `.ClippedLength` kleiner als `.Length`.
3. **MaxCornerDistance-Wirksamkeit:** Bei einer Szene mit einer klar erkennbaren, aber
   durch eine Lücke unvollständigen Ecke: "Max. corner distance" im Dialog schrittweise
   verkleinern, bis der Eckpunkt verschwindet (Lücke > Schwelle); wieder vergrößern, bis
   er zurückkehrt.
4. **Checkbox-Wirksamkeit:** "Extend edges to corners" deaktivieren, erneut rechnen →
   Eckpunkte bleiben sichtbar, aber Kanten enden wieder exakt am M1-Clipping (keine
   Verlängerung, `.Extended = false` überall). Wieder aktivieren → Verlängerung kehrt
   zurück.
5. **Statuszeile:** Nach jedem Lauf zeigt die Statuszeile plausibel `"N Entitaeten,
   M Paare, K Kanten, C Ecken"`.
6. **Regression M1 Punkt 4 (Replace-Semantik):** "Compute Relations" ein zweites Mal
   klicken (ohne Selektion zu ändern) — alte Kanten UND alte Eckpunkte verschwinden
   vollständig, neue (identische) entstehen; keine doppelten Ecken/Kanten im Baum.
7. **Regression M1 Punkt 7 (Nähe-Gate):** Wand/Boden-Paar mit SLAM-Rauschen am Übergang
   weiterhin wie in der M1-Abnahme bestätigt (Kante entsteht trotz kleiner Lücke,
   verschwindet bei `proximityGate=0`).
8. **Regression M1 Punkt 8 (Phantom-Kanten-Vermeidung):** Dachstuhl-artige Szene mit
   vielen, teils weit entfernten Ebenen → weiterhin keine Phantom-Kanten UND keine
   Phantom-Eckpunkte zwischen Flächen ohne echten Kontakt (Topologie-/Determinanten-Gate
   sollten das verhindern).
9. **Eckpunkt-Metadaten:** Einen erzeugten Eckpunkt im Properties-Panel prüfen:
   `PlaneRelations.Type="CornerPoint"`, `.SourceA/.SourceB/.SourceC` mit den drei
   beteiligten Flächennamen, `.EdgeCount` (2 oder 3) plausibel zur Szene.
10. **Root-Metadaten:** `"Plane Relations"`-Root selbst anklicken: `.CornerCount`
    stimmt mit der Anzahl sichtbarer Eckpunkte im Baum überein.

### Nächster Schritt
1. **Johannes validiert R5/R6 anhand der Prüfliste oben**, insbesondere Punkte 1/2
   (Würfelecke, unvollständige Wand) als fachlicher Kernnachweis für Meilenstein 2.
2. Bei Befunden: kleine Nachbesserungs-Tasks spezifizieren, nicht rückwirkend R5/R6
   umschreiben.
3. Danach: nächste Schritte laut `projectPlan.md` Abschnitt 5 "Später" (Trimmen,
   CAD-Export, RelationGraph-Persistenz) — noch nicht spezifiziert, vorher neu planen.

---

## Eintrag 2026-07-04 — Einzeltask-Session: R7 (Abschattungs-Gate, Nachbesserung aus der laufenden R5/R6-Abnahme)

**Wichtig:** R5/R6 wurden von Johannes nur **teilweise** abgenommen (siehe Befund unten) — R7
behebt genau diesen Teilbefund. R5/R6 bleiben formal "in Abnahme", bis die Prüfliste unten
komplett durchlaufen ist.

### Erledigt
- **Schritt 0 (Doku):** `projectPlan.md` Abschnitt "R5/R6": Teilbefund von Johannes
  dokumentiert (überflüssige Eckpunkte an Linienkreuzungen jenseits eines bereits
  terminierenden Eckpunkts derselben Linie — Kandidat passiert Gates 1-3, es fehlt eine
  Ordnungsprüfung entlang der Linie). R7-Spec als neuer Roadmap-Abschnitt integriert.
  Commit `91415aba`.
- **R7 (Abschattungs-Gate, `RelationEngine`):** Neues Gate 4 in `computeCornerPoints()`,
  nach den bestehenden drei Gates (Determinante, Topologie, Abstand): pro realer Kante
  (`hasEdge`) eines Tripels werden alle referenzierenden Gate-1..3-Kandidaten nach
  "jenseits Start"/"jenseits Ende" gruppiert (Kandidaten *innerhalb* des M1-geclippten
  Intervalls — T-Stoß-Fall — werden nicht gruppiert, bleiben immer zulässig). Je Gruppe
  überlebt nur der dem jeweiligen Ende nächstgelegene Kandidat. Ein Kandidat wird
  akzeptiert, wenn er auf JEDER seiner realen Kantenlinien zulässig ist (AND, ergibt sich
  automatisch aus einem `admissible`-Flag, das nur `true`→`false` läuft, nie zurück).
  Einmaliger Pass über die feste Gate-1..3-Kandidatenmenge — bewusst keine
  Fixpunkt-Iteration (dokumentierte M2-Vereinfachung, siehe Header-Kommentar in
  `RelationEngine.h`). Gate 4 läuft unabhängig von `extendEdges` (Akzeptanz ist
  geometrische Wahrheit). 5 neue Testfälle S1-S5 (Praxisbefund-Reproduktion, Regression
  E7-/E8-Muster, AND-Regel, `extendEdges=false`), alle 19 bestehenden Tests unverändert
  grün (24/24 gesamt). Negativ-Nachweis: Gate 4 probeweise deaktiviert (`if (false)` um
  den Block) → S1/S4/S5 schlagen korrekt fehl (21/24) → zurückgestellt, wieder 24/24
  grün, dann committet. Commit `1fa3d95e`.
- **Doku:** Neuer Abschnitt "Implementierungsbefunde R7" in `projectPlan.md` Abschnitt 3
  nachgetragen (AND-Regel ohne Zusatzlogik, Wiederverwendung der `relationByPair`-Lookup,
  T-Stoß-Immunität, Reihenfolge Gate 4 vs. `extendEdges`).

### Automatisch validiert
- `qPlaneRelationsTests.exe`: 24/24 grün (19 bestehende + 5 neue S1-S5).
- Negativ-Nachweis erbracht (siehe oben, 21/24 mit deaktiviertem Gate 4).
- `qPlaneRelations`-Release-Target grün gebaut (`cmake --build ... --target
  qPlaneRelations --config Release`).

### Nicht automatisch validiert
- **Manuelle qCC-Abnahme von R7 steht aus** — siehe Prüfliste unten. Kein
  `cmake --install` in dieser Session ausgeführt; Johannes muss vor der Abnahme
  installieren.
- R5/R6 selbst wurden in dieser Session nicht angefasst (kein Umbau rückwirkend) — nur
  das neue Gate 4 ergänzt.

### Befunde
- **Abschattung ist kein Sonderfall von Gate 3 (Abstands-Sanity):** Ein Kandidat kann
  problemlos innerhalb von `maxCornerDistance` liegen (Gate 3 besteht) und trotzdem
  abgeschattet werden, wenn ein näherer Kandidat auf derselben Linie jenseits desselben
  Endes existiert — die beiden Gates prüfen orthogonale Eigenschaften (absolute Nähe zur
  Kante vs. relative Ordnung mehrerer Kandidaten zueinander).
- **T-Stoß-Immunität (Fall a) ergibt sich strukturell, nicht durch Sonderfall-Code:** Da
  Kandidaten innerhalb des Intervalls gar nicht in die Endpunkt-Gruppen einsortiert
  werden, können sie durch die Gruppen-Konkurrenz gar nicht verworfen werden — die
  Testfälle S3 und E8 zusammen sichern das gegen Regression ab.
- **Testfixtures für S1/S4/S5 sind wieder geometrisch sensibel** (wie schon bei R5/E1-E9
  angemerkt): Die zweite/dritte Hilfsebene (`wallShadow`, `wallFar`, `wallNear`) musste
  gezielt so positioniert werden, dass sie selbst alle drei Gates 1-3 besteht, aber exakt
  auf der zu testenden Seite (näher/ferner) der jeweiligen Kante liegt — Vorabrechnung
  hat sich wie bei R5 gelohnt, alle 5 neuen Fixtures liefen im ersten Durchlauf grün.

### Offen
- **Komplette manuelle qCC-Abnahme von R7** (siehe Prüfliste unten), höchste Priorität.
- R5/R6 bleiben formal "in Abnahme" bis diese Prüfliste plus die noch offenen Punkte der
  R5/R6-Prüfliste (voriger Eintrag) komplett durchlaufen sind.
- Keine weiteren aus R7 bekannten offenen Punkte — bewusste M2-Vereinfachung (keine
  Fixpunkt-Iteration) ist dokumentiert, kein Bug.

### Kompakte qCC-Prüfliste für Johannes (R7)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen.

1. **Johannes' Original-Praxisszene (aus dem Befund):** Szene erneut mit "Compute
   Relations" rechnen — der zuvor beobachtete überflüssige Eckpunkt (Linienkreuzung
   jenseits eines bereits terminierenden Eckpunkts derselben Linie) muss verschwunden
   sein; die echten Ecken und ihre Kantenverlängerungen bleiben unverändert sichtbar.
2. **Regression aus der R5/R6-Prüfliste, Punkte 1/2/4:**
   - Punkt 1 (Würfelecke): Raumecke Wand/Wand/Boden → weiterhin genau ein Eckpunkt, alle
     drei Kanten laufen bis zur Ecke.
   - Punkt 2 (unvollständige Wand): Kante mit `.Extended=true`/`.ClippedLength <
     .Length` weiterhin wie zuvor.
   - Punkt 4 (Checkbox): "Extend edges to corners" deaktivieren/aktivieren → Verhalten
     wie zuvor beschrieben (Eckpunkte bleiben nach R7 ggf. zahlenmäßig reduziert, wenn
     Abschattung greift — das ist der gewünschte R7-Effekt, kein Fehler).
3. **Replace-Semantik:** "Compute Relations" zweimal hintereinander klicken (ohne
   Selektion zu ändern) — keine doppelten oder "geisterhaft" wiederkehrenden
   abgeschatteten Eckpunkte im Baum.

### Nächster Schritt
1. **Johannes führt die R7-Prüfliste oben durch**, im Zusammenspiel mit den noch offenen
   Punkten der R5/R6-Prüfliste (voriger Eintrag) — beide zusammen ergeben die vollständige
   Abnahme von Meilenstein 2.
2. Bei weiteren Befunden: erneut kleine Nachbesserungs-Tasks (R8, …) spezifizieren, nicht
   rückwirkend R5-R7 umschreiben.
3. Danach: nächste Schritte laut `projectPlan.md` Abschnitt 5 "Später" (Trimmen,
   CAD-Export, RelationGraph-Persistenz) — noch nicht spezifiziert, vorher neu planen.

---

## Eintrag 2026-07-04 — Batch-Session: R8 → R9 (Beginn Meilenstein 3, interaktiver Klick-Move-Klick-Verschnitt)

**Wichtig:** R5–R7 wurden von Johannes zwischenzeitlich vollständig in qCC abgenommen (siehe
Doku-Commit dieser Session). Aus derselben Abnahme kam der R8-Befund (globale statt
gescopte Replace-Semantik). Diese Session behebt R8 und beginnt Meilenstein 3 (R9) mit dem
in der vorigen Recherche-Session festgelegten Klick-Move-Klick-Entwurf statt der
ursprünglich erwogenen Leica-Press-Drag-Geste. **Manuelle qCC-Abnahme von R8/R9 steht
komplett aus** — siehe Prüfliste unten.

### Erledigt
- **Schritt 0 (Doku):** R7 als in qCC validiert markiert (R5–R7 komplett validiert), neuer
  Abnahme-Befund dokumentiert (globale Replace-Semantik → R8). Strategischer Pivot
  Meilenstein 3 (Klick-Move-Klick statt Leica-Press-Drag) in Abschnitt 1/5 dokumentiert,
  inkl. geparkter/entfallener Punkte (Makro-UIX-Backlog, Force-Edge-per-Rechtsklick entfällt,
  Hover-Highlight-Backlog). F6–F10-Interaktionsrecherche als Faktentabelle in Abschnitt 3
  übernommen. `AGENTS.md` um die SeededPlane-T16/T17-Fakten (Klick-vs-Drag,
  ESC-Leiter, `QDialog`-ESC-Override) als repo-weite Fakten ergänzt, gegen den tatsächlichen
  `SeededPlanePlugin`-/`SeededPlaneDialog`-Code verifiziert (nicht blind übernommen). Repo-Root
  `projectPlan.md`: Backlog-Eintrag T22 (Polygon-Kontur als SeededPlane-Ergebnisformat)
  geparkt. Commit `b09ce7e5`.
- **R8 (Results-Root-Scoping):** `qPlaneRelations::computeAndBuildResults()` hängt
  `"Plane Relations"` jetzt unter den tiefsten gemeinsamen Vorfahren (`findCommonAncestor()`,
  eigene `getParent()`-Ketten-LCA-Berechnung) der Lauf-Quellentitäten ein (Fallback DB-Root),
  und ersetzt nur einen unter DIESEM Knoten gefundenen früheren Root
  (`findExistingResultsRoot()`, über `PlaneRelations.CollectionType`-Metadaten, nicht über
  den `m_resultsRoot`-Pointer). Anhängen selbst nutzt `ccDBRoot::addElement()`s
  Parent-respektierendes Verhalten (`parent->addChild()` vor `addToDB()` — siehe F6-F10-Fund
  in Abschnitt 3), kein Bypass von `addToDB()` nötig. `m_resultsRoot` bleibt nur
  Komfort-Cache. Als Nebeneffekt: eine Selektion mit < 2 Entitäten löscht jetzt keinen
  bestehenden Root mehr (vorher unbedingt vor der Zählprüfung entfernt) — das war Teil
  desselben Scoping-Bugs, keine separate Task. Commit `d7ea3ba`.
- **R9a (RelationEngine: erzwungene Kante):** Neue `RelationEngine::computeForcedEdge(a, b,
  params)`: Intervall = Vereinigung der Vertex-Projektionen beider Boundaries (kein
  Nähe-Gate, kein Intervall-Schnitt) — Kante überspannt beide Flächen inkl. Lücke.
  `PlaneRelation` trägt neu `forced`; neuer `ForcedEdgeReason`/`ForcedEdgeResult` für
  unterscheidbares Scheitern (parallel/koplanar). 4 neue Testfälle FE1–FE4 (Superset-Nachweis
  gegen M1-Clipping, Lücken-Überspannung, Parallel-Fall, Toleranz-Positiv/Negativ-Paar als
  Negativ-Nachweis), alle 24 bestehenden Tests unverändert grün (28/28 gesamt). Bewusst
  **keine** Refaktorierung von `computePairRelation()` (kleine Code-Duplikation der
  Linien-Berechnung in Kauf genommen, um validierten/getesteten Code nicht anzufassen — siehe
  Befunde). Commit `e57295c7`.
- **R9b (Interaktiver Modus):** `PlaneRelationsDialog` erhält Button "Pick Pair (Esc)"
  (Text/Optik über `setPickPairActive()` extern gesteuert, kein `QPushButton::setCheckable`,
  wegen der zweistufigen ESC-artigen Klick-Semantik). `qPlaneRelations` implementiert
  `ccPickingListener` und meldet sich bei `ccPickingHub` an (`POINT_OR_TRIANGLE_PICKING`,
  exklusiv) statt selbst `startPicking()` aufzurufen (siehe Befunde — API ist `protected`).
  Klick 1 auf eine Plane/Facet setzt den Anker (`setTempColor`-Highlight, gemerkter
  3D-Punkt), erzeugt ein 2D-Gummiband + kleinen quadratischen Ankermarker (beides
  `ccPolyline`, `set2DMode(true)`+`setForeground(true)`, fensterlokal via `addToOwnDB`),
  aktualisiert bei jedem `mouseMoved` ohne gedrückte Taste (Reprojektion des Ankers via
  `camera.project()`, bleibt bei Rotation zwischen den Klicks korrekt verankert). Klick 2 auf
  eine andere Plane/Facet berechnet `computeForcedEdge()` und hängt das Ergebnis additiv
  unter den R8-gescopten Results-Root (`.Type="InteractiveEdge"`, `.Forced=true`); bei
  parallelem Paar/Fehlklick nur Statuszeilen-Feedback, Anker bleibt bei Fehlklick bestehen.
  Nach jeder abgeschlossenen Geste (Erfolg oder parallel) volle Rücksetzung
  (Highlights/Overlay), Modus bleibt aktiv. ESC-Leiter zweistufig (Anker vorhanden → nur
  Geste abbrechen; kein Anker → Modus beenden), ebenso beim erneuten Button-Klick und beim
  Dialog-Schließen (eigener `closeEvent()`-Override mit `aboutToCloseWhileActive()`-Signal).
  `PlanarEntityAdapter::fromEntity()` neu (Single-Entity-Dispatch `ccPlane`/`ccFacet`) für den
  Pick-Pfad. Commit `fc723d7f`.

### Automatisch validiert
- Nach R8: `qPlaneRelations`-Release-Target grün gebaut.
- R9a: `qPlaneRelationsTests.exe` 28/28 grün (24 bestehende + 4 neue FE1-FE4); kein
  Negativ-Nachweis-Sonderlauf nötig, da FE4 selbst ein Toleranz-Positiv/Negativ-Paar ist
  (Muster wie M1-Testfall 3).
- R9b: `qPlaneRelations`-Release-Target grün gebaut (inkl. `ccPickingHub`-Anbindung);
  `qPlaneRelationsTests.exe` erneut 28/28 (Regressionscheck, R9b rührt die Engine nicht an).

### Nicht automatisch validiert
- **Komplette manuelle qCC-Validierung von R8/R9 steht aus** — insbesondere die 3D-Interaktion
  (Picking, Highlight, Gummiband, ESC-Leiter) wurde nur im Code, nie in qCC geklickt. Siehe
  Prüfliste unten.
- Kein `cmake --install` in dieser Session ausgeführt; Johannes muss vor der Abnahme
  installieren.
- Kein Test für den Fall "Nutzer wechselt während der Geste das aktive MDI-Fenster" (siehe
  Befunde) — bewusst nicht abgedeckt, kein Repo-Vorbild für dieses Verhalten gefunden.

### Befunde
- **`ccGLWindowInterface::startPicking()`/`PickingParameters` sind `protected`** — die
  ursprüngliche F6-Recherche-Annahme "Plugins können on-demand `startPicking()` aufrufen" war
  falsch (nicht erneut recherchieren: jetzt verifiziert per Compilerfehler). Der einzige
  Plugin-Weg ist `ccPickingHub::addListener()` + `ccPickingListener::onItemPicked()`. Bonus:
  das Fenster diskriminiert Klick-vs-Drag für den Pick-Vorgang bereits intern
  (`doPicking()` läuft nur bei `!mouseHasMoved`) — die T16-Press/Drag/Release-Logik musste
  für R9 dadurch NICHT manuell nachgebaut werden, nur `INTERACT_SIG_MOUSE_MOVED` für das
  Gummiband war zusätzlich nötig. Ursprünglich geschriebener Code mit eigener
  `m_pendingClick`/`startDragDistance()`-Diskriminierung wurde wieder entfernt, nachdem der
  Compilerfehler den `protected`-Zugriff aufdeckte.
- **`addToOwnDB()`s Default (`noDependency=true`) löscht beim Entfernen nicht automatisch** —
  anders als `ccHObject::addChild()`s Default. Eigene Overlay-Entities (Gummiband,
  Ankermarker) müssen nach `removeFromOwnDB()` explizit `delete`t werden, sonst Speicherleck.
- **`ccPolyline::setTempColor()` funktioniert direkt für 2D-Overlay-Linien** (kein
  `setColor`+`showColors()`-Paar wie bei `ccPointCloud`-Markern in R5/R6) — bestätigt die
  F8/F9-Recherche am tatsächlich geschriebenen Code.
- **R8 hat einen Nebeneffekt-Fix mitgebracht:** Die alte Reihenfolge (Root immer zuerst
  entfernen, dann erst die Mindestanzahl prüfen) löschte einen gültigen Root auch bei einer
  Fehlbedienung (< 2 Entitäten selektiert). Die neue, scope-abhängige Reihenfolge (erst
  sammeln, dann scope-abhängig ersetzen) behebt das nebenbei — dokumentiert, nicht als
  eigene Task nachgezogen, da untrennbar vom R8-Umbau.
- **Bewusst keine Refaktorierung von `computePairRelation()` für R9a:** Die
  Linien-Berechnung (Normalen, Winkel, Kreuzprodukt, 2×2-System) ist in `computeForcedEdge()`
  dupliziert statt in eine gemeinsame Hilfsfunktion ausgelagert — Risikoabwägung zugunsten
  des bereits validierten, 24-fach getesteten `computePairRelation()`-Pfads (Regel "kleine,
  reversible Änderungen"). Bei einer künftigen R10+-Session kann das nachgezogen werden, falls
  ein dritter Verwender denselben Code braucht.

### Offen
- **Komplette manuelle qCC-Abnahme von R8/R9** (siehe Prüfliste unten), höchste Priorität.
- MDI-Fensterwechsel während einer aktiven Geste (siehe Befunde) — kein bekannter Bug, nur
  ungetestet/nicht spezifiziert.
- Backlog aus dem Meilenstein-3-Pivot (Makro-UIX, Hover-Highlight während der Move-Phase,
  Strichelung des Gummibands mangels `GL_LINE_STIPPLE`) — bewusst zurückgestellt, siehe
  `projectPlan.md` Abschnitt 1/5.

### Gesammelte manuelle qCC-Prüfliste für Johannes (R8 + R9, Meilenstein 3)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen.

**R8 (Scoping):**
1. Lauf ("Compute Relations") auf Flächen von Wolke A, dann auf Flächen von Wolke B (beide
   Wolken gleichzeitig in der Szene) → beide `"Plane Relations"`-Roots koexistieren im Baum,
   je unter ihrer Wolke sichtbar.
2. Erneuter Lauf auf B (Selektion unverändert) → nur Bs Root wird ersetzt, As Root bleibt
   unangetastet. Umgekehrt für A.

**R9 (Interaktiver Modus):**
3. **Kernnachweis:** Dialog öffnen, "Pick Pair (Esc)" klicken (Button-Text/-Optik ändert
   sich) → Klick auf Fläche 1 (Highlight + Ankermarker + Gummiband erscheinen) → **Wolke
   frei rotieren/zoomen/pan** → Gummiband bleibt sichtbar korrekt am Anker verankert →
   Klick auf Fläche 2 → Kante erscheint sofort, überspannt sichtbar beide Flächen inkl.
   etwaiger Lücke; Highlights/Marker/Band verschwinden; Modus bleibt aktiv (Button-Text
   weiterhin "aktiv"); nächstes Paar ist ohne erneuten Button-Klick pickbar.
4. Ein Rotations-Drag, der auf einer Fläche STARTET (Maustaste auf der Fläche drücken,
   ziehen, loslassen) darf KEINEN Anker setzen (nur ein echter Klick ohne Bewegung zählt).
5. Klick ins Leere (vor und nach dem ersten Anker) → verständliche Statuszeilen-Meldung,
   kein Overlay-Rest, Anker bleibt (falls schon gesetzt) bestehen.
6. Klick erneut auf dieselbe Fläche A als "zweiter" Klick → Statuszeile weist darauf hin,
   Anker bleibt bestehen.
7. Paralleles/koplanares Flächenpaar als Klick 1+2 → Statuszeile nennt den Grund, keine
   Kante, Geste wird trotzdem zurückgesetzt (Modus bleibt aktiv, Anker weg).
8. **ESC-Leiter:** Mit gesetztem Anker ESC drücken → nur die Geste bricht ab (Highlight/
   Marker/Band weg), Button zeigt weiterhin "aktiv". Erneut ESC (ohne Anker) → Modus endet
   vollständig (Button zurück auf "Pick Pair (Esc)"), Rotation/Pan/Zoom unverändert nutzbar.
9. Dialog währed aktiver Geste (Anker gesetzt) per Fenster-X schließen → kein Zustandsleck
   (kein verwaistes Overlay im Baum/3D-Fenster, erneutes Öffnen des Dialogs funktioniert
   sauber).
10. **Additive Kanten + Makro-Zusammenspiel:** Mehrere interaktive Kanten hintereinander auf
    derselben Wolke erzeugen → alle bleiben nebeneinander im selben Root (keine ersetzt die
    vorherige). Anschließend "Compute Relations" (Makro-Lauf) auf derselben Selektion →
    räumt den kompletten Root (inkl. aller interaktiven Kanten) ab und baut neu auf.
11. Regression: SeededPlane/qRANSAC-Nutzung sowie der bestehende Makro-Dialog (Tabelle,
    Toleranzen, Eckpunkte) funktionieren weiterhin unverändert.

### Nächster Schritt
1. **Johannes führt die R8/R9-Prüfliste oben durch**, insbesondere Punkt 3 (Kernnachweis
   Rotation zwischen den Klicks) und Punkt 8 (ESC-Leiter) als fachliche Kernnachweise für
   Meilenstein 3.
2. Bei Befunden: kleine Nachbesserungs-Tasks (R10, …) spezifizieren, nicht rückwirkend
   R8/R9 umschreiben.
3. Danach: Backlog aus dem Meilenstein-3-Pivot (Makro-UIX, Hover-Highlight, Gummiband-
   Strichelung) sowie `projectPlan.md` Abschnitt 5 "Später" (Trimmen/Facet-Erzeugung,
   CAD-Export, RelationGraph-Persistenz) — noch nicht spezifiziert, vorher neu planen.

---

## Eintrag 2026-07-04 — Batch-Session: R9c → R9d → R9e (Nachbesserung aus der R8/R9-Abnahme)

**Wichtig:** R8/R9 wurden von Johannes **manuell in qCC abgenommen — bestanden**. Aus
derselben Abnahme kamen vier Befunde (B1-B4, siehe `projectPlan.md` Abschnitt 5), die
diese Session mit R9c/R9d/R9e adressiert.

### Befunde B1-B4 (Ausgangslage dieser Session, aus der R8/R9-Abnahme)
- **B1:** Ebene nicht selektierbar, wenn Wolkenpunkte davor/nahe liegen — Klick bleibt
  ohne Wirkung und ohne Feedback.
- **B2:** Punktwolke stört im interaktiven Modus; Ausblenden über den DB-Tree-Haken
  blendet die untergeordneten Ebenen mit aus. Workaround des Users: Property "visible"
  der Wolke.
- **B3:** Compute Relations löscht interaktiv erzeugte Kanten mit.
- **B4:** Beim Öffnen des Dialogs läuft die Compute-Funktion automatisch (löscht
  Alt-Ergebnisse); die dabei erzeugten Linien/Punkte sind im DB-Tree vorhanden, aber in
  keiner 3D-Ansicht sichtbar, auch isoliert nicht.

### Verifikationsbefunde V1-V5 (vor jeder Umsetzung erhoben, nicht angenommen)

**V1 (R9c) — Auto-Compute-Auslöser:** `qPlaneRelations::doAction()`
(`qPlaneRelations.cpp`, vor dieser Session ab Zeile ~108-136) ruft
`computeAndBuildResults(m_dialog->relationParams())` **unbedingt** auf, bevor
`m_dialog->show()` folgt — bei jedem Klick auf die Plugin-Action, nicht nur beim allerersten
Öffnen. Bestätigt B4s "Compute läuft automatisch beim Öffnen".

**V2 (R9c) — Display-Zuweisung/Sichtbarkeit auf dem Compute-Pfad:**
`MainWindow::addToDB()` (`qCC/mainwindow.cpp:10479-10586`) weist bereits automatisch
`setDisplay_recursive(activeWin)` zu (falls `!obj->getDisplay()`) und ruft
`obj->redrawDisplay()` (bzw. `zoomGlobal()`) auf — **kein** fehlender Code auf einem
"Auto-Pfad" gegenüber dem Button-Pfad, beide Pfade riefen (und rufen weiterhin) exakt
dieselbe `computeAndBuildResults()`. Die ursprüngliche Hypothese "Auto-Pfad vergisst die
Zuweisung" ist damit **widerlegt**. Tatsächlicher Fund: `ccHObject`s Basis-Konstruktor
(`ccHObject.cpp:52-63`) setzt **jedes** neu erzeugte Objekt auf
`setVisible(false); lockVisibility(true);` — `ccPolyline`s Konstruktor überschreibt das
explizit (`setVisible(true); lockVisibility(false);`, `ccPolyline.cpp:33-34`), ein
nacktes `ccPointCloud` dagegen **nie** (`ccPointCloud.cpp:141-156` hat keinen
entsprechenden Aufruf). `createCornerEntity()` erzeugt genau so ein nacktes
`ccPointCloud` und setzt `visible` nie explizit — die Eckpunkt-Marker sind seit R6 **immer**
unsichtbar und sichtbarkeits-gesperrt, unabhängig davon, ob Compute automatisch oder per
Button lief. `ccHObject::draw()` (`ccHObject.cpp:750-810`) bestätigt die Konsequenz:
`drawMeOnly()` läuft nur bei `m_visible && drawInThisContext` — **Selektion/Isolieren
hilft nicht**, weil `m_selected` in dieser Bedingung nicht mehr vorkommt (nur in der davor
berechneten `drawInThisContext`). Erklärt exakt B4s "auch isoliert nicht". Kanten
(`ccPolyline`) waren von diesem Bug nicht betroffen (immer sichtbar durch den
Polyline-Konstruktor); B4s Erwähnung von "Linien" war vermutlich eine ungenaue
Verallgemeinerung des Nutzers, der primär die (tatsächlich unsichtbaren) Eckpunkte
beobachtet hat.

**V3 (R9d) — Interaktive Ergebnisse und R8-Replace-Logik:** `onItemPicked()`
(`qPlaneRelations.cpp`, R9-Teil) hängt die erzwungene Kante mit `root->addChild(edge)` in
**denselben** Results-Root wie `computeAndBuildResults()`. Die R8-Replace-Logik
(`m_app->removeFromDB(oldRoot, true)`) entfernte vor dieser Session diesen kompletten
Root inklusive aller Kinder — ohne Unterscheidung zwischen automatisch und interaktiv
erzeugten Kindern. Bestätigt B3 direkt am Code (kein Analogieschluss nötig).

**V4 (R9e) — Pick auf einen Wolkenpunkt:** `ccPickingListener::onItemPicked()` wird auch
für einen Punktwolken-Treffer aufgerufen (`PickedItem::entity` = die getroffene
`ccPointCloud`, nicht verworfen). Der bestehende `qPlaneRelations::onItemPicked()`-Code
prüfte dafür bereits vor dieser Session `validPlanar = entity->isKindOf(PLANE) ||
entity->isA(FACET)` und gab bei `false` eine Statuszeilen-Meldung aus, ohne den Modus zu
beenden oder abzustürzen — R9e Punkt 2 der Spec war architektonisch **bereits erfüllt**;
diese Session präzisiert nur den Meldungstext für den Wolken-Spezialfall (siehe Umsetzung
unten).

**V5 (R9e, kritisch) — Picking respektiert `visible == false`:** Bestätigt **JA**.
`ccGLWindowInterface::startCPUBasedPointPicking()` (`ccGLWindowInterface.cpp:2489-2618`,
der von `POINT_OR_TRIANGLE_PICKING` genutzte Pfad) filtert Kandidaten über
`ent->isDisplayedIn(this)`; `ccHObject::isDisplayedIn()` (`ccHObject.cpp:676-679`) ist
`(getDisplay() == display) && isVisible() && isBranchEnabled()` — eine unsichtbare Wolke
wird also gar nicht erst als Pick-Kandidat betrachtet. Der in der Spec vorausgesetzte
Mechanismus ("Wolken temporär `visible=false`") funktioniert daher wie angenommen; keine
Alternative nötig.

### Erledigt
- **R9c (kein Auto-Compute; Ergebnis-Sichtbarkeit):** `doAction()` ruft
  `computeAndBuildResults()` nicht mehr auf — der Klick auf die Plugin-Action zeigt/hebt
  nur noch den (ggf. bereits existierenden) Dialog an; Berechnung ausschließlich über den
  Compute-Button (`onComputeRequested()`, unverändert). `PlaneRelationsDialog`s
  Statuszeile zeigt beim allerersten Öffnen `"No results yet -- click Compute
  Relations."` statt leer zu bleiben. **Zusätzlich behoben (V2-Fund, kein separater Bug,
  aber Teil der R9c-Akzeptanz "Ergebnisse sofort sichtbar"):** `createCornerEntity()`
  und beide Stellen, die den `"Plane Relations"`-Root bzw. später den
  `"Interactive"`-Unterordner anlegen, setzen jetzt explizit
  `setVisible(true)`/`lockVisibility(false)` (neuer gemeinsamer Helper
  `makeResultsGroup()` für die beiden Gruppen-Fälle). Commit `f34d3f96`.
- **R9d (Replace-Schutz für interaktive Ergebnisse):** Neues Metadaten-Tag
  `PlaneRelations.Source = "auto" | "interactive"` auf jeder Kante/jedem Eckpunkt.
  `computeAndBuildResults()` löscht bei einem erneuten Lauf nicht mehr den kompletten
  Results-Root, sondern nur dessen direkte Kinder mit `Source=="auto"` (Root selbst wird
  wiederverwendet, falls vorhanden — `findExistingResultsRoot()` unverändert als Finder,
  neue Variable `isNewRoot` steuert, ob `attachResultsRoot()` nötig ist). Interaktive
  Kanten (`onItemPicked()`) hängen jetzt in einem `"Interactive"`-Unterordner des Roots
  (neuer `findOrCreateInteractiveGroup()`, gefunden über
  `PlaneRelations.CollectionType=="InteractiveGroup"`-Metadaten, nicht über den Namen —
  gleiches Muster wie `findExistingResultsRoot()`), getaggt `Source=="interactive"`.
  Kein automatisierter Test (Begründung: Replace-/Scoping-Logik ist an `ccHObject`/
  DB-Baum/Metadaten gebunden, nicht im CC-freien `RelationEngine`-Testbaum abbildbar) —
  stattdessen manueller Prüfpunkt P3 unten (höchste Priorität dieser Session). Commit
  `476fc39e`.
- **R9e (Picking-Ergonomie):** Neue Checkbox "Hide point clouds" im Dialog
  (`hidePointCloudsToggled(bool)`-Signal, `setHidePointCloudsChecked()` zum
  Zurücksetzen ohne Signal-Rückkopplung via `QSignalBlocker`). `qPlaneRelations`:
  `collectObstructingClouds()` sammelt für die aktuelle Selektion (via
  `PlanarEntityAdapter::collect()`, dieselbe Sammel-Semantik wie Compute Relations) alle
  Punktwolken-Vorfahren jeder planaren Kandidaten-Entität (deckt z. B. qRANSAC_SDs
  "Plane_0001"-Wolke-dann-Primitiv-Struktur ab, F1-Fakt). `hideObstructingClouds()`
  merkt sich pro Wolke `isVisible()` vor dem Ausblenden (No-op falls schon etwas gemerkt
  ist, gegen doppeltes Verklemmen); `restoreObstructingClouds()` stellt exakt diesen
  Zustand wieder her und leert die Merkliste. Beide Funktionen sind unabhängig vom
  interaktiven Modus aufrufbar, werden aber zusätzlich unbedingt aus
  `stopInteractiveMode()` UND `onDialogClosingWhileActive()` aufgerufen (Checkbox wird
  dabei per `setHidePointCloudsChecked(false)` optisch zurückgesetzt) — deckt Keep/ESC/
  Dialog-Schließen als "Modus-Ende" gemäß Akzeptanzkriterium ab, auch wenn die Checkbox
  nie explizit deaktiviert wurde. `onItemPicked()`s bestehende (schon vor dieser Session
  vorhandene) Miss-Behandlung um eine wolken-spezifische Meldung ergänzt ("Pick Pair: hit
  a point cloud -- pick a planar surface, or hide point clouds." bzw. die
  Zwei-Klick-Variante mit Anker-Hinweis). Commit `7cff3cf8`.

### Automatisch validiert
- Nach R9c, R9d und R9e jeweils `qPlaneRelations`-Release-Target grün gebaut
  (`cmake --build ... --target qPlaneRelations --config Release`).
- Nach R9e zusätzlich `qPlaneRelationsTests.exe` erneut ausgeführt (Regressionscheck, da
  keine dieser drei Tasks die `RelationEngine` selbst anfasst): weiterhin 28/28 grün.

### Nicht automatisch validiert
- **Komplette manuelle qCC-Validierung von R9c/R9d/R9e steht aus** — insbesondere P3
  (Replace-Schutz interaktiver Kanten) und P4/P5 (Checkbox-Sichtbarkeits-Restore) wurden
  nur im Code, nie in qCC geklickt. Siehe Prüfliste unten.
- Kein `cmake --install` in dieser Session ausgeführt; Johannes muss vor der Abnahme
  installieren.
- `collectObstructingClouds()`s Interpretation von "Punktwolken, die planare
  Kandidaten-Entities enthalten" (Vorfahren-Wolken der aktuell selektierten planaren
  Kandidaten, nicht z. B. beliebige unselektierte Wolken in der Szene) ist ein
  Erstentwurf ohne Praxis-Feedback — siehe Befunde unten, evtl. Nachbesserungsbedarf bei
  Szenen, in denen die störende Wolke kein Vorfahre einer aktuell selektierten Ebene ist
  (z. B. SeededPlane-Szenen, wo Ebene und Rohwolke Geschwister statt Eltern/Kind sind).

### Befunde
- **V1-V5 (siehe oben im Eintrag "Verifikationsbefunde") sind die zentralen Befunde
  dieser Session** — insbesondere V2 (widerlegte Hypothese "Auto-Pfad vergisst
  Display-Zuweisung"; tatsächlicher Fund: `ccPointCloud`/`ccHObject`-Standardkonstruktion
  ist immer unsichtbar+gesperrt) und V5 (Picking respektiert `visible==false`, bestätigt
  den in der Spec vorausgesetzten Mechanismus für die R9e-Checkbox).
- **`collectObstructingClouds()`-Interpretationsentscheidung:** Die Spec-Formulierung
  "Punktwolken, die planare Kandidaten-Entities enthalten" wurde als "Punktwolken-Vorfahren
  (`getParent()`-Kette) jeder aktuell kollektierten planaren Entität" umgesetzt — passt
  exakt auf qRANSAC_SDs Baumstruktur (F1-Fakt: Wolke ist direkter Elternteil der
  `ccPlane`). Für SeededPlane-Szenen, in denen die Rohwolke und die gekeepten
  SeededPlane-Ergebnis-Ebenen typischerweise als Geschwister (nicht Eltern/Kind) im Baum
  hängen, greift dieser Mechanismus **nicht** — dort bleibt B1 durch die Checkbox
  ungelöst, der bestehende Workaround (Objekt-Property "visible" der Wolke von Hand)
  bleibt nötig. Bewusste Entscheidung angesichts des Kontextbudgets dieser Session, im
  Code kommentiert; falls das in der Abnahme (Prüfpunkt P4) auffällt, ist die naheliegende
  Erweiterung eine zusätzliche Geschwister-Suche (alle Punktwolken unter demselben
  `findCommonAncestor()`-Elternknoten wie die Kandidaten, nicht nur echte Vorfahren).
- **`ccHObject::addChild()`'s automatische Display-Vererbung
  (`if (!child->getDisplay()) child->setDisplay(getDisplay());`, `ccHObject.cpp:424-427`)
  ist der Grund, warum `root->addChild(edge)` (R9b, unverändert) und jetzt auch
  `interactiveGroup->addChild(edge)` (R9d) ohne einen zusätzlichen `addToDB()`-Aufruf pro
  Kind funktionieren** — einmal am (Unter-)Gruppenknoten per `attachResultsRoot()`
  gesetzt, vererbt sich die Anzeige rekursiv über jeden weiteren `addChild()`-Aufruf.
  Kein neuer Mechanismus für R9d nötig, nur wiedererkannt und genutzt.

### Offen
- **Komplette manuelle qCC-Abnahme von R9c/R9d/R9e** (siehe Prüfliste unten), höchste
  Priorität — insbesondere P3 (Replace-Schutz) als fachlicher Kernnachweis dieser Session.
- `collectObstructingClouds()`-Lücke bei Geschwister-Wolken (siehe Befunde) — bekannte
  Einschränkung, kein Bug, ggf. Nachbesserungs-Task nach der Abnahme.
- B1 bleibt für Szenen mit Geschwister-Wolke nur über den alten manuellen
  "visible"-Workaround lösbar, nicht über die neue Checkbox (siehe Befunde).
- Kein Trimmen, kein CAD-Export, keine RelationGraph-Persistenz — weiterhin "Später"
  (`projectPlan.md` Abschnitt 5).

### Gesammelte manuelle qCC-Prüfliste für Johannes (R9c/R9d/R9e)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen.

1. **P1 (R9c):** Szene mit bereits bestehenden `"Plane Relations"`-Ergebnissen im Baum
   (z. B. aus einer früheren Session/einem früheren Lauf) → Plugin-Action erneut anklicken
   → Dialog öffnet sich, **nichts** im Baum wird gelöscht oder neu erzeugt (Statuszeile
   zeigt den Hinweistext, Tabelle bleibt/war leer bis zum ersten Compute-Klick in dieser
   Dialog-Instanz).
2. **P2 (R9c):** "Compute Relations" klicken → Kanten UND Eckpunkte erscheinen **sofort**
   sichtbar in der aktiven 3D-Ansicht, ohne dass im DB-Baum manuell etwas an-/ausgehakt
   werden muss (insbesondere die magenta Eckpunkt-Marker — die waren vor dieser Session
   nie sichtbar, siehe V2-Fund).
3. **P3 (R9d, kritischster Punkt):** "Compute Relations" → interaktive Kante erzeugen
   ("Pick Pair", zwei Flächen anklicken) → "Compute Relations" erneut klicken → die
   interaktive Kante (im `"Interactive"`-Unterordner) bleibt unverändert vorhanden und
   sichtbar, der komplette automatische Kanten-/Eckpunktsatz wird ersetzt (keine
   Duplikate, keine verwaisten Alt-Kanten).
4. **P4 (R9e):** Szene, in der eine Punktwolke eine dahinterliegende Ebene verdeckt
   (B1-Reproduktion) → "Pick Pair" aktivieren → Checkbox "Hide point clouds" anhaken →
   die Wolke(n), die eine aktuell kollektierte planare Kandidaten-Entität als
   **Nachfahren** enthalten (z. B. qRANSAC_SD-Szene), verschwinden; Ebenen/Kanten bleiben
   sichtbar; die zuvor blockierte Ebene ist jetzt anklickbar. **Falls die störende Wolke
   stattdessen ein Geschwisterknoten der Ebenen ist (typische SeededPlane-Szene): bekannte
   Lücke (siehe Befunde) — bitte explizit rückmelden, ob das in der Praxis relevant ist.**
5. **P5 (R9e):** Checkbox wieder ausschalten → exakt der vorherige Sichtbarkeitszustand
   jeder betroffenen Wolke ist wiederhergestellt (auch bei mehreren Wolken mit
   unterschiedlichem Ausgangszustand, z. B. eine vorher sichtbare und eine vorher schon
   ausgeblendete Wolke gleichzeitig testen). Dasselbe erneut prüfen, aber diesmal den
   Modus stattdessen über ESC (ohne Anker) bzw. Dialog-Schließen beenden, OHNE die
   Checkbox vorher manuell auszuschalten — Wiederherstellung muss trotzdem greifen.
6. **P6 (R9e):** Bei eingeblendeter (nicht ausgeblendeter) Punktwolke im "Pick Pair"-Modus
   gezielt einen Wolkenpunkt anklicken (statt einer Ebene) → Statuszeile zeigt die neue,
   wolken-spezifische Meldung ("hit a point cloud -- pick a planar surface, or hide point
   clouds"), Modus bleibt aktiv, kein Absturz, kein Abbruch.
7. **Regression R8/R9 (aus der vorherigen, bereits bestandenen Abnahme):** Rotation
   zwischen den beiden Klicks weiterhin möglich; Kante überspannt sichtbar beide Flächen
   inkl. Lücke; ESC-Leiter (mit/ohne Anker) weiterhin zweistufig; R8-Scoping (getrennte
   Results-Roots pro Wolke) weiterhin intakt.
8. **Regression SeededPlane/qRANSAC:** Beide Zulieferer-Plugins funktionieren weiterhin
   unverändert (diese Session hat ausschließlich `qPlaneRelations`-Dateien angefasst).

### Nächster Schritt
1. **Johannes führt die Prüfliste oben durch**, insbesondere P3 (Replace-Schutz) und P4
   (Checkbox-Wirksamkeit inkl. der bekannten Geschwister-Wolken-Lücke) als fachliche
   Kernnachweise dieser Session.
2. Bei Befunden: kleine Nachbesserungs-Tasks (R9f, …) spezifizieren, nicht rückwirkend
   R9c-R9e umschreiben. Insbesondere falls P4 die Geschwister-Wolken-Lücke als praxisrelevant
   bestätigt, `collectObstructingClouds()` um eine Geschwister-Suche über
   `findCommonAncestor()` erweitern.
3. Danach: Backlog aus dem Meilenstein-3-Pivot (Makro-UIX, Hover-Highlight,
   Gummiband-Strichelung) sowie `projectPlan.md` Abschnitt 5 "Später" (Trimmen/
   Facet-Erzeugung, CAD-Export, RelationGraph-Persistenz) — noch nicht spezifiziert,
   vorher neu planen.

---

## Eintrag 2026-07-04 — Batch-Session: R9f → R9h → R9g → R9j → R9i (Nachbesserung aus der R9c/R9d/R9e-Abnahme)

**Wichtig:** R9c/R9d/R9e wurden von Johannes **manuell in qCC abgenommen — bestanden**
(P1-P6 + Regressionen, siehe Prüfliste im vorigen Eintrag, alle Punkte grün). Aus
derselben Abnahme kamen ein bestätigter Zusatzbefund zur bekannten Einschränkung sowie
vier neue Befunde/Wünsche (B5-B8), die diese Session mit R9f/R9h/R9g/R9j/R9i adressiert.

### Zusatzbefund zur bekannten Einschränkung (R9j-Motivation)
Die in R9e als "Erstentwurf ohne Praxis-Feedback" dokumentierte Geschwister-Wolken-Lücke
von `collectObstructingClouds()` ist **praxisrelevant bestätigt**: Die störende Wolke
wurde beim Test nicht ausgeblendet, unabhängig von ihrer Position im Baum (nicht nur im
erwarteten Geschwister-Fall). Motiviert R9j (Vorfahren-Heuristik ersetzt durch
"alle Wolken außer Plugin-eigenen Ergebnis-Entities").

### Befunde B5-B8 (Ausgangslage dieser Session, aus der R9c/R9d/R9e-Abnahme)
- **B5:** Der "Compute Relations"-Button muss zweimal geklickt werden, bevor die
  Berechnung tatsächlich läuft.
- **B6 (Wunsch):** Sichtbarkeit der planaren Flächen umschaltbar — auch MITTEN im
  Pick-Pair-Modus (kurz ausblenden, nachsehen, wieder einblenden, weitermachen).
- **B7 (Wunsch-Workflow):** Manuell (interaktiv) erzeugte Kanten sollen ohne Zutun der
  Auto-Erkennung als Input der Eck-Erkennung dienen; Compute Relations ist nur noch der
  optionale Auto-Finder.
- **B8 (Wunsch):** Leertaste soll den Pick-Pair-Modus umschalten.

### Erledigt
- **R9f (Compute-Button-Doppelklick, B5):** **V6-Befund:** Keine der drei Hypothesen
  konnte als reiner Logikfehler im Plugin-Code verifiziert werden —
  `onComputeRequested()`/`computeAndBuildResults()` haben keinen Zustand, der einen ersten
  Aufruf stillschweigend anders behandeln würde als einen zweiten (kein Caching-Flag, kein
  "Erstlauf initialisiert nur"-Muster); Hypothese (b) Signal-Verdrahtung ist ebenfalls
  widerlegt (`computeRequested`/`onComputeRequested` genau einmal verbunden, hinter
  `if (!m_dialog)`-Gate). **Diese Session konnte den Klick-Mechanismus mangels
  interaktiver GUI in dieser Umgebung NICHT selbst reproduzieren** (Headless-Shell, kein
  Zugriff auf eine laufende qCC-Instanz mit Maus/Fenster-Fokus) — das im Kickoff erlaubte
  "temporäre Logging zum Reproduzieren, danach entfernen" konnte deshalb nicht durchlaufen
  werden. Stattdessen: Hypothese (a) (Klick wird von der Fenster-Aktivierung des
  `Qt::Tool`-Dialogs "verbraucht") ist die einzige verbliebene, mit dem beschriebenen
  Muster (reproduzierbar sowohl direkt nach dem Öffnen ALS AUCH nach einer 3D-Ansicht-
  Interaktion, obwohl der Dialog in letzterem Fall längst offen ist und `doAction()` gar
  nicht erneut läuft) konsistente Erklärung — ein bekanntes Verhaltensmuster für
  Qt::Tool-/Utility-Fenster, die beim (Wieder-)Erlangen des OS-Fensterfokus den ersten
  Klick für die Aktivierung "verbrauchen" statt ihn an das Kind-Widget weiterzureichen.
  **Umsetzung (zwei risikoarme, in sich korrekte Absicherungen, kein spekulativer
  Rundum-Fix):**
  1. `doAction()` ruft `raise()`/`activateWindow()` nur noch auf, wenn der Dialog vorher
     nicht sichtbar war oder aktuell nicht das aktive Fenster ist (`isActiveWindow()`) —
     vermeidet eine redundante, doppelte Aktivierungsanfrage bei jedem erneuten
     Toolbar-Klick, während der Dialog bereits offen und fokussiert ist.
  2. Neuer `PlaneRelationsDialog::showEvent()`-Override: setzt per
     `QTimer::singleShot(0, ...)` einen zweiten `activateWindow()`-Aufruf eine
     Event-Loop-Runde später ab — schließt das Zeitfenster, in dem die durch
     `doAction()` ausgelöste Aktivierung beim Rückkehren aus dem Klick-Handler noch nicht
     vollständig vom Fenstersystem verarbeitet ist, bevor der Nutzer den nächsten
     physischen Klick auslöst (deckt konkret das Szenario "unmittelbar nach dem Öffnen"
     ab). **Deckt NICHT zwingend das zweite Akzeptanzkriterium ab** (Fokus lag auf dem
     GL-Fenster, Dialog war schon offen) — dafür wäre die OS-/Fenstersystem-Ebene der
     mutmaßliche Ort, was aus dem Plugin heraus nicht sauber beeinflussbar ist. **Muss von
     Johannes empirisch bestätigt werden (P1)** — falls B5 weiterhin (insbesondere im
     zweiten Szenario) auftritt, ist eine Folgesession mit echtem interaktivem Debugging
     (Logging, das ein Mensch tatsächlich beim Klicken beobachten kann) nötig, keine
     weitere Spekulation ohne GUI-Zugriff. Commit `99563dbe`.
- **R9h (Eck-Erkennung aus Kanten, "Update Corners"-Button, B7):** Fachlicher Kern dieser
  Session.
  **V7-Befund:** Interaktive UND auto-Kanten trugen bisher nur `.SourceA`/`.SourceB` als
  **Anzeigenamen** (`QString`, per `getName()`) — keine eindeutige ID. Namen können
  kollidieren (zwei Ebenen mit identischem Namen), Anzeigenamen sind daher zum Auflösen
  einer Kante gegen die aktuelle Kollektion ungeeignet. Neue Metadaten
  `PlaneRelations.SourceAUniqueID`/`.SourceBUniqueID` (`ccObject::getUniqueID()`, laut
  `ccObject.h` sitzungsstabil) ergänzen jetzt JEDE Kante (auto und interaktiv,
  `createEdgeEntity()` nimmt dafür `ccHObject*`-Zeiger statt bloßer Namen entgegen).
  Alt-Kanten aus früheren Sessions haben dieses Metadatenfeld nicht — `resolveEdgeRelation()`
  gibt für sie bewusst `false` zurück (kein Migrations-Versuch, siehe Spec).
  **V8-Befund:** `RelationEngine::computeCornerPoints()` war bereits VOR dieser Session
  vollständig von einer gegebenen Kantenmenge entkoppelt — sie baut ihre `relationByPair`-
  Lookup aus dem übergebenen `relations`-Vektor selbst auf (kein Rückgriff auf
  `computeRelations()` oder eine Vollständigkeitsannahme über alle Paare; ein fehlendes Paar
  wird identisch zu `hasEdge=false` behandelt). Nur `indexA/indexB/hasEdge/edgeStart/edgeEnd/
  edgeDirection/edgeLength` werden gelesen (plus `edgeStart/edgeEnd/edgeLength/extendedStart/
  extendedEnd` mutiert). **Kein Engine-Umbau für die Eck-Stufe selbst nötig** — nur eine
  neue, kleine Fähigkeit fehlte: `computeRelations()` konnte nicht "bestimmte Paare
  auslassen" (nötig, damit ein Auto-Lauf kein Duplikat für ein bereits interaktiv
  abgedecktes Paar erzeugt). Neuer optionaler dritter Parameter `excludePairs`
  (`std::vector<std::pair<int,int>>`, Default leer) auf `computeRelations()` — ausgelassene
  Paare erscheinen gar nicht erst im Ergebnis (konsistent mit
  `computeCornerPoints()`s "fehlendes Paar = kein Edge"-Semantik). 4 neue Testfälle
  (`RelationEngine_R9h_*`, alle 28 bestehenden bleiben grün, 32/32 gesamt):
  rein-manuelle Kantenmenge ohne `computeRelations()`-Aufruf; `excludePairs` erzeugt exakt
  eine Relation weniger, ausgeschlossenes Paar fehlt vollständig; Union aus Auto- (2 Paare)
  + manueller Kante (1 Paar, geometrisch weit entfernt, Auto-Gate hätte hier nie eine Kante
  erzeugt) füllt das Topologie-Gate (>=2), das mit Auto allein nicht erreicht worden wäre;
  manuelles Paar quasi-paralleler Ebenen liefert `ForcedEdgeReason::Parallel`,
  `hasEdge=false` (kein nutzbares Relation-Objekt für die Eck-Stufe).
  **Plugin-seitige Umsetzung:**
  1. `createEdgeEntity()` nimmt jetzt `ccHObject* entityA/entityB` statt `QString`
     entgegen (Name UND UniqueID werden intern abgeleitet); beide Aufrufstellen
     (`computeAndBuildResults()`, `onItemPicked()`) übergeben jetzt die echten
     Quell-Entitäten statt vorab extrahierter Namen.
  2. Neuer, wiederverwendbarer Baustein `resolveEdgeRelation()`: liest eine bestehende
     Kanten-`ccPolyline` zurück in ein Eck-Stufen-taugliches `PlaneRelation` — Ebenen-Paar
     per UniqueID gegen die aktuelle `collected`-Liste aufgelöst, Start-/Endpunkt direkt aus
     der Polyline-Geometrie (`edge->getPoint(0)/(1)`, KEINE Neuberechnung aus der
     Ebenengleichung). Liefert `false` (übersprungen, Name landet in einer optionalen
     `QStringList*` für den Statushinweis) bei fehlenden UniqueID-Metadaten oder einer nicht
     in `collected` auflösbaren Ebene.
  3. `collectResolvedEdgeRelations()`: wendet `resolveEdgeRelation()` auf alle
     `ccPolyline`-Kinder einer Gruppe an (wiederverwendet von "Update Corners" für Root +
     Interactive-Unterordner, UND von `computeAndBuildResults()` für nur den
     Interactive-Unterordner).
  4. Neuer Button "Update Corners"
     (`PlaneRelationsDialog::updateCornersRequested`-Signal) →
     `rebuildCornersFromExistingEdges()`: sammelt alle Kanten unter dem zur aktuellen
     Selektion gehörenden Results-Root (root selbst + Interactive-Unterordner, UNABHÄNGIG
     vom Source-Tag), löst sie auf, ruft `computeCornerPoints()`, ersetzt NUR die
     `Source=="auto"`-Eckpunkte (Kanten werden nie angefasst, nie neu erzeugt). Scoping
     identisch zu Compute Relations (aktuelle Selektion → `findCommonAncestor()` →
     `findExistingResultsRoot()`) — bewusste Konsistenzentscheidung, siehe Befunde.
  5. `computeAndBuildResults()` (Compute Relations) erweitert: liest VOR dem Auto-Lauf den
     (unangetasteten) Interactive-Unterordner über `collectResolvedEdgeRelations()`,
     baut daraus `excludePairs` (an `computeRelations()` übergeben, verhindert
     Auto-Duplikate) UND eine `manualRelations`-Liste, die zusammen mit den frischen
     Auto-Relations in `computeCornerPoints()` einfließt (nur für die Eck-Erkennung,
     erzeugt selbst keine neuen Entities). Reihenfolge bewusst wie schon in R5/R6:
     Eck-Berechnung (inkl. möglicher Kantenverlängerung) läuft VOR dem Bau der
     Auto-`ccPolyline`s, damit die ggf. verlängerte Geometrie tatsächlich gebaut wird —
     dafür wird nach `computeCornerPoints()` aus dem kombinierten Vektor der Auto-Anteil
     (erste `autoRelationCount`-Einträge) zurückgeschnitten.
  Commit `fa3b5a03`.

### Befunde (R9h)
- **Scoping-Entscheidung "Update Corners" folgt exakt dem Compute-Relations-Muster**
  (aktuelle Selektion → `findCommonAncestor()` → `findExistingResultsRoot()`), bewusst
  KEIN neuer Mechanismus (z. B. "letzter benutzter Root"). Erfordert, dass beim Klick auf
  "Update Corners" noch eine zur ursprünglichen interaktiven Sitzung passende Selektion
  aktiv ist (z. B. dieselben drei Flächen oder ein gemeinsamer Elternknoten) — im
  B7-Workflow (nur Pick-Pair, kein Compute Relations) ist das der Normalfall, da die
  Plugin-Action ohnehin nur bei nicht-leerer Selektion aktivierbar ist (Konsistenz-
  Trade-off, dokumentiert statt stillschweigend anders gelöst).
- **Eckpunkte tragen (bewusst) keine eigene UniqueID-Metadaten** — anders als Kanten. Sie
  sind nie Input einer weiteren Auflösung (nur Kanten werden von `resolveEdgeRelation()`
  zurückgelesen), daher kein Bedarf.
- **`ccPolyline::getPoint(unsigned)`** (geerbt über `CCCoreLib::Polyline` →
  `ReferenceCloud` → `GenericIndexedCloud`) liefert `const CCVector3*` auf die tatsächliche
  (ggf. bereits durch R5/R6-Kantenverlängerung veränderte) Geometrie — exaktes Gegenstück
  zum bereits dokumentierten `octree->associatedCloud()->getPoint(index)`-Muster, hier
  erstmals auf eine `ccPolyline` selbst angewendet statt auf eine `ccPointCloud`.
- **`CC_TYPES::POLY_LINE`, nicht `POLYLINE`** — Tippfehler beim ersten Versuch vom Compiler
  abgefangen (`ccObject.h`: `POLY_LINE = HIERARCHY_OBJECT | CC_POLYLINE_BIT`).
- **R9g (Sichtbarkeits-Toggle für planare Flächen, B6):** Neue Checkbox "Hide planes"
  (`PlaneRelationsDialog::hidePlanesToggled`-Signal, `setHidePlanesChecked()` zum
  Zurücksetzen ohne Signal-Rückkopplung). `qPlaneRelations`: `collectPlanarCandidates()`
  liefert direkt die aktuell kollektierten planaren Kandidaten-Entities (dieselbe
  Sammel-Semantik wie Compute Relations/"Hide point clouds", aber ohne den
  Vorfahren-Aufstieg — hier sind die Entities selbst das Ziel). `hidePlanarCandidates()`/
  `restorePlanarCandidates()` sind strukturell identisch zu
  `hideObstructingClouds()`/`restoreObstructingClouds()` (eigene Merkliste
  `m_hiddenPlanesPreviousVisibility`, No-op bei bereits Gemerktem, exakter Restore).
  **Bewusst ANDERS als "Hide point clouds": NICHT in `stopInteractiveMode()` eingehängt** —
  die Spec nennt als Restore-Auslöser nur "Abwählen der Checkbox, Dialog-Schließen", explizit
  NICHT Modus-Ende/ESC (B6: "auch MITTEN im Pick-Pair-Modus... weitermachen" — die Sichtbarkeit
  soll die Geste/den Modus überleben). Restore-Hook sitzt daher nur in
  `onHidePlanesToggled(false)` und `onDialogClosingWhileActive()` (Letzteres jetzt
  unbedingt, nicht nur bei aktivem Modus — bereits derselbe Umbau wie für Punktwolken in
  R9e). Commit `f5df49bc`.

### Befunde (R9g)
- **Anker-Highlight übersteht das Ausblenden/Wiedereinblenden ohne Zusatzcode, per
  Code-Nachweis (nicht angenommen):** `ccHObject::draw()` (`ccHObject.cpp:750-810`, bereits
  im R9c/V2-Fund zitiert) prüft `m_visible` und die Temp-Color-/Selektions-Flags als
  UNABHÄNGIGE Bedingungen (`drawInThisContext`, `m_selected`, `isColorOverridden()`-Pfad in
  der jeweiligen `drawMeOnly()`); `ccDrawableObject::setVisible()`
  (`ccDrawableObject.h:57-60`) berührt ausschließlich `m_visible`, nie
  `m_tempColor`/`m_colorIsOverridden`. Ein per `setTempColor()`/`enableTempColor(true)`
  markierter Anker (siehe `setAnchor()`) bleibt daher beim Ausblenden intern markiert und
  zeichnet nach dem Wiedereinblenden automatisch wieder korrekt — keine zusätzliche
  Wiederherstellungslogik nötig oder eingebaut (vermeidet toten/redundanten Code).
- **Keine Doppel-Verklemmen-Gefahr zwischen den beiden Hide-Checkboxen:** Die von
  `collectPlanarCandidates()` gelieferten Entities sind `ccPlane`/`ccFacet`-Instanzen
  (`CC_TYPES::PLANE`/`FACET`), die von `collectObstructingClouds()` gelieferten sind
  `ccPointCloud`-Vorfahren (`CC_TYPES::POINT_CLOUD`) DIESER Entities — strukturell disjunkte
  Typen/Objektidentitäten in CloudCompares Klassenhierarchie (ein `ccPlane` ist nie
  `isKindOf(POINT_CLOUD)` und umgekehrt), die beiden Merklisten können sich also nie
  denselben Zeiger teilen. Gilt unverändert auch nach der R9j-Erweiterung von
  `collectObstructingClouds()` (siehe unten) auf "alle Wolken im Baum".
- **Bewusst kein automatisches "beim Picken sichtbar machen"**: Ist eine Fläche über "Hide
  planes" ausgeblendet, greift beim Pick-Versuch dieselbe `isDisplayedIn()`-Sperre wie bei
  ausgeblendeten Punktwolken (V5-Fakt) — ein Klick auf eine (unsichtbare) Fläche geht damit
  ins Leere und löst die bereits bestehende Miss-Meldung aus. Laut Spec ausdrücklich
  akzeptiertes Verhalten, kein Bug.
- **R9j (Hide-point-clouds erfasst alle Wolken):** Ersetzt die R9e-Vorfahren-Heuristik
  (praxisrelevant als lückenhaft bestätigt, siehe Befund am Sessionanfang). `
  collectObstructingClouds()` durchläuft jetzt den KOMPLETTEN DB-Baum ab `dbRootObject()`
  (expliziter Stack statt Rekursion) und sammelt jede `isKindOf(CC_TYPES::POINT_CLOUD)`-
  Entity, überspringt dabei aber jeden Knoten mit
  `PlaneRelations.CollectionType=="RelationResults"` **samt seines gesamten Unterbaums**
  (kein Abstieg hinein) — ein einziger Check pro Results-Root deckt damit sowohl die
  Eckpunkt-Marker (selbst `ccPointCloud`s!) als auch jede Kanten-eigene 2-Punkt-
  Vertex-Wolke ab, ohne pro Knoten einzeln nach `PlaneRelations.*`-Metadaten suchen zu
  müssen. Merken/Restore-Mechanik (`hideObstructingClouds()`/`restoreObstructingClouds()`)
  unverändert — nur die Kandidatenliste wurde ausgetauscht. Commit `bd1dff43`.

### Befunde (R9j)
- **Ein einziger Metadaten-Check pro Teilbaum statt pro Knoten:** Da `PlaneRelations.
  CollectionType=="RelationResults"` ausschließlich auf dem Results-Root selbst gesetzt wird
  (nicht auf jedem Kind), reicht "beim Auftreffen auf einen solchen Knoten nicht in seine
  Kinder absteigen" aus, um den gesamten Plugin-eigenen Unterbaum (Kanten, deren
  Vertex-Wolken, Eckpunkt-Marker, den Interactive-Unterordner) zuverlässig zu überspringen —
  keine Notwendigkeit, Eckpunkt-Marker einzeln an ihrem `.Type=="CornerPoint"` zu erkennen.
- **Kein Bedarf, den `m_resultsRoot`-Komfort-Cache zu benutzen:** Die Traversierung braucht
  keinen Bezug zu einem bestimmten Root — sie schließt PAUSCHAL jeden Knoten mit der
  Results-Root-Metadatur aus, unabhängig davon, unter welchem Elternknoten er hängt (mehrere
  gescopte Roots aus verschiedenen Szenen, R8, werden dadurch alle korrekt übersprungen, ohne
  sie einzeln aufzählen zu müssen).

- **R9i (Leertaste toggelt Pick-Pair-Modus, B8):**
  **V9-Befund:** Leertaste ist frei. `Qt::Key_Space` wird im Repo nur innerhalb einzelner
  Werkzeugdialoge selbst gebunden (`ccGraphicalSegmentationTool.cpp`,
  `ccSectionExtractionTool.cpp`, `ccGraphicalTransformationTool.cpp`,
  `qCompass/ccCompassDlg.cpp` — jeweils über `ccOverlayDialog::addOverriddenShortcut`), NICHT
  global in `MainWindow` oder `ccGLWindowInterface` (kein Treffer für `Key_Space` in
  `libs/qCC_glWindow` oder ein `setShortcut`/globales Tastenkürzel in `qCC/mainwindow.cpp`).
  Kein Konflikt zu erwarten.
  **V10-Befund:** Mechanismus verifiziert, nicht angenommen. `ccOverlayDialog`
  (`libs/CCPluginAPI/include/ccOverlayDialog.h`, von `qCompass` UND mehreren qCC-Tools
  produktiv genutzt) installiert dafür einen `eventFilter()` auf **allen**
  `QApplication::topLevelWidgets()` (`linkWith()`), gecodet fürs Segmentierungs-/
  Abschnitts-Werkzeug-Muster (Space = "Pause"-Button, ESC = "Abbrechen"). Für unseren
  `QDialog(parent, Qt::Tool)`-Werkzeugdialog (T18-Muster) wäre die Übernahme dieser Basisklasse
  zu invasiv (erzwingt `Qt::FramelessWindowHint` + eigene `start()`/`stop()`/`linkWith()`-
  Lebenszyklus-Semantik, hätte unser bereits validiertes Fenster-/Aktivierungsverhalten aus
  R9c-R9j riskiert). Stattdessen: `QShortcut(QKeySequence(Qt::Key_Space), this)` mit
  `setContext(Qt::ApplicationShortcut)` — dokumentiertes Qt-Verhalten "feuert unabhängig davon,
  welches Fenster der Anwendung gerade den Fokus hat", ohne eigene Fensterverwaltung. Neuer,
  additiver Abschnitt "Fokus-unabhängige Tastenkürzel für Werkzeugdialoge" in `AGENTS.md`
  (SeededPlane-Fakt-Muster T16/T17/T18 fortgeführt) — SeededPlane erhält denselben Mechanismus
  bei Bedarf in einer Folgesession, hier nicht angefasst.
  **Umsetzung:** `PlaneRelationsDialog`-Konstruktor legt den `QShortcut` an, verbunden mit
  neuem `private slot onSpaceShortcutActivated()`. Der Slot prüft `isVisible()` (Requirement
  1: nur aktiv, solange der Dialog offen ist) und `QApplication::focusWidget()` gegen
  `QAbstractSpinBox`/`QLineEdit`/die Tabelle (inkl. `m_table->isAncestorOf(focused)` für deren
  Viewport, das eigentliche Fokusziel ohne In-Place-Editoren) — bei Treffer kein Toggle
  (Requirement 2). Sonst `emit pickPairButtonClicked()` — **derselbe Signalpfad wie der
  Button** (Requirement 1: "gleicher Code-Pfad"), `qPlaneRelations::onPickPairButtonClicked()`
  bleibt gänzlich unangetastet. Die Statuszeilen-Meldung bei jedem Moduswechsel (Requirement 3)
  war dadurch bereits automatisch erfüllt (dieselbe bestehende Logik in
  `onPickPairButtonClicked()`), keine Zusatzarbeit nötig. Commit `98d88223`.

### Befunde (R9i)
- **`ccOverlayDialog` bewusst NICHT als Basisklasse übernommen:** Träfe zwar exakt unser
  Bedürfnis ("ein Tastenkürzel, unabhängig vom Fokus"), erzwingt aber
  `Qt::FramelessWindowHint` (passt nicht zum T18-validierten `Qt::Tool`-Fensterrahmen) und
  eine eigene Prozess-Lebenszyklus-API (`start()`/`stop()`/`linkWith()`), die mit unserem
  bereits mehrfach validierten `show()`/`raise()`/`activateWindow()`-Fensterverhalten
  (R9c/R9f) kollidieren würde. `Qt::ApplicationShortcut` erreicht denselben Effekt ohne
  Fensterverwaltungs-Nebenwirkungen — bewusste, dokumentierte Abweichung vom
  Repo-internen Referenzmuster, kein Versehen.
- **Kein `isKindOf`/Ahnenketten-Aufwand nötig, um "Eingabe-Widget" zu erkennen:** Da unsere
  Spinboxen alle `QDoubleSpinBox` (⊂ `QAbstractSpinBox`) sind und die Tabelle
  `NoEditTriggers` hat (kein In-Place-Editor, der Viewport selbst ist das Fokusziel), decken
  drei einfache `qobject_cast`/`isAncestorOf`-Prüfungen den gesamten aktuellen
  Eingabe-Widget-Bestand des Dialogs ab — keine generische "ist das ein Eingabe-Widget"-
  Heuristik nötig.

### Automatisch validiert (gesamte Session R9f/R9h/R9g/R9j/R9i)
- Nach jedem der fünf Tasks `qPlaneRelations`-Release-Target grün gebaut
  (`cmake --build ... --target qPlaneRelations --config Release`).
- `qPlaneRelationsTests.exe`: 32/32 grün (28 Bestand + 4 neue `RelationEngine_R9h_*`) —
  einmal direkt nach R9h (Engine-Änderung) und erneut am Sessionende als
  Abschluss-Regressionscheck (R9g/R9j/R9i rühren die Engine nicht an).

### Nicht automatisch validiert
- **Komplette manuelle qCC-Abnahme von R9f/R9h/R9g/R9j/R9i steht aus** — insbesondere P2
  (Nur-manuell-Workflow, fachlicher Kernnachweis von B7/R9h) und P1 (ob die
  Fensteraktivierungs-Absicherung B5 tatsächlich behebt, siehe V6-Unsicherheit) wurden nur
  im Code, nie in qCC geklickt. Siehe Prüfliste unten.
- Kein `cmake --install` in dieser Session ausgeführt; Johannes muss vor der Abnahme
  installieren.
- **R9f/B5 bleibt mit Restunsicherheit behaftet** (siehe V6/Befunde oben) — die
  Fenster-Aktivierungs-Absicherung deckt nachweislich nur das "frisch geöffneter Dialog"-
  Szenario ab, nicht zwingend "Fokus lag auf dem GL-Fenster, Dialog war schon offen". Falls
  P1 dort weiterhin fehlschlägt, ist eine Folgesession mit echtem interaktivem Debugging
  nötig (kein weiterer Versuch ohne GUI-Zugriff).
- **R9h/`resolveEdgeRelation()`-Skip-Pfad ungetestet in echter qCC-Szene:** Der Pfad
  "Alt-Kante ohne UniqueID-Metadaten wird übersprungen, Statushinweis erscheint" ist nur
  durch Code-Lesen abgesichert (Metadaten-Existenzprüfung `hasMetaData()`), nicht durch
  einen echten Klick auf eine Vor-R9h-Kante in qCC.

### Offen
- **Komplette manuelle qCC-Abnahme von R9f/R9h/R9g/R9j/R9i** (siehe Prüfliste unten),
  höchste Priorität — P2 (Nur-manuell-Workflow) und P3 (Auto+interaktive Eck-Union) als
  fachliche Kernnachweise dieser Session.
- B5/R9f bleibt ggf. nur teilweise behoben (siehe oben) — kein bekannter Bug im
  Plugin-Code selbst, aber auch kein abschließender Nachweis der Ursache.
- Kein Trimmen (R10, weiterhin geparkt, jetzt mit Vorentscheidungen in `projectPlan.md`
  dokumentiert: Klick 1 = Zielfläche, Klick 2 = Schneidfläche, "Trim both"-Checkbox,
  sofortiges Trimmen, Facet-Weg als Plan A), kein CAD-Export, keine
  RelationGraph-Persistenz — weiterhin "Später".

### Gesammelte manuelle qCC-Prüfliste für Johannes (R9f/R9h/R9g/R9j/R9i)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen.

1. **P1 (R9f, B5):** Plugin-Action anklicken (Dialog frisch geöffnet) → sofort auf
   "Compute Relations" klicken → Berechnung läuft mit EINEM Klick. Dialog offen lassen, in
   die 3D-Ansicht klicken (Fokus wechselt aufs GL-Fenster), dann direkt auf "Compute
   Relations" klicken → auch hier EIN Klick genügt. **Falls letzteres weiterhin zwei Klicks
   braucht: bitte explizit rückmelden — bekannte Restunsicherheit (V6), kein Kontrollverlust
   des Agenten.**
2. **P2 (R9h, kritischster Punkt):** Nur-manuell-Workflow — drei Flächen selektieren
   (Plugin-Action aktiviert sich, Dialog öffnet passiv), **KEIN** Klick auf "Compute
   Relations", stattdessen "Pick Pair" aktivieren und alle drei Kantenpaare interaktiv
   erzeugen. Dann "Update Corners" klicken → ein Eckpunkt erscheint an der erwarteten
   Raumecke; die drei interaktiven Kanten bleiben dabei unverändert (keine neuen/veränderten
   Kanten).
3. **P3 (R9h):** Auf derselben (oder einer neuen) Szene: "Compute Relations" ausführen bei
   bereits vorhandener interaktiver Kante → die Eckpunkt-Berechnung berücksichtigt die
   interaktive Kante (Eckpunkt erscheint auch dort, wo die Auto-Erkennung allein keine Kante
   gefunden hätte); keine doppelte Auto-Kante für das interaktiv abgedeckte Paar; die
   interaktive Kante bleibt unangetastet. Erneuter "Compute Relations"-Lauf ersetzt den
   Auto-Kanten-/Eckpunktsatz deterministisch (keine Duplikate, keine Karteileichen).
4. **P4 (R9g):** "Pick Pair" aktivieren, ersten Klick setzen (Anker/Highlight/Gummiband
   sichtbar) → OHNE den Modus zu verlassen "Hide planes" anhaken → Flächen verschwinden,
   Anker-Highlight (die eine noch sichtbare/gerade ausgeblendete Fläche) bleibt in seinem
   Zustand korrekt nachvollziehbar → wieder ausschalten → Flächen zurück, Anker-Highlight
   intakt → zweiten Klick auf die (jetzt wieder sichtbare) zweite Fläche → Kante entsteht wie
   gewohnt.
5. **P5 (R9j):** Szene mit einer Punktwolke, die eine ihrer Ebenen ALS GESCHWISTER (nicht als
   Vorfahre) im Baum hat (typische SeededPlane-Szene) UND einer zweiten Wolke auf einer ganz
   anderen Baum-Ebene (z. B. eine unabhängig geladene Wolke) → "Hide point clouds" anhaken →
   BEIDE Wolken verschwinden; Kanten und Eckpunkt-Marker (magenta) bleiben sichtbar.
6. **P6:** Beide Checkboxen ("Hide point clouds", "Hide planes") in verschiedenen
   Reihenfolgen an-/ausschalten (z. B. erst Wolken, dann Flächen, dann Wolken wieder aus,
   dann Flächen wieder aus; und umgekehrt) → keine Zustandsverklemmung, jede Checkbox stellt
   exakt ihren eigenen Vorzustand wieder her, unabhängig von der anderen.
7. **P7 (R9i):** Bei sichtbarem Dialog Leertaste drücken, während die 3D-Ansicht fokussiert
   ist → Pick-Pair-Modus startet (Button-Text/-Optik wechselt, Statuszeile meldet es). Erneut
   Leertaste → Modus endet (zweistufige ESC-Leiter-Semantik bleibt dabei unangetastet, siehe
   P8). In eine Parameter-Spinbox klicken (Fokus dort) und Leertaste drücken → KEIN
   Moduswechsel.
8. **P8 (Regression):** Kein Auto-Compute beim Öffnen des Dialogs (R9c) weiterhin gültig;
   R9d-Replace-Schutz (interaktive Kante übersteht "Compute Relations") weiterhin gültig
   (siehe auch P3 oben); zweistufige ESC-Leiter (mit/ohne Anker) weiterhin wie gehabt;
   Kamera-Rotation zwischen den beiden Pick-Pair-Klicks weiterhin uneingeschränkt möglich.

### Nächster Schritt
1. **Johannes führt die Prüfliste oben durch**, insbesondere P2 (Nur-manuell-Workflow) und
   P3 (Auto+interaktive Eck-Union) als fachliche Kernnachweise dieser Session, sowie P1 zur
   Klärung, ob B5 vollständig oder nur teilweise behoben ist.
2. Bei Befunden: kleine Nachbesserungs-Tasks spezifizieren, nicht rückwirkend
   R9f/R9h/R9g/R9j/R9i umschreiben. Falls P1 weiterhin fehlschlägt: Folgesession mit
   echtem interaktivem Debugging (Logging, das ein Mensch beim Klicken beobachten kann)
   statt weiterer Spekulation ohne GUI-Zugriff.
3. Danach: R10 (Trimmen, Vorentscheidungen bereits in `projectPlan.md` festgehalten: Klick
   1 = Zielfläche, Klick 2 = Schneidfläche, "Trim both"-Checkbox, sofortiges Trimmen,
   Facet-Weg als Plan A) als nächster Meilenstein — noch nicht im Detail spezifiziert,
   vorher neu planen. Backlog aus dem Meilenstein-3-Pivot (Makro-UIX, Hover-Highlight,
   Gummiband-Strichelung) weiterhin offen.
