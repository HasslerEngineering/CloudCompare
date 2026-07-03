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

---

## Eintrag 2026-07-04 — Batch-Session: R3 + R4 (Fortsetzung, M1 vollständig implementiert)

**Wichtig:** Fortsetzung der durch Modellwechsel unterbrochenen Session (siehe Eintrag
oben). R3 und R4 sind jetzt implementiert und build-grün. **Manuelle qCC-Abnahme steht
für die komplette Roadmap R0–R4 noch aus** — siehe gesammelte Prüfliste unten.

### Erledigt
- **R3 (Ergebnis-Erzeugung):** `qPlaneRelations::doAction()` ruft jetzt
  `computeAndBuildResults()` auf, die die R2-Sammlung durch
  `RelationEngine::computeRelations()` schickt. Pro Relation mit `hasEdge == true`
  entsteht eine `ccPolyline`-Kante über `createEdgeEntity()`: eigene 2-Punkt-
  `ccPointCloud`, `ccPolyline` als Parent (`edge->addChild(vertices)`),
  `addPointIndex(0, 2)`, **`setClosed(false)`** (offene Linie — bewusste Abweichung von
  der geschlossenen `ccFacet.cpp:265-269`-Kontur-Vorlage, siehe Befund im vorherigen
  Eintrag und jetzt zusätzlich in `projectPlan.md` Abschnitt 3 festgehalten). Name
  `"Edge <A> ∩ <B>"`. Metadaten `PlaneRelations.SchemaVersion/Type/AngleDeg/Orthogonal/
  Length/SourceA/SourceB/DirX/DirY/DirZ` je Kante; Results-Root `"Plane Relations"` trägt
  `PlaneRelations.SchemaVersion/CollectionType/SourcePlugin/EntityCount/PairCount`.
  Replace-Semantik: `m_resultsRoot` wird vor jedem Lauf per `m_app->removeFromDB(...,
  true)` entfernt, bevor der neue Knoten via `m_app->addToDB()` eingehängt wird;
  Quell-Entitäten werden nie angefasst. Commit `d11ed2df`.
- **R4 (Dialog):** `PlaneRelationsDialog` um vier `QDoubleSpinBox`-Felder erweitert
  (Defaults exakt aus `projectPlan.md` Abschnitt 4: Nähe-Gate 0.05, Parallel-
  Winkeltoleranz 2.0°, Koplanar-Abstandstoleranz 0.02, Min. Kantenlänge 0.01),
  `relationParams()` liest sie in ein `RelationParams` zurück. Button "Compute Relations"
  emittiert `computeRequested()`, verbunden mit `qPlaneRelations::onComputeRequested()`
  → erneuter `computeAndBuildResults()`-Lauf mit den aktuellen Dialogwerten (nicht mehr
  nur beim ersten Öffnen mit Engine-Defaults). Relationstabelle (`QTableWidget`, 7 Spalten:
  A, B, Type, Angle [deg], Distance, Edge Length, Orthogonal) zeigt **alle** Paare, nicht
  nur die mit tatsächlicher Kante (Distance/Edge Length zeigen `-` wo nicht anwendbar).
  Statuszeile im Spec-Wortlaut `"N Entitaeten, M Paare, K Kanten"` (ASCII statt Umlaute,
  siehe Befunde). Kein Debug-Bereich (T14-Lehre: die Tabelle ist das Produkt).
  **Zusätzlich angewendet:** `QDialog(parent, Qt::Tool)` statt `QDialog(parent)` — der in
  `AGENTS.md` dokumentierte SeededPlane-T18-Fakt (nicht-modaler Werkzeugdialog mit
  Hauptfenster-Parent kann sonst hinter dem Hauptfenster verschwinden), hier zum ersten
  Mal in `qPlaneRelations` angewendet, nicht neu erforscht. Commit `ba8371c9`.
- **Doku:** Neuer Abschnitt "Implementierungsbefunde R0–R4" in `projectPlan.md` Abschnitt 3
  nachgetragen (ccPlane/ccFacet-Vorzeichenkonventionen, ccPolyline-Konstruktionsmuster
  offen vs. geschlossen, Qt::Tool-Fakt, onNewSelection-Gate-Zweiteilung).

### Automatisch validiert
- Nach R3 und nach R4 jeweils `qPlaneRelations`-Release-Target grün gebaut.
- Nach R4 zusätzlich `qPlaneRelationsTests.exe` erneut ausgeführt (Regressionscheck, da
  R3/R4 die `RelationEngine` selbst nicht anfassen): weiterhin 9/9 grün.
- Kein neuer Negativ-Nachweis nötig (R1s Negativ-Nachweis bleibt gültig, da die Engine
  unverändert ist).

### Nicht automatisch validiert
- **Komplette manuelle qCC-Validierung für R0–R4 steht aus** — bisher nur Build-Grün nach
  jedem Task, nie in qCC geöffnet/geklickt. Siehe gesammelte Prüfliste unten.
- Kein `cmake --install` in dieser Session ausgeführt (nicht angefordert; nur
  `cmake --build --target qPlaneRelations` nach jedem Task). Für die manuelle
  qCC-Validierung muss Johannes vor dem Start `cmake --install ...` laufen lassen, sonst
  lädt qCC die alte DLL. Siehe `AGENTS.md`-Build-Recipe (gilt für beide Plugins).

### Befunde
- **ccPlane-Vorzeichenkonvention:** `ccPlane::getEquation()` nutzt `N.P + constVal = 0`
  (Vorzeichen invertiert gegenüber `PlanarSurface::d = normal.dot(x)`). Um das nicht in
  jedem Aufrufer neu bedenken zu müssen, verwendet `PlanarEntityAdapter::fromPlane()`
  bewusst `getNormal()`+`getCenter()` statt `getEquation()`. Bei künftigen ccPlane-
  Konsumenten in diesem Plugin (falls je nötig) dieselbe Wahl treffen, nicht `getEquation()`
  direkt mit `PlanarSurface::d` mischen.
- **ccFacet-Konvention passt direkt:** `ccFacet::getPlaneEquation()` liefert `[a,b,c,d]`
  mit `ax+by+cz=d` — identisch zu `PlanarSurface::d`. Keine Vorzeichenumkehr in
  `fromFacet()` nötig (anders als bei ccPlane).
- **Offene vs. geschlossene ccPolyline — zwei unterschiedliche Referenzmuster im
  Code, nicht verwechselbar:**
  - `ccFacet.cpp:265-273` baut eine **geschlossene** Kontur: Vertices-Cloud ist
    *Parent*, Polyline ist *Kind* (`m_contourVertices->addChild(m_contourPolyline)`),
    `setClosed(true)`. Passend für Flächenkonturen, **nicht** für offene Linien.
  - `ccTracePolylineTool.cpp:159-161` baut eine **offene** Linie im Standalone-Muster:
    Polyline ist *Parent*, Vertices-Cloud ist *Kind* (`newPoly->addChild(newVertices)`),
    implizit `setClosed(false)` (Default). **Dieses Muster hat `createEdgeEntity()`
    übernommen**, nicht das ccFacet-Muster.
- **`QDialog(parent, Qt::Tool)`:** Erster produktiver Einsatz des in `AGENTS.md`
  dokumentierten SeededPlane-T18-Fakts außerhalb von SeededPlane selbst — bestätigt, dass
  der Fakt allgemeingültig für CC/Qt ist (nicht SeededPlane-spezifisch), wie in der
  Roadmap-Anweisung vorausgesetzt.
- **Statuszeilen-Text ASCII statt Umlaute:** `"N Entitaeten, M Paare, K Kanten"` (nicht
  "Entitäten") verwendet, um Encoding-Unsicherheiten in Sourcedateien zu vermeiden (das
  Repo hat an anderen Stellen bereits BOM-/Encoding-Fallstricke gezeigt, siehe
  `SeededPlanePlugin.h`-Korruption in einer früheren Session). Rein kosmetisch, kein
  fachlicher Unterschied; bei Bedarf in einer UI-Politur-Session auf echte Umlaute mit
  garantiertem UTF-8 ohne BOM umstellen.
- **Tabelle zeigt alle Paare, nicht nur Kanten:** Bewusste Interpretation von "Relations-
  tabelle (Spalten: A, B, Typ, Winkel, Abstand, Kantenlänge)" — auch parallele/koplanare
  Paare und schneidende Paare ohne Kante (Gate/Intervall verworfen) erscheinen als Zeile,
  mit `-` in den nicht anwendbaren Spalten. Alternative wäre gewesen, nur Paare mit
  tatsächlicher Kante zu zeigen — das hätte aber den fachlichen Wert der Tabelle als
  vollständige Paarübersicht (Winkel/Klassifikation aller Paare) verloren. Kandidat für
  Nutzer-Feedback in der qCC-Abnahme.

### Offen
- **Komplette manuelle qCC-Abnahme (R0–R4)** — siehe Prüfliste unten, höchste Priorität.
- Kein Trimmen, keine Drei-Ebenen-Eckpunkte, kein CAD-Export, keine Persistenz — alles
  laut Plan bewusst "Später" (Abschnitt 5, nach M1).
- Statuszeilen-Umlaute (siehe Befunde) — kosmetisch, kein Blocker.
- Tabellen-Scope (alle Paare vs. nur Kanten, siehe Befunde) — zur Diskussion bei der
  Abnahme, kein bekannter Bug.

### Gesammelte manuelle qCC-Prüfliste (Basis: `projectPlan.md` Abschnitt 5 "Manuelle
qCC-Abnahme", konkretisiert um das tatsächlich Gebaute)

Vorher: `cmake --install C:\AI\CloudCompare\CloudCompare-build --config Release`
ausführen (Plugin-Flag `PLUGIN_STANDARD_QPLANE_RELATIONS=ON` muss beim Configure gesetzt
sein — ist es bereits, siehe `CloudCompare-build`). qCC starten, Plugin sollte als
"Plane Relations"-Action im Menü/Toolbar erscheinen.

1. **R0 Grundfunktion:** Ohne Selektion ist die Action deaktiviert. Irgendein Objekt
   selektieren (auch ohne Ebenen darin) → Action wird aktiv (bewusst grobes Gate, siehe
   Befunde oben). Klick öffnet den `PlaneRelationsDialog`.
2. **R2/R3 SeededPlane-Szene:** Eine SeededPlane-Ergebnis-Ebene (oder den gekeepten
   Results-Knoten) plus eine zweite Ebene selektieren, "Compute Relations" klicken.
   Konsolen-Log zeigt die gesammelten Entitäten (Name, Typ, Boundary-Punktzahl) und
   danach `"N Entitaeten, M Paare, K Kanten"`. Tabelle füllt sich mit einer Zeile für
   das Paar.
3. **R3 Kante sichtbar + Metadaten:** Bei einem schneidenden Paar mit realem Kontakt
   (z. B. Wand/Boden) erscheint unter "Plane Relations" im DB-Baum eine
   `"Edge <A> ∩ <B>"`-Polyline. Im Properties-Panel unter **Meta data** sollten
   `PlaneRelations.AngleDeg`, `.Orthogonal`, `.Length`, `.SourceA/.SourceB`,
   `.DirX/Y/Z` sichtbar sein. Den `"Plane Relations"`-Root selbst anklicken:
   `PlaneRelations.EntityCount`/`.PairCount`/`.CollectionType`/`.SourcePlugin` sichtbar.
4. **R3 Replace-Semantik:** "Compute Relations" ein zweites Mal klicken (ohne Selektion
   zu ändern) — der alte `"Plane Relations"`-Knoten verschwindet, ein neuer (identischer)
   entsteht; keine Duplikate im Baum. Quell-Ebenen bleiben unverändert.
5. **qRANSAC_SD-Szene (Quellenagnostik-Nachweis):** Eine qRANSAC_SD-"Ransac Detected
   Shapes"-Gruppe (oder einzelne `ccPlane`-Kinder daraus) selektieren, "Compute
   Relations" klicken. Da qRANSAC_SD keine Metadaten setzt (F1-Fakt), muss die
   Berechnung trotzdem korrekt laufen (reine Geometrie) — Nachweis, dass der
   Geometrie-only-Vertrag hält.
6. **Gemischte Selektion:** SeededPlane-Ebenen + qRANSAC-Gruppe gemeinsam selektieren →
   ein konsistentes Ergebnis über beide Quellen hinweg (Dedupe darf keine Duplikate
   erzeugen, falls dieselbe Ebene über zwei Selektionspfade erreichbar wäre).
7. **R1-Kernfall in echten Daten — Nähe-Gate:** Wand/Boden-Paar mit sichtbarem
   SLAM-Rauschen am Übergang (Kontaktkante nicht exakt auf der theoretischen
   Schnittgeraden) → Kante entsteht trotzdem (Default-Gate 0.05), verschwindet aber,
   wenn "Proximity gate" im Dialog auf 0 gesetzt und neu gerechnet wird.
8. **R1-Kernfall — Phantom-Kanten-Vermeidung:** Szene mit mehreren, teils weit
   voneinander entfernten Ebenen (z. B. Dachstuhl-artige Struktur) → **keine**
   Phantom-Kanten zwischen Ebenen ohne realen Kontakt, obwohl deren Ebenen sich
   mathematisch schneiden würden.
9. **Parallel/Koplanar real:** Zwei gegenüberliegende, etwa parallele Wände
   selektieren → Tabelle zeigt Typ "Parallel" mit Abstand ≈ Raummaß (`-` in der
   Kantenlänge-Spalte). Zwei nahezu deckungsgleiche Ebenen (z. B. zwei separate Fits
   derselben Wand) → Typ "Koplanar".
10. **R4 Parameter-Reaktivität:** Parallel-Winkeltoleranz im Dialog erhöhen (z. B. auf
    10°) und erneut rechnen — ein vorher als "Intersecting" mit kleinem Winkel gelistetes
    Paar kippt nachvollziehbar auf "Parallel" um.
11. **R4 Dialogverhalten:** Dialog schließen und über die Action erneut öffnen — Dialog
    bleibt vor dem Hauptfenster sichtbar (Qt::Tool-Fakt), verschwindet nicht dahinter bei
    DB-Baum-Updates. Parameterfelder behalten ihre zuletzt eingegebenen Werte innerhalb
    einer qCC-Sitzung (kein Reset beim erneuten Öffnen, da derselbe Dialog wiederverwendet
    wird).
12. **Regressionscheck SeededPlane:** SeededPlanePlugin bleibt von dieser Session
    unberührt (Repo-Root-Doku wurde absichtlich nicht angefasst) — stichprobenartig
    prüfen, dass SeededPlane weiterhin normal funktioniert (Capture, Fit, Keep Results).

### Nächster Schritt
1. **Johannes führt die Prüfliste oben durch** (nach `cmake --install`). Besonders
   Punkte 7/8 (Nähe-Gate, Phantom-Kanten-Vermeidung) und Punkt 3 (Metadaten im
   Properties-Panel) sind die fachlich kritischsten.
2. Bei Befunden aus der Abnahme: kleine Nachbesserungs-Tasks (R5, R6, …) spezifizieren,
   nicht rückwirkend R0–R4 umschreiben.
3. Danach: nächste Schritte laut `projectPlan.md` Abschnitt 5 "Später" (Drei-Ebenen-
   Eckpunkte, Trimmen, CAD-Export, RelationGraph-Persistenz) — noch nicht spezifiziert,
   vorher neu planen.
