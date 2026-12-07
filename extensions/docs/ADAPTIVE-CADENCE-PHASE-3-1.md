# Adaptive Frame Repair · Phase 3.1

Copyright (C) 2026 NanoTank.

Die Schnellanalyse ist ein eigenständiger Linux-CLI-Prototyp auf Basis von
`c2301971eae56a5c5a9fcd74d524fabf53b3d6b7`. Sie liefert eine vorläufige Diagnose
mit Belegen aus unabhängigen Stichproben. Der separate Phase-3-Befehl `analyze`
führt weiterhin die vollständige Verifikation aus. `plan`, `approve` und
`validate-approval` erzwingen weiterhin den bestehenden Vertrag für Quelle,
native Zeitachse und Benutzerfreigabe.

## Eigene Videos prüfen

Im Feature-Checkout werden Python ab 3.11 mit NumPy und OpenCV sowie `ffmpeg` und
`ffprobe` im `PATH` benötigt. Die Prüfung verwendete FFmpeg 8.0.1 und OpenCV
5.1.0. In einer eigenen Python-Umgebung lassen sich die Module mit
`python -m pip install numpy opencv-python-headless` installieren.

```bash
tool=extensions/prototypes/adaptive-cadence-phase3/quick_analysis.py
python3 -B "$tool" "/pfad/zum/clip.mp4" --report ./kadenz-auto.json
python3 -B "$tool" "/pfad/zum/clip.mp4" --period 2 --report ./kadenz-periode2.json
python3 -B "$tool" "/pfad/zum/clip.mp4" --period 6 --report ./kadenz-periode6.json
python3 -B "$tool" "/pfad/zum/clip.mp4" --gaps 5,6 --report ./kadenz-5-6.json
```

Jeder Berichtspfad muss neu sein. Ohne `--report` wird das Ergebnis als JSON
auf stdout ausgegeben. Die Statusereignisse gehen zeilenweise als JSON auf
stderr und lassen sich bei Bedarf mit `2> ./fortschritt.jsonl` speichern.
`Ctrl+C` beendet den laufenden Medienprozess. Die Quelldatei wird ausschließlich
lesend geöffnet.

Das Ergebnisformat `nanotank.cadence.quick-diagnosis` enthält deklarierte
und gemeldete durchschnittliche Framerate, native Stichproben-PTS,
Hypothesenversuche, Gegenbelege und geschätzte Übergangsbereiche. Bei
bestätigter konstanter Kadenz enthält es die geschätzte ursprüngliche Rate
und den geschätzten Wiederholungsanteil. Bei einem lokalen Wechsel stehen die
Schätzungen pro Modell im Bericht. Bei unzureichender Evidenz bleibt `cadence`
leer. Die Bewertungsanteile beschreiben die Stichprobenbelege und sind keine
kalibrierten Wahrscheinlichkeiten.

Eine vorläufige Diagnose kann bei Bedarf mit diesem separaten Aufruf überprüft
werden. Die Schnellanalyse startet ihn nicht selbst.

```bash
full=extensions/prototypes/adaptive-cadence-phase3/analyze_cadence.py
python3 -B "$full" analyze "/pfad/zum/clip.mp4" --report ./kadenz-verifiziert.json
```

## Ablauf und Grenzen

1. `ffprobe` liest die benötigten Stream- und Containerfelder einschließlich
   Dauer, Stream-Start und Zeitbasis. Die Schnellanalyse benötigt weder eine
   Frame-Liste noch die Gesamtframezahl oder einen vollständigen Dateihash.
   Ein Vorher-Nachher-Vergleich der Dateimetadaten prüft auf Änderungen während
   des Lesens. Ohne brauchbare Dauer meldet der CLI-Prototyp eine unzureichende
   Grundlage für verteilte Stichproben.
2. Die erste Stichprobe liegt am Streamanfang. Die Vorprüfung verwendet im
   Regelfall die Positionen 30 und 60 % der Mediendauer, die unabhängige
   Schlussprüfung 20 und 80 %. Bei zu wenig Evidenz oder beobachteten
   Widersprüchen werden weitere, vorab festgelegte Positionen gelesen. Jede
   Stichprobe hat im Standardfall bis zu 48 ausgewertete Bilder. Der Decoder
   springt zum verfügbaren Keyframe vor der angeforderten Position. Der
   Vorlauf wird gezählt und seine Bilder gehen nicht in die Modellbildung ein.
   Die ausgewerteten Zeitbereiche überschneiden sich nicht. Bei langen GOPs
   kann der Decoder Vorlauf aus demselben GOP für mehrere Fenster lesen.
3. Native Plane-Prüfsummen und reduzierte Luminanzunterschiede trennen klare
   Wiederholungen und deutliche Bildwechsel. Bei schwerer trennbaren Paaren
   kommen die strukturellen und gegebenenfalls Bewegungsmerkmale aus Phase 2
   hinzu. Die Merkmale einer Stichprobe werden einmal berechnet und für alle
   Modellprüfungen wiederverwendet. Standbildfolgen, Szenengrenzen und Paare ohne
   Bewegungskontext bleiben als Evidenz unentscheidbar.
4. Die erste aussagekräftige Stichprobe liefert die Modellparameter. Im
   manuellen Modus wird zunächst ausschließlich die vorgegebene Periode oder
   Abstandsfolge mit ihrer beobachteten Phase geprüft. Ein Widerspruch kann
   eine begrenzte alternative Modellableitung auslösen. Der Prototyp
   unterstützt ganzzahlige, rationale und motivbasierte Frameabstände, native
   PTS-Perioden sowie einen begrenzten Wechsel zwischen zwei lokalen Modellen.
   Ein widersprochenes Schlussaudit beendet die Suche.
5. Ein bestätigendes Fenster braucht mindestens drei passende Bildpaare,
   mindestens 82 % Bestätigung unter den entscheidbaren Vorhersagen und
   mindestens 70 % Abdeckung der lokal gefundenen Wiederholungen. Mindestens
   die Hälfte der Projektionen muss durch Bilder gestützt werden. Vorprüfung
   und Schlussaudit brauchen jeweils zwei weiter auseinanderliegende Fenster
   und bei einem Wechsel Evidenz für beide Modelle. Ein Bericht bestätigt nur
   die geprüften Fenster. Absichtlich erzeugte Wiederholungen können visuell
   mit künstlichen Dopplungen übereinstimmen. Kurze Clips, lange GOPs, seltene
   Wiederholungen, häufigere Modellwechsel und lokale Abweichungen zwischen
   den Fenstern begrenzen die Aussage.
6. Die Statusereignisse melden Phase, Hypothese, aktuell geplante und fertige
   Stichproben, Decoderframes, Vorlauf, ausgewertete Bilder, getrennte Treffer
   und Gegenbelege sowie verstrichene Sekunden. Die Arbeitsmenge kann sich
   durch zusätzliche Stichproben ändern. `percent` bleibt deshalb `null`.
   Decoderframes zählen die von FFmpeg an den Filter gelieferten Bilder samt
   Vorlauf. Noch intern gepufferte Decoderbilder sind darin nicht erfasst.

Die Schnelldiagnose ist ein eigener Berichtstyp. Die Planerstellung akzeptiert
weiterhin ausschließlich eine quellgebundene vollständige Phase-3-Analyse.
Die Phase 3.1 enthält keine GUI und keine Reparaturausführung.

## Synthetische Abnahme

Die Testmedien werden mit `Workspace` in der zentralen Testablage erzeugt.
Die Ground Truth beschreibt die ursprüngliche Bildauswahl und die nativen
Präsentationszeitpunkte unabhängig von der Analyse. Der Test vergleicht die
Bildbelege des unabhängigen Schlussaudits mit dieser Ground Truth. Die
synthetischen Tests benötigen zusätzlich Pillow und FFmpeg mit libx264,
libx265 und libsvtav1.

```bash
python3 -B extensions/tests/adaptive_cadence_quick.py
python3 -B extensions/tests/adaptive_cadence_quick.py --case 4k-h264-short --compare
python3 -B extensions/tests/adaptive_cadence_quick.py --case 4k-h264-short --compare-cuda
```

Gemessen auf AMD Ryzen 9 7950X unter Linux mit FFmpeg 8.0.1. Die Zeiten
beginnen vor dem Metadaten-Probe und schließen die Diagnoseerstellung ein.
Die Medien stammen aus der lokalen Testgenerierung mit warmem Dateisystemcache.
Die Zahlen beschreiben diese synthetischen Eingaben. Die manuelle Abnahme
mit realen Medien ist offen.

| Fall | Erste Hypothese s | Diagnose s | Fenster | Dekodiert / Quellframes | Vorlauf | Ausgewertet | Audit Treffer / falsch / übersehen |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 2160p H.264, 30 → 60, 12 s, GOP 60 | 0,400 | 2,036 | 5 | 353 / 720 | 108 | 240 | 44 / 0 / 2 |
| 2160p H.264, 30 → 60, 48 s, GOP 180 | 0,391 | 2,554 | 5 | 677 / 2880 | 432 | 240 | 44 / 0 / 2 |
| 2160p H.265, 30 → 60, 12 s, GOP 120 | 0,420 | 3,414 | 5 | 533 / 720 | 288 | 240 | 44 / 0 / 2 |
| 1080p AV1, 30 → 60 | 0,146 | 1,024 | 5 | 533 / 720 | 288 | 240 | 42 / 0 / 4 |
| 1080p H.264, 25 → 30 | 0,146 | 0,660 | 5 | 305 / 600 | 60 | 240 | 14 / 0 / 2 |
| 1080p H.264, 25 → 30000/1001 | 0,155 | 1,145 | 7 | 505 / 959 | 162 | 336 | 14 / 0 / 1 |
| 1080p H.264, intaktes CFR | – | 0,378 | 3 | 207 / 360 | 108 | 96 | – |
| 1080p H.265, statische Szene | – | 0,537 | 3 | 243 / 720 | 96 | 144 | – |
| 1080p H.264, Abstände 5/6 | 0,167 | 1,274 | 7 | 655 / 560 | 312 | 336 | 16 / 0 / 1 |
| 1080p H.264, Wechsel der Phase bei Periode 7 | 0,150 | 1,141 | 7 | 655 / 560 | 312 | 336 | 13 / 0 / 0 |
| 1080p H.264, Wechsel von Periode 8 auf 6 | 0,154 | 1,283 | 7 | 655 / 560 | 312 | 336 | 14 / 0 / 0 |
| 1080p H.264, natürliche Holds | – | 0,404 | 3 | 175 / 560 | 28 | 144 | – |
| 1080p H.264 VFR, PTS-Kadenz etwa 270 ms | 0,154 | 1,035 | 7 | 665 / 560 | 322 | 336 | 11 / 0 / 2 |
| 1080p H.264, intaktes VFR | – | 0,405 | 3 | 174 / 560 | 27 | 144 | – |

Alle 14 Fälle bestanden. In den vier negativen Fällen meldete die Analyse
keine belastbare Kadenz. In den bestätigten Fällen stimmten 256
Schlussaudit-Belege mit der Ground Truth überein. 16 künstliche Wiederholungen
in den ausgewerteten Auditbereichen blieben unbestätigt. Es gab keine falschen
Bildbestätigungen. Bei manchen kurzen Clips übersteigt die Summe der
Decoderframes die Quellframezahl, weil unterschiedliche Fenster erneut
Vorlauf aus demselben GOP benötigen.

Beim 2160p-H.264-Fall mit kurzer GOP benötigte die manuell vorgegebene Periode 2
0,392 s bis zur Hypothese und 2,039 s bis zur Diagnose. Der vollständige
CLI-Aufruf mit Start des Python-Prozesses und Dateiausgabe dauerte 2,174 s.
Beide Varianten dekodierten 353 Frames und werteten 240 aus. Bei vierfacher
Cliplänge blieb der Umfang der Bildauswertung gleich. Die längere GOP erhöhte
den Vorlauf. Die Vorgabe von Periode 6 für den 2er-Clip wurde erst nach
Bildwidersprüchen verworfen. Die korrekten Vorgaben `--period 6` und
`--gaps 5,6` bestanden auf den passenden Eingaben.

Der CLI-Vertragstest prüfte strukturierte Fortschrittszähler, Dateikollisionen,
die Ablehnung eines Schnellberichts durch die Planerstellung und die Trennung
der vollständigen Verifikation. Ein SIGTERM während eines laufenden FFmpeg-
Prozesses beendete CLI und Decoder in 0,013 s. Es blieb kein Teilbericht zurück.
Ein sehr kurzer Clip und ein Rohstream ohne gemeldete Dauer lieferten bewusst
keine belastbare Diagnose.

Die vollständige Phase-3-Regression bestand alle 56 Medienvergleiche der
Korpora T, H und P. Die separaten Modell-, Evidenz-, Plan-, Quellenbindungs-
und Freigabeprüfungen bestanden ebenfalls.

| Nachweis | Bericht unter `test-work/reports/` |
| --- | --- |
| Schnellanalyse und Bereinigung der generierten Quellen | `41db1dcbb3fe41e1bc546a698cdbf7ec/quick-results.json` |
| Manuelle Periode 6 | `e3e299152b7d451ab71ce3382ba353ed/quick-results.json` |
| Kurzclip und fehlende Dauer | `f66b5a718090449db652ed5a09dc4aa6/edge.json` |
| Unveränderte Phase-3-Medienregression | `ba7d1f4b08a040a09fd9687f6a429dab/00-results.json` |
| Phase-3-Plan und Freigabe | `055ff64b59414539a44e4510dab604e4/workspace-summary.json` |

## Decoder- und Rastervergleich

Je drei Durchläufe mit dem 12-Sekunden-4K-H.264-Clip. Alle Varianten
bestätigten dieselben 44 nativen Bildpositionen im Schlussaudit. Bei der
manuellen Periode 2 blieben Fensterauswahl und Dekodierumfang gleich.

| Decoder | Decoder-Threads | Analysebreite px | Hypothese | Median s |
| --- | ---: | ---: | --- | ---: |
| CPU | 1 | 320 | automatisch | 2,329 |
| CPU | 2 | 320 | automatisch | 2,100 |
| CPU | 4 | 320 | automatisch | 2,027 |
| CPU | 8 | 320 | automatisch | 2,175 |
| CPU | 4 | 240 | automatisch | 1,974 |
| CPU | 4 | 480 | automatisch | 2,047 |
| CPU | 4 | 320 | Periode 2 | 2,032 |
| RTX 4070, CUDA | 4 | 320 | automatisch | 3,388 |

Der CLI-Standard ist CPU-Dekodierung mit vier Threads bei 320 Pixeln Breite.
Die gemessene CUDA-Variante mit Rücktransfer der Decoderbilder war langsamer.
Die Breite 320 wurde auch in der gesamten Qualitätsmatrix geprüft. Für 240
Pixel liegt hier der Vergleich am einfachen 4K-Clip vor. `--compare-cuda`
misst den Hardwarepfad ausschließlich im Prüfwerkzeug. Details stehen in
`test-work/reports/aa648bb78d2d454b92b53bf9668fb92b/quick-results.json`.

## Git-Sicherung und Bereinigung

Der erste verifizierte Snapshot des CLI-Prototyps ist
`e4365c5e6038414e97f2071baa264ab8e98d42d0`. Der zweite Snapshot ergänzt
Prüfwerkzeug und Messergebnisse auf demselben Feature-Branch.

Die zentralen Arbeitsläufe einschließlich der Phase-3-Regressionsmedien
gaben 1.174.097.920 belegte Bytes frei. Die vor dem direkten Löschen
gemessenen generierten Quellen gaben weitere 827.977.728 Bytes frei. In
frühen Probeläufen wurden einzelne generierte Quellen ohne separate
Bytezählung direkt nach ihrer Verwendung entfernt.

Worktree und temporäre Python-Prüfumgebung belegten vor der abschließenden
Bereinigung zusammen 305.160.192 Bytes und danach 111.697.920 Bytes. Die
Prüfumgebung gab 193.462.272 Bytes frei. Damit wurden in dieser Phase
insgesamt mindestens 2.195.537.920 freigegebene Bytes gemessen.
Es verbleiben der Quellcheckout mit der Dokumentation und 9.977.856 Bytes
zentrale Testbelege samt Registry. Die registrierten temporären
Arbeitsverzeichnisse enthalten keine generierten Medien mehr.
