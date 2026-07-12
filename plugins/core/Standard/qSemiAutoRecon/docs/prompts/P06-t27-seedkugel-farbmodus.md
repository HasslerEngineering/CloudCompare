# P06 — T27: Seed-Kugel-Einfaerbung abschaltbar (Farbmodus-Vorstufe zu T28)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **T27**. Lueckenfueller —
unabhaengig von P01–P05.

## Kontext

T26 (implementiert, abgenommen 2026-07-12) faerbt die Seed-Kugeln nach Fit-Qualitaet
(RMS). T27 macht diese Einfaerbung abschaltbar. Die Roadmap (`docs/Roadmap.md`,
Abschnitt T28) legt fest: T27s Umschalter wird SPAETER zum Farbmodus-Selektor
(Gruppe / RMS / einfarbig / aus) erweitert — T27 ist dessen Vorstufe und muss so
gebaut sein, dass T28 nur Modi ERGAENZT, nicht umbaut.

## Auftrag

1. T26-Mechanik lesen (`SeedVisualizationManager`, `ccSphere::setTempColor()`-Fakt in
   AGENTS.md, T26-Eintraege in der FROZEN Root-Doku nur bei Bedarf).
2. UI: im Reiter-1-Dialog ein ComboBox-Feld "Sphere color mode" (englisch,
   Glossar-konform) mit ZWEI Eintraegen: "Fit quality (RMS)" (Default, heutiges
   T26-Verhalten) und "Uniform". KEIN dritter Modus, keine Persistenz ueber die
   Session hinaus (T28-Territorium). Enum im Code so anlegen, dass T28 Werte ergaenzen
   kann (`enum class SeedSphereColorMode`), Verdrahtung Dialog -> Plugin ->
   `SeedVisualizationManager` ueber genau EINEN Setter.
3. "Uniform" = die neutrale Kugelfarbe von vor T26 (im Code nachschlagen, nicht raten).
4. Moduswechsel wirkt sofort auf ALLE vorhandenen Kugeln (kein Neu-Fit noetig), via
   `setTempColor()` — kein Geometrie-Neuaufbau (Visualisierungs-Fakten AGENTS.md).

## Selbsttest (Sonnet)

- Build + beide Suiten gruen + Install. Falls `SeedVisualizationManager`-Logik ohne
  qCC_db testbar ist (vermutlich nicht — ccSphere-gebunden): kurz pruefen, sonst
  begruendet verzichten.

## Manuelle Pruefung (ins Handoff schreiben)

1. Mehrere Seeds mit unterschiedlicher Fit-Qualitaet setzen/fitten -> Kugeln zeigen
   RMS-Farben (T26, Default unveraendert).
2. Umschalten auf "Uniform" -> ALLE Kugeln sofort einheitlich neutral.
3. Zurueck auf "Fit quality (RMS)" -> RMS-Farben kehren korrekt zurueck (auch fuer
   Seeds, die waehrend "Uniform" gefittet wurden).
4. Neuer Seed im Uniform-Modus -> Kugel erscheint uniform (nicht kurz RMS-gefaerbt).

## Abschluss

Handoff-Eintrag T27 (inkl. Notiz "Farbmodus-Enum vorbereitet fuer T28"), Commit
`T27: Seed-Kugel-Farbmodus (RMS/Uniform) umschaltbar — Vorstufe zum T28-Farbmodus-Selektor`.
