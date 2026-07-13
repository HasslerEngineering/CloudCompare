# P13 — B34: Seed-Kugel aktualisiert RMS-Farbe waehrend Capture nicht

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **B34**.

## Befund (Johannes, 2026-07-13)

"Die Kugel beim Seed Capturing behaelt ihre Farbe unabhaengig des RMS-Werts." — Die
T26-RMS-Einfaerbung der Seed-Kugeln reagiert waehrend der Capture-/Refit-Kadenz nicht
auf sich aendernde RMS-Werte.

## Hypothesen der Planungsebene (in dieser Reihenfolge pruefen)

**H1 (T27-Regression):** T27 (Commit `c5d47623`) hat die Farbanwendung auf
`SeedVisualizationManager::applyColorModeToSphere()` + RMS-Farb-Cache
(`m_lastRmsColorBySeed`, gefuellt in `SeedVisualizationManager.cpp:90-97`) umgestellt.
Pruefen: Wird der Cache im REFIT-Pfad (Continuous Capture, Refit-Kadenz, Adaptive
Refit) ueberhaupt aktualisiert und die Kugel neu eingefaerbt — oder nur beim ERSTEN
Marker-Anlegen? Aufrufkette Refit -> Farb-Update kartieren (wer rief vor T27
`setTempColor()` mit der frischen RMS-Farbe auf, und laeuft dieser Aufrufer jetzt noch?).

**H2 (Vor-T27-Luecke):** Das Verhalten war schon vor T27 so (T26 faerbte nur bei
bestimmten Ereignissen, nicht je Refit). Gegenprobe per Code-Stand `c5d47623^`
(git show/log reicht — NICHT auschecken). Falls H2: kein Regression-Fix, sondern
T26-Vervollstaendigung — gleicher Fix, andere Einordnung im Handoff.

## Auftrag

1. Ursache festnageln (H1/H2, Datei:Zeile, Aufrufkette ins Handoff).
2. Fix: Im Farbmodus "Fit quality (RMS)" wird die Kugel bei JEDER RMS-Neuberechnung
   (Fit, Refit-Kadenz, Adaptive-Refit-Rollback, Update Fits) sofort neu eingefaerbt;
   der T27-Cache wird dabei aktualisiert (Rueckwechsel aus "Uniform" zeigt danach die
   AKTUELLE RMS-Farbe, T27-Pruefpunkt 3 bleibt erfuellt). Uniform-Modus bleibt
   unveraendert uniform. Kein Geometrie-Neuaufbau (`setTempColor()`, AGENTS.md).
3. Performance beachten: Farb-Update pro Refit ist billig (setTempColor + redraw) —
   aber NICHT pro Hover-Event; nur an den Stellen, wo der RMS tatsaechlich neu
   berechnet wird.

## Selbsttest (Sonnet)

- Build + alle Suiten gruen (12 / 68 / 8). Falls die Farbmodus-/Cache-Logik ohne
  qCC_db testbar geschnitten werden kann, Test ergaenzen; sonst begruendet verzichten.

## Manuelle Pruefung (ins Handoff schreiben)

1. Continuous Capture auf unebener Region starten: Kugelfarbe aendert sich sichtbar
   mit dem RMS waehrend des Wachstums/Refits (gruen -> gelb/rot je Schwellen).
2. "Update Fits" nach Parameteraenderung: Farben aller Kugeln aktualisieren sich.
3. T27-Regression ausschliessen: Uniform-Modus -> Kugeln bleiben uniform WAEHREND
   Capture/Refit; Rueckwechsel auf RMS zeigt die aktuellen Farben.
4. Kein spuerbarer Lag beim Capturing auf grosser Wolke (Farb-Update haengt nicht am
   Hover-Pfad).

## Abschluss

Handoff-Eintrag B34 (H1 vs. H2, Aufrufkette, Fix), Commit
`B34: Seed-Kugel-RMS-Farbe bei jedem Refit aktualisieren (<H1: T27-Cache-Regression | H2: T26-Vervollstaendigung>)`.
