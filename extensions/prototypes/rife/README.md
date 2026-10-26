# NanoTank RIFE Interpolator – Phase 1

Copyright (C) 2026 NanoTank. GPL-3.0-or-later.

Eigenständiger Offline-Prototyp, keine Shotcut-Oberfläche, keine Timeline-Automatik.
Der bestehende MLT-Link `timeremap` übernimmt später das Speed Ramping.
[Testbericht und manuelle Abnahme](../../docs/RIFE-PHASE-1.md).

**Aktueller Exportpfad:** FFV1-Dateien werden verlustfrei progressiv markiert und
auf unveränderte Bilder/Audio-Pakete sowie alle Field-Flags geprüft.
`--full-source` verlängert die Rampenausgabe bis zum Ende aller vier Quellsekunden.
Die vorhandene 200-fps-Datei kann ohne erneutes RIFE verwendet werden:

```bash
python3 extensions/prototypes/rife/export_existing.py \
  --input build/rife-phase1b-real/interpolated-200fps.mov \
  --work-dir build/rife-progressive-mein-test --full-source
```

[Korrektur, vollständiger Test und bekanntes Doppelbild](../../docs/RIFE-PROGRESSIVE-EXPORT.md).
Die Diagnose-Dateien `*.mlt-raw.mkv` enthalten die rohe MLT-Ausgabe und sind nicht
die korrigierten Lieferdateien. Die unveränderte MLT-Binary selbst ist nicht repariert.

## Phase 1B: eigenen Clip und Ausschnitt gemeinsam prüfen

```bash
python3 extensions/prototypes/rife/review.py \
  --input "/pfad/zum/eigenen Clip.mp4" --start 12.4 \
  --work-dir "$PWD/build/rife-phase1b-mein-clip"
```

Dieser Aufruf verwendet die vorhandene lokale RIFE-Installation und die separat
entpackte Shotcut-26.9.27-Laufzeit. Er erzeugt für einen viersekündigen Bereich
200-fps-ProRes, kopierten Originalton, normale und Rampen-MLT-Exporte sowie einen
isolierten Launcher. 25-fps-CFR-Quelle mit Audio erforderlich; Start wird sichtbar
auf das nächste Quellframe gerundet. Endkontext vermeidet unnötige Standbilder.
Quelle ausdrücklich wählen. [Realer Test mit Test.mp4](../../docs/RIFE-PHASE-1B-REAL.md)
technisch bestanden; Sicht-/Hörabnahme offen. Optionale `--ramp-start`/`--ramp-end`
sind Ausgabezeiten relativ zum Ausschnitt und werden auf Projektframes ausgerichtet.
[Details, Prüfstatus und manuelle Abnahme](../../docs/RIFE-PHASE-1B.md).

## Aufruf

Python 3, FFmpeg/ffprobe mit `prores_ks`, ausführbares `rife-ncnn-vulkan` und dessen
Modellverzeichnis müssen vorhanden sein. Keine Downloads oder Installationen.
Pfade ausdrücklich angeben; die vorhandenen RifeShell-Skripte werden nicht aufgerufen
oder verändert. Beispiel vom Repository-Hauptverzeichnis:

```bash
python3 extensions/prototypes/rife/interpolate.py \
  --input /pfad/quelle.mov --start 0 --duration 4 --factor 8 \
  --output "$PWD/build/rife-phase1/mein-test-200fps.mov" \
  --rife-bin "$HOME/Rife/rife/rife-ncnn-vulkan" \
  --model "$HOME/Rife/rife/rife-v2.3" \
  --work-dir "$PWD/build/rife-phase1/mein-test-work"
```

`--start` und `--duration` sind Sekunden (Dezimalzahlen oder Brüche), auf
Quellframes ausgerichtet. Faktoren: 2, 4, 8, 16. Ausgabe und Arbeitsverzeichnis
müssen neu sein; ihr übergeordnetes Verzeichnis muss existieren.
Alle Zwischenbilder und Logs bleiben im Arbeitsverzeichnis, auch bei Fehlern.
Die vollständige Quelle wird zur Zeitstempelprüfung mit ffprobe gelesen.

Phase 1 unterstützt progressive CFR-SDR-Quellen mit Videoanfang bei PTS 0,
mindestens zwei ausgewählten Frames und gleichmäßigen Zeitstempeln. VFR,
unvollständige Ausschnitte und nicht ausgerichtete Schnittzeiten werden abgewiesen.
Keine Zusage für HDR, Interlacing, Alpha, Rotation oder vollständigen Metadatenerhalt.
RIFE arbeitet hier mit RGB8-PNG; ProRes HQ/YUV422P10 ist ein hochwertiges
Intra-Zwischenformat, stellt aber verlorene Farbtiefe nicht wieder her.
Video wird neu kodiert. Quellmetadaten werden nicht in die Ausgabe übernommen.

`--gpu 0` und feste Threads `2:2:2` verwenden die vorhandene Installation ohne
automatische Gerätesuche, Umschaltung oder Optimierung. Die Vulkan-Laufzeit kann
Gerät 0 als Softwaregerät anbieten; Logs prüfen. Modell ausdrücklich auswählen.
Andere lokale Modelle sind möglich, wurden in dieser Phase aber nicht geprüft.

## Zeit und letzter Frame

Je Verdopplung wird der gesamte Ausschnitt mit RIFE verarbeitet. Der vorhandene
[RIFE-Verzeichnisalgorithmus](https://github.com/nihui/rife-ncnn-vulkan/blob/master/src/main.cpp)
ordnet Ausgabesample `i` der Quellposition `i/2` zu und hält das Ende.
Der Prototyp prüft nach jedem Durchlauf exakt `2N` Dateien mit lückenloser Nummerierung,
setzt die ursprünglichen Quellbilder wieder exakt ein und hält das letzte
Quellbild ausdrücklich bis zum Ende seiner Anzeigedauer.

Für N=100 und F=8: 100 Originale, 99×7=693 Zwischenbilder,
7 zusätzliche Kopien des letzten Bildes = 800 Frames. Das letzte Original steht
ab 3,960 s, das letzte Ausgabesample bei 3,995 s; dessen Dauer endet bei 4,000 s.
Keine Bewegungsextrapolation am Rand, kein außerhalb des Ausschnitts liegendes Bild.
Optional `--end-context`: ein unmittelbar folgendes Quellbild wird nur als Kontext
verwendet. Die Ausgabe enthält weiterhin exakt N×F Samples innerhalb des gewählten
Bereichs; das Kontextbild selbst wird nicht ausgegeben. Die letzte Frameperiode
enthält dann RIFE-Zwischenbilder. Am tatsächlichen Dateiende bleibt die oben
beschriebene Haltestrategie erhalten. Der Phase-1B-Aufruf aktiviert diese Option.
FFmpeg setzt neue CFR-Zeitstempel bei `Quell-FPS × F`; kein `-shortest` und keine
Ausgabe-Frameratenkonvertierung. ffprobe prüft jeden Video-PTS, Zahl, Dauer,
nominelle Framerate, Keyframe-Markierungen und fehlende B-Frames vor Veröffentlichung.

## Ton

Standard `--audio copy`: alle vorhandenen Audiospuren des gewählten Ausschnitts
werden ohne Tempo-/Tonhöhenfilter und ohne Neukodierung in MOV übernommen.
Bei komprimiertem Audio liegen Schnittgrenzen auf Paketen: samplegenauer Anfang,
Ende und unveränderte Containerzeitstempel sind dann nicht garantiert.
Abweichungen über 50 ms werden abgewiesen; das ist eine Prüftoleranz, keine
Garantie samplegenauer Schnitte. Nicht in MOV unterstützte Codecs führen zu einem
klaren FFmpeg-Fehler, es gibt keinen stillen Audio-Fallback.

Für genaue Schnitte ausdrücklich `--audio pcm` wählen: FFmpeg dekodiert und trimmt
verlustfrei nach PCM24; die komprimierten Originalpakete bleiben dabei nicht erhalten.
Im geprüften viersekündigen PCM-Test ist schon `copy` sample- und bytegleich.
Stumme Quellen erzeugen keine künstliche Tonspur. Es gibt keine Audio-Verlangsamung
im Interpolator.

## Reproduzierbarer technischer Nachweis

Synthetisches Testmaterial ausdrücklich erzeugen (keine Behauptung über echte Clips):

```bash
mkdir -p build/rife-phase1
ffmpeg -v error -n \
  -f lavfi -i 'testsrc2=size=320x180:rate=25:duration=4' \
  -f lavfi -i 'sine=frequency=1000:sample_rate=48000:duration=4' \
  -c:v prores_ks -profile:v 3 -pix_fmt yuv422p10le -c:a pcm_s16le \
  build/rife-phase1/diagnostic-source.mov
```

Mit obigem Interpolatoraufruf daraus die 200-fps-Datei erzeugen. Für den Exporttest
zusätzlich NumPy und eine separat entpackte Shotcut-26.9.27-AppImage verwenden:

```bash
python3 extensions/prototypes/rife/verify_mlt.py \
  --input build/rife-phase1/diagnostic-200fps.mov \
  --bundle build/rife-phase1/squashfs-root/usr/bin \
  --work-dir build/rife-phase1/mlt-neuer-lauf
```

Der Verifier ist gezielt für diesen 320×180-/4-s-/200-fps-/1-kHz-Prüfclip geschrieben,
kein allgemeiner Qualitätsbewerter. Er erzeugt MLT-Projekte und echte verlustfreie
Exporte, prüft Framehashes gegen die 200-fps-Referenz, Samplezahl, Signal und Tonhöhe.
Ein bestehender Exportbaum wird nicht überschrieben. Isolierte Anwendungsdaten
liegen unter dem gewählten Prüfbaum. Es wird kein Shotcut-Code verändert.
