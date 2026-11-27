# Multi-Audio-Import und -Export

Copyright (C) 2026 NanoTank.

## Importdialog

Beim Einfügen einer lokalen Videodatei mit mehreren Audiospuren bietet
Shotcut die ursprüngliche Standardtonspur, den separaten Import und die
Übernahme des Videos ohne Ton an. Der Dialog erscheint bei Timeline-Drops
sowie beim Anhängen, Einfügen und Überschreiben aus der Quelle. Auch
Einfügevorgänge aus der Wiedergabeliste erkennen mehrere Audiostreams.
**Audiospuren separat importieren** zeigt Streamnummer, Name, Sprache,
Codec, Kanalanzahl und die ursprüngliche Standardtonspur. Die Liste startet
mit allen Streams ausgewählt. Gruppierung und automatische Exportzuordnung
sind im separaten Modus vorausgewählt.

Der separate Import legt Video und gewählte Audiospuren auf eigene
Timeline-Spuren. Bei einem Zeitversatz erhält die betreffende Audiospur
eine Lücke vor dem Ton, und kürzere Streams enden entsprechend früher.
Der gemeinsame Anker bleibt die Einfügeposition des Videos. Die
Shotcut-Gruppierung lässt sich für unabhängige Schnittoperationen wie
gewohnt aufheben. Lautstärke, Filter und der gewählte Audiostream bleiben
pro Clip bearbeitbar.

In einem leeren Projekt übernimmt die automatische Zuordnung Reihenfolge,
Namen, Sprache und Standardtonspur der gewählten Streams. Bei einer
vorhandenen Konfiguration kann jeder Stream eine neue Ausgabespur
erhalten, einer vorhandenen zugeordnet oder ohne Zuordnung importiert
werden. Die vorhandene Standard-Disposition bleibt dabei erhalten.
Ein automatischer vorhandener Mix behält die bisherigen Timeline-Spuren,
wenn die automatische Exportzuordnung beim Import aktiviert ist. Damit
werden alternative Sprachfassungen dem bisherigen Mix nur über eine
ausdrücklich gewählte Zuordnung hinzugefügt.

Die Audio-Vorschau startet mit der importierten Standardfassung oder der
ersten zugeordneten Fassung, falls die Standardfassung abgewählt wurde.
Die zuletzt importierte Startvorgabe wird mit dem Projekt gespeichert.
Ein manuelles Umschalten der Vorschau wirkt nur in der laufenden Sitzung.

## Implementierung

Das paketierte `ffprobe` liest Metadaten, Dispositionen und Zeitstempel. Die
bestehende MLT-Erkennung filtert gewöhnliche Einzelspurdateien vor diesem
Aufruf aus. Der Standard-Importpfad bleibt für Einzelspurquellen verfügbar.
Native MLT-Clips referenzieren die Originaldatei mit `audio_index` und
`astream`. Der Audioclip deaktiviert den Bildstream. Für den Videoclip
wird der Tonstream deaktiviert. Es entstehen keine separaten Audio-Medien.

Der In-Punkt des Audioclips wird im Projektprofil auf Basis der
gemeinsamen Quellzeit gesetzt. MLT berücksichtigt den Streamversatz
bereits beim Lesen. Der Import setzt daher sowohl die Timeline-Position
bei verspätetem Toneinsatz als auch den passenden In-Punkt auf der
Quellzeitachse. Die sichtbaren Clipgrenzen liegen auf dem Projektraster.
Ohne verlässliche Streamdauer reicht der Clip bis zur gewählten
Videogrenze.

Der Import fasst die vorhandenen Track-, Clip- und Gruppierungsbefehle
sowie die Änderung der Multi-Audio-Zuordnung in einem Undo-Schritt
zusammen. Für Redo werden dieselben Timeline-Spur-IDs verwendet. Eine
optionale Ausgabe-ID ermöglicht die Wahl der Vorschau nach dem Öffnen
und hält sie bei Änderungen an anderen Ausgabetracks stabil.

## Prüfung

```bash
python3 extensions/tests/multi_audio_import.py --appdir /pfad/zu/squashfs-root --keep-for-review
```

Der Test erzeugt die MP4- und MOV-Eingaben über den echten
Multi-Audio-Exportdialog. Ein MKV mit sechs unterscheidbaren Signalen
ergänzt den Zeitversatz- und Dauertest. Der Qt-Test prüft die drei
Importmodi, Teilmengen, Gruppierung, Undo/Redo, erneutes Öffnen, Zuordnung
zu vorhandenen Ausgabespuren sowie Bearbeitung und erneuten Export.
ffprobe prüft die resultierenden Metadaten und Dispositionen. Der
dekodierte Ton wird pro Stream auf Bestandteile, Lautstärke und zeitliche
Lage verglichen.

## Prüfergebnisse des Abnahme-AppImages

- Host-CTest 17/17 und SDK-CTest 11/11.
- Die Qt- und Signaltests bestanden bei 25 und 30000/1001 fps. Die
  MOV-Datei aus dem Shotcut-Export wurde mit drei Spuren übernommen,
  bearbeitet und erneut als MKV exportiert. Die Messung bestätigte die
  Absenkung um 6 dB auf genau der bearbeiteten Fassung.
- Das zusätzliche MKV mit sechs Streams wurde per Dateidrop in das
  bestehende Projekt eingefügt. Das Ergebnis enthielt neun Ausgabespuren
  mit der bisherigen Standard-Disposition. Der verzögerte Stream
  begann nach 400 ms und endete 1,2 s später. Die Signalprüfung
  kontrollierte Stille vor und nach dem Ton.
- Die MP4-Tests bestätigten die Auswahl eines einzelnen Streams, den
  Import der ursprünglichen Standardtonspur, Video ohne Ton und die
  explizite Zuordnung zu einer bestehenden Ausgabespur.
- Die Exportregressionen prüften MKV, MP4, MOV, NVIDIA NVENC, RNNoise,
  Kapitelmarken und SpeedRamp. Der Foto-Blitz-Test bestand bei der
  Wiederholung nach einem glibc-Abbruch im ersten Paketlauf. Eine
  Ursache für diesen ersten Abbruch wurde nicht verifiziert.

Die Testprojekte mit Originalmedien und `multi-audio-import-report.json`
bleiben bis zur manuellen Abnahme in den folgenden Testverzeichnissen.

- `test-work/multi-audio-import/atsc_1080p_25-q_z4fqfj`
- `test-work/multi-audio-import/atsc_1080p_2997-ai77s9q5`

`edited.mlt` zeigt den bearbeiteten Drei-Spur-Roundtrip. `shifted.mlt`
enthält zusätzlich den Sechs-Spur-Import mit abweichenden Zeitgrenzen.
Die Exportberichte liegen unter `test-work/reports/` mit den IDs
`031505cc5cda4bba8c07e1044f8f64cc` und `8e74b03bf996458b89b33467672bf05e`.
Die NVENC-Regressionen stehen in `5c293ce73915407cbf131ccaa57de4bb`
und `88b62b9dd8bb4bf98e99c260ca48fee2`. Die separaten Paketberichte
für Kapitelmarken sind `2087fc7dabb24f17918d53d273f79359` und
`f2b13861106348dd8b8c02a0cb4e8343`. Für Foto-Blitz und SpeedRamp
lauten die IDs `70727bdf03f44ea8a675a184b31117ad` und
`ebc5137de6b1410db0f7f4f4ee77396f`.
