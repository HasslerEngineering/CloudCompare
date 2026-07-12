# P05 — B28: Doppelter SeededPlane-Results-Root nach Projekt-Laden

Gemeinsame Regeln: `docs/prompts/README.md`. Task-Nummer: **B28** (Alt-Befund aus der
FROZEN qPlaneRelations-Doku, dort als offen an die SeededPlane-Seite uebergeben).

## Befund (FROZEN `plugins/core/Standard/qPlaneRelations/session-handoff.md:157`)

Nach dem Laden eines gespeicherten Projekts (.bin) legt Reiter 1 einen ZWEITEN
"SeededPlane Results"-Root an, statt den geladenen wiederzuverwenden.

## Verbindlicher Faktenstand (V82, FROZEN qPlaneRelations-Handoff, Punkt 4 — nicht neu recherchieren)

`ccObject::fromFile()` vergibt beim Laden NEUE Runtime-UniqueIDs (die gespeicherte UID
wird nur in `oldToNewIDMap` gemappt). Konsequenz: JEDE Wiedererkennung ueber gemerkte
UIDs oder Objektzeiger schlaegt nach einem .bin-Roundtrip fehl. Wiedererkennung nach
Laden funktioniert nur ueber persistente Merkmale: Metadaten-Keys (`setMetaData`,
ueberleben den Roundtrip) oder — fragil — Namen.

## Auftrag

1. **Ist-Mechanik klaeren:** Wie findet/haelt `SeededPlanePlugin` seinen Results-Root
   (`m_planeResultsRoot`, `keepResults()` gibt die Verwaltung ab — `SeededPlanePlugin.cpp`
   ~:1319-1340)? Wann wird ein neuer Root angelegt? Warum matcht der geladene nicht
   (UID-Vergleich? Zeiger? Name?) — exakte Stelle mit Datei:Zeile ins Handoff.
2. **Fix:** Wiedererkennung auf ein persistentes Merkmal umstellen. Vorgabe der
   Planungsebene: ein Metadaten-Key auf dem Root (Muster `SeededPlane.ResultsRoot=true`,
   T15-Metadata-Fakten in AGENTS.md beachten; Scoping-Regel der Invarianten beachten —
   Suche unterhalb des gemeinsamen Vorfahren bzw. DB-Root-Scan wie
   `collectObstructingClouds()`, keine fremden Szene-Roots kapern). Beim Fund:
   vorhandenen Root adoptieren statt neu anlegen. Kein Fund: bisheriges Verhalten.
3. **Randfaelle dokumentieren (nur dokumentieren):** mehrere geladene Projekte mit je
   einem Results-Root (welcher wird adoptiert?), Root vom Nutzer umbenannt/verschoben,
   Root geloescht. Verhalten definieren: adoptiere den ERSTEN Treffer im gescopten
   Suchbereich, sonst neu — im Handoff festhalten.
4. Pruefen, ob Reiter 2 dieselbe Fehlerklasse hat (Results-Root-Wiedererkennung nach
   Laden — die Invarianten sagen "Results-Roots sind nach gemeinsamem Vorfahren
   gescoped"): NUR Befund dokumentieren, kein Mitfixen (eigener Task, falls betroffen).

## Selbsttest (Sonnet)

- Build + beide Suiten gruen + Install. Die Wiedererkennungslogik ist qCC_db-gebunden —
  wenn ein reiner Logik-Kern extrahierbar ist, ohne Umbau zu erzwingen, Test ergaenzen;
  sonst begruendet verzichten.

## Manuelle Pruefung (ins Handoff schreiben)

1. Reiter 1: Seeds setzen, fitten, Keep Results. Projekt als .bin speichern.
2. qCC neu starten, Projekt laden, Plugin oeffnen, neuen Seed fitten, Keep Results.
3. Erwartet: GENAU EIN Results-Root, neue Ergebnisse liegen im geladenen Root; kein
   zweiter Root im DB-Tree.
4. Gegenprobe: frisches Projekt ohne geladenen Root -> Root wird wie bisher neu angelegt.
5. Randfall: geladenen Root vor dem neuen Fit manuell loeschen -> neuer Root entsteht,
   kein Crash (Lifetime! Rohzeiger-Risiko aus Statusanalyse 2.2 beachten).

## Abschluss

Handoff-Eintrag B28 (Ursache, Fix, Randfall-Verhalten, ggf. Reiter-2-Befund), Commit
`B28: Results-Root nach Projekt-Laden per Metadaten-Key wiedererkennen statt UID/Zeiger (V82-Konsequenz)`.
