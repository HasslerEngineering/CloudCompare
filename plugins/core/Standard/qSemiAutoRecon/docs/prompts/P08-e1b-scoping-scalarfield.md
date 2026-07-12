# P08 — E1b: Geometrisches Re-Scoping + Deviation-Scalar-Field

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **E1b**. Setzt P07 (E1a)
voraus. Verbindliche Grundlage: `session-handoff.md` "E1 V70" (a/b/c) und
`projectPlan.md` "Evaluation-Reiter: fachlicher Rahmen".

## Entschiedene Design-Fragen (nicht neu aufmachen)

- **Re-Scoping statt Index-Persistenz** (V70b, angenommen).
- **NaN-Verhalten:** VOLLE Neuberechnung je Lauf — SF komplett auf `NAN_VALUE`
  zuruecksetzen, dann nur die aktuell ausgewaehlten Facets befuellen (Roadmap Phase 1.5).
  Diese Entscheidung ZUERST als Satz im `projectPlan.md`-Evaluation-Abschnitt
  verankern (eigener kleiner Doku-Teil dieses Commits).
- **Quellwolken-Ermittlung:** DB-Baum-Scan nach `ccPointCloud`-Kandidaten mit Ausschluss
  der eigenen Ergebnis-Teilbaeume — Muster `collectObstructingClouds()`
  (`qPlaneRelations.cpp:3148`), NICHT Metadaten-Verknuepfung (V70a-Konsequenz).

## Auftrag

1. **Neuer Unterordner `Evaluation/`** (Analogie `SeededPlanes/`/`TrimRelations/`:
   `include/`+`src/`, eigene kleine CMakeLists, ins bestehende Plugin-Target).
   Kernklasse (Arbeitstitel `EvaluationEngine` o. ae.): so CC-arm wie moeglich —
   die reine Rechenlogik (Ebenen-Distanz + Konturtest je Kandidatenpunkt,
   Kennzahlen-Aggregation) von der qCC_db-Anbindung (Facet-/Cloud-/SF-Zugriff) trennen.
2. **Pipeline je ausgewaehltem Facet** (Aufruf-API fuer P09, noch ohne UI):
   a. Facet-Ebene + AKTUELLE Kontur aus der `PlanarEntityAdapter`-/`ccFacet`-Welt lesen
      (Umgehungspfad-Doku zu `ccFacet::getSurface()` in projectPlan beachten).
   b. Kandidatenpunkte per Octree-Kugelabfrage um die Facet-Bounding-Sphere
      (Vorfilter; `ensureCloudOctree()`-Muster `SeededPlanePlugin.cpp:546-575` als
      Referenz — Code NICHT von dort importieren, TrimRelations-seitig sauber neu).
   c. Je Kandidat: vorzeichenbehaftete Ebenen-Distanz (analytisch, `normal.dot(diff)`
      wie `PlaneFitter.cpp:91` — keine `DistanceComputationTools`) + Distanzschwelle
      (Parameter, Default von der Planungsebene: max. Abstand = Seed-/Capture-
      unabhaengig, schlicht ein Spinbox-Parameter "Max distance" in P09; hier als
      Funktionsargument) + Konturtest via `isPointInsideConvexPolygon()` (P07).
   d. SF-Schreiben auf der Quellwolke: Name `SASR_Deviation`, T2-Muster
      (`getScalarFieldIndexByName()` pruefen/wiederverwenden), voller NaN-Reset je
      Lauf, dann Werte setzen, `computeMinAndMax()`, `setSymmetricalScale(true)`,
      `setCurrentDisplayedScalarField()`, `showSF(true)` — exakt das V70c-Muster
      (`qM3C2Process.cpp:1104-1116`-Praezedenzfall).
   e. Kennzahlen je Facet zurueckgeben: RMS, Mittelwert (vorzeichenbehaftet), Max
      (betragsmaessig), Punktanzahl. (Abdeckung/Coverage: NICHT in diesem Schritt —
      Handoff-Notiz als Idee.)
3. **Keine UI in diesem Schritt.** Ein minimaler, verdeckter Aufrufpfad zum manuellen
   Verifizieren ist erlaubt (z. B. temporaerer Log-Aufruf hinter dem bestehenden
   traceB27-Kanal), muss aber vor dem Commit wieder raus oder klar als P09-Anschluss
   markiert sein.
4. **Lifetime-Disziplin:** keine Rohzeiger auf Facets/Wolken ueber den Lauf hinaus
   halten (UID-Aufloesung je Lauf, Statusanalyse 2.2).

## Selbsttest (Sonnet)

Neue Testdatei `Evaluation/tests/` ODER Erweiterung der TrimRelations-Suite (je nachdem,
was die CMake-Struktur sauberer traegt — Entscheidung im Handoff begruenden) fuer den
CC-freien Kern: synthetische Ebene + Punktgitter (innerhalb/ausserhalb Kontur,
ueber/unter Schwelle) -> erwartete Kennzahlen (RMS/Mean/Max/Count) exakt pruefbar.
Mindestens 5 Faelle, inkl. "kein Punkt im Scope" (Kennzahlen leer/0, kein Crash).
SF-/Octree-Anbindung ist qCC_db-gebunden -> nicht automatisiert testbar, dokumentieren.

## Manuelle Pruefung (ins Handoff schreiben)

Nur Smoke via P09 sinnvoll — schreibe: "Vollstaendige manuelle Pruefung folgt mit P09
(UI). Vorab-Smoke optional ueber <verdeckten Aufrufpfad, falls belassen>."

## Abschluss

Handoff-Eintrag E1b (inkl. projectPlan-Update NaN-Entscheidung), Commit
`E1b: Evaluation-Kern — geometrisches Re-Scoping + SASR_Deviation-SF (V70-Zuschnitt, voller NaN-Reset je Lauf)`.
