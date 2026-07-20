# xSeriesPlan — SolidWorks-Export (X-Serie, IN qSemiAutoRecon)

Angelegt: 2026-07-20 als Umzug des früheren `qCadExport`-Satellitenplans (Nutzerentscheidung
Johannes, 2026-07-20: **D2 revidiert** — die X-Serie wird IN qSemiAutoRecon integriert;
fork-first-Strategie, für einen späteren Upstream-PR wird nach Absprache weggelassen/
vereinzelt, was zu viel ist). Der alte Satellitenplan ist mit diesem Commit gelöscht;
Historie in git.

Status: **nicht begonnen — ab sofort startbar** (alle Voraussetzungen erfüllt).

## 1. Was die Integration auflöst (Review-Befunde 2026-07-20)

- **X0 (Scaffold + Schnittstellen-Dokument): ENTFÄLLT.** Kein Plugin-Gerüst nötig; die
  Schnittstellen-Dokument-Rolle hat `docs/metadataKeys.md` (R20) bereits übernommen —
  sie bleibt Pflichtlektüre/Pflegeobjekt für alle Serien.
- **X3 (DXF-Durchreiche): ENTFÄLLT.** Der DXF/CSV-Export IST im Plugin (R13/R19, Reiter 2)
  und durchläuft bereits Global Shift → S2-WorkingFrame → mm. X1 ergänzt dort nur die
  SolidWorks-Orientierung. Kein Link-/Kopier-Problem mehr.
- **X2 (Punktwolken-Export): EINGEDAMPFT** (ROI-Befund: CC exportiert Wolken nativ als
  ASCII/PLY/E57 inkl. Subsampling-Werkzeugen). Es bleibt nur: X1 erzeugt die transformierte
  KOPIE, gespeichert wird mit CC-Bordmitteln. **D3 damit aufgelöst** (kein eigenes
  Zielformat zu entscheiden).

## 2. X1 — SolidWorks-Vorbereitung (der verbleibende Kern-Task)

**Nutzen:** Ersetzt den manuellen Ablauf: Skalierung ×1000 (m→mm) + Orientierungsmatrix
(Z-hoch → Y-hoch) vor dem SolidWorks-Import.

**Umfang:**

1. **DXF/CSV-Pfad (Reiter 2):** Neue Export-Option "SolidWorks orientation (Y-up)" —
   Achstausch Z→Y als zusätzlicher Schritt NACH dem WorkingFrame, VOR/mit der bestehenden
   mm-Umrechnung (R19 liefert mm bereits; verifizieren, dass NUR der Achstausch fehlt).
   Pipeline-Doku im Handoff fortschreiben: Global Shift → Frame → SolidWorks-Matrix →
   Einheiten.
2. **Wolken-Pfad:** Button "Prepare copy for SolidWorks": selektierte Wolke(n) werden ALS
   KOPIE transformiert (×1000 + Y-up + aktives WorkingFrame), Original unangetastet
   (Leitplanke 0.4); Kopie klar benannt (`<name>_SolidWorks`). Speichern übernimmt der
   Nutzer mit CC-Bordmitteln (ASCII/E57/…, ggf. nach CC-nativem Subsampling).
3. **Presets:** Transformationsmatrix als benanntes, editierbares Preset (Default:
   scale 1000, Achstausch Z→Y; weitere Ziel-CAD möglich) — Ablage im BESTEHENDEN
   S0-`PluginConfig`/`config.json` (eigener Block, `docs/config.md` pflegen). Kein neuer
   Mechanismus.
4. **Präzisions-V-Schritt (Pflicht, VOR Implementierung):** CC hält Koordinaten als
   float + Global Shift; ×1000 auf große TLS-Landeskoordinaten ohne Shift-Behandlung
   zerstört die mm-Genauigkeit. Verhalten von Global Shift bei Skalierung am Code klären;
   Abnahme mit ECHTEN TLS-Koordinaten (analog R13-P2).
5. **UI-Ort** (bei Spec festlegen, kleine Entscheidung): Export-Gruppe Reiter 2 erweitern
   vs. eigene "CAD Export"-Gruppe. Kein vierter Reiter nötig, solange es zwei Controls sind.

## 3. X4 — IFC-Export (ZURÜCKGESTELLT, D4 unverändert)

Trigger: erster BIM-pflichtiger Auftrag. Keine Architekturvorleistung.

**STEP-Hinweis:** STEP bleibt ein EXTERNES Konverter-Tool (D8/G3: CSV/JSON → Python/OCC →
STEP); es erhält bereits Frame-/X1-transformierte Daten und braucht keine eigene KS-Logik.

## 4. Konsequenzen für andere Serien

- **G-Serie (qFloorPlan):** Referenz "X3-Schicht" ist obsolet — G2 exportiert über die
  qSemiAutoRecon-Export-Schicht; die NUTZUNGSFORM (gemeinsame Lib vs. Datenstrom, da
  qFloorPlan ein Satellit ohne Plugin-Link bleibt) ist VOR G2 zu entscheiden
  (im qFloorPlan-Plan vermerkt).
- **K-Serie (qTargetMarker):** "Durchreiche an qCadExport" heißt jetzt: optionale Nutzung
  der X1-Transformation aus qSemiAutoRecon — weiterhin NUR über DB-Tree-Konventionen,
  die Upstream-Fassung von qTargetMarker bleibt ohne diese Kopplung voll funktionsfähig.
- **Upstream-PR-Zuschnitt:** X1 ist SolidWorks-spezifisch und im PR voraussichtlich
  wegzulassen — die Integration ist bewusst so geschnitten (Option + Button + Preset-Block),
  dass sie sich chirurgisch entfernen/vereinzeln lässt.
