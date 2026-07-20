# P21 — E4: Lot-Abweichungs-Analyse für schiefe Wände (Reiter 3)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **E4**.
Nutzeranforderung (Johannes, 2026-07-20): Auswertung für schiefe Wände — Punktwolke mit
einem SF einfärben, das den Abstand zur Senkrechten wiedergibt. Vorhandene Facetten an den
nötigen Flächen dürfen als Voraussetzung angenommen werden. Je vertikaler Facette wird eine
ideal senkrechte Facette erstellt, die sich mit der errechneten Wandfacette die Schnittlinie
mit dem Boden teilt. Jeder Punkt in der Nähe erhält farbig den Abstand — neutrale Farbe in
der Mitte, Farbverläufe je nach Kipprichtung.

## Verbindliche Entscheidungen (Johannes, 2026-07-20 — nicht neu aufmachen)

- **Referenz für "senkrecht": IMMER globales Z** (bewusst NICHT das S2-Arbeits-KS; die
  Frame-Variante als Ausbaustufe im Handoff notieren, nicht bauen).
- **Ideal-Facetten werden als sichtbare Entities behalten** — je Wand eine, unter einem
  eigenen Ordner (z. B. "Plumb References"), benannt nach der Quell-Facette, aus-/einblendbar
  und löschbar. NICHT undo-gekoppelt (Löschen über DB-Tree reicht — wie S2-Frames;
  dokumentieren).

## Fachliche Spezifikation

1. **Auswahl:** Wie "Compute distances" (E1) arbeitet die Analyse auf den im DB-Tree
   selektierten Facetten. Facetten, deren Ebene mehr als 45° von der Senkrechten abweicht,
   werden mit Statusmeldung übersprungen (keine Wand).
2. **Boden-Schnittlinie — ROBUST definieren (Review-Befund 2026-07-20):** Die
   Scharnierlinie darf NICHT am einzelnen niedrigsten Konturpunkt hängen (ein einziger
   Ausreißer-Vertex würde die neutrale Nulllinie der gesamten Färbung verschieben).
   Verbindliche Regel:
   a) Ist unter den selektierten Facetten eine (nahezu) HORIZONTALE (≤ 45° von waagerecht),
      gilt deren Ebene als Boden-Referenz für ALLE Wände des Laufs (Statuszeile nennt sie).
   b) Sonst Fallback je Wand: horizontale Ebene auf Höhe des MEDIANS der untersten
      Konturpunkte (z. B. unterstes 10%-Perzentil der Vertex-Z-Werte) — ausreißerfest.
   Schnittlinie = Wand-Ebene ∩ Referenz-Horizontalebene. WICHTIG für getrimmte Wände, die
   nicht bis zum Boden reichen: Die Nulllinie liegt dann UNTERHALB der Facette — das ist
   korrekt (Abweichungswerte starten dort nicht bei 0); im Handoff dokumentieren.
3. **Ideal-Facette:** Ebene DURCH diese Schnittlinie, exakt lotrecht (Normale horizontal =
   Original-Normale auf die Horizontale projiziert und normiert). Kontur: Projektion der
   Original-Kontur auf die Ideal-Ebene (damit die Ideal-Facette dieselbe sichtbare
   Ausdehnung hat). Vorzeichen-/Orientierungswahl dokumentieren.
4. **SF `SASR_PlumbDeviation`:** Punkte im Scope der REALEN Wand-Facette (E1-Scoping-
   Maschinerie wiederverwenden: Kontur-Innen-Test + Max-Distanz-Parameter, `EvaluationEngine`)
   erhalten den VORZEICHENBEHAFTETEN Abstand zur IDEAL-Ebene. Vorzeichenkonvention: positiv
   in Richtung der Ideal-Normalen (dokumentieren + in der Statuszeile/Konsole nennen).
   Punkte am Wandfuß liegen damit bei ~0 (neutral), die Abweichung wächst mit der Höhe in
   Kipprichtung — exakt der gewünschte Farbverlauf.
5. **Überlapp mehrerer Wände:** Min-|d|-Regel wie E2 (nächste Wand gewinnt) — dieselbe
   Aggregation, gleicher Baustein.
6. **Darstellung:** symmetrische Skala um 0 (`setSymmetricalScale(true)`, neutrale Mitte,
   diverging Ramp — CC-Standard Blue>White>Red verifizieren/wählen), danach
   `prepareDisplayForRefresh()` + `refreshAll()` (B36-Lektion!).
7. **Kennzahlen:** je Wand eine Konsolen-/Statuszeile: max. Lot-Abweichung in mm + Richtung
   (Vorzeichen). Integration in die Kennzahlen-Tabelle nur als Ausbaustufe notieren.
8. **UI:** Button "Plumb deviation" im Evaluation-Reiter neben "Compute distances"
   (B38-Lektion: sofort ins Layout; U1: kompakt). Beide Analysen schreiben VERSCHIEDENE SFs
   (SASR_Deviation bleibt unangetastet); der zuletzt berechnete wird angezeigt.

## Architektur

- **Engine CC-/Qt-frei** (`Evaluation/include`, Muster `EvaluationEngine`): Konstruktion der
  Ideal-Ebene aus (Wand-Ebene, Kontur, Boden-Referenz) inkl. Vertikal-Check und
  Schnittlinie; signierte Distanz. Unit-Tests in EvaluationEngineTests: exakt lotrechte
  Wand -> Ideal == Original, Abweichungen ~0; gekippte Wand -> Fußlinie 0, Kopfpunkte =
  Höhe*sin(Kippwinkel) mit korrektem Vorzeichen beidseitig; Facette >45° von lotrecht ->
  abgelehnt; Schnittlinie liegt in beiden Ebenen; Kontur-Projektion erhält den Umriss;
  **Ausreißer-Test: ein einzelner künstlich tief gesetzter Kontur-Vertex verschiebt die
  Fallback-Fußlinie NICHT nennenswert (Median-/Perzentil-Regel greift)**; Boden-Facet-Regel
  (a) schlägt Fallback (b), wenn beide möglich sind.
- Entity-Erzeugung/SF-Schreiben im Adapter (`EvaluationAdapter`, Muster E1b/B36), UI im
  Dialog/Controller (Muster P09).
- E3-Synergie: Der P20-PNG-Export muss danach auch mit SASR_PlumbDeviation funktionieren
  (Legende nimmt das AKTUELL angezeigte SF) — Prüfpunkt, kein Umbau.

## Selbsttest (Sonnet)

Build + alle Suiten grün (26 / 102 / 15 + neue Engine-Tests, Zahl nennen).

## Manuelle Prüfung (ins Handoff schreiben)

1. Sichtbar schiefe Wand (oder Testszene) + Boden als Facetten, Wand-Facette(n) selektieren,
   "Plumb deviation": Wolke färbt sich SOFORT — Wandfuß neutral, nach oben zunehmender
   Farbverlauf in Kipprichtung, Gegenrichtung andersfarbig.
2. Ideal-Facette erscheint unter "Plumb References", steht exakt lotrecht, teilt sichtbar
   die Fußlinie mit der echten Wand; ausblendbar/löschbar.
3. Konsole nennt je Wand max. Abweichung in mm + Vorzeichenkonvention.
4. Facette >45° gekippt (z. B. Dachfläche) selektiert -> Meldung "skipped", kein SF-Müll —
   AUSSER sie ist nahezu horizontal: dann dient sie als Boden-Referenz (Regel a, Statuszeile
   nennt sie) und bekommt selbst KEIN Plumb-SF.
4b. Getrimmte Wand (reicht nicht bis zum Boden) mit mitselektiertem Boden-Facet: Färbung
   startet am Facetten-Unterrand NICHT bei neutral (Nulllinie liegt tiefer, auf dem Boden)
   — erwartetes Verhalten, kein Fehler.
5. Zwei überlappende Wände -> Min-|d|-Aggregation (kein Flackern nach Selektionsreihenfolge,
   analog E2-Prüfung).
6. "Compute distances" danach: SASR_Deviation funktioniert unverändert; Umschalten der
   angezeigten SFs über das Properties-Panel zeigt beide Ergebnisse.
7. B38-Check: kein Geister-Widget.

## Abschluss

Handoff-Eintrag E4 (Entscheidungen, Vorzeichenkonvention, Datei:Zeile, Ausbaustufen:
S2-Frame-Referenz, Tabellen-Integration) + Commit
`E4: Lot-Abweichungs-Analyse — Ideal-Facetten + SASR_PlumbDeviation (globales Z)`.
