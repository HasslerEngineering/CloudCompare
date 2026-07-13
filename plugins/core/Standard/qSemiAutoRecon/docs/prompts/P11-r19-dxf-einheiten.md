# P11 — R19: DXF-Export-Einheiten (Befund B33, SolidWorks-Import ~39x zu klein)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **R19** (Befund **B33**).

## Befund (Johannes, 2026-07-13, R13-P1-Abnahme in SolidWorks)

In SolidWorks importierte DXF-Linien sind ~38,8x zu klein (gemessen 124,44 mm statt
4828 mm). In LibreCAD stimmen die Masse. SolidWorks bietet beim Import KEINEN
Skalierungsfaktor an.

## Diagnose der Planungsebene (verifizieren)

`DxfExporter.cpp` schreibt Koordinaten ROH in Projekteinheit **Meter** und nutzt
`dxf.writeHeader(*dw)` (dxflib-Default) **ohne `$INSUNITS`-Headervariable** — die Datei
ist einheitenlos. LibreCAD zeigt die Rohzahlen an bzw. laesst die Einheit waehlen
("passt"). SolidWorks interpretiert einheitenlose DXF nach Vorlagen-Default — bei
Zoll-Interpretation von Meter-Werten: 4,828 Einheiten -> 4,828 in = 122,6 mm; der
theoretische Faktor Meter->Zoll ist 39,37, der gemessene 38,8 (Abweichung plausibel
Mess-/Nennmass-Toleranz). **Wurzelursache: Meter-Rohwerte + fehlende Einheitendeklaration.**

## Auftrag

1. **V-Schritt (kurz):** Verifizieren, was `DxfExporter` exakt schreibt (Rohwerte,
   Header-Variablen; dxflib-API fuer `$INSUNITS` pruefen — `writeVariableInt`/
   Header-Hook). Zusaetzlich DOKUMENTIEREN (nicht fixen, falls nicht trivial
   ko-lokalisiert): Wie geht der Export aktuell mit Global Shift um (lokale vs. globale
   Koordinaten)? Das ist die R13-P2-Baustelle — Befund ins Handoff, eigener Task falls
   noetig.
2. **Fix:** DXF-Export schreibt kuenftig **Millimeter** (Skalierung x1000 ausschliesslich
   im Schreibpfad — Datenstrom-Transformation, NIEMALS Mutation der Szene, Roadmap-
   Leitplanke 0.4) UND deklariert `$INSUNITS = 4` (mm) im Header. Die mm/Meter-Konstante
   an GENAU EINER Stelle isolieren (dieselbe Isolations-Konvention wie die R16-Konstante;
   falls P10/R16 bereits umgesetzt ist: DIESELBE Konstante verwenden, nicht duplizieren).
   Alle Layer konsistent (OUTLINES, EDGES, CORNERS, kuenftig HOLES).
3. **CSV-Companion bleibt in Metern** (dokumentierte Entscheidung: CSV ist
   Datengrundlage, keine CAD-Zeichnung; Einheit im Handoff und — falls vorhanden — im
   CSV-Header-Kommentar klarstellen). Keine stillschweigende CSV-Formataenderung.
4. `projectPlan.md`: kurzer Eintrag beim Export (DXF = mm + $INSUNITS, CSV = m, R19).

## Selbsttest (Sonnet)

- Bestehende DxfCsvBuilder-/Engine-Tests gruen (12/65/8 + ggf. weitere).
- Wenn der Skalierungs-Schreibpfad testbar geschnitten ist (reine Wert-Transformation):
  kleinen Test ergaenzen (bekannte Laenge Meter -> mm im Output).
- DXF-Textausgabe einer Mini-Szene stichprobenartig selbst pruefen (Datei ist ASCII):
  `$INSUNITS`-Gruppe vorhanden, Koordinaten x1000.

## Manuelle Pruefung (ins Handoff schreiben)

1. Szene mit bekanntem Referenzmass (z. B. die 4828-mm-Kante) exportieren.
2. SolidWorks-Import: Masse stimmen in mm (Referenz messen), kein Faktor ~39 mehr.
3. LibreCAD-Gegenprobe: Masse stimmen weiterhin (jetzt als mm-Werte).
4. CSV: Werte unveraendert in Metern.

## Abschluss

Handoff-Eintrag R19/B33 (Wurzelursache, Fix, Global-Shift-Befund aus V-Schritt), Commit
`R19: DXF-Export in mm + $INSUNITS-Deklaration — SolidWorks interpretiert einheitenlose Meter-DXF als Zoll (B33)`.
