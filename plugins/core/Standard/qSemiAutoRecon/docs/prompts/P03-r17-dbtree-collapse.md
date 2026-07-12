# P03 — R17: Facets erscheinen im DB-Tree zugeklappt

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **R17**.

## Befund (Abnahme 2026-07-12, Block D — UX-Wunsch, kein Bug)

Neu erzeugte Facets/getrimmte Flaechen erscheinen im DB-Tree AUFGEKLAPPT. Die
untergeordneten Elemente (Kontur-Polyline, Polygon-Mesh — `ccFacet` ist ein Komposit,
s. projectPlan-Invarianten) sind fuer den Nutzer nie auswahlrelevant: "Sie sind halt
fuer die Facetten noetig, mehr nicht — daher Facettenelemente zuklappen."

## Rechercheleads der Planungsebene (verifizieren)

- `ccMainAppInterface::addToDB(...)` hat einen `autoExpandDBTree`-Parameter — pruefen,
  welche Signatur der verwendete CC-Master-Stand hat und was der Default ist
  (`libs/CCPluginAPI/include/ccMainAppInterface.h`, nur lesen).
- Alle Stellen finden, an denen Reiter 2 Facet-artige Entities in die DB bringt:
  `createTrimmedFacetEntity()`, Corner-Erzeugung, Undo-/Redo-Restore
  (`restoreDeletedFacet` o. ae.), Compute-Relations-Ergebnisse. Reiter 1
  (`ccPlane`-Ergebnisse) nur pruefen: `ccPlane` hat keine Kinder — vermutlich nicht
  betroffen, dann nicht anfassen.
- Falls `autoExpandDBTree=false` nicht reicht (z. B. weil ein spaeterer
  `updateUI()`/Refresh wieder aufklappt): pruefen, ob es eine Collapse-API auf
  `ccDBRoot`/`ccMainAppInterface` gibt, die Plugins nutzen duerfen. KEINE Aenderung an
  `libs/`/`qCC/` (Regel 7) — wenn es ohne nicht geht: STOPP, Befund + Optionen ins
  Handoff, Doku committen.

## Auftrag

1. Erzeugungsstellen inventarisieren (Liste mit Datei:Zeile ins Handoff).
2. Facet-Entities (und nur diese — keine globale Verhaltensaenderung fuer Results-Roots
   etc.) beim Einfuegen nicht mehr auto-expandieren.
3. Verhalten bei Undo/Redo-Restore konsistent halten (restaurierte Facets ebenfalls
   zugeklappt).

## Selbsttest (Sonnet)

- Build + beide Suiten gruen + Install. Kein automatisierter Test moeglich (DB-Tree-UI).

## Manuelle Pruefung (ins Handoff schreiben)

1. Reiter 2: zwei Flaechen trimmen -> neues Trim-Facet erscheint im DB-Tree ZUGEKLAPPT
   (Kinder erst nach manuellem Aufklappen sichtbar).
2. Undo -> Redo: restauriertes Facet ebenfalls zugeklappt.
3. Close Corner ausfuehren: neue Ergebnis-Entities zugeklappt.
4. Gegenprobe: manuelles Aufklappen im Tree bleibt moeglich; Sichtbarkeit/Highlight der
   Facets im 3D-View unveraendert (Invariante: Komposit-Kinder werden bei Sichtbarkeit
   beruecksichtigt — daran aendert sich nichts, nur die Tree-Darstellung).

## Abschluss

Handoff-Eintrag R17, Commit `R17: Facet-Entities im DB-Tree zugeklappt einfuegen (autoExpandDBTree)`.
