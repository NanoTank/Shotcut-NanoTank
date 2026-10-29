# Vergleichende Qualitätsanalyse, 28.10.2026

Copyright (C) 2026 NanoTank.

Nur Dokumentations-/Quellprüfung; keine neuen Render-, Build- oder Laufzeittests.
Historische Testergebnisse sind keine neue Verifikation des heutigen WIP.
Planvorschläge benötigen vor Umsetzung die Freigabe von NanoTank.

## Ausgangslage

- Branch `feature/nanotank-integration`, HEAD `5d52304`; gegenüber lokalem
  `origin/main` 12 Commits voraus, gegenüber gespeichertem Trackingbranch 0/0.
  Kein Fetch; keine Aussage über inzwischen geänderten GitHub-Stand.
- Vorhandener WIP: STATUS.md, TEST-CLEANUP.md, render.py, scrolltext_e2e.py,
  unversioniertes storage_selftest.py. Unverändert erhalten, nichts gestaged.
- STATUS, README, Architektur, Produktvision und Handoff berücksichtigt.
  Produktvision/Handoff enthalten historische Stopps und überholte Branchstände;
  aktuelle Integration und spätere Einzelabnahmen haben Vorrang.
- SpeedZoom nativ abgenommen, ScrollText Phase 1C einschließlich Font-/Längenfix
  abgenommen, RIFE Phase 3 einschließlich Framerate-Fix abgenommen.
  Gemeinsame manuelle Integrationsabnahme noch offen.
- Integration dokumentiert native 11/11, Cleanup 14/14, Qt-/Workerprüfungen und
  vollständigen gemeinsamen 343-Frame-Export mit identischem Audio ohne/mit Text.
  Kubuntu benötigt weiterhin alte Videoausgabe; kein spezifischer Erweiterungsfehler.

## SpeedZoom

`transition_speedzoom.c` wählt am Switch genau einen Quellframe. `warp_v2.c`
integriert Transformationen dieses Bildes mit bis zu 48 Samples; keine zeitliche
Mehrbildintegration der Quellbewegung. Das ist eine technische Grenze, kein neu
nachgewiesener Bildfehler. Spiegelung, Mipmaps und premultipliziertes Alpha sind
vorhanden. Keine neuen belegten Blur-/Linsen-/Randartefakte gefunden.
Historisch: 23 Exporte bei 25/30/50/60 fps, kurze Übergänge, extreme HD/4K,
Oracle-/Audioidentität und Sanitizer; siehe USER-REVIEW.md.

Ein harter Motiv-/Helligkeitswechsel ist konstruktiv möglich. Empfehlung:
optionale kurze Überblendung um den Switch, standardmäßig aus, Zeitbreite klar
definiert und an kurze/asymmetrische Übergänge begrenzt. Nutzen mittel bis hoch
bei unähnlichen Clips; Aufwand mittel, Risiko Doppelkonturen und geringerer
Warp-Wirkung. Erst kleiner Sichtvergleich; Aus muss exakt bisherige Bilder liefern.
Presetwerte, extreme, Blur, Linse, Migration und Audio erhalten. Eigene speicherbare
Presets sind ein späterer Komfortgewinn, kein vorrangiger Qualitätsfix.

## ScrollText

Vier Richtungen, Rich Text, HTML-Import/-Export, Schatten, Loop/Abstand,
Transparenz und lange verlängerbare Clips sind implementiert. HTML ist im Projekt
eingebettet. Positionierung bleibt bei normalen Shotcut-Filtern.
Absolute Quellzeit und QPointF-Positionen statt aufsummierter Bewegung;
kein belegter Drift-/Loop-/Trimfehler. Historisch 96 Bewegungskombinationen,
Unicode-/Formatprüfungen, 20/80/150 pt und vollständiger 3000-Frame-Export geprüft.
Lange Clipdauer ist nicht gleichbedeutend mit beliebig großem HTML-Dokument.

Belegte Grenze: Qt-HTML-Teilmenge; Ressourcen blockiert, Bilder/Links bereinigt,
unbekanntes CSS kann verloren gehen. importFile meldet keinen Importverlust und
prüft Decoderfehler nicht explizit. Empfehlung: unterstützten Umfang in der UI
erklären, erkannte Ressourcenverluste/Zeichenfehler verständlich melden;
keinen vollständigen Browser-HTML-Vergleich versprechen. Aufwand klein bis mittel,
geringes Bildrisiko; Originaldatei unverändert und Import atomar/undo-fähig lassen.

Judder/Flimmern bei schnellem Text und niedrigen fps ist plausibel, aber hier nicht
neu nachgewiesen. Erst kurzer Sichttest mit feinen Konturen, großen Fonts/Schatten,
langem Text und gebrochener Verschiebung. Tempo-/Durchlaufhinweis in px/Frame und
Sekunden wäre ein kleiner Komfortgewinn. Kein erzwungenes Pixelraster und kein
neuer Text-Motion-Blur ohne sichtbaren Nachweis und separate Abnahme.

## RIFE

Phase 3 verwendet vollständige Offline-Interpolation und native editierbare
sinusförmige Rampen mit getrennten Brems-/Beschleunigungsdauern und Pitchoption.
Quellabdeckung und automatische initiale Clipverlängerung sind vorhanden.

Belegter Restmangel: ein identisches Nachbarpaar 134/135 im dokumentierten
643-Frame-Test, MLT-Gleitkomma-/Frameabrundung zugeordnet. Anderer MKV-Test ohne
identische Nachbarn. Empfehlung: zuerst genau dieses Fixture auf aktuellem Build
reproduzieren, unabhängige Quellzeit-/Framezuordnung prüfen; nur bei bestätigtem
Fehler kleinste lokale Korrektur suchen. Aufwand mittel, bei nötiger MLT-Änderung
hoch: dann stoppen und separat entscheiden. Kein pauschales Entfernen identischer
Bilder und keine unbemerkte Verschiebung von Quelle, Dauer oder Audio.

Lange MKV: Vollscan und rasterfremde Schnitte bereits korrigiert; echte lange
29,97-fps-MKV im 25-fps-Projekt sowie sechs Quellraten geprüft. Vollständiges
Dateihashing bleibt mit MiB-Fortschritt abbrechbar. Fehlender Index/lange GOP
können weiter warten lassen. managed_run hat Abbruchpolling, aber keine feste
Gesamtlaufzeitgrenze. Kleiner Stillstandshinweis mit Phase/verstrichener Zeit
ist sinnvoller als ein aggressiver automatischer Timeout. Aufwand klein bis mittel;
langsame gültige Berechnung darf nicht voreilig abgebrochen werden.

Weitere belegte Grenzen: spätere Keyframeänderungen planen Clipdauer nicht neu;
bestehende Benutzerfilter/-links werden abgewiesen; VFR wird lokal abgewiesen;
HDR/10-Bit-Erhalt nicht zugesagt; FFV1-progressive Flags benötigen im Testexport
einen Helfer. Audio-Copy kann Paketüberhang haben, rasterfremde Schnitte nutzen
geprüftes PCM. Keine neue Audio-/Cleanupstörung nachgewiesen. Erst klare Hinweise
zu Filtern, freiem Platz und manueller Rampennachbearbeitung ergänzen. Weitere
Kurvenformen oder automatische Neuplanung sind derzeit nicht gerechtfertigt.

## Reihenfolge und begrenzte Abnahme

1. RIFE-Doppler gezielt nachweisen; gegebenenfalls isolierter Fix mit vollständiger
   kurzer Framefolge, Quellende, PTS, Audio und unveränderten Vergleichsfällen.
2. RIFE-Warte-/Grenzhinweise verbessern, soweit im Dialog noch nicht ausreichend;
   blockierte Probe abbrechen, Prozessnachkommen/temporäre Dateien kontrollieren,
   Cachewiederverwendung und persistente Ergebnisse erhalten.
3. SpeedZoom-Crossfade als optionale sichtbare Verbesserung: zunächst wenige
   unterschiedliche Clippaare, 0,7–1 s plus kurze/lange Dauer, 25/60 fps;
   Aus-Pfad bytegleich, Ein-Pfad manuell freigeben, Undo/Projekt/Audio prüfen.
4. ScrollText-Importtransparenz, danach bei Bedarf Tempo-/Durchlaufhinweis;
   unterstützten Rich Text/Unicode, Importfehler, Undo und Reopen gezielt prüfen.
5. Nur bei sichtbarer Reproduktion weitere ScrollText- oder Warp-Renderänderung.

Je Freigabe nur eine Verbesserung. Neue Tests zentral über Workspace; bestehende
Referenzen und manuelle Reviewläufe erhalten. Keine Qualitätsabsenkung,
Architekturumbauten, Benchmarkmatrix, Commits, Pushes oder Merges.

Quellen: NANOTANK-INTEGRATION.md, USER-REVIEW.md, SCROLLTEXT-PHASE-1B.md,
SCROLLTEXT-PHASE-1C.md, SCROLLTEXT-POSITION.md, RIFE-PHASE-3.md,
RIFE-FRAMERATE-FIX.md und die genannten Implementierungen.
