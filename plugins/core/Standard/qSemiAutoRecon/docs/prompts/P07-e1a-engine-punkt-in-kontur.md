# P07 — E1a: `RelationEngine::isPointInsideConvexPolygon()` + Tests

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **E1a**. Erster von drei
E1-Schritten (P07 -> P08 -> P09). Fachlicher Rahmen: `projectPlan.md` Abschnitt
"Evaluation-Reiter"; Herleitung: `session-handoff.md` Abschnitt "E1 V70" (verbindlich —
V70 ist von der Planungsebene angenommen).

## Auftrag

1. **Neuer oeffentlicher Query-Helfer in `RelationEngine`** (`TrimRelations/include/
   RelationEngine.h` + `src/RelationEngine.cpp`): Signatur sinngemaess
   `bool isPointInsideConvexPolygon(const CCVector3d& point, const std::vector<CCVector3d>& polygon3D, double tolerance)`
   — exakte Typen an den bestehenden Engine-Stil anpassen (vorhandene `Vec2`/`to2D()`-
   Infrastruktur lesen und wiederverwenden, s. V70b: die Kanten-Vorzeichen-Pruefung von
   `clipPolygon2D()` (`RelationEngine.cpp:276`, anonymer Namespace) ist die Referenz-
   Mathematik). Facets sind per Konstruktion konvex (dokumentierte Invariante) — KEIN
   allgemeiner Punkt-in-Polygon-Algorithmus (kein Ray Casting/Winding Number).
2. Semantik festlegen und im Header dokumentieren:
   - Punkt wird in die Polygon-Ebene projiziert (lokale 2D-Basis); der Test beurteilt
     NUR die laterale Lage, NICHT den Ebenenabstand (den prueft E1b separat).
   - `tolerance` wirkt auf die Kanten-Vorzeichen-Pruefung (Punkte AUF der Kante gelten
     als innen; kleine numerische Ausreisser bis tolerance ebenfalls).
   - Verhalten bei degenerierten Eingaben definieren (Polygon < 3 Punkte, kollineare
     Kontur): `false`, kein Assert/Crash.
3. **Engine bleibt CC-/Qt-frei** in dem Masse, wie sie es heute ist (Architekturregel
   AGENTS.md) — keine neuen Includes ausser Standard/CCCoreLib-Vektortypen im
   bestehenden Stil.
4. KEINE Aufrufer in diesem Schritt — der Helfer wird erst in P08 konsumiert.

## Selbsttest (Sonnet) — Kernstueck dieses Prompts

Neue Testfaelle in `TrimRelations/tests/test_relation_engine.cpp` (bestehende
Konventionen/TestRunner uebernehmen), mindestens:

1. Punkt klar innerhalb eines Quadrats -> true; klar ausserhalb -> false.
2. Punkt exakt auf Kante und exakt auf Ecke -> true (Toleranz-Semantik).
3. Punkt knapp ausserhalb (> tolerance) -> false; knapp ausserhalb (< tolerance) -> true.
4. Gekipptes Polygon (Ebene nicht achsparallel, Projektion muss wirken) — Punkt
   innerhalb/ausserhalb.
5. Punkt weit ueber der Ebene, lateral aber innerhalb -> true (Ebenenabstand ist hier
   ausdruecklich NICHT Teil des Tests).
6. Degeneriert: 2-Punkte-"Polygon", kollineare Kontur -> false, kein Crash.
7. Unregelmaessiges konvexes Polygon (z. B. 5-Eck aus einem echten Trim-Szenario).

Alle bestehenden 58 Tests bleiben gruen; Gesamtzahl im Handoff nennen.

## Manuelle Pruefung (ins Handoff schreiben)

Keine — reiner Engine-Schritt ohne UI-Wirkung. Explizit so ins Handoff schreiben
("keine manuelle Pruefung noetig, Nachweis sind die neuen Engine-Tests").

## Abschluss

Handoff-Eintrag E1a, Commit
`E1a: RelationEngine::isPointInsideConvexPolygon() + Tests (Projektion-in-Kontur, V70b-Zuschnitt)`.
