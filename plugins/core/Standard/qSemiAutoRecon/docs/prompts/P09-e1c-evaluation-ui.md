# P09 — E1c: Evaluation-Reiter — UI, Kennzahlen-Tabelle, CSV-Export

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **E1c**. Setzt P08 (E1b)
voraus. Verbindlicher Rahmen: `projectPlan.md` "Evaluation-Reiter: fachlicher Rahmen"
— insbesondere die Abgrenzung: KEINE allgemeine Distanz-Konfigurations-UI, kein
Duplizieren von CC-Bordmitteln. Der Reiter macht genau: Scoping + Aggregation.

## Auftrag

1. **Reiter-3-Inhalt** (ersetzt den Platzhalter in `SemiAutoReconDialog`): eigenes
   Dialog-Widget im Muster der beiden Bestands-Tabs (eigene Klasse unter `Evaluation/`,
   Einbettung ueber den Wrapper analog `embedSeededPlanesTab()`/`embedTrimRelationsTab()`
   — `qSemiAutoReconPlugin` bekommt einen dritten Controller ODER der Wrapper bedient
   den Tab direkt; Entscheidung nach Lektuere der Wrapper-Struktur treffen und im
   Handoff begruenden. Beachte das `...EverEmbedded`-Flag-Muster und den
   `onDialogAboutToClose()`-Randfall!).
2. **UI-Elemente (minimal, englisch, Glossar):**
   - Facet-Quelle: die AKTUELLE DB-Selektion beim Klick (Facets/Planes via
     `PlanarEntityAdapter`-Logik erkennen) — KEINE eigene Facet-Verwaltungsliste.
   - Parameter: "Max distance" (DoubleSpinBox, Meter, Default 0.05) —
     sonst NICHTS (Abgrenzung!).
   - Button "Compute distances".
   - Kennzahlen-Tabelle: Zeile je Facet — Name, Point count, RMS, Mean, Max.
   - Warnschwelle: eine zweite DoubleSpinBox "Warn if RMS >" (Default 0.01); Zeilen
     darueber werden eingefaerbt (Qt-Standard, z. B. Hintergrund) — KEINE eigene
     Farbskalen-UI.
   - Button "Export CSV" (QFileDialog; Spalten = Tabellenspalten + Facet-UID;
     Dezimalpunkt, UTF-8 — Konventionen des bestehenden CSV-Companions in
     `DxfCsvBuilder` pruefen und uebernehmen, NICHT dessen Code duplizieren, wenn ein
     Helfer wiederverwendbar ist).
3. **Verdrahtung:** Button ruft die P08-Pipeline je selektiertem Facet; SF-Anzeige
   auf der Quellwolke passiert in der Pipeline (V70c-Muster). Statuszeile nach Lauf:
   "Evaluated N facets against M points." o. ae. (Glossar).
4. **Tab-Wechsel-Guard:** Der Evaluation-Reiter hat KEINEN Interaktionsmodus (nur
   Buttons, kein Picking) — verifizieren, dass beim Tab-Wechsel nichts haengen kann;
   falls doch ein Modus entsteht: NICHT bauen, Rahmen verletzt, STOPP + Handoff.
5. **Fehlerpfade:** leere Selektion / Selektion ohne Facets -> Statuszeilen-Meldung,
   kein Dialog-Spam; Quellwolke nicht gefunden -> Meldung je Facet in der Tabelle
   (Point count 0) statt Abbruch des Gesamtlaufs.
6. `projectPlan.md`: Evaluation-Abschnitt von "geplant" auf "implementiert (E1a-E1c)"
   heben, Platzhalter-Erwaehnungen (auch AGENTS.md M2-Hinweis "dritter Reiter noch
   Platzhalter") korrigieren.

## Selbsttest (Sonnet)

- Build + ALLE Suiten gruen (inkl. P07/P08-Tests) + Install.
- CSV-Baustein: falls als reine String-/Format-Logik geschnitten, Unit-Test ergaenzen
  (Zahlformat, Header, Sonderzeichen im Facet-Namen).

## Manuelle Pruefung (ins Handoff schreiben — DER E1-Gesamtnachweis)

1. Durchstich: Reiter 1 Ebene extrahieren -> Reiter 2 trimmen -> getrimmtes Facet
   selektieren -> Reiter 3 "Compute distances".
2. Erwartet: Quellwolke zeigt `SASR_Deviation`-SF, symmetrische Farbskala um 0;
   NUR Punkte im Facet-Scope gefaerbt, Rest NaN/grau. Getrimmter Bereich traegt KEINE
   Werte (P3-Kriterium: aktuelle Kontur zaehlt).
3. Tabelle zeigt plausible Kennzahlen; RMS-Warnfaerbung bei kleiner Schwelle sichtbar.
4. Zweiter Lauf mit ANDERER Facet-Auswahl: alte Scope-Punkte sind wieder NaN
   (voller Reset, keine Additiv-Reste).
5. CSV exportieren, in Editor/Excel oeffnen: Spalten korrekt, Werte wie Tabelle.
6. Tab-Wechsel-Matrix kurz gegenpruefen (kein neuer Interaktionsmodus, nichts haengt).
7. Fehlerpfad: nichts selektiert -> saubere Meldung, kein Crash.

## Abschluss

Handoff-Eintrag E1c + Doku-Updates (projectPlan, AGENTS.md-Platzhalterhinweis), Commit
`E1c: Evaluation-Reiter — Facet-Kennzahlen, SASR_Deviation-Anzeige, CSV-Export (E1 abgeschlossen)`.
