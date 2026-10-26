# RIFE Phase 3: Projekt- und Quellframerate (26.10.2026)

Copyright (C) 2026 NanoTank.

## Ursache und kleinste Korrektur

Die GUI übergibt rationale Sekunden aus dem Projektprofil korrekt. Die CLI
forderte dagegen ganzzahlige Werte für `start * source_fps` und
`duration * source_fps`. Bei 25-fps-Projekt, Start31,560s, Dauer3,160s und
30000/1001-fps-Quelle sind beide Werte nicht ganzzahlig. Die Fehlermeldung
entstand vor RIFE, obwohl der Timeline-Schnitt gültig war. Die Prüfung bleibt
inhaltlich erhalten: tatsächliche Quellzeitstempel werden weiterhin lokal auf
CFR, Lücken, Auflösung und verfügbare Frames geprüft.

`interpolate.py` deckt den gewählten Zeitraum jetzt mit Originalframes ab dem
linken Quellnachbarn bis zum rechten Kontextbild ab. RIFE interpoliert diese
Originalfolge unverändert durch konstante Verdopplung. Nur bei nicht auf dem
Quellraster liegenden Grenzen wird die dichte RIFE-Folge um den Schnittversatz
verschoben und gleichmäßig neu abgetastet. `M = ceil(Dauer * Quell-fps * Faktor)`
Ausgabebilder bei `M / Dauer` fps ergeben exakt die gewählte Dauer. Es wird weder
die ganze Quelle normalisiert noch vor RIFE auf das Projektraster reduziert.
Alle Originalanker sind RIFE-Eingaben; beim abschließenden Abtasten auf das
verschobene Raster sind nicht sämtliche Anker zwingend pixelgenau enthalten.
Die zeitliche Abtastgenauigkeit liegt im dichten RIFE-Raster, zusätzlich zur
geprüften Container-Ticktoleranz. Keine Behauptung mathematisch kontinuierlicher
Bewegungsrekonstruktion zwischen diesen Bildern.

Bei solchen Schnitten verwendet der GUI-Worker automatisch verlustfreies,
exakt geschnittenes PCM statt nur paketgenauem Audiocopy. Die dekodierten Samples
werden gegen eine unabhängig erzeugte Referenz desselben Quellschnitts geprüft.
Quellframe-genaue CFR-Schnitte behalten den bisherigen Bild-/Audiocopy-Pfad.
Der bestehende native Speed-Forward-Link erzeugt anschließend die Rampe im
Projektprofil; Rampenplan, Oberfläche und Undo-Implementierung sind unverändert.
Implementierungshash und Audiostrategie unterscheiden neue Cacheeinträge;
bestehende Ergebnisse werden weder überschrieben noch gelöscht.

## Begrenzte Vorbereitung und Grenzen

Die bereits vorhandene Korrektur aus [RIFE-RANGE-ANALYSIS-FIX.md](RIFE-RANGE-ANALYSIS-FIX.md)
bleibt erhalten: Stream-/Formatmetadaten ohne Framezählung, lokale
`-read_intervals`-PTS-Probe, direktes begrenztes Seeking und PNG-Extraktion mit
Zeit- und Framegrenze. Der linke Kontextframe wird nun zusätzlich benötigt.
Die Original-MKV benötigte für31,560–34,720s nur142 Frame-Datensätze mit
Keyframe-/Decoder-Vorlauf, einen Probeversuch und gemessen0,308s Analysezeit.
Kein vollständiges `-show_frames` oder `-count_frames` auf der Quelle.

Der vorhandene SHA256-Cache-/Integritätsschutz liest weiterhin die ganzen
Dateibytes, ohne Frameanalyse/Decodierung. Diese Phasen zeigen MiB-Fortschritt
und sind abbrechbar. Eine konstante gesamte Vorbereitungszeit unabhängig von
Dateigröße wird deshalb ausdrücklich nicht behauptet. Fehlende Indizes oder
sehr lange GOPs können technisch notwendigen zusätzlichen Vorlauf verursachen.

Echte VFR-/PTS-Lücken im benötigten Bereich werden weiterhin vor RIFE abgewiesen;
keine stillschweigende VFR-Umrechnung. MKV-Tickrundungen einer CFR-Quelle werden
berücksichtigt. Die Bildfolge verwendet das lokal verifizierte nominale CFR-Raster.
HDR-/10-Bit-Erhalt und subjektive Artefaktfreiheit sind keine neuen Zusagen.
Die vorhandene Laufzeitgrenze für progressive FFV1-Flags und deren verlustfreie
Korrektur im Testexportpfad bleibt bestehen; keine MLT-Binary wurde geändert.

## Tatsächlich ausgeführte Tests

Echte lange Original-MKV `👔 Men's Suit Fitting & Barbershop (3 HOUR COMPILATION).mkv`,
1920×1080,30000/1001fps, Zeitbasis1/1000s. Keine Änderung der Quelldatei;
Quellhash vor/nach Verarbeitung gleich. Echte isolierte Shotcut-Anwendung über
Qt-Menü-/Mausevents und Dialog, unter `QT_QPA_PLATFORM=offscreen` mit Software-QML,
RIFE auf NVIDIA-GPU. Kein Ersatz des Dialogs durch einen reinen CLI-Test.

- Projekt25fps, In789/25, Länge79/25, Faktor8, Phasen20/25.
- 96 Originalframes plus rechter Kontext; Quellrasterbeginn31,531500s,
  Schnittversatz28,5ms. Ergebnis758 Frames bei18950/79fps, exakt3,160000s;
  PCM-Ton ebenfalls3,160000s, Referenzsamples identisch.
- Automatische native Rampe:475 Projektframes/19s, vier editierbare Keyframes,
  1× an beiden Enden,0,125× im langsamen Teil. Ein Undo-Schritt, Undo/Redo
  beider Pitchvarianten, unveränderte andere Spur und Cachewiederverwendung geprüft.
- Beide echten MLT-Exporte:475 progressive Frames bei25fps; je912000 Samples
  pro Kanal/48kHz. Audio-PTS maximaler gemessener Fehler0s; Pitch-Audio verschieden,
  vollständige Videofolgen bytegleich in dekodierten Framehashes.
- 13 unabhängige native Bildreferenzen stimmen exakt, einschließlich Anfang und
  Ende und zusätzlicher RIFE-Bilder. Integrierte Quellzeit3,1625s deckt3,16s ab;
  letzte Frameposition3,1225s, dessen1×-Frameintervall reicht bis zum Schnittende.
  Keine benachbarten identischen Exportbilder gefunden.
- Separat gespeichertes Reviewprojekt in derselben isolierten Shotcut-Anwendung
  wieder geöffnet und abgespielt: Producerposition nach2,5s bei94 statt0 Frames.
  Das ist ein funktionaler Wiedergabenachweis, keine Echtzeit-/Sicht-/Hörabnahme.
- Fortschritt/Eventloop aktiv; vorhandene kurze GUI-Fehler-, Abbruch-,
  Kollisions-/Sperr-/Zieländerungsprüfungen ebenfalls bestanden.

Gezielte kleine Frameratenprüfung `python3 extensions/tests/rife_framerate.py`:
sechs CFR-Quellen, jeweils echter8×-Worker, versetzter25-fps-Schnitt,
exakte3,16s Video, Audiovergleich und begrenzte Analyse bestanden:

| Quell-fps | Ausgabebilder | Ausgabe-fps | Audio |
|---|---:|---|---|
|25|632|200|Paketkopie|
|30000/1001|758|18950/79|PCM|
|30|759|18975/79|PCM|
|50|1264|400|Paketkopie|
|60000/1001|1516|37900/79|PCM|
|60|1517|37925/79|PCM|

Zusätzlich echte25-fps-`Test.mp4` in der isolierten GUI:5,000–8,160s,
8×,632 Frames/200fps/3,16s, unveränderte Audiopakete; automatische475-Frame-Rampe,
Pitchwechsel, Cache und Undo/Redo bestanden. Dieser kurze Regressionslauf hat
keine erneuten Exportaudits ausgeführt. AAC-Paketdauer3,171s entspricht dem
bisherigen unveränderten Copy-Verhalten, nicht samplegenauem PCM.

Kontrolliert blockierte lokale PTS-Probe: mehrere Vorbereitungs-Heartbeats,
Abbruch nach0,214s, keine Ergebnisdatei oder temporäre Workerablage.
Python-Syntaxprüfung, SDK-Build und `git diff --check` bestanden.
Keine gesamte frühere Testmatrix und keine SpeedZoom-/ScrollText-Tests wiederholt.
Ein erster Software-Vulkan-Test innerhalb der Sandbox wurde abgebrochen;
sein Diagnosebestand bleibt als fehlgeschlagener Lauf geschützt.

Zentrale Berichte unter `test-work/reports/`:

- Original-GUI/Exporte: `537213cac2994ae9878f5495937e54be`
- Unabhängige Bildreferenzen: `e8ab48f080cb4d6f9a7120b825c7fa61`
- Wiedergabe: `3c0ca1eb5aa94136b386c9ab7f95aa2b`
- Sechs Quellframeraten: `da50e89144904d56a9f09fd83b0c063d`
- Original-Analyse/Abbruch: `8c3930b712244afe9f67336c57c5437e`
- Echte25-fps-GUI-Regression: `262ec4bf88624cfd867b1f2840bfff18`

Erfolgreiche automatische Tests rufen `Workspace.success()` auf und wurden
zentral bereinigt. Original-GUI-Lauf ausdrücklich mit `--keep-for-review`,
Registryzustand `review`: Dateien bleiben bis zur ausdrücklichen Abnahme erhalten.

## Manuelle Abnahme

```bash
bash build/rife-framerate-review/open-review.sh
```

Öffnet standardmäßig das fertige Original-MKV-Projekt:
`test-work/rife/gui-g4l6a8do/project.mlt`. Beide fertigen Rampenexporte heißen
im selben Verzeichnis `ramp-pitch0.mkv` und `ramp-pitch1.mkv`.
Zum erneuten Berechnen den Launcher mit
`test-work/rife/gui-g4l6a8do/input.mlt` als Argument starten; dort ist der
Originalausschnitt ausgewählt. Die Anwendung hat eigene Anwendungsdaten;
Laufzeitbibliotheken werden aus `build/rife-phase3-review/bundle` nur gelesen.
Dieses gemeinsame Runtime-Verzeichnis und den manuellen Testlauf behalten.

NanoTank hat die aktuelle Phase 3 am 26.10.2026 mit echtem Videomaterial manuell
geprüft und für den getesteten Workflow freigegeben. Bestätigt sind funktionierende
RIFE-Interpolation, sauberes Abbremsen und Beschleunigen, Tonhöhenkorrektur sowie
automatische SpeedRamp und Clipverlängerung. Die oben genannten automatisierten
Prüfungen bleiben von dieser Benutzerabnahme getrennt; bekannte Einschränkungen
bleiben unverändert. Lokale Reviewdateien bleiben erhalten.
Produktive Installation/Einstellungen und persönliche Medien unverändert.
Implementierung einschließlich abgeschlossener Cleanup-Verwaltung mit `086b662`
auf `feature/rife-interpolator` committet und zu origin gepusht. Abschließend wird
nur die konkrete Benutzerabnahme dokumentiert. Kein Merge, Release oder Force-Push.
Keine weiteren Funktionsänderungen; SpeedZoom und Fließtext bleiben unverändert.
