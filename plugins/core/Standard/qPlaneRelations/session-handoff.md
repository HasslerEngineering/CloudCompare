# Session-Handoff: qPlaneRelations (kompakt)

Original-Log: `session-handoff_part1.md`. Dieses Dokument ist die verdichtete Arbeitsfassung
fuer neue Agenten. Repo-Regeln stehen in `AGENTS.md`; fachliche Wahrheit/Backlog in
`projectPlan.md`.

## Aktueller Stand

R11f, R11i, R11h, R11g, R11j, R11k, R11m, R11l sind umgesetzt. Build und Engine-Tests zuletzt
gruen: `qPlaneRelations` Release-Target gebaut, `qPlaneRelationsTests.exe` 53/53 gruen,
`cmake --install` erfolgreich.

**Abnahmeergebnis P1-P5 (R11j/R11k/R11m/R11l-Runde): VOLLSTAENDIG BESTANDEN.** Alle Pruefpunkte
positiv, insbesondere das Rundlauf-Szenario (P1) konvergiert wie erwartet. Damit ist R11 komplett
abgeschlossen, keine offenen Befunde aus dieser Runde.

### Design-Entscheidungen fuer die naechste Runde (R12, von Johannes getroffen)

1. **Pick Pair entfaellt ersatzlos** (Button + Gestenmodus) -- Pick & Trim und Close Corner
   decken den Nutzen ab. -> **R12a**.
2. **Space-Shortcut entfaellt ERSATZLOS**, kein Rebind -- bei zwei gleichwertigen Modi (Pick &
   Trim, Close Corner) ist ein einzelner Toggle mehrdeutig. -> **R12a**.
3. **Ergebnistabelle einklappbar, Default eingeklappt**; Compute Relations/Update Corners/
   Parameter bleiben sichtbar. -> **R12b**.
4. **Trim-Checkboxen fest bei den Buttons** (kein separater Bereich). -> **R12b**.
5. **Stippling-Optik bleibt** (kein Opaque-facets-Umbau jetzt); "Opaque facets" bleibt Backlog,
   Wiedervorlage-Trigger: DXF-Export oder Kunden-Screenshots verlangen es.

Neue Tasks R12a/R12b/R12c geplant, Reihenfolge verbindlich R12a -> R12b -> R12c; R12c bei
Kontextbudget-Knappheit abtrennbar.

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

- **RelationEngine:** Auto-Kanten, erzwungene Pick-Pair-Kanten, Eckpunkte, Kantenverlaengerung,
  Abschattungs-Gate, `trimConvexPolygon()`, `expandConvexPolygonToPoint()`.
- **Pick Pair:** Klick-Move-Klick-Geste, 2D-Gummiband/Ankermarker, Rotation/Pan/Zoom zwischen
  Klicks erlaubt, Space toggelt den Modus, ESC erst Geste dann Modus.
- **Pick & Trim:** Klick 1 = Zielflaeche, Klick 2 = Schneidflaeche, `Trim both` optional,
  atomarer Abbruch bei Nicht-Success, Kontaktkante wird erzeugt/aktualisiert.
- **Close Corner:** Drei Flaechen picken, optional `Trim all`; verkettete Trims werden bis zum
  gemeinsamen Eckpunkt expandiert, Constraints aus frueheren Trims begrenzen die Expansion.
- **Undo/Redo:** Ctrl+Z und Ctrl+Y/Button, snapshot-basiert, kein Recompute. UID-Rewrites halten
  aeltere Undo-/Redo-Eintraege nach wiederhergestellten Objekten konsistent.
- **Sichtbarkeit:** `Hide point clouds` traversiert den DB-Baum und ueberspringt RelationResults.
  `Hide planes` wirkt auch auf `ccFacet`-Kompositkinder. Restore respektiert Superseded-Status.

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
- **R9/R10 Basis:** Scope-getrennter Results-Root, Pick Pair, Update Corners, Hide-Checkboxen,
  Space-Shortcut, Pick & Trim.

## Bekannte Stolperstellen

- Ohne echte qCC-Interaktion bleiben die UI-/DB-Tree-Pfade nur per Codeanalyse abgesichert.
  Engine-Tests decken qCC_db-/Picking-/Undo-Baumlogik nicht vollstaendig ab.
- Bei install fehlgeschlagen zuerst laufende `CloudCompare.exe` suchen; die DLL war mehrfach
  durch offene Instanzen gesperrt.
- Keine blinde Reparatur an `trimConvexPolygon()`/Adapter-Winding: fruehere Hypothesen dazu
  wurden durch Tests/Experimente widerlegt; B12 war Supersession-Sichtbarkeit.
- `ccPickingHub` ist der Plugin-Weg fuer Picking; direkter `startPicking()`-Zugriff ist
  `protected`.
- `ccPointCloud`-Farbe braucht `setColor()` plus `showColors(true)`; Polyline-TempColor ist
  separat und funktioniert direkt.

## Naechste Arbeit nach Johannes' Rueckmeldung

Wenn P1-P5 (neue Liste oben) gruen sind: Handoff fortschreiben und naechsten fachlichen Task aus
`projectPlan.md`/Backlog planen. Wenn ein Punkt fehlschlaegt: Befund isolieren, reproduzierbaren
Minimalpfad notieren, dann genau einen kleinen Fix-Task daraus schneiden (naechste Kennung wohl
R11n).
