# Roadmap — qSemiAutoRecon & Satelliten-Plugins

Stand: 2026-07-11. Zweck: Verbindliche Reihenfolge und Grob-Spezifikation aller geplanten
Features über den bereits dokumentierten Task-Bestand hinaus. Dieses Dokument ergänzt
`docs/projectPlan.md` und `docs/session-handoff.md` — **für den aktuellen Ist-Stand gilt
weiterhin ausschließlich das Repo.** Bei Widerspruch zum Tagesgeschäft gilt Plan/Handoff;
die Roadmap wird nachgezogen.

Detail-Spezifikation (V-Nummern, Prüflisten, Kickoff-Prompts) erfolgt wie gewohnt erst
unmittelbar vor Ausführung durch die Planungsebene. Hier stehen nur Kernmerkmale,
harte Anforderungen und die offenen Design-Entscheidungen (D-Nummern, Abschnitt 9).

---

## 0. Leitplanken

1. **Upstream-Trennung:** `qSemiAutoRecon` bleibt PR-fähig — nur Features mit
   Allgemeinnutzen, keine Fork-spezifischen Abhängigkeiten, englische UI, CC-Konventionen.
   Alles Werkstatt-/SolidWorks-Spezifische wandert in **eigenständige Fork-Plugins**, die
   Johannes in seiner selbst kompilierten Vollversion betreibt (Entscheidung D2).
2. **Kopplung über den DB-Tree, nicht über Code:** Satelliten-Plugins konsumieren
   `ccFacet`-Entities, UIDs und Metadaten-Konventionen aus qSemiAutoRecon — keine
   Link-Abhängigkeit zwischen Plugins. Voraussetzung: die Metadaten-/UID-Konventionen
   werden als kleines Schnittstellen-Dokument fixiert (Teil von X1, Abschnitt 5).
3. **Bewährte Konventionen gelten überall:** Verifikations-zuerst-Specs, atomare Commits,
   Doku als Source of Truth, explizite Entscheidungen statt Schweigen, Würfel-Rezept als
   Regressionstest in jeder Prüfliste, die Trim-/Corner-Pfade berührt.
4. **Keine Mutation von Nutzdaten bei Exporten:** Sämtliche Export-Transformationen
   (Skalierung, Orientierung) wirken auf Kopien bzw. auf den Datenstrom beim Schreiben —
   niemals destruktiv auf die Wolke/Facets im Projekt.

---

## 1. Serien- und Namenskonventionen (neu, vorläufig)

| Serie | Bereich | Plugin |
|---|---|---|
| T / R / M / E | Bestand (SeededPlane / TrimRelations / Merge / Evaluation) | qSemiAutoRecon |
| **S** | Snapping/Regularisierung + Koordinatensystem | qSemiAutoRecon |
| **X** | Export-Funktionen | **qCadExport** (Arbeitstitel, fork-only) |
| **G** | Grundriss/Wanddicken | **qFloorPlan** (Arbeitstitel, fork-only bis auf Weiteres) |
| **Z** | Zylinder-Fitting | qSemiAutoRecon (Langfrist) |
| **K** | Kontrast-Targets (Schachbrett) | **qTargetMarker** (Arbeitstitel, eigener Upstream-PR) |

Arbeitstitel jeweils an genau einer Stelle isoliert (bewährtes Muster). V-, B- und
P-Nummern laufen serienübergreifend fort wie bisher.

---

## 2. Phase 0 — Schuldenabbau (Blocker, vor allem Neuen)

Unverändert aus Handoff/Statusanalyse, hier nur als Anker:

1. **Kombinierte manuelle Abnahme** M2-P1–P4 + M3-P1–P2 (deckt M1 mit ab). Kein einziges
   Laufzeitverhalten des Merges ist bisher menschlich bestätigt — vor jedem neuen Feature
   abzutragen.
2. **V82-Auditergebnis einsammeln** (UID-Persistenz über .bin-Roundtrip). Entscheidet die
   Save/Load-Strategie, blockiert den Upstream-PR und ist fachliche Voraussetzung für B28
   **und** für die UID-basierte Kopplung der Satelliten-Plugins (Leitplanke 0.2).
3. Formale R12-Prüflisten-Rückmeldung, Status Doku-Update-Prompt.
4. **B28-Fix** (doppelter Results-Root) nach V82-Ergebnis spezifizieren.

---

## 3. Phase 1 — Kernpipeline abschließen (bestehende Specs)

Reihenfolge wie dokumentiert, keine Änderung durch diese Roadmap:

1. **R13 DXF-Export** — ausführen und abnehmen wie spezifiziert (qCC_io-Filter, Layer,
   Global Shift, CSV-Companion; P1 SolidWorks-Import mm-genau, P2 echte TLS-Koordinaten).
   **Entscheidung D1: R13 bleibt im Trim-&-Relations-Reiter.** Kein Umbau auf einen
   Export-Reiter vor Ausführung — der Prompt liegt fertig, und die Abnahme liefert die
   empirischen Daten (tatsächlicher Nacharbeitsaufwand in SolidWorks), auf denen S1/X1
   sauber spezifiziert werden. Anforderung an die Implementierung: Export-Logik
   UI-agnostisch schneiden (Engine-/Writer-Schicht ohne Dialog-Abhängigkeit), damit ein
   späterer Aufruf aus qCadExport (X-Serie) ohne Duplikation möglich ist.
2. **T26, T27** (Seed-Kugel-RMS-Farbe; Einfärbung abschaltbar) — in jeder Lücke möglich.
3. **R16 Bohrungsmarker** — nach R13, wie spezifiziert. **R16b (Backlog, spaeter):**
   optionale automatische Loch-Detektion (Kandidaten-Vorschlaege statt reinem manuellem Klick),
   Ausbaustufe fuer Genauigkeit -- nicht Teil von R16/B35, nur notiert.
4. **Upstream-RFC posten** — früh, parallel zur weiteren Arbeit (Begründung Statusanalyse
   4.2.3). Neu: der RFC erwähnt Zylinder-Fitting (Z-Serie) explizit als "future scope",
   damit Reiter-Schnitt und Datenmodell es nicht verbauen.
5. **E1 Evaluation-Reiter** — nach kombinierter Abnahme; V70-Re-Scoping angenommen,
   NaN-Entscheidung (volle Neuberechnung je Lauf) vor Start im projectPlan festhalten.

---

## 4. Phase 2 — S-Serie: Regularisierung & Koordinatensystem (qSemiAutoRecon, upstream-fähig)

Bestes Aufwand/Nutzen-Verhältnis der neuen Features; direkt nach R13-Abnahme spezifizieren,
weil die R13-Empirie die Toleranz-Defaults liefert.

### S1 — Constraint-Snapping / Ebenen-Regularisierung

**Nutzen:** Gefittete Ebenen realer Bauwerke weichen um Zehntelgrade von exakt
orthogonal/parallel/lotrecht ab. Für die CAD-Weiterverwendung erzeugt das unbrauchbare
Skizzengeometrie (89,6°-Winkel). Snapping vor dem Export liefert direkt konstruierbare
Geometrie.

**Kernmerkmale:**
- Expliziter, optionaler Schritt (Button "Regularize planes"), niemals implizit beim Fit.
- Snap-Ziele: 0° (parallel), 90° (orthogonal), lotrecht/waagrecht zur Z-Achse
  (bzw. zum aktiven Arbeits-KS aus S2, sobald vorhanden).
- Winkeltoleranz als Parameter (Default-Vorschlag 1,5°, mit R13-Empirie kalibrieren);
  getrennte Toleranz für Lot/Waage denkbar.
- **Nutzeranforderung (2026-07-13):** Toleranz als EIN ±-Wert (z. B. ±1°) — keine
  getrennten Ober-/Untergrenzen in der UI, die werden aus dem Toleranzwert berechnet.
  Änderbar zur Laufzeit UND über eine JSON-Konfigurationsdatei "wie andere Grenzwerte".
  **Update (2026-07-19, S0 umgesetzt):** Der hier skizzierte JSON-Parameter-Mechanismus
  wurde als eigener, vorgezogener Task S0 umgesetzt (`PluginConfig`,
  `AppDataLocation/qSemiAutoRecon/config.json`, ein "defaults"-Block je Reiter +
  Seeded-Planes-Presets) — siehe `docs/config.md` und `docs/session-handoff.md` "S0
  umgesetzt". S1 führt bei der Snap-Winkeltoleranz also KEINEN neuen Mechanismus mehr
  ein, sondern ergänzt lediglich einen weiteren Key (z. B. `snapAngleToleranceDeg`) im
  bestehenden `defaults.trimRelations`- bzw. einem neuen `defaults`-Abschnitt, je nachdem
  wo die Regularisierung landet.
- **Abweichungsreport ist Pflicht:** Tabelle "Ebene / Snap-Ziel / Winkelabweichung vor
  Snap / angewendet ja-nein". Der Anwender muss unterscheiden können, ob 89,6° Rauschen
  oder echte Bauwerksschiefe ist — Snapping einzelner Ebenen abwählbar.
- Nach dem Snap: Neuberechnung der betroffenen Relations/Corners (bestehende Maschinerie),
  RMS-Verschlechterung je Ebene ausweisen.
- Undo-fähig über den bestehenden plugin-internen UID-Undo-Mechanismus.

**Anforderungen/Risiken:**
- Snap als Rotation um die Ebenen-Schwerpunktachse mit minimaler Verschiebung; Definition
  der Referenzreihenfolge klären (D5: welche Ebene "führt" bei einer Snap-Gruppe —
  Default: größte Fläche/meiste Punkte führt, Rest folgt).
- Wechselwirkung mit bestehenden Trim-Constraints prüfen (Ketten bleiben gültig? Nach-Trim
  nach Snap analog R11j-Konvergenz).

**Update (2026-07-19, S1 umgesetzt):** D5 entschieden (größte Fläche führt, s. Entscheidungs-
register). Umgesetzt als `PlaneRegularizer` (CC-/Qt-frei, `TrimRelations/include+src/`) +
Report-Dialog (`RegularizeReportDialog`) + Button "Regularize planes..." in Reiter 2 (Automatic-
Gruppe) + neuer S0-Key `snapToleranceDeg`. Details/Testliste/manuelle Prüfliste:
`docs/session-handoff.md` "S1 umgesetzt". Referenzachse (Z) an einer Stelle isoliert
(`PlaneRegularizer::computeProposals()`s `referenceUpAxis`-Parameter) — S2 tauscht später nur
diesen Parameter aus, kein weiterer Umbau hier erwartet.

### S2 — Arbeitskoordinatensystem aus Facets

**Nutzen:** Scans liegen in Sensor-/Landeskoordinaten; Konstruktion erwartet
"Boden = XY, Hauptkante = X". Betrifft jedes Projekt.

**Kernmerkmale:**
- Workflow: Boden-Facet wählen (→ XY-Ebene, Z-Ursprung), Richtungs-Facet oder Kante
  wählen (→ X-Richtung), Ursprungspunkt optional per Klick (Ray-Ebenen-Schnitt-Muster
  aus R16 wiederverwenden).
- KS wird als benanntes Objekt im Projekt gehalten (Metadaten am Root oder eigene
  Entity); mehrere KS je Projekt möglich, eines aktiv.
- Wirkung wahlweise: (a) nur auf Exporte (Koordinaten werden beim Schreiben
  transformiert — bevorzugt, zerstörungsfrei) oder (b) echte Transformation von
  Wolke+Ergebnissen (explizit, mit Warnung, für Anzeige-Zwecke).
- Zusammenspiel mit Global Shift dokumentieren (dieselbe Baustelle wie R13-P2).

**Abgrenzung:** S2 ist das *allgemeine* Werkzeug (upstream-fähig). Die *feste*
SolidWorks-Konvention (×1000, Y-hoch) ist X1 und bleibt im Fork-Plugin.

**Update (2026-07-19, S2 umgesetzt):** Umgesetzt als eigenständige, export-agnostische Komponente
`WorkingFrame` (CC-/Qt-frei, `TrimRelations/include+src/`) + "Define frame..."-Geste (Reiter 2,
Boden-/Wand-Facet-Klick, optionaler dritter Klick für einen eigenen Ursprung) + neue Gruppe
"Working frame" (Combo + Define/Delete) + Persistenz als projektweiter Singleton-Root im DB-Baum
(namensbasiertes aktives Frame, übersteht den .bin-Roundtrip trotz UID-Neuvergabe). Wirkung wie
entschieden **nur auf Exporte** (DXF + beide CSV-Companions), nicht destruktiv. Details, Mathe/
Vorzeichenkonventionen, Metadaten-Key-Tabelle, Global-Shift-Zusammenspiel und Prüfliste:
`docs/session-handoff.md` "S2 umgesetzt". Offen/Folge-Tasks (bewusst nicht in dieser Session):
destruktive Szenen-Transformations-Variante (Punkt "(b)" oben) und Umstellung von S1s
`PlaneRegularizer::computeProposals()`-Referenzachse (heute fest +Z) auf das aktive Arbeits-KS.

### T28 — Seed-Verwaltung: Liste, Gruppierung, Farben (mittlere Dringlichkeit)

Gehört fachlich zur T-Serie (Reiter 1), ist von S1/S2 unabhängig und kann jede Lücke
nach der kombinierten Abnahme füllen. Baut auf der bestehenden Multi-Seed-Gruppierung
auf — neu ist die *sichtbare, manuell editierbare* Verwaltungsebene darüber.

**Nutzen:** Bei dichten Szenen entscheidet heute allein die Aufnahme-Reihenfolge bzw.
Automatik, welche Seeds gemeinsam eine Fläche bilden. Eine Seed-Liste mit manueller
Umgruppierung macht den Zuordnungsschritt korrigierbar, ohne Seeds zu löschen und neu
zu setzen.

**Kernmerkmale:**
- **Seed-Tabelle** im Reiter 1: Spalten mindestens Seed-ID, Gruppe, Farbfeld
  (Farb-Swatch als eigene Spalte — Qt-Standard, kein Sonderbau), Punktzahl, RMS.
- **Umgruppieren:** Mehrfachauswahl in der Tabelle → "Gruppe zuweisen"
  (bestehende oder neue Gruppe). Löst Refit der betroffenen Flächen über die
  vorhandene Multi-Seed-Maschinerie aus. Undo-fähig (UID-Disziplin wie R14).
- **Gruppenfarben:** Zuweisung per Dropdown mit fester, unterscheidbarer Palette
  (ca. 12 Farben) plus Farbpicker für Sonderfälle (D12). Seed-Kugeln im 3D-Bereich
  tragen die Gruppenfarbe; identische Darstellung in der Tabelle.
- **Konflikt mit T26/T27 auflösen:** T26 färbt die Seed-Kugel nach RMS — Gruppenfarbe
  und RMS-Farbe konkurrieren um denselben Kanal. Lösung: T27s Umschalter wird zum
  **Farbmodus-Selektor** (Gruppe / RMS / einfarbig / aus). T26/T27/T28 deshalb in
  einer Spec zusammen denken, auch wenn getrennt implementiert wird.
- **Selektions-Synchronisation Tabelle → 3D:** markierte Seeds erscheinen im
  3D-Bereich hervorgehoben (SolidWorks-Analogie: Glow/farbige Umrandung).
  CC-Realität: echtes Glow gibt es nicht nativ — Kandidaten sind Selected-State
  (Bounding-Box), temporäre Punktgrößen-/Helligkeitsanhebung oder ein
  Highlight-Ring-Overlay (D13). Rückrichtung 3D-Klick → Tabellenzeile als
  billige Ausbaustufe mitdenken.
- **Persistenz:** Gruppenzuordnung + Farbe in den Seed-Metadaten — muss den
  .bin-Roundtrip überleben (V82-Ergebnis beachten).

**Upstream-Einordnung:** voll PR-fähig (reine UX-Verbesserung des Kern-Workflows,
englische Strings). Im RFC als geplantes Feature erwähnbar.


---

## 4b. E-Serie Ausbau — E3/E4 (Evaluation-Reiter, Nutzeranforderung 2026-07-20)

Umsetzungsprompts liegen fertig vor: `docs/prompts/P20-e3-png-export-legende.md` und
`docs/prompts/P21-e4-lot-abweichung.md`. Entscheidungen von Johannes (2026-07-20) sind dort
verbindlich eingetragen.

### E3 — PNG-Export des Viewports mit CAE-Farblegende

Nach der Abstandsanalyse den aktuellen Viewport als PNG exportieren, mit selbst gerenderter
CAE-Legende (Farbbalken der angezeigten SF-Rampe, SF-Name, mm-Ticks, Datum; Entscheidung:
EIGENE Legende statt der eingebauten CC-Farbskala). Auflösungsfaktor 1x-4x.

### E4 — Lot-Abweichungs-Analyse für schiefe Wände

Je selektierter (nahezu) vertikaler Facette entsteht eine IDEAL LOTRECHTE Facette durch die
gemeinsame Boden-Schnittlinie (Referenz: GLOBALES Z — Entscheidung gegen das S2-Frame,
Frame-Variante nur Ausbaustufe; Ideal-Facetten bleiben als sichtbare Entities im DB-Tree).
Punkte im Wand-Scope erhalten das SF `SASR_PlumbDeviation` = signierter Abstand zur
Ideal-Ebene, symmetrische Farbskala mit neutraler Mitte — Kipprichtung und -maß direkt
ablesbar. Aggregation bei Überlapp per Min-|d| (E2-Regel).

## 5. Phase 3 — X-Serie: qCadExport (fork-only Plugin)

> Projektplan angelegt (2026-07-20): `plugins/core/Standard/qCadExport/docs/projectPlan.md`
> — Arbeitsgrundlage für Umsetzungs-Sessions, dort auch der aktuelle Stand.

**Entscheidung D2 (Empfehlung angenommen):** Export-Sonderfunktionen kommen NICHT als
vierter Reiter in qSemiAutoRecon, sondern als eigenständiges Plugin im Fork. Begründung:
(a) upstream bleibt sauber — ein SolidWorks-spezifischer Reiter wäre ein PR-Malus und
erzeugte dauerhaften Merge-Aufwand zwischen Fork und PR-Branch; (b) das Plugin ist auch
ohne qSemiAutoRecon nutzbar (Wolken-Export braucht keine Facets); (c) Johannes' eigene
Einschätzung ("Mehrwert für die Allgemeinheit unsicher") trifft zu.

### X0 — Scaffold + Schnittstellen-Dokument

- Plugin-Gerüst nach qSemiAutoRecon-Muster (ein Q_PLUGIN_METADATA, eigenes Repo-
  Unterverzeichnis unter `plugins/core/Standard/` im Fork, eigener Doku-Satz light:
  projectPlan + AGENTS-Abschnitt).
- **Schnittstellen-Dokument:** Welche Metadaten-Keys, UID-Konventionen, Ordnernamen
  ("Holes", Results-Roots) und Einheiten-Annahmen (Projekteinheit Meter — die isolierte
  R16-Konstante!) qCadExport aus qSemiAutoRecon-Ergebnissen liest. Jede spätere Änderung
  in qSemiAutoRecon prüft gegen dieses Dokument (Eintrag in AGENTS.md).
- Abhängigkeit von V82: UID-basiertes Konsumieren setzt geklärte Persistenz voraus.

### X1 — SolidWorks-Vorbereitung (Auto-Funktion)

**Nutzen:** Ersetzt Johannes' manuellen Ablauf: Skalierung ×1000 (m→mm) +
Orientierungsmatrix (Z-hoch → Y-hoch) vor dem SolidWorks-Import.

**Kernmerkmale:**
- Ein Klick "Prepare for SolidWorks": ausgewählte Entities (Wolken, Facets, Polylinien)
  werden **als Kopie** transformiert oder direkt in den Export gestreamt — Original
  bleibt unangetastet (Leitplanke 0.4).
- Transformationsmatrix als benanntes, editierbares Preset (Default: scale 1000,
  Achstausch Z→Y); weitere Presets möglich (andere Ziel-CAD).
- Verkettung mit S2: aktives Arbeits-KS wird VOR der SolidWorks-Matrix angewendet
  (Reihenfolge dokumentieren und im Dialog anzeigen).
- **Präzisions-Anforderung:** CC hält Koordinaten als float + Global Shift. ×1000 auf
  große TLS-Landeskoordinaten ohne Shift-Behandlung zerstört die mm-Genauigkeit.
  V-Schritt vor Implementierung: Verhalten von Global Shift bei Skalierung klären;
  Abnahme mit echten TLS-Koordinaten (analog R13-P2).

### X2 — Punktwolken-Export

**Kernmerkmale:**
- Export der (per X1 transformierten) Wolke in ein SolidWorks-taugliches Format.
- **D3 offen: Zielformat(e).** Kandidaten: XYZ/ASCII (ScanTo3D-sicher, groß), PLY, E57.
  Default-Empfehlung: XYZ + optionales Subsampling (Zielpunktzahl-Parameter), da
  ScanTo3D bei Vollauflösungs-TLS ohnehin kapituliert. Entscheidung nach Praxistest.
- Subsampling nutzt CC-native Mechanismen (kein Neubau).

### X3 — DXF-Durchreiche

- Aufruf der R13-Export-Schicht (deshalb dort UI-agnostisch schneiden, s. Phase 1) mit
  vorgeschalteter X1-Transformation — ein Ausgabepfad für "DXF in mm, Y-hoch, im
  Arbeits-KS". Kein eigener DXF-Writer.

### X4 — IFC-Export (zurückgestellt)

- **D4: Verschoben bis Trigger.** IFC braucht eine schwere Abhängigkeit (IfcOpenShell
  o.ä.) und der Kundennutzen ist bei SolidWorks-Ziel gering. Trigger für Reaktivierung:
  erster zahlender GU-/Planungsbüro-Auftrag mit BIM-Anforderung. Bis dahin nur
  Platzhalter im Plugin-Backlog, keine Architekturvorleistung.

---

## 6. Phase 4 — G-Serie: qFloorPlan (Grundriss & Wanddicken)

> Projektplan angelegt (2026-07-20): `plugins/core/Standard/qFloorPlan/docs/projectPlan.md`.

**Nutzen:** Aus dem Facet-Modell entstehen Wände/Platten mit Dicke — der Schritt von
"Flächen" zu "Bauteilen". Ausgabe als bemaßbarer 2D-Grundriss und perspektivisch als
Volumengeometrie. Kern-Deliverable im Bestandsaufmaß.

**Einordnung:** Eigenes Plugin (fork-only bis auf Weiteres; Upstream-Option offen, D6).
Setzt S1 voraus (Snapping ist hier Pflicht, nicht Option) und profitiert von S2
(Grundriss im Arbeits-KS). Nach X1/X2 einplanen, weil der Export-Unterbau dann steht.

### G1 — Elementbildung: Fläche + Dicke

**Kernmerkmale:**
- Ein "Element" = führende Fläche + Dicke + Dickenrichtung. Drei Dicken-Modi:
  1. **Manuell:** Dickeneingabe in mm je Element.
  2. **Aus Gegenfläche:** zweites Facet wählen; Dicke = Ebenenabstand nach Snapping.
     Kleine Nichtparallelitäten (< S1-Toleranz) werden kompensiert: Gegenfläche wird
     parallel zur führenden Fläche gesnappt, Restabweichung im Report ausgewiesen.
     Überschreitet die Abweichung die Toleranz → kein Auto-Snap, explizite Nachfrage.
  3. **Aus Referenzelement:** Dicke von einem bestehenden Element übernehmen
     (typisch: alle Innenwände 11,5 cm — einmal messen, mehrfach zuweisen).
- Konvention Dickenrichtung/Bezugsseite festlegen (D7: führende Fläche = Sichtseite,
  Dicke wächst nach hinten — Default; Alternative Mittelebene). Muss zur späteren
  CAD-Konvention passen (SolidWorks-Wandstärke referenziert i. d. R. eine Seite).
- Elemente sind Entities im DB-Tree mit Lineage-UID auf ihre Quell-Facets
  (rewriteUidEverywhere-Muster aus R16 wiederverwenden; Supersession-fest).

### G2 — Grundriss-Ableitung

**Kernmerkmale:**
- Horizontaler Schnitt in wählbarer Höhe (Default 1,0 m über S2-Boden) durch alle
  Elemente → je Wand ZWEI parallele Linien im Wanddicken-Abstand, sauber verschnitten
  an Ecken (T-Stöße, L-Ecken; die Corner-Maschinerie liefert die Topologie).
- Geschnitten wird das *Elementmodell*, nicht die Wolke — Ergebnis sind ideale
  Linienzüge, kein Punktrauschen.
- Öffnungen aus R16 (Bohrungen) und ggf. künftige Rechtecköffnungen erscheinen im
  Grundriss als Unterbrechung/Symbol (zweite Ausbaustufe).
- Export: DXF-Polylinien auf Layern je Elementtyp, über die R13/X3-Schicht;
  CSV-Companion (Element, Dicke, Länge, Snap-Restabweichung).

### G3 — Volumen-Ausgabe (Ausbaustufe, offen)

- Elemente als 3D-Körper (Extrusion der Kontur um die Dicke). Zielformat offen —
  hängt an derselben B-Rep-Frage wie STEP (D8): realistisch als externes
  Konverter-Tool (CSV/JSON → Python/OCC → STEP) statt als Plugin-Abhängigkeit.

---

## 7. Phase 5 — Z-Serie: Zylinder-Fitting (Langfrist, qSemiAutoRecon)

> Projektplan angelegt (2026-07-20): `docs/zSeriesPlan.md` (bewusst IN qSemiAutoRecon —
> die Z-Serie ist kein Satellitenplugin).
>
> **Scope-Erweiterung (Nutzeranforderung 2026-07-20):** Die Z-Serie umfasst neben runden
> Profilen auch RECHTECKPROFILE (z. B. Holzbalken im Dachstuhl, fitbar bei nur zwei
> sichtbaren Seiten; Querschnitt automatisch aus sichtbarer Ausdehnung + optionale
> Maßeingabe als Override) sowie — ausdrücklich SPÄTER — offene Stahlträgerprofile
> (HEB/IPE/…). Details: `docs/zSeriesPlan.md` Abschnitt 3.

**Nutzen:** Größter strategischer Hebel (Rohre, Geländer, Stützen), aber teuerste
Architekturänderung — die gesamte Relations-Maschinerie ist ebenenzentriert.

**Festlegungen jetzt (mehr nicht):**
- Erste Ausbaustufe bewusst klein: Seed-basiertes Zylinderwachstum auf Reiter 1,
  Ausgabe Achse+Radius+Länge, DXF-Achslinien-Export über die R13-Schicht.
  KEINE Trim-/Relations-Integration in Stufe 1.
- Im Upstream-RFC als future scope nennen (s. Phase 1.4), damit Datenmodell und
  Reiter-Schnitt es nicht verbauen.
- Spezifikation erst nach E1-Abnahme und RFC-Feedback.

Dahinter, ausdrücklich unspezifiziert: Systemlinien-/Achsmodell aus Facet-Paaren,
Profil-Matching (HEB/IPE/…), 2D-Schnitte aus dem Facet-Modell, DXF-Bemaßungsexport,
Toleranzbewertung nach DIN 18202/EN 1090 als E1-Ausbaustufe. Aufnahme in die Roadmap
erst bei konkretem Projektbedarf.

---

## 8. Phase 6 — K-Serie: qTargetMarker (eigenständiges Plugin, eigener Upstream-PR)

> Projektplan angelegt (2026-07-20): `plugins/core/Standard/qTargetMarker/docs/projectPlan.md`.

**Nutzen:** Subpixel-genaue Mittelpunkte von Schachbrett-Targets aus Intensitäts-/RGB-
Kontrast — Passpunktlisten für Registrierung, Georeferenzierung und CAD-Referenzierung.
Allgemeinnutzen hoch (CC kann nativ nur Kugel-Targets), Umfang klein und abgeschlossen.

**Strategische Positionierung: Türöffner-PR.** Der qTargetMarker-PR läuft VOR dem
qSemiAutoRecon-PR und testet die kompletten Upstream-Formalien (Header, Icon, info.json,
Namenskonventionen, Review-Prozess) am kleinen Objekt. Unabhängig vom Merge-Plugin
(eigener Build-Baum, keine Facet-Abhängigkeit) — kann jede Lücke der Phasen 1–4 füllen.

**Kopplungsregel:** KEINE Link-Abhängigkeit zu qSemiAutoRecon. Wiederverwendung durch
Kopie der kleinen, CC-/Qt-freien Engine-Klassen (`PlaneFitter`-Kern) und der UX-Muster
(Ray-Ebenen-Schnitt, Cursor-Ring aus R16) — zwei unabhängige PRs vertragen keine
gegenseitige Kopplung (D10).

### K1 — Seeded Target-Erkennung

- **UX:** Marker-Klick grob aufs Target (R16-Muster); Marker-Radius definiert die
  Auswerteregion. AUSDRÜCKLICH KEIN Seed-Wachstum: das Target ist koplanar mit der
  Trägerfläche, Wachstum würde nicht am Targetrand stoppen.
- **Lokaler Ebenenfit** (robust, Ausreißer-gewichtet) innerhalb der Region; Ebene ist
  transientes Zwischenprodukt — NICHT behalten per Default, "Keep plane" als Opt-in
  (Debug/Verifikation).
- **Kontrast-Auswertung:** Quellen-Selektor Intensitäts-SF vs. RGB-Luminanz (TLS liefert
  Intensität, SLAM oft nur RGB). Projektion der Regionspunkte in 2D-Ebenenkoordinaten,
  Binarisierung (Otsu o. ä.), Fit der beiden Kontrastkanten als Geradenpaar —
  Mittelpunkt = Schnittpunkt.
- **Mixed-Pixel-Robustheit:** Punkte nahe der Kontrastkante bzw. mit großem
  Ebenenabstand herabgewichten (TLS-Kanteneffekt verfälscht Intensität UND Entfernung).
- **Qualitätsmetrik Pflicht:** Kanten-Fit-RMS, Punktzahl je Quadrant, Symmetrie-Score —
  bei SLAM-Daten (±1,5 cm) muss sichtbar sein, wann die Schätzung nichts mehr taugt.
- **Ausgabe:** benannter Punkt + Normale + Qualität; Linienkreuz-Visualisierung (D9:
  achsparallel vs. entlang der erkannten Schachbrettkanten — Default: Kanten, weil das
  die Erkennung visuell verifiziert); CSV-Passpunktliste je Projekt.

### K2 — Punktwolken-Stanzen

- Punkte der Target-Region werden als **Kopie-Subwolke** (`Target_01`, …) unter dem
  Ergebnis abgelegt — Original unangetastet (Leitplanke 0.4), kein destruktives
  Segmentieren.
- Doppelfunktion: (a) visuelles Verifikationsartefakt der Erkennung, (b) Brücke zum
  bestehenden SolidWorks-Workflow (Mittelpunktbestimmung in der Skizze über die
  gestanzte Wolke), solange/wo dem Algorithmus-Mittelpunkt nicht blind vertraut wird.
- Stanzregion: Markerkreis (Default) vs. erkanntes Schachbrettquadrat (D11).
- Optionale Durchreiche an qCadExport (X1-Transformation) — Stanze kommt direkt
  SolidWorks-fertig (mm, Y-hoch) heraus. Nur im Fork wirksam; die Upstream-Fassung
  des Plugins bleibt ohne diese Kopplung voll funktionsfähig.

### K3 — Vollautomatische Target-Suche (Ausbaustufe, unspezifiziert)

- Suche über die ganze Wolke ohne Seeds — erst nach bewährter K1-Kernmathematik,
  eigener Task, kein Architekturvorgriff nötig.

---

## 9. Gesamtreihenfolge (kompakt)

| # | Block | Plugin | Voraussetzung |
|---|---|---|---|
| 1 | Phase 0: Abnahme-Schulden, V82, B28 | qSemiAutoRecon | — |
| 2 | R13 DXF (Export-Schicht UI-agnostisch!) | qSemiAutoRecon | Phase 0.1 |
| 3 | T26/T27, R16; RFC posten | qSemiAutoRecon | R13 (für R16) |
| 4 | E1 Evaluation | qSemiAutoRecon | Phase 0.1 |
| 5 | S1 Snapping, S2 Arbeits-KS; T28 Seed-Verwaltung (Lückenfüller ab Phase 0.1) | qSemiAutoRecon | R13-Empirie (S); komb. Abnahme (T28) |
| 6 | X0–X3 qCadExport (SolidWorks-Prep, Wolken-Export, DXF-Durchreiche) | qCadExport | V82, R13, S2 |
| 7 | G1–G2 qFloorPlan (Elemente, Grundriss) | qFloorPlan | S1, X3 |
| 8 | K1–K2 qTargetMarker + **eigener PR (Türöffner)** | qTargetMarker | unabhängig — füllt Lücken in 2–7; PR vor Zeile 9 |
| 9 | PR-Formalien + M3 Teil 4 → Upstream-PR | qSemiAutoRecon | RFC-Feedback, V82, K-PR-Erfahrung |
| 10 | Z1 Zylinder Stufe 1; G3/X4/K3 nach Trigger | div. | E1, RFC |

Der qSemiAutoRecon-PR (Zeile 9) läuft parallel zu 6/7 — Fork-Plugins berühren den
PR-Umfang nicht (genau dafür die Trennung). Der qTargetMarker-PR (Zeile 8) geht ihm
bewusst voraus.

---

## 10. Entscheidungsregister

| D | Frage | Status / Default |
|---|---|---|
| D1 | DXF-Export-UI in Export-Reiter verschieben? | **Entschieden: Nein.** R13 wie spezifiziert im Trim-&-Relations-Reiter; Export-Schicht UI-agnostisch, X3 reicht sie später durch. |
| D2 | Export-Funktionen: 4. Reiter vs. eigenes Plugin | **Entschieden: eigenes Fork-Plugin qCadExport** (Johannes' Instinkt, bestätigt). |
| D3 | X2-Zielformat(e) Punktwolken-Export | Offen. Default-Empfehlung XYZ + Subsampling; nach Praxistest mit ScanTo3D entscheiden. |
| D4 | IFC-Export | **Zurückgestellt.** Trigger: erster BIM-pflichtiger Auftrag. |
| D5 | S1: Führungsregel in Snap-Gruppen | **Entschieden (2026-07-19, Johannes):** größte Fläche (bzw. meiste Punkte, falls Fläche nicht verfügbar) führt jede Snap-Gruppe. Umgesetzt in `PlaneRegularizer::computeProposals()`. |
| D6 | qFloorPlan upstream-fähig entwickeln? | Offen. Default: fork-only starten, englische Strings von Anfang an (billige Option offenhalten). |
| D7 | G1: Bezugsseite/Dickenrichtung | Offen. Default: führende Fläche = Bezugsseite, Dicke einseitig. |
| D8 | Volumen/STEP-Ausgabe: Plugin vs. externes Tool | Offen. Default: externes Konverter-Tool, keine OCC-Abhängigkeit im Plugin. |
| D9 | K1: Linienkreuz achsparallel vs. entlang Schachbrettkanten | Offen. Default: entlang der erkannten Kanten (visuelle Verifikation der Erkennung). |
| D10 | K-Serie: Code-Reuse PlaneFitter | **Entschieden: Kopie der Engine-Klasse**, keine Plugin-zu-Plugin-Abhängigkeit (PR-Unabhängigkeit). |
| D11 | K2: Stanzregion Markerkreis vs. erkanntes Quadrat | Offen. Default: Markerkreis (funktioniert auch bei schwacher Erkennung). |
| D12 | T28: Farbzuweisung Palette vs. freier Picker | **Entschieden (2026-07-13): Default angenommen** — feste 12er-Palette per Dropdown + Picker als Sonderweg. |
| D13 | T28: Highlight-Mechanik im 3D-Bereich | **Entschieden (2026-07-13): Selected-State (BBox) als Stufe 1** (Default-Pauschalfreigabe; Ring-Overlay/Helligkeit als spätere Ausbaustufe). |

Offene D-Nummern werden vor der jeweiligen Task-Spezifikation als nummerierte Fragen mit
Optionen und Default-Empfehlung vorgelegt (Arbeitskonvention "explizite Entscheidungen
statt Schweigen").
