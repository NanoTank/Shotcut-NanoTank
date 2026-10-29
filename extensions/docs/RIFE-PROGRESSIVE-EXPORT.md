# RIFE – progressive FFV1-Ausgabe und vollständiger Rampentest

Copyright (C) 2026 NanoTank. Stand: 25.10.2026.

Die externe Phase-1B-Prüfung hat Geschwindigkeitskurve, Bilder und beide Audio-Modi
technisch bestätigt und dabei falsche Interlaced-Flags gefunden. Diese Lücke der
bisherigen Prüfung ist reproduziert und im Prototyp-Exportpfad korrigiert.

## Ursache und begrenzte Korrektur

Die verwendete MLT-Laufzeit aus Shotcut 26.9.27 erzeugt in `timeremap` einen neuen
Ausgabeframe. Sie übernimmt dort `audio_frequency` und Bild-/Farbmetadaten, aber
nicht die Frame-Properties `progressive` und `top_field_first`. Der FFV1-Consumer
liest `progressive` als Integer; fehlend bedeutet 0 und setzt dadurch das
FFmpeg-Flag `AV_FRAME_FLAG_INTERLACED`. Das progressive Projektprofil steuert
zwar `consumer.progressive`, ersetzt diese fehlende Frame-Property aber nicht.

Lokale Prüfung des gepinnten Quellstands
`0926a754fcb85b0a1a61a89c56e2a03ff3ea8270`:
`src/modules/core/link_timeremap.c` (`link_get_frame`, Bildcallbacks),
`src/modules/avformat/consumer_avformat.c` (Interlace-Hints vor `avcodec_send_frame`),
`src/framework/mlt_consumer.c` (`consumer.progressive`).
[MLT-Consumer-Parameter](https://www.mltframework.org/plugins/ConsumerAvformat/).

Kontrollnachweis: normaler MLT-Export 0/100 interlaced, beide Rampenexporte
100/100 interlaced, auch mit ausdrücklich gesetzten Consumer-Parametern
`progressive=1 top_field_first=0`. Der Stream meldete keine explizite Field Order.
Es handelt sich um falsche Metadaten progressiver Bilder.

Der neue gemeinsame Helfer `extensions/prototypes/rife/ffv1.py` korrigiert die
Ausgabe nach dem tatsächlichen MLT-Export:

```text
ffmpeg -i MLT-ROHDATEI -map 0:v:0 -map 0:a? \
  -vf setfield=prog -field_order progressive \
  -c:v ffv1 -pix_fmt yuv422p -c:a copy NEUE-AUSGABE.mkv
```

Keine Deinterlace-Bildverarbeitung, keine Audio-Neukodierung. FFV1 wird verlustfrei
neu kodiert. Anschließend werden **sämtliche** dekodierten Framehashes vor/nach der
Korrektur und sämtliche Audio-Pakethashes verglichen. ffprobe prüft jeden Frame
auf `interlaced_frame=0`, `top_field_first=0` und den Stream auf
`field_order=progressive`. Ein Fehlschlag stoppt den Aufruf und bleibt dokumentiert.
Die Prüfung der finalen PTS, Frame-/Audio-Samplezahl bleibt ebenfalls aktiv.

Dieser Helfer wird von Realmedien-Exporter, synthetischem Verifier und unabhängigem
Bildoracle verwendet. Kein Patch an der installierten/gepinnten MLT-Binary, keine
Änderung am Speed-Ramping-Algorithmus oder an anderen Erweiterungen. Ein erneuter
direkter Export aus einer `.mlt`-Datei mit der unveränderten Laufzeit kann weiterhin
die falschen Flags erzeugen; die Korrektur ist ausdrücklich Teil unseres CLI-
Exportpfads. Kein allgemeiner Upstream-Fix oder GUI-Exportfix behauptet.

## Neue Dateien

Die alte RIFE-Zwischendatei wird unverändert wiederverwendet, keine erneute
Interpolation oder GPU-Optimierung nötig. Quelle bleibt der viersekündige
200-fps-Ausschnitt aus `Test.mp4`, Quellbereich 5–9 s.

| Prüfbaum | Rampenframezahl | Video/Audio | Field Order / Interlaced-Frames |
|---|---|---|---|
| `build/rife-progressive-short/` | 100 je Modus | 4,00 s | progressive / 0 von 100 |
| `build/rife-progressive-full/` | 134 je Modus | 5,36 s | progressive / 0 von 134 |

Jeweils `ramp-pitch0.mkv` ohne und `ramp-pitch1.mkv` mit Tonhöhenkorrektur.
`normal.mkv` ist der normale viersekündige Vergleich, ebenfalls explizit progressiv.
Die korrigierten kurzen Exporte sind **auch zu allen früheren dekodierten Bildern
und Audio-Paketen** aus `build/rife-phase1b-real/` identisch. Beleg:
`build/rife-progressive-short/previous-export-comparison.json`.

`*.mlt-raw.mkv` dienen nur der Diagnose und behalten die ursprüngliche falsche
Kennzeichnung. Für die Sicht-/Hörprüfung die Dateien ohne `.mlt-raw` verwenden.
Alte Prüfdateien bleiben erhalten und sind nicht mehr die empfohlene Ausgabe.

## Gesamte vier Quellsekunden

Die Kurve bleibt unverändert:
`0=1;25=1;50=0.125;63=0.125;88=1;99=1`.
Ab dem letzten Keyframe bleibt MLT bei 1×. Im viersekündigen Auszug beginnt die
Rampe lokal bei 1 s und endet bei 3,52 s, mit dem bisherigen Zeitachsenversatz
also 6–8,52 s. Danach läuft die Ausgabe nun weiter, bis das Quellende erreicht ist.

Die Kurve erzeugt rechnerisch 1,33 s zusätzliche Laufzeit: 4 + 1,33 = 5,33 s.
Bei 25 fps wird auf 134 Frames bzw. **5,36 s** aufgerundet. Der Unterschied von
30 ms folgt aus der endlichen Ausgabe-Frameperiode. Dies ist nur die Längenberechnung
des Testprojekts; das zeitliche Rendern und Audio-Stretching erledigt MLT.

Unabhängiges Bildoracle prüft einschließlich des letzten Ausgabeframes:
Frame 133 trifft exakt den nativen 200-fps-Quellframe 798 bei 3,990 s. Sein
Quellzeitintervall reicht bis 4,030 s und umfasst damit das Ende bei 4,000 s.
Die letzte Frameperiode berührt die MLT-EOF-Behandlung; kein samplegenauer
Audio-Endschnitt oder zusätzliche 30 ms Stille behauptet. Die vollständige
zeitliche Abdeckung ist geprüft, nicht das Anzeigen aller 800 Bilder bei 25 fps.
Die erste Quellposition ist 0, die neun geprüften nativen Bildindizes treffen exakt.

Beide langen Exporte enthalten 257280 Audiosamples pro Kanal bei 48 kHz,
also 5,36 s. Beide Pitch-Einstellungen liefern dieselben dekodierten Videobilder.
`frame-oracle.json`, `full-audit.json`, `exports.json`, `*.progressive.json` und
`*-ffprobe.json` enthalten die vollständigen Nachweise im langen Prüfbaum.

## Bekanntes Doppelbild und weitere Prüfungen

Beide langen Varianten haben genau ein identisches benachbartes Bildpaar:
Frame 55 ist gleich Frame 54 (nullbasiert, Ausgabezeiten 2,20 bzw. 2,16 s).
Dies ist die bekannte Rundungsgrenze der MLT-Quellzeitintegration/floor-Auswahl.
Kein Entfernen, Einfügen oder Neuverteilen von Frames, keine aufwendige Korrektur.
Die progressive Metadatenkorrektur ändert dieses Verhalten nicht.

Der aktualisierte synthetische Verifier wurde vollständig ausgeführt:
200-fps-Referenz, 0,125× mit/ohne Pitch, Rampe mit/ohne Pitch bestanden;
alle 800/800/800/100/100 Frames sind nun progressiv gekennzeichnet und unverändert
zur jeweiligen MLT-Rohdatei. Die bisherigen Frame- und Tonhöhenprüfungen bestehen.
Nachweise: `build/rife-progressive-diagnostic/` und dessen `results.json`.
Python-Syntaxprüfung und `git diff --check` bestanden.

OpenCV ist in dieser Python-Umgebung nicht installiert; der zuvor extern
beobachtete OpenCV-Fehler wurde hier nicht separat reproduziert und kein
OpenCV-Erfolg behauptet. ffprobe und vollständige FFmpeg-Dekodierung mit Bildhash-
Vergleich sind durchgeführt. Neue laufende Sicht-/Hörprüfung bleibt NanoTank
vorbehalten. Die externe Bewertung der vorherigen Bild-/Audiofunktion wird nicht
als Abnahme der neu erzeugten Dateien ausgegeben.

## Aufruf und manuelle Prüfung

Ohne erneutes RIFE, neue Prüfverzeichnisse verwenden:

```bash
python3 extensions/prototypes/rife/export_existing.py \
  --input build/rife-phase1b-real/interpolated-200fps.mov \
  --work-dir build/rife-progressive-mein-test --full-source
```

Der normale `review.py`-Aufruf unterstützt ebenfalls `--full-source` und verwendet
jetzt immer die progressive FFV1-Ausgabe. Ohne dieses Flag bleibt der kurze
viersekündige Ausgabetest verfügbar.

```bash
bash build/rife-progressive-full/open-review.sh
```

Zum Abspielen der tatsächlich korrigierten Exportdateien direkt
`build/rife-progressive-full/ramp-pitch0.mkv` und `ramp-pitch1.mkv` öffnen.
Das Startskript öffnet das längere MLT-Projekt in der isolierten Shotcut-Kopie;
ein erneuter GUI-Export ist von der oben beschriebenen CLI-Korrektur zu unterscheiden.

Weiterhin `feature/rife-interpolator`, vorhandenen WIP und alle alten Prüfbäume
erhalten. Keine produktive Installation oder bestehenden Erweiterungen geändert.
Kein Commit, Push, Merge oder Release.
