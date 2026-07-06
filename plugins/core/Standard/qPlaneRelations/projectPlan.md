# Projektplan: qPlaneRelations für CloudCompare

Stand: 2026-07-06 (R11c-R11i implementiert -- Eckpunkt-Inklusion B17, Zwischen-Facets löschen
B18, Kanten-Hygiene+Undo-Ecken B18-Rest/B19, Absturz-Absicherung B20, Constraint-respektierende
Expansion B21, Undo-Rückstände+Redo B23, Namens-Suffix B22 -- build-/testgrün 50/50, manuelle
qCC-Validierung P1-P6 offen, siehe session-handoff.md) · Ablageort im Repo:
`plugins/core/Standard/qPlaneRelations/projectPlan.md`
Übergreifende Arbeitsregeln und Build-Recipe: `AGENTS.md` im Repo-Root (gilt repo-weit).
Schwesterprojekt: SeededPlanePlugin (eigene Doku im Repo-Root) — dessen bewährte Muster
(CC-freie Kernklassen, Testsuite, Metadaten-Schema, Handoff-Disziplin) gelten hier als Vorbild.

---

## 1. Vision

**Funktional:** Ein CloudCompare-Plugin, das aus einer Selektion planarer Entitäten
paarweise Flächenbeziehungen berechnet: Schnittkanten (als nutzbare `ccPolyline`-Geometrie,
auf den realen Flächenkontakt geclippt), Winkel und Parallelen-Abstände. Zielgruppe ist der
Aufmaß-zu-CAD-Workflow: Wand/Boden-Linien, Wand/Wand-Ecken, Grate/Kehlen am Dachstuhl,
Raummaße, Winkligkeitsprüfung.

**Strategischer Design-Constraint (verbindlich): Quellenagnostik.**
Das Plugin konsumiert planare Entitäten unabhängig von ihrer Herkunft. SeededPlanePlugin
(manuell, wenige Flächen) und qRANSAC_SD (automatisch, viele Flächen) sind gleichberechtigte
Zulieferer. **Geometrie ist hinreichend, Metadaten sind nur Anreicherung** — das ist seit der
F1-Recherche Fakt, nicht Hypothese: qRANSAC_SD setzt keinerlei Metadaten (siehe Abschnitt 3).
Kein Namens-Parsing als Schnittstelle (wäre Kopplung an qRANSAC-Interna durch die Hintertür);
keine Kopplung an SeededPlane-interne Datenstrukturen.

**Fernziele (nicht M1):** Trimmen von Flächen an Schnittkanten, Treppenerkennung,
CAD-Export, RelationGraph mit Persistenz. M1 hält den Beziehungsgraphen bewusst flüchtig.

**Strategischer Pivot Meilenstein 3 (2026-07-04): semiautomatischer interaktiver
Verschnitt.** Statt (oder zusätzlich zu) dem reinen Batch-Modus ("Compute Relations" über
die ganze Selektion) erhält das Plugin einen interaktiven Modus: Nutzer wählt gezielt ein
Flächenpaar per Klick-Klick aus und erzwingt eine Kante zwischen genau diesem Paar. Der
Makro-/Batch-Modus bleibt bestehen (ersetzt nichts, siehe R8). Interaktionsentwurf ist
bewusst **Klick-Move-Klick statt Leica-Press-Drag** (der ursprünglich erwogenen 1:1-Geste
mit gehaltener Maustaste) — Begründung: erhält die Kamera-Rotation zwischen den Klicks
(von Johannes explizit höher gewichtet als originalgetreue Leica-Optik) und vermeidet
Hover-Picking während der Bewegung, für das es kein Repo-Vorbild gibt (siehe F6–F10-Fakten
unten). Geparkt/entfallen aus dem ursprünglichen Leica-Entwurf:
- Makro-UIX (Slider/Live-Vorschau, Tabelle↔3D-Verknüpfung, Filter, CSV-Export) — Backlog,
  nicht Teil von Meilenstein 3.
- Force-Edge-per-Rechtsklick — entfällt ersatzlos, R9 (Klick-Move-Klick) löst dasselbe
  fachliche Bedürfnis (gezielte Kante zwischen einem gewählten Paar).
- Hover-Highlight einer Fläche während der Move-Phase (zwischen den beiden Klicks) —
  Kosmetik-Backlog, kein Blocker für R9.

**Workflow-Ebene:** Wie beim Schwesterprojekt ist der Mensch der Validierungs-Flaschenhals.
Deshalb wird der Rechenkern von Tag 1 an CC-/Qt-frei gebaut und testgetrieben entwickelt —
Toleranz-Tuning läuft über die Testsuite, nicht über qCC-Klickerei.

## 2. Geltungsbereich M1

**In Scope:** Selektion → rekursive Sammlung planarer Entitäten → paarweise Klassifikation
(schneidend / parallel / koplanar, mit Toleranzen) → geclippte Schnittkanten als ccPolylines
mit Metadaten unter einem Results-Knoten → Relationstabelle im Dialog (Paar, Typ, Winkel,
Abstand, Kantenlänge).

**Out of Scope (bewusst):** Trimmen, Persistenz des Graphen, inkrementelle Updates,
Treppenerkennung, CAD-Export, Nicht-Paar-Beziehungen (z. B. Drei-Ebenen-Eckpunkte),
Bearbeitung der Quell-Entitäten.

## 3. Geklärte technische Fakten (F1–F5-Recherche 2026-07-04, nicht erneut recherchieren)

### F1 — qRANSAC_SD-Ausgabe
| Frage | Antwort | Beleg |
|---|---|---|
| Objekttyp pro erkannte Ebene | `ccPlane` (via `new ccPlane(dX, dY, &glMat)`) | `plugins/core/Standard/qRANSAC_SD/src/qRANSAC_SD.cpp:716` |
| DB-Baum-Struktur | Root-Gruppe `"Ransac Detected Shapes (<CloudName>)"` → pro Shape ein `ccPointCloud`-Segment (z. B. `"Plane_0001"`) → dessen Kind das Primitiv | `qRANSAC_SD.cpp:878-890, :724` |
| Metadaten? | **Keine** `setMetaData()`-Aufrufe; Information nur in Namensstrings (z. B. Dip/Dip-Direction) | `qRANSAC_SD.cpp:723` |

### F2 — qFacets als Referenz
| Frage | Antwort | Beleg |
|---|---|---|
| Ergebnisobjekt | `ccFacet` via `ccFacet::Create()` | `libs/qCC_db/src/ccFacet.cpp:137-177` |
| Konsumiert vorhandene Planes? | Nein, nur `ccPointCloud`-Eingabe — als Quellenmodell ungeeignet, als Formel-Referenz brauchbar | `qFacets.cpp:199` |
| Abstand zweier paralleler Facetten | `CommputeHDistBetweenFacets()`: `min(|AB·N₁|, |AB·N₂|)` | `plugins/core/Standard/qFacets/include/facetsClassifier.h:340-502` |
| Metadaten | `ccFacet` nutzt `setMetaData()` produktiv | `ccFacet.cpp:173` |

### F3 — ccPlane-/ccFacet-Geometrie-API
| Frage | Antwort | Beleg |
|---|---|---|
| Normale / Zentrum | `getNormal()`, `getCenter()` (aus `m_transformation`) | `libs/qCC_db/include/ccPlane.h:100-103, :78-81` |
| Ebenengleichung | `getEquation(CCVector3& N, PointCoordinateType& constVal)` | `ccPlane.h:129`; `ccPlane.cpp:94-100` |
| Ausdehnung | `getXWidth()`, `getYWidth()` | `ccPlane.h:66-75` |
| Lokales KOS | `getTransformation()` → `ccGLMatrix` | `libs/qCC_db/include/ccGenericPrimitive.h:91-100` |
| Eckpunkte | Kein Getter; Rekonstruktion aus `(±xWidth/2, ±yWidth/2, 0)` + Transformation | `ccPlane.cpp:46-74` |
| ccFacet-Kontur | Echte Konturpolyline `m_contourPolyline` (statt Rechteck) | `libs/qCC_db/include/ccFacet.h:186-192` |

### F4 — Utilities
| Frage | Antwort | Beleg |
|---|---|---|
| Ebene-Ebene-Schnittgerade | **Nicht vorhanden** in CCCoreLib/qCC_db → selbst implementieren | Recherche negativ |
| Winkel zwischen Ebenen | Keine Utility → Skalarprodukt der Normalen, orientierungsfrei | Ableitung aus `getNormal()` |
| Punkt-zu-Ebene-Abstand | `computePoint2PlaneDistance()` (signiert) | `DistanceComputationTools.h:302` |
| ccPolyline-Konstruktion | `new ccPolyline(vertices)` → `reserve()` → `addPointIndex()` → `setClosed()` | `libs/qCC_db/src/ccFacet.cpp:269-273` |

### F5 — Multi-Selektion
| Frage | Antwort | Beleg |
|---|---|---|
| Selektion | `m_app->getSelectedEntities()` (`ccHObject::Container&`) | `libs/CCPluginAPI/include/ccMainAppInterface.h:150` |
| Selektionswechsel-Callback | `onNewSelection(...)` überschreiben | `ccStdPluginInterface.h:91` |
| Typfilter | `isA()` / `isKindOf()`; `CC_TYPES::PLANE = PRIMITIVE \| CC_PLANE_BIT` | `ccObject.h:297-299, :104` |
| Vorbild | `SeededPlanePlugin.cpp:102` (gleiche Struktur, anderer Typ) | ebd. |

### Implementierungsbefunde R0–R4 (2026-07-04, nicht erneut recherchieren)

| Frage | Antwort | Beleg |
|---|---|---|
| `ccPlane::getEquation()` vs. `getNormal()+getCenter()` | `getEquation()` liefert `N.P + constVal = 0` (Vorzeichen gegenüber `PlanarSurface::d` invertiert). Um Vorzeichenverwirrung zu vermeiden, rekonstruiert `PlanarEntityAdapter::fromPlane()` bewusst über `getNormal()`+`getCenter()` (`d = normal.dot(center)`), nicht über `getEquation()`. | `ccPlane.h:100-103,78-81,129`; `PlanarEntityAdapter.cpp` |
| `ccFacet::getPlaneEquation()`-Konvention | `[a,b,c,d]` mit `ax+by+cz=d` — exakt dieselbe Konvention wie `PlanarSurface::d` (`normal . x = d`), daher direkte Übernahme ohne Vorzeichenumkehr. | `ccFacet.h`; `PlanarEntityAdapter.cpp::fromFacet` |
| `ccPlane::getTransformation()` | Liefert die volle kumulierte Transformation (`m_transformation`), nicht die Konstruktions-Pose — nachträgliche Verschiebungen/Rotationen der Ebene in qCC werden von `fromPlane()` automatisch erfasst. | `ccGenericPrimitive.h:91-100`; `ccGenericPrimitive.cpp:226-259` |
| `ccFacet::getContour()` kann `nullptr` sein | `PlanarEntityAdapter::fromFacet()` prüft das und lehnt den Facet still ab (kein Crash, kein Log) — Kandidat für sichtbare Warnung in einer späteren Iteration. | `ccFacet.h` ("if any"); `PlanarEntityAdapter.cpp::fromFacet` |
| ccPolyline-Konstruktion für offene Kanten | Die `ccFacet.cpp:265-269`-Vorlage baut eine **geschlossene** Kontur (`setClosed(true)`, Vertices-Cloud als Parent). Für eine offene 2-Punkt-Ergebniskante ist stattdessen das Standalone-Muster aus `ccTracePolylineTool.cpp:159-161` korrekt: `ccPolyline` als Parent, Vertices-Cloud als Kind (`edge->addChild(vertices)`), **`setClosed(false)`**. Nicht die ccFacet-Vorlage 1:1 kopieren. | `ccFacet.cpp:265-273` (falsches Vorbild für offene Kanten); `qCC/ccTracePolylineTool.cpp:159-161` (richtiges Vorbild) |
| Nicht-modaler Werkzeugdialog mit Hauptfenster-Parent | `QDialog(parent, Qt::Tool)` statt `QDialog(parent)` verwenden (bereits als SeededPlane-T18-Fakt in `AGENTS.md` dokumentiert, hier erstmals in `PlaneRelationsDialog` angewendet) — ein normales `QDialog(parent)` kann bei synchronen DB-/Redraw-Updates hinter dem Hauptfenster verschwinden. | `AGENTS.md` T18; `PlaneRelationsDialog.cpp` |
| `onNewSelection()`-Gate vs. exakte Zählung | Bewusst zweistufig wie im Plan vorgesehen: `onNewSelection()` schaltet die Action bereits bei irgendeiner nicht-leeren Selektion frei (billig); die exakte Prüfung "≥ 2 planare Entitäten nach rekursiver Sammlung" passiert erst in `computeAndBuildResults()` beim tatsächlichen Lauf (Warnung + kein Ergebnis-Rebuild bei < 2). | `qPlaneRelations.cpp::onNewSelection`, `::computeAndBuildResults` |

### Implementierungsbefunde R5/R6 (2026-07-04, nicht erneut recherchieren)

| Frage | Antwort | Beleg |
|---|---|---|
| Drei-Ebenen-Schnittpunkt ohne CC-Utility | Kein fertiger Solver in CCCoreLib/qCC_db (wie schon F4 für Ebene-Ebene) — Cramer-Regel über Kreuzprodukte selbst implementiert: `p = (N_B×N_C·d_A + N_C×N_A·d_B + N_A×N_B·d_C) / det(N_A,N_B,N_C)`, konsistent mit der `PlanarSurface::d`-Konvention (`normal·x=d`). | `RelationEngine.cpp::computeCornerPoints` |
| Determinante als kombiniertes Degeneriertheits-Gate | `det(N_A,N_B,N_C) = N_A·(N_B×N_C)` (Skalares Tripelprodukt) erkennt sowohl zwei exakt parallele Normalen (linear abhängige Zeilen) als auch drei lediglich koplanare Normalen (z. B. drei Ebenen mit gemeinsamer Schnittgerade, "Buchseiten") in einem einzigen Schwellenwert-Check — kein separater Sonderfall für "zwei parallel" nötig. | `RelationEngine.cpp` (`kCornerDegenerateDetThreshold = 0.01`); Testfälle E3/E4 |
| Kantenverlängerung ohne gespeicherten Linien-Ursprung | `PlaneRelation` speichert keinen `linePoint`/`tMin`/`tMax`, nur `edgeStart`/`edgeEnd`/`edgeDirection`. Die Extension projiziert Eckpunkte direkt relativ zu `edgeStart` (`t = (corner-edgeStart)·edgeDirection`), was exakt dieselbe lokale Parametrisierung ergibt (t=0 an `edgeStart`, t=`edgeLength` an `edgeEnd`) — kein zusätzlicher Zustand nötig, da Eckpunkte laut Konstruktion exakt auf der Paar-Schnittgeraden liegen. | `RelationEngine.cpp::computeCornerPoints` Stufe 2 |
| `ccPointCloud`-Sichtbarkeit für Einzelpunkt-Marker | `setPointSize(unsigned)` (`ccGenericPointCloud.h`) + `setColor(ccColor::Rgb)` (füllt die RGBA-Tabelle, aktiviert aber keine Anzeige) + `showColors(true)` (`ccDrawableObject.h`) sind alle drei nötig für einen deutlich sichtbaren, einheitlich gefärbten 1-Punkt-Marker — `setColor()` allein reicht nicht. | `ccGenericPointCloud.h:264`; `ccPointCloud.cpp:2232-2243` (`setColor`); `ccDrawableObject.h:110` (`showColors`) |
| Reihenfolge Kantenverlängerung vs. Kanten-Entity-Erzeugung | `computeCornerPoints()` muss vor dem Bau der `ccPolyline`-Kanten aufgerufen werden (mutiert `relations` in place), sonst würden die entstandenen `ccPolyline`s die unverlängerte M1-Geometrie einfrieren. | `qPlaneRelations.cpp::computeAndBuildResults` |

### Implementierungsbefunde R7 (2026-07-04, nicht erneut recherchieren)

| Frage | Antwort | Beleg |
|---|---|---|
| AND-Regel über mehrere Kanten eines Tripels ohne Zusatzlogik | Ein `admissible`-Flag pro Kandidat startet `true` und wird beim Durchlaufen der Kantenpaare nur auf `false` gesetzt, nie zurück auf `true` — die AND-Verknüpfung über bis zu drei reale Kanten desselben Tripels ergibt sich daraus automatisch, ohne separate Aggregation am Ende. | `RelationEngine.cpp::computeCornerPoints` (Gate-4-Block) |
| Gruppierung "jenseits desselben Endes" wiederverwendet dieselbe Lookup wie Gate 2 | `relationByPair` (bereits für das topologische Gate aufgebaut) liefert auch für Gate 4 die Kandidaten-zu-Kante-Zuordnung — kein zweiter Index nötig. | `RelationEngine.cpp::computeCornerPoints` |
| T-Stoß-Fall ist strukturell immun gegen Abschattung | Kandidaten innerhalb des M1-geclippten Intervalls werden gar nicht in die "jenseits Start"/"jenseits Ende"-Gruppen einsortiert — sie bleiben beim Default `true`, unabhängig davon, wie viele andere Kandidaten auf derselben Linie liegen. Kein Sonderfall-Check nötig, ergibt sich aus der Gruppierungslogik selbst. | `RelationEngine.cpp::computeCornerPoints`; Testfall S3 |
| Gate 4 muss vor der `extendEdges`-Prüfung laufen | Damit S5 (`extendEdges=false`) weiterhin gefiltert wird, sitzt der Gate-4-Block vor dem `if (params.extendEdges)` der Stufe 2 — Akzeptanz ist geometrische Wahrheit, unabhängig von der Verlängerungs-Option. | `RelationEngine.cpp::computeCornerPoints` |

### F6–F10 — Interaktions-Machinerie für Meilenstein 3 (2026-07-04-Recherche, nicht erneut recherchieren)

| Frage | Antwort | Beleg |
|---|---|---|
| Picking für Plugins | `ccPickingHub::addListener(...)` bzw. On-Demand `startPicking(PickingParameters)` mit Modus `POINT_OR_TRIANGLE_PICKING`. **ACHTUNG:** `ENTITY_PICKING` erreicht den Hub NICHT (emittiert `entitySelectionChanged` statt `itemPicked`). `ccPlane` ist als `ccMesh`-Subklasse triangle-pickbar; `PickedItem` liefert `entity` + `P3D`. | `ccGLWindowInterface.cpp:2417-2445`; `ccPickingListener.h:30-55`; `ccGenericMesh.cpp:217-236` |
| Kamera-Konflikt-Landkarte | Links-Drag rotiert unter `MODE_TRANSFORM_CAMERA`; qBroom-Ausweg wäre `MODE_PAN_ONLY` ohne `INTERACT_ROTATE` (`qBroomDlg.cpp:1240,1294`) — für Klick-Move-Klick **nicht nötig**, stattdessen T16-Klick-vs-Drag-Diskriminierung bei erhaltener Rotation (SeededPlane-Muster, produktiv validiert, siehe `AGENTS.md`). | `qBroomDlg.cpp:1240,1294`; `AGENTS.md` T16 |
| Highlight | `ccDrawableObject::setTempColor()`/`enableTempColor()` wirkt direkt auf `ccPlane` (kein `showColors()` nötig, anders als `ccPointCloud`); Restore ausschließlich via `enableTempColor(false)`. | `ccDrawableObject.h:206-233`; `ccThicknessTool.cpp:31-72` |
| 2D-Gummiband | `ccPolyline` mit `set2DMode(true)`+`setForeground(true)`, Vertices in Bildschirmkoordinaten (`toCenteredGLCoordinates`), fixes Ende pro `mouseMoved` aus der 3D-Ankerposition via `camera.project()` reprojiziert, Update mit `redraw(true,false)` — überlebt dadurch auch Kamera-Rotationen zwischen den Klicks. `GL_LINE_STIPPLE` existiert im Repo nicht → durchgezogene Linie, Strichelung = Kosmetik-Backlog. | `ccTracePolylineTool.cpp:74-90,417-449` |
| `ccFacet` aus fertigem Polygon | Nicht direkt konstruierbar (`Create()` erzwingt Hüllenberechnung; `m_planeEquation` ohne public Setter) — relevant erst für R10 (Trimmen/Facet-Erzeugung), nicht für R9. `ccPlane::setXWidth/setYWidth(autoUpdate=true)` aktualisiert die Darstellung selbstständig. | `ccFacet.cpp:137-238`; `ccPlane.h:84-97`; `ccGenericPrimitive.cpp:226-235` |
| Results-Root unter beliebigem Baumknoten (R8-Mechanik) | `ccDBRoot::addElement()` reparentet NUR, wenn `object->getParent() == nullptr`; ist der Parent vor `m_app->addToDB(obj)` bereits per `parent->addChild(obj)` gesetzt, fügt `addElement()` das Objekt korrekt (mit `beginInsertRows`/`endInsertRows`) unter diesem Parent in den DB-Baum ein, statt es an die Wurzel zu hängen. Kein anderes Plugin im Repo nutzt dieses Muster (qRANSAC_SD baut seine Ergebnisgruppe komplett unparented und hängt sie erst am Ende per `addToDB()` an die Wurzel) — verifiziert direkt am Framework-Code, kein Analogieschluss. | `ccDBRoot.cpp:375-418` (`addElement`); Gegenbeispiel `qRANSAC_SD.cpp:317,878-939` |

### Implementierungsbefunde R8/R9 (2026-07-04, nicht erneut recherchieren)

| Frage | Antwort | Beleg |
|---|---|---|
| LCA-Berechnung ohne Baum-Utility | Kein fertiger "lowest common ancestor"-Helfer in `ccHObject`/qCC_db — pro Entität die `getParent()`-Kette bis zur Wurzel sammeln, umkehren (wurzel-zuerst) und die Ketten von vorne paarweise vergleichen, bis sie divergieren. Fallback `m_app->dbRootObject()` bei leerer Menge oder Divergenz direkt an der Wurzel. | `qPlaneRelations.cpp::findCommonAncestor` |
| Replace-Erkennung über Metadaten statt Pointer | `findExistingResultsRoot()` iteriert die direkten Kinder des LCA-Knotens und prüft `PlaneRelations.CollectionType=="RelationResults"` — funktioniert unabhängig davon, ob `m_resultsRoot` (Komfort-Cache) noch gültig ist oder durch einen anderen Lauf/Session-Neustart veraltet wäre. | `qPlaneRelations.cpp::findExistingResultsRoot` |
| `ccPickingHub` statt manueller Klick-Erkennung für R9 | `ccGLWindowInterface::startPicking()`/`PickingParameters` sind **protected** — Plugins können sie nicht direkt aufrufen (Korrektur der ursprünglichen F6-Annahme). Der einzige Plugin-Weg ist `ccPickingHub::addListener(this, exclusive, autoStart, mode)` + `ccPickingListener::onItemPicked()`. Bonus: das Fenster diskriminiert Klick-vs-Drag bereits intern (`doPicking()` läuft nur bei `!mouseHasMoved`), wodurch die T16-Press/Drag/Release-Logik für den Bildaufbau-Teil (Rotation) nicht mehr manuell nachgebaut werden muss — nur `INTERACT_SIG_MOUSE_MOVED` wird für das Gummiband zusätzlich benötigt. | `ccGLWindowInterface.h:1101-1133` (protected); `ccPickingHub.h:60-63`; `ccGLWindowInterface.cpp:6041-6050,6777-6792` (`doPicking`/`mouseHasMoved`-Gate) |
| Voraussetzung für `ccPickingHub`-Picking | `ccGui::ParamStruct::singleClickPicking` (Default `true`) steuert, ob ein Klick überhaupt einen deferred Pick auslöst — dieselbe Abhängigkeit gilt für alle bereits produktiven Picking-Tools (qCompass, Point-Pair-Registration) und wird hier nicht gesondert behandelt. | `ccGuiParameters.cpp:114` |
| `ccPolyline::setTempColor()` für 2D-Overlay-Entities | Funktioniert direkt (kein `setColor`+`showColors` nötig, siehe F8/F9-Fakten) — im Gegensatz zur `ccPointCloud`-Eckpunktmarker-Historie aus R5/R6. | `ccPolyline.cpp:222-223` (`isColorOverridden()`-Pfad in `drawMeOnly`) |
| `addToOwnDB()`-Default löscht beim Entfernen NICHT automatisch | `addToOwnDB(obj, noDependency=true)` hängt mit `DP_NONE` (nicht `DP_PARENT_OF_OTHER`) an — `removeFromOwnDB()` entfernt nur, löscht aber nicht. Eigens erzeugte Overlay-Entities (Gummiband, Ankermarker) müssen nach `removeFromOwnDB()` explizit `delete`t werden (kaskadiert über die normale `addChild()`-Default-Lösch-Semantik auf die Vertex-Wolken). | `ccGLWindowInterface.cpp:1222-1247` |

## 4. Architektur (entschieden)

```
qPlaneRelations/
├── RelationEngine.{h,cpp}      # CC-/Qt-frei (nur CCCoreLib-Basistypen wie CCVector3d,
│                               # <vector>, <cmath>) — Muster PlaneFitter/RegionGrower
├── PlanarEntityAdapter.{h,cpp} # einzige qCC_db-Grenzschicht: ccPlane/ccFacet → PlanarSurface
├── qPlaneRelations.{h,cpp}     # Plugin-Interface, Selektion, Orchestrierung, Ergebnis-Erzeugung
├── ui/…, Dialogklasse          # Parameter + Relationstabelle
└── tests/                      # eigenes Test-Executable (CMake-Option, Default OFF)
```

**Kern-Datentyp (CC-frei):**
`PlanarSurface { Vector3 normal (normiert); double d (Ebenengleichung N·x = d);
std::vector<Vector3> boundary (geschlossenes Randpolygon in 3D, in der Ebene liegend);
std::string sourceName; int id; }`
- ccPlane → Rechteck-Boundary aus Breite/Höhe + Transformation rekonstruieren (F3).
- ccFacet → Konturpolyline übernehmen.

**Relationstypen und Klassifikation (orientierungsfrei, θ = Winkel der Normalen, auf [0°, 90°] gefaltet):**
1. **Koplanar:** θ ≤ Parallel-Winkeltoleranz UND gegenseitiger Ebenenabstand ≤ Koplanar-Abstandstoleranz. Nur Tabelleneintrag, keine Geometrie.
2. **Parallel:** θ ≤ Parallel-Winkeltoleranz, nicht koplanar. Abstand nach qFacets-Formel `min(|AB·N₁|, |AB·N₂|)` (A, B = Flächenzentren). Nur Tabelleneintrag.
3. **Schneidend:** sonst. Winkel + ggf. geclippte Schnittkante; Orthogonal-Flag wenn |90° − θ| ≤ Parallel-Winkeltoleranz.

**Schnittkanten-Berechnung (Kernstück, verbindliche Semantik):**
1. Unendliche Schnittgerade L beider Ebenen: Richtung `dir = N₁ × N₂` (normiert), Aufpunkt
   über das 2×2-Gleichungssystem der beiden Ebenengleichungen (Implementierung frei,
   Tests sind die Wahrheit).
2. **Pro Entität ein Parameterintervall auf L** (L liegt in beiden Ebenen → pro Entität ein
   reines 2D-Problem in deren Ebene):
   a) Schnittpunkte von L mit den Randpolygon-Kanten bestimmen. Bei ≥ 2 Schnittpunkten:
      Intervall `[t_min, t_max]` der Schnittpunkte (bei nicht-konvexen Konturen mit mehreren
      Durchgängen: konvexe Hülle des Parameterbereichs — M1-Vereinfachung, dokumentieren).
   b) Bei 0 Schnittpunkten (Gerade verfehlt das Polygon): minimalen 2D-Abstand zwischen L
      und den Randkanten (Segment-Gerade-Abstand, nicht nur Vertex-Abstand!) berechnen.
      Ist er ≤ Nähe-Gate: Intervall = Projektion aller Polygon-Vertices auf L. Sonst: kein
      Intervall → keine Kante. **Grund:** fängt den Realfall "Wandunterkante liegt wegen
      SLAM-Rauschen 2 cm neben der theoretischen Schnittlinie" ein, verwirft aber
      Phantom-Kanten weit entfernter Flächenpaare.
3. **Kante = Schnitt der beiden Intervalle.** Leer oder Länge ≤ ε → keine Kante.

**Warum so:** Zwei nicht-parallele Ebenen schneiden sich mathematisch immer — relevant ist
nur das Geradenstück, wo sich die *realen* Flächen treffen. Ohne Clipping+Gate erzeugte ein
Dachstuhl mit 50 RANSAC-Ebenen ~1225 Phantom-Geraden.

**Komplexität:** Paarweise O(n²) ist für realistische n (< einige hundert) unkritisch; als
billiger Vorfilter dient ein Bounding-Box-Abstandscheck (aufgeweitet um das Nähe-Gate).

**Parameter (alle im Dialog, Defaults für SLAM-Daten ±1,5 cm / MLS 5 cm):**
| Parameter | Default | Bedeutung |
|---|---|---|
| Nähe-Gate | 0.05 (Cloud-Einheiten, i. d. R. m) | max. Abstand Randpolygon ↔ Schnittgerade, damit eine Kante entsteht |
| Parallel-Winkeltoleranz | 2.0° | Klassifikationsgrenze parallel/schneidend, auch fürs Orthogonal-Flag |
| Koplanar-Abstandstoleranz | 0.02 | max. gegenseitiger Ebenenabstand für "koplanar" |
| Min. Kantenlänge ε | 0.01 | kürzere Kanten verwerfen (numerisches Rauschen) |

**Ergebnis-Metadaten (Schema analog SeededPlane/T15, via `ccObject::setMetaData(QVariantMap, true)`):**
- Auf jeder Kanten-Polyline: `PlaneRelations.SchemaVersion=1`, `.Type="IntersectionEdge"`,
  `.AngleDeg`, `.Orthogonal` (bool), `.Length`, `.SourceA`/`.SourceB` (Objektnamen),
  `.DirX/.DirY/.DirZ`.
- Auf dem Results-Root (`"Plane Relations"`, Kind des gemeinsamen Eltern-Knotens bzw. der
  DB-Root): `PlaneRelations.SchemaVersion`, `.CollectionType="RelationResults"`,
  `.SourcePlugin="qPlaneRelations"`, `.EntityCount`, `.PairCount`.

**Eingabe-Sammlung:** Für jede selektierte Entität rekursiv alle Kinder (inkl. ihrer selbst)
einsammeln, die `isKindOf(CC_TYPES::PLANE)` oder `isA(CC_TYPES::FACET)` erfüllen; Duplikate
(mehrfach überdeckte Selektion) über Objekt-Pointer dedupen. Damit funktionieren gleichwertig:
qRANSAC-Gruppe anklicken, gekepter SeededPlane-Results-Knoten, N einzeln selektierte Planes.
Action aktiv, sobald die Sammlung ≥ 2 planare Entitäten ergäbe (in `onNewSelection` günstig
prüfen: Selektion nicht leer genügt als Freischaltung, exakte Zählung erst beim Start).

**Ergebnis-Semantik:** Jeder Lauf ersetzt den vom Plugin verwalteten Results-Knoten
(Replace-Semantik wie SeededPlane T1). Kein Keep/Undo in M1 — der Lauf ist nicht-destruktiv
gegenüber den Quellen und jederzeit wiederholbar.

## 5. Roadmap M1

Reihenfolge verbindlich; ein Task = mindestens ein eigener Commit; Build (Release-Target)
nach jedem Task grün; qCC-Validierung gesammelt am Ende (Mensch).

### R0 — Plugin-Skelett — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Ordner `plugins/core/Standard/qPlaneRelations`, CMake-Flag
`PLUGIN_STANDARD_QPLANE_RELATIONS` (Default OFF), Registrierung als
`ccStdPluginInterface`, QAction (aktiv bei nicht-leerer Selektion via `onNewSelection`),
Icon/Name/Beschreibung, leerer Dialog öffnet. Struktur/`info.json`/CMakeLists nach Vorbild
SeededPlanePlugin. **Akzeptanz:** Build grün, Plugin lädt in qCC, Action schaltet mit Selektion.

### R1 — RelationEngine + Testsuite (Kernstück, CC-frei) — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
`RelationEngine` implementiert Klassifikation und Schnittkanten-Semantik aus Abschnitt 4
vollständig auf `PlanarSurface`-Eingaben. Eigenes Test-Executable (CMake-Option
`PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS`, Default OFF, CTest-registriert, kein externes
Framework — Muster SeededPlane-T10). **Verbindliche Testfälle:**
1. Zwei orthogonale Rechtecke mit realem Kontakt (Wand/Boden) → genau eine Kante, Winkel 90°,
   Orthogonal-Flag, Länge = Kontaktbreite (Toleranz 1e-6).
2. Gleiche zwei Ebenen, aber entlang der Schnittgeraden disjunkt verschoben
   (Intervalle überlappen nicht) → keine Kante, Relation bleibt "schneidend" in der Liste.
3. Wand endet 1 m über dem Boden (kein Polygon-Kontakt, Abstand > Gate) → keine Kante;
   mit Gate = 1,1 m → Kante (Gate-Wirksamkeit als Positiv/Negativ-Paar).
4. Boden mittig von Wand gekreuzt (Schnittgerade läuft durchs Polygon-*Innere*, alle
   Boden-Vertices weit weg) → Kante entsteht, Länge = Sehnenlänge. **Absicherung gegen den
   Vertex-Abstand-Fehler; Kanten-Schnittpunkte statt Vertex-Distanz sind Pflicht.**
5. Parallele Ebenen, Abstand 0,5 → Typ Parallel, Distanz 0,5 (qFacets-Formel), keine Kante.
6. Koplanar (Versatz 0,01 < Toleranz 0,02) → Typ Koplanar.
7. 60°-Winkel; zusätzlich eine Normale geflippt → identisches Ergebnis (Orientierungsfreiheit).
8. Fast-parallel (θ = 1° < Toleranz 2°) → Parallel, keine numerisch fragile Kante.
9. Nicht-konvexe Boundary (L-Form) mit Geraden-Durchgang → Kante = konvexe Hülle des
   Parameterbereichs (M1-Semantik explizit festgenagelt).
10. Negativ-Nachweis: eine Toleranz absichtlich verstellen → mindestens ein Test schlägt
    nachweislich fehl (kurz im Handoff dokumentieren).
**Akzeptanz:** alle Tests grün, Negativ-Nachweis erbracht, keine qCC-/Qt-Includes im Engine-Code.

### R2 — PlanarEntityAdapter + Eingabe-Sammlung — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Rekursive Sammlung gemäß Abschnitt 4, Konvertierung ccPlane (Rechteck-Rekonstruktion,
F3-Belege nutzen) und ccFacet (Kontur übernehmen) → `PlanarSurface`. Dedupe. Metadaten
(falls vorhanden, z. B. `SeededPlane.RMS`) nur durchreichen, nie voraussetzen.
**Akzeptanz:** Unit-testbar ist hier wenig (qCC_db-gebunden) — dafür Logging der gesammelten
Entitäten (Name, Typ, Boundary-Punktzahl) für die manuelle Validierung.

### R3 — Ergebnis-Erzeugung — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Kanten als `ccPolyline` (Konstruktion nach `ccFacet.cpp:269-273`), benannt
`"Edge <A> ∩ <B>"`, unter Results-Knoten `"Plane Relations"`; Metadaten-Schema aus
Abschnitt 4 auf Kanten und Root; Replace-Semantik beim erneuten Lauf.
**Akzeptanz:** Kanten sichtbar, Metadaten im Properties-Panel, zweiter Lauf erzeugt keine Duplikate.

### R4 — Dialog — ✅ ERLEDIGT (2026-07-04, in qCC validiert)
Parameterfelder (4 Werte mit Defaults), "Compute Relations"-Button, Relationstabelle
(Spalten: A, B, Typ, Winkel [°], Abstand, Kantenlänge; Orthogonal-Paare markiert),
Statuszeile ("N Entitäten, M Paare, K Kanten"). Kein Debug-Bereich nötig — die Tabelle
IST das Produkt. **Akzeptanz:** Lauf aus dem Dialog, Tabelle konsistent zur 3D-Ansicht.

**M1-Abnahme durch Johannes (2026-07-04), Praxisszene:** 10 Entitäten / 45 Paare /
4 Kanten. Nähe-Gate wirksam bestätigt, keine Phantom-Kanten zwischen entfernten
Flächenpaaren, Metadaten im Properties-Panel sichtbar und korrekt (Kanten- und
Root-Ebene). Alle 6 Punkte der Prüfliste unten bestanden.

**Praxisbefund (Motivation für R5/R6):** Kanten enden dort, wo das Region Growing der
zuliefernden Quellfläche (SeededPlane oder qRANSAC_SD) endet, nicht notwendigerweise
dort, wo sich die realen Flächen tatsächlich träfen. Die Clipping-Semantik selbst
arbeitet korrekt (sie clippt exakt auf die gelieferte Randpolygon-Geometrie) — sie
spiegelt aber unmittelbar die Unvollständigkeit der Eingabe-Polygone wider (z. B. eine
Wand, deren Region-Growing kurz vor der Zimmerecke aus Toleranzgründen stoppt). Fachlich
sichtbarste Lücke: Raumecken (Wand/Wand/Boden) erscheinen nicht als Punkt, und die drei
beteiligten Kanten laufen nicht bis zur tatsächlichen Ecke durch. Motiviert R5/R6
(Drei-Ebenen-Eckpunkte + Kantenverlängerung bis zum jeweils nächstgelegenen validierten
Eckpunkt).

### Manuelle qCC-Abnahme M1 (gesammelt nach R4, bestanden 2026-07-04)
1. SeededPlane-Szene: gekepten Results-Root selektieren → Lauf → Wand/Boden-Kanten korrekt,
   Winkel plausibel.
2. qRANSAC_SD-Szene (Dachstuhl o. ä.): Root-Gruppe selektieren → Lauf → Grate/Kehlen als
   Kanten, KEINE Phantom-Kanten zwischen entfernten Flächen.
3. Gemischte Selektion (SeededPlane-Planes + qRANSAC-Gruppe) → ein konsistentes Ergebnis
   (Quellenagnostik-Nachweis).
4. Parallel-Fall real (zwei gegenüberliegende Wände) → Abstand in Tabelle ≈ Raummaß.
5. Toleranzen im Dialog verändern → Ergebnis reagiert nachvollziehbar.
6. Zweiter Lauf ersetzt Ergebnisse (keine Duplikate); Quell-Entitäten unverändert.

### R5 — RelationEngine: Eckpunkte + Kantenverlängerung (Meilenstein 2, CC-frei)
**Stufe 1 — Drei-Ebenen-Eckpunkte.** Für jedes Tripel (A,B,C) der Eingabeflächen:
1. Eckpunkt = Lösung des 3×3-Systems der Ebenengleichungen. Numerisches
   Nicht-Degeneriertheits-Gate: `|det(N_A,N_B,N_C)| >= 0.01` (Normalen normiert; interne
   Konstante, im Code dokumentieren), sonst kein Eckpunkt (fängt auch zwei parallele
   Ebenen im Tripel ab).
2. Topologisches Plausibilitäts-Gate: mindestens 2 der 3 Paarrelationen des Tripels haben
   eine tatsächliche Kante (`hasEdge`). Begründung: Kanten beweisen realen Flächenkontakt;
   ein Tripel ohne mindestens zwei reale Kontakte erzeugt keinen glaubwürdigen Eckpunkt.
   Bewusst **nicht** über Polygon-Nähe gaten — der Nutzfall ist gerade der Eckpunkt
   jenseits unvollständig gewachsener Polygone.
3. Abstands-Sanity: Für jede existierende Kante des Tripels muss
   `dist(Eckpunkt, Kanten-Segment) <= MaxCornerDist` sein (neuer Parameter, Default 1.0
   Cloud-Einheiten). Verhindert Ausreißer-Ecken fast-degenerierter Tripel und begrenzt
   implizit die Verlängerungsdistanz in Stufe 2.
Ergebnis-Datentyp: `CornerPoint { position; ids der drei Flächen; edgeCount (2 oder 3) }`.

**Stufe 2 — Kantenverlängerung** (per Flag in `RelationParams`, Default an). Für jede
Kante (Paar A,B): akzeptierte Eckpunkte aller Tripel, die A und B enthalten, auf den
Kantenparameter t projizieren (liegen konstruktionsbedingt exakt auf der Geraden). Pro
Kantenende: liegt mindestens ein solcher Eckpunkt außerhalb des Intervalls jenseits
dieses Endes, Ende bis zum nächstgelegenen dieser Eckpunkte verlängern. Niemals
verkürzen (Eckpunkt innerhalb des Intervalls ⇒ keine Änderung). Engine-Output pro Kante
zusätzlich: `extendedStart`/`extendedEnd` (bool), `clippedLength` (Länge vor
Verlängerung).

**Akzeptanz:** 9 neue Testfälle E1–E9 (siehe Handoff für den Katalog) plus die
bestehenden 9 M1-Testfälle bleiben grün; Negativ-Nachweis erbracht; keine qCC-/Qt-Includes
im Engine-Code.

**R5/R6-Abnahmestand (Teilbefund Johannes, 2026-07-04):** Eckpunkte werden in echten Szenen
gefunden, Kantenverlängerung sichtbar korrekt. **ABER:** Überflüssige Eckpunkte an
Linienkreuzungen jenseits eines bereits terminierenden Eckpunkts derselben Linie (Kandidat
passiert Determinanten-, Topologie- und Abstands-Gate, aber es fehlt eine Ordnungsprüfung
entlang der Linie). **R5/R6 bleiben "in Abnahme", nicht validiert** — motiviert R7.

### R6 — Ergebnis-Entitäten + Dialog (Meilenstein 2)
1. Eckpunkte als Ergebnis-Entitäten unter dem `"Plane Relations"`-Root, flach neben den
   Kanten: pro Eckpunkt eine 1-Punkt-`ccPointCloud`, Name `"Corner <A> ∩ <B> ∩ <C>"`,
   deutlich sichtbar (Punktgröße ≥ 8, markante Einheitsfarbe). Metadaten:
   `PlaneRelations.SchemaVersion`, `.Type="CornerPoint"`, `.SourceA/B/C`, `.EdgeCount`.
2. Kanten-Metadaten erweitert: `.Extended` (bool), `.ClippedLength`; `.Length` ist die
   finale (ggf. verlängerte) Länge. Root zusätzlich `.CornerCount`.
3. Dialog: Spinbox "Max. corner distance" (Default 1.0), Checkbox "Extend edges to
   corners" (Default an), Statuszeile um `", C Ecken"` erweitert (ASCII wie gehabt).
   Replace-Semantik unverändert (Root wird als Ganzes ersetzt).
**Akzeptanz:** Eckpunkte sichtbar und benannt, Kanten-Metadaten korrekt erweitert,
Dialog-Controls wirken nachvollziehbar, Replace-Semantik weiterhin ohne Duplikate.

### R7 — Abschattungs-Gate für Eckpunkte (RelationEngine, CC-frei) — ✅ ERLEDIGT (2026-07-04, IN QCC VALIDIERT: Abnahme Johannes — überflüssiger Eckpunkt der Originalszene verschwunden, Regressionen 1/2/4 und Replace-Semantik bestanden. Damit R5–R7 komplett validiert.)

**Neuer Befund aus derselben Abnahme (motiviert R8):** Ein erneuter Lauf auf Flächen von
Wolke B löscht den bestehenden Results-Root von Wolke A — die Replace-Semantik ist global
(`m_resultsRoot`, ein einziger gecachter Zeiger pro Plugin-Instanz), obwohl fachlich pro
Szene/Wolke getrennte Ergebnisse erwartet werden. Wird durch R8 behoben (Scoping auf den
gemeinsamen Eltern-Knoten der Quell-Entitäten).


**Motivation:** R5/R6-Praxisbefund (siehe oben) — Kandidaten jenseits eines bereits
terminierenden Eckpunkts derselben Linie passierten Gates 1-3 unverändert und erzeugten
überflüssige Eckpunkte/zu weite Verlängerungen.

**Semantik: Gate 4, nach den bestehenden drei Gates (Determinante, Topologie, Abstand).**
1. Kandidatenmenge = alle Eckpunkte, die Gates 1-3 passiert haben (fest, ein einziger Pass).
2. Für jeden Kandidaten K und jedes Paar (X,Y) seines Tripels mit `hasEdge`: K auf den
   Kantenparameter t der Paar-Linie projizieren (liegt konstruktionsbedingt exakt auf ihr).
   K ist auf dieser Linie zulässig, wenn
   a) t innerhalb des M1-geclippten Kantenintervalls liegt (T-Stoß-Fall, vgl. E8), ODER
   b) K unter allen Kandidaten der festen Menge, die jenseits DESSELBEN Endes liegen, der
      dem Kantenende nächstgelegene ist.
3. K wird akzeptiert, wenn er auf JEDER seiner realen Kantenlinien zulässig ist (AND über
   alle `hasEdge`-Paare des Tripels). Sonst verworfen ("abgeschattet").
4. Bewusste M2-Vereinfachung (dokumentiert, nicht implementiert): Das Verwerfen eines
   abgeschatteten Kandidaten könnte theoretisch einen dahinterliegenden freigeben — auf eine
   Fixpunkt-Iteration wird verzichtet, bis ein realer Fall sie erzwingt.
5. Stufe 2 (Kantenverlängerung) arbeitet unverändert, aber ausschließlich auf der
   akzeptierten Menge nach Gate 4 — auch wenn `extendEdges=false` (Akzeptanz ist geometrische
   Wahrheit, unabhängig von der Verlängerungs-Option).

**Implementierung:** `RelationEngine::computeCornerPoints()`, neuer Block zwischen Stufe 1
(Gates 1-3) und Stufe 2 (Extension). Pro Kantenpaar (aus derselben `relationByPair`-Lookup wie
Gate 2) werden die referenzierenden Kandidaten nach "jenseits Start"/"jenseits Ende" gruppiert;
je Gruppe überlebt nur der mit dem zum jeweiligen Ende nächstgelegenen `t`. Kandidaten
innerhalb des Intervalls werden gar nicht gruppiert (immer zulässig auf dieser Linie). Ein
`admissible`-Flag pro Kandidat startet `true` und wird nur auf `false` gesetzt — die AND-Regel
über mehrere Kanten desselben Tripels ergibt sich daraus automatisch ohne Zusatzlogik.

**Verbindliche neue Testfälle S1-S5 (siehe `test_relation_engine.cpp`, alle 19 bestehenden
Testfälle bleiben grün, 24/24 gesamt):**
- S1: Praxisbefund-Reproduktion — Kandidat P2 jenseits desselben Endes wie der näher liegende
  akzeptierte Eckpunkt P1 wird verworfen, Kante verlängert exakt bis P1.
- S2: Regression E7-Muster — Kandidaten jenseits BEIDER Enden werden unabhängig behandelt und
  beide akzeptiert (Abschattung wirkt nur pro Ende).
- S3: Regression E8-Muster — T-Stoß-Kandidat (Fall a) plus Kandidat jenseits eines Endes
  (Fall b) auf derselben Linie: beide akzeptiert (Fall a schattet Fall b nicht ab).
- S4: AND-Regel — ein auf Linie 1 zulässiger, aber auf Linie 2 (ebenfalls `hasEdge`)
  abgeschatteter Kandidat wird verworfen.
- S5: `extendEdges=false` — Gate 4 filtert die Eckpunkte trotzdem.

**Negativ-Nachweis:** Gate 4 probeweise deaktiviert (`if (false)` um den neuen Block) →
S1, S4, S5 schlagen korrekt fehl (21/24) → zurückgestellt, wieder 24/24 grün, dann committet.

**Akzeptanz:** 24/24 Tests grün, Negativ-Nachweis erbracht, keine qCC-/Qt-Includes im
Engine-Code, Release-Target grün.

### R8 — Results-Root-Scoping (Fix des Abnahme-Befunds) — ✅ ERLEDIGT (2026-07-04, automatisiert/Build validiert, qCC-Abnahme aussstehend)
**Semantik:** Der Results-Root wird unter dem gemeinsamen Eltern-Knoten aller Quell-
Entitäten des Laufs eingehängt (tiefster gemeinsamer Vorfahre im DB-Baum via `getParent()`-
Kette; Fallback DB-Root bei szenenübergreifender Selektion oder leerer Eingabe). Ersetzt
wird ausschließlich ein unter DIESEM Eltern-Knoten vorhandener früherer Root, erkannt über
Metadaten (`PlaneRelations.CollectionType=="RelationResults"`), nicht über den gecachten
Member-Pointer (der bleibt nur Komfort-Cache für den zuletzt erzeugten Root). Roots unter
anderen Eltern bleiben unangetastet. Mechanik siehe F6–F10-Tabelle oben (`addElement()`-
Parent-Respekt).
**Akzeptanz:** Lauf auf Flächen von Wolke A, dann Lauf auf Flächen von Wolke B → beide
Roots koexistieren (je unter ihrer Wolke); erneuter Lauf auf B ersetzt nur Bs Root,
erneuter Lauf auf A nur As. Interaktive Kanten (R9) folgen derselben Regel.

### R9 — Interaktiver Modus: Klick-Move-Klick → erzwungene Kante (Meilenstein 3) — ✅ ERLEDIGT (2026-07-04, R9a testautomatisiert/28/28 grün, R9b Build grün, qCC-Abnahme aussstehend)
**Engine (R9a, CC-frei):** `RelationEngine::computeForcedEdge(A, B, params)` — für
nicht-parallele Paare Schnittgerade wie gehabt, aber Intervall = Vereinigung der
Vertex-Projektionen beider Boundaries (kein Nähe-Gate, kein Schnitt der Intervalle) — die
Kante überspannt beide Flächen inklusive Lücke. Für parallele/koplanare Paare kein
Ergebnis, aber unterscheidbarer Rückgabegrund (Status-Feedback). Ergebnis trägt
`forced=true`.

**UI (R9b):** Dialog-Toggle "Pick Pair (Esc)" (Muster: SeededPlane-Capture, T4b/T16/T17).
Aktivierung lässt den Kamera-Interaktionsmodus unverändert (Rotation/Pan/Zoom zwischen den
Klicks bleiben voll erhalten), setzt nur `INTERACT_SIG_LB_CLICKED`/`INTERACT_SIG_MOUSE_MOVED`
additiv. Picking on-demand per `startPicking(POINT_OR_TRIANGLE_PICKING)` an Klick-Positionen
(kein Hover-Picking während der Move-Phase). Klick-vs-Drag über T16-Diskriminierung. Klick 1
setzt Anker (Highlight, 3D-Ankerpunkt, 2D-Gummiband); Klick 2 auf zweite Fläche berechnet
die erzwungene Kante additiv unter dem R8-gescopten Results-Root (`.Type="InteractiveEdge"`,
`.Forced=true`); nur ein Makro-Lauf räumt den Root ab. Zweistufige ESC-Leiter (T17): mit
Anker → nur Geste abbrechen, Modus bleibt aktiv; ohne Anker → Modus beenden (vollständiger
Teardown, auch bei Dialog-Schließen).
**Akzeptanz:** siehe Kickoff-Prompt/Handoff — Rotation zwischen den Klicks funktioniert,
Kante überspannt Lücke, additive Kanten, R8-Scoping über zwei Wolken, ESC-Leiter
zweistufig, kein Zustandsleck nach Modusende.

**R8/R9-Abnahme (2026-07-04) durch Johannes: manuell in qCC bestanden.** Vier
Abnahmebefunde protokolliert, adressiert durch R9c/R9d/R9e (siehe unten):
- **B1:** Ebene nicht selektierbar, wenn Wolkenpunkte davor/nahe liegen — Klick bleibt
  ohne Wirkung und ohne Feedback (Okklusion durch die Punktwolke beim CPU-Picking).
- **B2:** Punktwolke stört im interaktiven Modus; Ausblenden über den DB-Tree-Haken
  blendet die untergeordneten Ebenen mit aus (der Haken steuert `isEnabled()`, das laut
  `ccHObject::draw()`/`isBranchEnabled()` die komplette Unterbaum-Kette abschaltet).
  Workaround des Users: Property "visible" der Wolke (steuert stattdessen `isVisible()`,
  wirkt nicht auf Kinder).
- **B3:** Compute Relations löscht interaktiv erzeugte Kanten mit (Replace-Semantik
  entfernt den gesamten Results-Root, in dem auto- und interaktive Ergebnisse bislang
  ununterscheidbar nebeneinander hängen).
- **B4:** Beim Öffnen des Dialogs läuft die Compute-Funktion automatisch (löscht
  Alt-Ergebnisse); die dabei erzeugten Linien/Punkte sind im DB-Tree vorhanden, aber in
  keiner 3D-Ansicht sichtbar, auch isoliert nicht.

### R9c — Kein Auto-Compute beim Öffnen; Ergebnis-Sichtbarkeit
**Verifikation zuerst (V1/V2, Befunde siehe Handoff):**
- V1: Nachweis im Code, wo der Dialog beim Öffnen den Compute-Pfad auslöst.
- V2: Prüfen, ob erzeugte Entities auf dem Compute-Pfad eine Display-Zuweisung
  (`setDisplay_recursive` + Redraw) und `visible=true` erhalten.

**Umsetzung:**
1. Dialog öffnet passiv: keine Berechnung, keine Löschung, keine neuen Entities. Tabelle
   startet leer (Hinweistext zulässig). Berechnung ausschließlich über den
   Compute-Button.
2. Display-Zuweisung + Sichtbarkeit auf dem Button-Pfad absichern (zentrale Stelle pro
   Entity-Erzeugungsfunktion, kein verstreutes Duplikat), sodass Ergebnisse unmittelbar
   nach Compute in der aktiven 3D-Ansicht sichtbar sind.

**Akzeptanz:** Dialog öffnen mit bestehenden Ergebnissen im Tree → nichts gelöscht/neu
erzeugt. Compute-Button → Ergebnisse sofort sichtbar, ohne manuelles Tree-Hantieren.

### R9d — Replace-Schutz für interaktive Ergebnisse
**Verifikation zuerst (V3, Befunde siehe Handoff):** Nachweis, wo interaktive Ergebnisse
im Tree eingehängt werden und dass die R8-Replace-Logik sie derzeit miterfasst.

**Umsetzung:**
1. Alle vom Plugin erzeugten Entities erhalten Metadaten-Tag
   `PlaneRelations.Source = "auto" | "interactive"`.
2. Replace-Semantik von Compute Relations löscht ausschließlich Entities mit
   `source == "auto"`. Entities ohne Tag (Alt-Bestände, Nutzer-eigene Objekte) werden
   NICHT gelöscht.
3. Interaktive Ergebnisse landen in einem Unterordner "Interactive" unter dem
   jeweiligen Results-Root (nur Ordnung; der Löschschutz hängt am Tag, nicht am Ordner).
4. Kein automatisierter Test (Replace-/Scoping-Logik ist qCC_db-/DB-Baum-gebunden, nicht
   im CC-freien Testbaum abbildbar) — manueller Prüfpunkt statt Pseudo-Test.

**Akzeptanz:** Compute → interaktive Kante erzeugen → Compute erneut: Auto-Ergebnisse
ersetzt, interaktive Kante unverändert vorhanden und sichtbar.

### R9e — Picking-Ergonomie im interaktiven Modus
**Verifikation zuerst (V4/V5, kritisch, Befunde siehe Handoff):**
- V4: Was liefert der PickingHub-Listener, wenn der Pick einen Wolkenpunkt trifft?
- V5: Sind Entities mit `visible == false` vom CPU-basierten Picking ausgenommen? Wenn
  NEIN: stoppen, Befund dokumentieren, Alternativen skizzieren statt eigenmächtig einen
  anderen Mechanismus umzusetzen.

**Umsetzung (unter der Annahme V5 = ja):**
1. Checkbox im interaktiven Dialog: "Punktwolken ausblenden". Wirkung: setzt
   `visible = false` auf allen Punktwolken, die planare Kandidaten-Entities enthalten
   (Kinder bleiben sichtbar — derselbe Mechanismus wie die Objekt-Property "visible").
   Vorherigen Sichtbarkeitszustand je Wolke merken; bei Deaktivieren der Checkbox UND bei
   Modus-Ende (Keep, ESC, Schließen) vollständig wiederherstellen. Default: aus.
2. Pick trifft Nicht-Ebenen-Entity (z. B. Wolke): Modus bleibt aktiv, Statuszeile meldet
   kurz "Punktwolke getroffen — planare Fläche wählen oder Punktwolken ausblenden". Kein
   Abbruch, kein Absturz.

**Akzeptanz:** Checkbox an → Wolken verschwinden, Ebenen/Kanten bleiben sichtbar, zuvor
blockierte Ebene ist pickbar. Checkbox aus/Modus-Ende → exakt der vorherige
Sichtbarkeitszustand ist wiederhergestellt. Pick auf Wolke bei eingeblendeter Wolke →
Statushinweis, Modus läuft weiter.

**R9c/R9d/R9e-Abnahme (2026-07-04) durch Johannes: manuell in qCC bestanden (P1-P6 +
Regressionen).** Zusatzbefund: Die in R9e als bekannte Einschränkung dokumentierte
Geschwister-Wolken-Lücke von `collectObstructingClouds()` ist **praxisrelevant
bestätigt** — die störende Wolke wurde nicht ausgeblendet, unabhängig von ihrer Position
im Baum. Behoben durch R9j (siehe unten). Vier weitere Befunde/Wünsche aus derselben
Abnahme, adressiert durch R9f-R9i:
- **B5:** Der "Compute Relations"-Button muss zweimal geklickt werden, bevor die
  Berechnung tatsächlich läuft.
- **B6 (Wunsch):** Sichtbarkeit der planaren Flächen umschaltbar — auch MITTEN im
  Pick-Pair-Modus (kurz ausblenden, nachsehen, wieder einblenden, weitermachen).
- **B7 (Wunsch-Workflow):** Manuell (interaktiv) erzeugte Kanten sollen ohne Zutun der
  Auto-Erkennung als Input der Eck-Erkennung dienen können; "Compute Relations" ist nur
  noch der optionale Auto-Finder für Kanten, nicht Voraussetzung für Eckpunkte.
- **B8 (Wunsch):** Leertaste soll den Pick-Pair-Modus umschalten (Start/Ende), analog
  zum Button.

### R9f — Compute-Button erfordert zwei Klicks
**Verifikation zuerst (V6, Befund ins Handoff, bevor etwas geändert wird):** Mechanismus
am Code nachweisen. Zu prüfende Hypothesen (nicht abschließend): (a) erster Klick geht in
die Fensteraktivierung des `Qt::Tool`-Dialogs statt in den Button; (b) Signal-Verdrahtung
(pressed/clicked, Mehrfach-Connects); (c) Seiteneffekt der R9c-Umstellung. Temporäres
Logging zulässig, vor Commit entfernen.

**Umsetzung:** Fix gemäß Befund, minimal-invasiv.

**Akzeptanz:** Ein einzelner Klick führt die Berechnung zuverlässig aus — auch
unmittelbar nach dem Öffnen des Dialogs und auch direkt nach einer Interaktion mit der
3D-Ansicht (Fokus lag auf dem GL-Fenster).

### R9h — Eck-Erkennung aus Kanten; "Update Corners"-Button
**Fachlicher Kern dieser Session.** Zielbild: Kanten (auto ODER interaktiv) sind der
alleinige Input der Eck-Pipeline; Compute Relations ist nur noch der optionale
Auto-Finder für Kanten.

**Verifikation zuerst:**
- V7: Nachweisen, welche Metadaten eine interaktive Kante trägt — sind beide
  Quell-Ebenen eindeutig identifizierbar (unique IDs)?
- V8: Nachweisen, wie Engine-seitig die Eck-Stufe (R5-R7) von der Paar-/Kanten-Stufe
  getrennt ist: Ist die Eck-Pipeline mit einer gegebenen Kantenmenge (Paar-Identitäten +
  Segmente) als Input aufrufbar, oder hängt sie an internem Zustand des Gesamtlaufs?
  Befund bestimmt den Umbauumfang.

**Umsetzung:**
1. Falls V7 = nein: Interaktive Kanten speichern ab sofort die Identität beider
   Quell-Ebenen in den Metadaten (PlaneRelations-Namensraum, konsistent zum Schema).
   Bestandskanten ohne diese Info: bei Läufen mit Statushinweis überspringen, keine
   Migration.
2. Engine: Eck-Pipeline als eigenständig aufrufbare Stufe mit Kantenmenge als Input (je
   Kante: Ebenen-Paar + Segment). R5-Gates inkl. R7-Abschattung unverändert.
   Degeneriertheits-Gates bleiben aktiv; verworfene Kandidaten mit Grund an den Aufrufer
   meldbar.
3. Neuer Dialog-Button "Update Corners": sammelt ALLE Kanten unter dem betroffenen
   Results-Root (Source auto UND interactive), löst die Ebenen-Paare gegen die aktuelle
   Kollektion auf (nicht auflösbare: überspringen + Statushinweis), ruft die Eck-Stufe
   auf. Ergebnis: alle Eckpunkte Source=="auto", vorherige Auto-Eckpunkte werden ersetzt
   (deterministisch). Kanten werden dabei NICHT verändert oder erzeugt.
4. "Compute Relations" nutzt intern dieselbe Eck-Stufe und speist sie mit der Vereinigung
   aus neu gefundenen Auto-Kanten und vorhandenen interaktiven Kanten. Für ein Paar, das
   bereits durch eine interaktive Kante repräsentiert ist, wird KEINE Auto-Duplikatkante
   erzeugt. Interaktive Kanten bleiben unangetastet (R9d-Schutz).
5. Testsuite (CC-freier Engine-Teil) ergänzen, mindestens:
   - Eck-Stufe mit rein "manueller" Kantenmenge (ohne Paar-Finder): Eckpunkt aus drei
     sich schneidenden Ebenen wird gefunden.
   - Vereinigung auto+manuell: Eckpunkt an einer manuellen Kante, die der Paar-Finder
     (Nähe-Gate) nicht erzeugt hätte.
   - Paar bereits manuell vorhanden: keine Duplikatrelation.
   - Manuelles Paar quasi-paralleler Ebenen: keine Relation, gemeldeter Grund.

**Akzeptanz:**
- Engine-Tests grün (28 Bestand + neue).
- qCC-Szenario A (nur manuell): drei Flächen, keine Auto-Erkennung, drei Kanten per Pick
  Pair, "Update Corners" → Eckpunkt da.
- qCC-Szenario B: Compute Relations ersetzt Auto-Kanten und -Ecken, berücksichtigt
  interaktive Kanten in der Eck-Erkennung, erzeugt keine Duplikate, lässt interaktive
  Kanten intakt.

### R9g — Sichtbarkeits-Toggle für planare Flächen
**Umsetzung (Mechanik analog "Hide point clouds"):**
1. Neue Checkbox "Hide planes": sammelt die planaren Kandidaten-Entities (Sammel-Semantik
   wie Compute), merkt je Entity den Zustand, setzt `visible=false`. Kanten, Eckpunkte,
   Interactive-Ordner bleiben sichtbar.
2. Restore (exakter Vorzustand) bei: Abwählen der Checkbox, Dialog-Schließen.
3. Die Checkbox bleibt im Pick-Pair-Modus AKTIV benutzbar (explizite Nutzer-Anforderung:
   mitten im Modus ausblenden, nachsehen, wieder einblenden, weitermachen). Keine
   Sperrung, kein Auto-Abwählen. Der Modus-Zustand (gesetzter Anker, Highlight/
   Statuszeile) muss einen Toggle-Zyklus unverändert überleben; prüfen, ob das
   `setTempColor`-Highlight nach dem Wiedereinblenden intakt ist (falls nicht: beim
   Restore wiederherstellen). Dass Picks ins Leere gehen, solange Flächen ausgeblendet
   sind, ist akzeptiert — die bestehende Miss-Meldung greift.
4. Beide Hide-Checkboxen unabhängig und gleichzeitig funktionsfähig (getrennte
   Merklisten). Prüfen, ob eine Entity in beide Sammlungen geraten kann
   (Doppel-Verklemmen); Befund ins Handoff.

**Akzeptanz:**
- An: Flächen weg, Kanten+Ecken sichtbar. Aus/Dialog zu: exakter Vorzustand, auch bei
  gemischten Ausgangszuständen.
- Im Pick-Pair-Modus mit gesetztem Anker: aus → ein → Anker-Highlight und Statuszeile
  unverändert, zweiter Klick funktioniert normal.

### R9j — "Hide point clouds" erfasst alle Wolken
Ersetzt die Vorfahren-Heuristik von R9e (praxisrelevante Lücke bei Geschwister-Wolken
bestätigt).

**Umsetzung:**
1. `collectObstructingClouds()` sammelt jetzt ALLE `ccPointCloud`-Entities im DB-Baum,
   AUSSER Plugin-eigenen Ergebnis-Entities (erkennbar am PlaneRelations-Metadaten-
   Namensraum, insbesondere Eckpunkt-Marker — das sind `ccPointCloud`s! — und alles
   unterhalb eines Results-Roots).
2. Merken/Restore-Mechanik unverändert (No-op bei bereits Gemerktem, exakter Restore,
   Aufruf aus `stopInteractiveMode()` und `onDialogClosingWhileActive()` bleibt).

**Akzeptanz:**
- Szene mit Geschwister-Wolke (Ebenen und Rohwolke auf gleicher Ebene) UND Wolke auf
  anderem Baum-Level: Checkbox blendet beide aus; Eckpunkt-Marker und Kanten bleiben
  sichtbar.
- Restore stellt gemischte Ausgangszustände exakt wieder her.

### R9i — Leertaste toggelt Pick-Pair-Modus
**Verifikation zuerst:**
- V9: Prüfen, ob qCC/`ccGLWindowInterface` die Leertaste bereits belegt. Falls ja:
  stoppen, Befund ins Handoff, Alternativ-Taste vorschlagen — NICHT eigenmächtig
  umbelegen.
- V10: Nachweisen, welcher Mechanismus den Tastendruck auch bei Fokus auf der 3D-Ansicht
  zuverlässig zum Plugin bringt (`QShortcut` mit `Qt::ApplicationShortcut` am Dialog vs.
  EventFilter auf dem GL-Fenster). Funktionierende Variante belegen, nicht annehmen.

**Umsetzung (unter V9 = frei):**
1. Leertaste toggelt den Pick-Pair-Modus, exakt äquivalent zum Button (gleicher
   Code-Pfad). Nur aktiv, solange der Dialog sichtbar ist.
2. Kein Auslösen bei Fokus in einem Eingabe-Widget (Spinbox/Tabelle/Textfeld).
3. Statuszeile meldet den Moduswechsel.
4. `AGENTS.md` (Root): additiver Abschnitt mit dem verifizierten Shortcut-Mechanismus als
   repo-weitem Interaktions-Fakt (Muster T16/T17/T18) — SeededPlane erhält denselben
   Mechanismus in einer Folgesession. Nichts anderes in `AGENTS.md` ändern.

**Akzeptanz:**
- Space startet und beendet den Modus, auch nach Klick in die 3D-Ansicht (Fokus auf
  GL-Fenster).
- Space in einer fokussierten Spinbox toggelt NICHT.
- ESC-Leiter und Button-Verhalten unverändert.

### R9k — Expliziter Redraw nach Ergebnis-Änderungen + Klick-Diagnose (B9, B5-Diagnose) — ✅ ERLEDIGT UND ABGENOMMEN (2026-07-05, Build + 32/32 Tests gruen; manuelle Prüfliste P1-P4 von Johannes bestanden)

**Abnahmeergebnis (2026-07-05):** P1-P4 bestanden. **B9 behoben** (Eckpunkt erscheint
sofort nach "Update Corners", ohne Viewport-Änderung). **B5 GESCHLOSSEN:** Die
Klick-Diagnose (P3) ergab **Fall A in beiden Szenarien** (frisch geöffneter Dialog UND
Fokus zuvor auf dem GL-Fenster) — der `[PlaneRelations] onComputeRequested() entry #N`-
Logblock erscheint bereits beim ersten Klick, das Ergebnis ist sofort sichtbar. B5s
Root-Cause war damit identisch zu B9 (das fehlende Redraw beim Root-Wiederverwendungspfad),
nicht die in R9f untersuchte Fensteraktivierung. Motiviert R9l (Diagnose-Logging
zurückbauen, jetzt überflüssig).
**Motivation:** Abnahmebefund B9 (nach "Update Corners" erscheint der Eckpunkt erst bei
einer Viewport-Änderung) und der weiterhin offene B5 (Compute braucht zwei Klicks, in
beiden Szenarien — die R9f-Fensteraktivierungs-Hypothese ist geschwächt; neue
Arbeitshypothese: gleiche Wurzel wie B9, erster Klick rechnet, zeichnet aber nicht).

**Verifikation zuerst (V11/V12, Befunde ins Handoff):**
- V11: Am Code nachweisen, welche Pfade nach `computeAndBuildResults()` und
  `rebuildCornersFromExistingEdges()` ein Neuzeichnen auslösen (Hypothesen: nur der
  `isNewRoot`-`addToDB()`-Pfad zeichnet; Root-Wiederverwendung und "Update Corners"
  zeichnen nicht; `removeFromDB()` evtl. als Seiteneffekt).
- V12: Das repo-übliche Muster für einen expliziten Refresh nach programmatischen
  Szenen-Änderungen nachweisen und das belegte Muster verwenden — nicht raten.

**Umsetzung:**
1. Nach JEDEM Lauf von `computeAndBuildResults()` und
   `rebuildCornersFromExistingEdges()` wird die betroffene 3D-Ansicht explizit neu
   gezeichnet — unabhängig davon, ob der Results-Root neu erzeugt oder wiederverwendet
   wurde. Eine zentrale Stelle (gemeinsamer Abschluss-Helper), kein verstreutes Duplikat.
2. Diagnose-Logging für B5, bewusst im Commit enthalten (wird nach der Abnahme in einem
   Folge-Task entfernt oder auf Debug-Level gestellt): `ccLog::Print` mit Präfix
   `"[PlaneRelations]"` (a) beim Eintritt in `onComputeRequested()` (laufender Zähler),
   (b) am Ende von `computeAndBuildResults()` mit Ergebniszahlen (Relationen, Kanten,
   Eckpunkte, Root neu/wiederverwendet). Zweck: bei der Abnahme unterscheiden, ob der
   erste Klick den Slot erreicht (→ B5 war das Redraw-Problem) oder nicht (→ echtes
   Klick-Schlucken auf Fenster-Ebene, dann gezieltes Fenster-Debugging).

**Akzeptanz:**
- "Update Corners" auf bestehendem Root: Eckpunkt erscheint SOFORT, ohne
  Zoom/Viewport-Änderung.
- "Compute Relations" mit wiederverwendetem Root (zweiter Lauf): Ergebnisse erscheinen
  sofort.
- Jeder Compute-/Update-Lauf erzeugt genau einen Konsolen-Logblock.

### R9l — Diagnose-Logging zurückbauen — ✅ ERLEDIGT (2026-07-05, Build gruen, 32/32 Tests gruen)
**Motivation:** B5 ist mit der R9k-Abnahme (2026-07-05) geschlossen (siehe R9k oben) — das
für die Diagnose eingebaute Logging ist damit überflüssig.

**Umsetzung:**
1. Den R9k-Eintritts-Zähler-Log (`"[PlaneRelations] onComputeRequested() entry #N"`) samt
   `m_computeRequestCounter` und zugehörigem Doku-Kommentar entfernen.
2. Die Ergebnis-Zusammenfassung (`"computeAndBuildResults() done: ..."`) auf eine Zeile ohne
   `"[PlaneRelations]"`-Diagnose-Präfix umstellen (regulärer Nutzwert, bleibt).

**Akzeptanz:** Build grün, Verhalten unverändert, keine Zähler-Logs mehr.

### R10-V0 — Verifikationsexperiment ccFacet::Create() (kein Produktivcode) — ✅ ERLEDIGT (2026-07-05, Ergebnis: "Plan A Facet bestaetigt", siehe R10-Vorentscheidungen unten)
Entscheidungsgrundlage für R10 (Trimmen): Reicht `ccFacet::Create()` ein konvexes,
planares Eingabe-Polygon unverändert als Kontur durch, oder verfälscht es die Eingabe
(Re-Triangulation mit veränderter Kontur, Punktverlust, Umsortierung)? Separates
Experimental-Target bzw. klar markierter Testabschnitt (die CC-freie Testsuite darf
NICHT mit qCC_db verunreinigt werden); drei Szenarien (exakt planares unregelmäßiges
5-Eck in gekippter Ebene; dasselbe mit ~1e-6-Rauschen; degeneriertes Dreieck).
Ergebnis als R10-Grundsatzentscheidung ("Plan A Facet bestätigt" oder "Plan B nötig:
Mesh + Kontur-Polyline gruppiert") in den R10-Vorentscheidungen unten, mit Messwerten.

### Später (Vorentscheidungen für R10 — Trimmen, jetzt spezifiziert als R10a/R10b unten)
- Klick 1 = Zielfläche/Behalten-Seite, Klick 2 = Schneidfläche.
- Checkbox "Trim both" (Default an).
- Sofortiges Trimmen nach Klick 2 (kein separater Bestätigungsschritt).
- Export-Pfad Richtung CAD (DXF-Polylines o. ä.).
- RelationGraph-Persistenz, inkrementelle Updates.
- Treppenerkennung (Ur-Vision qZADTools).
- **Verlängern (2026-07-05):** Liegt die Schnittlinie außerhalb des Polygons auf der
  Behalten-Seite, wird NICHT verworfen, sondern verlängert: die zwei entlang der
  Linienrichtung extremalen Polygonpunkte werden auf die Schnittlinie projiziert, das
  Ergebnis ist die konvexe Hülle aus Originalpolygon + beiden Projektionen. Vollverlust
  (Linie auf der Wegschneide-Seite, Polygon verschwände komplett) wird verweigert
  (Statuscode, keine Änderung).
- **Ergebnis-Facet-Platzierung (2026-07-05):** Das getrimmte Ergebnis-Facet wird als
  Geschwister der Quelle eingehängt (gleicher Parent), nicht als deren Kind. Die
  Quell-Entity wird ausgeblendet (`setVisible(false)`) und mit `PlaneRelations.Superseded
  = true` markiert, nicht gelöscht. Die Sammel-Logik (`PlanarEntityAdapter`/
  Plugin-Sammelstelle) überspringt Superseded-Entities, damit keine Phantom-Relationen mit
  der alten Geometrie entstehen.
- **Pick & Trim erzeugt die Kontaktkante automatisch (2026-07-05):** Existiert für das
  getrimmte Paar noch keine interaktive Kante, erzeugt die Geste sie automatisch entlang
  des Kontaktsegments (kein separater Schritt nötig).

**R10-Vorentscheidungen — ccFacet::Create()-Eingabetreue (R10-V0-Ergebnis, 2026-07-05):**
**"Plan A Facet bestätigt."** Experiment: eigenständiges, nicht am Standardbuild/-install
hängendes Target `qPlaneRelationsFacetExperiment` (Option
`PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT`, Default OFF, eigener Ordner
`experiments/`, verlinkt nur `QCC_DB_LIB`; Muster: qMPlanes eigenständiges, ebenfalls
qCC_db-gebundenes Test-Target `QMPLANE_PLUGIN_TESTS`). Bewusst getrennt von der CC-freien
`qPlaneRelationsTests`-Suite (die bleibt Qt-/qCC_db-frei). Drei Szenarien, `main()` gibt
Rohmesswerte aus (kein Pass/Fail-Framework — Entscheidungsgrundlage, kein Regressionstest):
1. **Exaktes, unregelmäßiges, konvexes 5-Eck** in gekippter Ebene (Normale
   `(-0.7071, 0, 0.7071)`, `d=0`; (u,v)-Koordinaten `(0,0), (2,0), (2.6,1.3), (1.0,2.2),
   (-0.6,1.0)` in der orthonormalen Basis `U=(0.7071,0,0.7071)`, `V=(0,1,0)`, erwartete
   Fläche 4.67 per Shoelace): Kontur hat exakt 5 Punkte, jeder Konturpunkt hat einen
   Eingabepunkt im Abstand ≤ 1.7e-7 (Reihenfolge rotiert/gespiegelt, aber jede Punktmenge
   deckungsgleich). Normalenabweichung 0.0198° (Float-Rauschen, kein Vorzeichenfehler).
2. **Dieselben Punkte + feste ±1e-6-Störung pro Koordinate:** weiterhin 5 Konturpunkte,
   Abstand zum jeweils nächsten Originalpunkt ≤ 1.3e-6 (Größenordnung der Störung selbst,
   keine Verstärkung), `RMS ≈ 1.0e-6` (spiegelt die Störamplitude korrekt wider), Normale
   praktisch unverändert (0.0198°).
3. **Viereck → Dreieck (3 Punkte) durch simulierten Halbebenen-Schnitt:** `Create()`
   funktioniert unverändert, liefert exakt 3 Konturpunkte (keine Degeneration, kein
   Absturz), Normale weiterhin konsistent.
**Nebenbefund (wichtig für R10-Implementierung):** `ccFacet::getSurface()` liefert in ALLEN
drei Szenarien `0.0` — `m_surface` wird in `ccFacet.cpp` **nirgends** gesetzt (kein
`setSurface()` im Header, kein Zuweisungsort im `.cpp`); der Getter ist toter Code, kein
Bug im engeren Sinn, aber eine Falle für R10: Flächeninhalt muss weiterhin selbst berechnet
werden (z. B. Shoelace über die bekannten (u,v)-Koordinaten, wie in diesem Experiment, oder
per `RegionGrower::projectedBoundingBoxArea()`-artigem Muster aus dem Schwesterprojekt),
NICHT über `ccFacet::getSurface()`.
**Konsequenz für R10:** Facet-Weg (Plan A) bleibt Plan A. Ein Halbebenen-Schnittpolygon kann
direkt und ohne Nacharbeit (Punktverlust/-verfälschung) als `ccFacet::Create()`-Eingabe
verwendet werden, inklusive des Randfalls "Schnitt erzeugt ein Dreieck". Plan B (Mesh +
gruppierte Kontur-Polyline) ist **nicht** nötig.

### R10a — Trimm-/Verlängerungsgeometrie in der RelationEngine (CC-frei) — ✅ ERLEDIGT (2026-07-05, 42/42 Tests gruen, Negativ-Nachweis erbracht)
**Fachlicher Kern von R10.** Neue, eigenständig testbare Engine-Funktionalität; KEINE
qCC_db-Abhängigkeit (Testsuite bleibt CC-frei).

**Umsetzung:**
1. Neue Engine-Funktion (Arbeitsname `trimConvexPolygon`): Input konvexes, planares
   Polygon (geordnete 3D-Punkte), Schneid-Ebene (Punkt+Normale o. ä.), Behalten-Punkt
   (3D-Punkt in der Polygon-Ebene, aus dem Klick). Output: Ergebnis-Polygon (geordnet,
   konvex) + Kontaktsegment auf der Schnittlinie (Start/Ende) + Statuscode.
2. Ablauf: In-Ebene-2D-Koordinaten aufbauen; Schnittlinie der beiden Ebenen in die
   Polygon-Ebene projizieren; Behalten-Halbebene aus dem Behalten-Punkt bestimmen.
   Fallunterscheidung:
   a) Linie kreuzt das Polygon → Clipping gegen die Behalten-Halbebene
      (Sutherland-Hodgman mit einer Kante, konvex bleibt konvex). Kontaktsegment = die
      neue Kante auf der Linie.
   b) Linie außerhalb, Polygon vollständig in der Behalten-Halbebene → VERLÄNGERN (siehe
      R10-Vorentscheidungen): die zwei entlang der Linienrichtung extremalen
      Polygonpunkte auf die Linie projizieren, konvexe Hülle aus Polygon + beiden
      Projektionen. Kontaktsegment = Strecke zwischen den beiden Projektionen.
   c) Linie außerhalb, Polygon vollständig in der Wegschneide-Halbebene → Statuscode
      "WouldVanish", kein Ergebnis.
   d) Quasi-parallele Ebenen (bestehende Degeneriertheits-Schwelle wiederverwenden) →
      Statuscode "Parallel", kein Ergebnis.
   e) Behalten-Punkt innerhalb Toleranz AUF der Linie → Statuscode "AmbiguousSide", kein
      Ergebnis (Aufrufer meldet "eindeutiger klicken").
3. Numerik: Toleranzen konsistent zu den bestehenden Engine-Gates; degenerierte
   Ergebnisse (Fläche/Kantenlänge unter Epsilon, z. B. Linie schneidet nur eine Ecke ab)
   auf sinnvolles Minimalverhalten prüfen und Entscheidung dokumentieren.
4. Tests (Erweiterung der bestehenden Suite), mindestens:
   - Rechteck, Linie kreuzt mittig → 4-/5-Eck je nach Winkel, Behalten-Seite korrekt
     (beide Seiten je ein Testfall), Kontaktsegment exakt auf der Linie.
   - Rechteck, Linie außerhalb (Behalten-Seite) → Verlängerung: Ergebnis berührt die
     Linie, alle Originalpunkte enthalten, konvex, Kontaktsegment = Breite der
     Projektion.
   - Rechteck, Linie außerhalb (Wegschneide-Seite) → WouldVanish.
   - Quasi-parallel → Parallel.
   - Ergebnis eines Trims erneut trimmen (5-Eck aus Fall 1 als Input) → funktioniert,
     konvex.
   - Viereck degeneriert zu Dreieck (R10-V0-Randfall in der Engine-Geometrie
     nachgestellt).

**Akzeptanz:** Alle Bestandstests (32) + neue Tests grün.

### R10b — Interaktiver Modus "Pick & Trim" — ✅ ERLEDIGT (2026-07-05, Build gruen, 42/42 Tests gruen; manuelle qCC-Validierung P1-P8 ausstehend)
**Verifikation zuerst:**
- V13: Nachweisen, wie der bestehende Pick-Pair-Zustandsautomat (Anker, Highlight,
  Gummiband, ESC-Leiter, PickingHub-Listener) strukturiert ist und wie ein zweiter Modus
  sauber daneben existiert (gemeinsamer Listener mit Modus-Flag vs. getrennte Pfade) —
  belegte Struktur wählen, Duplikatlogik vermeiden.

**Umsetzung:**
1. Neuer Button "Pick & Trim" + Checkbox "Trim both" (Default AN). Gegenseitiger
   Ausschluss mit Pick Pair: Aktivieren des einen beendet den anderen sauber (inkl.
   Anker-Reset). Space-Shortcut bleibt ausschließlich Pick Pair zugeordnet.
2. Geste wie Pick Pair (Klick-Move-Klick, Rotation zwischen den Klicks, gleiche
   ESC-Leiter, gleiches Highlight/Gummiband): Klick 1 = Zielfläche; der PICKPUNKT (nicht
   nur die Entity) wird gespeichert = Behalten-Seite. Klick 2 = Schneidfläche, Pickpunkt
   ebenfalls speichern (= Behalten-Seite der Schneidfläche, falls "Trim both").
3. Nach Klick 2 SOFORT (keine Nachfrage):
   a) Zielflächen-Polygon über `PlanarEntityAdapter` lesen (ccPlane- UND ccFacet-Pfad —
      Ergebnis-Facets müssen erneut trimmbar sein), `trimConvexPolygon()` mit
      Schneid-Ebene + Klick-1-Punkt.
   b) Bei "Trim both": dasselbe spiegelbildlich für die Schneidfläche (Ziel-Ebene als
      Schneider, Klick-2-Punkt). WICHTIG: beide Trims aus den ORIGINAL-Geometrien
      rechnen (Reihenfolge-unabhängig), nicht das erste Ergebnis als Input des zweiten
      verwenden.
   c) Statuscodes behandeln: Parallel/WouldVanish/AmbiguousSide → Statuszeilen-Meldung,
      KEINE Änderung an der Szene, Geste endet (Modus bleibt aktiv für den nächsten
      Versuch).
4. Ergebnis je getrimmter Fläche: `ccFacet::Create()` aus dem Ergebnis-Polygon (Plan A,
   R10-V0; Fläche NICHT über `getSurface()` beziehen — Totcode-Befund). Name
   `"<Quellname> (trimmed)"`. Platzierung als GESCHWISTER der Quell-Entity (gleicher
   Parent). Metadaten: `PlaneRelations.Source="interactive"`, Provenienz (UniqueID der
   Quelle, UniqueID der Schneid-Entity), Behalten-Punkt. Quell-Entity:
   `setVisible(false)` + `PlaneRelations.Superseded=true`. NICHT löschen.
5. Sammel-Logik (`PlanarEntityAdapter::collect()` bzw. die Plugin-Sammelstelle):
   Entities mit `Superseded==true` überspringen (sonst Phantom-Relationen mit der alten
   Geometrie). Die beiden Hide-Checkboxen und die Merklisten dürfen Superseded-Entities
   nicht wieder einblenden (prüfen: Restore stellt nur den von der Checkbox gemerkten
   Zustand wieder her — eine beim Trim ausgeblendete Quelle darf dadurch nicht
   zurückkehren; Befund ins Handoff, falls Konflikt).
6. Kontaktkante: Existiert unter dem zuständigen Results-Root noch KEINE Kante für das
   Paar (UniqueID-Prüfung in beide Richtungen), wird entlang des Kontaktsegments der
   Zielfläche eine interaktive Kante erzeugt (`createEdgeEntity()`, `Source="interactive"`,
   Interactive-Unterordner — bestehende Bausteine wiederverwenden). Existiert bereits
   eine: unangetastet lassen, Statushinweis. Bei "Trim both" entstehen zwei
   Kontaktsegmente auf derselben Linie; für die Kante das VEREINIGTE Segment (min/max der
   Parameter beider Segmente auf der Linie) verwenden, damit die Kante beide getrimmten
   Flächen überspannt.
7. Redraw über `refreshResultsView()` (R9k-Helper) nach jedem Trim.

**Akzeptanz:**
- Engine-Tests grün (Bestand + R10a).
- qCC: Wand/Boden-Szenario, "Trim both" an → beide Flächen enden exakt an der
  gemeinsamen Linie, Marker-Seiten stimmen, Quellen ausgeblendet, zwei Facets + eine
  Kante, sofort sichtbar.
- qCC: "Trim both" AUS, Reihenfolge Seitenfläche→Dachfläche → NUR die Seitenfläche wird
  getrimmt, Dachfläche bleibt vollständig unangetastet.
- Erneuter Trim eines Ergebnis-Facets an einer dritten Fläche funktioniert.
- Compute Relations nach einem Trim: Superseded-Quellen tauchen nicht mehr in Relationen
  auf; das Ergebnis-Facet schon.

**R10b-Abnahmebefund (Johannes, 2026-07-05): B10 (Blocker).** Getrimmte Facets nach
"Trim both" sind unsichtbar (DB-Tree-Haken/Visible-Property wirkungslos), obwohl
Quellflächen korrekt ausgeblendet werden und die Kontaktkante korrekt erscheint. Behoben
durch R10c (siehe unten) — kein Geometrie-/Superseded-/Kantenerzeugungs-Bug, sondern ein
Display-Propagations-Bug (siehe R10c-Befunde V14-V16).

### R10c — Sichtbarkeits-/Display-Fix für Trim-Ergebnis-Facets — ✅ ERLEDIGT (2026-07-05, Build gruen, 42/42 Tests gruen; manuelle qCC-Validierung P1-P8 aussstehend)
**Motivation:** B10 (siehe oben).

**Verifikationsbefund (V14-V16, Details im Handoff):** Die in der Aufgabenstellung
vermutete Bug-Klasse ("dieselbe Klasse wie V2/R9c", also `setVisible(false)` +
`lockVisibility(true)` durch den `ccHObject`-Basiskonstruktor) ist **durch den Code
widerlegt** (V14): `ccFacet`s eigener Konstruktor sowie `createInternalRepresentation()`
setzen Facet, Kontur-Polyline und 2D-Mesh bereits explizit auf `visible=true`/
`lockVisibility(false)`. Der tatsächliche Bug (V16): `ccHObject::addChild()` (von
`attachResultsRoot()` beim Einhängen des Facets als Geschwister der Quelle genutzt) setzt
das Display nur **einstufig** auf das Facet selbst, nicht rekursiv auf dessen bereits VOR
dem Einhängen fertig aufgebaute Kinder (Kontur-Polyline, 2D-Mesh, Träger-Wolken) --
`MainWindow::addToDB()`s eigener rekursiver Display-Fallback greift danach nicht mehr, weil
das Facet zu diesem Zeitpunkt bereits ein (nicht-null) Display besitzt. Ohne übereinstimmendes
Display scheitert `ccHObject::draw()`s Sichtbarkeits-Gate für die Kind-Geometrie unabhängig
vom `visible`-Flag. Referenzmuster qFacets (V15): hängt alle Facets in eine noch nicht
angehängte Gruppe ein und ruft `addToDB()` erst am Ende einmalig für die ganze Gruppe auf --
der rekursive Fallback greift dadurch für den kompletten Teilbaum in einem Rutsch.

**Umsetzung:** `createTrimmedFacetEntity()` ruft nach `attachResultsRoot(facet, ...)`
zusätzlich `facet->setDisplay_recursive(sourceEntity->getDisplay())` auf (Guard: nur falls
die Quellfläche ein Display hat -- praktisch immer der Fall). Keine Änderung an
`attachResultsRoot()` selbst (die leeren Ergebnis-/Interactive-Gruppen sind von diesem Bug
nicht betroffen, siehe V16), keine Sichtbarkeits-/Lock-Änderungen (V14 zeigt bereits
korrekten Zustand -- die R10b-eigenen `setVisible(true)`/`lockVisibility(false)`-Aufrufe in
`createTrimmedFacetEntity()` bleiben als harmlose, aber redundante Bestandssicherung).

**Akzeptanz:** Build grün, 42/42 Tests grün (Engine unberührt). qCC: Pick & Trim
("Trim both") → beide getrimmten Facets sofort sichtbar, Tree-Haken kann sie normal aus-
und wieder einblenden.

**R10c-Abnahmebefund (Johannes, 2026-07-05): B11 (weiterhin Blocker).** Konturen sichtbar,
Flächenfüllung (Mesh) fehlt; Facets deshalb auch nicht pickbar (Re-Trim/P5 unmöglich).
Behoben durch R10d (siehe unten).

### R10d — Mesh-Füllung und Pickbarkeit der Trim-Facets — ✅ ERLEDIGT (2026-07-05, Build gruen, 42/42 Tests gruen; manuelle qCC-Validierung P1-P8 aussstehend)
**Motivation:** B11 (siehe oben).

**Verifikationsbefunde (V17-V19, Details im Handoff):**
- V17 (Experiment `qPlaneRelationsFacetExperiment`, erweitert um Mesh-/Kind-Statusausgabe,
  headless ausgeführt): `getPolygon() == nullptr` in allen drei R10-V0-Szenarien -- die
  Kontur-Polyline dagegen stets korrekt vorhanden/sichtbar. Bestätigt die B11-Hypothese
  direkt.
- V18 (Build-Flag + Code): `CCCORELIB_USE_CGAL=OFF` in diesem Build;
  `Delaunay2dMesh::Available()` liefert ohne CGAL `false`, `ccFacet::
  createInternalRepresentation()` überspringt den gesamten Mesh-Bau-Block dann **ohne
  Log/Fehler** (stiller Teilerfolg, kein Rückgabefehler von `Create()`).
- V19 (Picking-Codepfad): `ccGLWindowInterface::startCPUBasedPointPicking()` liefert für
  einen Mesh-Treffer das `ccMesh`-**Kind** als `PickedItem::entity`, nicht das Eltern-
  `ccFacet` -- unabhängig vom Mesh-Fehlen selbst ein zweites, eigenständiges
  Pickbarkeits-Problem.

**Umsetzung (Plan A/Fall A, V17/V18 bestätigt):**
1. Neuer Helper `ensureFacetPolygonMesh()`: nutzt `ccFacet::setPolygon(ccMesh*)` (öffentlicher
   Setter, `ccFacet.h`) statt einer Nebenstruktur, damit `getPolygon()` konsistent bleibt.
   Fächer-Triangulation (`0,i,i+1`) über `getContourVertices()` -- exakt, weil
   `trimConvexPolygon()`-Ausgaben per Konstruktion konvex sind. Baut Normalen-/
   Sichtbarkeits-/Lock-Zustand analog zu `ccFacet::createInternalRepresentation()`s
   CGAL-Pfad nach. No-op, falls bereits ein (CGAL-)Mesh existiert. Aufgerufen in
   `createTrimmedFacetEntity()` VOR dem R10c-`setDisplay_recursive()`-Aufruf. Kein Umbau
   des Builds auf CGAL (Deployment-Implikationen; als Backlog-Option vermerkt).
2. Neuer Helper `resolveFacetAncestor()`: begrenzter Eltern-Aufstieg
   (`kFacetAncestorSearchDepth = 3`, deckt `mesh -> contourVertices -> facet` ab) bis zum
   nächsten `isA(FACET)`-Vorfahren, angewendet in `onItemPicked()` direkt nach dem Lesen
   von `pickedItem.entity`. Der 3D-Pickpunkt bleibt der originale Treffer­punkt.
3. `PlanarEntityAdapter::fromFacet()` verifiziert (nicht angenommen): liest nur
   `getContour()`/`getPlaneEquation()`, unabhängig vom Mesh -- kein Änderungsbedarf, der
   P5-Blocker war ausschließlich das Picking-Problem (V19).
4. Die V17-Mesh-/Kind-Statusprüfungen bleiben dauerhaft im Experiment-Target.

**Akzeptanz:** Experiment headless bestätigt das Mesh-Fehlen (Voraussetzung für den Fix,
siehe V17). Build grün, 42/42 Engine-Tests grün (Engine unberührt). Manuelle qCC-Prüfung
(gefüllte, sofort sichtbare Facets; erneute Pickbarkeit) steht in der P1-P8-Prüfliste aus.

**R10d-Abnahme (Johannes, 2026-07-05): P1/P2/P3/P8 bestanden, P7 spec-konform bestätigt,
P4 "erfüllt by design" (WouldVanish interaktiv strukturell unerreichbar) — siehe Handoff.
Drei neue Befunde B12-B14, adressiert durch R10e/R10f/R10g unten.**

### R10e — Klassifikations-Bug beim Trimmen von Facet-Polygonen (B12) — ✅ ERLEDIGT (2026-07-05, Hypothese widerlegt, siehe Handoff; kein Engine-/Adapter-Fix, Diagnose-Log stattdessen; Build gruen, 43/43 Tests gruen)

**Ergebnis (Kurzfassung, Details im Handoff):** V20 (vier Winding-/Normalen-Varianten direkt
in `trimConvexPolygon()`) UND V22/V22b (echter `ccFacet::Create()`-Roundtrip, auch verkettet
über zwei Trims) clippen alle korrekt -- die Klassifikations-/Winding-Hypothese ist damit
sowohl analytisch (Klassifikation ist eine ordnungsunabhängige Mengenoperation, ein
gemeinsames Normalen-/d-Vorzeichen-Flip kürzt sich heraus) als auch empirisch widerlegt.
Gemäß Spec keine Änderung an Engine/Adapter vorgenommen. Stattdessen ein dauerhaftes
Diagnose-Log in `performTrim()` (Boundary-Größen, Trim-Status, Ergebnisgröße) für die
nächste reale B12-Reproduktion in qCC -- B12 selbst bleibt offen, aber nicht mehr spekulativ.
V20/V21/V22 wie im ursprünglichen Kickoff-Prompt durchgeführt (siehe Handoff für Details);
V21 floss in die "Ergebnis"-Begründung oben ein (Klassifikation als ordnungsunabhängige
Mengenoperation über Vertex-Abstände, kein Schnittpunktzählungs- oder Keep-Punkt-Bezug, der
von Winding abhinge).

### R10f — Kanten-Provenienz nach Supersession (B13) — ✅ ERLEDIGT (2026-07-05, Build gruen, 43/43 Tests gruen; manuelle qCC-Validierung offen)

**Ergebnis (Kurzfassung, Details im Handoff):** V23 bestätigte B13 exakt (Alt-Kanten
referenzieren superseded UniqueIDs, `collect()` schließt sie aus, `resolveEdgeRelation()`
scheitert still) UND ergab, dass Spec-Punkt 1 (Trim-Kontaktkanten referenzieren
Ergebnis-Entities) bereits seit R10b erfüllt war -- keine Änderung dort nötig. Neu:
`PlanarEntityAdapter::collectSupersessionRedirects()` (paralleler, Superseded-filterfreier
Traversal, liest `TrimSourceUniqueID` von jedem Facet) liefert die Redirect-Map; ein neuer
`resolveUniqueIdWithRedirects()`-Helper folgt ihr iterativ (bounded, `kMaxSupersessionRedirectDepth
= 16`) wenn die direkte `collected`-Suche scheitert. Beide Skip-Meldungen ("Update Corners",
interaktive Kanten in "Compute Relations") nennen jetzt den Grund ("source not in
selection") statt vager "legacy/unresolvable"-Formulierung.

**Verifikation zuerst:**
- V23: nachweisen, welche UniqueIDs die Trim-Kontaktkante aktuell trägt (Quelle vs.
  Ergebnis-Facet) und dass `resolveEdgeRelation()` nach einem Trim für diese Kanten
  fehlschlägt (Quelle superseded → nicht in `collected`).

**Umsetzung:**
1. Neue Trim-Kontaktkanten referenzieren die ERGEBNIS-Entities: bei "Trim both" beide
   Facets; bei einseitigem Trim das Facet und die (unveränderte) Original-Schneidfläche.
2. Provenienz-Redirect in der Kanten-Auflösung: Scheitert die UniqueID-Auflösung gegen
   `collected`, wird über die Provenienz-Metadaten der collected Facets (Quell-UniqueID →
   Facet) umgeleitet — deckt Alt-Kanten ab (frühere Pick-Pair-/Auto-Kanten, deren Flächen
   inzwischen getrimmt wurden). Geometrisch exakt, da Facet und Quelle in derselben Ebene
   liegen. Kettenfall (Facet eines Facets): Redirect iterativ bis zur nicht-superseded
   Entity, Tiefe begrenzt, Zyklen unmöglich (dokumentieren).
3. Sichtbares Feedback: Statuszeile/Log nennt nach jedem Compute/Update-Corners-Lauf die
   Zahl übersprungener Kanten mit Kurzgrund ("n edges skipped: source not in selection") —
   B13 war auch ein Feedback-Problem (stilles Nichtstun).

**Akzeptanz:** qCC-Szenario: Wand/Boden/Drittfläche trimmen ("Trim both"), danach Facets
(oder gemeinsamen Parent) selektieren, "Update Corners" → Ecken erscheinen an den
Trim-Kanten, Konsole zeigt plausibles "Collected N". Alt-Kante (vor dem Trim per Pick Pair
erzeugt) wird nach dem Trim ihrer Flächen weiterhin aufgelöst (Redirect greift).

### R10g — "Hide planes" für Komposit-Entities (B14) — ✅ ERLEDIGT (2026-07-05, Build gruen, 43/43 Tests gruen; manuelle qCC-Validierung offen)

**Ergebnis (Kurzfassung, Details im Handoff):** `ccFacet::drawMeOnly()` zeichnet nur den
optionalen Normalenpfeil; Kontur-Polyline und Polygon-Mesh sind Enkelkinder mit eigenem,
unabhängigem Sichtbarkeits-/Temp-Color-Zustand -- `setVisible()`/`setTempColor()` auf dem
Facet-Objekt selbst wirkt sich auf keines von beiden aus. Bestätigt sowohl B14 als auch
Punkt 2 (Highlight-Lücke, dieselbe Ursache). Neuer gemeinsamer Helper
`collectVisibilityRelevantNodes()` liefert Entity + (falls Facet) Kontur + Mesh;
`hidePlanarCandidates()`/`restorePlanarCandidates()` (neuer `HiddenPlaneEntry`-Typ mit
Top-Level-Guard fürs Superseded-Flag) und neue `setPlanarHighlight()`/
`clearPlanarHighlight()`-Helper (ersetzen alle direkten `setTempColor()`/`enableTempColor()`-
Aufrufe für Anker-Highlights) nutzen ihn beide.

**Umsetzung (ursprüngliche Spec, wie umgesetzt):**
1. `hidePlanarCandidates()`/`restorePlanarCandidates()`: für Facet-Kandidaten den
   sichtbarkeitsrelevanten Teilbaum erfassen (Facet + Polygon-Mesh + Kontur-Polyline;
   Datenhalter-Wolken NICHT anfassen — bewusst unsichtbar, V14-Fakt). Merkliste speichert
   je Einzelobjekt den Vorzustand; Restore exakt, Superseded-Guard bleibt.
2. Prüfen, ob dieselbe Komposit-Lücke auch den Pick-Pair-/Trim-Highlight
   (`setTempColor` auf der Anker-Entity) betrifft, wenn die Anker-Entity ein Facet ist —
   Befund ins Handoff; falls betroffen: TempColor analog rekursiv setzen/zurücknehmen.

**Akzeptanz:** "Hide planes" blendet ccPlanes UND Trim-Facets vollständig aus (keine
Restfüllung, keine Restkontur) und stellt exakt wieder her. Anker-Highlight auf einem
Facet ist sichtbar erkennbar (falls Punkt 2 einen Befund ergab).

### R10h — B12 geklärt: Supersession-Hide-Lücke (identisch B14) — ✅ ERLEDIGT (2026-07-05, Hide-Fix umgesetzt, Delete-Teil per V25-Befund zurückgestellt; Build gruen, 43/43 Tests gruen)

**Ergebnis (Kurzfassung, Details im Handoff):** B12 war kein Engine-/Klassifikationsbug
(R10e hatte das bereits widerlegt), sondern dieselbe Komposit-Sichtbarkeitslücke wie B14 —
nur an einer DRITTEN, von R10g nicht erfassten Stelle: `performTrim()`s eigener
Supersession-Pfad rief `setVisible(false)` direkt auf dem (superseded) Quell-Facet auf,
was bei `ccFacet` wirkungslos ist. Das neue, korrekt kleinere Facet entstand jedes Mal
richtig, wurde aber vom weiterhin sichtbaren alten Facet optisch überdeckt. Fix: derselbe
`collectVisibilityRelevantNodes()`-Helper (R10g) jetzt auch hier.

**Delete-Teil (Plugin-Zwischen-Facets löschen statt ausblenden) bewusst NICHT umgesetzt:**
V25 zeigte, dass `collectSupersessionRedirects()` die Redirect-Kette ausschließlich aus dem
EIGENEN `TrimSourceUniqueID`-Metadatum jedes noch existierenden Facets rekonstruiert — ein
gelöschtes Zwischen-Facet nimmt seinen Beitrag zur Kette unwiederbringlich mit, was ältere
Kantenauflösungen über mehr als einen Trim-Hop hinweg bricht. Backlog-Kandidat für eine
spätere Session: Provenienzkette (nicht nur der unmittelbare Vorgänger) vor dem Löschen auf
den Nachfolger flachklopfen, dann erst löschen.

### R11a — Undo für interaktive Aktionen (B15) — ✅ ERLEDIGT (2026-07-05, Build gruen, 43/43 Tests gruen; manuelle qCC-Validierung zusammen mit R11b offen)
**Verifikation zuerst:**
- V27: prüfen, ob Ctrl+Z in qCC bereits belegt ist (MainWindow-Actions/Shortcuts
  durchsuchen). Falls belegt: nur Button, keine Tastenkombination — NICHT umbelegen.
  Falls frei: `QShortcut` nach dem R9i-Muster (AGENTS.md-Fakt), gleiche
  Eingabe-Widget-Guards.
- V28: nachweisen, wie eine Entity zur Laufzeit über ihre UniqueID wieder aufgefunden
  wird (`ccHObject::find()` ab `dbRootObject()` o. ä.) — Undo-Einträge speichern UIDs,
  keine Rohzeiger (V26-Lehre aus R10h).

**Umsetzung:**
1. Plugin-interner Undo-Stack (LIFO). Ein Eintrag pro abgeschlossener interaktiver
   Aktion: Pick & Trim (UIDs der erzeugten Entities, 1-2 Facets + ggf. Kontaktkante, plus
   UIDs der superseded Quellen); Pick Pair (UID der erzeugten Kante).
2. Undo (Button "Undo", enabled nur bei nicht-leerem Stack; plus Shortcut gemäß V27):
   erzeugte Entities über UID auflösen und per `removeFromDB()` entfernen (VORHER Einträge
   dieser Objekte/ihrer Komposit-Kinder aus den Hide-Merklisten entfernen, V26-Inventar als
   Checkliste); superseded Quellen: Superseded-Tag entfernen, Sichtbarkeit über
   `collectVisibilityRelevantNodes()` wiederherstellen (Quellen waren vor dem Trim sichtbar
   — sie wurden gepickt); nicht mehr auflösbare UIDs überspringen (Statushinweis, Rest des
   Eintrags trotzdem ausführen); `refreshResultsView()` am Ende.
3. Stack-Hygiene: kein Undo während einer laufenden Geste (Button disabled, sobald ein
   Anker gesetzt ist). Stack wird beim Schließen des Dialogs geleert. Stacktiefe
   unbegrenzt (Einträge sind winzig).
4. Statuszeile meldet, was rückgängig gemacht wurde.

**Akzeptanz:** Trim → Undo: Facets+Kante weg, Quellen sichtbar und wieder
trimmbar/pickbar, Hide-Checkboxen funktionieren danach normal. Trim A, Trim B → Undo,
Undo: exakt umgekehrte Reihenfolge, Endzustand wie vor beiden Trims. Pick-Pair-Kante →
Undo: Kante weg. Undo bei zwischenzeitlich manuell gelöschtem Facet: Statushinweis, kein
Absturz, Rest wird zurückgenommen.

### R11b — Modus "Close Corner" (drei Flächen, Ecke schließen, B16) — ✅ ERLEDIGT (2026-07-05, Build gruen, 45/45 Tests gruen; manuelle qCC-Validierung offen)

**Ergebnis (Kurzfassung, Details im Handoff):** V29 entschied sich für eine separate,
kleine `m_cornerAnchors`-Liste statt einer generalisierten N-Anker-Verallgemeinerung des
bestehenden Zwei-Klick-Automaten (geringeres Regressionsrisiko am validierten Code); das
Gummiband wird über den bestehenden Einzelpunkt-Mechanismus auf den jeweils letzten
Anker aktualisiert (kein neues Overlay nötig), volle Dreiecks-Visualisierung bewusst NICHT
umgesetzt (bräuchte neue Overlay-Mechanik, Befund dokumentiert statt erzwungen; Highlight
aller geklickten Flächen deckt die Fortschrittsanzeige stattdessen ab). Neue,
eigenständige Engine-Funktion `computeThreePlaneCorner()` für die Vor-Trim-
Degeneriertheitsprüfung (gleiche Determinanten-/Cramer-Formel wie `computeCornerPoints()`s
Stufe 1, ohne dessen kantengraphabhängige Gates). `m_isTrimMode` durch ein
`InteractiveGesture`-Enum (PickPair/PickTrim/CloseCorner) ersetzt, `onItemPicked()`
verzweigt bei CloseCorner sofort in einen eigenen Handler. Ein kombinierter Undo-Eintrag
pro Corner-Operation (Facetten + Kanten, bewusst ohne Eckpunkt-Entity -- siehe Handoff-
Begründung).

**Verifikation zuerst:**
- V29: am bestehenden Zustandsautomaten nachweisen, wie die Zwei-Klick-Geste auf drei
  Klicks erweiterbar ist (Anker-Liste statt Einzel-Anker? Overlay-/Gummiband-Handling je
  Anker?) — minimalinvasive Struktur wählen und belegen. Markierung aller bereits
  geklickten Flächen (`setPlanarHighlight()`, R10g-Helper) ist Pflicht; Gummiband
  mindestens vom letzten Anker zur Maus, volle Dreiecks-Visualisierung nur, falls ohne
  neue Mechanik machbar (Befund dokumentieren, nicht erzwingen).

**Umsetzung:**
1. Neuer Button "Close Corner" + Checkbox "Trim all" (Default AN). Gegenseitiger
   Ausschluss mit Pick Pair und Pick & Trim (bestehendes Muster). Space bleibt exklusiv
   Pick Pair.
2. Geste: drei Klicks auf drei VERSCHIEDENE planare Flächen (Doppel-Pick derselben
   Entity: Statushinweis, Klick zählt nicht). Jeder Klickpunkt wird als Behalten-Punkt
   seiner Fläche gespeichert. ESC bricht die gesamte Geste ab (alle Anker), zweites ESC
   beendet den Modus — bestehende ESC-Leiter-Semantik.
3. Nach Klick 3 SOFORT (kein Zwischendialog):
   a) Degeneriertheits-Vorprüfung: paarweise Parallel-Gates (bestehende Toleranz);
      Drei-Ebenen-Eckpunkt über die bestehende Eck-Mathematik (Cramer-Pfad) — schlägt
      eines fehl: Statusmeldung, KEINE Szenenänderung, Geste endet.
   b) Für Fläche 1 und 2 (immer) sowie Fläche 3 (nur bei "Trim all"): zwei verkettete
      `trimConvexPolygon()`-Aufrufe aus der ORIGINAL-Geometrie der Fläche — gegen die
      beiden anderen Ebenen, Behalten-Seite beide Male aus dem eigenen Klickpunkt. Jeder
      Nicht-Success-Status → atomarer Abbruch der GESAMTEN Operation (keine
      Teilergebnisse), Statusmeldung mit Flächenname und Grund.
   c) Ergebnis-Facets wie bei Pick & Trim (`ccFacet::Create()` + `ensureFacetPolygonMesh()`
      + Display + Supersession via R10h-Pfad, Geschwister-Platzierung,
      Provenienz-Metadaten).
   d) Kanten: für jedes der drei Paare, das noch keine Kante hat (UniqueID-Prüfung inkl.
      R10f-Redirects), interaktive Kante entlang des vereinigten Kontaktsegments erzeugen
      (bestehende Bausteine `unionSegmentOnLine()`/`createEdgeEntity()`). Bei "Trim all"
      AUS für Paare mit Fläche 3: Kontaktsegment der getrimmten Fläche verwenden.
   e) Eckpunkt: über die bestehende Eck-Stufe (`rebuildCornersFromExistingEdges()`-Pfad
      oder dessen Kern) — Source="auto", deterministisch ersetzbar, KEIN handgesetzter
      Sonder-Eckpunkt.
   f) Ein Undo-Stack-Eintrag für die GESAMTE Corner-Operation (alle Facets, alle neuen
      Kanten) — ein Undo stellt den Zustand vor Klick 3 wieder her (R11a-Infrastruktur).
4. Engine-Test (CC-frei) ergänzen: drei paarweise orthogonale Ebenen-Polygone, je Polygon
   zwei verkettete Trims → jedes Ergebnis enthält den gemeinsamen Eckpunkt auf seinem Rand
   (innerhalb Toleranz), alle konvex. Plus ein Fall mit quasi-parallelen Ebenen → sauberer
   Abbruchgrund.

**Akzeptanz:** Engine-Tests grün (Bestand + neue). qCC: Raumecke (Wand/Wand/Boden),
"Trim all" an → alle drei Flächen terminieren an der Ecke, geschlossenes Bild, drei
Kanten + ein Eckpunkt, ein Undo nimmt alles zurück. "Trim all" aus, Klick 3 = Dachfläche
→ Seitenflächen schließen an Dach UND aneinander, Dachfläche unangetastet. Fehlerfälle
(parallele Ebenen, Doppel-Pick) ohne Szenenänderung.

### R11c — Ecken-Schluss: Eckpunkt-Inklusion (B17) — ✅ ERLEDIGT (2026-07-06, Build gruen, 48/48 Tests gruen; manuelle qCC-Validierung offen)
**Motivation (R11a/R11b-Abnahme, Johannes):** Close Corner schließt die Ecke nicht —
Lücke bleibt; wiederholte Ausführung nähert sich dem Ideal nur asymptotisch an. Der
Verlängern-Zweig von `trimConvexPolygon()` erreicht die Schnittlinie nur über die
projizierte Breite des Polygons; der Eckpunkt liegt außerhalb des Kontaktsegments und
wird nie erreicht.

**Verifikation zuerst:**
- V30 (Engine-Test, VOR dem Fix geschrieben, muss den Bug reproduzieren): Drei-Ebenen-
  Szenario, bei dem der gemeinsame Eckpunkt P AUSSERHALB der projizierten Kontaktsegmente
  liegt (schmale Rechtecke, deren Projektionen P nicht überdecken). Zwei verkettete Trims
  pro Fläche wie in `performCloseCorner()` → nachweisen, dass P NICHT auf dem Ergebnisrand
  liegt (erwarteter Fehlschlag = B17-Reproduktion). Test bleibt dauerhaft, nach dem Fix mit
  umgekehrter Erwartung.

**Umsetzung:**
1. Neue Engine-Funktion `expandConvexPolygonToPoint()`: konvexes planares Polygon + Punkt
   P in derselben Ebene (Toleranzprüfung) → konvexe Hülle aus Polygon + P (Monotone-Chain-
   Baustein aus R10a, `convexHull2D()`, wiederverwendet). Liefert das Polygon unverändert,
   wenn P bereits enthalten/auf dem Rand.
2. `performCloseCorner()`: nach den zwei verketteten Trims je Fläche
   `expandConvexPolygonToPoint(ergebnis, P)` — nur für die tatsächlich getrimmten Flächen
   (Fläche 3 bei "Trim all" aus bleibt unangetastet). P liegt auf beiden Schnittlinien und
   in der Ebene, Hülle bleibt in beiden Behalten-Halbebenen → konvex und gültig.
3. Kontaktsegmente/Kanten: nach der Inklusion enden die Kontaktsegmente in P — die Kanten
   der drei Paare müssen bis P reichen.
4. Engine-Tests: V30-Szenario schließt jetzt (P auf dem Rand jedes getrimmten Polygons,
   innerhalb Toleranz); Konvexität; Ergebnis erneut trimmbar; P bereits im Polygon →
   unverändert.

**Akzeptanz:** Tests grün (Bestand + neue). qCC: Raumecke, EIN Close-Corner-Lauf →
sichtbar geschlossene Ecke (hineinzoomen), drei Kanten enden im Eckpunkt.

### R11d — Zwischen-Facets löschen: Provenienzketten-Flattening (B18) — ✅ ERLEDIGT (2026-07-06, Build gruen, 48/48 Tests gruen -- reine qCC_db-Logik, kein Engine-Test; manuelle qCC-Validierung offen)
Setzt den R10h-Backlog-Eintrag um (Voraussetzung: Provenienzketten-Flattening, V25-Befund).

**Umsetzung:**
1. Provenienz-Metadaten von Einzel-UID auf KETTE erweitern (`PlaneRelations.
   TrimSourceChain`, serialisierte UID-Liste): `chain(neu) = chain(vorgänger) +
   [UID(vorgänger)]`. Bestehendes Einzel-Feld für Alt-Facets weiterhin LESEN
   (Rückwärtskompatibilität).
2. `collectSupersessionRedirects()`: mappt jede UID der Kette auf das tragende Facet.
3. Supersession-Pfade (`performTrim()` UND `performCloseCorner()`): Quelle ist
   Plugin-eigenes Trim-Facet (Provenienz vorhanden) → `purgeEntityFromTrackedState()` dann
   `removeFromDB()` (LÖSCHEN statt ausblenden). Quelle ist Original (ccPlane/Fremd-Facet)
   → superseden + komposit-bewusst ausblenden wie bisher.
4. Undo-Kompatibilität: Der Undo-Eintrag eines Trims, der ein Zwischen-Facet löscht,
   speichert vor dem Löschen einen Geometrie-Schnappschuss (Konturpunkte, Ebenengleichung,
   Name, Provenienzkette, Parent-UID); `onUndoRequested()` erzeugt das Facet daraus neu.
5. Konsolidierung: die beiden duplizierten supersede-Pfade (performTrim/performCloseCorner)
   in einen gemeinsamen Helper ziehen.

**Akzeptanz:** qCC: Ketten-Trim (Plane → F1 → F2): F1 ist aus dem Tree GELÖSCHT, Original
bleibt ausgeblendet erhalten; Kante gegen F1/Original wird weiterhin aufgelöst. 3× Close
Corner hintereinander auf derselben Ecke: im Tree genau EIN Facet pro Fläche. Undo nach
Ketten-Trim: F1 wird wiederhergestellt, F2 ist weg.

### R11e — Kanten-Hygiene bei Wiederholung + Undo-Ecken (B18-Rest, B19) — ✅ ERLEDIGT (2026-07-06, Build gruen, 48/48 Tests gruen -- reine qCC_db-Logik, kein Engine-Test; manuelle qCC-Validierung offen)
**Umsetzung:**
1. Paar-Identität über Ketten: `hasExistingEdgeForPair()` normalisiert beide Seiten über
   die Provenienzketten (R11d) auf die Wurzel-Quelle.
2. Existierende Kante eines Paars wird bei erneutem Trim/Corner nicht dupliziert, sondern
   ihre Geometrie auf das vereinigte Segment aktualisiert; Quell-UID-Metadaten auf die
   aktuellen Nachfolger angehoben. Undo-Eintrag speichert für aktualisierte Kanten die
   vorherige Geometrie + Metadaten.
3. Undo-Ecken (B19): `UndoEntry` erhält die Root-UID; `onUndoRequested()` löscht nach dem
   Zurücknehmen zusätzlich alle Source=="auto"-Eckpunkte unter diesem Root.

**Akzeptanz:** qCC: 3× Close Corner auf derselben Ecke → genau drei Kanten, Kanten enden
in P. Undo einer Corner-Operation → keine verwaisten Eckpunkte.

### R11f — Absturz: Checkbox-Toggle während laufender Geste (B20) — ✅ ERLEDIGT (2026-07-06, Build gruen, 50/50 Tests gruen; manuelle qCC-Validierung offen)
**Verifikation zuerst (V32, Befund ins Handoff):** Absturz-Mechanismus am Code nachweisen.
Kandidaten (nicht abschließend): Der "Trim both"-Toggle-Handler (bzw. ein damit verbundener
Slot) räumt Gesten-Zustand ab oder startet den Modus neu (`stopInteractiveMode()`/
`cancelCurrentGesture()`/Highlight-Clear), während `m_hasAnchor` gesetzt bleibt → dangling
`m_anchorEntity` / doppelte Freigabe beim zweiten Klick; oder `updateUndoButtonState()`-
Verkettung; oder Signal-Doppel-Connect. Wenn möglich per Debug-Build/Stacktrace oder
gezieltem Logging reproduzieren; mindestens aber den Code-Pfad lückenlos belegen.

**Umsetzung:**
1. Das Umschalten von "Trim both" (und "Trim all" bei Close Corner) WÄHREND einer laufenden
   Geste ist erlaubt und sicher: Es ändert ausschließlich das beim Gesten-Abschluss gelesene
   Flag, fasst keinen Anker-/Highlight-/Overlay-Zustand an.
2. Defensiv: `onItemPicked()`s Abschlusspfade prüfen `m_anchorEntity` vor Benutzung auf
   Gültigkeit (`find()` über UID oder Null-/Baum-Check gemäß V32-Befund) — kontrollierter
   Abbruch der Geste mit Statusmeldung statt Absturz, falls der Anker je ungültig wird.

**Akzeptanz:** qCC: Anker setzen → Checkbox mehrfach umschalten → zweite Fläche picken: Trim
läuft korrekt mit dem ZULETZT eingestellten Flag-Wert, kein Absturz. Gleiches für Close
Corner mit "Trim all" nach Klick 1 und nach Klick 2.

### R11i — Geometrie: Expansion respektiert frühere Trims (B21) — ✅ ERLEDIGT (2026-07-06, Build gruen, 50/50 Tests gruen; manuelle qCC-Validierung offen)
**Verifikation zuerst:**
- V33 (Engine-Test, VOR dem Fix, muss B21 reproduzieren): Polygon zuerst an einer vierten,
  unbeteiligten Ebene trimmen (Fall a, kreuzend), DANN Close-Corner-Sequenz (zwei verkettete
  Trims + `expandConvexPolygonToPoint`) mit einem P, das so liegt, dass die Hülle über die
  alte vierte Schnittlinie zurückwächst → nachweisen, dass Ergebnisfläche jenseits der alten
  Linie liegt (= B21 reproduziert). Test bleibt dauerhaft.
- V34: Kanten-Seite — nachweisen, ob `createOrUpdatePairEdge()`s Segment-Vereinigung
  (Altkante + neues Kontaktsegment + P) über P hinaus in die Gegenrichtung spannen kann
  (Parameter-min/max auf der Linie, wenn die Altkante auf der anderen Seite von P liegt oder
  aus einem früheren, weiter entfernten Kontakt stammt) — Befund mit konkretem Zahlenbeispiel.

**Umsetzung:**
1. Neue Facet-Metadaten: Liste der angewendeten Schnitt-Constraints (je Trim: Ebenengleichung
   + Behalten-Seite; Arbeitsname `PlaneRelations.TrimConstraints`). Fortschreibung analog
   `TrimSourceChain`: `constraints(neu) = constraints(vorgänger) + [aktueller Schnitt]`.
   `performTrim()` UND `performCloseCorner()` schreiben sie; `PlanarEntityAdapter` liest sie
   (Alt-Facets ohne das Feld: leere Liste, dokumentieren).
2. `expandConvexPolygonToPoint()` erhält die Constraint-Liste: Ergebnis = Hülle(Polygon + P),
   anschließend gegen jede gespeicherte Behalten-Halbebene geclippt (Sutherland-Hodgman-
   Baustein aus R10a). Liegt P selbst außerhalb eines Constraints (Toleranz): Status
   "CornerBehindPriorTrim" → `performCloseCorner()` bricht atomar ab, Statusmeldung nennt die
   betroffene Fläche. (Frühere Trims sind Zusagen — die Ecke darf sie nicht rückgängig
   machen; der Nutzer kann per Undo die alten Trims aufheben, wenn er die Ecke doch will.)
3. Kanten-Fix gemäß V34: Das Kantensegment eines Paares endet hart in P, wenn P auf der
   Linie liegt (P als Klammer-Endpunkt, nicht als bloßer weiterer min/max-Kandidat);
   Altsegment-Anteile JENSEITS von P werden nicht übernommen, außer die Altkante lag
   vollständig jenseits — dann unverändert lassen + Statushinweis (nicht stillschweigend
   kürzen; Befund dokumentieren, falls dieser Fall konstruierbar ist).
4. Engine-Tests: V33-Szenario respektiert jetzt die alte Schnittlinie; P-hinter-Constraint →
   sauberer Abbruchstatus; Kanten-Segment-Fall aus V34.

**Akzeptanz:** Tests grün (Bestand + neue). qCC: Fläche trimmen, dann Ecke mit dieser Fläche
schließen → kein Zurückwachsen über den alten Schnitt; keine überflüssigen/überlangen Kanten
(Kanten enden im Eckpunkt).

### R11h — Undo-Rückstände (B23) + Redo — ✅ ERLEDIGT (2026-07-06, Build gruen, 50/50 Tests gruen; manuelle qCC-Validierung offen)
**Verifikation zuerst:**
- V35: Das P4-Szenario reproduzieren (Corner/Trim-Folge, dann Undo-Kette) und exakt
  nachweisen, WELCHE Objekte übrig bleiben bzw. sich vermehren und aus welchem Code-Pfad sie
  stammen (Kandidaten: `restoreDeletedFacet()` erzeugt Wiedergänger, deren spätere
  Einträge/Referenzen nicht bereinigt werden; Corner-Undo entfernt per Snapshot
  wiederhergestellte, aber inzwischen ersetzte Generationen nicht; `supersededSourceUids`-
  Restore macht Quellen sichtbar, obwohl eine neuere Generation existiert). Befund VOR dem
  Fix ins Handoff.

**Umsetzung:**
1. Fix gemäß V35 — Ziel-Invariante: Nach einem Undo entspricht der DB-Tree-Zustand
   (Sichtbarkeit, Anzahl der Facets je Seed-Ursprung, Superseded-Tags) EXAKT dem Zustand vor
   der rückgängig gemachten Aktion. Engine-nah nicht testbar → manueller Prüfpunkt.
2. Redo: zweiter Stack (LIFO). Undo verschiebt den ausgeführten Eintrag inkl. aller nötigen
   Schnappschüsse (erzeugte Entities: Geometrie+Metadaten; aktualisierte Kanten: Vorher/
   Nachher; gelöschte Zwischen-Facets) auf den Redo-Stack; Redo wendet die Aktion daraus
   wieder an (ohne Neuberechnung, rein aus Schnappschüssen) und schiebt sie zurück auf den
   Undo-Stack. Jede NEUE interaktive Aktion leert den Redo-Stack (Standard-Semantik).
   UID-Wechsel bei Wiederherstellung: alle Stack-Einträge, die betroffene UIDs referenzieren,
   werden beim Wechsel nachgezogen (oder Einträge referenzieren Snapshots statt UIDs --
   Entscheidung dokumentieren). Absturzfreiheit hat Vorrang vor Perfektion: nicht auflösbare
   Einträge überspringen + Statusmeldung (R11a-Muster).
3. Shortcut: V36 — prüfen, ob Ctrl+Y frei ist (Muster V27). Falls belegt: nur Button. Button
   "Redo", enabled nur bei nicht-leerem Redo-Stack und ohne laufende Geste.

**Akzeptanz:** P4-Szenario aus der letzten Abnahme: nach kompletter Undo-Kette keine
Wiedergänger/Duplikate im Tree. Trim → Undo → Redo → Undo: Endzustand jeweils exakt korrekt.
Neue Aktion nach Undo leert den Redo-Stack (Redo-Button disabled).

### R11g — Namen: maximal ein "(trimmed)" (B22) — ✅ ERLEDIGT (2026-07-06, Build gruen, 50/50 Tests gruen; manuelle qCC-Validierung offen)
**Umsetzung:**
1. Basisnamen-Normalisierung beim Erzeugen jedes Trim-/Corner-Facets: alle vorhandenen
   " (trimmed)"-Suffixe des Quellnamens entfernen, dann genau einmal anhängen. "Seed 1 Plane
   (trimmed)" bleibt über beliebig viele Generationen "Seed 1 Plane (trimmed)".
2. Undo-/Redo-Schnappschüsse speichern Namen wie vorgefunden (Alt-Namen mit Mehrfach-Suffix
   bleiben bei Wiederherstellung unverändert -- keine Migration).

**Akzeptanz:** 5× hintereinander trimmen → Name trägt genau ein "(trimmed)".

### Backlog
- "Opaque facets"-Option (Facets ohne Stippling/Transparenz rendern) — kosmetisch,
  kein Blocker (Beobachtung aus der R10d-Abnahme).

## 6. Arbeitsweise

Repo-Root-`AGENTS.md` gilt vollständig (Batch-Regeln, Commit-Disziplin, Regel 8:
Fakten verifizieren statt Analogieschlüsse, Kontextbudget-Stopp). Handoff-Dokument dieses
Plugins: `plugins/core/Standard/qPlaneRelations/session-handoff.md`. Neue technische
Befunde in Abschnitt 3 dieses Plans nachtragen. Commit-Präfix `R<Nr>:`.
