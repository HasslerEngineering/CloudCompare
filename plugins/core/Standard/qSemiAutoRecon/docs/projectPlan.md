# Projektplan: qSemiAutoRecon (kompakt)

Arbeitstitel `qSemiAutoRecon` ist VORLAEUFIG (Maintainer-Feedback aussteht). Repo-Regeln und
Build-Recipe: `AGENTS.md`. Aktueller Validierungsstand: `session-handoff.md` (in diesem
Verzeichnis).

Vorgaenger-Doku (eingefroren, nur noch Referenz):
- SeededPlanePlugin: `projectPlan.md` + `session-handoff.md` im Repo-Root.
- qPlaneRelations: `plugins/core/Standard/qPlaneRelations/projectPlan.md` + `session-handoff.md`.

Sicherheitsnetz: Git-Tag `pre-merge-r12-stable` markiert den letzten stabilen Zwei-Plugin-Stand
vor diesem Merge (produktiv genutzte Version). Diese Arbeit laeuft auf dem Branch
`feature/merged-plugin`.

Stand 2026-07-10: **M1 implementiert** (Scaffold, SeededPlane-Umzug, altes SeededPlanePlugin aus
dem Build entfernt), Build+Tests (12/12) gruen, `cmake --install` erfolgreich. Manuelle qCC-
Abnahme P1-P4 offen, siehe `session-handoff.md`.

## Vision

Beide bisherigen Plugins (`SeededPlanePlugin`, `qPlaneRelations`) werden zu EINEM Plugin
"Semi-Automatic Surface Reconstruction" fusioniert, mit drei Reitern in einem gemeinsamen
QTabWidget-Dialog:

1. **Seeded Planes** — seed-basierte Ebenenextraktion (bisheriger SeededPlanePlugin-Funktionsumfang,
   T0-T26-Stand).
2. **Trim & Relations** — Flaechenbeziehungen, Pick & Trim, Close Corner, DXF-/CSV-Export
   (bisheriger qPlaneRelations-Funktionsumfang, R1-R15-Stand).
3. **Evaluation** — NEU, noch nicht implementiert: gescopte Cloud-zu-Facet-Distanzen als Scalar
   Field, Kennzahlen je Flaeche, Berichts-/CSV-Export. Platzhalter bis zur Umsetzung.

Ziel: Contribution ins CloudCompare-Upstream-Projekt (PR). Upstream-RFC (GitHub Discussion) wird
vor Merge-Beginn (des fertigen Plugins ins Upstream-Repo, nicht zu verwechseln mit diesem
Migrations-"Merge") gepostet.

Namens-Isolation: Plugin-Name/Anzeigename haengt an GENAU EINER CMake-Variable
(`PLUGIN_STANDARD_QSEMI_AUTO_RECON` bzw. `PROJECT_NAME`/`AddPlugin( NAME ... )`, siehe
`CMakeLists.txt`) + EINER Info-Konstante (`info.json`/Plugin-Metadaten). Keine weiteren
Hardcodings des Namens im Code -- eine spaetere Umbenennung (Maintainer-Feedback) muss ein
Zwei-Zeilen-Diff bleiben.

## Migrationsplan

- **M1 (dieser Batch) -- IMPLEMENTIERT, manuelle P1-P4-Abnahme offen:** Plugin-Scaffold,
  SeededPlane-Umzug (Reiter 1 komplett funktional), Reiter 2/3 als leere Platzhalter, altes
  `SeededPlanePlugin` aus dem Build entfernt. `qPlaneRelations` bleibt in diesem Batch
  UNVERAENDERT parallel im Build (kein Code-Umzug, kein Symbol-Konflikt -- disjunkter Code,
  siehe V60c in `session-handoff.md`).
- **M2 (spaeter):** qPlaneRelations-Umzug nach Reiter 2 "Trim & Relations"; altes
  `qPlaneRelations`-Plugin aus dem Build entfernt.
- **M3 (spaeter):** Evaluation-Reiter implementiert (Scalar Field, Kennzahlen, Export);
  Umbenennung falls Maintainer-Feedback vorliegt; Uebersetzung bestehender deutscher UI-Strings
  auf Englisch (CC-Konvention); ggf. Upstream-RFC.

## Architektur (Ziel nach M1)

```text
qSemiAutoRecon/
  docs/                              # diese Doku
  include/, src/                     # Plugin-Wrapper (Tab-Dialog, Registrierung)
  SeededPlanes/                      # M1: kompletter SeededPlane-Code (git mv, Klassennamen
                                      # unveraendert -- Umbenennung erst Batch 3)
    include/PlaneFitter.h, RegionGrower.h, SeedRegion.h, SeedManager.h,
            SeedVisualizationManager.h, SeedColorFeedbackManager.h,
            SeededPlaneDialog.h, SeededPlanePlugin.h
    src/... (Spiegelbild)
    tests/                           # eigenstaendiges Test-Executable, unveraendert gruen
  TrimRelations/                     # M2: qPlaneRelations-Code (noch nicht umgezogen)
  Evaluation/                        # M3: neu
```

Details zur V60-Machbarkeitsanalyse (Dialog-Basisklassen, Reparenting-Nachweis,
Symbol-Kollisions-Pruefung) in `session-handoff.md`.

## Pflege

Dieser Plan soll knapp bleiben. Historische Nachweise/Diagnosen gehoeren ins Handoff. Neue
Eintraege hier nur, wenn sie kuenftige Agentenentscheidungen direkt steuern.
