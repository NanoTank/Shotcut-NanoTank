# RIFE Phase 1B – Test mit echtem Videomaterial

Copyright (C) 2026 NanoTank. Stand: 25.10.2026.

**Nachprüfung:** Falsche Interlaced-Kennzeichnung der damaligen FFV1-Rampenexporte
extern gefunden und reproduziert. [Korrigierte progressive Dateien und vollständiger
Rampentest](RIFE-PROGRESSIVE-EXPORT.md) ersetzen diese Dateien für die weitere Abnahme.
Die nachstehenden Ergebnisse bleiben der historische Phase-1B-Nachweis.

**Technischer Realmedien-Test bestanden.** Die aktualisierte, ausdrücklich gewählte
`Test.mp4` hat 1920×1080/25 fps und AAC-Stereoton/48 kHz. Ausgewählt sind die
Quellsekunden 5 bis 9; ein folgendes Quellbild bei 9,00 s dient als Endkontext.
Quelle unverändert, keine zusätzliche Frameratenkonvertierung vorgenommen.
SHA256 der verwendeten Quelle:
`07622d5b15f170a8535041f65f58561e0b1f26d3bfe60f7c18d424cf34a869e4`.
Vor und nach der Verarbeitung gleicher Hash.

## Dateien für NanoTanks Sicht- und Hörprüfung

Alle Dateien liegen unter `build/rife-phase1b-real/`:

- `interpolated-200fps.mov`: viersekündiger Quellausschnitt, tatsächlich mit RIFE
  auf 8× interpoliert, ProRes HQ/all-intra, unverändert kopierte AAC-Pakete.
- `normal.mkv`: vollständiger Ausschnitt bei normaler Geschwindigkeit, 25 fps.
- `ramp-pitch0.mkv`: echter MLT-Rampenexport ohne Tonhöhenkorrektur.
- `ramp-pitch1.mkv`: gleicher Export mit Tonhöhenkorrektur.
- Gleichnamige `.mlt`-Projekte und `open-review.sh` für die separat entpackte
  Shotcut-26.9.27-Kopie mit eigenen Anwendungsdaten.

Start vom Repository-Hauptverzeichnis:

```bash
bash build/rife-phase1b-real/open-review.sh
```

Vergleich ohne Pitch-Korrektur:

```bash
bash build/rife-phase1b-real/open-review.sh \
  "$PWD/build/rife-phase1b-real/ramp-pitch0.mlt"
```

Die gewünschten Zeitachsenpositionen 6 bis 8,5 Sekunden entsprechen im ab
Quellsekunde 5 beginnenden Testauszug den lokalen Ausgabezeiten 1 bis 3,5 Sekunden.
Bei 25 fps wird das Ende auf **3,52 s lokal / 8,52 s mit Zeitachsenversatz**
ausgerichtet; die Abweichung beträgt 20 ms. Lokale Keyframes:

`0=1;25=1;50=0.125;63=0.125;88=1;99=1`

Bis Frame 25 normale Geschwindigkeit, anschließend Abbremsen, Plateau 0,125×,
Rückkehr zu 1× an Frame 88. Es sind Ausgabezeitpunkte; durch die Verlangsamung
werden die späteren Quellbilder später erreicht. Die viersekündigen Rampenexporte
sind begrenzte technische Testausgaben und verbrauchen nur den vorderen Teil des
Ausschnitts (letztes Ausgabebild etwa Quellsekunde 7,625). Sie sind kein vollständiger
Export aller 13,72 Quellsekunden und keine längere Ausgabe aller vier Quellsekunden
nach der Zeitdehnung. Der 200-fps-Zwischenclip und `normal.mkv` enthalten dagegen
den gesamten gewählten Bereich 5–9 s.

## Tatsächlich geprüft

| Prüfung | Ergebnis |
|---|---|
| RIFE | vorhandene Binary, Modell rife-v2.3, feste Threads 2:2:2, Gerät 0 |
| tatsächliches Gerät | NVIDIA GeForce RTX 4070; außerhalb der Sandbox erreichbar |
| RIFE-Durchläufe | 101 Kontext-/Quellbilder → 202 → 404 → 808 Bilder |
| veröffentlichte Zwischendatei | genau 800 Frames, 200/1 fps, Video 4,000000 s |
| Video-PTS | sämtliche geprüft, 0 bis 3,995 s in 5-ms-Schritten |
| Originalbilder | alle 100 PNG-Anker einschließlich erstem/letztem exakt erhalten |
| Zwischenbild-Stichproben | 3/3 von beiden benachbarten Quellbildern verschieden |
| Clipende | Kontext aktiv, kein erzwungenes Halten; letztes Sample nur einmal im letzten Acht-Frame-Fenster |
| Originalton | sämtliche AAC-Paket-Nutzdaten identisch zum unverändert kopierten gleichen Quellausschnitt |
| Audiodauer der Zwischen-/Referenzdatei | 4,002 s, paketbedingt 2 ms länger als Video |
| normaler und beide Rampenexporte | je 100 Frames / 25 fps / 4 s, MLT aus Shotcut 26.9.27 |
| exportierter Ton | je 192000 Samples/Kanal, Stereo/48 kHz/PCM24, endlich und nicht stumm |
| Pitch an/aus | dekodierte Rampenvideos bytegleich |

`interpolated-200fps.mov` SHA256:
`634f351ceaf2deed1159dbb78ea6e727a0b2c2a04266a7f75d2b8acfc6111f2e`.
ProRes ist verlustbehaftet; die PNG-Ankergleichheit ist keine Behauptung einer
verlustfreien Video-Neukodierung. RIFE verarbeitet RGB8, kein zusätzlicher HDR-Erhalt.

Der nachgelagert ausgeführte unabhängige Bildtest `check_ramp.py` erzeugt einen
separaten MLT-Export ohne Zeitfilter bei nativen 200 fps mit gezielten Seeks.
Acht Rampenpositionen (0/25/50/56/62/75/88/99) werden anhand dekodierter Bildhashes
mit diesen Referenzbildern verglichen. Alle acht treffen die erwartete Quellposition
exakt; der Prüfer toleriert höchstens einen 200-fps-Frame. Zusätzliche Zwischenbilder sind dabei
direkt nachgewiesen. Kein bloßer Vergleich der nominellen Framerate.
`frame-oracle.json` enthält sämtliche erwarteten und tatsächlich getroffenen Indizes.
Die Rampenkurve wird weiterhin ausschließlich durch MLT `timeremap` verarbeitet;
die unabhängige Zeitintegration im Prüfer ist nur ein Testoracle.

Die wenigen Referenzseeks vermeiden einen weiteren vollständigen 800-Frame-HD-
Referenzexport. Keine GPU-Autowahl oder Parameter-/Modelloptimierung. Die Sandbox
versteckt die Hardware; außerhalb ihrer Gerätebeschränkung wird unverändert
das bereits fest vorgegebene RIFE-Gerät 0 verwendet. RifeShell/Binary-Hashprüfung
unverändert bestanden; keine produktive Shotcut-Installation oder Einstellungen geändert.

## Belege und Grenzen

Messwerte/Logs: `review.json`, `exports.json`, `frame-oracle.json`,
`audio-signal.json`, `boundary-seeks.json`, `interpolation/ffprobe.json`,
`*-ffprobe.json`, `interpolation/rife-x*.log` und Exportlogs im Prüfbaum.
Unabhängige Seeks auf die ersten zwei Samples, den letzten Originalanker und
das letzte Ausgabesample werden gegen kontinuierliches Dekodieren geprüft.
Quellen-/Artefakthashes werden im ignorierten Prüfbaum dokumentiert.

Zwei Einzelbilder tatsächlich angesehen: Quellbild 50 und interpoliertes Bild 397
(Augen-/Mundbewegung). Das ersetzt keine laufende Sichtprüfung. Kein Audio angehört,
keine Lip-Sync-Abnahme, keine GUI-/JobQueue-Prüfung. Im normalen Exportlog steht
eine AAC-Decoderwarnung zu verworfenen Samples; die geprüfte Ausgabe besitzt
korrekte Samplezahl und ein gültiges Signal. Samplezahl und Paketgleichheit allein
beweisen keine hörbare Qualität oder punktgenaue AV-Synchronität.

Die bekannte MLT-Rundungsgrenze aus Phase 1 bleibt bestehen; kein Zeitfilter-Fix.
Der UI-Regler kann 0,125 wegen zweier Nachkommastellen als 0,13 anzeigen;
die vorbereitete Projektproperty ist exakt 0,125. Nicht als 0,13 neu eingeben.
Flüssigkeit, Gesichtskonturen, RIFE-Artefakte, hörbare Pitch-Übergänge und
Synchronität bitte anhand der vorbereiteten Dateien manuell beurteilen.

## Wiederholung

```bash
python3 extensions/prototypes/rife/review.py \
  --input "$HOME/Videos/Test.mp4" --start 5 \
  --ramp-start 1 --ramp-end 3.5 \
  --work-dir "$PWD/build/rife-phase1b-real-neuer-lauf"
```

Neues Verzeichnis verwenden. Für den Zugriff auf die vorhandene GPU muss der
Prozess außerhalb der gerätebeschränkten Sandbox laufen; keine Parameteränderung
oder zusätzliche Softwareinstallation erforderlich. Der aktuelle Aufruf führt
auch das Bildoracle aus. Der dokumentierte erste reale Lauf führte diesen
zusätzlichen Prüfer anschließend separat aus.

Weiterhin `feature/rife-interpolator`, Phase-1-WIP erhalten. SpeedZoom, ScrollText
und andere Erweiterungen unverändert. Kein Commit, Push, Merge oder Release.
