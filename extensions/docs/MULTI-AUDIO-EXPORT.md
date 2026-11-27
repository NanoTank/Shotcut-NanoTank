# Multi-Audio-Export

Copyright (C) 2026 NanoTank.

## Bedienung

Unter **Exportieren → Erweitert → Audio → Audio-Ausgabespuren** steht zunächst
Track 1 mit dem normalen Timeline-Mix. Mit **Audiotrack bearbeiten…** lässt
sich seine Mischung anpassen. **+ Audiotrack hinzufügen** öffnet einen neuen
Track mit leerer Spurauswahl. Timeline-Spuren, einschließlich des Tons von
Videospuren, können mehreren Ausgabetracks angehören. Ein Häkchen bei
**Standardtonspur** überträgt diese Kennzeichnung auf den gewählten Track.
Beim Entfernen der Standardtonspur erhält der erste verbleibende Track die
Kennzeichnung. Eine vorhandene Timeline-Stummschaltung gilt für alle Mischungen.

Der automatische Mix berücksichtigt neue hörbare Spuren. Eine individuelle
Spurauswahl bleibt beim Anlegen weiterer Timeline-Spuren erhalten. Trackname,
Sprache (dreistelliger ISO-639-2-Code), Spurauswahl, Standardtonspur und die
Option für Foto-Blitz-Geräusche werden im Projekt gespeichert. Codec, Kanäle,
Abtastrate, Bitrate und Qualitätsmodus verwenden die gemeinsamen Einstellungen
des Exportdialogs. Der Dateiexport meldet leere Mischungen und weist andere
Container als Matroska, MP4 oder MOV zurück, wenn individuelle Ausgabespuren
konfiguriert sind.

Mit **Audio-Vorschau** über der Timeline kann die ausgewählte Mischung gehört
werden. **Alle Spuren (normaler Mix)** stellt die übliche Wiedergabe wieder her.
Die Vorschauauswahl gilt für die aktuelle Sitzung. Änderungen am Projektsetup
sind über den regulären Verlauf rückgängig zu machen.

## Architektur

Der vorhandene `avformat`-Consumer erhält von MLT pro Frame eine fertige
Audiomischung. Seine Möglichkeiten zur Kanalverteilung stellen keine
unabhängigen Mischungen aus beliebig überlappenden Timeline-Quellen bereit.
Der Standardmix läuft weiterhin über den bisherigen Einzelspur-Export.

Individuelle Spuren teilen sich einen Auftrag in der Jobs-Liste. Der Auftrag
erstellt einen Snapshot des bestehenden Rendergraphen, einschließlich des
Exportbereichs, der Track-, Clip- und Masterfilter und der MLT-Übergänge.
Der Video-Durchlauf übernimmt die vorhandenen Videoencoder-Einstellungen und
schaltet Audio ab. Die Audio-Durchläufe schalten Bildausgabe ab und setzen das
Audio-Hide-Bit der nicht zugeordneten Timeline-Tracks nur in ihren Kopien des
Graphs. Sie verwenden den Projekttakt und denselben Timeline-Bereich.

Der Foto-Blitz-Filter mischt den Shutter positionsabhängig auf Master-Ebene.
Er bleibt standardmäßig für jede Mischung aktiv. Die Option pro Ausgabetrack
steuert nur den Shutter-Anteil des Filters. Die Bildwirkung verwendet weiterhin
den bestehenden Filterpfad.

FFmpeg übernimmt die kodierten Streams per Stream Copy. Der Auftrag mappt
Audio in der konfigurierten Reihenfolge, setzt Titel, Sprache und
Default-Disposition und übernimmt die Kapitel aus Shotcuts vorhandener
FFMETADATA-Erzeugung. MP4 und MOV führen den angezeigten Audio-Tracknamen als
`handler_name`, Matroska als `title`. MOV verwendet für Sprachen wie Deutsch
den bibliografischen Code `ger`. Der MOV-Muxer kann nur die Sprachkennungen
seiner QuickTime-Sprachtabelle speichern.

Zwischendateien liegen in einem vom Auftrag besessenen temporären Verzeichnis
neben der Zieldatei. Der Auftrag publiziert den fertigen Container durch
Umbenennen innerhalb desselben Dateisystems. Fehler und Abbruch entfernen
die Zwischenmedien. Der Status der Jobs-Liste umfasst Renderer und Muxer.
Container- und Codec-Kompatibilität werden mit dem tatsächlichen MLT/FFmpeg-
Muxer geprüft. Codecfehler erscheinen im Auftragsprotokoll. Ein vorhandenes
Ziel wird erst nach einem erfolgreichen Mux ersetzt.

`shotcut:multiAudio` am Timeline-Tractor enthält die individuelle Mischung.
Referenzen verwenden `shotcut:multiAudioId` an den Track-Playlists. Eine
fehlende Konfiguration bedeutet den automatischen Altprojekt-Mix. Beim
Entfernen eines Timeline-Tracks werden seine Referenzen aus der aktiven
Konfiguration entfernt. Undo stellt die ID und ihre Zuordnungen wieder her.
Die Audio-Vorschau setzt temporäre MLT-Lautstärkefilter, die der XML-Consumer
als interne Filter auslässt. Timeline-Mute-Flags und Projektdatei behalten
ihren regulären Zustand.

## Grenzen

- Ein individueller Export setzt den Einpassmodus für Video voraus. Das
  vorhandene Zweipassverfahren liest den Videographen zweimal.
- Bei einer ausgewählten Vorschau können ausgeblendete Quellen bis zu ihrem
  spurbezogenen Lautstärkefilter dekodiert werden. Der Normalmix läuft ohne zusätzliche Audiofilter.
- Verlustbehaftete Audiocodecs können einen kurzen, codecbedingten Vorlauf
  beziehungsweise Padding erzeugen. Alle Mischungen verwenden dieselben
  Encoderparameter und denselben Zeitbereich.
- Der Exportauftrag verwendet das mitgelieferte `ffmpeg`. Für einen
  Entwicklungsbuild muss es wie bei anderen FFmpeg-Aufträgen neben der
  Shotcut-Binärdatei verfügbar sein.

## Reproduzierbare Prüfung

```bash
python3 extensions/tests/multi_audio.py --appdir /pfad/zu/squashfs-root
```

Der Qt-Test erzeugt seine Timeline mit Videoton, einzeln erkennbaren Tönen,
einem verspätet eingesetzten Audioclip, Lautstärkefiltern, Shutter und
Kapitelmarke. Er bedient den echten Exportdialog und prüft sowohl die
laufende Timeline-Vorschau als auch die Vorschauunabhängigkeit des Exports.
ffprobe und die dekodierten Audiosamples prüfen MKV, MP4 und MOV bei 25 und
30000/1001 fps. Der Test prüft Spurzahl, Default, Metadaten, Kapitel,
Dauer, Toneinsatz und enthaltene Frequenzen. Für ein Testprojekt mit Medien
zur manuellen Sichtung kann `--keep-for-review` angegeben werden. Für
Hardwareencoding steht `--hardware-encoder` mit dem Namen eines auf dem
Testsystem nutzbaren MLT-Encoders zur Verfügung.

Der Über-Dialog wird auf Deutsch und Englisch geöffnet. Der Test prüft den
NanoTank-Hinweis zusammen mit Programmtitel, Logo und Lizenztext.

## Prüfergebnisse des Abnahme-AppImages

- Host-CTest 17/17, SDK-CTest 11/11.
- Host und extrahiertes AppImage bei 25 und 30000/1001 fps. Standardmix,
  individueller Einzeltrack sowie zwei, drei, fünf und sechs Audio-Ausgabetracks.
  ffprobe bestätigte Metadaten, Reihenfolge, Standardspur, Kapitel und Dauer.
  Die Signalprüfung bestätigte die Spurzuordnungen, Stille vor dem verspäteten
  Toneinsatz, die Wirkung der Spur- und Masterfilter und den Shutter pro Mischung.
  Die PCM-Spuren enthielten je 96.000 bzw. 96.096 Samples im Vollbereich.
  Der FFV1-Bildhash blieb über die drei verglichenen Vollbereichsexporte gleich.
- RNNoise wurde mit derselben Audioquelle als Wet/Dry-Paar geprüft. Die
  Testfrequenz wurde in beiden Bildraten unterdrückt. Die numerische SpeedRamp
  verkürzte den Videoclip. Der anschließende Export enthielt sechs Audiospuren.
- NVIDIA `h264_nvenc` mit jeweils einem Videodurchlauf und sechs
  Audio-Ausgabespuren bei beiden Bildraten. Das Rendererprotokoll bestätigt
  die NVENC-Initialisierung.
- Separate Paketregressionen für Kapitelmarken, Foto-Blitz mit Positionsbindung
  und numerische SpeedRamp bestanden. Der Über-Dialog wurde in beiden Sprachen
  aus dem ausgelieferten Paket geprüft.

Die Testprojekte zur manuellen Abnahme liegen samt Medien, Varianten und
Prüfprotokollen in diesen Verzeichnissen.

- `test-work/multi-audio/atsc_1080p_25-d2fghfo5/multi-audio.mlt`
- `test-work/multi-audio/atsc_1080p_2997-u6tcm24v/multi-audio.mlt`
- `speed.mlt` in beiden Testverzeichnissen enthält die verkürzte SpeedRamp.

Die NVENC-Prüfberichte liegen unter
`test-work/reports/451ba1a9e55f44db93ff45570bcb05db` (25 fps) und
`test-work/reports/ccc6e841d86b4bd59bedb182a465d835` (30000/1001 fps).
Die Paketregressionen sind unter `test-work/reports/` archiviert
(`f5ad02755c27493b8aab2fd3872a6bec` und
`692961ac353d4873adcece8353ab528a` für Kapitel,
`1563db0ad71a44c0b4325a7839c3a7a8` für Foto-Blitz und
`e8cb011846734d8dbb3b35adb8df2a12` für SpeedRamp).
