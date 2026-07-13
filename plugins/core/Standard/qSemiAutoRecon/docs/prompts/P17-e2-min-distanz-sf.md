# P17 — E2: Evaluation-SF = Abstand zur NAECHSTEN Flaeche (Minimum je Punkt)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **E2** (Evaluation-Ausbau,
Nutzeranforderung 2026-07-13).

## Anforderung (Johannes, O-Ton sinngemaess)

Bei der Evaluation soll der Abstand zur naechsten Flaeche farbig als SF auf der
Punktwolke liegen, wobei je Punkt immer der KLEINSTE Wert im SF dargestellt wird.

## Ist-Zustand (E1b/E1c, verifizieren)

`EvaluationAdapter::evaluateSelectedFacets()` schreibt das `SASR_Deviation`-SF je
Facet nacheinander; ueberlappen die Scopes zweier selektierter Facets (Punkt liegt in
beiden Konturen + unter beiden Max-distance-Gates), gewinnt vermutlich der LETZTE
Schreiber — nicht der naechstgelegene. Genau das aendert E2.

## Auftrag

1. **Min-Aggregation je Punkt:** Beim Befuellen des SF gilt: Ist bereits ein
   Nicht-NaN-Wert vorhanden, wird nur ueberschrieben, wenn `|neu| < |alt|` —
   geschrieben wird immer der VORZEICHENBEHAFTETE Wert des betragskleinsten Abstands
   (symmetrische Skala um 0 bleibt korrekt). Der NaN-Voll-Reset je Lauf (E1b-Regel)
   bleibt unveraendert.
2. **Kennzahlen-Konsistenz entscheiden und dokumentieren:** Die Facet-Kennzahlen
   (RMS/Mean/Max/Count je Facet) bleiben wie bisher je Facet ueber DESSEN kompletten
   Scope gerechnet (ein Punkt darf weiterhin in mehreren Facet-Kennzahlen auftauchen)
   — nur die SF-DARSTELLUNG aggregiert das Minimum. Das ist die Empfehlung der
   Planungsebene (Kennzahlen beantworten "wie gut passt DIESES Facet", das SF
   beantwortet "wie weit ist dieser PUNKT von der naechsten Flaeche"). Im Handoff und
   als Satz im projectPlan-Evaluation-Abschnitt festhalten.
3. Umsetzungsort: bevorzugt im CC-freien Kern testbar machen (z. B. Aggregations-
   Entscheid als kleine Funktion `shouldReplaceDeviation(old, new)` o. ae.), der
   Adapter wendet sie an.
4. Statuszeile/Doku: keine UI-Aenderung noetig (gleicher Button, gleiches SF); nur
   Tooltip/Handoff-Text praezisieren ("signed distance to the nearest selected facet").

## Selbsttest (Sonnet)

- Neue Engine-Tests (EvaluationEngineTests): Punkt im Scope zweier Ebenen mit
  unterschiedlichen Abstaenden -> SF-Wert = vorzeichenbehafteter betragskleinster;
  Reihenfolge-Invarianz (Facet-Reihenfolge vertauscht -> gleiches Ergebnis); Punkt nur
  in einem Scope -> unveraendert; negativer naeher als positiver -> Vorzeichen erhalten.
- Alle Suiten gruen (22/82/8 + neue).

## Manuelle Pruefung (ins Handoff schreiben)

1. Zwei benachbarte/schneidende Facets selektieren, deren Scopes ueberlappen (z. B.
   Innenecke), Compute distances: Punkte im Ueberlappbereich zeigen den Abstand zur
   JEWEILS naeheren Flaeche (kein Springen auf die zuletzt selektierte).
2. Facet-Selektionsreihenfolge umkehren, erneut rechnen: SF-Bild identisch.
3. Kennzahlen-Tabelle: je Facet weiterhin plausibel ueber dessen vollen Scope.
4. Einzel-Facet-Lauf: Verhalten unveraendert gegenueber E1.

## Abschluss

Handoff-Eintrag E2 (Aggregationsregel, Kennzahlen-Entscheidung), Commit
`E2: SASR_Deviation aggregiert je Punkt den betragskleinsten (naechste Flaeche) statt letzten Schreiber`.
