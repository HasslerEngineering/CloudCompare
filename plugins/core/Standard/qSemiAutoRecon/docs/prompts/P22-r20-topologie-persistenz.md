# P22 — R20: Kanten-/Ecken-Topologie .bin-fest persistieren (Schnittstellen-Vorgriff)

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **R20**.
Anlass (Review-Befund + Nutzerentscheidung Johannes, 2026-07-20): qFloorPlan (G-Serie) und
das X0-Schnittstellendokument brauchen eine MASCHINENLESBARE, .bin-feste Zuordnung
"welche Kante gehört zu welchem Facet-Paar, welcher Corner zu welchen Kanten, T-Stoß vs.
L-Ecke". Heute existiert diese Topologie zur Laufzeit in Reiter 2, aber es ist NICHT
spezifiziert/verifiziert, was davon einen .bin-Roundtrip übersteht — und UIDs überleben ihn
laut V82 grundsätzlich NICHT.

## Auftrag

### 1. V-Schritt (Pflicht, zuerst — Ergebnis VOR der Umsetzung ins Handoff)

Kartieren (Datei:Zeile), was heute existiert:
- Wo werden Edge-/Corner-Entities erzeugt/aktualisiert (`maintainAffectedEdges()`,
  `rebuildCornersFromExistingEdges()`, performTrim/CloseCorner-Pfade in
  `TrimRelations/src/qPlaneRelations.cpp`)?
- Welche Zuordnungs-Information tragen sie JETZT (Metadaten? Namen? nur Laufzeit-Zeiger/
  UIDs)? Wie erkennt Reiter 2 nach einem .bin-Reload seine Results-Roots/Entities wieder
  (B28-Mechanismus im Handoff nachlesen und am Code verifizieren)?
- Welche Facet-Identität ist .bin-fest verfügbar (Name? bestehende kMeta*-Keys?)? Falls
  Facetten KEINE stabile, kollisionsfreie Identität haben: eigenen Identitäts-Key einführen
  (s. u.) — das ist erwartbar der Kern des Tasks.

### 2. Metadaten-Konvention definieren + implementieren

- **Stabile Facet-Identität:** z. B. `SASR.EntityId` (fortlaufende, projektweit eindeutige
  Nummer, beim Erzeugen vergeben, in den Metadaten persistiert; Zähler-Persistenz z. B. am
  Results-Root — Muster: S2-Frames werden per NAME wiedererkannt, Namen sind aber
  kollisionsanfällig bei Duplikaten, daher eigener Key). Bei Supersession (Trim/Regularize)
  erbt die Nachfolger-Entity eine NEUE Id und referenziert den Vorgänger
  (`SASR.SupersedesId`) — Lineage wird damit .bin-fest.
- **Kanten:** `SASR.Edge.FacetIdA` / `SASR.Edge.FacetIdB` (+ ggf. vorhandene Zusatzinfos wie
  Schnittlinien-Parameter, nur wenn billig verfügbar).
- **Corners:** `SASR.Corner.EdgeIds` (Liste) bzw. FacetId-Tripel + Corner-Typ, falls die
  Maschinerie T-Stoß/L-Ecke bereits unterscheidet (verifizieren; wenn nicht: NICHT neu
  bauen, nur persistieren, was existiert, und die Lücke dokumentieren).
- Schreiben an ALLEN Erzeugungs-/Pflege-Punkten (auch Edge-Maintenance nach Trim/
  Regularize/Undo-Restore) — nicht nur beim Erstlauf.
- **Wiedererkennung nach Reload:** beim Dialog-Öffnen/Compute die Zuordnungen aus den
  Metadaten rekonstruieren, wo Reiter 2 heute Laufzeit-Zuordnungen hält. Umfang bewusst
  begrenzt: Es geht um PERSISTENZ + LESBARKEIT der Topologie (für G-Serie/X0), NICHT um
  neue Funktionalität in Reiter 2. Wenn die Rekonstruktion in bestehende Pfade eingreifen
  müsste, die heute ohne sie funktionieren: nur die Metadaten schreiben/lesen + eine
  Verifikations-Trace-Ausgabe, und den Integrationsrest als Ausbaustufe ins Handoff.

### 3. Zentrale Key-Referenz anlegen

Neue Datei `docs/metadataKeys.md`: EINE Tabelle ALLER persistierten Metadaten-Keys des
Plugins (bestehende: SeededPlane.GroupId, GroupColorR/G/B, kMeta-Normal/Centroid/…,
S2-Frame-Keys — aus Handoff/Code zusammentragen und verifizieren; plus die neuen
R20-Keys). Spalten: Key | Entity-Typ | Typ/Einheit | seit | Bedeutung. Diese Datei ist der
Vorgriff auf das X0-Schnittstellendokument; Handoff und qFloorPlan-Plan verweisen darauf.

## Selbsttest (Sonnet)

Build + Suiten grün (26 / 102 / 15 + ggf. neue). Was CC-/Qt-frei testbar ist (z. B.
Id-Vergabe-/Lineage-Logik, falls als eigene Klasse geschnitten), testen; Entity-/
Persistenz-Verhalten ist .bin-/UI-gebunden -> manuelle Prüfliste.

## Manuelle Prüfung (ins Handoff schreiben)

1. Szene mit >=3 Facetten, Compute Relations + Trim + Close Corner ausführen ->
   Properties-Panel "Meta data" zeigt auf Kanten `SASR.Edge.FacetIdA/B`, auf Facetten
   `SASR.EntityId`, auf Corners die Referenzliste.
2. Projekt als .bin speichern, qCC neu starten, laden -> dieselben Keys mit denselben
   Werten vorhanden; die referenzierten Ids existieren paarweise (keine Waisen).
3. Trim nach dem Reload: Nachfolger-Facette hat neue `SASR.EntityId` + `SASR.SupersedesId`
   des Vorgängers; Kanten-Maintenance schreibt aktualisierte FacetIds.
4. Undo/Redo eines Trims: Keys bleiben konsistent (kein doppelter Id-Vergabe-Sprung, der
   Zähler darf Lücken haben — dokumentieren).
5. Regressions-Smoke Reiter 2: Compute/Trim/Corner/Export unverändert funktionsfähig.

## Abschluss

Handoff-Eintrag R20 (V-Schritt-Ergebnis, Konvention, bewusste Lücken/Ausbaustufen) +
`docs/metadataKeys.md` + Verweis-Update im qFloorPlan-Plan. Commit(s)
`R20: Kanten-/Ecken-Topologie .bin-fest — <Kurzbefund>`.
