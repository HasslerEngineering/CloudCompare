# zSeriesPlan — Zylinder-Fitting (Z-Serie, Langfrist, IN qSemiAutoRecon)

Angelegt: 2026-07-20 (Planungsebene, Auftrag Johannes). Status: **nicht begonnen, bewusst
Langfrist**. Verbindliche Grob-Spec: `docs/Roadmap.md`, Abschnitt 7 (Phase 5 — Z-Serie).

**Einordnung:** Die Z-Serie ist KEIN Satellitenplugin — sie gehört laut Roadmap in
qSemiAutoRecon selbst (Reiter 1, Seed-basiert). Dieser Plan liegt deshalb hier und nicht in
einem eigenen Plugin-Ordner.

## 1. Zweck

Größter strategischer Hebel (Rohre, Geländer, Stützen), aber teuerste Architekturänderung:
die gesamte Relations-/Trim-Maschinerie (Reiter 2) ist ebenenzentriert.

## 2. Startbedingungen (VOR der ersten Umsetzungs-Session prüfen)

1. **Upstream-RFC gepostet und Feedback eingegangen** (Roadmap Phase 1.4 — Nutzer-Task;
   der RFC nennt die Z-Serie explizit als "future scope", damit Reiter-Schnitt und
   Datenmodell sie nicht verbauen).
2. E1/E2-Evaluation abgenommen (erledigt seit 2026-07-13).
3. Konkreter Projektbedarf (Rohre/Stützen in einem echten Auftrag) — die Roadmap koppelt
   die Spezifikation bewusst daran.

## 3. Erste Ausbaustufe Z1 (bewusst klein — mehr ist NICHT festgelegt)

- Seed-basiertes Zylinderwachstum auf Reiter 1 (Analogie zum Ebenen-Seed-Workflow:
  Capture-Geste, Dwell-Analyse, Radius-Vorschau — bestehende UX-Muster wiederverwenden).
- Ausgabe: Achse + Radius + Länge je Zylinder (benannte Entity, Metadaten-Konvention im
  Stil der `kMeta*`-Keys; ins X0-Schnittstellen-Dokument aufnehmen, sobald es existiert).
- Export: DXF-Achslinien über die bestehende R13/R19-Export-Schicht (inkl. S2-Arbeits-KS,
  das die Export-Pipeline ohnehin durchläuft).
- **KEINE Trim-/Relations-Integration in Stufe 1** — Zylinder bleiben eigenständige
  Ergebnisse neben den Ebenen.

## 4. Architektur-Vorgaben (aus den bestehenden Konventionen)

- Zylinder-Fit-Engine CC-/Qt-frei (Muster `PlaneFitter`/`RegionGrower`), Tests im
  `SeededPlanePluginTests`-Executable mit synthetischen Zylinder-Wolken
  (`SyntheticClouds.h` erweitern).
- Kandidat für die Fit-Mathematik: Least-Squares-Zylinderfit (Achse via PCA-Initialisierung
  + Gauss-Newton-Verfeinerung) — Entscheidung mit V-Schritt/Optionen in der ersten Session,
  CCCoreLib-Bestand vorher prüfen (nicht neu bauen, was CC schon kann).
- Seed-Verwaltung (T28-Tabelle) und Farbmodi (T27) müssen Zylinder-Seeds mittragen oder
  sauber ausschließen — VOR Umsetzung entscheiden, nicht implizit.
- S0-Config: neue Grenzwerte (z. B. Radius-Toleranz) als `seededPlanes`- oder eigener
  `cylinders`-Block in `config.json` (docs/config.md pflegen).

## 5. Dahinter (ausdrücklich UNSPEZIFIZIERT, nur Merkliste)

Systemlinien-/Achsmodell aus Facet-Paaren, Profil-Matching (HEB/IPE/…), 2D-Schnitte aus dem
Facet-Modell, DXF-Bemaßungsexport, Toleranzbewertung nach DIN 18202/EN 1090 als
E1-Ausbaustufe. Aufnahme in die Roadmap erst bei konkretem Projektbedarf.
