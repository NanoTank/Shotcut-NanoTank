# Timeline-Marker und Kapitelmarken

Copyright (C) 2026 NanoTank.

## Phase 1

Entwicklungsbasis ist `51f9d1ca8736b90303eadfaf69850f7ed057a017` auf
`feature/chapter-markers`. Der vorhandene Markereintrag am Projekt-Tractor bleibt
die Quelle für Namen, Farbe, Positionsbindung und Kapitelkennzeichnung.
Punktmarker speichern einen Quellframe. Bereichsmarker speichern den ersten
und letzten eingeschlossenen Quellframe desselben Clips. Fehlt ein Endpunkt oder folgt das Ende dem Anfang
nicht mehr, erscheint der Marker als inaktiver Punkt. Ein Schnitt kann die
beiden Endpunkte auf zwei Hälften verteilen. Nicht auflösbare Bildpositionen
bleiben gespeichert und werden bei der nächsten Timeline-Änderung neu geprüft.
Die Bindung verwendet Clip-ID und Quellframeabbildung aus `ClipAnchor`.
Clipkopien erhalten eine eigene Identität. Projektmarker verbleiben bei den
ursprünglichen Clips und werden beim Kopieren eines Clips nicht vervielfältigt.

Ein neuer Marker bindet an einen passenden Videoclip. Ein passender
ausgewählter Clip hat Vorrang. Ein Bereich über mehrere Clips startet als
absoluter Marker. Ältere Marker bleiben absolut und behalten ihre vorhandene
optionale Ripple-Verschiebung. Clipgebundene Marker folgen der Quellposition
und nehmen an dieser zusätzlichen Verschiebung nicht teil. Die Kapiteloption
startet ausgeschaltet. Undo/Redo der Marker verwendet die vorhandenen
Marker-Kommandos.

Der Export liest das vorhandene Timeline-Markermodell. Beim Projektwechsel
wird das Markermodell vor der Freigabe des Tractors geleert. Damit kann eine
Aktualisierung beim Schließen des Projekts nicht auf den alten Tractor zugreifen.

Die Clipbindung erbt die Grenzen der Foto-Blitz-Abbildung. Rückwärtslauf,
freie Zeitabbildungen, mehrere Timeremap-Links und Retiming von VFR-Quellen
lassen sich nicht zuverlässig einem ursprünglichen Bild zuordnen.

## Phase 2

Die Exportoption gilt für Timeline und Marker-Zeitbereiche. Sie folgt dem
eingestellten Container einschließlich der Vorgabe in den erweiterten
Optionen und prüft im Automatikmodus auch die tatsächliche Dateiendung.
Der geprüfte MLT-Quellstand `0926a754` bietet beim Schreiben des
AVFormat-Headers keine Kapitelschnittstelle. Der Export verwendet deshalb
den vorhandenen FFmpeg-FFMETADATA-Workflow nach der Kodierung. Die manuelle
Funktion bleibt im Kontextmenü eines abgeschlossenen Exportjobs verfügbar.

Die Kapitelpositionen werden relativ zum ersten exportierten Projektframe
berechnet. Das Ende des ausgewählten Bereichs ist exklusiv. Bei identischem
Zeitstempel gewinnt der in Unicode-Sortierung erste Titel.
Bereiche liefern ihren Start. Matroska nutzt Nanosekunden, MP4 und MOV
Millisekunden. Bei mindestens einem exportierbaren Kapitel ergänzt Shotcut
bei Bedarf „Start“ bei null.

Der Exportauftrag bleibt bis zum Abschluss von FFmpeg aktiv. FFmpeg kopiert
alle Streams und die globalen Metadaten aus der kodierten Datei. Das
temporäre Remux-Ergebnis liegt im Zielverzeichnis und ersetzt die Originaldatei
nach erfolgreichem Abschluss durch eine atomare Umbenennung. Bei einem
Fehler bleibt der ursprüngliche Export verfügbar und der Auftrag schlägt fehl.

## Reproduzierbare Prüfung

`python3 extensions/tests/chapter_markers.py --appdir <entpacktes-AppImage>`
verwendet isolierte Testprojekte und startet Exporte über den regulären
Exportdialog. Die Prüfung liest MKV, MP4 und MOV mit dem paketierten
`ffprobe` und vergleicht Kapitelzeit, Titel, Container-Metadaten und Tracks.
Ein separater Job prüft den Fehlerpfad nach erfolgreichem Rendering.
Die vorhandenen Regressionen für Foto-Blitz, Farbblende, SpeedRamp,
SpeedZoom und JobQueue bleiben separat ausführbar.

## Manuelle Abnahme und Ergebnisse des Test-AppImages

- AppImage `out/Shotcut-NanoTank-51f9d1ca-wip-dc7f019e-x86_64.AppImage`
- SHA-256 `399282fa48eb6ee939272fc62395da0f2772f29aea64f97deb3bb0c9718f643f`
- Gepinnte Laufzeit MLT `v7.40.0-65-g0926a754`, FFmpeg und ffprobe
  `n9.0.2-12-gc867e13549`. CTest 11/11.
- Kapitelprüfung bei 25 fps und 30000/1001 fps bestanden. Berichte
  `test-work/reports/ab16737cf2b248d1a3ab94de1f2cefd4/` und
  `test-work/reports/7dc4a68379324389afb9bfffe2aa4fed/`.
  Geprüft sind MKV (FFV1/PCM), MP4 (H.264/AAC), MOV (MPEG-4/PCM),
  zwei Untertiteltracks, Metadaten, Unicode, Teilbereich, doppelte Positionen,
  ausgeschlossene Arbeitsmarker und inaktive Marker, leere Kapitelmenge,
  AVI-Tooltip und lesbarer Originalexport bei erzwungenem Remux-Fehler.
- Markerprüfung in beiden Projektprofilen bestanden. Geprüft sind
  Standardbindung, Umschalten auf absolut, Clip- und Spurwechsel, Ripple-Trim,
  Split, Clipkopie, konstanter Zeiteffekt, numerische SpeedRamp, Undo/Redo
  und Projekt-Roundtrip. Das Überspringen und die Reaktivierung eines
  Quellframes sind beim 2×-Zeiteffekt geprüft.
- Foto-Blitz `test-work/reports/41fae6acd4394fe5af7db30087fce005/`.
  Numerische SpeedRamp `test-work/reports/b47887b6aa1046e9b2764afb8b09b850/`.
  Farbblende, SpeedZoom und JobQueue
  `test-work/reports/145acd5c54754117b224b4bb8febd8bd/`.
- Separater FFmpeg-Test für die manuelle Remux-Aufrufvariante in MKV, MP4 und
  MOV. Je 50 kopierte FFV1- und PCM-Pakete zusätzlich per SHA-256 mit dem
  Export ohne Kapitel verglichen.
  `test-work/reports/71770326e0424681b14c6310e97986b3/`.
- NanoTank hat die Desktop-Abnahme für Timeline-Marker und Kapitelmarkenexport
  erfolgreich abgeschlossen und beide Funktionen für main freigegeben.
- Hardwareencoding war mangels verfügbarem Hardwareencoder in der
  automatisierten Testumgebung nicht prüfbar.

Das finale Paket wird aus dem sauberen Stand auf main gebaut. Das Buildmanifest
und die SHA-256-Datei liegen neben dem AppImage unter `out/`. Die technischen
Prüfberichte werden unter `test-work/reports/` abgelegt.
