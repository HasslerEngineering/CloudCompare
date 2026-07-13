# P10 — R16: Bohrungsmarker (Hole Markers)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **R16**. Spec von Johannes
festgelegt am 2026-07-13 (vier Kernfragen beantwortet, s. u. "Verbindliche
Nutzerentscheidungen"). Voraussetzungen im Bestand: R13-Export-Schicht (DXF/CSV),
R18-Stand (Gesten-Entities aus DB, EDGES/CORNERS live), R17 (zugeklappt einfuegen),
B31-Signal-Disziplin.

## Nutzen

Bohrungen/Durchbrueche in aufgemessenen Flaechen (Wand-/Deckendurchfuehrungen) werden am
Facet markiert und als exportierbare Geometrie (DXF + CSV) erfasst — Grundlage fuer die
spaetere Grundriss-Darstellung (G2) und den SolidWorks-Workflow.

## Verbindliche Nutzerentscheidungen (2026-07-13)

1. **Durchmesser:** fester Parameter VOR dem Klick (Spinbox), Cursor-Ring zeigt die
   Groesse live am Facet; EIN Klick platziert.
2. **UI/Modus:** Reiter 2 (Trim & Relations), DRITTER exklusiver Interaktionsmodus neben
   Pick & Trim und Close Corner.
3. **Ergebnis je Bohrung:** DREI Teile — (a) Kreis (Durchmesser, in der Facet-Ebene am
   Klickpunkt), (b) Zentrums-PUNKT, (c) LINIE entlang der Facet-Normalen, **20 mm lang,
   startend AUF der Ebene, orientiert Richtung Viewport/Kamera zum Zeitpunkt der
   Punktauswahl** (Normale ggf. flippen, sodass sie zum Betrachter zeigt). Ablage in
   einem "Holes"-Ordner.
4. **Export:** DXF-Layer `HOLES` (Kreise) ueber die R13-Schicht + CSV-Companion.

## Umsetzungsvorgaben

### Interaktion (Reiter 2)

- Neuer Button "Mark Hole" im `PlaneRelationsDialog` (englisch, Glossar). Modus ist
  exklusiv zu Pick & Trim/Close Corner: bestehende `stopInteractiveMode()`-Disziplin,
  ESC-Leiter, Tab-Wechsel-Guard (`abortActiveGestureForTabSwitch()` muss den neuen Modus
  automatisch mit abdecken — verifizieren, dass er ueber `m_interactiveModeActive` laeuft).
- Pick via `ccPickingHub` wie die Bestandsmodi; Facet-Picks koennen als Mesh-Kind
  eintreffen — zum Facet-Vorfahren aufsteigen (Invariante). Klickpunkt in die Facet-Ebene
  projizieren (Ray-Ebenen-Schnitt: Kamera-Strahl durch den Klick mit der Facet-Ebene
  schneiden — DIESES Muster sauber als wiederverwendbare Funktion schneiden, S2/K1
  referenzieren es spaeter als "R16-Muster").
- **Cursor-Ring-Vorschau:** Ring mit dem eingestellten Durchmesser folgt dem Cursor auf
  dem anvisierten Facet. ACHTUNG, erster Hover-Pfad in Reiter 2: AGENTS.md
  Hover-Vorschau-Fakten gelten VOLLSTAENDIG — `INTERACT_SIG_MOUSE_MOVED` additiv setzen +
  Modus-Restore, Zeit-Gate von Anfang an (30 ms, `kSeedPreviewMinIntervalMs`-Praezedenz),
  Vorschau-Entity via `addToOwnDB()`/`setEnabled()`/`setGLTransformation()`, kein Picking
  teurer als `pointPicking()` pro Event. Wenn ein billigerer Weg reicht (Ring nur nach
  erstem Hover-Pick auf der Ebene mitfuehren), waehlen und dokumentieren.
- Durchmesser-Spinbox "Hole diameter" im Dialog: **Anzeige in mm, intern Projekteinheit
  Meter** — die Umrechnung an GENAU EINER Stelle isolieren (benannte Konstante; Roadmap
  nennt sie spaeter als "die isolierte R16-Konstante" fuer das X0-Schnittstellen-Dokument).
  Default 100 mm, sinnvolle Grenzen (z. B. 1-2000 mm). Die 20-mm-Normalenlaenge ebenfalls
  als benannte Konstante an derselben Stelle.

### Ergebnis-Entities und Buchfuehrung

- Struktur: EIN "Holes"-Gruppenknoten (Wiedererkennung ueber Metadaten-Key nach
  B28-Muster, z. B. `PlaneRelations.CollectionType == "HoleResults"` oder Unterknoten des
  bestehenden Results-Root — nach Code-Lage entscheiden, Scoping-Invariante beachten),
  darunter je Bohrung eine Gruppe `Hole 01` mit den drei Kind-Entities (Kreis-Polyline,
  Zentrumspunkt, Normalenlinie). Zugeklappt einfuegen (R17, `autoExpandDBTree=false`).
- Metadaten je Hole-Gruppe: Lineage-UID des Quell-Facets, Zentrum (lokal), Durchmesser,
  Normale, Schema-Version — Keys dokumentieren (X0-Schnittstellen-Dokument wird sie
  lesen). **UID-Rewrite-Disziplin:** Wenn das Quell-Facet durch Undo/Restore eine neue
  UID bekommt, muss die Hole-Lineage nachgezogen werden — an die bestehende
  UID-Rewrite-Maschinerie der Undo-Snapshots anschliessen (die Roadmap nennt das spaeter
  "rewriteUidEverywhere-Muster aus R16" — d. h. HIER wird es als wiederverwendbares
  Muster etabliert). Wird das zu gross: STOPP-Konvention, Optionen dokumentieren.
- Loeschungen (falls implementiert, z. B. via bestehendem Undo): purge-Disziplin.
- Bohrung auf einem SPAETER getrimmten Facet: Marker bleibt bestehen (keine
  automatische Bereinigung in R16 — als bekannte Grenze im Handoff dokumentieren).

### Export

- **DXF:** neuer Layer `HOLES` in `DxfExporter` — Kreise (Zentrum + Durchmesser in der
  Facet-Ebene). Hole-Entities sind GESTEN-Ergebnisse: aus der DB lesen (konsistent mit
  R18: Gesten aus DB, nur Auto-Inhalte live). Global-Shift-Behandlung wie die
  Bestandslayer.
- **CSV:** Companion-Zeilen je Bohrung: Facet-Name, Facet-UID, Zentrum X/Y/Z,
  Durchmesser, Normale X/Y/Z. `DxfCsvBuilder`-Konventionen (RFC-4180, Dezimalpunkt,
  setprecision(17)).

## Selbsttest (Sonnet)

- Ray-Ebenen-Schnitt-Funktion und Normalen-Orientierungslogik (Flip Richtung
  Betrachter): als CC-arme Helfer schneiden und mit Engine-Tests abdecken (mind. 4
  Faelle: frontal, schraeg, Strahl parallel zur Ebene -> kein Schnitt/false, Normale
  zeigt vom Betrachter weg -> Flip).
- CSV-/DXF-Baustein: Tests in der bestehenden DxfCsvBuilder-Suite ergaenzen, soweit der
  Baustein testbar geschnitten ist.
- Alle Bestandssuiten gruen (12 / 65 / 8).

## Manuelle Pruefung (ins Handoff schreiben)

1. Reiter 2, Facet vorhanden, "Mark Hole": Ring folgt dem Cursor auf dem Facet in
   eingestellter Groesse; Durchmesser aendern -> Ring passt sich an; kein spuerbarer
   Hover-Lag auf grosser Wolke (Zeit-Gate-Nachweis).
2. Klick: `Hole 01` erscheint zugeklappt im Holes-Ordner — Kreis in der Ebene,
   Zentrumspunkt, 20-mm-Linie zeigt zum Betrachter (Kameraposition beim Klick).
3. Modus-Exklusivitaet: Mark Hole beendet Pick & Trim/Close Corner und umgekehrt; ESC
   beendet den Modus (Stufe 1), Tab-Wechsel bricht sauber ab (Statuszeile + Konsole).
4. Mehrere Bohrungen auf mehreren Facets; Undo der letzten Aktion (falls angebunden).
5. DXF-Export: HOLES-Layer mit Kreisen an den richtigen Stellen (SolidWorks-/Viewer-
   Kontrolle); CSV enthaelt die Bohrungszeilen mit korrekten Werten (mm/Meter pruefen!).
6. Facet nach dem Markieren trimmen -> Marker bleibt (dokumentierte Grenze), kein Crash.

## Abschluss

Handoff-Eintrag R16 (inkl. Metadaten-Keys fuers X0-Dokument, etabliertes
Ray-Ebenen-Schnitt- und UID-Rewrite-Muster), Commit(s)
`R16: Bohrungsmarker — <Teil>` (logische Teilung erlaubt, z. B. Interaktion/Entities/Export).
