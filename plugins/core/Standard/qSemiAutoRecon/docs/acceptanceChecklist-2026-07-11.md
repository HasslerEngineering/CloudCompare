# Kombinierte manuelle Abnahme-Checkliste (Stand 2026-07-11, HEAD 046acc1f)

Konsolidiert aus den offenen Listen M1-P1–P4, M2-P1–P4 und M3-P1–P2
(`session-handoff.md`). Die M1-Liste ist vollständig durch M2-Punkte abgedeckt
(Handoff-Hinweis: M2-P1 enthält den SeededPlane-Regressionsteil, M2-P4 den
Menü-Check) — ein Durchlauf dieser Liste schließt alle drei Batches ab.

Bei jedem Befund: Minimalrepro + betroffene Stelle im `session-handoff.md`
festhalten, kleinen Fix-Task (M1a/M2a/M3a) schneiden — nicht die
Milestone-Einträge umschreiben. M3-Befunde sind per Definition Bugs
(Übersetzungs-/Aufräum-Commits dürfen NULL Verhaltensänderung erzeugen).

## 0. Vorbereitung

- [ ] Installierte qCC-Instanz mit aktuellem Stand starten (Install der
      M3-Session; stale DLLs wurden bereits bereinigt — trotzdem kurz prüfen:
      im Install-Plugins-Verzeichnis liegt NUR `qSemiAutoRecon.dll`, keine
      `SeededPlanePlugin.dll`/`qPlaneRelations.dll`).
- [ ] Optional als Vergleichsbasis: altes Build vom Tag `pre-merge-r12-stable`.
- [ ] Für Block F: Marker-Datei `qPlaneRelations_trace.ON` neben die qCC-Exe
      legen (aktiviert den Datei-Trace-Kanal).

## A. Plugin-Registrierung (M2-P4, deckt M1-P3 ab)

- [ ] "Seeded Plane Tool" und "Plane Relations" erscheinen NICHT mehr im
      Plugin-Menü.
- [ ] Genau EIN neues Plugin "Semi-Automatic Surface Reconstruction" mit drei
      Reitern; Reiter 3 "Evaluation" ist Platzhalter (englischer Hinweistext).

## B. Reiter 1 — SeededPlane-Vollregression (M2-P1-Teil, deckt M1-P1 ab)

Verhalten jeweils identisch zum Vor-Merge-Stand:

- [ ] Seed setzen (Klick-Pick)
- [ ] Continuous Capture
- [ ] STRG+Klick-Gruppe
- [ ] Refit-Kadenz
- [ ] Seed-Offset-Rollback
- [ ] Space-Toggle (Capture starten/stoppen)
- [ ] ESC-Leiter (Stufe 1: Modus beenden; Stufe 2: Dialog schließen)
- [ ] T26-Kugelfarbe

## C. Reiter 2 — qPlaneRelations-Vollregression (M2-P1)

Verhalten jeweils identisch zum Vor-Merge-Stand:

- [ ] Pick & Trim
- [ ] Close Corner inkl. Überstimm-Semantik (R11k: verletzte Constraints werden
      mit Statusmeldung überstimmt, nicht abgebrochen)
- [ ] Rundlauf-Konvergenz (R11j)
- [ ] Undo/Redo-Kette (Ctrl+Z/Ctrl+Y)
- [ ] Hide-Checkboxen inkl. Werkzeugwechsel (R11l)
- [ ] DXF-Export (R13)
- [ ] Kantenpflege (R11m)

## D. Durchstich-Workflow — der eigentliche Sinn des Merges (M2-P2)

- [ ] Reiter 1: Ebenen extrahieren (Seed setzen, Fit, Keep Results).
- [ ] Reiter 2: dieselben Ebenen trimmen / Ecken schließen (Übergabe über die
      DB-Selektion, wie bisher source-agnostisch).
- [ ] DB-Tree konsistent: beide Ergebnisbäume getrennt, keine unerwarteten
      Umhängungen.

## E. Moduswechsel-Matrix (M2-P3, deckt M1-P2/P4 ab — V61-Kernnachweis)

- [ ] Seed Capture läuft → Tab-Wechsel zu Reiter 2: Modus beendet, Statuszeile
      "Seed capture stopped (switched tab).", GL-Fenster reagiert danach wieder
      normal auf Kamera-Drehung (kein hängender Interaktionsmodus).
- [ ] Pick & Trim ODER Close Corner läuft (mind. ein Anker gesetzt) →
      Tab-Wechsel zu Reiter 1 oder 3: Modus beendet, Statuszeile UND
      Konsolen-Log "[qPlaneRelations] Interactive mode stopped (switched
      tab).", kein hängender Picking-Hub-Listener (Kamera-Drehung/Seed-Pick in
      Reiter 1 funktionieren danach normal).
- [ ] Space bei aktivem Reiter 2 oder 3 → KEINE Wirkung.
- [ ] Ctrl+Z in Reiter 1 (SeededPlane-Undo, eigener Stack) → KEINE Wirkung auf
      den Reiter-2-Undo-Stack.
- [ ] Ctrl+Z/Ctrl+Y bei aktivem Reiter 1 oder 3 → KEINE Wirkung
      (`isVisible()`-Scoping).

## F. Sprache / Encoding / Glossar (M3-P1–P2)

- [ ] Funktions-Smoke nach den M3-Commits: ein Seed setzen/fitten/behalten
      (Reiter 1), zwei Flächen trimmen + Undo (Reiter 2), Tab-Wechsel während
      laufender Geste in beide Richtungen — exakt gleiches Verhalten wie vor M3
      (durch Blöcke B–E faktisch mit abgedeckt; hier nur bestätigen).
- [ ] "Clear Seeds": Bestätigungsdialog jetzt englisch, keine Umlaute/Mojibake.
- [ ] "Compute Relations": Statuszeile/Konsolen-Log "N entities, M pairs,
      K edges, C corners." — korrektes Englisch, kein Mojibake.
- [ ] Stichprobe 2–3 weiterer Reiter-2-Meldungen (z. B. Close Corner, Export
      DXF) gegen das Glossar in `projectPlan.md`: Begriffe "Facet", "Corner",
      "Constraint", "Supersede" konsistent, keine Synonyme.
- [ ] Mit aktivem Trace-Marker: B12-Dumps (Boundary-/Trim-Status-Dump bei
      Pick & Trim, "Collected N planar entities" bei Compute Relations) landen
      im `qPlaneRelations_trace.log`, NICHT mehr im CC-Konsolenfenster.
