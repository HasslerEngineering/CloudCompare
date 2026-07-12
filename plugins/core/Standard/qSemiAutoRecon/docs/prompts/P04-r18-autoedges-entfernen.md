# P04 — R18: Auto-Schnittlinien entfernen (inkl. B32: stale Eckpunkt-Marker)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **R18** (schliesst Befund
**B32** mit ein). Empfohlen NACH P02 (beruehrt dieselben Undo-/Ergebnispfade).

## Befund (Abnahme 2026-07-12, Block C)

1. Eckpunkt-Marker erscheinen wieder auf bereits ENTFERNTEN Linien, die sich mit der
   Ebene schneiden (stale Marker zu nicht mehr existenten Auto-Schnittkanten).
2. Auto-Schnittkantenlinien stehen ueber die Flaechen hinaus (Linien laenger als die
   beteiligten Facets).

## Nutzerentscheidung (verbindlich)

Die Auto-Schnittlinien gehoeren KOMPLETT raus: "die Umrandung der verschnittenen
Flaechen kann effektiv das gleiche und ist offensichtlich weniger fehleranfaellig."
Getrimmte Facet-Konturen uebernehmen die visuelle Funktion der Kanten.

## Pflicht-V-Schritt VOR jeder Codeaenderung (Ergebnis ins Handoff)

Auto-Kanten sind tief in die Maschinerie integriert — erst die Blast-Radius-Analyse:

1. **Lebenszyklus kartieren:** Wo erzeugt Compute Relations Paar-Kanten-Entities
   (Polylines) und zugehoerige Eckpunkt-/Endpunkt-Marker? Wo werden sie ersetzt
   (Invariante: "Auto-Kanten/-Ecken duerfen deterministisch ersetzt werden",
   "Wiederholte Trims/Corner-Laeufe aktualisieren vorhandene Paar-Kanten entlang der
   Lineage")? Was ist die "Kantenpflege" (R11m) genau?
2. **Abgrenzung:** Welche Kanten-/Punkt-Entities stammen aus GESTEN (Pick & Trim,
   Close Corner — "Interaktive Kanten", Corner-Punkte)? Diese bleiben UNANGETASTET —
   der Auftrag betrifft ausschliesslich die von Compute Relations automatisch
   erzeugten Schnittlinien samt deren Markern.
3. **Konsumenten pruefen:** Exportiert der DXF-/CSV-Export (R13, `DxfExporter`/
   `DxfCsvBuilder`) Auto-Kanten? Haengen Undo-Snapshots, Relations-Tabelle,
   `purgeEntityFromTrackedState()` oder Corner-Berechnungen an den Kanten-ENTITIES
   (oder nur an den berechneten Kantendaten)?
4. **B32-Ursache lokalisieren:** Wieso ueberleben Eckpunkt-Marker das Entfernen ihrer
   Linie? (Eigenstaendige Entities ohne Lineage-Kopplung? Fehlende Purge-Registrierung?)

**STOPP-Bedingung:** Ergibt Punkt 3, dass der DXF-/CSV-Export die Auto-Kanten-Entities
als Datenquelle braucht (Export wuerde durch die Entfernung Inhalte verlieren), dann
STOPP: Optionen (z. B. (a) Kantendaten intern behalten, nur keine Entities/Anzeige,
(b) Export auf Facet-Konturen umstellen, (c) Kanten nur ausblenden statt entfernen)
mit Empfehlung ins Handoff, Doku committen, ENDE.

## Auftrag (nach unauffaelligem V-Schritt)

1. Compute Relations erzeugt keine Auto-Schnittlinien-Entities und keine zugehoerigen
   Marker mehr. Die Relations-KLASSIFIKATION (coplanar/parallel/intersecting,
   Tabelle/Statuszeile "N entities, M pairs, K edges, C corners." — Wortlaut ggf.
   anpassen, Glossar beachten) bleibt erhalten.
2. Bestehende Auto-Kanten in einer geladenen Szene: beim naechsten Compute-Relations-
   Lauf deterministisch entfernen (bestehende Ersetzungs-Maschinerie nutzen), inkl.
   ihrer Marker — das erledigt B32 fuer Bestandsszenen gleich mit.
3. `purgeEntityFromTrackedState()`-Disziplin bei jeder Entfernung einhalten.
4. Invarianten-Abschnitt in `projectPlan.md` aktualisieren (Auto-Kanten-Saetze
   anpassen/streichen, mit Verweis auf R18 und die Nutzerentscheidung vom 2026-07-12).
   RelationEngine-Kantenberechnung selbst NICHT entfernen, falls Corner-/Trim-Pfade
   sie intern nutzen — nur die Entity-Erzeugung.

## Selbsttest (Sonnet)

- Bestehende 58 Engine-Tests muessen gruen bleiben (Kanten-MATHEMATIK bleibt).
- Falls Tests die Entity-Erzeugung abdecken: anpassen, im Handoff begruenden.

## Manuelle Pruefung (ins Handoff schreiben)

1. Szene mit mehreren sich schneidenden Flaechen, Compute Relations: KEINE
   freistehenden Schnittlinien/Marker mehr; Tabelle/Statuszeile weiterhin korrekt.
2. Pick & Trim + Close Corner: Gesten-Ergebnisse (Trim-Facets, Corner-Punkte)
   unveraendert vorhanden und korrekt.
3. Alte Szene mit vorhandenen Auto-Kanten laden, Compute Relations: Alt-Kanten und
   ihre Marker verschwinden, keine stale Marker (B32-Nachweis).
4. DXF-Export: Ergebnis unveraendert brauchbar (bzw. laut V-Schritt-Ergebnis).
5. Undo/Redo ueber einen Trim nach dem Umbau: keine Geister-Entities.

## Abschluss

Handoff-Eintrag R18 (V-Schritt-Ergebnis, Umsetzung, B32-Wurzelursache), Commit
`R18: Auto-Schnittlinien + Marker entfernt (Nutzerentscheidung 2026-07-12), Facet-Konturen uebernehmen die Funktion; fixt B32`.
