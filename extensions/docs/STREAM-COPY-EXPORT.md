# Stream-Copy-Export

Copyright (C) 2026 NanoTank.

## Bedienung

1. Im erweiterten Export unter **Video** die Option **Unverändert übernehmen (Stream-Copy)** setzen. **Video deaktivieren** schließt den Stream
   vollständig aus.
2. Unter **Audio** erzwingt **Unverändert übernehmen (Stream-Copy)** die
   Kopie für die ausgewählten Ausgänge. Der effektive Codec erscheint
   ausgegraut. Nach dem Ausschalten gelten wieder die gespeicherten
   Einstellungen jedes Ausgangs, einschließlich individuell gewählter
   Stream-Copy. **Diese Audiospur exportieren** steuert die Auswahl pro
   Ausgang. **Audio deaktivieren** schließt sämtliche Audioausgänge aus.
3. Namen, ISO-639-2-Sprachen und Kennzeichnungen lassen sich im jeweiligen
   Audioabschnitt bearbeiten. Die Kennzeichnungen verwenden die
   FFmpeg-Schreibweise, beispielsweise `forced+hearing_impaired+comment`.
   `0` entfernt zusätzliche Kennzeichnungen. Die Standardspur hat ein
   eigenes Kontrollkästchen.
4. Im Metadaten-Tab steuert **Original-Metadaten übernehmen**, ob der
   erweiterte Export Quellmetadaten übernimmt. Explizite Exportangaben haben
   Vorrang. **Kapitelmarken einbetten** verwendet die aktiven Kapitelmarker
   der Timeline. Der erweiterte Export übernimmt keine Kapitel aus der
   Quelldatei. Ohne eingebettete Timeline-Kapitel bleibt die Ausgabe
   kapitellos.
5. MKV, MP4 oder MOV wählen und den Dateiexport starten. Eine abgelehnte
   Stream-Kopie nennt den betroffenen Ausgang und den Grund. Die Auswahl
   bleibt erhalten.

Separate Audioausgänge folgen der Timeline-Reihenfolge. Ausgänge mit
expliziten Mischzuordnungen bleiben erhalten. Im Stream-Copy- und
individuellen Modus erhält jede übrige Audioquelle einen eigenen Ausgang.
Projekte speichern die Checkbox und die individuellen Optionen. Presets
speichern die globale Auswahl. Der frühere globale Kopiermodus lädt die
Checkbox aktiviert. Der frühere individuelle Modus behält seine separaten
Ausgänge mit ausgeschalteter Checkbox. Projekte ohne Stream-Copy-Auswahl
und individuelle Vorgaben verwenden ihren bisherigen Encoding-Pfad.

## Implementierung

- `src/docks/encodedock.*` ergänzt die Exportsteuerung und stellt den Auftrag
  aus der unveränderten MLT-Projektstruktur zusammen. Die bestehende
  Kapitelgenerierung und Positionsbindung bleiben der einzige Pfad für
  Timeline-Kapitel.
- `src/streamcopy.*` prüft für jeden kopierten Ausgang die geroutete
  MLT-Struktur, die Originaldatei und den tatsächlichen FFmpeg-Muxer mit
  einem begrenzten Stream-Copy-Probelauf. Der Prüflauf verwendet keine
  Encoder. Aktive Bearbeitungen und nicht eindeutige Zuordnungen werden
  pro Ausgang abgelehnt.
- `src/multiaudio*` erweitert die bestehenden stabilen Track- und
  Ausgangs-IDs. Neu hinzugefügte Spuren erhalten ihre Export-ID aus der
  Producer-UUID, die Add/Insert-Track bei Undo/Redo wiederherstellen.
  Der Import speichert die FFprobe-Streamdaten an den importierten
  Produzenten. Die MLT-Quelldatei und der absolute Stream-Index bleiben
  direkt mit dem Clip verknüpft. Entfernen, Wiederherstellen und Verschieben
  verwenden die bestehende Timeline und Undo-Historie.
- `src/jobs/encodejob.*` verwendet die bestehende Multi-Audio-Jobkette.
  MLT rendert ausschließlich ausgewählte Encoding-Ausgänge. FFmpeg
  ordnet die fertigen oder die ursprünglichen Streams explizit zu und
  führt sie mit `-c copy` zusammen. Die Jobkette beendet einen Abbruch
  oder Fehler ohne Veröffentlichung der temporären Ausgabedatei.
- Das NanoTank-AppImage verwendet FFmpeg und FFprobe aus der gepinnten
  Runtime. `extensions/build/package-appimage.py` prüft beide Launcher beim
  Packen. `translations/shotcut_de.ts` enthält die deutschen Oberflächentexte.

## Grenzen

- Stream-Copy ist für die gesamte Timeline oder einen einzelnen vollständigen
  lokalen Quellclip vorgesehen. Markerbereich-, Stapel-, Aufnahme- und
  Netzwerkexporte stehen im normalen Export zur Verfügung. Einzelne Audiospuren
  erfordern die Timeline. Smart Rendering und verlustfreie Videoschnitte
  sind außerhalb des Umfangs.
- Ein kopierter Ausgang braucht einen eindeutig zugeordneten Quellstream.
  Schnitte, Mixing, betroffene Filter, Proxy-Export und unsichere zeitliche
  Abbildungen werden abgelehnt. Eine verschobene vollständige Audioquelle
  kann einen Timeline-Offset erhalten. Ein exportiertes Video mit Stream-Copy
  enthält die Quellframes mit ihren individuellen Präsentationsabständen.
- MP4 und MOV können weniger Kennzeichnungen und Tags speichern als MKV.
  Die Verfügbarkeit von Codec- und Container-Kombinationen wird mit dem
  konkreten FFmpeg geprüft. Quell-Untertitel und Anhänge werden beim
  direkten Stream-Copy nicht zusätzlich übernommen. Zwei-Pass-Encoding ist
  im gemischten Exportpfad deaktiviert.
- Ein einzelner Probelauf bestätigt die Muxer-Unterstützung für die
  gemessene Quelle. Später auftretende Paket- oder Schreibfehler können
  den Auftrag weiterhin abbrechen. Das Ziel wird erst nach erfolgreichem
  Muxen ersetzt.

### Weitere geänderte Dateien

`src/CMakeLists.txt` registriert die Kompatibilitätsprüfung.
`extensions/CMakeLists.txt` und `extensions/tests/integration_selftest.cpp`
binden `extensions/tests/stream_copy_selftest.cpp` ein.
`extensions/tests/stream_copy.py` erzeugt die Medien und wertet die Exporte
aus. `STATUS.md` verlinkt die Abnahme und den Feature-Stand.

## Nachweise

`extensions/tests/stream_copy.py` startet die Exportoberfläche in einem
isolierten Testverzeichnis. Die Prüfung vergleicht SHA-256 pro Paket,
Paketreihenfolge und PTS, protokolliert die FFmpeg-Kommandos und zählt
tatsächliche MLT-Renderphasen. Zusätzlich prüft sie Kapitel, Metadaten,
Abbruch, Auftragspublikation und die Zuordnung nach Änderungen an der
Timeline. Kleine Ergebnis- und Job-Protokolle bleiben in den zentralen
Testberichten erhalten.

Ausführung gegen ein entpacktes Review-AppImage:

```sh
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun --fps 30000/1001
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun --fps 60000/1001
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun --size 3840x2160
```

### Gemessene Container-Kompatibilität

Die gepinnte FFmpeg-Runtime `n9.0.2-12-gc867e13549` wurde für jede Kombination
mit einem synthetischen Stream aus Matroska geprüft. Auf einen erfolgreichen
Ein-Paket-Probelauf folgte jeweils ein vollständiges Remuxing mit `-c copy`.
Weitere Profile und Darstellungsvarianten werden beim jeweiligen Export
geprüft.

| Codec | MKV | MP4 | MOV |
| --- | --- | --- | --- |
| H.264, HEVC | Ja | Ja | Ja |
| AV1, VP9 | Ja | Ja | Abgelehnt |
| AAC, AC3, E-AC3, DTS, MP3 | Ja | Ja | Ja |
| TrueHD | Ja | Abgelehnt | Abgelehnt |
| FLAC, Opus | Ja | Ja | Abgelehnt |
| PCM 16/24 Bit Little Endian | Ja | Ja | Ja |

Zentraler Bericht `9e41483814e44e39a1b98485235284a3`.

### Ergebnisse für den Review-Build

| Prüfung | Ergebnis |
| --- | --- |
| CTest auf dem Host und im gepinnten SDK | Je 11 von 11 bestanden |
| Exportoberfläche im entpackten AppImage, 25, 30000/1001 und 60000/1001 fps | Bestanden |
| Exportoberfläche im entpackten AppImage, 4K und 8K VFR bei 25 fps | Bestanden |
| Vollständiger Remux | Null MLT-Renderphasen, 35 Video- und 84 Audiopakete mit übereinstimmenden Paket-Hashes im 25-fps-Fall |
| Gemischter Export | Jeweils genau eine Renderphase für die betroffene Video- oder Audioausgabe. Übrige ausgewählte Pakete blieben unverändert. |
| Externe FLAC-Spur | 200 ms Timeline-Versatz bei 25 fps, überprüft per PTS und Paket-Hash. |
| Zuordnungen und JobQueue | Speichern, Wiederöffnen, Löschen, Verschieben, Undo/Redo, Konfliktmeldung, Abbruch und Bereinigung bestanden. |
| Timeline-Kapitel | Einbettung bei reiner Kopie und gemischtem Export in MKV, MOV und MP4 sowie Export ohne Kapitel bestanden. |

Die zentralen AppImage-Berichte liegen unter `test-work/reports/` in der
Reihenfolge 25 fps, 29,97 fps, 59,94 fps, 4K und 8K.
`b01f990282684a92a14da08389b4c8e3`,
`acd1f3d32f964889b09bd2dd1805b73d`,
`cc29c450210845279dcaf4f7962b8c8e`,
`44c2b829fe9a4f5ca3a1e879a9fdfd48` und
`af998bb139f44e4bada804ee316b90c5`.

Kapitelmarker, Standardexport, Multi-Audio-Export, Import-Roundtrip,
Wiedergabe und RNNoise bestanden im Abnahme-AppImage. Der Foto-Blitz-Test
bestand mit `QV4_FORCE_INTERPRETER=1` einschließlich Vorschau, Clipankern,
Undo/Redo, Speichern, Wiederöffnen und Export. Ohne den Schalter traten
in der Offscreen-Anwendung Timeouts und ein Absturz im
Clipanker-/Geschwindigkeitstest auf. Der reine Foto-Blitz-Renderertest
bestand ohne den Schalter. Ein Lauf mit dem Main-Paket bestand, und ein
früherer Main-Lauf dokumentiert ebenfalls ein Offscreen-Timeout.
Der NVENC-Export auf einer RTX 4070 bestand bei 25 und 30000/1001 fps
(Berichte `e572b4530d47420b82b94f4aa6c8f6dd` und
`2b683fc774b6466695ba2451ae402f6f`). Beim ersten 29,97-fps-Lauf
lief der Offscreen-Test vor dem Hardware-Export in ein Timeout. Der
Wiederholungslauf nutzte den Qt-QML-Interpreter.
Der SpeedRamp-Anwendungstest bestand im Abnahme-AppImage bei 25 und
30000/1001 fps. Die optionalen Node-Tests konnten mangels Node-Laufzeit
nicht starten.

Der Paket-Hashvergleich deckt die in der Anwendung getesteten H.264- und
FLAC-Streams ab. Die übrigen Codec-Kombinationen durchliefen den separaten
Muxertest. Weitere Zeitstempel-Sonderfälle wie negative Eingabe-PTS,
abweichende Edit Lists und Priming für nativ kopiertes AAC wurden nicht
systematisch vermessen.

Datei `out/stream-copy-export/abnahme/Shotcut-NanoTank-4aedb21a-x86_64.AppImage`.
Quell-Commit `4aedb21a`, SHA-256
`24797c84f97bdf0a447d1379e8e1f73f294cd16c0eed262f1a621f74f6e64d51`.

## Abnahme der einheitlichen Stream-Copy-Bedienung

Die technische Abnahme des ursprünglichen Pakets ist erfolgt. Die
UX-Korrektur verwendet dieselbe Checkbox am Anfang der Tabs **Video** und
**Audio**. Audio zeigt bei globaler Kopie den tatsächlich verwendeten
Codec-Modus an. Die gespeicherten Einzelwerte werden dabei nicht geändert.
Kompatibilitätsprüfung und Mux-Auftrag stammen aus der technisch
abgenommenen Version.

Die Anwendungsprüfung des neuen Pakets bestand bei 25 und 30000/1001 fps.
Sie prüft die Position, identische Beschriftung und deutsche Übersetzung der
Checkboxen sowie die Migration der früheren Preset- und Projektmodi. Sie
prüft außerdem die wiederhergestellten Video-, Codec-, Bitraten-, Kanal- und
Layoutwerte, editierbare Audio-Metadaten und Auswahl bei aktiver Kopie sowie
den regulären Export, Remux, gemischten Export und Abbruch. Die kopierten
Pakete wurden erneut per SHA-256 und PTS verglichen. Host- und SDK-CTest
bestanden jeweils 11/11. Die Kapitelmarker- und Multi-Audio-Regressionen
bestanden im Paket. Der Multi-Audio-Test nutzte den Qt-QML-Interpreter.

Paketberichte `f30a13efc094443d9dda8d791a48626f` und
`c2ebbfda0bc1482cb1006172dc3d3036`.

Aktualisiertes Paket
`out/stream-copy-export/abnahme/ux/Shotcut-NanoTank-ea0738f2-x86_64.AppImage`.
Quell-Commit `ea0738f2`, SHA-256
`30db224351e62b73a17dffe7a22a96bd26a0abb47f7b629c3eb5731c47af2745`.

## Kapitelimport und Encoder-Suche

Beim Anhängen, Einfügen oder Überschreiben eines Videoclips liest die
FFprobe-Runtime eingebettete Kapitel aus MKV, MP4 und MOV. Die resultierenden
Marker sind an den Videoclip gebunden und gehören zum selben Undo-Schritt.
Separate Multi-Audio-Spuren erzeugen keine Kapitelmarker. Bereits gespeicherte
Marker werden aus dem Projekt geladen. Für unverändertes Quelltiming
bewahrt der Export die Abweichung zwischen den Timeline-Frames und den
ursprünglichen Start- und Endzeiten. Bei Retiming verwendet er die vorhandene
Quellframe-Bindung. Clipbereiche, Container und deren Zeitauflösung können
die übernommenen Kapitel begrenzen. Unterstützte Kapitel-Tags bleiben
erhalten. Der Export verwendet die aktiven Timeline-Kapitel. Eine manuelle
Auswahl bei **Kapitelmarken einbetten** wird im Projekt gespeichert.

Video, globales Audio und individuelle Audioausgänge nutzen dieselbe
alphabetische Codec-Liste. MLT liefert die Encoder für die Renderpipeline.
FFmpeg ergänzt Codec-Familie und Beschreibung. Die Suche berücksichtigt
Anzeigename, technische ID, Beschreibung und bekannte Aliasnamen.
Mit den Pfeiltasten lässt sich ein Treffer markieren, mit Eingabe auswählen
und mit Escape die Liste schließen. Registrierte Hardware-Encoder sind
gekennzeichnet. Ihre tatsächliche Nutzbarkeit bestimmt weiterhin die
bestehende Geräteprüfung. Projekte, Presets und Renderjobs verwenden
technische IDs.

| Paketprüfung | Ergebnis |
| --- | --- |
| Host- und SDK-CTest | Je 11/11 bestanden |
| Kapitelimport und CFR-/VFR-Remux | MKV, MP4 und MOV importiert. Unveränderte Kapitelzeiten, Editieren, Deaktivieren, Undo/Redo und Wiederöffnen bestätigt. |
| Paketidentität | In jedem MKV-Export alle 35 VFR- bzw. 75 CFR-Videopakete und je 141 Pakete beider Audiospuren identisch. |
| Codec-Bedienung und Presets | Sortierung, Alias- und ID-Suche, Maus, Tastatur, alte und neu gespeicherte Presets, individuelle Stream-Copy und Encoderwiederherstellung bestanden. |
| Encoder | SVT-AV1 bei 25 und 30000/1001 fps. H.264 NVENC bei beiden Raten auf einer RTX 4070. |
| Regressionen | Regulärer und gemischter Export, Multi-Audio-Import und -Export, RNNoise, manuelle Kapitelmarker, numerische SpeedRamp und Foto-Blitz bestanden. |

Die Paketläufe verwendeten isolierte App-Daten. Für blockierte
Offscreen-Erstläufe wurden die Speicherplatzabfrage und der Vorschau-
Hardwaredecoder im Testprofil deaktiviert und der Qt-QML-Interpreter
verwendet. Der NVENC-Test verwendete weiterhin den echten Hardware-Encoder.

Die zentralen Berichte liegen unter `test-work/reports/`.

- Kapitelimport und Paketvergleich `ed26db5dc5534032b5a2e9b6e5b9ee44`, `a858b77e6ab04a84a47e3ace01105b10`.
- Codec-Auswahl, SVT und Stream-Copy `4cc0819926de4876826d16111301f949`, `36e3537eeddb4df6b92d6e93d6e37f23`.
- NVENC und Multi-Audio `f29bb961a70b465083c5e4c79abac0b2`, `4ae41bf214d54abca7ed4b12a0a18ea6`.
- Foto-Blitz `cf3af3ab6b2d42399ff8665bc9255e2c` und SpeedRamp `13d2a0856b854474a080df21b685de49`.

Aktualisiertes Abnahme-AppImage aus `d34c9682` unter
`out/stream-copy-export/abnahme/kapitel-codecs/Shotcut-NanoTank-d34c9682-x86_64.AppImage`.
SHA-256 `a9aa9bda1ec9143105658a7611a0ce2c320369fe10164f938e374b55bc1e3a39`.
