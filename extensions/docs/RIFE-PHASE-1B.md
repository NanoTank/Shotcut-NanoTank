# RIFE Phase 1B – Aufruf für echtes Material

Copyright (C) 2026 NanoTank. Stand: 25.10.2026.

Auf `feature/rife-interpolator` ist ein gemeinsamer CLI-Aufruf für Dateiauswahl,
viersekündigen Ausschnitt, echte 8×-RIFE-Verarbeitung und MLT-Rampenexport vorbereitet.
Der nachfolgende [Test mit der ausdrücklich ausgewählten Test.mp4](RIFE-PHASE-1B-REAL.md)
ist technisch bestanden. Eine manuelle Sicht-/Hörabnahme bleibt offen.
Die unten dokumentierten synthetischen Prüfungen betreffen die vorherige Vorbereitung.

## Eigenen Clip verwenden

Vom Repository-Hauptverzeichnis aus:

```bash
python3 extensions/prototypes/rife/review.py \
  --input "/pfad/zum/eigenen Clip.mp4" \
  --start 12.4 \
  --work-dir "$PWD/build/rife-phase1b-mein-clip"
```

`--input` wählt eine lokale Datei, `--start` die Startzeit in Sekunden. Eine beliebige
Startzeit wird auf den nächsten 25-fps-Frame gerundet und die tatsächliche Auswahl
angezeigt und protokolliert. Die Dauer ist vier Sekunden. Beispiel 12,4 s benötigt
Material bis 16,4 s, für Endkontext idealerweise noch ein folgendes Bild.
Der Ausgabebaum muss neu sein; keine vorhandenen Prüfdateien werden überschrieben.
Optional `--ramp-start` und `--ramp-end` wählen Ausgabezeitpunkte relativ zum
Testauszug. Beispiel: `--start 5 --ramp-start 1 --ramp-end 3.5` für die gewünschten
Zeitachsenpositionen 6 bis 8,5 Sekunden; das Ende wird auf 8,52 s ausgerichtet.

Der Aufruf verwendet standardmäßig die bestehende Installation unter
`$HOME/Rife/rife/`, Modell `rife-v2.3`, und die bereits separat entpackte
Shotcut-26.9.27-Laufzeit unter `build/rife-phase1/squashfs-root/usr/bin`.
Bei anderer Ablage ausdrücklich `--rife-bin`, `--model`, `--bundle` angeben.
Fehlende Dateien oder falsche Shotcut-Version führen zum Abbruch mit Erklärung.
Keine Installation, Downloads, Änderungen an RifeShell oder automatisches GPU-Tuning.

Erforderlich sind 25-fps-CFR-Material und eine Originaltonspur. Kein stilles
Umrechnen von 30/50/60 fps oder VFR. Die Phase-1-Grenzen für SDR/RGB8, PTS-Anfang,
Schnittausrichtung und Metadaten gelten weiter. Der bestehende Interpolator prüft
die tatsächlichen Zeitstempel und die vollständige Verfügbarkeit des Ausschnitts.

## Was der Aufruf erzeugt und prüft

- `interpolated-200fps.mov`: 800 Bilder / vier Sekunden, all-intra ProRes HQ;
  Originalton aller Quell-Audiospuren per Streamcopy, keine Tonhöhen-/Tempoänderung.
- `original-audio.mov`: unverändert kopierter identischer Quellausschnitt als
  Vergleich. Pro Audiospur müssen sämtliche Audio-Paket-Hashes mit denen der
  Zwischendatei übereinstimmen. Das prüft die kodierten Nutzdaten, nicht bloß Codecnamen.
- `normal.mkv`: echter 25-fps-/4-s-MLT-Vergleichsexport ohne Zeitfilter.
- `ramp-pitch0.mkv` / `ramp-pitch1.mkv`: echte 25-fps-/4-s-MLT-Exporte mit
  `Speed: Forward Only`, jeweils ohne/mit Tonhöhenkorrektur, samt `.mlt`-Projekten.
- `review.json`, `exports.json`, vollständige ffprobe-Daten und Prozesslogs:
  Video-PTS, Framezahl und Dauer, Audio-Paketerhalt, Audio-Samplezahl und
  gleiche Videoausgabe bei beiden Pitch-Einstellungen. Ein fehlgeschlagener Lauf
  wird nicht als bestanden ausgegeben; Zwischenstände bleiben zur Diagnose erhalten.

Die Rampen-Keyframes sind `0=1;25=0.125;74=0.125;99=1`. MLT selbst integriert
diese Geschwindigkeit. Der viersekündige Rampenexport verwendet den vorderen
Teil der viersekündigen Quelle, nicht alle 800 Bilder. Die Vergleichsdatei ohne
Zeitfilter umfasst die gesamten vier Quellsekunden. Es wird keine eigene
Speed-Ramping-Berechnung in Shotcut eingeführt. Der synthetische Phase-1-Verifier
bleibt separat und wird nicht auf reales Material mit einer falschen 1-kHz-Annahme angewandt.

Der normale MLT-Export verwendet den von MLT ausgewählten Quell-Audiostream;
mehrere Originaltonspuren bleiben in der 200-fps-Zwischendatei erhalten, werden
im MLT-Test aber nicht als mehrere separate Ausgabespuren getestet. Exporte
verwenden PCM24/48 kHz. Sprache und Musik brauchen eine tatsächliche Hörprüfung;
ein allgemeiner Audioqualitätserfolg wird aus der Samplezahl nicht abgeleitet.

Komprimierte Audioschnitte sind paketgebunden. Die Originalpakete werden unverändert
kopiert; samplegenaue Schnittgrenzen sind dabei nicht garantiert. Die bestehende
50-ms-Dauertoleranz bleibt sichtbar. Bei nicht MOV-kompatiblen Codecs oder
abweichenden Audio-Paketen bricht der Lauf ab, statt heimlich neu zu kodieren.

## Erstes und letztes Bild

Der neue Aufruf aktiviert `--end-context` am bestehenden Interpolator. Falls ein
folgendes Quellbild vorhanden ist, werden 101 statt 100 Bilder verarbeitet und
nach der Interpolation exakt die ersten 800 Samples ausgegeben. Das Kontextbild
selbst (Zeitpunkt 4,000 s relativ zum Ausschnitt) erscheint nicht in der Ausgabe.
Die sieben Samples nach dem letzten ausgewählten Original bei 3,960 s sind echte
RIFE-Zwischenbilder bis 3,995 s. Keine pauschalen sieben Endkopien.

Fehlt das folgende Bild am tatsächlichen Dateiende, bleibt die bisherige saubere
Haltestrategie: letztes Original ab 3,960 s, sieben weitere Samples bis 3,995 s,
Ende weiterhin 4,000 s. Ohne ein weiteres Bild ist zusätzliche Bewegung nicht
belegt. Kein Kürzen der Laufzeit und keine extrapolierte Bewegung.
Die verwendete Strategie steht in `interpolation/report.json` als `end_context_used`.

Originalbilder einschließlich des ersten bleiben in den PNG-Sequenzen exakt
erhalten. Zusätzlich werden die mittleren RIFE-Zwischenbilder im ersten, mittleren
und letzten Bildpaar anhand dekodierter RGB-Hashes mit beiden Endpunkten verglichen.
Bei unbewegtem Material können Zwischenbilder gleich sein; der Zähler ist ein
Messwert, kein pauschales Bewegungsversprechen. ProRes selbst ist verlustbehaftet.

## Manuelle Sicht- und Hörprüfung

```bash
bash build/rife-phase1b-mein-clip/open-review.sh
```

Das Skript startet nur die entpackte Shotcut-Kopie mit isoliertem `--appdata`
und XDG-Verzeichnissen. Standardprojekt ist die Rampe mit Pitch-Korrektur.
Profil 25 fps beibehalten. Der vorhandene Regler zeigt wegen seiner zwei
Nachkommastellen eventuell 0,13 an; im vorbereiteten Projekt steht exakt 0,125.
Den Wert nicht durch erneute Eingabe von 0,13 ersetzen.

Vorschau und Exporte vergleichen: Bewegung und Verdeckungen, RIFE-Artefakte an
Konturen, erster Frame, letzte 40 ms, hörbare Übergänge und AV-Synchronität.
Für den Vergleich ohne Pitch-Korrektur:

```bash
bash build/rife-phase1b-mein-clip/open-review.sh \
  "$PWD/build/rife-phase1b-mein-clip/ramp-pitch0.mlt"
```

Eine tatsächliche GUI-/JobQueue-Abnahme und die subjektive Flüssigkeit werden erst
nach dieser Prüfung bestätigt. Die bekannte MLT-Rundung aus Phase 1 bleibt bestehen.

## Tatsächlich durchgeführte Prüfungen

Synthetischer Kontrolllauf unter `build/rife-phase1b-check/final/`, ausdrücklich
kein realer Clip: 5 s testsrc2, 64×36/25 fps, 700-Hz-Ton/PCM16. Gewünschter Start
0,51 s wurde auf 0,52 s ausgerichtet. Die vorhandene RIFE-Binary hat tatsächlich
drei Durchläufe erzeugt: 202/404/808 Bilder; die Ausgabe enthält genau 800.
Vulkan-Gerät 0 war llvmpipe; kein Hardware-GPU-Leistungsnachweis.

| Prüfung | Tatsächliches Ergebnis |
|---|---|
| Video-Zwischendatei | 200 fps, 800 Frames, 4,000000 s, all-intra, alle PTS geprüft |
| Originalbilder inklusive erstem/letztem ausgewählten | alle 100 PNG-Anker bytegleich |
| Stichproben echter Zwischenbilder | 3/3 Mittelpunkte unterscheiden sich von beiden Endpunkten |
| Ende mit Kontext | keine erzwungenen Endkopien; letztes Sample nur einmal im letzten Acht-Frame-Fenster |
| Originalton | sämtliche kopierten Audio-Paket-Nutzdaten gleich zur Referenz |
| Audiodauer nach Streamcopy | 4,003 s, gleiche Paketgrenze wie Referenzausschnitt, keine Neukodierung |
| MLT normal / Rampe ohne Pitch / Rampe mit Pitch | je 100 Frames, 25 fps, Video-PTS 0 bis 3,96 s |
| MLT-Audio | je 192000 Samples bei 48 kHz, vier Sekunden |
| Pitch-Einstellung | beide Rampenvideos bytegleich dekodiert; Hörqualität nicht bewertet |

Zusätzlich echter EOF-Fall: Start 4,92 s, Dauer 0,08 s, 8×, angeforderter Kontext
nicht verfügbar. Ausgabe 16 Frames/200 fps/0,08 s, letzter Frame acht Samples
gehalten; `end_context_used=false`. Nachweise unter `build/rife-phase1b-check/eof/`.
Python-Syntax und `git diff --check` bestanden. Hashvergleich mit dem Phase-1-
Manifest bestätigt, dass RifeShell und RIFE-Binary unverändert sind.

Erster Kontrolllauf unter `build/rife-phase1b-check/review/` korrekt fehlgeschlagen:
`-frames:v 800` am Muxer kürzte Audio auf 3,982 s und ließ Pakete weg. Die neue
Audio-Paketprüfung erkannte dies. Korrektur: exakt 800 Eingabebilder als Hardlinks
unter `interpolation/delivery/`, keine Muxer-Framebegrenzung. Vollständiger neuer
RIFE-/Audio-/MLT-Lauf danach bestanden; Fehlversuch bleibt erhalten.

Dieser Kontrolllauf war synthetisch; er ist kein Nachweis mit realen Medien.
Der anschließend ausgeführte reale Test ist [separat dokumentiert](RIFE-PHASE-1B-REAL.md).
Keine GUI, kein JobQueue-Export und keine tatsächliche laufende Sicht-/Hörprüfung.
Der ältere [Phase-1-Bericht](RIFE-PHASE-1.md) bleibt als damaliger Nachweis erhalten.
SpeedZoom, ScrollText und andere Erweiterungen werden nicht verändert.
Kein Push, Merge oder Release.
