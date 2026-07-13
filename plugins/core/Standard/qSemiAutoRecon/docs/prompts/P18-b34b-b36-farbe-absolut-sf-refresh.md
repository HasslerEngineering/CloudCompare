# P18 — Batch: B34b (Kugelfarbe auf absolute RMS-Schwellen) + B36 (SF-Refresh nach Evaluation)

Gemeinsame Regeln: `docs/prompts/README.md`. Batch-Session, ZWEI Tasks, je eigener
Commit, Build nach jedem Task gruen. Nachbefunde von Johannes (2026-07-13, zweite
Testrunde nach B34a/B35/E2-Install).

---

## TASK 1 — B34b: Kugelfarbe folgt dem RMS immer noch nicht ("eher so ein Gelbton")

### Wurzelursache (von der Planungsebene verifiziert — Beleg im Code nachvollziehen)

`SeedColorMapping::classify()` bewertet `rms/ndt`. Im Auto-NDT-Default gilt
`ndt = 2 * initialRMS` — das Verhaeltnis misst also NUR "wie stark ist der RMS
waehrend des Wachstums gestiegen", NICHT die absolute Flaechenqualitaet. Auf real
ebenen Flaechen landet es strukturell im Mittelband (~0.5-0.85) -> konstanter Gelbton,
egal wie gut/schlecht der Fit ist. B34a hat die Schwellen an die falsche Basis
angepasst statt die Basis zu korrigieren. Indiz: Die Ur-Defaults 0.005/0.02 (T26,
ecd3ba93) entsprechen exakt 5 mm/20 mm — sie waren mutmasslich als ABSOLUTE
Meter-Schwellen gemeint, die Division durch ndt ist der eigentliche Fehler.

### Entscheidung der Planungsebene (verbindlich)

Farbband haengt am **absoluten RMS in Projekteinheit Meter**, Anzeige in **mm**:
- Gruen: RMS <= Gruen-Schwelle (Default **5 mm**)
- Rot: RMS >= Rot-Schwelle (Default **20 mm**)
- Gelb: dazwischen.
Das entspricht dem Nutzer-Erwartungsmodell ("Farbe = RMS-Wert") und dem
Evaluation-Muster ("Warn if RMS >" ist ebenfalls absolut).

### Auftrag

1. `SeedColorMapping`: `classify(rmsMeters, greenThresholdMeters, redThresholdMeters)`
   — keine ndt-Division mehr. Header-Kommentar auf die neue Basis umschreiben
   (inkl. der Historie: T26-Defaults waren absolut gemeint, B34a-Fehlkorrektur).
   mm/Meter-Umrechnung an der bekannten isolierten Konstante ausrichten.
2. Dialog: Die beiden Spinboxen werden zu "Green if RMS <=" / "Red if RMS >=" in **mm**
   (Defaults 5 / 20, sinnvolle Range/Praezision, englische Labels + Tooltip).
   Ueberlappungs-Invariante (gruen <= rot) weiterhin sicherstellen.
3. Aufrufer (`SeededPlanePlugin`, beide Pfade + Diagnose-Logzeile) auf die neue
   Signatur umstellen; die Logzeile nennt jetzt `rms=<mm> (green<=<mm>, red>=<mm>) -> <Farbe>`.
   Der ndt-Guard (`effectiveNormalDistance > 0`) entfaellt als FARB-Bedingung —
   pruefen, ob er noch fuer anderes gebraucht wird.
4. Mapping-Tests anpassen/erweitern (absolute Werte: 3 mm -> Gruen, 10 mm -> Gelb,
   25 mm -> Rot, Grenzwerte exakt).
5. Handoff: B34b-Eintrag (Basis-Korrektur, Entscheidung, warum B34a nicht reichte;
   B34/B34a-Eintraege NICHT umschreiben) + "Manuelle Pruefung (B34b)".

Commit: `B34b: Kugelfarbe auf absolute RMS-Schwellen (mm) — rms/ndt-Basis war selbstreferenziell (Auto-NDT)`.

---

## TASK 2 — B36: Evaluation-SF wird erst nach 3D-Neuaufbau sichtbar

### Befund (Johannes) + verifizierte Ursache

"Das Evaluieren aendert zwar die Punktwolke, das wird aber erst nach einem Neuaufbau
des 3D-Bereichs angezeigt" (fiel beim Ausblenden der Flaechen auf). Verifiziert:
`EvaluationAdapter::evaluateSelectedFacets()` enthaelt NACH dem SF-Schreiben KEINEN
einzigen Refresh-/Redraw-Aufruf (kein `prepareDisplayForRefresh`, kein `refreshAll`,
kein `redraw`).

### Auftrag

1. Nach dem SF-Schreiben je betroffener Wolke: `cloud->prepareDisplayForRefresh()`
   (bzw. das im qM3C2-Praezedenzfall verwendete Muster — nachschlagen, wie
   `qM3C2Process.cpp` nach dem SF-Setzen den Refresh ausloest) und am Ende des
   Laufs einmal `m_app->refreshAll()` + `m_app->updateUI()` (exakte
   ccMainAppInterface-API pruefen). AGENTS.md-Fakt beachten: reine `redraw(true,...)`-
   2D-Refreshes ueberspringen den 3D-Layer — hier ist der 3D-Farb-/VBO-Refresh noetig.
2. Ort: bevorzugt im Adapter (Pipeline faerbt, Pipeline refresht) — der P09-UI-Aufrufer
   bleibt unveraendert; begruenden, falls du es anders schneidest.
3. Handoff: B36-Eintrag + "Manuelle Pruefung (B36)": Compute distances -> Faerbung
   erscheint SOFORT, ohne Ausblenden/Kamerabewegung/Neuaufbau; Zweitlauf mit anderer
   Auswahl aktualisiert ebenfalls sofort.

Commit: `B36: Evaluation-SF sofort sichtbar — fehlender Display-Refresh nach SF-Schreiben`.

---

## Regeln fuer beide Tasks

- Alle Befehle SYNCHRON im Vordergrund, KEINE Sub-Agenten, keine Hintergrundprozesse.
- NIEMALS eine laufende CloudCompare.exe des Nutzers beenden. Vor `cmake --install`
  per tasklist pruefen; laeuft eine -> Install UEBERSPRINGEN, im Handoff/Bericht
  "Install ausstehend" + Prueflisten-Punkt 0 (qCC schliessen, install, neu starten).
- Build: `cmake --build C:\AI\CloudCompare\CloudCompare-build --config Release --parallel`
  (bei Timeout erneut, inkrementell). Tests: SeededPlanePluginTests (27 + angepasste),
  qPlaneRelationsTests (82), EvaluationEngineTests (15).
- git add NUR gezielt geaenderte Dateien (untracked `*_part1.md` und
  CloudCompare-build/-install NICHT anfassen). Jeder Commit mit Trailer
  `Co-Authored-By: Claude Fable 5 <noreply@anthropic.com>`. Nicht ohne Commit enden.

## Rueckmeldung

Je Task: Fix-Stellen (Datei:Zeile), Testzahlen, Build-/Install-Status, Commit-Hash,
manuelle Pruefliste.
