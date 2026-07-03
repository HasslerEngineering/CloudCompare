# Session-Handoff: qPlaneRelations

Regeln: siehe `AGENTS.md` im Repo-Root (gilt repo-weit) und `projectPlan.md` in diesem
Ordner (fachliche Wahrheit für dieses Plugin). Jede Arbeitssession hängt hier einen
Eintrag an: Erledigt / Automatisch validiert / Befunde / Offen / Nächster Schritt.
Befunde-Abschnitte sind das wichtigste Signal für die Planungsebene.

---

## Eintrag 2026-07-04 — Projektstart (Planungsebene)

### Erledigt
- M1-Planung abgeschlossen: `projectPlan.md` angelegt (Vision, F1–F5-Faktenbasis,
  Architektur, Roadmap R0–R4 mit verbindlichen Testfällen).
- Architekturentscheidungen: Geometrie-only-Eingangsvertrag (Metadaten nur Anreicherung),
  CC-freie RelationEngine nach PlaneFitter/RegionGrower-Muster, Schnittkanten-Semantik
  mit Intervall-Clipping + Nähe-Gate, Replace-Semantik für Ergebnisse.

### Offen
- R0–R4 vollständig unimplementiert; es existiert noch kein Plugin-Ordner-Code.
- Toleranz-Defaults (Gate 0.05, Parallel 2°, Koplanar 0.02, ε 0.01) sind Erstannahmen
  für SLAM-Daten (±1,5 cm) — Feinjustierung über die R1-Testsuite und Praxis-Feedback.

### Nächster Schritt
- Batch-Session R0 → R1 → R2 → R3 → R4 gemäß Kickoff-Prompt; manuelle qCC-Abnahme
  gesammelt nach R4 durch Johannes.

---

## Eintrag 2026-07-04 — Batch-Session: Schritt 0 + R0 + R1 + R2 (Zwischenstand, R3/R4 offen)

**Wichtig:** Dieser Eintrag dokumentiert einen Zwischenstopp der laufenden Batch-Session
(Modellwechsel des Menschen), nicht das Sessionende. **R3 und R4 sind noch nicht
begonnen** — R3 war beim Schreiben dieses Eintrags mittendrin (ccPolyline-Konstruktion
aus `ccFacet.cpp:265-269` gerade gegengelesen, aber noch kein Code dafür geschrieben).

### Erledigt
- **Schritt 0 (Docs):** Repo-Root `projectPlan.md` (SeededPlane), Abschnitt "Später", um
  Verweis ergänzt, dass das SurfaceModel-/Verschnitt-Vorhaben als `qPlaneRelations`
  gestartet ist. Repo-Root `AGENTS.md` um Hinweis ergänzt, dass das Repo zwei betreute
  Plugins enthält (SeededPlanePlugin: Doku im Root; qPlaneRelations: Doku im
  Plugin-Ordner) und die Arbeitsregeln für beide gelten. Commit `f65d4f74`.
- **R0 (Plugin-Skelett):** Ordnerstruktur, `CMakeLists.txt`, `info.json`, `.qrc` nach
  Vorbild `SeededPlanePlugin`. CMake-Flag `PLUGIN_STANDARD_QPLANE_RELATIONS` (Default
  OFF), zusätzlich `PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS` (Default OFF, analog
  SeededPlane-T10-Muster) gleich mit angelegt. `qPlaneRelations`-Klasse
  (`ccStdPluginInterface`), `onNewSelection()` schaltet die Action bei nicht-leerer
  Selektion frei (bewusst günstige Prüfung, siehe Befunde), minimaler
  `PlaneRelationsDialog` mit Statuszeile. Release-Target baut grün. Commit `2cf1392c`.
- **R1 (RelationEngine + Testsuite):** CC-/Qt-freie `RelationEngine` (nur `CCGeom.h` aus
  CCCoreLib + Standardbibliothek) implementiert Klassifikation
  (koplanar/parallel/schneidend, orientierungsfrei) und die verbindliche
  Schnittkanten-Semantik aus `projectPlan.md` Abschnitt 4: gemeinsame
  Geraden-Parametrisierung beider Flächen, pro Fläche ein Parameterintervall über
  Kanten-Schnittpunkte des Randpolygons (bei ≥1 Schnittpunkt) bzw. Segment-Gerade-Abstand
  + Nähe-Gate (bei 0 Schnittpunkten), Kante = Schnitt beider Intervalle. Eigenes
  Test-Executable (`qPlaneRelationsTests`, verlinkt nur `CCCoreLib`, kein Qt/qCC).
  Testfall 4 (Gerade durchs Polygon-Innere) und Testfall 3 (Gate-Positiv/Negativ-Paar)
  wie vorgegeben zuerst geschrieben, dann alle 10 Spec-Fälle (9 Testfunktionen, Fall 3
  deckt das Positiv/Negativ-Paar in einer Funktion ab) plus BB-Vorfilter-Pfad.
  **Negativ-Nachweis erbracht:** Koplanar-Toleranz probeweise 0.02 → 0.005 gesetzt →
  `RelationEngine_Coplanar_WithinTolerance` schlägt korrekt fehl (8/9, Exit 1) →
  zurückgestellt, wieder 9/9 grün, dann committet. Commit `61e0b527`.
- **R2 (PlanarEntityAdapter + Eingabe-Sammlung):** Einzige qCC_db-Grenzschicht.
  `fromPlane()` rekonstruiert das Rechteck exakt nach `ccPlane::buildUp()`s
  Eckenkonvention (A B C D = (-x,-y) (-x,+y) (+x,+y) (+x,-y) lokal) und transformiert die
  vier Ecken mit `plane->getTransformation()`. `fromFacet()` übernimmt
  `facet->getContour()` (die `ccPolyline`) punktweise als Boundary. Rekursive Sammlung
  (`isKindOf(CC_TYPES::PLANE)` / `isA(CC_TYPES::FACET)`) mit Pointer-Dedupe über
  `std::unordered_set<ccHObject*>`. `doAction()` sammelt und loggt nur (Name, Typ,
  Boundary-Punktzahl je Entität) — noch keine Relationsberechnung im Plugin-Pfad selbst
  (das kommt mit R3). Commit `e594a981`.

### Automatisch validiert
- Nach jedem Task (R0, R1, R2) `qPlaneRelations`-Release-Target grün gebaut
  (`cmake --build ... --target qPlaneRelations`).
- R1: `qPlaneRelationsTests.exe` lokal gebaut und ausgeführt, 9/9 grün; Negativ-Nachweis
  (siehe oben) bestätigt, dass die Tests echte Regressionen erkennen.
- **Laufzeit-Stolperfalle bestätigt (wie schon bei SeededPlane-T10 dokumentiert):**
  `CCCoreLib.dll`, `Qt6Core.dll`, `Qt6Concurrent.dll` mussten neben die Test-.exe kopiert
  werden, sonst „DLL not found" beim Start. Kein neuer Befund, nur erneut bestätigt.

### Nicht automatisch validiert
- **Keine manuelle qCC-Validierung in dieser Zwischen-Session** — laut Roadmap ist die
  gesammelte Abnahme erst nach R4 vorgesehen. R0–R2 sind also nur build-grün, nicht in
  qCC geöffnet/geklickt.
- R2 hat keine Unit-Tests (laut Plan/Akzeptanzkriterium bewusst so: „Unit-testbar ist
  hier wenig, qCC_db-gebunden" — Logging genügt für R2, siehe `projectPlan.md` Abschnitt 5/R2).

### Befunde
- **`onNewSelection()`-Gate bewusst grob (R0/R2-Grenzfläche):** Die Action schaltet
  bereits bei irgendeiner nicht-leeren Selektion frei, nicht erst bei ≥2 planaren
  Entitäten (das wäre erst nach rekursiver Sammlung bekannt, die laut Plan absichtlich
  erst bei `doAction()` läuft, nicht in `onNewSelection()`). `doAction()` selbst warnt und
  bricht die Relationsberechnung ab (aktuell nur Log, siehe R2-Code in
  `qPlaneRelations.cpp`), falls nach der Sammlung weniger als 2 Entitäten übrig bleiben.
  Das ist die im Plan explizit vorgesehene Zweiteilung ("Action aktiv, sobald die
  Sammlung ≥ 2 planare Entitäten ergäbe … exakte Zählung erst beim Start").
- **`ccGenericPrimitive::applyTransformationToVertices()`/`getTransformation()`:**
  `ccPlane::getTransformation()` liefert die volle kumulierte Transformation
  (`m_transformation`, geerbt aus `ccGenericPrimitive`), nicht nur die initiale
  Konstruktions-Pose — Rotationen/Verschiebungen der Ebene nach der Erzeugung (z. B.
  durch Undo/Rebuild oder manuelle Transformation in qCC) werden von
  `PlanarEntityAdapter::fromPlane()` automatisch mit erfasst, weil `local * trans`
  angewendet wird und nicht mit dem Erzeugungszeitpunkt gearbeitet wird. Kein
  gesonderter Code nötig, aber gut zu wissen, falls ein Nutzer eine SeededPlane-Ebene in
  qCC von Hand verschiebt, bevor er qPlaneRelations aufruft.
- **`ccFacet::getPlaneEquation()`** liefert `[a,b,c,d]` mit Konvention `ax+by+cz=d`
  (nicht `+d=0`) — exakt dieselbe Konvention wie `PlanarSurface::d` in `RelationEngine.h`
  (`normal . x = d`), daher direkte Übernahme ohne Vorzeichenumkehr in
  `PlanarEntityAdapter::fromFacet()`. Für `ccPlane` dagegen wird `d` selbst aus
  `normal.dot(center)` berechnet (kein `getPlaneEquation()`-Äquivalent mit ccPlane
  benutzt, da `getEquation()` dieselbe `N.P + constVal = 0`-Konvention hat, also mit
  umgekehrtem Vorzeichen zu `PlanarSurface::d` — deshalb wurde bewusst `getNormal()` +
  `getCenter()` statt `getEquation()` verwendet, um die Vorzeichenverwirrung zu
  vermeiden).
- **`ccFacet::getContour()` kann `nullptr` sein** (laut Header-Kommentar "if any") —
  `PlanarEntityAdapter::fromFacet()` prüft das und lehnt den Facet ab (kein Crash, kein
  Log — stiller Ausschluss aus der Sammlung; könnte bei Bedarf in R4 als Warnung
  sichtbar gemacht werden).
- **Noch nicht verifiziert (R3 unterbrochen):** Die exakte `ccPolyline`-Konstruktion für
  die Ergebnis-Kanten wurde gegen `ccFacet.cpp:265-269` gegengelesen (`new
  ccPolyline(vertexCloud)` → `reserve()` → `addPointIndex(0, count)` → `setClosed(true)`),
  aber für eine offene 2-Punkt-Kante (keine geschlossene Kontur!) muss `setClosed(false)`
  verwendet werden — das ist eine Abweichung von der `ccFacet`-Vorlage (die baut eine
  geschlossene Kontur), keine 1:1-Übernahme. Bei der Implementierung in der nächsten
  Session beachten.

### Offen
- **R3 (Ergebnis-Erzeugung) unterbrochen, kein Code geschrieben:** ccPolyline-Kanten pro
  schneidendem Paar mit Edge, Benennung `"Edge <A> ∩ <B>"`, Results-Knoten
  `"Plane Relations"`, `PlaneRelations.*`-Metadaten auf Kanten und Root (Schema siehe
  `projectPlan.md` Abschnitt 4), Replace-Semantik beim erneuten Lauf. Noch zu klären bei
  Wiederaufnahme: `setClosed(false)` statt `true` für die 2-Punkt-Kante (siehe Befunde).
- **R4 (Dialog) nicht begonnen:** 4 Parameterfelder mit Defaults, Relationstabelle,
  Statuszeile.
- **Manuelle qCC-Abnahme komplett offen** (alle 6 Punkte aus `projectPlan.md` Abschnitt 5
  "Manuelle qCC-Abnahme"), da laut Plan erst nach R4 gesammelt.
- `qPlaneRelations.cpp`s `doAction()` ruft aktuell **noch keine** `RelationEngine`-Berechnung
  auf (nur Sammlung + Logging aus R2) — das ist der zentrale Anschlusspunkt für R3.

### Nächster Schritt
1. **R3 fortsetzen:** `doAction()` um den eigentlichen `RelationEngine::computeRelations()`-
   Aufruf auf der R2-Sammlung erweitern; pro Relation mit `hasEdge` eine `ccPolyline`
   erzeugen (**offene 2-Punkt-Linie, `setClosed(false)`**, nicht die `ccFacet`-Vorlage
   1:1 kopieren), Metadaten-Schema aus `projectPlan.md` Abschnitt 4 setzen, Results-Knoten
   `"Plane Relations"` mit Replace-Semantik (alten Knoten vor neuem Lauf entfernen).
2. Danach R4 (Dialog: 4 Parameterfelder, Relationstabelle, Statuszeile).
3. Nach R4: gesammelte manuelle qCC-Abnahme (6 Punkte aus `projectPlan.md` Abschnitt 5)
   an Johannes übergeben; Handoff dafür final aktualisieren (Erledigt/Validiert/Befunde/
   Offen/Prüfliste).
