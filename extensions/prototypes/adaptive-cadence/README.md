# Frame Repair · Adaptiver Kadenzprototyp

Copyright (C) 2026 NanoTank.

Eigenständige, schreibgeschützte Analyse der Videoquelle. Der Prototyp läuft
außerhalb von Shotcut und erzeugt ausschließlich Analyse- und Vorschaudateien
im angegebenen, neu anzulegenden Ordner.

## Bedienung

Voraussetzungen sind Python mit NumPy und OpenCV sowie FFmpeg und ffprobe im
PATH. Getestet mit Python 3.14, NumPy 2.3.5, OpenCV 5.1.0 und FFmpeg 8.0.1
unter Linux.

```bash
python3 -m venv /tmp/cadence-venv
/tmp/cadence-venv/bin/pip install numpy opencv-python-headless
/tmp/cadence-venv/bin/python extensions/prototypes/adaptive-cadence/analyze.py \
    /pfad/zur/quelle.mkv /pfad/zum/neuen-kadenzbericht
```

Öffne `index.html` lokal im Browser. Die Grafik zeigt Bewegungsstärke in
Pixeln der Analyseauflösung pro Frame, farbige Befunde und blau hinterlegte
Kadenzabschnitte. Die Eingabefelder unter der Grafik zoomen auf einen
Framebereich. Ein Klick auf einen markierten Frame öffnet dessen Begründung
mit dem vorherigen, aktuellen und folgenden Frame. Über die Galerie lässt
sich auch ohne JavaScript zwischen den Befunden blättern. Die Vorschaubilder
sind verkleinerte Graustufenbilder. `frames.csv` enthält auch die regulären
Frames. `summary.json` enthält die Übersicht und die geschätzte Ursprungskadenz
pro Abschnitt. Frame 0 ist das erste decodierte Bild. Ein Duplikat bei Frame
N bezieht sich auf das Paar N−1 und N.

`--stream N` wählt den absoluten FFmpeg-Streamindex. Ohne Angabe wird der
erste Videostream ohne Coverbild verwendet. `--width 640` oder `--width 960`
erhöht die Analyseauflösung. Standard sind 320 Pixel. `--flow dis` und
`--flow farneback` wählen alternative Verfahren zu Lucas-Kanade. Die
Kadenzerkennung sucht standardmäßig Perioden von 2 bis 150 Quellframes.
`--max-period N` ändert den Suchbereich. `--reuse ALTER_BERICHT` übernimmt
Messwerte und Vorschaudaten bei gleicher Quelle, Auflösung, Streamauswahl,
Toolversion und Flow-Methode. So kann die Kadenzsuche mit geändertem
`--max-period` ohne erneute Decodierung laufen.

## Verfahren

- **Vorhandene Implementierung.** `extensions/cleanup/framerepair_worker.py`
  betrachtet die unveränderte Quelle und trennt native Frameidentität,
  Bildähnlichkeit und Timing. Die produktive Reparatur prüft anschließend
  vollständige, vorgegebene 2er- und 5er-Zyklen. Der Prototyp übernimmt die
  Betrachtung nativer Frames und die getrennten Evidenzarten. Die Aufrufe,
  Grenzwerte und produktive Mustererkennung bleiben im Worker unverändert.
- **Messung.** FFmpeg decodiert sequenziell in Präsentationsreihenfolge
  ohne Projektbildrate oder FPS-Filter. Vor der Verkleinerung liefert
  `showinfo` native Plane-Prüfsummen sowie ganzzahlige PTS. Der Bericht
  enthält PTS und Sekunden. Nach Verkleinerung werden globaler absoluter
  Grauwertunterschied, stärkster lokaler Block, Histogramm und ein
  mögliches Blending-Residuum gemessen. Der optische Fluss wird bei
  ausreichendem lokalem Bildunterschied ausgewertet. Lucas-Kanade prüft
  die Verfolgung markanter Punkte in beide Richtungen und analysiert bei
  Bedarf den stärksten Änderungsblock separat. Oberes Geschwindigkeitsquantil,
  Bewegungsrichtung und Richtungsübereinstimmung ergeben den Bewegungskontext.
  Die decodierten Bilder werden nur in einem Dreierfenster gehalten. Der
  Cache wächst mit der Framezahl und enthält Zahlen und kleine JPEGs.
- **Kandidaten.** Der Fluss und der Blockunterschied werden relativ zu
  beobachteter Bewegung auf beiden Seiten bewertet. Ein abrupter Einbruch
  mit passendem Bildvergleich ergibt einen Anker. Schwächere Befunde
  bleiben wahrscheinlich, mehrdeutig oder ruhig. Richtungswechsel,
  schrittweises Abbremsen und längere Standphasen schwächen die Evidenz.
  Ein Schnitt trennt die lokalen Bewegungsfenster.
- **Hypothesen.** Abstände sicherer Anker schlagen Perioden vor. Die
  Bewertung vergleicht konkurrierende Perioden und Phasen anhand wiederholter
  Anker, Abdeckung, gemessener Gegenbeispiele und Anzahl der Phasen. Eine
  Startphase braucht mindestens drei Anker. Die Suche läuft vorwärts und
  rückwärts auf erwarteten Positionen. Weitere visuelle Treffer stützen die
  Kadenz und können eine zusätzliche Phase bestätigen. Vollständige oder
  plausibel ergänzbare Oberwellen werden auf die kürzere Periode reduziert.
  Die Suche begrenzt Lücken und beendet die Erweiterung bei gehäuftem
  Widerspruch. Danach kann ein neuer Abschnitt mit anderer Phase oder
  Periode beginnen. Schnitte können überbrückt werden, wenn die Messungen
  davor und danach dieselbe Kadenz stützen.
- **Ausgabe.** `visual` ist ein weich oder stark visuell gestützter Treffer.
  `native_checksum_match` kennzeichnet übereinstimmende native
  Prüfsummen, `near_repeat` die übrigen visuellen Treffer. `predicted`
  ist eine Position mit schwacher oder fehlender visueller Evidenz
  zwischen bestätigten Treffern. `conflict` markiert eine erwartete
  Position mit gegenteiliger Messung. Die Abschnittsevidenz ist der
  Anteil visueller Treffer an den erwarteten Positionen mit bewertbarer
  Evidenz und keine kalibrierte Wahrscheinlichkeit. Die geschätzte
  Ursprungsbildrate ergibt sich bei CFR aus Quellrate × (1 − Phasen/Periode).
  Sie beschreibt die mittlere Dichte unterschiedlicher Frames unter der
  jeweiligen Hypothese.

## Technische Grenzen

Die Analyse verwendet Heuristiken für Standbilder, natürliche Stops,
Blending und Schnitte. Natürliche Stops und absichtlich wiederholte Bilder
können auf Pixelebene gleich aussehen. Die native Prüfsumme ist ein
Identitätsindikator und kein kryptografischer Nachweis. Farbänderungen ohne
Helligkeitsänderung können in Fluss und Blockmetrik fehlen. Kamerablitze,
Strobe-Effekte, schnelle Richtungswechsel sowie geringe Textur können die
Evidenz verfälschen. Die Blending-Diagnose vergleicht mit einer 50/50-Mischung
und deckt weder alle Mischgewichte noch bewegungskompensierte Konvertierung
ab. Ein PTS-Sprung kann absichtlich sein. Der Bericht kennzeichnet einen
möglicherweise fehlenden Frame, kann dessen Verlust aber nicht nachweisen.

VFR wird in Quellreihenfolge anhand der PTS gemessen. Kadenzperioden zählen
weiterhin Frames. Driftende Phasen werden nur erkannt, sofern ausreichend
lange, lokal wiederholbare Muster entstehen. Ruhige Bereiche ohne visuelle
Anker vor und nach der Lücke sowie der Anfang und das Ende eines Clips
können zu übersehenen Duplikaten führen. Bei großen Dateien wachsen
Vorschaupaket, CSV und Galerien mit der Framezahl. Die Laufzeit des
Quell-Decoders hängt besonders bei UHD vom Codec und der Hardware ab.

## Reproduzierbare Tests

```bash
/tmp/cadence-venv/bin/python extensions/tests/adaptive_cadence.py
/tmp/cadence-venv/bin/python extensions/tests/adaptive_cadence.py \
    --keep-for-review --footage /pfad/zu/kurzem-realfilm-ausschnitt.mkv
```

Die Tests verwenden den zentralen Test-Arbeitsbereich und erzeugen die
synthetischen Testvideos sowie die Grundwahrheit selbst. `benchmark.json`
enthält TP, FP, FN, Precision, Recall und F1 für visuelle Treffer, für
zusätzliche Vorhersagen bezogen auf die nach der visuellen Stufe noch
offenen Duplikate und für beide Klassen zusammen. Für negative Tests sind
leere Treffermengen als Erfolg definiert. Die Bildpaar-Baseline entspricht
den visuellen Rohkandidaten des Workers, native SHA-256-Gleichheit oder
maximales globales Y/U/V-Differenzmittel ≤ 0,255 auf der 8-Bit-Skala.
Sie bildet weder die nachgelagerte Shotcut-Kadenzprüfung noch einen
Reparaturdurchlauf ab.

Der optionale Praxistest ersetzt im unabhängig erzeugten Realfilm Frames
in einer bekannten Folge und versetzt die Hälfte der Kopien zusätzlich
mit leichtem Luma-Rauschen. Er prüft die eingefügten Positionen. Eventuell
bereits im Original vorhandene Duplikate haben dabei keine Annotation.
Verwendet wurde ein zwölfsekündiger Ausschnitt ab 03:31 aus *Tears of
Steel* (© Blender Foundation, CC BY 3.0). Das Quellvideo ist kein Bestandteil
des Repositorys. [Projekt und Lizenz](https://mango.blender.org/about/) ·
[Quellvideo bei Xiph](https://media.xiph.org/tearsofsteel/tears_of_steel_1080p.webm).

Die Abnahme anhand des problematischen Originalmaterials steht aus. Ein
Treffer aus einer vorhergesagten Phase ist für diese Abnahme separat zu
bewerten.

### Messergebnisse

18 synthetische Fälle bestanden, einschließlich H.264, HEVC, AV1, 4K,
Phasenwechsel ohne Schnitt, VFR bei 30000/1001, Quellenintegrität und
Cache-Wiederverwendung. Beim VFR-Test stimmen die ganzzahligen Quell-PTS
aller Bilder mit ffprobe überein. Im Fall einer ausgelassenen Wiederholung
wurde die gemessene Bewegung an der erwarteten Position als Widerspruch
ausgegeben.

| Material und Stufe | Richtig | Falsch | Übersehen | Precision | Recall | F1 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Synthetisch, Bildpaar-Baseline | 260 | 564 | 1 | 31,6 % | 99,6 % | 47,9 % |
| Synthetisch, visuell bestätigt | 257 | 0 | 4 | 100 % | 98,5 % | 99,2 % |
| Synthetisch, zusätzlich vorhergesagt¹ | 2 | 0 | 2 | 100 % | 50,0 % | 66,7 % |
| Synthetisch, kombiniert | 259 | 0 | 2 | 100 % | 99,2 % | 99,6 % |
| Realfilm-Ausschnitt, Bildpaar-Baseline | 16 | 0 | 10 | 100 % | 61,5 % | 76,2 % |
| Realfilm-Ausschnitt, visuell bestätigt | 19 | 0 | 7 | 100 % | 73,1 % | 84,4 % |
| Realfilm-Ausschnitt, zusätzlich vorhergesagt¹ | 4 | 0 | 3 | 100 % | 57,1 % | 72,7 % |
| Realfilm-Ausschnitt, kombiniert | 23 | 0 | 3 | 100 % | 88,5 % | 93,9 % |

¹ Recall und übersehene Positionen beziehen sich hier auf die nach der
visuellen Stufe verbleibenden Grundwahrheitspositionen.

Der größte synthetische Unterschied lag bei kleinen bewegten Objekten und
Standphasen. Der globale Bildpaarvergleich hatte dort viele Fehlalarme.
Die adaptive Suche fand im künstlich veränderten Realfilm sieben
zusätzliche tatsächliche Wiederholungen gegenüber der Roh-Baseline. Ein
synthetisches Duplikat vor dem ersten belastbaren Umlauf und eines in der
Nähe eines Phasenwechsels blieben insgesamt unentdeckt. Die drei
verfehlten Positionen im Realfilm bleiben im Framebericht nachprüfbar.

Messung mit 96 UHD-H.264-Frames und 9 bekannten Wiederholungen. Alle fünf
Varianten fanden 9/9 ohne Fehlalarm. Zeit inklusive Dekodierung,
Klassifikation und Bericht auf dem Testhost. RSS-Spitzen der Python- und
Kindprozesse sind getrennt und sollten nicht addiert werden.

| Fluss | Breite | Laufzeit | Python/RSS | Kindprozess/RSS |
| --- | ---: | ---: | ---: | ---: |
| Lucas-Kanade | 320 | 0,70 s | 93 MiB | 261 MiB |
| Lucas-Kanade | 640 | 0,89 s | 93 MiB | 265 MiB |
| Lucas-Kanade | 960 | 1,37 s | 93 MiB | 271 MiB |
| DIS | 320 | 0,70 s | 93 MiB | 261 MiB |
| Farnebäck | 320 | 0,86 s | 93 MiB | 261 MiB |

Lucas-Kanade bei 320 Pixeln bleibt der Standard, weil es im 4K-Vergleich
alle Wiederholungen bei geringer Laufzeit fand und in den separaten
Objekttests gezielt lokale Merkmale verfolgen konnte. DIS und Farnebäck
sind für Vergleiche bei anderem Material verfügbar. SSIM wurde in
diesem Prototyp nicht mitgemessen.
