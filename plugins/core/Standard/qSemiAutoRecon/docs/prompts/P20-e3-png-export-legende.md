# P20 — E3: PNG-Export des Viewports mit CAE-Farblegende (Reiter 3)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **E3**.
Nutzeranforderung (Johannes, 2026-07-20): Nach der Abstandsanalyse den aktuellen Viewport
als Bild exportieren — MIT einer Skala, was die Farben bedeuten, "wie man es aus
CAE-Software kennt".

## Verbindliche Entscheidungen (Johannes, 2026-07-20 — nicht neu aufmachen)

- **Eigene CAE-Legende** (Entscheidung gegen die eingebaute CC-Farbskala): Die Legende wird
  nachträglich per QPainter ins exportierte Bild gezeichnet — vertikaler Farbbalken, der
  die tatsächlich angezeigte SF-Farbrampe reproduziert, Titel (SF-Name, z. B.
  "SASR_Deviation"), Einheit **mm**, Min/0/Max-Ticks (bei symmetrischer Skala), Datum.
  Position: rechter Rand mit Abstand, Größe skaliert mit der Bildauflösung.
- Auflösung: Spinbox/Combo "Image scale" (1x-4x, Default 2x) neben dem Export-Button.

## Auftrag

1. **Button "Export image..."** im Evaluation-Reiter (`Evaluation/src/EvaluationDialog.cpp`),
   aktiviert erst nach einem erfolgreichen Compute-Lauf (gleiches Enable-Muster wie
   "Export CSV..."). B38-Lektion: jedes neue Widget sofort in ein Layout; U1: Reiter-Layout
   ist SetFixedSize — kompakt bleiben.
2. **Viewport-Render:** aktives 3D-Fenster über die ccMainAppInterface beziehen und mit
   der CC-API hochauflösend rendern — API VERIFIZIEREN, nicht raten (Kandidaten:
   `ccGLWindowInterface::renderToFile()` / `renderToImage()` mit Zoom-Faktor; Präzedenzfälle
   in qCC/plugins suchen). Der Render enthält die Szene WIE ANGEZEIGT (inkl. SF-Färbung).
3. **Legende zeichnen — KORREKTHEITS-PFLICHT (Review-Befund 2026-07-20):** Der Farbbalken
   darf die Rampe NICHT nachbauen (kein eigener Verlauf, keine hartkodierten Farben) —
   er MUSS durch SAMPLING derselben `ccColorScale`-Instanz entstehen, mit der die Wolke
   tatsächlich gerendert wird (Kandidat `ccColorScale::getColorByRelativePos()`, API
   verifizieren), inklusive der AKTUELLEN Anzeige-Parameter des SFs (displayRange/
   saturation, symmetrische Skala aus E1 `setSymmetricalScale(true)`). Begründung: Eine
   selbst nachgebildete Legende kann von der echten Färbung abweichen — ein PNG mit
   falscher Skala in einem Kundenreport ist der schlimmste Fehlertyp (unsichtbar für den
   Ersteller, folgenreich beim Leser). Tick-Werte in mm (DxfUnits-Faktor, Projekteinheit
   Meter). Die Tick-/Wertberechnung als kleine CC-/Qt-freie Funktion schneiden (testbar in
   EvaluationEngineTests), das QPainter-Zeichnen selbst ist UI und bleibt untestbar
   (begründen wie üblich).
4. **Dateidialog** (PNG, Default-Name mit Datum), Erfolg/Fehler in Statuszeile + `ccLog`.
5. Kein Scope-Creep: keine Batch-Exports, keine Report-Vorlagen — Ideen ins Handoff.

## Selbsttest (Sonnet)

Build + alle Suiten grün (26 / 102 / 15 + neue Tick-Tests). Tick-Berechnung: symmetrischer
Bereich, unsymmetrischer Bereich, Extremwerte (sehr klein/groß), mm-Formatierung.

## Manuelle Prüfung (ins Handoff schreiben)

1. Compute distances → "Export image..." → PNG enthält die Szene im aktuellen Blickwinkel
   PLUS rechts eine Legende mit Farbbalken, mm-Ticks und SF-Name; Farben im Balken
   entsprechen sichtbar der Wolkenfärbung.
2. Image scale 1x vs 4x: 4x-Bild ist entsprechend größer/schärfer, Legende skaliert mit.
3. Vor dem ersten Compute ist der Button deaktiviert.
4. Skala im Bild stimmt mit den Werten der Kennzahlen-Tabelle überein (Max-Wert plausibel).
5. **Farb-Identitäts-Check (Pflicht):** einen Punkt mit bekanntem SF-Wert in der Szene
   suchen (z. B. Max-Abweichung) — seine Farbe im Bild muss der Balkenfarbe an der
   entsprechenden Tick-Position entsprechen (Pipetten-Vergleich im Bildbetrachter reicht).
   FEHLSCHLAG: sichtbare Abweichung zwischen Wolkenfarbe und Legendenfarbe bei gleichem Wert.
6. Farbrampe in CC umschalten (andere ColorScale wählen) + erneut exportieren: Legende folgt
   der neuen Rampe automatisch (Beleg fürs Sampling statt Nachbau).
7. B38-Check: kein Geister-Widget in Reiter 3.

## Abschluss

Handoff-Eintrag E3 + Commit `E3: PNG-Export mit CAE-Farblegende (Reiter 3) — <Kurzbefund>`.
