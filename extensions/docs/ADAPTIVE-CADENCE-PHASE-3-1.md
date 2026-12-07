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
