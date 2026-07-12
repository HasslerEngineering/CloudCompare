# P01 — B30: Fehlende Statuszeile beim Tab-Wechsel aus aktivem Seed Capture

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer fuer Handoff/Commit: **B30**.

## Befund (Abnahme 2026-07-12, Block E)

Tab-Wechsel waehrend aktivem Seed Capture (Reiter 1 -> anderer Reiter) beendet den Modus
korrekt (GL-Fenster reagiert danach normal), aber die erwartete Statuszeile
"Seed capture stopped (switched tab)." erscheint NICHT. Das strukturgleiche
TrimRelations-Pendant ("Interactive mode stopped (switched tab).") funktioniert.

## Diagnose der Planungsebene (verifizieren, nicht blind uebernehmen — AGENTS.md Regel 8)

- `SeededPlanePlugin::abortActiveGestureForTabSwitch()` (`SeededPlanes/src/
  SeededPlanePlugin.cpp:191`) setzt die Meldung via `m_dialog->setIdleStatusMessage(...)`
  **VOR** dem Aufruf von `stopSeedCapture()`.
- `stopSeedCapture()` (ebd. :350) endet mit `refreshDialog()` (:376) — pruefen, ob
  `refreshDialog()`/`setIdleStatusMessage()` die zuvor gesetzte Meldung ueberschreibt
  (sehr wahrscheinlich die Ursache).
- Referenz fuer die korrekte Reihenfolge: `qPlaneRelations::abortActiveGestureForTabSwitch()`
  (`TrimRelations/src/qPlaneRelations.cpp:911-932`) ruft ZUERST `stopInteractiveMode()`
  und setzt die tab-wechsel-spezifische Meldung DANACH — der dortige Kommentar erklaert
  genau dieses Ueberschreib-Problem.

## Auftrag

1. Ursache im Code verifizieren (Aufrufkette `abortActiveGestureForTabSwitch()` ->
   `stopSeedCapture()` -> `refreshDialog()` -> Statuszeilen-Logik in
   `SeededPlaneDialog`).
2. Minimalfix: Reihenfolge an das TrimRelations-Muster angleichen (Meldung nach dem
   Stop setzen). KEINE Umbauten an `refreshDialog()`/der Statuszeilen-Mechanik selbst,
   ausser die Verifikation ergibt zwingend eine andere Ursache — dann Befund im Handoff
   begruenden und den tatsaechlich minimalen Fix umsetzen.
3. Pruefen, ob weitere Aufrufer von `stopSeedCapture()` eine eigene Meldung setzen, die
   vom selben Muster betroffen waere (z. B. ESC-Pfad `handleEscape()`, `finalizeAndClose()`)
   — nur dokumentieren, nicht mitfixen (kein Scope-Creep).

## Selbsttest (Sonnet)

- Voller Build + beide Testsuiten gruen + Install (README Punkt 2). Es gibt keinen
  automatisierten UI-Test fuer Statuszeilen — keinen erfinden.

## Manuelle Pruefung (ins Handoff schreiben)

1. Wolke laden, Reiter 1, Seed Capture starten (Button oder Space).
2. Auf Reiter 2 oder 3 wechseln.
3. Erwartet: Statuszeile im Reiter-1-Dialogbereich zeigt "Seed capture stopped
   (switched tab)."; Capture ist beendet; GL-Fenster dreht normal.
4. Gegenprobe: ESC waehrend Capture -> bisheriges Verhalten unveraendert (keine
   Tab-Wechsel-Meldung, Capture endet).

## Abschluss

Handoff-Eintrag B30 (Ursache, Fix, betroffene Zeilen), Commit
`B30: Tab-Wechsel-Statuszeile Reiter 1 — Meldung nach stopSeedCapture() setzen (Ueberschreib-Reihenfolge wie TrimRelations-Pendant)`.
