# projectPlan — qFloorPlan (G-Serie, Arbeitstitel)

Angelegt: 2026-07-20 (Planungsebene, Auftrag Johannes). Status: **nicht begonnen**.
Verbindliche Grob-Spec: `plugins/core/Standard/qSemiAutoRecon/docs/Roadmap.md`, Abschnitt 6
(Phase 4 — G-Serie) und Entscheidungsregister (D6/D7/D8 offen).

## 1. Zweck und Einordnung

Aus dem Facet-Modell entstehen Wände/Platten MIT DICKE — der Schritt von "Flächen" zu
"Bauteilen". Ausgabe als bemaßbarer 2D-Grundriss, perspektivisch als Volumengeometrie.
Kern-Deliverable im Bestandsaufmaß.

- Eigenes Plugin, **fork-only bis auf Weiteres** (D6 offen: Upstream-Option offenhalten →
  englische UI-Strings von Anfang an, keine Fork-Abhängigkeiten einbauen).
- Kopplung an qSemiAutoRecon NUR über DB-Tree/Metadaten (Leitplanke 0.2) — Grundlage ist
  das Schnittstellen-Dokument `qSemiAutoRecon/docs/metadataKeys.md` (existiert seit R20,
  2026-07-20; X0 ist entfallen — die X-Serie wurde in qSemiAutoRecon integriert, s.
  `qSemiAutoRecon/docs/xSeriesPlan.md`).
- Leitplanke 0.4: keine Mutation von Nutzdaten; Elemente sind NEUE Entities.

## 2. Voraussetzungen

- **S1 Snapping ist PFLICHT-Vorstufe im Workflow** (nicht Option): Elementbildung setzt
  regularisierte (exakt parallele/orthogonale) Flächen voraus. S1 ist seit 2026-07-19
  umgesetzt ("Regularize planes...", Reiter 2).
- **S2 Arbeits-KS** (umgesetzt 2026-07-20): Grundriss-Schnitthöhe bezieht sich auf den
  S2-Boden (Z=0 des aktiven Frames); Export läuft im Arbeits-KS.
- **Export-Zugang (vormals "X3", entfallen 2026-07-20):** Der Grundriss-Export nutzt die
  qSemiAutoRecon-Export-Schicht (R13/R19 + WorkingFrame). Da qFloorPlan ein Satellit OHNE
  Plugin-Link bleibt, ist die ZUGANGSFORM vor G2 zu entscheiden (nummerierte Optionen an
  Johannes): gemeinsame fork-interne Static-Library vs. Datenstrom-Übergabe — s.
  `qSemiAutoRecon/docs/xSeriesPlan.md` Abschnitt 4. G1 ist davon unabhängig.
- **HARTE VORAUSSETZUNG (Review-Befund 2026-07-20): R20 — Topologie-Persistenz.** ~~Die
  Corner-/Kanten-Topologie aus qSemiAutoRecon (T-Stöße, L-Ecken, Kante↔Facet-Paare) muss
  .bin-fest als Metadaten-Konvention vorliegen, BEVOR G1/G2 startet — heute existiert sie
  nur zur Laufzeit, und UIDs überleben den Reload nicht (V82).~~ **Erledigt (2026-07-20,
  P22-Session):** Auftrag war `qSemiAutoRecon/docs/prompts/P22-r20-topologie-persistenz.md`;
  die Key-Referenz liegt vor in `qSemiAutoRecon/docs/metadataKeys.md` (Pfade verifiziert,
  beide relativ zu `plugins/core/Standard/`). Stabile Facet-Identität `SASR.EntityId`
  (+ `SASR.SupersedesId` bei Trim/Regularize) sowie `SASR.Edge.FacetIdA/B`/
  `SASR.Corner.FacetIdA/B/C` sind implementiert und .bin-fest; Corner-Typ (T-Stoß vs. volle
  Ecke) war bereits vorher .bin-fest (`PlaneRelations.EdgeCount`, kein neuer Key nötig).
  G-Sessions lesen die Topologie ausschließlich über diese Keys, nicht per Link. Bekannte
  Lücken (kein automatischer Re-Sync beim Dialog-Öffnen, kein Refit-Lineage in Reiter 1,
  s. `metadataKeys.md`) sind für G1/G2 unkritisch, da G-Sessions ohnehin `.bin`-Dateien lesen,
  nachdem qSemiAutoRecon "Compute Relations" zuletzt gelaufen ist.

## 3. Task-Backlog

### G1 — Elementbildung: Fläche + Dicke (erster Task)

Ein "Element" = führende Fläche + Dicke + Dickenrichtung. Drei Dicken-Modi:

1. **Manuell:** Dickeneingabe in mm je Element.
2. **Aus Gegenfläche:** zweites Facet wählen; Dicke = Ebenenabstand nach Snapping. Kleine
   Nichtparallelitäten (< S1-Toleranz) werden kompensiert: Gegenfläche wird parallel zur
   führenden Fläche gesnappt, Restabweichung im Report ausgewiesen. Überschreitet die
   Abweichung die Toleranz → KEIN Auto-Snap, explizite Nachfrage.
3. **Aus Referenzelement:** Dicke von bestehendem Element übernehmen (typisch: alle
   Innenwände 11,5 cm — einmal messen, mehrfach zuweisen).

- **D7 OFFEN: Bezugsseite/Dickenrichtung.** Default-Empfehlung: führende Fläche =
  Sichtseite, Dicke wächst nach hinten (Alternative: Mittelebene). Muss zur
  SolidWorks-Wandstärken-Konvention passen. Vor G1-Umsetzung Johannes als nummerierte
  Optionen vorlegen.
- Elemente sind Entities im DB-Tree mit Lineage auf ihre Quell-Facets. ACHTUNG
  V82-Fakt: UIDs überleben den .bin-Roundtrip NICHT — Lineage über Metadaten/Namen
  persistieren (Muster: S2-Frames referenzieren per Name; qSemiAutoRecon-Handoff B28/S2).
  Das Supersession-Muster (rewriteUidEverywhere, R16) gilt nur INNERHALB einer Session.

### G2 — Grundriss-Ableitung

- Horizontaler Schnitt in wählbarer Höhe (Default 1,0 m über S2-Boden) durch alle
  Elemente → je Wand ZWEI parallele Linien im Wanddicken-Abstand, sauber verschnitten an
  Ecken (T-Stöße, L-Ecken über die Corner-Topologie).
- Geschnitten wird das ELEMENTMODELL, nicht die Wolke — ideale Linienzüge, kein Rauschen.
- Öffnungen aus R16 (Bohrungen, `_holes.csv`/HOLES-Layer-Konvention) erscheinen als
  Unterbrechung/Symbol (zweite Ausbaustufe, nicht G2-Kern).
- Export: DXF-Polylinien auf Layern je Elementtyp über die qSemiAutoRecon-Export-Schicht
  (Zugangsform s. Abschnitt 2); CSV-Companion (Element, Dicke, Länge, Snap-Restabweichung).

### G3 — Volumen-Ausgabe (AUSBAUSTUFE, offen)

- Elemente als 3D-Körper (Extrusion der Kontur um die Dicke). **D8 OFFEN:** Zielformat —
  Default-Empfehlung: EXTERNES Konverter-Tool (CSV/JSON → Python/OCC → STEP), keine
  OCC-Abhängigkeit im Plugin. Das Plugin liefert nur den (bereits im Arbeits-KS
  transformierten) Datenstrom.

## 4. Arbeitskonventionen für Umsetzungs-Sessions

- Gemeinsame Regeln: `plugins/core/Standard/qSemiAutoRecon/docs/prompts/README.md`
  sinngemäß; Build-Recipe: Repo-AGENTS.md / `BUILD-MERKBLATT.md`. CMake-Option
  `PLUGIN_STANDARD_QFLOOR_PLAN` (Default OFF), Scaffold nach qSemiAutoRecon-Muster
  (ein Q_PLUGIN_METADATA), eigenes Test-Executable `qFloorPlanTests`.
- NIEMALS eine laufende CloudCompare.exe beenden; tasklist vor `cmake --install`.
- Schnitt-/Element-Geometrie CC-/Qt-frei schneiden + Unit-Tests (Elementbildung,
  Dickenmodi-Mathematik, Grundriss-Schnitt, Eckverschneidung — das Würfel-Rezept aus den
  qSemiAutoRecon-Prüflisten als Regressionsszenario übernehmen).
- UI-Strings englisch (`tr()`), Doku deutsch. `session-handoff.md` mit dem ersten Task
  anlegen. Arbeitstitel "qFloorPlan" nur an dieser Stelle.

## 5. Reihenfolge / Abhängigkeiten

G1 (nach D7-Entscheidung) → G2 (braucht Export-Zugangsform, s. Abschnitt 2) → G3 (nach
D8-Trigger). Laut Roadmap-Gesamtreihenfolge nach X1 (X2/X3 entfallen).
