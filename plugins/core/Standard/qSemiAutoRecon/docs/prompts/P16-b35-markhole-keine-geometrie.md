# P16 — B35: Mark Hole hinterlaesst keine Geometrie

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **B35** (Nachbefund zu R16,
Commits 480889c9..5020b620 — deren Eintraege nicht umschreiben, eigener Fix-Task).

## Befund (Johannes, 2026-07-13, nach eigenem Build + Test)

"Mark Holes hinterlaesst keine Geometrie." Klick im Mark-Hole-Modus erzeugt keine
sichtbaren Hole-Entities. (Nutzerfrage nebenbei: Schachbrettmuster ist NICHT noetig —
das betrifft die K-Serie/Target-Marker, nicht R16. Klargestellt.)

**Verbindliche Nutzer-Anforderung (bestaetigt):** Der Mittelpunkt einer Bohrung muss
MANUELL per Klick festlegbar sein — genau das ist der R16-Zuschnitt. (Eine optionale
automatische Loch-Detektion zur Genauigkeitssteigerung ist eine SPAETERE Ausbaustufe,
als R16b in der Roadmap notiert — hier NICHT bauen.)

## Hypothesen der Planungsebene (pruefen)

**H-A (leere Kandidatenmenge):** Der R16-Hover-/Klick-Pfad schneidet den Kamerastrahl
mit den Ebenen der beim Dialog-Start GESAMMELTEN planaren Entities
(`PlanarEntityAdapter::collect()`-Bestand?). Wenn der Nutzer den Modus startet, ohne
dass das Ziel-Facet in dieser Menge ist (nicht selektiert beim Oeffnen, erst spaeter
erzeugt/getrimmt, oder Selektion war eine Wolke), gibt es keinen Schnitt -> kein Ring,
kein Hole, moeglicherweise ohne jede Fehlermeldung. Pruefen: Woher kommt die
Kandidatenmenge, wann wird sie aktualisiert, was passiert bei leerem Schnitt (stille
Rueckkehr?).

**H-B (Entities entstehen, sind aber unsichtbar):** Holes-Ordner haengt unter dem
Results-Root — ist der sichtbar/`setEnabled`? Werden Kreis/Punkt/Linie einem Display
zugewiesen (`setDisplay_recursive`)? R17-Zuklappen ist ok, aber `setVisible(false)`
irgendwo im Pfad? DB-Tree-Refresh (`addToDB` vs. fehlendes `updateUI`)? Pruefen, ob im
DB-Tree ueberhaupt ein "Hole 01" auftaucht (Nutzer sagt "keine Geometrie" — im
Zweifel beides: Tree-Eintrag UND 3D-Sichtbarkeit).

**H-C (Klick kommt nie an):** Pick-Verdrahtung des neuen Modus (ccPickingHub-Callback
vs. eigener Klick-Pfad) — feuert der Handler ueberhaupt (Trace-Zeile einbauen)?
Klick-vs-Drag-Diskriminierung? Exklusivitaets-Guard verschluckt den Modus?

## Auftrag

1. Ursache(n) festnageln (Datei:Zeile, Ablauf ins Handoff) und fixen. Anforderungen an
   den Fix:
   - Ein Klick auf ein SICHTBARES Facet im Mark-Hole-Modus MUSS ein Hole erzeugen oder
     eine KLARE Statuszeilen-Meldung liefern, warum nicht (z. B. "No planar entity
     under cursor." / "No planar entities collected — select facets before opening the
     dialog."). Stilles Nichtstun ist der eigentliche UX-Bug, unabhaengig von der
     technischen Ursache.
   - Kandidatenmenge robust machen: bevorzugt gegen den AKTUELLEN Facet-Bestand
     aufloesen statt gegen einen beim Dialog-Start eingefrorenen (bestehende
     Sammel-/Scoping-Muster nutzen; kein neues Konzept).
2. Roadmap: R16b (optionale automatische Loch-Detektion, Genauigkeit) als Ausbaustufe
   im Backlog-Teil notieren (EIN Satz, keine Spec).
3. Diagnose-Trace (traceB27-Kanal) im Pick-Pfad belassen/ergaenzen, damit ein weiterer
   Fehlschlag beim Nutzer diagnostizierbar ist.

## Selbsttest (Sonnet)

Build + alle Suiten gruen (22/82/8). Engine-Anteile (Ray-Schnitt) sind bereits
getestet — falls der Fix Logik im Adapter-/Sammel-Pfad aendert und testbar ist, Test
ergaenzen.

## Manuelle Pruefung (ins Handoff schreiben)

1. Standard-Repro: Facet(s) erzeugen (Trim), Dialog offen, Mark Hole, Klick aufs
   Facet -> "Hole 01" erscheint im DB-Tree (zugeklappt) UND sichtbar im 3D (Kreis,
   Zentrumspunkt, 20-mm-Linie Richtung Betrachter).
2. Negativ-Pfad: Klick ins Leere/auf Nicht-Facet -> klare Statuszeilen-Meldung, kein
   stilles Nichtstun.
3. Nutzer-Repro von 2026-07-13 nachstellen (so gut rekonstruierbar): Ablauf, der zuvor
   "keine Geometrie" ergab, liefert jetzt Holes oder eine erklaerende Meldung.
4. Ring-Vorschau sichtbar auf dem anvisierten Facet (falls H-A auch den Ring betraf).
5. DXF/CSV: erzeugte Holes erscheinen im HOLES-Layer/_holes.csv (R16-Pruefliste Punkt 5
   bleibt gueltig).

## Abschluss

Handoff-Eintrag B35 (Ursachen, Fix, UX-Meldungen), Commit
`B35: Mark Hole erzeugt sichtbare Geometrie — <Ursachen kurz>; klare Meldung statt stillem Nichtstun`.
