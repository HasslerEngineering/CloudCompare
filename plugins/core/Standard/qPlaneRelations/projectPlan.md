> **FROZEN (2026-07-10)** — weiterentwickelt als `qSemiAutoRecon`, siehe
> `plugins/core/Standard/qSemiAutoRecon/docs/projectPlan.md`. Stand M1: nur SeededPlane wurde
> migriert; der `qPlaneRelations`-CODE selbst ist noch UNVERAENDERT und bleibt bis Batch M2 der
> aktive, produktiv gebaute Stand (weiterhin `PLUGIN_STANDARD_QPLANE_RELATIONS=ON` im Build).
> Nur die Doku-Fuehrung wechselt schon jetzt auf `qSemiAutoRecon/docs/`, damit beide Plugins
> denselben Migrationsplan referenzieren. Diese Datei bleibt unveraendert als Referenz stehen.

# Projektplan: qPlaneRelations (kompakt)

Original-Plan: `projectPlan_part1.md`. Dieses Dokument ist die agentische Arbeitsfassung.
Handoff/aktueller Validierungsstand: `session-handoff.md`. Repo-weite Regeln und Build-Recipe:
`AGENTS.md`.

Stand 2026-07-06: R11 komplett (inkl. R11j/R11k/R11m/R11l), sowie R12a/R12b/R12c implementiert,
Build gruen, `qPlaneRelationsTests.exe` 53/53 gruen, Installation zuletzt erfolgreich. Manuelle
qCC-Abnahme P1-P5 (R12-Runde) ist offen; siehe `session-handoff.md`.

## Vision

`qPlaneRelations` ist ein CloudCompare-Plugin fuer Aufmass-zu-CAD-Workflows. Es konsumiert
planare Entitaeten aus beliebiger Quelle, berechnet Flaechenbeziehungen, erzeugt nutzbare
Kanten/Ecken und erlaubt gezieltes interaktives Trimmen/Schliessen von Ecken.

Verbindlicher Design-Constraint: quellenagnostisch bleiben. qRANSAC_SD, SeededPlanePlugin,
manuell erzeugte `ccPlane`/`ccFacet`-Objekte und spaetere Quellen sind gleichberechtigt.
Geometrie ist die Schnittstelle; Metadaten sind Anreicherung, nie Voraussetzung. Kein
Namens-Parsing als API.

## Aktueller Funktionsumfang

- Rekursive Sammlung von `ccPlane` und `ccFacet`.
- Paarweise Klassifikation: koplanar, parallel, schneidend.
- Geclippte Schnittkanten als `ccPolyline` unter scope-getrennten Results-Roots.
- Eckpunkt-Erkennung aus Auto- und interaktiven Kanten, inklusive Kantenverlaengerung und
  Abschattungs-Gate.
- Pick & Trim: zwei Flaechen picken, optional `Trim both`, Ergebnis als trimmbares Facet.
- Close Corner: drei Flaechen picken, optional `Trim all`, Ecke mit Kanten und Constraints
  schliessen (verletzte fruehere Constraints werden ueberstimmt, nicht abgebrochen, R11k).
- Hide point clouds / Hide planes (uebersteht Werkzeug-/Modenwechsel, R11l), ESC-Leiter.
- Undo/Redo fuer interaktive Aktionen.
- R12a: Pick Pair und der Space-Shortcut wurden ersatzlos entfernt -- Pick & Trim/Close Corner
  sind die einzigen verbleibenden interaktiven Modi.

## Architektur

```text
qPlaneRelations/
  RelationEngine.{h,cpp}       # CC-/Qt-freier Rechenkern
  PlanarEntityAdapter.{h,cpp}  # qCC_db-Grenze: ccPlane/ccFacet -> PlanarSurface
  qPlaneRelations.{h,cpp}      # Plugin, Selektion, Orchestrierung, DB-Entities
  PlaneRelationsDialog.*       # UI, Parameter, Buttons, Shortcuts
  tests/                       # CC-/Qt-freie Engine-Tests
  experiments/                 # qCC_db-nahe Entscheidungs-/Diagnose-Targets
```

`RelationEngine` bleibt die bevorzugte Stelle fuer testbare Geometrie. qCC_db-/UI-/DB-Tree-
Logik ist schwer automatisierbar und braucht besonders klare Invarianten plus manuelle
Pruefpunkte.

## Kernmodelle

`PlanarSurface` ist CC-frei:

- normalisierte Normale
- `d` in der Konvention `normal . x = d`
- geordnetes 3D-Randpolygon in der Ebene
- Source-Name und interne ID
- optionale Trim-Constraints aus Facet-Metadaten

Adapter-Regeln:

- `ccPlane`: Normale/Zentrum/Transformation verwenden; Rechteck-Boundary rekonstruieren.
  Nicht `getEquation()` blind uebernehmen, weil dessen Vorzeichenkonvention abweicht.
- `ccFacet`: `getPlaneEquation()` passt zur `normal . x = d`-Konvention; Konturpolyline ist
  die Boundary. Facets ohne Kontur ablehnen.
- `ccFacet::getSurface()` nicht benutzen; der Wert ist historisch unzuverlaessig/toter Code.

## Verbindliche Invarianten

- Results-Roots sind nach gemeinsamem Vorfahren der aktuellen Quellen gescoped. Kein Lauf darf
  fremde Szene-/Wolken-Roots ersetzen.
- Kantenidentitaet laeuft ueber Source-UniqueIDs plus Provenienz/Lineage, nicht ueber Namen.
- Interaktive Kanten werden von Compute Relations nicht ersetzt; Auto-Kanten/-Ecken duerfen
  deterministisch ersetzt werden.
- Superseded Originalquellen bleiben erhalten und werden ausgeblendet. Plugin-eigene
  Zwischen-Facets duerfen geloescht werden, wenn Provenienz und Undo-Snapshots erhalten bleiben.
- Getrimmte Facets tragen `TrimSourceChain` und `PlaneRelations.TrimConstraints`.
- Beim Wiederherstellen immer vollstaendige Metadaten-Snapshots kopieren, keine
  Feld-fuer-Feld-Liste pflegen.
- `ccFacet` ist ein Komposit: Kontur und Polygon-Mesh sind eigene Kinder. Sichtbarkeit,
  Highlight, Display-Zuweisung und Supersession-Hide muessen diese Kinder beruecksichtigen.
- Facet-Picks koennen als Mesh-Kind eintreffen; Picking muss zum Facet-Vorfahren aufsteigen.
- Close Corner darf fruehere Trims nicht rueckgaengig machen. Liegt der Eckpunkt hinter einem
  gespeicherten Constraint, atomar abbrechen.
- Wiederholte Trims/Corner-Laeufe aktualisieren vorhandene Paar-Kanten entlang der Lineage statt
  Duplikate zu erzeugen.
- Undo/Redo ist snapshot-basiert. UID-Wechsel nach Restore muessen in Undo- und Redo-Stacks
  nachgezogen werden. Neue Aktionen nach Undo leeren Redo.
- Facet-Namen duerfen maximal ein trailing ` (trimmed)` tragen.

## Geometrie-Semantik

Paarbeziehungen:

- Koplanar: Normalenwinkel innerhalb Toleranz und Ebenenabstand innerhalb Toleranz.
- Parallel: Normalenwinkel innerhalb Toleranz, nicht koplanar.
- Schneidend: Schnittgerade aus zwei Ebenen, dann pro Flaeche ein Intervall auf der Linie.
  Kante ist der Schnitt der beiden Intervalle; leere/zu kurze Intervalle erzeugen keine Kante.
- Naehe-Gate erlaubt realistische SLAM-/MLS-Luecken; weit entfernte Phantom-Kanten bleiben raus.

Ecken:

- Drei-Ebenen-Schnitt per Cramer/Kreuzproduktformel.
- Gates: Determinante, Kanten-Topologie, Abstand, Abschattung.
- Kantenverlaengerung mutiert `PlaneRelation` vor dem Bau der `ccPolyline`.

Trimmen:

- Klickpunkt definiert die Behalten-Seite.
- `trimConvexPolygon()` clippt oder verlaengert konvexe Polygone.
- `expandConvexPolygonToPoint()` wird bei Close Corner genutzt, aber nur unter Beachtung alter
  Trim-Constraints.
- Ergebnis-Facets werden als Geschwister der Quelle eingefuegt, mit Mesh-Fallback,
  Display-Propagation und Provenienzmetadaten.

## UI- und qCC-Regeln

- Interaktion nutzt `ccPickingHub::addListener()`; direkter `startPicking()`-Zugriff ist
  `protected`.
- Pick Pair, Pick & Trim und Close Corner sind gegenseitig exklusive Modi.
- Space toggelt nur Pick Pair und ignoriert fokussierte Eingabe-Widgets.
- ESC: mit Anker/Geste zuerst Geste abbrechen, ohne Anker Modus beenden.
- Overlay-Entities per `addToOwnDB()` muessen nach `removeFromOwnDB()` explizit geloescht
  werden.
- Nach programmatischen DB-Aenderungen explizit redraw/refresh ausloesen.
- `ccPointCloud`-Marker brauchen `setColor()` plus `showColors(true)`; `ccPolyline`-TempColor
  funktioniert direkt.

## Meilensteinstatus

| Bereich | Status |
|---|---|
| M1 Paarrelationen/Kanten/Tabelle | erledigt und grundlegend validiert |
| M2 Ecken/Kantenverlaengerung/Abschattung | erledigt und validiert |
| M3 Interaktives Pick Pair, gescopte Roots, Hide/Shortcuts | erledigt, spaetere Fixes integriert |
| R10 Pick & Trim / Facet-Erzeugung / Supersession | erledigt |
| R11 Undo, Close Corner, Provenienz, Constraints, Redo | erledigt |
| R11j-R11l Constraint-Verlaengerung, Ueberstimmen, Kantenpflege, Hide-Zustand | erledigt und validiert (P1-P5 bestanden) |
| R12a-R12c Pick-Pair-Entfernung, Dialog-Layout, Encoding/Konsolen-Log | erledigt, manuelle P1-P5 offen |
| R13 DXF-/CSV-Export | implementiert (Direktanbindung an `dxflib`, wie `qSRA`), Build+Tests (58/58) gruen, installiert; manuelle P1-P4-Abnahme offen |

Bekannte, akzeptierte Konsequenz aus R11k (Design revidiert): Wenn Close Corner einen verletzten
frueheren Trim-Constraint ueberstimmt, kann die neue konvexe Huelle auch abseits des Eckpunkts
Flaeche jenseits des alten Schnitts hinzufuegen (die Huelle ist nicht auf den unmittelbaren
Eckbereich beschraenkt). Korrektur ist ein Nachtrim, der dank R11j konvergiert (normale Trims
respektieren jetzt Constraints im Verlaengern-Zweig).

## Offene Validierung

Keine neue Implementierung beginnen, solange Johannes nicht die aktuelle P1-P5-Pruefliste aus
`session-handoff.md` (Abschnitt "Wichtigste offene Abnahme") zurueckgemeldet hat, ausser es gibt
einen neuen expliziten Auftrag.

Wenn P1-P6 gruen sind:

1. `session-handoff.md` aktualisieren.
2. Diesen Plan nur dann fortschreiben, wenn eine dauerhafte Regel, ein Architekturentscheid oder
   ein neuer Backlog-Punkt entsteht.
3. Naechsten fachlichen Task aus dem Backlog oder aus Johannes' Rueckmeldung schneiden.

Wenn ein Punkt fehlschlaegt:

1. Minimalen Repro-Pfad festhalten.
2. Betroffene Invariante identifizieren.
3. Einen kleinen Task R11j/R11k/... formulieren.
4. Erst dann implementieren.

## Backlog

Stand nach Backlog-Triage (Johannes, 2026-07-06); Details siehe `session-handoff.md`.

- **Task R13 -- IMPLEMENTIERT, manuelle P1-P4-Abnahme offen** (siehe `session-handoff.md`):
  CAD-/DXF-Export von Kanten/Eckpunkten/Facet-Konturen. Ziel: SolidWorks-Importierbarkeit;
  DXF-3D-Drahtmodell (Layer EDGES/CORNERS/OUTLINES, Global-Shift-korrekt via `toGlobal3d()`) +
  CSV-Companion je Facet (Name, Stuetzpunkt+Normale+[a,b,c,d], Konturpunkte) als Datenbasis fuer
  spaetere native SolidWorks-Rekonstruktion per VBA-Makro (Makro nicht Teil von R13). STL nur
  Notloesung, nicht geplant. **V50-Ergebnis:** der gemeinsame `qCC_io`-DXF-Filter vergibt Layer
  pro Entity (auto-nummeriert), nicht pro Kategorie -- daher Direktanbindung an `dxflib`
  (Praezedenzfall `qSRA`) statt `DxfFilter::saveToFile()`; Details/Beleg in `session-handoff.md`.
- **NICE TO HAVE:** Hover-Highlight waehrend Move-Phase.
- **NICE TO HAVE** (Ersatz fuer die gestrichene Gummiband-Strichelung): Persistente
  Visualisierung der ersten Auswahl beim Close Corner. Johannes kann mit der aktuellen
  Implementierung gut leben — niedrige Prioritaet.
- **NICE TO HAVE:** Opaque-facets-Option statt stippled/transparenter ccFacet-Optik.
  Wiedervorlage-Trigger: falls gestippelte Optik bei DXF-Export-Nachbearbeitung oder
  Kunden-Screenshots stoert; dann eher globaler Default als Checkbox.
- **GEPARKT:** Optionaler CGAL-Buildpfad. Wird faellig mit T22-Konturtreue (nicht-konvexe
  Ist-Konturen, z. B. L-foermiger Boden) oder Oeffnungs-Handling (Fenster/Tueren als Loecher im
  Facet) — beides erfordert beliebige Polygon-Triangulation; bis dahin ist jedes Facet per
  Konstruktion konvex und die Faecher-Triangulation ausreichend.
- **GEPARKT:** Treppenerkennung (perspektivisch interessant, Grundfunktionalitaet hat Vorrang).

Gestrichen (Triage 2026-07-06):
- RelationGraph-Persistenz und inkrementelle Updates — Workflow ist interaktiv, Compute
  Relations rechnet billig neu; Persistenz ueber Datei-Speichern/Neuoeffnen hinweg ohne
  praktischen Mehrwert (Klarstellung: war NICHT sitzungsuebergreifendes Undo).
- Makro-UIX (Filter, Tabelle-zu-3D-Verknuepfung, Slider/Live-Vorschau, CSV-Export). Teilaspekt
  CSV-Export geht in R13 (Companion) bzw. den geplanten Evaluation-Reiter auf. Slider/Live auch
  fuer SeededPlane verworfen (Performance: Live-Re-Grow waere O(Wolke) je Tick; Refit-Kadenz
  liefert bereits Live-Feedback).
- Gummiband-Strichelung selbst (Ersatz s. o.).

## Ausblick: Plugin-Fusion

Beide Plugins werden zu einem Plugin "Semi-Automatic Surface Reconstruction" (Arbeitstitel
qSemiAutoRecon, Name vorlaeufig bis Maintainer-Feedback) mit drei Reitern fusioniert:
(1) Seeded Planes, (2) Trim & Relations, (3) Evaluation (neu: gescopte Cloud-zu-Facet-Distanzen
als Scalar Field, Kennzahlen je Flaeche, Berichts-/CSV-Export). Ziel: Contribution ins
CloudCompare-Upstream-Projekt (PR). Migrationsplan in Batches M1-M3 existiert auf
Planungsebene; Upstream-RFC (GitHub Discussion) wird vor Merge-Beginn gepostet. Konsequenzen ab
sofort: neue UI-Strings auf Englisch, CC-Konventionen fuer neuen Code verbindlich;
Bestands-Angleichung erfolgt im Zuge des Merges, nicht als separater Vorab-Durchgang.
`qPlaneRelations` wird darin Reiter 2 "Trim & Relations".

## Pflege

Dieser Plan soll knapp bleiben. Historische Diagnose, erledigte Spezifikationen und lange
Nachweise gehoeren ins Handoff oder ins Archiv `projectPlan_part1.md`. Neue Eintraege hier nur,
wenn sie kuenftige Entscheidungen direkt steuern.
