# Sonnet-5-Umsetzungsprompts (Stand 2026-07-12)

Jede Datei `P0x-*.md` ist ein eigenstaendiger Auftrag fuer eine Umsetzungs-Session
(Modell: Sonnet 5). Erstellt von der Planungsebene nach der kombinierten manuellen
Abnahme vom 2026-07-12 (Befunde B30/B31/B32, R17) und `docs/Roadmap.md`.

## Gemeinsame Regeln (gelten fuer JEDEN Prompt, dort nicht wiederholt)

1. **Zuerst lesen:** `AGENTS.md` (Repo-Root, inkl. Build-Recipe), `docs/projectPlan.md`,
   `docs/session-handoff.md` Abschnitt "Aktueller Stand (2026-07-12...)" sowie die im
   Prompt genannten Detailabschnitte. Arbeitsregeln aus AGENTS.md gelten uneingeschraenkt
   (insb. Regel 7: keine Aenderungen an `libs/`/`qCC/`; Regel 8: Doku-Fakten verifizieren
   statt anzweifeln; Regel 9: Kontextbudget).
2. **Build-Nachweis:** Nach der Aenderung `cmake --build ... --parallel` gruen,
   `SeededPlanePluginTests` (12) und `qPlaneRelationsTests` (58, ggf. plus neue) gruen,
   `cmake --install`. Stale-DLL-Check laut AGENTS.md.
3. **Selbst testen, was testbar ist:** Engine-/Logik-Aenderungen bekommen Unit-Tests in
   der bestehenden Test-Infrastruktur. UI-/Interaktionsverhalten ist NICHT automatisiert
   testbar -- dafuer gilt Punkt 4.
4. **Nutzer-Testbeschreibung ist Pflicht-Deliverable:** Am Ende jeder Session einen
   praezisen, abhakbaren Abschnitt "Manuelle Pruefung (P-Liste)" ins
   `session-handoff.md` schreiben: WAS in qCC zu tun ist, WAS zu sehen sein muss,
   WAS ein Fehlschlag bedeuten wuerde. Kurz, konkret, keine Prosa.
5. **Handoff pflegen:** `session-handoff.md` um einen Eintrag zum Task ergaenzen
   (erledigt/Befunde/offene Punkte). Neue API-Erkenntnisse zusaetzlich in AGENTS.md.
6. **Commit am Session-Ende (Pflicht):** mindestens ein Commit, Message-Format
   `<TaskNr>: <was und warum>` (z. B. `B30: ...`). Bei einem STOPP-Ausgang (s. u.)
   wird der Analysestand/die Doku committet -- niemals ohne Commit enden.
7. **STOPP-Konvention:** Wenn ein Prompt einen STOPP-Punkt definiert und dessen
   Bedingung eintritt, KEINE eigenmaechtige Design-Entscheidung: Befund + nummerierte
   Optionen + Empfehlung ins Handoff, Doku committen, Session beenden.
8. **Kein Scope-Creep.** Ideen ins Handoff, nicht in den Code.

## Reihenfolge und Abhaengigkeiten

| # | Datei | Task | Abhaengig von | Art |
|---|---|---|---|---|
| P01 | `P01-b30-tabswitch-statusmessage.md` | B30: fehlende Statuszeile Tab-Wechsel Reiter 1 | -- | Bugfix, klein |
| P02 | `P02-b31-crosstab-undo.md` | B31: Undo Reiter 1 beeinflusst Reiter 2 | -- | Untersuchung + Fix |
| P03 | `P03-r17-dbtree-collapse.md` | R17: Facets im DB-Tree zugeklappt | -- | UX, klein |
| P04 | `P04-r18-autoedges-entfernen.md` | R18/B32: Auto-Schnittlinien raus, stale Corner-Marker | P02 empfohlen (Undo-Pfade) | Design-Aenderung + V-Schritt |
| P05 | `P05-b28-doppelter-resultsroot.md` | B28: doppelter Results-Root nach Projekt-Laden | -- | Bugfix (V82-basiert) |
| P06 | `P06-t27-seedkugel-farbmodus.md` | T27: Seed-Kugel-Einfaerbung abschaltbar | -- | Feature, klein (Lueckenfueller) |
| P07 | `P07-e1a-engine-punkt-in-kontur.md` | E1a: `isPointInsideConvexPolygon()` + Tests | -- | Engine + Tests |
| P08 | `P08-e1b-scoping-scalarfield.md` | E1b: Re-Scoping + Deviation-SF | P07 | Kern-Feature |
| P09 | `P09-e1c-evaluation-ui.md` | E1c: Evaluation-Reiter UI, Kennzahlen, CSV | P08 | UI-Feature |
| P10 | `P10-r16-bohrungsmarker.md` | R16: Bohrungsmarker (Spec von Johannes 2026-07-13) | P01-P09 erledigt | Feature, mittel |
| P11 | `P11-r19-dxf-einheiten.md` | R19/B33: DXF in mm + $INSUNITS (SolidWorks-Faktor-39-Befund) | -- (vor P10 sinnvoll) | Bugfix, klein |
| P12 | `P12-t28-seed-verwaltung.md` | T28: Seed-Gruppierung/-Farben/Sync (D12/D13 entschieden) | T27 (erledigt) | Feature, mittel |
| P13 | `P13-b34-kugel-rms-farbe-capture.md` | B34: RMS-Farbe aktualisiert waehrend Capture nicht | T26/T27 (erledigt) | Bugfix, klein |
| P14 | `P14-u1-fenster-geometrie.md` | U1: Fenster fix, Tabellen als Bedarfsfenster, Default-Position | vor P12 sinnvoll (Tabellen-Umbau) | UX, mittel |
| P15 | `P15-b34a-kugel-farbe-nachbefund.md` | B34a: RMS-Farbe wirkt trotz B34 nicht (Repaint/Mapping) | B34 (9508b93d) | Bugfix |
| P16 | `P16-b35-markhole-keine-geometrie.md` | B35: Mark Hole erzeugt keine Geometrie | R16 (P10) | Bugfix |
| P17 | `P17-e2-min-distanz-sf.md` | E2: SF = Abstand zur naechsten Flaeche (Min je Punkt) | E1 (P07-P09) | Feature, klein |
| P18 | `P18-b34b-b36-farbe-absolut-sf-refresh.md` | Batch: B34b (absolute RMS-Schwellen) + B36 (SF-Refresh) | B34a, E2 | Bugfixes |
| P19 | `P19-b37-absturz-dialog-schliessen.md` | B37: Absturz beim Dialog-Schliessen (Teardown-Pfad) | B34a/U1/E1c/B31 | Bugfix, KRITISCH |
| P20 | `P20-e3-png-export-legende.md` | E3: PNG-Export Viewport + CAE-Farblegende (Reiter 3) | E1/E2 (erledigt) | Feature, klein-mittel |
| P21 | `P21-e4-lot-abweichung.md` | E4: Lot-Abweichungs-SF + Ideal-Facetten (Reiter 3) | E1/E2 (erledigt); P20-Synergie beachten | Feature, mittel |
| P22 | `P22-r20-topologie-persistenz.md` | R20: Kanten-/Ecken-Topologie .bin-fest + metadataKeys.md | -- (Voraussetzung fuer G-Serie/X0) | Infrastruktur, mittel |

Empfohlene Ausfuehrung: P01 -> P02 -> P03 -> P04 -> P05 -> P06 -> P07 -> P08 -> P09,
strikt sequentiell im selben Working Tree (Build muss nach jedem Prompt gruen sein).

## Bewusst NICHT promptbar (Stand 2026-07-12)

- ~~R16 Bohrungsmarker~~ — Spec am 2026-07-13 von Johannes geliefert (vier Kernfragen
  beantwortet), jetzt promptbar als P10.
- **S1/S2:** brauchen laut Roadmap die R13-SolidWorks-Abnahme-Empirie (Toleranz-Defaults).
  Stand 2026-07-13: R13-P1 lieferte zuerst den Einheiten-Befund B33 (-> P11/R19); die
  eigentliche mm-Genauigkeits- und Winkel-Empirie ist erst NACH R19 erhebbar.
- ~~T28~~ — D12/D13 am 2026-07-13 entschieden, jetzt promptbar als P12.
- **X-/G-/K-Serien:** eigene Plugins, offene D-Entscheidungen, eigener Doku-Satz noetig.
- **Upstream-RFC:** Nutzer-Task (GitHub Discussion), kein Code.
