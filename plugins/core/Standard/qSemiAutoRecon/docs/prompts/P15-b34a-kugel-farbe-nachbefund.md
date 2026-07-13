# P15 — B34a: Kugel-RMS-Farbe wirkt trotz B34-Fix nicht (Nachbefund)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **B34a** (Nachbefund zu B34,
Commit 9508b93d — dessen Eintrag NICHT umschreiben, eigener Fix-Task).

## Befund (Johannes, 2026-07-13, nach eigenem Build + Test)

"Die Kugelfarbe aendert sich noch immer nicht entsprechend des RMS-Werts." Der
B34-RefitObserver ist im Build enthalten (andere Features desselben Stands
funktionieren) — der Fix erreicht das Nutzerziel trotzdem nicht.

## Hypothesen der Planungsebene (alle pruefen, Reihenfolge nach Verdacht)

**H-A (Repaint-Problem):** `RegionGrower::grow()` laeuft SYNCHRON im GUI-Thread. Der
B34-Observer setzt zwar via `setSeedColorMarker()` die Farbe, aber waehrend der
Schleife wird KEIN Paint-Event verarbeitet — Zwischenfarben koennen prinzipiell nie
sichtbar werden, egal wie oft der Observer feuert. Pruefen: Fordert
`setSeedColorMarker()` nur ein `redraw()` an (Queue) oder malt es sofort? Fix-Kandidat:
im Observer gedrosselt (Zeit-Gate, 30-ms-Praezedenz) einen SOFORT-Redraw ausloesen
(`ccGLWindow::redraw()` direkt bzw. `QCoreApplication::processEvents()` mit Bedacht —
Risiken dokumentieren: Re-Entranz waehrend grow()! Events auf Paint beschraenken, z. B.
`processEvents(QEventLoop::ExcludeUserInputEvents)`).

**H-B (falsche Entity):** Traegt waehrend/nach dem Capture ueberhaupt die RICHTIGE
Kugel die Farbe? (Vorschau-Sphaere des Hover-Pfads vs. Seed-Marker-Sphaere des
`SeedVisualizationManager` — wer ist im Blick des Nutzers?)

**H-C (Mapping/Schwellen):** Auch die END-Farben wirken evtl. konstant. RMS->Farbe
haengt an `m_rmsColorGreenFactorSpinBox`/`m_rmsColorRedFactorSpinBox` (relativ zum
Seed-Radius, T26). Pruefen: Sind die Defaults fuer realistische Werte sinnvoll (RMS
einer sauberen TLS-Wand ~1-3 mm bei Radius ~0,1-0,5 m -> Faktor-Schwellen treffen?)?
Mapping-Kurve verifizieren (gruen->gelb->rot kontinuierlich oder Stufen?). Diagnose-
Hilfe einbauen: RMS-Wert + gewaehlte Farbe je Fit einmalig ins Konsolen-Log ODER
hinter einen Trace-Kanal — damit der Nutzer beim naechsten Test Zahlen sieht.

## Auftrag

1. H-A/H-B/H-C am Code festnageln (Datei:Zeile ins Handoff); was davon zutrifft, fixen
   (mehrere Ursachen sind moeglich!). Kein Umbau der grow()-Architektur (kein Threading
   — Regel 3); der gedrosselte Sofort-Redraw ist die maximal zulaessige Eingriffstiefe.
2. Sicherstellen, dass nach Abschluss JEDES Fits (auch Update Fits/Undo-Restore) die
   Endfarbe sichtbar dem RMS entspricht — und dass zwei Seeds mit deutlich
   unterschiedlichem RMS sichtbar unterschiedliche Farben tragen (das ist der
   eigentliche Nutzeranspruch).
3. Diagnose-Logzeile (RMS, Schwellen, Farbe) je Fit — einmalig pro Fit, nicht pro
   Refit-Tick; Kanalwahl begruenden (Konsole vs. Trace).

## Selbsttest (Sonnet)

Build + alle Suiten gruen (22/82/8). Falls H-C ein reines Mapping-Problem ist:
Mapping-Funktion testbar schneiden + Testfaelle (RMS unter/zwischen/ueber Schwellen).

## Manuelle Pruefung (ins Handoff schreiben)

1. Zwei Seeds auf unterschiedlich rauen Regionen (glatte Wand vs. Kante/Kruemmung):
   Kugeln zeigen sichtbar unterschiedliche Farben; Konsolen-/Trace-Zeile nennt RMS +
   Farbe.
2. Continuous Capture: Farbe aktualisiert waehrend des Wachstums sichtbar (H-A-Nachweis).
3. Schwellen-Spinboxen aendern -> Farben reagieren nach Update Fits.
4. Uniform-/Group-Modus unveraendert korrekt (T27/T28-Regressionsschutz).

## Abschluss

Handoff-Eintrag B34a (welche Hypothesen zutrafen, Fix), Commit
`B34a: <zutreffende Ursachen> — Kugel-RMS-Farbe sichtbar gemacht`.
