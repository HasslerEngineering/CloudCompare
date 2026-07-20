# projectPlan — qTargetMarker (K-Serie, Arbeitstitel)

Angelegt: 2026-07-20 (Planungsebene, Auftrag Johannes). Status: **nicht begonnen**.
Verbindliche Grob-Spec: `plugins/core/Standard/qSemiAutoRecon/docs/Roadmap.md`, Abschnitt 8
(Phase 6 — K-Serie) und Entscheidungsregister (D9/D11 offen, D10 entschieden).

## 1. Zweck und Einordnung

Subpixel-genaue Mittelpunkte von Schachbrett-Targets aus Intensitäts-/RGB-Kontrast —
Passpunktlisten für Registrierung, Georeferenzierung und CAD-Referenzierung. Allgemeinnutzen
hoch (CC kann nativ nur Kugel-Targets), Umfang klein und abgeschlossen.

**Strategische Positionierung: Türöffner-PR.** Der qTargetMarker-Upstream-PR läuft VOR dem
qSemiAutoRecon-PR und testet die kompletten Upstream-Formalien (Header, Icon, info.json,
Namenskonventionen, Review-Prozess) am kleinen Objekt. Vollständig unabhängig vom
Merge-Plugin (keine Facet-Abhängigkeit) — kann jede Lücke der übrigen Phasen füllen und ist
AB SOFORT startbar.

**D10 (ENTSCHIEDEN): Kopplungsregel.** KEINE Link-Abhängigkeit zu qSemiAutoRecon.
Wiederverwendung durch KOPIE der kleinen, CC-/Qt-freien Engine-Klassen (`PlaneFitter`-Kern
aus `qSemiAutoRecon/SeededPlanes/`) und der UX-Muster (Ray-Ebenen-Schnitt + Cursor-Ring aus
R16/B35, `qPlaneRelations.cpp`) — zwei unabhängige PRs vertragen keine gegenseitige Kopplung.

**Upstream-Anforderungen von Anfang an:** englische UI, CC-Konventionen, saubere
Header/Lizenz, eigenes 64x64-Icon (Muster: qSemiAutoRecon-Icon-Einbindung), info.json.

## 2. Task-Backlog

### K1 — Seeded Target-Erkennung (Kern-Task)

- **UX:** Marker-Klick grob aufs Target (R16-Muster); Marker-Radius definiert die
  Auswerteregion. AUSDRÜCKLICH KEIN Seed-Wachstum — das Target ist koplanar mit der
  Trägerfläche, Wachstum würde nicht am Targetrand stoppen.
- **Lokaler Ebenenfit** (robust, ausreißergewichtet) innerhalb der Region; Ebene ist
  transientes Zwischenprodukt — NICHT behalten per Default, "Keep plane" als Opt-in
  (Debug/Verifikation).
- **Kontrast-Auswertung:** Quellen-Selektor Intensitäts-SF vs. RGB-Luminanz (TLS liefert
  Intensität, SLAM oft nur RGB). Projektion der Regionspunkte in 2D-Ebenenkoordinaten,
  Binarisierung (Otsu o. ä.), Fit der beiden Kontrastkanten als Geradenpaar — Mittelpunkt =
  Schnittpunkt.
- **Mixed-Pixel-Robustheit:** Punkte nahe der Kontrastkante bzw. mit großem Ebenenabstand
  herabgewichten (TLS-Kanteneffekt verfälscht Intensität UND Entfernung).
- **Qualitätsmetrik PFLICHT:** Kanten-Fit-RMS, Punktzahl je Quadrant, Symmetrie-Score —
  bei SLAM-Daten (±1,5 cm) muss sichtbar sein, wann die Schätzung nichts mehr taugt.
- **Ausgabe:** benannter Punkt + Normale + Qualität; Linienkreuz-Visualisierung;
  CSV-Passpunktliste je Projekt.
- **D9 OFFEN:** Linienkreuz achsparallel vs. entlang der erkannten Schachbrettkanten.
  Default-Empfehlung: entlang der Kanten (verifiziert die Erkennung visuell). Vor
  K1-Umsetzung Johannes als nummerierte Optionen vorlegen.

### K2 — Punktwolken-Stanzen

- Punkte der Target-Region als KOPIE-Subwolke (`Target_01`, …) unter dem Ergebnis —
  Original unangetastet (Leitplanke 0.4), kein destruktives Segmentieren.
- Doppelfunktion: (a) visuelles Verifikationsartefakt, (b) Brücke zum bestehenden
  SolidWorks-Workflow (Mittelpunktbestimmung in der Skizze über die gestanzte Wolke),
  solange dem Algorithmus-Mittelpunkt nicht blind vertraut wird.
- **D11 OFFEN:** Stanzregion Markerkreis vs. erkanntes Schachbrettquadrat.
  Default-Empfehlung: Markerkreis (funktioniert auch bei schwacher Erkennung).
- Optionale Nutzung der X1-SolidWorks-Transformation (seit 2026-07-20 in qSemiAutoRecon
  integriert, s. `qSemiAutoRecon/docs/xSeriesPlan.md`) — NUR im Fork wirksam; die
  Upstream-Fassung bleibt ohne diese Kopplung voll funktionsfähig (kein Link, nur
  DB-Tree-Konventionen).

### K3 — Vollautomatische Target-Suche (AUSBAUSTUFE, unspezifiziert)

Suche über die ganze Wolke ohne Seeds — erst nach bewährter K1-Kernmathematik, eigener
Task, kein Architekturvorgriff nötig.

## 3. Arbeitskonventionen für Umsetzungs-Sessions

- Gemeinsame Regeln: `plugins/core/Standard/qSemiAutoRecon/docs/prompts/README.md`
  sinngemäß; Build-Recipe: Repo-AGENTS.md / `BUILD-MERKBLATT.md`. CMake-Option
  `PLUGIN_STANDARD_QTARGET_MARKER` (Default OFF), Scaffold nach qSemiAutoRecon-Muster
  (ein Q_PLUGIN_METADATA).
- Engine (2D-Projektion, Binarisierung, Kanten-Fit, Qualitätsmetriken) CC-/Qt-frei +
  eigenes Test-Executable `qTargetMarkerTests` mit synthetischen Schachbrett-Wolken
  (Muster: `SyntheticClouds.h` in qSemiAutoRecon/SeededPlanes/tests — kopieren/anpassen).
- NIEMALS eine laufende CloudCompare.exe beenden; tasklist vor `cmake --install`.
- UI-Strings englisch (`tr()`), Doku deutsch. `session-handoff.md` mit dem ersten Task
  anlegen. Arbeitstitel "qTargetMarker" nur an dieser Stelle.

## 4. Reihenfolge / Abhängigkeiten

Unabhängig von allen anderen Serien — Lückenfüller. K1 → K2 → (Upstream-PR-Formalien +
PR als Türöffner) → K3 nach Bedarf. Der K-PR geht dem qSemiAutoRecon-PR bewusst voraus
(Roadmap Gesamtreihenfolge Zeile 8/9).
