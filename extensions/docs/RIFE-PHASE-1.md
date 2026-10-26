# NanoTank RIFE Interpolator – technischer Testbericht

Copyright (C) 2026 NanoTank. Stand: 25.10.2026.

**Ergebnis:** Der echte MLT-Export der unveränderten Shotcut-26.9.27-Laufzeit
verwendet bei 25-fps-Ausgabe und 0,125× die zusätzlichen RIFE-Bilder. Auch
1× → 0,125× → 1× funktioniert im Export mit dem vorhandenen Dienst
`timeremap`/`speed_map` aus „Speed: Forward Only“. Kein eigener Ramping-Algorithmus.
Eine kleine Rundungsgrenze bleibt: ein zusätzliches wiederholtes Bild im
32-Sekunden-Export. Keine perfekte Framefolge oder manuelle Sicht-/Hörabnahme behauptet.

## Stand und Umfang

Branch `feature/rife-interpolator`, Basis vorhandenes `origin/main` bei `8c5c252`.
Arbeitsbaum zu Beginn sauber auf `feature/scrolltext` bei `a88e394`; dieser Branch
bleibt erhalten. Lokales `main` bei `f67db69` blieb unverändert. Kein Fetch/Push,
Commit, Merge oder Release. Änderungen ausschließlich neuer Prototyp, Verifier
und Dokumentation. SpeedZoom, ScrollText und Übergänge unverändert.

Vorhandene lokale Binary `rife-ncnn-vulkan` wiederverwendet, Modell `rife-v2.3`,
Gerät 0, Threads 2:2:2. Die Sandbox bietet hierfür Vulkan-llvmpipe an; kein
GPU-Performance-Nachweis. Keine automatische Optimierung. Binary-SHA256:
`5c256556195216ddfca103073b0fd37e33e154c8aa40666775fcae8d6a6580b4`.
`RifeShell.sh` unverändert: dessen bisheriger Ablauf erzeugt Slow Motion,
atempo-Audio und AAC-Neukodierung und wird deshalb hier nicht als Wrapper benutzt.
Hashprüfung von Originalskript/Binary vor und nach den Tests bestanden.

Die vorhandene offizielle AppImage wurde nur nach
`build/rife-phase1/squashfs-root` entpackt. Ihre Binary meldet **Shotcut 26.9.27**;
MLT-Quellstand `0926a754fcb85b0a1a61a89c56e2a03ff3ea8270`, Version 7.41.
Die Datei `versions` trägt zusätzlich einen älteren beschreibenden Shotcut-Gitstand;
maßgeblich für die Versionsprüfung war `bin/shotcut --version`.
Produktive Installation und Einstellungen wurden nicht verändert.

Es wurde kein konkreter realer Quellclip mit Ausschnitt benannt. Daher ausschließlich
ausdrücklich synthetischer Diagnoseclip: 320×180, 25 fps, 4 s, bewegtes testsrc2,
1-kHz-Sinus/48 kHz/PCM16. Bildqualität bei realer Bewegung und Sprache/Musik offen.

## Erzeugte Datei und ffprobe

`build/rife-phase1/diagnostic-200fps.mov`, ProRes HQ, YUV422P10, all-intra.
RIFE-Pipeline nutzt RGB8, kein zusätzlicher HDR-/10-Bit-Erhalt zugesichert.

| Messgröße | Ergebnis |
|---|---|
| nominelle/durchschnittliche Framerate | 200/1 fps |
| Framezahl | 800 |
| Videodauer | 4,000000 s |
| Audiodauer | 4,000000 s |
| Video-PTS | 0 bis 3,995 s, Abstand 0,005 s |
| Keyframes / B-Frames | 800 / 0 |
| PCM-Vergleich Quelle/Ausgabe | 384000 Bytes, bytegleich |

Sieben unabhängige FFmpeg-Eingabeseeks auf Frames 0/1/99/100/397/792/799
liefern bytegleiche YUV422P10-Bilder wie kontinuierliches Dekodieren
(`build/rife-phase1/seek-check.json`).

100 Originalbilder + 693 RIFE-Zwischenbilder + 7 Endkopien.
Letztes Original wird acht Samples lang angezeigt. Kein erfundenes letztes
Bewegungsintervall. Ausgabe-SHA256:
`537bfd3c7e080d18125172670abb817029ddf13bba8fab44e269c38ae935b94f`.

## Echter MLT-Export

Finale Nachweise unter `build/rife-phase1/mlt-final/`, `results.json`, MLT-Projekte,
MKV/FFV1/PCM-Exporte und Prozesslogs. Bildvergleich gegen separaten 200-fps-Export
derselben Datei durch dieselbe Laufzeit; dadurch gleiche Farbraumkonversion.
`image_mode=nearest`, keine Bildmischung. Kurvenberechnung vollständig durch MLT.

| Export | Video / Audio | Bildnachweis | Tonhöhe |
|---|---|---|---|
| 200-fps-Referenz | 800 Frames / 4 s | 793 unterschiedliche Bilder | 1000 Hz |
| 25 fps, 0,125×, pitch=0 | 800 Frames / 32 s | 792 unterschiedliche Bilder | ca. 125 Hz (FFT-Bin 126) |
| 25 fps, 0,125×, pitch=1 | 800 Frames / 32 s | gleiche Bildfolge wie pitch=0 | 1000 Hz |
| 25 fps, Rampe, pitch=0 | 100 Frames / 4 s | alle 100 erwarteten Quellindizes exakt | ca. 370 → 125 → 370 Hz in Messfenstern |
| 25 fps, Rampe, pitch=1 | 100 Frames / 4 s | gleiche Bildfolge wie pitch=0 | ca. 988–1000 Hz |

Rampe: Keyframes `0=1;25=0.125;74=0.125;99=1`. Der viersekündige Rampentest
verwendet nur den vorderen Teil der Quelle; er ist kein vollständiger Durchlauf
aller vier Quellsekunden. Sein Plateau verwendet aufeinanderfolgende zusätzliche
200-fps-Bilder. Beide 32-s-Exporte enthalten genau 1536000 Audiosamples bei 48 kHz;
alle 4-s-Exporte 192000. Signal nicht stumm/ungültig. Keine hörende Qualitätsbewertung,
keine allgemeine Zusage über Sprach-/Musikartefakte oder punktgenaue AV-Synchronität.

MLT integriert bei konstant 0,125× die Quellzeit mit Double-Arithmetik und wählt
mittels floor den Quellframe. 210/800 Positionen stimmen exakt, die übrigen liegen
maximal einen 200-fps-Frame (5 ms) davor. Aus sieben notwendigen identischen
Endfolgebildern werden insgesamt acht gleiche Nachbarpaare: ein zusätzliches
Duplikat und ein ausgelassenes Bild. Das widerlegt einen perfekten Eins-zu-eins-
Durchlauf, bestätigt aber die Nutzung der Zwischenbilder deutlich. Kein MLT-Fix
im Rahmen dieses Auftrags.

Erster Versuch `mlt/`: ohne explizite Chain-`length` begrenzte MLT den Clip auf
4 s, Prüfung korrekt fehlgeschlagen. Korrektur nur im Testprojekt:
`length=800`, out=799. Folgelauf `mlt-length/` vollständig bestanden; finaler
Verifierlauf `mlt-final/` nutzt Matroska statt FFV1-in-MOV, um dessen Codec-Tag-Warnung
zu vermeiden. Keine Änderung an Shotcut oder dem Zeitfilter.

Zusatzprüfungen: Faktoren 2/4/16 auf zwei Frames, Start 0,04 s, Dauer 0,08 s:
4/8/32 Frames bei 50/100/400 fps; Video/PCM jeweils 0,08 s. Faktor 8 vollständig
auf 100 Frames geprüft. Sechs Ablehnungsprüfungen bestanden: nicht ausgerichteter
Start, negative Dauer, Quellende überschritten, Faktor 3, vorhandene Ausgabe,
vorhandener Arbeitsbaum. Python-Syntaxprüfung bestanden. Keine C++-Änderung,
kein neuer Shotcut-Build und keine Regressionstests der unveränderten Erweiterungen.

## Manueller Shotcut-Test

Die vorbereiteten Projekte vermeiden auch die UI-Präzisionsgrenze: Der vorhandene
Speed-Regler hat zwei Nachkommastellen und kann 0,125 als 0,13 anzeigen. Für diesen
Test die vorbereiteten exakten Properties verwenden, nicht erneut als 0,13 eingeben.

1. Im Repository ausführen:
   `bash build/rife-phase1/open-review.sh`.
   Dies startet ausschließlich die entpackte 26.9.27 mit eigenem `--appdata` und
   isolierten XDG-Verzeichnissen. Standardprojekt: `ramp-pitch1.mlt`.
2. Projektprofil kontrollieren: 320×180, 25 fps. Clip in der Timeline auswählen,
   „Speed: Forward Only“ und dessen Keyframes öffnen. Die Kurve geht von 1 auf
   exakt 0,125, hält dieses Tempo und steigt wieder auf 1.
3. Vorschau ansehen, im Plateau frameweise vorgehen; Bewegung soll dort zwischen
   den ursprünglichen 25-fps-Positionen weiterlaufen. Die dokumentierte einzelne
   Doppelung im konstanten Langtest und sieben Endkopien sind erwartete Grenzen.
4. Zum vollständigen Slow-Test starten:
   `bash build/rife-phase1/open-review.sh "$PWD/build/rife-phase1/mlt-final/slow-pitch0.mlt"`.
   Timeline-/Exportdauer 32 s, weiterhin 25 fps. Der Ton klingt achtfach tiefer.
5. Dasselbe mit `slow-pitch1.mlt`: Tonhöhe wieder ca. 1 kHz. Danach die beiden
   `ramp-pitch0.mlt`/`ramp-pitch1.mlt` vergleichen; besonders Rampenübergänge anhören.
6. Aus Shotcuts Export-Panel in eine neue Datei unter `build/rife-phase1/`
   exportieren, Export-FPS auf 25 belassen. Mit ffprobe Framezahl und Video-/
   Audiodauer prüfen: konstant 800/32 s, Rampentest 100/4 s. Vorhandene Dateien
   nicht überschreiben. Für Sicht-/Hörvergleich liegen die direkten MLT-Exporte
   bereits unter `mlt-final/`.

Noch offen: echte GUI-/JobQueue-Abnahme, reale Quelldatei, reale Audioinhalte und
visuell empfundene Flüssigkeit. Der technische MLT-Nachweis ist bestanden; eine
vollständig abgenommene Shotcut-Integration wird ausdrücklich nicht behauptet.

[Bedienung und Wiederholung](../prototypes/rife/README.md).
