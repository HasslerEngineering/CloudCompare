> **FROZEN (2026-07-10)** — weiterentwickelt als `qSemiAutoRecon`, siehe
> `plugins/core/Standard/qSemiAutoRecon/docs/session-handoff.md`. Diese Datei bleibt unveraendert
> als Referenz stehen (letzter Stand: T26-Nachtrag).

# Session-Handoff: SeededPlanePlugin (kompakt)

Original-Log: `seededplane_session-handoff_part1.md`. Diese Datei ist die kompakte
Arbeitsfassung fuer neue Agenten. Roadmap: `seededplane_projectPlan.md`; Regeln/Build-Recipe:
`AGENTS.md`.

## Aktueller Stand

Letzte Session: T23 + T24 + T25 wurden implementiert, je eigener Commit, Build nach jedem Task
gruen. Automatische Tests zuletzt: `SeededPlanePluginTests.exe` 12/12 gruen. Manuelle qCC-
Validierung fuer T23/T24/T25 ist komplett offen.

Kein neuer Implementierungstask aus dem Log. Naechster Schritt ist Johannes' qCC-Abnahme P1-P5
unten. Bei Befunden kleine Folgetasks schneiden, nicht die abgeschlossenen T-Eintraege
umschreiben.

## Offene qCC-Abnahme P1-P5

Vorher gemaess `AGENTS.md` bauen/installieren. Relevante Flags:
`PLUGIN_STANDARD_SEEDED_PLANE=ON`; fuer Tests zusaetzlich
`PLUGIN_STANDARD_SEEDED_PLANE_TESTS=ON`.

1. **P1 T23 Space-Toggle:** Dialog offen, Fokus in 3D-Ansicht: Space startet/stoppt Capture
   ueber denselben Pfad wie der Button. Fokus in Spinbox oder Seed-Tabelle: Space darf Capture
   nicht toggeln. ESC-Leiter bleibt korrekt.
2. **P2 T24 STRG-Ketten-Szenario:** Drei Seeds auf derselben Ebene setzen; Seed 2 und 3 mit
   STRG. Erwartet: Seed 1 wird rueckwirkend derselben Gruppe zugeordnet, Debug-Spalte/Marker
   zeigen die Gruppe. Weiteren Seed ohne STRG auf anderer Ebene setzen, `Update Fits`: genau
   zwei Ergebnisflaechen, eine Gruppen-Plane und eine Einzel-Plane. Erneutes `Update Fits`:
   keine Duplikate, Einheiten werden kept. STRG als allererster Seed wirkt wie normaler Klick
   plus Statushinweis.
3. **P3 T25 Adaptive refit AUS:** Default aus lassen. Bekannte T9/T12-Regressionsszene fitten
   (z. B. Wand/Boden-Kantentest). Erwartet: Punktzahl, RMS und Ausdehnung wie vor T25.
4. **P4 T25 Adaptive refit AN + Seed-Offset:** Auf realer leicht gekruemmter Flaeche testen.
   Mit `Adaptive refit` an und `Max. Seed Offset=0` darf sich das Wachstum unterscheiden, muss
   aber nicht. Mit kleinem plausiblen Offset (ca. 2-3x Rauschen) soll Wachstum auf gekruemmten
   Flaechen frueher stoppen statt beliebig herumzulaufen.
5. **P5 Regression T14-T20:** Klick-vs-Drag erzeugt keinen Seed, ESC-Leiter, Single-Instance-
   Guard, kein Duplikat beim Schliessen nach Keep Results, Update-Fits/Refit-All-Sprache und
   Undo unveraendert. Besonders: Undo nach STRG-Ketten-Capture stellt Gruppenzugehoerigkeit
   wieder her.

## Was T23-T25 geaendert haben

- **T23:** Space als `QShortcut(Qt::ApplicationShortcut)` im Dialog. Guard gegen unsichtbaren
  Dialog und fokussierte Eingabe-Widgets/Tabelle.
- **T24:** Seed-Gruppen via STRG-Klick. Gruppenzugehoerigkeit ist state-abgeleitet:
  STRG haengt den neuen Seed an die Gruppe des zuletzt gesetzten Seeds; kein separater Zaehler,
  robust gegen Undo. Gruppen werden als gemeinsame Fit-Einheit verarbeitet und erzeugen eine
  gemeinsame `ccPlane`.
- **T25:** `adaptiveRefit` und `maxSeedOffset`. Wichtiger Befund: RegionGrower refittete schon
  vorher periodisch alle `refitEveryNPoints` akzeptierten Punkte. T25 bringt also keine erste
  Refit-Faehigkeit, sondern eine alternative Kadenz pro BFS-Ring plus Seed-Offset-Rollback.

## Zentrale Invarianten

- Core-Klassen `PlaneFitter` und `RegionGrower` bleiben qCC-/Qt-headerfrei; Tests bleiben
  eigenstaendig und leichtgewichtig.
- Seed-Capture ist Release-basiert: Mouse-Press legt nur Pending-Klick an; Drag ab
  `QApplication::startDragDistance()` verwirft ihn. Rotation darf keinen Seed erzeugen.
- Hover-Vorschau darf pro Move hoechstens gedrosselt picken; aktuelles Muster ist
  `QElapsedTimer`-Gate. Keine Neighborhood-Abfrage im reinen Hover-Pfad.
- Dwell-Analyse darf teure Neighborhood/PCA erst nach Stillstand ausfuehren.
- Region Growing startet immer von `originalPoints`/`originalPointIndices`, nicht von einer
  vorher gewachsenen Region. Wiederholte Fits muessen idempotent sein.
- Auto-Normalabstand pro Fit-Einheit: `max(2.0 * RMS, 1e-6)` aus dem Erst-Fit der Original-
  Region; bei Gruppen aus der Vereinigung der Original-Regionen. UI-Label zeigt nur den ersten
  tatsaechlich angewendeten Auto-Wert eines Laufs, Metadaten je Plane enthalten die Wahrheit.
- Remove Seed bei Gruppen: gemeinsames Ergebnis wird verworfen, Restgruppe muss neu gefittet
  werden; Gruppe mit nur einem Restmitglied wird entgruppiert.
- Keep Results entlaesst Results aus Plugin-Besitz. Close-Pfad darf bereits gefittete/gekeepte
  Seeds nicht erneut fitten; nur ergebnislose Seeds bekommen beim Schliessen noch eine Plane.
- Undo ist plugin-intern snapshot-basiert, kein CloudCompare-weites Undo, kein Redo. Bereits
  gekeepte Results liegen ausserhalb des Undo-Scopes.
- Ergebnis-Planes und Results-Roots tragen `SeededPlane.*`-Metadaten; keine Namensparser als
  Schnittstelle fuer Folgeplugins.

## Validierter Funktionsumfang

- Seed-Capture, Fit, `ccPlane`-Ergebnisse, Replace-Semantik.
- Seed-ID-Skalarfeld mit Restore und Ueberlappungsregel "letzter gewinnt".
- Pixelkonstante Marker und Show-Markers-Toggle.
- Hover-Radius-Vorschau und Dwell-Zwei-Waende-Warnung.
- Remove Seed, Keep Results.
- Region Growing mit Growth Radius, Max Normal Distance, Max Area, Normal-Angle-Gate.
- Inkrementelles `Update Fits`, `Refit All`, Clear-Schutz, Undo.
- Production-UI-Cleanup, Metadaten, Klick-vs-Drag-Fix, kontinuierlicher Capture-Modus,
  ESC-Leiter, Tool-Dialog-Z-Order, Single-Instance-Guard, Close/Keep-Duplikat-Fix.

## Bekannte Stolperstellen

- `CCCoreLib.dll` zieht in diesem Fork Qt-DLLs zur Laufzeit nach; "CC-/Qt-frei" meint die
  Quellcode-Architektur von `PlaneFitter`/`RegionGrower`, nicht die DLL-Dependency-Chain.
- `DgmOctree` ist nicht kopier-/verschiebbar; Tests muessen ihn in-place bauen.
- `ccPointCloud::deleteScalarField()` waehlt intern ein neues current SF; gewuenschten Zustand
  danach explizit wiederherstellen.
- `addToOwnDB()`/Preview-Entities: Teardown bewusst behandeln; je nach Entity nicht blind
  ccTracePolylineTool-Details uebernehmen (`ccSphere` hat z. B. kein `setForeground()`).
- `cc2DLabel`-Marker haben keine Per-Marker-Farbe; Seed-Sichtbarkeit kommt ueber SF.
- **B28 offen, unabhaengig von qPlaneRelations/B27:** Nach Projekt-Laden wurde ein doppelter
  SeededPlane-Results-Root beobachtet. Noch keine Ursachenanalyse in diesem Plugin-Track; nur
  als offener Befund mitfuehren, vor einem Upstream-/Persistenzschritt wieder aufgreifen.

## 2026-07-06 — Backlog-Triage (Johannes) + Merge-Vision

Reine Doku-Session (kein Code): Johannes hat das Backlog gemeinsam mit dem qPlaneRelations-
Backlog trianagiert und eine Merge-Vision festgelegt. Kurzfassung, Details in `projectPlan.md`
(Backlog + neuer Abschnitt "Ausblick: Plugin-Fusion"):

- T21/T22: GEPARKT (langfristig wichtig, aktuell keine Prioritaet).
- Presets (Scanner-/MLS-Setups): auf NICE TO HAVE herabgestuft; Presets-Architekturfrage
  (gemeinsame vs. getrennte JSON-Datei) vorerst vom Tisch, Wiedervorlage im Kontext der
  Plugin-Fusion ("ein fusioniertes Plugin = eine Preset-Datei").
- SurfaceModel/Batch-Auswertung sowie RelationGraph/Flaechenbeziehungen/Trimmen/
  Treppenerkennung/CAD-Export-Querverweis: aus dem Backlog GESTRICHEN (in `qPlaneRelations`
  umgesetzt bzw. dort gefuehrt; Auswertungsteil wird der geplante Evaluation-Reiter).
- Pinsel-Selektion/Brush-Seeds: ERSETZT durch neuen Task T26 "Seed-Kugel-Farbe als
  Live-RMS-Feedback" (spezifiziert, Kickoff liegt bei Johannes).
- Seed-Editing ueber Remove hinaus: auf NICE TO HAVE herabgestuft.
- Dwell-Warnschwellen-Tuning, Nachbarschaftspunkte-Highlight (Dwell), RegionGrower-/
  `createPlaneEntity()`-Frame-Angleichung: GESTRICHEN (nicht noetig).
- Neu dokumentiert: T25-Doku-Notiz zum Max-Seed-Offset (OSB-Boden-Befund) in
  "Wichtige technische Fakten" von `projectPlan.md`.
- Neu: Abschnitt "Ausblick: Plugin-Fusion" — beide Plugins werden zu einem Plugin
  "Semi-Automatic Surface Reconstruction" (Arbeitstitel qSemiAutoRecon) mit drei Reitern
  (Seeded Planes / Trim & Relations / Evaluation) fusioniert, Ziel Upstream-Contribution.
  Identischer Abschnitt steht auch in der `qPlaneRelations`-Doku.

Abgleich mit evtl. vorher gelaufenen Kickoffs: Weder T26 noch die T25-Doku-Notiz waren vor
dieser Session bereits eingetragen (geprueft per Volltextsuche in `projectPlan.md`,
`session-handoff.md` und den `_part1`-Archiven) — alles oben ist Neueintrag, keine Duplikate.

## T26 V45 (2026-07-10 Folgesession): Code-Nachweis -- STOP, struktureller Befund

**Schritt 0 (Doku) geprueft:** Die in diesem Auftrag genannte Backlog-Triage (T21/T22 geparkt,
Presets/Seed-Editing nice to have, Dwell-Tuning/Highlight/Frame-Angleichung gestrichen,
SurfaceModel/Batch gestrichen, Brush-Selektion durch T26 ersetzt, T25-Doku-Notiz zum Max Seed
Offset) ist bereits vollstaendig in `projectPlan.md` (Abschnitt "Backlog", "Wichtige technische
Fakten") und im obigen Handoff-Eintrag "2026-07-06 -- Backlog-Triage (Johannes) + Merge-Vision"
vorhanden (Session vom 2026-07-06/07). Keine Doppelung noetig, nichts fehlte.

**V45-Ergebnis: T26 wie spezifiziert nicht wie beauftragt umsetzbar -- Praemisse stimmt nicht
mit dem Code ueberein.**

Der Auftrag geht davon aus, dass jeder Seed durch eine `ccSphere`-Primitive markiert wird, die
sich per `setTempColor()` einfaerben liesse. Tatsaechlich ist die EINZIGE `ccSphere`-Instanz im
gesamten Plugin `m_seedRadiusPreview` (`SeededPlanePlugin.cpp:572`) -- eine transiente
Hover-Radius-Vorschau waehrend des Capture-Modus, die verschwindet/neu positioniert wird
(`setGLTransformation()`), bevor ueberhaupt ein Seed gesetzt wird. Sie ist NICHT an einen
bestimmten Seed gebunden und existiert nach dem Setzen eines Seeds nicht mehr fuer diesen.

Die tatsaechlichen, persistenten Seed-Marker sind ausschliesslich `cc2DLabel`-Objekte, erzeugt
in `SeedVisualizationManager::addSeedMarker()` (`SeedVisualizationManager.cpp:46-78`), aufgerufen
von allen vier Stellen, an denen `SeededPlanePlugin.cpp` einen Marker anlegt/umbenennt
(Zeilen 466, 481, 1230, 1337) -- keine einzige davon erzeugt eine `ccSphere`. Und
`cc2DLabel`-Punktmarker haben laut AGENTS.md (bereits dokumentierter, mehrfach referenzierter
Fakt aus T3) **keine Per-Marker-Farbe** ("folgen der globalen `context.labelDefaultMarkerCol`
-- anders als `ccSphere::setTempColor()`"). Genau der Unterschied, den AGENTS.md dort schon
festhaelt, ist der Grund, warum das im Auftrag beschriebene "Kugel faerbt sich um" strukturell
nicht existiert: es gibt keine Kugel zum Einfaerben, und das vorhandene Label-Marker-System kann
es architektonisch nicht (jedenfalls nicht individuell pro Marker).

Das ist kein Kleinaufwand-"Update-Pfad fehlt noch"-Fall (den der Auftrag als akzeptable
Ueberraschung vorwegnimmt), sondern eine strukturelle Weichenstellung: um farbiges Live-RMS-
Feedback wie spezifiziert zu bekommen, muesste ENTWEDER (a) das gesamte Marker-System von
`cc2DLabel` auf `ccSphere` umgestellt werden (Verlust der kostenlosen bildschirmkonstanten
Groesse -- `cc2DLabel` bekommt das ueber `context.labelMarkerSize * m_relMarkerScale` geschenkt,
T3-Fakt, `ccSphere` muesste das selbst nachbauen, siehe die bestehende
`kSeedPreviewMinIntervalMs`-Drossel-/Redraw-Erfahrung aus T4b als Vergleichsmassstab fuer den
Aufwand einer neuen Screen-Space-Groessenlogik) ODER (b) zusaetzlich zum bestehenden Label eine
ZWEITE, kleine `ccSphere` je Seed/Gruppe eingefuehrt werden, rein fuer die Farbe (additiv, TA-
und Undo-/Remove-/Gruppen-Tracking muesste komplett dupliziert werden -- dieselbe Buchfuehrung,
die `SeedVisualizationManager::m_markersBySeed` fuer Label schon leistet, bräuchte ein zweites
Paralleltracking fuer Kugeln).

**Gemaess Auftrag ("bei strukturellen Ueberraschungen stoppen und Befund liefern") hier
gestoppt, nichts implementiert.** Aus Sicht des Agenten ist (b) der risikoaermere Weg (bestehendes
validiertes Label-System bleibt unangetastet, reine Ergaenzung), aber das ist eine Erweiterung
des urspruenglich als klein eingeschaetzten Tasks und sollte von Johannes bestaetigt werden,
bevor implementiert wird -- insbesondere die Kosten/Nutzen-Frage, ob eine zweite Geometrie pro
Seed (Performance/Sichtbarkeits-Unordnung bei vielen Seeds) den Live-RMS-Nutzen wert ist, oder ob
eine schlankere Alternative (z. B. RMS-Wert/Ampel-Text in der Statuszeile/Seed-Tabelle statt
3D-Farbe) den eigentlichen Bedarf genauso deckt.

Was bei einer Fortsetzung wiederverwendbar ist (kein weiterer Code-Nachweis noetig):
- RMS ist nach jedem Fit in `FittedPlane::rmsError` verfuegbar (`FittedPlane.h:13`), aber NICHT
  persistent pro Seed gespeichert -- `SeedRegion` (`SeedRegion.h:24-41`) haette ein neues Feld
  (z. B. `lastRms`) noetig, um es nach dem Refit fuer eine spaetere Markeraktualisierung
  vorzuhalten (ansonsten simpler Zusatzaufwand, kein struktureller Blocker fuer sich).
  Refit-Kadenz (T25-Stand) laeuft weiterhin ueber `RegionGrower`/`fitSeedUnit()`.
- Gruppen-Fit-RMS (T24) ist bereits EIN gemeinsamer Wert je Fit-Einheit (Gruppen fitten als
  eine Einheit, ein `FittedPlane`) -- Punkt 2 des Auftrags ("eine Farbe je Gruppe aus dem
  gemeinsamen Gruppen-Fit-RMS") waere daher ohne Sonderfall erreichbar, sobald ueberhaupt eine
  einfaerbbare Marker-Geometrie existiert.
- Normal Distance Threshold (NDT) ist bereits ein laufzeitgebundener, nicht hartkodierter
  Parameterwert (`SeedFitParameters::effectiveNormalDistance`), also direkt als Schwellenbasis
  nutzbar, sobald eine Farbzuweisung ueberhaupt stattfindet.

## T26 Umsetzung (2026-07-10, nach Johannes' Rueckmeldung zu V45)

Johannes' Entscheid auf den V45-Befund: Kugel ist optional -- Hauptsache der Marker kann den
RMS-Wert farblich darstellen; Schwellen muessen einstellbar sein. Gewaehlter Weg (risikoaermer,
siehe V45-Optionsliste): ZUSAETZLICHE kleine `ccSphere` je Seed, bestehendes `cc2DLabel`-System
unangetastet.

**Implementiert, Build+Tests gruen (12/12, unveraendert -- Farbfeedback lebt in
Qt-/qCC_db-Code, nicht in `PlaneFitter`/`RegionGrower`), installiert. Manuelle qCC-Abnahme
P1-P3 offen (siehe unten).**

- `SeedVisualizationManager`: neue Methode `setSeedColorMarker(cloud, seedId, worldPosition,
  radius, color)` -- erzeugt beim ersten Aufruf eine kleine `ccSphere` (Radius nur bei Erst-
  Erzeugung angewendet, danach nur Position/Farbe aktualisiert), parallel zur bestehenden
  `cc2DLabel`-Map getrackt (`m_colorMarkersBySeed`, gleiche seedId-Schluesselung). Faerbung ueber
  `ccSphere::setTempColor()`, Positionierung ueber `ccGLMatrix::setTranslation()` +
  `setGLTransformation()` (identisches Muster wie die bestehende Hover-Radius-Vorschau-Kugel).
  `removeSeedMarker()`/`clear()` raeumen die Farbkugel automatisch mit auf (kein separates
  Tracking noetig an den Aufrufstellen).
- `SeededPlanePlugin.cpp`: neue freie Funktion `rmsFeedbackColor(rms, ndt, greenFactor,
  redFactor)` (gruen `<= greenFactor`, rot `>= redFactor`, sonst gelb) -- in `fitSeedUnit()`
  UND in `restoreVisualsFromSeedState()`s separatem Undo-Rebuild-Pfad aufgerufen (zwei
  unabhaengige Stellen, die je einen fertigen `FittedPlane`/`effectiveNormalDistance` haben; die
  zweite existiert eigenstaendig, ruft `fitSeedUnit()` NICHT auf). Farbe nur gesetzt, wenn
  `effectiveNormalDistance > 0` (kein Region-Growing bzw. keine erfolgreich angewendete Schwelle
  => keine NDT-Basis => keine Farbaussage moeglich, bestehender Marker bleibt unangetastet statt
  geraten). Bei T24-Gruppen: EIN gemeinsamer `plane`/RMS fuer die ganze Einheit, jedes Mitglied
  bekommt dieselbe Farbe an seinem EIGENEN Anker (Spec-Punkt 2). Rollback-Fall (T25): `plane`
  ist an dieser Stelle bereits das FINALE (ggf. zurueckgerollte) Ergebnis -- kein Sonderfall
  noetig (Spec-Punkt 4), siehe V45-Wiederverwendungshinweis.
- Marker-Radius: `kSeedColorMarkerRadiusFactor = 0.2` (20% des aktuellen Seed-Erfassungsradius)
  -- bewusst NICHT bildschirmkonstant (das haette eine neue Screen-Space-Groessenlogik gebraucht,
  siehe T4b-Drosselerfahrung als Aufwandsmassstab; ausserhalb des als "erwarteter Kleinaufwand"
  spezifizierten Rahmens).
- Dialog: zwei neue `QDoubleSpinBox` ("RMS Color: Green <=", Default 0.5; "RMS Color: Red >=",
  Default 1.0), Faktoren relativ zur effektiven Max. Normal Distance, NICHT hartkodiert (Spec-
  Punkt 1). Getter `rmsColorGreenFactor()`/`rmsColorRedFactor()`, gleiches On-Demand-Lesemuster
  wie die uebrigen Region-Growing-Parameter.
- Statuszeile/RMS-Anzeige (Spec-Punkt 3): bereits vorhanden -- die Seed-Tabelle hat seit
  laengerem eine "RMS Error"-Spalte (`SeededPlaneDialog.cpp`, befuellt in `updateSeeds()`),
  nichts zu ergaenzen.

**Bewusste Deckungslücke:** ohne Region Growing (bzw. `effectiveNormalDistance == 0`) bleibt ein
Seed farblos (keine Kugel, oder eine aus einem frueheren Lauf stehen gelassene Farbe) -- es gibt
in diesem Fall keine NDT, gegen die RMS sinnvoll bewertet werden koennte. Das ist eine bewusste
Entscheidung (keine geratene Ersatzschwelle), keine vergessene Fallunterscheidung.

### Offene manuelle qCC-Abnahme T26 (P1-P3)

1. **P1:** Seed auf sauberer Ebene (TLS-Daten) -> Kugel gruen; Seed absichtlich ueber eine Kante
   wachsen lassen -> Farbe kippt ueber Gelb nach Rot, synchron zur Refit-Kadenz (T25-Stand:
   `refitEveryNPoints` bzw. Adaptive-Refit-Ringe).
2. **P2:** STRG+Klick-Gruppe aus zwei Seeds -> beide Kugeln identisch gefaerbt, Farbe folgt dem
   Gruppen-Fit (ein gemeinsamer RMS-Wert).
3. **P3:** "RMS Color: Green <="/"RMS Color: Red >=" im Dialog aendern -> Farbschwellen
   verschieben sich entsprechend (gleicher Scan, andere Bewertung) beim naechsten Refit.

Bei Befund: Minimalrepro + betroffene Stelle (`SeedVisualizationManager::setSeedColorMarker()`
bzw. `rmsFeedbackColor()`/die beiden Aufrufstellen in `SeededPlanePlugin.cpp`) im Handoff
festhalten, kleinen T27-Fix schneiden.

## T26 Nachtrag (2026-07-10, direkt im Anschluss): Kugel bestaetigt, Schwellen revidiert

Johannes' Rueckmeldung auf die T26-Umsetzung:
- **Kugel entfernen?** Geprüft und geklaert: `cc2DLabel`s Punkt-Marker-Glyph laeuft ueber
  einen einzigen GETEILTEN statischen `ccSphere` (`c_unitPointMarker`,
  `libs/qCC_db/src/cc2DLabel.cpp:1003/1118-1136`), der pro Redraw-Durchlauf einmalig aus
  `context.labelDefaultMarkerCol` eingefaerbt und fuer JEDES Label im Baum wiederverwendet
  wird -- keine Pro-Instanz-Farbe moeglich, und ohnehin `libs/qCC_db`-Kerncode (Regel 7, nicht
  aenderbar). Johannes bestaetigt: **Kugel bleibt** wie in der vorigen Session implementiert.
- **Schwellen:** urspruenglich genannte Werte (gruen <=0,05, rot >=0,02) ueberlappten sich
  erkennbar falsch. Auf Rueckfrage bestaetigt: **gruen <= 0,005x NDT, rot >= 0,02x NDT**
  (weiterhin Faktoren relativ zur effektiven Max. Normal Distance, nicht absolute RMS-Werte --
  Presets-Tauglichkeit bleibt erhalten). Reine Default-Wert-/Praezisionsaenderung an den beiden
  bestehenden Spinboxen (`SeededPlaneDialog.cpp`): `setDecimals(4)`, Range `0.0001-10.0`,
  Default `0.005`/`0.02`, Schrittweite `0.001` (vorher 2 Dezimalstellen/0,5/1,0 -- zu grob fuer
  die neuen, viel kleineren Werte). Keine Logikaenderung an `rmsFeedbackColor()` noetig, die
  Funktion war immer schon generisch ueber Faktor-Parameter.

Build gruen, `SeededPlanePluginTests.exe` 12/12 unveraendert, Installation erfolgreich.

## Naechster Schritt

Johannes fuehrt P1-P5 durch. Bei gruener Abnahme Handoff aktualisieren und danach erst den
naechsten Roadmap-Punkt planen: T21/T22 reaktivieren, Presets, SurfaceModel/Batch-Auswertung
oder Pinsel-Selektion. Bei Fehlern zuerst Repro und betroffene Invariante notieren, dann einen
kleinen T26/T27-Fix spezifizieren.
