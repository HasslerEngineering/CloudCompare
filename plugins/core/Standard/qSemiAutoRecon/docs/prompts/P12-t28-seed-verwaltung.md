# P12 — T28: Seed-Verwaltung — Gruppierung, Gruppenfarben, Selektions-Sync

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **T28**. Fachliche Grundlage:
`docs/Roadmap.md` Abschnitt "T28" (Kernmerkmale verbindlich). Voraussetzungen im
Bestand: T27-Farbmodus-Enum (`SeedSphereColorMode`, Commit c5d47623) als Andockpunkt,
bestehende Seed-Tabelle im `SeededPlaneDialog`, Multi-Seed-Gruppierungs-Maschinerie,
B31-Signal-Disziplin bei Entity-Entfernungen.

## Entschiedene Design-Fragen (Johannes, 2026-07-13 — nicht neu aufmachen)

- **D12:** Farbzuweisung ueber feste, unterscheidbare **12er-Palette per Dropdown**;
  Farbpicker nur als Sonderweg ("Custom..."-Eintrag am Ende).
- **D13:** Highlight Tabelle->3D als **Selected-State (Bounding-Box)** in Stufe 1
  (nativer CC-Mechanismus, billigster Kandidat; Ring-Overlay/Helligkeit als spaetere
  Ausbaustufe nur als Handoff-Notiz). *Anmerkung: Roadmap-D13 hatte keinen markierten
  Default; "erste Kandidatenoption" wurde von der Planungsebene als Default interpretiert
  und von Johannes pauschal freigegeben — bei Widerspruch in der Abnahme ist das eine
  Ein-Stellen-Aenderung.*

## Pflicht-V-Schritt vor der Umsetzung (Ergebnis ins Handoff)

**Persistenz-Frage klaeren:** Die Roadmap verlangt "Gruppenzuordnung + Farbe in den
Seed-Metadaten — muss den .bin-Roundtrip ueberleben (V82)". ABER: Seeds/`SeedRegion`
leben transient im `SeedManager` (V70a-Fakt), nur Ergebnis-`ccPlane`s werden persistent.
Kartieren: Was kann wo ueberleben? Erwartetes Ergebnis (verifizieren): Gruppen-ID +
Gruppenfarbe als Metadaten auf den ERGEBNIS-Entities (kMeta-Keys, T15-Muster) —
persistent; die Live-Seed-Gruppierung selbst bleibt sessiongebunden. Widerspricht die
Code-Realitaet dieser Aufteilung grundlegend: STOPP-Konvention (Optionen + Empfehlung,
Doku-Commit, Ende).

## Auftrag (nach V-Schritt)

1. **Seed-Tabelle erweitern** (bestehende Tabelle umbauen, keine zweite): Spalten
   mindestens Seed-ID, Gruppe, Farb-Swatch (eigene Spalte, Qt-Standardmechanik),
   Punktzahl, RMS. Bestehende Spalten/Sortierung respektieren.
2. **Umgruppieren:** Mehrfachauswahl in der Tabelle -> Aktion "Assign group"
   (bestehende oder neue Gruppe). Loest Refit der betroffenen Flaechen ueber die
   VORHANDENE Multi-Seed-Maschinerie aus. Undo-faehig ueber den bestehenden
   Undo-Stack (Snapshot-Muster); Entity-Ersetzungen laufen ueber die instrumentierten
   Removal-Methoden (B31-Signal bleibt intakt).
3. **Gruppenfarben:** 12er-Palette (fest, im Code benannt, farbfehlsichtstauglich
   unterscheidbar) per Dropdown je Gruppe + "Custom..."-Picker (D12). Seed-Kugeln im
   3D tragen die Gruppenfarbe, WENN der T27-Farbmodus auf neuem Modus "Group" steht:
   `SeedSphereColorMode` um `Group` erweitern (T27 wurde genau dafuer vorbereitet;
   ComboBox-Eintrag "Group colour" ergaenzen). RMS-/Uniform-Modi unveraendert.
4. **Selektions-Sync Tabelle->3D (D13, Stufe 1):** in der Tabelle markierte Seeds
   setzen den Selected-State ihrer Kugel-Entities (Bounding-Box-Hervorhebung),
   Abwaehlen hebt ihn auf. Rueckrichtung (3D-Klick -> Tabellenzeile) NICHT bauen
   (Roadmap: "billige Ausbaustufe mitdenken" = nur Handoff-Notiz).
5. **Persistenz gemaess V-Schritt-Ergebnis** (erwartet: kMeta-Keys auf Ergebnis-Planes;
   Keys dokumentieren — X0-Schnittstellen-Dokument wird sie referenzieren).
6. Glossar/englische UI-Strings; kein Scope-Creep (keine Seed-Move/Brush-Features —
   das sind die dokumentierten Backlog-TODOs).

## Selbsttest (Sonnet)

- Bestandssuiten gruen (12/65/8). Gruppierungs-/Palettenlogik, die ohne qCC_db testbar
  ist (z. B. Palette-Zuordnung, Gruppen-Neuvergabe-Regeln im SeedManager), mit Tests
  abdecken — `SeedManager` ist Datenhaltung und sollte testbar sein; sonst begruendet
  verzichten.

## Manuelle Pruefung (ins Handoff schreiben)

1. Mehrere Seeds setzen, Tabelle zeigt neue Spalten inkl. Swatch.
2. Zwei Seeds markieren -> "Assign group" auf neue Gruppe -> Refit laeuft, Flaechen
   entsprechen der neuen Gruppierung; Undo stellt den vorherigen Zustand her.
3. Gruppenfarbe per Dropdown aendern -> Swatch + (im Group-Farbmodus) Kugeln folgen
   sofort; T27-Modi RMS/Uniform unveraendert schaltbar.
4. Tabellen-Mehrfachauswahl -> Kugeln zeigen Bounding-Box-Highlight; Abwahl entfernt es.
5. Keep Results -> .bin speichern -> laden: Gruppen-/Farb-Metadaten auf den
   Ergebnis-Planes vorhanden (Properties-Panel "Meta data").
6. Regressions-Smoke Reiter 1 (Capture, Fit, Remove Seed, Tab-Wechsel-Guard).

## Abschluss

Handoff-Eintrag T28 (V-Schritt-Ergebnis, Persistenz-Aufteilung, Palette, D13-Stufe-1),
Commit(s) `T28: <Teil>` (logische Teilung erlaubt: Tabelle/Gruppierung, Farben/3D-Sync,
Persistenz).
