# P19 — B37: Absturz nach Schliessen des Pluginfensters

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **B37**.

## Befund (Johannes, 2026-07-14 ~00:45, installierter Stand inkl. B34b/B36)

Absturz beim/nach dem Schliessen des Pluginfensters. Trace-Kontext
(`qPlaneRelations_trace.log`, gekuerzt):

```
00:40:39 DialogOpen: resultsRoots count=2 uids=[302, 545]
00:42:29 DialogOpen: resultsRoots count=1 uids=[545]
00:43:01 DialogOpen: resultsRoots count=1 uids=[545]
00:44:07 performTrim: target=Seed 2 Plane(621) cutter=Seed 1 Plane(612) trimBoth=true
00:44:07 performTrim: supersede targetUid=621 action=hidden
00:44:07 performTrim: supersede cutterUid=612 action=hidden
00:44:07 performTrim: exit            (sauber, edge-maintenance leer)
00:44:37 DialogOpen: resultsRoots count=2 uids=[545, 645]
-> danach Pluginfenster geschlossen -> CRASH
```

Ablauf-Interpretation (verifizieren): Mehrfaches Oeffnen/Schliessen in der Session;
der Trim hat zwei REITER-1-Ergebnis-Planes (612/621, nicht gekeept oder gekeept?)
als superseded/hidden markiert; neuer Reiter-2-Results-Root 645 entstand; Dialog
erneut geoeffnet und geschlossen -> Absturz. Der Absturz liegt also im
**Teardown-Pfad** (`SemiAutoReconDialog::closeEvent` -> `aboutToClose` ->
`qSemiAutoReconPlugin::onDialogAboutToClose()` -> `close()` auf allen drei
eingebetteten Controller-Dialogen + U1-Bedarfsfenster).

## Hypothesen der Planungsebene (alle pruefen — im Close-Pfad treffen DREI frische Umbauten aufeinander)

**H-A (B34a-processEvents-Re-Entranz im Teardown — heisseste Spur):**
`SeededPlanePlugin::finalizeAndClose()` fittet beim Schliessen ergebnislose Seeds
(T20, `runFitForAllSeedsImpl(false, true)`). Seit B34/B34a laeuft dabei je Refit die
`recolorMembers`-Closure -> `flushRefitRepaint()` -> **`processEvents()`** — mitten im
Close! `QEventLoop::ExcludeUserInputEvents` schliesst Close-/Paint-/DeferredDelete-
Verarbeitung NICHT aus. Wenn dabei die Zerstoerung/das Schliessen der Dialoge,
Bedarfsfenster oder GL-Ressourcen weiterlaeuft, kehrt der Fit in zerstoerte Objekte
zurueck (UAF). Pruefen: Waren die Seeds beim Schliessen ergebnislos (die Planes
612/621 wurden superseded/hidden, aber geloescht? -> `m_planeEntitiesBySeed`-Zustand
nachvollziehen; auch `clearPlaneResults()` im Close-/setActiveCloud-Pfad). Fix
unabhaengig vom Einzelbefund als Defense-in-Depth: **Teardown-Flag** (z. B.
`m_isFinalizing`), das `flushRefitRepaint()` zum No-Op macht, sobald
`finalizeAndClose()`/Dialog-Close laeuft — Farb-Livepumpen ist beim Schliessen wertlos.

**H-B (Close-Ketten-Ordnung: drei Controller + U1-Bedarfsfenster):**
`onDialogAboutToClose()` ruft `activateForEmbedding()` + `close()` je Controller
(M1/M2-Muster, seit E1c drei). Seit U1 schliessen zusaetzlich die Tabellen-
Bedarfsfenster mit. Pruefen: Doppel-Close/Reihenfolge (schliesst ein Pfad ein
Bedarfsfenster, dessen Inhalt ein anderer Pfad noch anfasst — z. B. `refreshDialog()`
im finalize-Pfad schreibt in die ausgelagerte Seed-Tabelle?); Rohzeiger auf
Bedarfsfenster/Tabellen (QPointer?); `WA_DeleteOnClose` irgendwo gesetzt?

**H-C (B31-Purge waehrend Close):** Entfernt der Reiter-1-Close-Pfad Entities
(nicht-gekeepte Planes -> `clearPlaneResults()`), feuert das B31-Signal -> Wrapper ->
`purgeEntityFromTrackedState()` auf Reiter 2 — WAEHREND dessen eigener Dialog im
Close ist. Genau die Planes 612/621 waren frisch superseded und damit in Reiter-2-
Buchfuehrung (Hide-/Highlight-/Supersession-Zustand). Pruefen: Greift der Purge-Pfad
auf `m_dialog`/Highlight-/GL-Zustand zu, der im Teardown schon weg ist?

**Repro-Hinweis:** Der Nutzer-Ablauf enthaelt Seeds in Reiter 1 UND deren Nutzung als
Trim-Quellen in Reiter 2 — die Kombination ist vermutlich wesentlich (H-A braucht
ergebnislose Seeds, H-C braucht getrackte Reiter-1-Entities).

## Auftrag

1. Absturzursache am Code festnageln: Close-Kette vollstaendig kartieren (Wrapper ->
   drei Controller -> Bedarfsfenster -> B31-Signale -> ggf. T20-Fit), gegen den
   Trace-Ablauf gespiegelt. Falls noetig: temporaere `traceB27()`-Zeilen in den
   Teardown-Pfad (drin lassen — Teardown-Diagnose ist dauerhaft wertvoll).
2. Minimalfix je bestaetigter Ursache. UNABHAENGIG davon als Defense-in-Depth
   umsetzen (mit Begruendung im Handoff):
   a. Teardown-Flag, das `flushRefitRepaint()`/processEvents im Close-Pfad deaktiviert.
   b. QPointer fuer alle Bedarfsfenster-/Tabellen-Referenzen, die der Close-Pfad
      beruehrt (falls noch Rohzeiger).
3. KEIN Umbau der Close-Architektur (Regel 3) — gezielte Absicherung.
4. Alle drei Hypothesen im Handoff mit Beleg (bestaetigt/widerlegt, Datei:Zeile).

## Selbsttest (Sonnet)

Build + alle Suiten gruen (28/82/15). Crash ist UI-/Lifecycle-gebunden — kein
Unit-Test moeglich; Nachweis ist die Code-Analyse + Pruefliste.

## Manuelle Pruefung (ins Handoff schreiben)

0. Falls Nutzer-qCC lief und Install uebersprungen wurde: qCC schliessen,
   `cmake --install`, neu starten.
1. **Kern-Repro:** Reiter 1 zwei Seeds fitten (NICHT keepen) -> Reiter 2 diese beiden
   Planes trimmen (trimBoth) -> Dialog schliessen -> KEIN Absturz. Wiederholen mit
   vorherigem erneutem Oeffnen/Schliessen (Mehrfach-Zyklen wie im Trace).
2. Schliessen direkt nach Oeffnen (ohne Aktionen) -> kein Absturz.
3. Schliessen WAEHREND aktiver Seed Capture und WAEHREND Pick&Trim-Geste -> kein
   Absturz, Modi sauber beendet.
4. Schliessen mit offenen Bedarfsfenstern (alle drei Reiter) -> Fenster schliessen
   mit, kein Absturz.
5. Nach dem Schliessen: qCC weiter benutzbar (Kamera, DB-Tree), Plugin erneut
   oeffnen funktioniert.

## Abschluss

Handoff-Eintrag B37 (Ursache(n) mit Beleg, Fix, Defense-in-Depth-Massnahmen), Commit
`B37: Absturz beim Dialog-Schliessen — <Ursache kurz>; Teardown gegen processEvents/Stale-Widget-Zugriffe abgesichert`.
