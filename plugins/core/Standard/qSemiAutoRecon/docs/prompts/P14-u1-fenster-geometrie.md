# P14 — U1: Pluginfenster fix + Tabellen als Bedarfsfenster + Default-Position

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **U1** (neue U-Serie:
Shell-/Fenster-UX des Wrapper-Dialogs). Nutzeranforderung vom 2026-07-13.

## Anforderung (Johannes, O-Ton sinngemaess)

1. Das Pluginfenster soll sich NICHT verbreitern/verlaengern lassen (feste Groesse).
   Die Tabellen, die den Platz heute noetig machen, sollen BEI BEDARF in einem eigenen
   kleinen Fenster oeffnen — dann kann das Hauptfenster fix werden.
2. Default-Position: UEBER der DB-Tree-Seitenleiste (waehrend der Plugin-Nutzung werden
   die Optionen dort nicht gebraucht; Wegziehen bleibt moeglich). Aktuell muss das
   Fenster jedes Mal beiseite gezogen werden, um den 3D-Bereich zu sehen.

## Pflicht-V-Schritt (Ergebnis ins Handoff)

1. **Groessen-Treiber inventarisieren:** Welche Widgets erzwingen in jedem der drei
   Reiter die aktuelle Mindest-/Wunschgroesse? (Reiter 1: Seed-Tabelle + Details-Bereich;
   Reiter 2: Relations-Tabelle + weitere; Reiter 3: Kennzahlen-Tabelle — verifizieren,
   inkl. `resize(800, 500)` in `SemiAutoReconDialog` und `resize(760, 260)` in
   `SeededPlaneDialog`.)
2. **DB-Tree-Dock-Geometrie:** Wie kommt man von `m_app->getMainWindow()` an Position/
   Groesse der DB-Tree-Seitenleiste? (`QMainWindow::findChild<QDockWidget*>` mit
   Objektnamen — Namen in qCC/ nachschlagen, NUR lesen. Fallback, falls nicht robust
   auffindbar: linke obere Ecke des Hauptfenster-Client-Bereichs.)
3. Wechselwirkungen pruefen: T28 (P12) erweitert die Seed-Tabelle spaeter; das
   Bedarfsfenster-Konzept muss das tragen (Hinweis in beiden Prompts abgleichen —
   wird P12 NACH U1 ausgefuehrt, zieht die erweiterte Tabelle einfach mit um).

## Auftrag

1. **Tabellen ausgliedern:** Je Reiter wandern die grossen Tabellen aus dem Tab-Inhalt
   in ein eigenes, NICHT-modales Bedarfsfenster (`QDialog(parent, Qt::Tool)`,
   T18-Muster), geoeffnet ueber einen Button im jeweiligen Reiter (englisch, z. B.
   "Show seed table...", "Show relations...", "Show metrics..."). Die Bedarfsfenster
   duerfen groessenveraenderbar sein und merken sich ihre Groesse fuer die Session.
   Bestehende Signal-/Slot-Logik der Tabellen NICHT umbauen — nur Reparenting/Layout
   (V60b-Praezedenzfall: Reparenting bricht Qt-Verbindungen nicht). Tabellen-Fenster
   schliessen automatisch mit dem Hauptdialog (und beim Tab-Wechsel offen bleiben
   duerfen sie — kein neuer Guard noetig, sie haben keine Interaktionsmodi; kurz
   verifizieren).
2. **Hauptfenster fixieren:** `SemiAutoReconDialog` bekommt nach dem Tabellen-Auszug
   eine feste Groesse (Layout-`setSizeConstraint(QLayout::SetFixedSize)` bevorzugt
   gegenueber hartem `setFixedSize()`, damit die Groesse den Inhalten folgt —
   Tab-Wechsel darf die Groesse anpassen oder auf das Maximum der drei Reiter fixieren;
   entscheiden, was ruhiger wirkt, im Handoff begruenden).
3. **Default-Position:** Beim ERSTEN `show()` einer Session das Fenster ueber der
   DB-Tree-Seitenleiste positionieren (V-Schritt-Ergebnis; Fallback linke obere Ecke).
   Vom Nutzer verschobene Position innerhalb der Session respektieren (kein
   Zurueckspringen bei erneutem doAction()); KEINE Persistenz ueber Sessions
   (bewusst klein gehalten — als moegliche Ausbaustufe notieren).
4. Verhalten der ESC-Leiter/Shortcuts unveraendert (Space/Ctrl+Z-Guards haengen an
   `isVisible()` der Tab-Seiten — durch den Tabellen-Auszug nicht beruehrt; die
   Bedarfsfenster duerfen die Shortcut-Guards nicht aushebeln, kurz pruefen ob eine
   fokussierte Tabelle im Bedarfsfenster den Space-Guard weiterhin korrekt blockt,
   AGENTS.md "Fokus-unabhaengige Tastenkuerzel", `isAncestorOf`-Detail!).

## Selbsttest (Sonnet)

- Build + alle Suiten gruen (12 / 68 / 8). UI-Verhalten selbst ist nicht automatisiert
  testbar — Prüfliste unten ist entsprechend ausfuehrlich.

## Manuelle Pruefung (ins Handoff schreiben)

1. Plugin oeffnen: Fenster erscheint ueber der DB-Tree-Seitenleiste, 3D-Bereich frei
   sichtbar; Fenster laesst sich NICHT in der Groesse ziehen, aber frei verschieben.
2. Erneutes Aktivieren (Menueklick) nach Verschieben: Fenster springt NICHT zurueck.
3. Je Reiter: Tabellen-Button oeffnet das Bedarfsfenster; Inhalte/Interaktionen der
   Tabelle funktionieren wie vorher (Reiter 1: Seed-Auswahl/Remove; Reiter 2:
   Relations-Anzeige; Reiter 3: Kennzahlen + Warnfaerbung). Fenster resizebar,
   Groesse bleibt in der Session erhalten.
4. Hauptdialog schliessen -> Bedarfsfenster schliessen mit.
5. Space-Toggle waehrend das Seed-Tabellen-Fenster fokussiert ist: kein ungewolltes
   Ausloesen in Eingabe-Widgets (Guard greift), aber Capture-Toggle funktioniert
   weiterhin, wenn 3D-View/Dialog fokussiert ist.
6. Regressions-Smoke: ESC-Leiter, Tab-Wechsel-Guards, Undo — unveraendert.

## Abschluss

Handoff-Eintrag U1 (V-Schritt-Inventur, Groessen-/Positions-Entscheidungen), Commit(s)
`U1: <Teil>` (logische Teilung erlaubt: Tabellen-Auszug je Reiter, Fixierung+Position).
