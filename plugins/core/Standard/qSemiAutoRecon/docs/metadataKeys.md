# qSemiAutoRecon -- Metadaten-Key-Referenz

Stand: R20 (`docs/prompts/P22-r20-topologie-persistenz.md`), 2026-07-20.

Diese Datei ist die EINE Tabelle aller `ccObject`-Metadaten-Keys (`setMetaData()`/`getMetaData()`,
`QVariantMap`, sichtbar im qCC Properties-Panel unter "Meta data", AGENTS.md T15-Fakt), die von
`qSemiAutoRecon` geschrieben werden -- bestehende (Reiter 1 "Seeded Planes", Reiter 2 "Trim &
Relations") und die neuen R20-Keys. Sie IST das Schnittstellen-Dokument für alle Konsumenten
(Satelliten-Plugins wie qFloorPlan/qTargetMarker, externe Konverter) — das früher geplante
eigene "X0-Schnittstellendokument" ist entfallen, seit die X-Serie in qSemiAutoRecon
integriert wurde (2026-07-20, s. `docs/xSeriesPlan.md`). Jede spätere Metadaten-Änderung im
Plugin wird gegen diese Datei geprüft; `session-handoff.md` und
`qFloorPlan/docs/projectPlan.md` verweisen hierher.

**Nicht enthalten:** Scalar-Field-Namen (z. B. `SASR_Deviation`, Evaluation-Reiter) -- das sind
Punktwolken-Skalarfelder, keine Objekt-Metadaten im Sinne dieser Tabelle. Rein UI-interne Zustände
(Dialog-Fenstergeometrie etc.) sind ebenfalls nicht persistiert und daher hier nicht aufgeführt.

**Spalten:** Key | Entity-Typ | Typ/Einheit | seit | Bedeutung.

## Stabile Identität und Topologie (R20, neu)

Diese Keys sind die .bin-feste Alternative zu den Laufzeit-`ccObject`-UniqueIDs (`getUniqueID()`),
die einen `.bin`-Roundtrip laut V82 NICHT überleben (`ccObject::fromFile()` vergibt bei jedem Laden
neue UIDs, `libs/qCC_db/src/ccObject.cpp`). Namespace `SASR.*` (statt `SeededPlane.*`/
`PlaneRelations.*`) markiert bewusst plugin-weite, reiter-übergreifende Keys -- Details/Herleitung
im R20-V-Schritt, `session-handoff.md`.

| Key | Entity-Typ | Typ/Einheit | seit | Bedeutung |
|---|---|---|---|---|
| `SASR.CollectionType` = `"EntityIdRegistry"` | Registry-Root ("SASR Entity Registry") | string | R20 | Marker für `findOrCreateEntityIdRegistryRoot()` (ein projektweiter Singleton unter `m_app->dbRootObject()`s direkten Kindern, analog zum S2-"Working Frames"-Muster; keine eigenen Kind-Entities, `enabled=false`, rein interne Buchführung). |
| `SASR.NextEntityId` | Registry-Root | int | R20 | Der nächste zu vergebende `SASR.EntityId`-Wert (der Zähler selbst). Von BEIDEN Plugin-Hälften (Reiter 1 `SeededPlanePlugin`, Reiter 2 `qPlaneRelations`) gegen denselben Root gelesen/inkrementiert -- projektweit eindeutig. Absent/0 wird als "noch nicht initialisiert" behandelt (erste Vergabe = 1). |
| `SASR.EntityId` | jede Facet-/Plane-Entity (`ccPlane` aus Reiter 1, `ccFacet` aus Trim/Regularize) | int (>= 1) | R20 | Fortlaufende, projektweit eindeutige, .bin-feste Identität. Einmal vergeben (Erzeugung ODER "nachträglicher Backfill" via `ensureEntityId()` für ältere/fremde Entities), NIE neu vergeben -- überlebt Undo/Redo unverändert (beide restaurieren Metadaten wortwörtlich aus einem Snapshot). Reiter 1: JEDE erzeugte `ccPlane` (auch ein Refit) bekommt eine FRISCHE Id (kein Wiederverwenden), da ein Refit immer eine neue Entity baut statt eine bestehende zu mutieren -- Zähler darf dadurch Lücken haben (akzeptiert, s. u. "Bekannte Lücken"). |
| `SASR.SupersedesId` | Trim-/Regularize-Nachfolger-Facette | int (>= 1) | R20 | Nur auf einer Nachfolger-Entity aus `createTrimmedFacetEntity()`/`createRegularizedFacetEntity()` -- die `SASR.EntityId` des Vorgängers (per `ensureEntityId()` ggf. nachträglich vergeben, falls der Vorgänger R20 noch nicht kannte). .bin-feste Alternative zu `PlaneRelations.TrimSourceUniqueID` (unten, Laufzeit-UID). Reiter 1 hat KEIN Äquivalent (kein Hide+Superseded-Mechanismus für Refits) -- dort daher kein `SASR.SupersedesId`, s. "Bekannte Lücken". |
| `SASR.Edge.FacetIdA` / `SASR.Edge.FacetIdB` | Kanten-`ccPolyline` (auto/interactive) | int (>= 1) | R20 | .bin-feste Alternative zu `PlaneRelations.SourceAUniqueID`/`B` (unten) -- die beiden Quell-Facetten dieser Kante, per `SASR.EntityId`. Wird von `resolveEdgeRelation()`/`maintainAffectedEdges()` als FALLBACK genutzt, wenn die Laufzeit-UID-Auflösung fehlschlägt (der Normalfall nach einem `.bin`-Reload, s. u.). |
| `SASR.Corner.FacetIdA` / `B` / `C` | Corner-`ccPointCloud` (auto) | int (>= 1) | R20 | .bin-feste Alternative zu `PlaneRelations.SourceA`/`B`/`C` (unten, Namen -- kollisionsanfällig bei Duplikaten). Die drei Quell-Facetten dieser Ecke, per `SASR.EntityId`. Corner-TYP (T-Stoß vs. volle Ecke) ist bewusst KEIN neuer Key -- s. Fußnote unten. |

**Corner-Typ (V-Schritt-Befund, keine neue Persistenz nötig):** die Maschinerie unterscheidet
T-Stoß/volle Ecke bereits, über das bestehende `PlaneRelations.EdgeCount` (siehe Tabelle unten):
`RelationEngine::computeCornerPoints()` liefert pro `CornerPoint` ein `edgeCount` von 2 (nur zwei
der drei paarweisen Kanten existieren real -- T-Stoß-artig) oder 3 (alle drei existieren -- volle
Ecke), `RelationEngine.h`s `CornerPoint::edgeCount`-Doc-Kommentar. Dieser Wert wird bereits seit
R9d als `PlaneRelations.EdgeCount` auf jeder Corner-Entity persistiert und übersteht den
`.bin`-Roundtrip unverändert (reiner `int`, keine UID-Abhängigkeit) -- R20 musste hier NICHTS neu
bauen, nur dokumentieren.

**Wiedererkennung nach Reload (V-Schritt-Befund + R20-Fix):** `resolveEdgeRelation()`/
`resolveUniqueIdWithRedirects()`/`maintainAffectedEdges()` (`qPlaneRelations.cpp`) versuchen ZUERST
die Laufzeit-UID (`PlaneRelations.SourceA/BUniqueID` + Supersession-Redirects) -- das funktioniert
nur innerhalb DERSELBEN Session, in der eine Kante erzeugt wurde. Nach einem `.bin`-Reload haben
ALLE Facetten neue Laufzeit-UIDs (V82), eine vor dem Speichern erzeugte Kante wird daher
unauflösbar. R20 ergänzt einen FALLBACK: schlägt die UID-Auflösung fehl, wird `SASR.Edge.FacetIdA/B`
gegen die aktuell gesammelten Facetten' eigene `SASR.EntityId` abgeglichen (`resolveStableEntityId()`).
Greift beim nächsten "Compute Relations"/Trim/Close Corner-Lauf nach einem Reload (kein
automatischer Re-Sync beim bloßen Dialog-Öffnen, s. Handoff "Bewusste Lücken").

## Reiter 1 "Seeded Planes" (`SeededPlanePlugin.cpp`, Namespace `SeededPlane.*`)

| Key | Entity-Typ | Typ/Einheit | seit | Bedeutung |
|---|---|---|---|---|
| `SeededPlane.SchemaVersion` | jede `ccPlane`-Ergebnis-Entity | int | T15 | Metadaten-Schemaversion (aktuell 1). |
| `SeededPlane.EntityType` = `"PlanarSurface"` | Ergebnis-`ccPlane` | string | T15 | Entity-Rollen-Marker. |
| `SeededPlane.CollectionType` = `"SeededPlaneResults"` | Results-Root ("SeededPlane Results") | string | T15 | Marker für `findExistingResultsRoot()` (B28: Wiedererkennung nach `.bin`-Reload per Metadaten statt Zeiger/UID, direkte Kinder der Quellwolke). |
| `SeededPlane.SourcePlugin` = `"SeededPlanePlugin"` | Ergebnis-`ccPlane` | string | T15 | Provenienz. |
| `SeededPlane.SourceKind` = `"ManualSeed"` | Ergebnis-`ccPlane` | string | T15 | Erzeugungsart. |
| `SeededPlane.SeedId` | Ergebnis-`ccPlane` | int | T15 | Seed-ID (primärer Seed einer Gruppe bei Gruppen-Fits). |
| `SeededPlane.GroupId` | Ergebnis-`ccPlane` | int | T24 | -1 = ungruppiert; sonst die gemeinsame Gruppen-ID. |
| `SeededPlane.GroupColorR` / `G` / `B` | Ergebnis-`ccPlane` | int (0-255) je Kanal | T28 | Nur geschrieben wenn `GroupId > 0` -- effektive Gruppenfarbe (Palette oder Custom) zum Zeitpunkt des Fits. |
| `SeededPlane.PointCount` | Ergebnis-`ccPlane` | uint64 | T15 | Anzahl der Fit-Punkte. |
| `SeededPlane.RmsError` | Ergebnis-`ccPlane` | double | T15 | PCA-Fit-RMS. |
| `SeededPlane.NormalX/Y/Z` | Ergebnis-`ccPlane` | double (Einheitsvektor) | T15 | Ebenennormale. |
| `SeededPlane.CentroidX/Y/Z` | Ergebnis-`ccPlane` | double (Projekteinheit) | T15 | Schwerpunkt der Fit-Punkte. |
| `SeededPlane.GrowingEnabled` | Ergebnis-`ccPlane` | bool | T15 | Region-Growing an/aus (Fit-Parameter-Snapshot). |
| `SeededPlane.MaxNormalDistance` | Ergebnis-`ccPlane` | double | T15 | Effektive Normalabstand-Schwelle. |
| `SeededPlane.MaxNormalDistanceAuto` | Ergebnis-`ccPlane` | bool | T15 | Ob die Schwelle automatisch bestimmt wurde. |
| `SeededPlane.GrowthRadius` | Ergebnis-`ccPlane` | double | T15 | Region-Growing-Radius-Parameter. |
| `SeededPlane.MaxArea` | Ergebnis-`ccPlane` | double | T15 | Flächenbegrenzung-Parameter. |
| `SeededPlane.MaxNormalAngleDeg` | Ergebnis-`ccPlane` | double | T15 | Winkel-Gate-Parameter. |
| `SeededPlane.AdaptiveRefit` | Ergebnis-`ccPlane` | bool | T15/T25 | Adaptive-Refit-Kadenz an/aus. |
| `SeededPlane.MaxSeedOffset` | Ergebnis-`ccPlane` | double | T15 | Max. Seed-Versatz-Parameter. |
| `SeededPlane.SourceCloudName` | Ergebnis-`ccPlane` | string | T15 | Name der Quellwolke. |
| `SeededPlane.SourceCloudUniqueId` | Ergebnis-`ccPlane` | uint64 | T15 | Laufzeit-UID der Quellwolke (Session-lokal, V82). |
| `SeededPlane.Kept` | Results-Root | bool | T6b | Ob per "Keep Results" freigegeben. |
| `SeededPlane.KeptIndex` | Results-Root | int | T6b | Laufende Nummer bei mehrfachem "Keep Results" (Namenssuffix "(kept #N)"). |
| `SASR.EntityId` | Ergebnis-`ccPlane` | int | **R20** | s. o. -- fortlaufend, projektweit eindeutig, IMMER frisch vergeben (auch bei einem Refit). |

## Reiter 2 "Trim & Relations" (`qPlaneRelations.cpp`, Namespace `PlaneRelations.*`)

| Key | Entity-Typ | Typ/Einheit | seit | Bedeutung |
|---|---|---|---|---|
| `PlaneRelations.SchemaVersion` | jede erzeugte Entity | int | R9 | Metadaten-Schemaversion (aktuell 1). |
| `PlaneRelations.Type` | Kanten/Corners/Holes/Frames | string | R9/R16/S2 | `"InteractiveEdge"` / `"IntersectionEdge"` (Kanten), `"CornerPoint"` (Ecken), `"Hole"` (Bohrungsgruppe), `"WorkingFrame"` (Arbeits-KS) -- ein gemeinsamer Namespace, unterschieden per Wert. |
| `PlaneRelations.AngleDeg` | Kante | double | R9 | Schnittwinkel der beiden Quell-Ebenen. |
| `PlaneRelations.Orthogonal` | Kante | bool | R9 | Ob der Winkel innerhalb der Orthogonalitätstoleranz liegt. |
| `PlaneRelations.Length` | Kante | double | R9 | Kantenlänge (ungeklippte Ausgangslänge). |
| `PlaneRelations.SourceA` / `SourceB` | Kante | string (Name) | R9 | Namen der beiden Quell-Entities (informativ; Namen sind kollisionsanfällig). |
| `PlaneRelations.SourceAUniqueID` / `SourceBUniqueID` | Kante | uint (Laufzeit-UID) | R9h | Session-lokale Auflösung gegen die Quell-Facetten -- überlebt KEINEN `.bin`-Reload (V82). R20-Fallback s. o. |
| `PlaneRelations.DirX/Y/Z` | Kante | double (Einheitsvektor) | R9 | Kantenrichtung. |
| `PlaneRelations.Extended` | Kante | bool | R9 | Ob die Kante über den reinen Kontaktbereich hinaus verlängert wurde. |
| `PlaneRelations.ClippedLength` | Kante | double | R9 | Tatsächliche (geklippte) Kantenlänge. |
| `PlaneRelations.Source` | Kante/Corner | string | R9 | `"auto"` (Compute-Relations-generiert) oder `"interactive"` (Pick & Trim/Close Corner-Geste). |
| `PlaneRelations.Forced` | interaktive Kante | bool | R9i | Ob die Kante über eine erzwungene (nicht rein geometrische) Regel entstand. |
| `PlaneRelations.Superseded` | ersetzte "originale" Quelle (z. B. `ccPlane`) | bool | R10h | Markiert eine ausgeblendete, durch Trim/Regularize ersetzte Original-Quelle (nie gelöscht, nur versteckt+getaggt). |
| `PlaneRelations.TrimSourceUniqueID` | Trim-/Regularize-Nachfolger-Facette | uint (Laufzeit-UID) | R10b/S1 | Laufzeit-UID der unmittelbaren Vorgänger-Entity -- Session-lokal (V82). R20-Alternative: `SASR.SupersedesId`. |
| `PlaneRelations.TrimCutterUniqueID` | Trim-Nachfolger-Facette | uint (Laufzeit-UID) | R10b | Laufzeit-UID der schneidenden Entity (nur Trim, nicht Regularize). |
| `PlaneRelations.KeepPointX/Y/Z` | Trim-Nachfolger-Facette | double | R11i | Der vom Nutzer geklickte "keep point" dieses Trims. |
| `PlaneRelations.TrimSourceChain` | Trim-/Regularize-Nachfolger-Facette | `QStringList` (Laufzeit-UIDs als Strings) | R11d | Akkumulierte Abstammungskette über mehrere Re-Trims -- Session-lokal (V82), wächst mit `chain(sourceEntity) + [UID(sourceEntity)]`. |
| `PlaneRelations.TrimConstraints` | Trim-/Regularize-Nachfolger-Facette | serialisierte `TrimConstraint`-Liste (string) | R11i | Akkumulierte, bereits angewendete Schnitt-Halbräume (überlebt `.bin` -- reine Zahlenwerte, keine UID-Abhängigkeit). |
| `PlaneRelations.RegularizeSnapKind` | Regularize-Nachfolger-Facette | string | S1 | Art des Regularisierungs-Snaps. |
| `PlaneRelations.RegularizeDeviationDeg` | Regularize-Nachfolger-Facette | double | S1 | Abweichung vor der Regularisierung. |
| `PlaneRelations.RegularizeFamilyLeaderUniqueID` | Regularize-Nachfolger-Facette | uint (Laufzeit-UID) | S1 | Nur wenn diese Facette nicht selbst der Familien-Leader ist -- Session-lokal (V82). |
| `PlaneRelations.SourceC` | Corner | string (Name) | R9 | Name der dritten Quell-Entity (Ecken sind Facet-Tripel). |
| `PlaneRelations.EdgeCount` | Corner | int (2 oder 3) | R9d | Wie viele der drei paarweisen Kanten real existieren -- s. o. "Corner-Typ"-Fußnote (T-Stoß vs. volle Ecke, .bin-fest, unverändert seit R9d). |
| `PlaneRelations.CollectionType` | Results-/Interactive-/Holes-/WorkingFrames-Root | string | R8/R9d/R16/S2 | Marker-Werte: `"RelationResults"` (Results-Root), `"InteractiveGroup"` ("Interactive"-Unterordner), `"HoleResults"` ("Holes"-Unterordner), `"WorkingFramesRoot"` (projektweiter Singleton). |
| `PlaneRelations.SourcePlugin` = `"qPlaneRelations"` | Results-Root | string | R8 | Provenienz. |
| `PlaneRelations.EntityCount` | Results-Root | int | R8 | Anzahl der zuletzt kollektierten Quell-Entities. |
| `PlaneRelations.PairCount` | Results-Root | int | R8 | Anzahl der zuletzt berechneten Paar-Relationen. |
| `PlaneRelations.CornerCount` | Results-Root | int | R8/R18 | Anzahl der zuletzt berechneten/erzeugten Ecken. |
| `PlaneRelations.HoleSourceFacetUniqueID` | Hole-Gruppe | uint (Laufzeit-UID) | R16 | Quell-Facette der Bohrung -- Session-lokal (V82), bei Trim des Trägers per `oldUid->newUid`-Rewrite aktuell gehalten (kein R20-Bedarf, da bereits aktiv gepflegt). |
| `PlaneRelations.HoleSourceFacetName` | Hole-Gruppe | string | R16 | Name der Trägerfläche zum Zeitpunkt der Markierung. |
| `PlaneRelations.HoleCenterX/Y/Z` | Hole-Gruppe | double (Projekteinheit) | R16 | Bohrungsmittelpunkt, auf der Trägerebene. |
| `PlaneRelations.HoleDiameter` | Hole-Gruppe | double (Meter) | R16 | Bohrungsdurchmesser. |
| `PlaneRelations.HoleNormalX/Y/Z` | Hole-Gruppe | double (Einheitsvektor) | R16 | Orientierte Trägerflächen-Normale. |
| `PlaneRelations.ActiveWorkingFrameName` | Working-Frames-Root | string | S2 | Name des aktiven Arbeits-KS (leer/fehlend = "(None)") -- NAMENS-basiert, nicht UID (S2-Begründung: identisch zum R20-Problem, hier bereits gelöst). |
| `PlaneRelations.FrameOriginX/Y/Z` | Working-Frame-Entity | double (Projekteinheit) | S2 | Ursprung des Arbeits-KS. |
| `PlaneRelations.FrameXAxisX/Y/Z` | Working-Frame-Entity | double (Einheitsvektor) | S2 | X-Achse. |
| `PlaneRelations.FrameYAxisX/Y/Z` | Working-Frame-Entity | double (Einheitsvektor) | S2 | Y-Achse. |
| `PlaneRelations.FrameZAxisX/Y/Z` | Working-Frame-Entity | double (Einheitsvektor) | S2 | Z-Achse. |
| `PlaneRelations.FrameSourceFloorName` / `FrameSourceWallName` | Working-Frame-Entity | string | S2 | Informativ: Namen der bei der Definition geklickten Boden-/Wand-Facette. |
| `SASR.Edge.FacetIdA` / `B` | Kante | int | **R20** | s. o. |
| `SASR.Corner.FacetIdA` / `B` / `C` | Corner | int | **R20** | s. o. |
| `SASR.EntityId` | Trim-/Regularize-Nachfolger-Facette | int | **R20** | s. o. |
| `SASR.SupersedesId` | Trim-/Regularize-Nachfolger-Facette | int | **R20** | s. o. |

## Bekannte Lücken / Ausbaustufen (bewusst nicht in R20 gebaut)

- **Kein automatischer Re-Sync beim bloßen Dialog-Öffnen nach einem `.bin`-Reload.** Der
  R20-Fallback (`SASR.Edge.FacetIdA/B` gegen `SASR.EntityId`) greift erst beim nächsten "Compute
  Relations"/Trim/Close Corner-Klick (den bestehenden Aufrufstellen von `resolveEdgeRelation()`),
  nicht proaktiv beim Aktivieren des Reiters. Ein aktives Neu-Auflösen beim Öffnen wäre eine
  DB-mutierende Aktion (Kanten werden in `maintainAffectedEdges()` gelöscht+neu erzeugt) und damit
  eine sichtbare Verhaltensänderung außerhalb des in P22 vorgegebenen Umfangs ("keine neue
  Reiter-2-Funktionalität") -- bewusst nicht gebaut, Nutzer-Workflow "nach Laden einmal Compute
  Relations klicken" bleibt unverändert nötig.
- **Reiter 1 hat kein `SASR.SupersedesId`-Äquivalent für Refits.** Jeder Refit einer Seed-Gruppe
  erzeugt eine komplett neue `ccPlane`-Entity (nie eine In-Place-Mutation) und bekommt daher eine
  FRISCHE `SASR.EntityId` -- es existiert kein "Hide + Superseded-Tag"-Mechanismus wie in Reiter 2,
  an den eine Lineage-Referenz andocken könnte. Für G-Serie/X0 bedeutet das: nur die JEWEILS
  AKTUELLE `ccPlane`-Entity einer Seed-Gruppe trägt eine gültige `SASR.EntityId`; frühere Refit-
  Generationen sind bereits aus dem DB-Baum entfernt und daher ohnehin nicht mehr lesbar. Falls
  G-Serie/X0 eine Refit-Historie braucht, ist das ein eigener Folge-Task (kein R20-Scope-Creep).
- **Zähler-Lücken sind akzeptiert, nicht verhindert.** `SASR.NextEntityId` steigt monoton, aber
  jede verworfene Zwischen-Entity (undo-ter Trim, mehrfacher Live-Refit während des Draggens einer
  Seed-Kugel) verbraucht eine Id, ohne dass diese je wieder auftaucht -- laut P22 ausdrücklich
  zulässig ("der Zähler darf Lücken haben").
- **Manuelles Löschen des "SASR Entity Registry"-Root-Knotens** (DB-Tree, versteckt aber nicht vor
  Löschung geschützt -- CC bietet keine "unlöschbar"-Markierung) setzt den Zähler beim nächsten
  `findOrCreateEntityIdRegistryRoot()`-Aufruf auf 1 zurück, was mit bereits vergebenen, höheren
  `SASR.EntityId`-Werten im Projekt kollidieren KÖNNTE. Gleiche Risikoklasse wie die bestehende
  B28-Dokumentation zu "Results-Root vor dem nächsten Fit gelöscht" -- bewusst nur dokumentiert,
  nicht durch einen vollständigen Projekt-Scan (Scope-Creep) verhindert.
- **`PlaneRelations.HoleSourceFacetUniqueID` bleibt Laufzeit-UID-basiert**, NICHT auf `SASR.EntityId`
  umgestellt -- P22 begrenzt den Scope explizit auf Kanten-/Ecken-Topologie; der bestehende
  `oldUid->newUid`-Rewrite-Mechanismus bei Trim (`qPlaneRelations.cpp`, Hole-Gruppen-Update) hält
  diesen Key bereits INNERHALB einer Session konsistent und ist von R20 unberührt. Ob Holes für
  X0 ebenfalls eine `.bin`-feste Referenz brauchen, ist eine spätere, eigene Entscheidung.
