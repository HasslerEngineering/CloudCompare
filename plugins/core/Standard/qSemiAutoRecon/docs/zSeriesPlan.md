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

## 3. Erste Ausbaustufen (Profil-Scope: Nutzeranforderung 2026-07-20)

Die Z-Serie deckt DREI Profilklassen ab; Reihenfolge Z1a/Z1b bei der Spezifikation
festlegen (beide gehören zur ersten Ausbaustufe, Z3 ausdrücklich später):

### Z1a — Runde Profile (Zylinder)

- Seed-basiertes Zylinderwachstum auf Reiter 1 (Analogie zum Ebenen-Seed-Workflow:
  Capture-Geste, Dwell-Analyse, Radius-Vorschau — bestehende UX-Muster wiederverwenden).
- Ausgabe: Achse + Radius + Länge je Zylinder (benannte Entity, Metadaten-Konvention im
  Stil der `kMeta*`-Keys; in `docs/metadataKeys.md` aufnehmen — das Schnittstellen-Dokument
  existiert seit R20, X0 ist entfallen).
- Export: DXF-Achslinien über die bestehende R13/R19-Export-Schicht (inkl. S2-Arbeits-KS,
  das die Export-Pipeline ohnehin durchläuft).

### Z1b — Rechteckprofile (z. B. Holzbalken im Dachstuhl)

- **Kernanforderung (Johannes, 2026-07-20):** Rechtecke müssen fitbar sein, wenn NUR ZWEI
  Seiten sichtbar sind (typischer Dachstuhl-Blick auf einen Balken).
- Ansatz: zwei benachbarte Ebenen fitten (Seed auf jeder sichtbaren Seite oder ein Seed
  mit Zwei-Ebenen-Trennung), gemeinsame Kante = Schnittlinie = Balkenachse/-orientierung.
- **Querschnittsmaße (Entscheidung Johannes, 2026-07-20): Auto + optionale Maßeingabe.**
  Default: Querschnitt aus der sichtbaren Ausdehnung der zwei gefitteten Seiten abgeleitet;
  optional bekannte Maße eingebbar (z. B. 12x16 cm), die das Auto-Maß überschreiben
  (bei teilverdeckten Seiten ist das Auto-Maß systematisch zu klein — im UI kenntlich
  machen, welches Maß gilt).
- Ausgabe: Achse + Querschnitt (b x h) + Orientierung + Länge; Export analog Z1a.

### Z3 — Offene Stahlträgerprofile (HEB/IPE/…, AUSDRÜCKLICH SPÄTER)

- Nutzeranforderung 2026-07-20: gewünscht, aber nicht sofort — Profil-Matching gegen
  Normprofil-Kataloge erst nach bewährter Z1a/Z1b-Mathematik, eigener Task.

**Für alle Stufen: KEINE Trim-/Relations-Integration in der ersten Ausbaustufe** —
Profil-Ergebnisse bleiben eigenständige Entities neben den Ebenen.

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
