# RIFE Phase 3: begrenzte Quellanalyse statt Stillstand bei 3 Prozent

Copyright (C) 2026 NanoTank.

## Ursache und gezielte Änderung

`interpolate.py` rief für die Quelle `probe(input, True)` auf: sämtliche Frames
wurden decodiert und als JSON gelesen. Auch der vermeintliche Metadatenmodus von
`probe()` verwendete bisher `-count_frames` und durchlief damit die gesamte Datei.
Die anschließende PNG-Extraktion las zusätzlich vom Dateianfang bis zum gewünschten
Frameindex. Bei langen MKVs war schon die Voranalyse entsprechend teuer.

Jetzt werden zunächst ausschließlich Stream-/Container-Metadaten gelesen. Die
wirkliche Zeitstempelprüfung verwendet `ffprobe -read_intervals` und nur den ersten
Videostream: gewählter Bereich, nächstes Kontextbild und kleiner Grenzprüfvorlauf.
Der Decoder benötigt außerdem den Vorlauf ab dem vorhergehenden Keyframe; dessen
erstes zurückgegebenes Bild wird ausdrücklich nicht als Schnittanfang behandelt.
Bei verzögerten B-Frames kann der Decoder vor Ausgabe des letzten benötigten
Bilds ein späteres Referenzpaket benötigen. Falls noch Bilder fehlen, wächst nur
dieser lokale Prüfrand stufenweise von2 bis maximal32 Frameperioden; weder ein
fehlendes Kontextbild noch ein Quellende führt zu einer Ganzdatei-Frameanalyse.
Geprüft wird das PTS-Raster des eigentlichen Ausschnitts plus eines Kontextbilds.
Die Extraktion sucht ebenfalls direkt vor den gewählten Bereich und hat sowohl
eine Eingabe-Zeitgrenze als auch eine Ausgabe-Framegrenze. Die vollständige Prüfung
der erzeugten kurzen MOV-Datei bleibt erhalten. Zwei explizite Prototyp-Audits
fordern ihre Framezählung weiterhin ausdrücklich an; Metadaten allein zählen nicht.

Die Auswahl richtet sich nach absoluten Präsentationszeitstempeln. Eingabe-Seeks
berücksichtigen den Containerbeginn, während der gewählte Quellbereich relativ zum
ersten Videobild gerechnet wird. Das vermeidet Verschiebungen durch z.B. negative
AAC-Anfangszeitstempel oder einen positiven MKV-Zeitstempelbeginn. PNG-Extraktion
behält zunächst die absoluten PTS (`-copyts`), prüft die tatsächlich decodierten
PTS gegen die begrenzte Voranalyse und setzt erst dann die PNG-Sequenz auf null.

MKV-Zeitstempel mit Millisekundenauflösung werden mit höchstens einem Container-
Tick Toleranz geprüft. Ein normal gerundetes 29,97-fps-Bild wird dadurch weder als
VFR fehlinterpretiert noch durch einen knapp zu späten Seek übersprungen.
Abweichende VFR-/Lücken-/Doppelzeitstempel im benötigten Bereich werden abgewiesen;
es gibt keine automatische VFR-zu-CFR-Umrechnung. Die bisherige CFR-Einschränkung
bleibt bestehen, ohne den unbenutzten Rest der Datei frameweise zu untersuchen.

Der bestehende GUI-Worker meldet getrennte Phasen für Metadaten, Zeitstempel und
Extraktion, bei länger dauernden Phasen auch die verstrichenen Sekunden. Die
abbruchfähigen Prozessgruppen bleiben bestehen. Der vorhandene SHA256-Quellhash
für Cacheidentität und abschließende Dateiintegrität liest weiterhin die gesamten
Dateibytes, **ohne Video-Decodierung**. Diese bewusst beibehaltene Integritätsprüfung
ist von der lokalen Frameanalyse zu unterscheiden; sie zeigt nun gelesene/gesamte
MiB an und kann abgebrochen werden. Es wird daher keine konstante Gesamtlaufzeit
unabhängig von Dateigröße behauptet. Fehlende Indizes oder extrem lange GOPs können
zusätzlichen technisch notwendigen Decoder-/Demux-Vorlauf erfordern.

Keine Änderungen an SpeedRamp-Kurve, Timeline, Audio-Modi, GPU-Einstellungen,
SpeedZoom, Fließtext oder produktiver Installation. Gespeicherte Ergebnisse bleiben
unverändert. Wegen des bestehenden Implementierungs-Hashes erhalten neu berechnete
Cache-Ergebnisse nach diesem CLI-Fix neue Namen; alte Dateien werden nicht gelöscht
oder überschrieben und bleiben in bestehenden Projekten verwendbar.

## Tatsächlich ausgeführter gezielter Test

Aufruf: `python3 extensions/tests/rife_range.py`.
Bericht: `test-work/reports/09cb8d19ea06499d91cf5e9cbca420e9/`.

Eigene synthetische 96×64-MKVs mit H.264, B-Frames, GOP250 und AAC; keine persönlichen
Videodateien benutzt oder verändert. Gemessen wurden Header-/Zeitstempelanalyse,
ausdrücklich nicht Hashing, PNG-Extraktion oder RIFE-Laufzeit:

| Quelle / Ausschnitt | Analysezeit | ausgegebene Frame-Datensätze einschließlich Keyframe-Vorlauf |
|---|---:|---:|
| 120s, Start796/25, Dauer4s | 0,060s | 148 |
| 3600s, Start796/25, Dauer4s | 0,063s | 148 |
| 3600s, Start89796/25, Dauer4s | 0,064s | 148 |

Die Zahl der analysierten Datensätze wächst hier nicht mit Dateidauer oder
Schnittposition. Die ausgeschnittenen PNGs wurden gegen unabhängige sequenzielle
Frameindex-Extraktion verglichen: alle101 Bilder einschließlich Kontext identisch,
auch bei nicht auf Keyframes liegenden In-Punkten. Zusätzlich geprüft:

- Quellende: exakt100 Bilder, kein erfundener Folgeframe; zu großer Bereich abgewiesen.
- Stark verzögerte H.264-Bilder (`-bf 16`):101 PNGs identisch zum Frameindex-Orakel;
  lokale Nachlese benötigte3 Versuche, Prüfrand8 Frames und0,130s. Die Eingabe-
  Zeitgrenze der PNG-Extraktion berücksichtigt denselben Decoder-Puffer.
- MKV29,97fps mit Millisekundenraster: alle121 ausgewählten Bilder/Kontextbilder
  identisch zur unabhängigen Frameindex-Extraktion.
- MKV mit +5s Zeitstempelbeginn: korrekte absolute In-/Out-Grenzen.
- Tatsächliche lokale PTS-Lücke trotz nomineller25fps: vor RIFE abgewiesen.
- Echter8×-RIFE-Durchlauf aus der einstündigen MKV mit den gemeldeten Parametern
  `--start 796/25 --duration 4 --factor 8`: 100 →800 Frames, 200fps, exakt4,000s
  Video, Originalaudio kopiert (4,000s, identische Audiopaket-Payloads).
- Kontrolliert verzögerter Analyse-Subprozess: mehrere echte Worker-Heartbeats mit
  Analysephase/Zeitanzeige; SIGTERM-Abbruch in0,264s, keine laufenden Nachkommen,
  keine fertige Datei und kein übriggebliebenes `.nanotank-rife-*`-Verzeichnis.

Keine umfassenden Regressionstests anderer Erweiterungen durchgeführt. Erfolgreicher
Testlauf zentral aufgeräumt: 1077 Dateien, 117833728 belegte Bytes freigegeben;
kleine Berichte erhalten. Diagnostizierte Fehlversuche nach Dateiliste und
Archivierung ebenfalls ausschließlich über die zentrale Testverwaltung bereinigt.

## Isolierter GUI-Prüfstand für die manuelle Original-MKV-Prüfung

```bash
bash build/rife-range-fix-review/open-review.sh
```

Ein laufender alter Vorgang verwendet weiterhin seine bereits extrahierten alten
Skripte. Diesen im alten Dialog abbrechen und den neuen separaten Prüfstand starten.
Dort eine Testkopie des Projekts öffnen bzw. denselben Ausschnitt auswählen und
wie bisher **Berechnen** drücken. Keine zusätzlichen Kommandozeilenparameter nötig.
Das Ergebnisverzeichnis ist separat und weiterhin im Dialog frei wählbar.

Der neue Build enthält die aktualisierten eingebetteten Skripte (RCC-Neubau im
Buildlog `build/rife-range-fix-build.log`). Launcher-/Versionsprüfung erfolgreich:
Fork-Version26.10.25. Er verwendet eigene Anwendungsdaten und nur Lesereferenzen
auf die Laufzeitbibliotheken von `build/rife-phase3-review/bundle`; dieses gemeinsame
Test-Runtime-Verzeichnis deshalb behalten. Der bisherige Prüfstand und etwaige
laufende Benutzerprozesse wurden nicht überschrieben oder beendet.

Die konkrete persönliche lange MKV wurde nicht getestet, da ihr Pfad nicht vorliegt.
Die manuelle Prüfung damit bleibt offen. Kein Push, Merge oder Release.
