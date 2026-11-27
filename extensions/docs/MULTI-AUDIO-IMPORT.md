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

Die importierten Timeline-Spuren sind zunächst hörbar. Die
Lautsprechersymbole der Timeline steuern die Wiedergabe. Die
automatisch angelegten Exportzuordnungen regeln den Dateiexport.
Alte Projekte mit einer gespeicherten Vorschauauswahl öffnen
im normalen Timeline-Mix.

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
zusammen. Für Redo werden dieselben Timeline-Spur-IDs verwendet.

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

## Historische Nachbesserung nach der ersten manuellen Abnahme

### Blockierender Datei-Drop

Der Baseline-Test verwendet den Quellstand `7e85e85f` mit einer
eingebauten GUI-Prüfsteuerung. Er sendet Drag-Enter und Drop mit einer
Datei-URL an das echte Timeline-QuickWidget. Die Zwei-Spur-MKV enthält
die beiden getrennt erkennbaren Originalton- und Musikspuren aus einem
vorherigen Shotcut-Export in einer für die Messung verlängerten Fassung.
Der Test lief mit dem entpackten AppImage und sichtbarer X11-Oberfläche.

`TimelineDock::handleDrop` hielt seinen anwendungsmodalen
`LongUiTask` aus der Dateivorbereitung während des nachfolgenden
`QDialog::exec()` am Leben. Beim einzelnen gültigen Eingabefile setzte
`reportProgress` den Bereich auf 0 bis 0. Qt zeigte damit
unbestimmten Fortschritt an. Die geschachtelte Dialog-Event-Loop konnte
den Fortschrittsdialog sichtbar machen, während sie bereits auf die
Streamauswahl wartete.

Die Dateivorbereitung und der Fortschrittsdialog haben jetzt einen
eigenen lexikalischen Gültigkeitsbereich. Vor der Konvertierungsauswahl
und der Multi-Audio-Auswahl ist der Fortschrittsdialog beendet.
Der Baseline-Abbruch betraf die Fortschrittsanzeige, nachdem die
Eingabe-Playlist bereits aufgebaut war. Im reproduzierten Fall wurden
danach das Video und beide Audioclips mit getrennten Producer-Handles
und den absoluten Stream-Indizes 1 und 2 angelegt.

### Wiedergabe und damalige Audiovorschau

Der Baseline-Player lieferte nach der manuellen Stummschaltung weiter
das erste 440-Hz-Signal mit etwa 0,05 Amplitude. Die zweite Frequenz
blieb in der gewählten Vorschau ausgeschlossen. Der Mute-Status und
die Auswahl des Ausgabemixes sind zwei verschiedene Einstellungen.
Die Stream-Indizes und Producer-Handles waren in der Reproduktion
korrekt.

Bei Änderungen der Timeline-Stummschaltung und der Vorschau verwirft
der Player vorausgepufferte Frames mit der alten Audiomischung. Er setzt
die Wiedergabe beim dargestellten Frame fort und behält das Tempo.
Der manuelle Mute-Zustand wird als Bit gesetzt oder gelöscht. Die
Vorschau lässt diesen Zustand und die gespeicherte Ausgabezuordnung
unberührt. Sie setzt ihre temporären Pegelfilter vor die Track-Meter
und verwendet sie bei reinen Mute-Änderungen weiter.

Die Audio-Vorschau hat eine eigene Zeile oberhalb der Timeline und
bleibt auch bei einer schmalen Werkzeugleiste erreichbar. Wenn in der
gewählten Fassung alle Timeline-Spuren stumm oder fehlend sind, nennt
die Anzeige den Grund und verweist auf **Alle Spuren (normaler Mix)**.
Der normale Mix gibt alle manuell freigegebenen Spuren wieder.

```bash
python3 extensions/tests/multi_audio_playback.py --appdir /pfad/zu/squashfs-root --desktop
```

Die GUI-Prüfung nimmt PCM aus den angezeigten Frames des laufenden
SDL-Players auf. Sie schaltet den Vorschau-Combobox per Tastatur um,
prüft jede importierte Spur einzeln mit den übrigen Spuren stumm,
misst den Normalmix und prüft Pegelanzeigen und Wellenformdaten.
Sie bearbeitet jede Fassung mit einem eigenen Gain-Filter, speichert,
öffnet erneut und misst den Mix erneut. Der separate Import-/Export-
Roundtrip prüft unabhängig davon die kodierten Dateien mit ffprobe.

Die sichtbaren X11-GUI-Läufe der korrigierten Fassung waren erfolgreich.
Das Prüfverfahren benutzt SDL mit einem Dummy-Gerät und analysiert die
PCM-Daten, die der laufende Player tatsächlich aus den Timeline-Frames
liest. Die Messung setzt voraus, dass die vorherige Audiowarteschlange
abgelaufen ist. Sie fordert keine Audioberechnung über einen separaten
Producer an.

In der Zwei-Spur-Prüfung lieferte der Normalmix bei manueller
Einzelauswahl das 440-Hz-Signal mit 0,050 und das 1451-Hz-Signal mit
0,063 Amplitude. Die deaktivierte Fassung blieb unter dem Grenzwert.
Bei der stummgeschalteten ersten Vorschaufassung lagen beide Signale
bei null. Die Meter zeigten für die aktiven Fassungen −10,8 bzw.
−9,6 dB und für den jeweils ausgeschlossenen Track −100 dB.

Die Desktop-Testprojekte `playback.mlt` mit Medien und
`playback-report.json` bleiben zur manuellen Abnahme erhalten.

- `test-work/multi-audio-playback/review-2-3jlke_8b`
- `test-work/multi-audio-playback/review-3-qwjatnr2`
- `test-work/multi-audio-playback/review-6-5bw9inum`

Der Baseline-Lauf protokollierte die fehlerhafte Audio-Messung unter
`test-work/multi-audio-playback/baseline-2-4p8tby7z/appdata/shotcut-log.txt`.
Die Paketregressionen für den Roundtrip bei 25 und 30000/1001 fps sind
unter `test-work/reports/f167c2a713fc4e6cbb4b1062fccdafbe` und
`test-work/reports/2c2f3be831184825b8907c53f6e3843c` archiviert.
Weitere Paketberichte stehen unter `test-work/reports/` mit den IDs
`c1d1fc302793404db56219585f17d08b` und `04100ea9700340efadd594508c4e8491`
für Kapitel, `1db0fb147d224b9eb27d345d17410aba` für Foto-Blitz und
`d49f205bccef481f925f7dd822576613` für SpeedRamp.
Die NVENC- und Exportregressionen bei beiden Bildraten stehen in
`acfa2ebf4a43406ca5bf3633a9a1bf70` und `8ae1d14fed2b4680b47ab66cec2adf1a`.

## Aktuelles Bedienkonzept

Die zusätzliche Vorschauzeile und ihre temporären Audiofilter wurden
entfernt. Die Korrektur der Player-Puffer für manuelle Track-Stummschaltungen
bleibt aktiv. Die Zuordnungen im Audio-Accordion wirken ausschließlich beim
Export. Explizit zugeordnete Spuren werden auch bei gesetztem Timeline-Mute
exportiert.
