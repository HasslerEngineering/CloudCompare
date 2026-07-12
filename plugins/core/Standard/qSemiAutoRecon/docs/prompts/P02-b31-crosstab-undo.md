# P02 — B31: Undo in Reiter 1 beeinflusst Trim-Ergebnisse aus Reiter 2

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **B31**.

## Befund (Abnahme 2026-07-12, Block E, O-Ton sinngemaess)

Beim Undo-Test trat ein Fall auf, in dem ein Undo im Seed-Capture-Kontext (Reiter 1)
Wirkung auf Trim-&-Relations-Aktionen hatte: "ein Element der letzten Trimmung wurde
entfernt — es ist nichts abgestuerzt, es wurde einfach eine Flaeche entfernt und die
Trimmung rueckgaengig gemacht." Kein Crash, aber klare Verletzung der Invariante
"getrennte Undo-Stacks, kein Cross-Tab-Effekt" (M2-P3).

## Hypothesen der Planungsebene (in dieser Reihenfolge pruefen)

**H1 (heisse Spur — struktureller Merge-Effekt):** `SeededPlanePlugin::undo()`
(verdrahtet ueber `undoRequested` -> `SeededPlanePlugin.cpp:220`, Undo-Stack
`m_undoStack`) entfernt beim Restore Ergebnis-Entities (`ccPlane`-Ergebnisse) aus der DB.
Wenn eine dieser Entities inzwischen in Reiter 2 als Trim-Quelle diente (superseded,
`TrimSourceChain`-Lineage, Highlight-/Selektions-Buchfuehrung), wird sie entfernt, OHNE
`qPlaneRelations::purgeEntityFromTrackedState()` zu durchlaufen. Die AGENTS.md-Invariante
("verbindliche zentrale Vorstufe vor JEDER plugin-initiierten Entity-Entfernung") gilt
seit dem Merge faktisch controller-uebergreifend, ist aber nur innerhalb von
`qPlaneRelations` verdrahtet. Zu klaeren: Was genau loescht `undo()` (nur eigene, nie
gekeepte Ergebnisse? auch nach `keepResults()`?), und wie entstand dabei der beobachtete
Effekt "Flaeche weg + Trimmung rueckgaengig" (Kaskade ueber `removeFromDB` auf einen
Eltern-/Kind-Verbund? Supersession-Hide aufgehoben?).

**H2 (Gegenprobe):** Ctrl+Z-`ApplicationShortcut` von `PlaneRelationsDialog` feuert trotz
`isVisible()`-Guard, waehrend Reiter 1 aktiv ist (dann waere der beobachtete Effekt
schlicht ein regulaeres Reiter-2-Undo). Pruefen: Gibt es Zustaende, in denen die
eingebettete Tab-Seite `isVisible() == true` liefert, obwohl sie nicht der aktuelle Tab
ist (z. B. VOR dem ersten `show()` des Aussendialogs, waehrend Tab-Umbau, nach
`removeTab`/`insertTab`)? Hat Reiter 1 ueberhaupt ein Ctrl+Z-Binding (Stand der Analyse:
nur ein Undo-BUTTON, kein Shortcut — verifizieren)?

## Auftrag

1. **Repro per Code-Analyse rekonstruieren:** exakte Aktionsfolge finden, die den
   Nutzerbefund erklaert (Reiter 1 Ebene erzeugen -> Keep Results? -> Reiter 2 Trim ->
   zurueck zu Reiter 1 -> Undo). Ablauf mit Datei:Zeile im Handoff dokumentieren.
2. Ursache H1 oder H2 (oder Drittes) festnageln. Bei H2: Guard-Loch schliessen
   (Minimalfix am Guard, kein Umbau der Shortcut-Mechanik).
3. Bei H1: **STOPP-Punkt.** Der saubere Fix braucht eine neue, kleine
   Querverbindung (Kandidat: `qSemiAutoReconPlugin` reicht Entity-Entfernungen von
   `SeededPlanePlugin` an `m_planeRelations->purgeEntityFromTrackedState()` weiter —
   Kopplung nur im Wrapper, Controller bleiben entkoppelt). Das ist eine
   Design-Entscheidung: Befund + nummerierte Optionen (mind.: (a) Wrapper-Weiterleitung,
   (b) SeededPlane-Undo loescht gekeepte/fremdgenutzte Ergebnisse gar nicht mehr,
   (c) dokumentierte Einschraenkung ohne Codefix) + Empfehlung ins Handoff, Doku
   committen, ENDE. Keine eigenmaechtige Umsetzung.
   Ausnahme: Ist der Fix auch bei H1 rein lokal in `SeededPlanePlugin::undo()` moeglich
   (z. B. Undo-Snapshot loescht faelschlich Entities, die es gar nicht mehr besitzt —
   also schlicht ein Bug statt Design-Frage), dann fixen.
4. Zusatz-Check (nur dokumentieren): dieselbe Frage fuer `clearSeeds()` und
   `removeSeed()` — entfernen die DB-Entities, die Reiter 2 kennen koennte?

## Selbsttest (Sonnet)

- Wenn der Fix Engine-/Zustandslogik beruehrt, die ohne qCC_db testbar ist: Test ergaenzen.
  Realistisch ist das hier UI-/DB-nah — dann Build + bestehende Suiten gruen genuegt.

## Manuelle Pruefung (ins Handoff schreiben — an den gefundenen Ablauf anpassen)

1. Reiter 1: Seed setzen, Fit, Keep Results. Reiter 2: diese Flaeche + zweite trimmen.
2. Zurueck zu Reiter 1, Undo (Button) — ggf. mehrfach.
3. Erwartet: KEINE Wirkung auf Reiter-2-Ergebnisse (Trim-Facet bleibt, Supersession
   bleibt). Reiter-2-Undo (Ctrl+Z bei aktivem Reiter 2) funktioniert unveraendert.
4. Gegenprobe aus M2-P3: Ctrl+Z bei aktivem Reiter 1/3 -> keine Wirkung.

## Abschluss

Handoff-Eintrag B31 (Repro, Ursache, Fix ODER STOPP mit Optionen), Commit
`B31: <Ursache kurz> — <Fix kurz>` bzw. bei STOPP `B31: Ursachenanalyse Cross-Tab-Undo, STOPP vor Design-Entscheidung`.
