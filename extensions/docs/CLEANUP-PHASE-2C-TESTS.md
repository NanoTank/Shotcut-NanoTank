# Phase 2C – isolierte Testversion und Abnahmebericht

Copyright (C) 2026 NanoTank.

## Gesicherter Stand und Start

Phase 2B vollständig lokal gesichert als
`26fb18a6582918d24bc87f26f806e34f61f18da7` auf
`feature/nanotank-cleanup`. Autor und Committer: NanoTank mit der öffentlichen
Projektadresse. Phase 2C wurde ausdrücklich manuell abgenommen und wird mit
diesem lokalen Abschlusscommit vollständig gesichert. Kein Push, Merge oder
Release; produktive Installation und Einstellungen unverändert.

Aus dem Repository starten:

```sh
python3 extensions/build/run-cleanup-review.py --phase2c
```

Der Launcher verifiziert die Prüfsumme und verwendet einen eigenen registrierten
Prüfstand mit getrennten deutschen Einstellungen, Appdaten und Caches. Das
Prüfprojekt enthält einen ausgewählten synthetischen Originalclip mit bewusstem
Trim. Analyse/Bereinigung untersuchen die vollständige Originaldatei; eine
spätere explizite Übernahme erhält den ursprünglichen Timeline-Trim.

Finale AppImage:
`out/cleanup-phase2c/Shotcut-NanoTank-26fb18a6-wip-a26cf4d8-x86_64.AppImage`

SHA256:
`a8810cc7a1cb9b7cea529dc7fa220e4130000b95a30a1ffa0906275cc42571aa`

Quellmanifest:
`a26cf4d87cd79df2d7dca693c99de94c352a055de3f3dd38433a1ffab38b899a`

MLT-Prüfer:
`c9032b24e2ae3e82957c492ae54f4fc28a1a2f7069acb75fbddf9044805e325d`

`APPIMAGE` und `REVIEW_WORK` in diesem Ausgabeordner markieren ausschließlich
diesen finalen Stand. Frühere Zwischenpakete sind keine Abnahmeversion.

## Tatsächlich durchgeführte Prüfungen

Alle folgenden Paketläufe verwenden die finale AppImage bzw. deren tatsächlich
extrahierte Skripte, Prüfer und Bibliotheken. GUI-Einstellungen und Daten sind
isoliert. Die nativen und internen Schutztests prüfen die unveränderten Module.

| Prüfung | Ergebnis / Beleg |
| --- | --- |
| Neuer einfacher Ablauf, 50→25 ohne Ton, Projekt 25 fps | Bestanden: Standardansicht, ein automatischer Reparaturbutton, erhaltener Expertenzugriff, tatsächlicher Ergebnisvergleich, keine automatische Übernahme, explizite Übernahme, Abbruchschutz, Trim, Undo/Redo, Speichern/Laden, native Bilder nach Wiederöffnung und Wiedergabe. `test-work/framerepair/gui-t6t4eyw7/frame-gui.json`; Archiv `624b6d938e9b4ba590262ff22f4e820c` |
| 50→25 mit PCM-Ton, Projekt 25 fps | Bestanden mit ausdrücklich experimenteller Übernahmebestätigung für nicht identische MLT-Toneinstiege nach Sprung. Nein und Ja geprüft. `test-work/framerepair/gui-3su6v2dt/frame-gui.json`; Archiv `6afd7743696c41c389cddb63a74c9305` |
| 60→30 H.264 ohne Ton, Projekt 30 fps | Bestanden ohne zusätzliche Seek-Tonwarnung. Übernahme/Abbruch/Undo/Redo/Wiederöffnung geprüft. `test-work/framerepair/gui-e4rvwgkg/frame-gui.json`; Archiv `6fb838e631df4492b96b99707fcf245f` |
| Unregelmäßige H.264/AAC-Wiederholungen | Bestanden: experimentelles Nein startet keine Verarbeitung; Ja erzeugt geprüfte separate Datei. Automatik ignoriert abweichenden manuellen Inspektorentwurf. Tatsächlicher Ergebnisvergleich, VFR-Sperre und Verwerfen geprüft. `test-work/framerepair/gui-td12arc2/frame-gui.json`; Archiv `5723ac2857cd4021a216cde22e2e5f10` |
| Fehlerfreie Bewegung | Keine automatische Bereinigung angeboten; Expertenbereich weiterhin erreichbar. `test-work/framerepair/gui-_txuthm4/frame-gui.json`; Archiv `42c29206d0bd4ecbaf9cbe5a7b368d5e` |
| Neue unabhängige Workflow-/Kompatibilitätsreihe | **14 Fälle bestanden.** `test-work/framerepair/phase2c-edpbhd4r/result.json`; Archiv `b8fd2a5ac9464b0484094be11f230c15` |
| Bisherige Phase-2B-Referenzreihe | **22 Fälle bestanden.** `test-work/framerepair/phase2b-4rcbqrmx/result.json`; Archiv `61427ec4ac824716893a3d9028014c76` |
| Bisherige Phase-2A-Referenzreihe | **21 Fälle bestanden.** `test-work/framerepair/phase2a-ki0w54a1/results.json`; Archiv `f9f650b9808e4116b9aa30f9ee9e4eb8` |
| Bisheriger vollständiger Frame-Inspektor | Einzelentscheidungen, Undo/Redo/Verwerfen, Bereich, Schwellenprüfung, Vorschau, experimentelles Nein, Abbruch und AAC-Reparatur bestanden. `test-work/framerepair/gui-oy7orktq/frame-gui.json`; Archiv `06629a4a571640968d95ee06c77111f9` |
| Bisheriger CFR-Qt-Ablauf | Analyse, Vorschau, Reparatur und Abbruch bestanden. `test-work/framerepair/gui-s83diw87/frame-gui.json`; Archiv `a727c48b4bf648b191e8b1e3aed4df5b` |
| AspectRepair und Diagnoseoberfläche | Acht Anamorphie/FPS-Fälle plus H.264/MP4-Widerspruch bestanden; Details/Kopieren, Undo/Redo, Speichern/Laden, Wiedergabe und Exporte. `test-work/cleanup-media/phase1-t0gr309u/`; Archiv `4f1199a1b49b44c9ab9665ba9519a5fd` |
| Vergleich gegen abgenommenen Phase-2B-Stand | Neun Rohdiagnosen identisch nach Normalisierung ausschließlich der Workspace-Pfade und Dateizeitpunkte; acht Exporte bild-/audiogleich. `test-work/framerepair/phase2c-validation-shpcenjo/result.json`; Archiv `22a7a372d88f44f7806009f298df49c2` |
| SpeedZoom/ScrollText/RIFE im gemeinsamen Qt-Projekt | Bestanden mit wiederverwendeten qualifizierten RIFE-Ergebnissen; kein neuer GPU-Inferenzlauf und kein erneuter gemeinsamer Volltexport. `test-work/integration/combined-_4i8luzv/combined.json`; Archiv `218bf51fec5d446e86cd56b33d566a4f` |
| Native Erweiterungsmodule | **11/11 CTest bestanden**, `build/cleanup-phase2c-ctest.log` |
| Interne Testartefakt-Cleanup-Schutztests | **14/14 bestanden**, `build/cleanup-phase2c-safety14.log`; Archiv `0ff32b765bb34768a7d1f0e776349847`. Ausdrücklich andere Funktion als Benutzer-Cleanup |
| Paketidentität | Installierte Shotcut-/Prüfer-Binaries bytegleich mit extrahiertem Paket, eingebettete Skripte bytegleich mit Quellen, Quellmanifest und AppImage-SHA stimmen. Validierungsarchiv oben; Paketarchiv `1820b30d50b7431188d1314f6a893356` |

Alle Archiv-IDs liegen unter `test-work/reports/<ID>/`. Die manuellen Prüfläufe
bleiben auch nach der erteilten Abnahme auftragsgemäß unverändert erhalten. Fehlversuche bleiben Diagnose
und zählen nicht als bestandene Prüfungen.

Die zusätzlichen 14 Fälle prüfen: profilabhängige CFR-Bildauswahl, tatsächlichen
Ergebnisvergleich und erneute Hash-/Mapping-Prüfung, native Containerzeit statt
idealer CFR-Zeit, VFR in 25/30/50-fps-Profilen, positionssynchrones VFR-Einzelbild,
lange NTSC-/AAC-Quelle, beschädigtes/veraltetes Ergebnis, identische Kontroll-
dateien, vollständigen 4K-Originalrastervergleich und Prozessabbruch. Der 4K-Fall
vergleicht 32 Frames bei 3840×2160 sowie unabhängige Seeks. Keine 8K-Prüfung und
kein pauschales Performanceversprechen.

Zusätzlich im Qt-Ablauf: Ein fehlgeschlagener neuer Versuch darf den vorherigen
Kandidaten nicht als neues Ergebnis zur Übernahme anbieten. Ein abgebrochener
Übernahmeauftrag darf auch durch eine verspätete Workerantwort keine
Projektmutation auslösen. Nach erneuter Prüfung ist bewusste Übernahme möglich.

## Erkenntnisse zur Kompatibilität

- Die VFR-Datei enthält verifizierte ursprüngliche PTS und unveränderten Ton,
  während MLT dennoch die nächste Bewegung auswählen kann. Im tatsächlichen
  25-fps-Paketlauf wurden die Projektpositionen **9, 18, 58 und 81** als
  abweichend erfasst. Vollständige Liste im Kompatibilitätsbericht.
- CFR-Freigabe ist ebenfalls profilgebunden: 60→30 passt im geprüften 30-fps-
  Raster; im 25-fps-Raster kann die gerundete MLT-Auswahl abweichen. Keine
  automatische Anpassung der Projekt-FPS und kein globaler Decoder-Patch.
- VFR bleibt im neuen Übernahmepfad **immer gesperrt**, auch bei einzelnen
  passenden Vergleichspositionen. Die Einschränkung ist untersucht, nicht
  global behoben. Manuelle Dateiausgabe und Öffnen bleiben erhalten.
- PCM-Dateisamples sind unverändert, aber MLT-Rückgaben nach Sprüngen können
  sich unterscheiden. Verglichen werden Daten und Format-/Sampleumfang;
  daraus folgt nicht automatisch ein hörbarer Synchronisationsfehler. Ein
  solcher CFR-Fall verlangt vor Übernahme weitere ausdrückliche Zustimmung.
- Der Ergebnisvergleich verwendet reale Paket-PTS. Im Zeitgrenztest liegt
  Originalbild 5 der NUT-Quelle bei `1/6 s`; Matroska-Ausgabebild 4 beginnt erst
  bei `167/1000 s`. Der korrekte noch gehaltene Ausgabeframe ist daher 3.
  Die ideale ältere CFR-Zuordnung hätte fälschlich schon Bild 4 gewählt.
  Die alten Reparatur-/Mapping-Verträge wurden nicht verändert.
- MLT-Bildprüfung erfolgt als kanonisches RGB im Originalraster, getrennt von
  den vollständigen nativen Dateihashes. Keine umfassende Freigabe beliebiger
  Farb-/Filterprofile oder anderer Projektraten. Mehrere Audiostreams,
  Proxy-/erzwungene FPS und experimentelle Inhaltsentnahmen erhalten keine
  normale Timeline-Freigabe.

## Manuelle Sichtabnahme

Standardansicht des tatsächlich geprüften Pakets:
`test-work/framerepair/gui-t6t4eyw7/cleanup-result.png`

Direkter Ergebnisvergleich:
`test-work/framerepair/gui-t6t4eyw7/cleanup-result-comparison.png`

Beispiele und Herkunft:
`test-work/framerepair/phase2c-gallery-toxjbysp/README.md`

1. Das vorbereitete Projekt öffnen und den Clip auswählen. **Clip analysieren**.
   Es soll die Empfehlung 50→25 erscheinen; Fachwerkzeuge bleiben verborgen.
2. **Video automatisch bereinigen**. Nach Datei-/Wiedergabeprüfung Ergebnis
   ansehen, ausdrücklich übernehmen oder verwerfen. Übernahme bleibt zunächst aus.
3. Nach Übernahme Trim, Undo/Redo, Speichern/Laden und Wiedergabe kontrollieren.
4. **Erweiterte Einstellungen** öffnen: vollständiger Inspektor und manuelle
   Optionen müssen weiterhin verfügbar sein.
5. Optional Original mit PCM-Ton aus
   `test-work/framerepair/acceptance-gallery-8_vnj__x/02_50_zu_25/01_original.mkv`
   prüfen; gegebenenfalls zusätzliche experimentelle Übernahmebestätigung beachten.
6. Unregelmäßiges AAC-Beispiel aus
   `test-work/framerepair/gallery2b-3d159d0h/01_einzelne_unregelmaessige/01_original.mp4`
   prüfen: Nein startet nichts, Ja erzeugt nur separate Datei; Übernahme gesperrt.
7. Fehlerfreies Kontrollvideo aus
   `test-work/framerepair/acceptance-gallery-8_vnj__x/04_kontrolle_60fps/01_original_fehlerfrei.mkv`
   prüfen: keine Bereinigung empfohlen.

Das stumme 50-fps-Beispiel ist ohne Neukodierung des Videos aus der bereits
abgenommenen Galerie remuxt. Alle 300 decodierten Videoframes und ihre Zeitpunkte
sind unverändert; nur die Audiospur wurde für den einfachen Kontrollablauf
weggelassen. Die Originale mit Ton bleiben unberührt. Galeriearchiv:
`test-work/reports/f65c0fa700794be58454e77334931be2/`.

Verwerfen entfernt den Kandidaten aus dem Workflow, nicht die separate
Prüfdatei mit ihren Diagnosebelegen. Keine automatische Löschung solcher
Benutzerergebnisse. Originaldateien bleiben unverändert. Manuelle Abnahme ausdrücklich erteilt. Nach dem lokalen Abschlusscommit
stoppen; kein Push, Merge oder Release.


## Abschlussprüfung nach ausdrücklicher manueller Abnahme

Keine neue UI-/Funktionsänderung und kein Neuaufbau des abgenommenen Pakets.
Die folgenden gezielten Prüfungen wurden zum lokalen Abschluss tatsächlich
vorgenommen:

- Aktueller Branch `feature/nanotank-cleanup`; `main` und `origin/main`
  unverändert bei `798552b476d584c4889b364e9dc73f4ecb16515d`; kein lokaler `master`.
- Berechnetes Quellmanifest ohne Markdown entspricht weiterhin dem oben
  dokumentierten abgenommenen Paket; dessen AppImage-SHA ist unverändert.
- Bestehende Python-Funktionskörper `analyze`, `repair`, `preview`, `hashes`,
  `audio_hashes`, `audio_packets` sowie `inspect`, `make_plan`, `frame_view`
  per AST-Vergleich gegen den Phase-2B-Commit unverändert. Neue Syntaxpfade
  und geänderte Python-Test-/Startskripte ohne Erzeugung von Artefakten geparst.
- Vorhandene JSON-Nachweise der 14/22/21-Fallreihen geprüft; sieben Paket-GUI-
  Nachweise und ihre eingebetteten Worker-/Modulbytes stimmen mit den Quellen
  überein. VFR-GUI-Beleg bestätigt die weiterhin gesperrte Übernahme.
- `git diff --check` und explizite Commit-Dateiliste geprüft. Nur Quelltexte,
  Tests und Dokumentation; keine AppImages, Binärdateien, Videos, Cache- oder
  Reviewverzeichnisse im Commit. Projektidentität ausschließlich NanoTank.

Die früher erfolgreich ausgeführten Regressionen werden weiterhin durch die
oben genannten Belege dokumentiert; keine erneute Ausführung der vollständigen
Medien-/GPU-Testreihen behauptet. VFR nicht global behoben, CFR profilgebunden,
unsichere Eingriffe nicht automatisch freigegeben. Keine Bestandsbereinigung.
