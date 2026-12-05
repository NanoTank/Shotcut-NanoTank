# Adaptive Frame Cadence · Phase 2

Copyright (C) 2026 NanoTank.

## Reproduktion

Der eigenständige CLI-Analysator benötigt Linux, FFmpeg/ffprobe und eine
vorhandene lokale Python-Umgebung mit OpenCV und NumPy. Der Prüfstand
verwendet zusätzlich Pillow, GNU `time` und die Phase-1-Fixtures. Den
verbindlichen Phase-1-Snapshot `992d2a2b798688f35c28d333b61cf5fc65528610`
und den Aufbau der Fixtures beschreibt der [Phase-1-Bericht](ADAPTIVE-CADENCE-PHASE-1.md).

```bash
python3 -B extensions/prototypes/adaptive-cadence-phase2/analyze.py \
  build/adaptive-cadence-fixtures/media/T06-lossless.nut /tmp/cadence-plan.json

python3 -B extensions/tests/adaptive_cadence_phase2.py \
  --corpus build/adaptive-cadence-fixtures
```

Der zweite Aufruf erzeugt die unabhängigen Fälle im zentralen Testarbeitsbereich.
`--suite phase1`, `--suite holdout`, `--case` und `--variant` begrenzen den
Lauf. Der Vergleich mit Phase 1 verwendet das Git-Objekt `6c876226`.
`--without-comparisons` führt den Phase-2-Arbeitsablauf allein aus. Die
maschinenlesbaren Ergebnisse bleiben unter
`test-work/reports/<lauf-id>/00-results.json`. Der Analysator bekommt ausschließlich
die Mediendatei. Die Referenzetiketten werden nach Rückkehr des Analysators
für die Bewertung geladen.

## Gewählte Architektur

1. **Native Präsentationszeit.** FFprobe liefert PTS, Zeitbasis und
   letztes Displayintervall. Sequenzielles FFmpeg-Decoding prüft Framezahl
   und PTS gegen diesen Index und liefert native Pixelprüfsummen. Eine
   normalisierte Luminanzansicht mit 480 × 272 Pixeln und zwei gröberen
   Stufen liefert räumlich verteilte Bewegungsmaße. Die Mediane tatsächlicher
   PTS-Schritte dienen der Normierung der lokalen Bilddifferenzen.
2. **Lokale Evidenz.** Oberes Quantil der Luminanzdifferenzen pro Kachel
   bildet ein robustes Bewegungsniveau zu beiden Seiten. Ein Pixelvergleich
   in denselben bewegten Kacheln begrenzt Einflüsse großer ruhiger
   Bildbereiche. SSIM wird für plausible, unvollständig übereinstimmende
   Paare berechnet. Forward-/Backward-geprüfte Lucas-Kanade-Vektoren prüfen
   strittige Fälle. Der Decoder hält elf Analysepositionen im Fenster.
   Der Bericht mit Ereignissen und Plan wächst mit der Framezahl.
3. **Klassifikation und Schutz.** Ein Ereignis ist künstliche Wiederholung,
   mutmaßliche natürliche Wiederholung, Verdacht auf einen fehlenden
   Bewegungszustand, Schnitt, intaktes Original oder uneindeutig. Die
   Konfidenz bewertet vorhandene Evidenz heuristisch. Sie ist keine
   kalibrierte Wahrscheinlichkeit. Mehrere ruhige Schritte schützen eine
   mögliche Haltephase. Schwache Bewegungsumgebung führt zur Enthaltung.
   Lokale wiederkehrende Abstände werden im Plan protokolliert.
4. **Freigabe.** Die isolierte Qualifikation benötigt wenigstens drei
   zeitlich verteilte, hoch bewertete Vorschläge mit gültigen Ankerpaaren.
   Schnitt- und Ruhegrenzen, ungültige Bildgeometrie und ein unbekanntes
   Videoende begrenzen die Vorschläge. Eine Freigabe gilt für die
   ausgewiesenen Interpolationsslots. Die Prüfung deckt auch die Zahl der
   trotz Detektorbefund beibehaltenen Originalbilder ab.
5. **Zeitmodell.** Jeder native Ausgabeslot behält seine rationale PTS und
   Displaydauer. Schätzungen latenter Aufnahmezeiten nutzen ohne belastbares
   Modell den nativen PTS mit lokalem Suchintervall. Eine Wiederholung kann
   die geschätzte Aufnahmezeit ihres vorhergehenden Ankers erben. Für die
   optionale ursprüngliche CFR werden mehrere Ortslagen und Raten geprüft.
   Erst ein ausreichend eindeutiges, durch konsistente Wiederholungspositionen
   bestätigtes Raster liefert einen alternativen CFR-Plan. Beide Pläne
   verwenden den ursprünglichen Clipbeginn und das ursprüngliche Clipende.
   Die Tonspur behält ihre Zeitbasis. Bei ursprünglich variabler Aufnahme
   bleiben verlorene Aufnahme-PTS prinzipiell unterbestimmt.

Ein einzelnes identisches Bild zwischen unterschiedlichen Nachbarn kann
von einer Konvertierung oder einer absichtlichen Wiederholung stammen.
Allein aus vollständig statischem Bildinhalt lässt sich der Unterschied
nicht ableiten. Ausgaben mit zu schwacher Evidenz behalten das Original
im entsprechenden Slot. Farbänderungen bei gleicher Luminanz und schwache
Schnitte stellen zusätzliche Grenzen der Analyse dar.

### Schnittstelle für spätere Interpolation

Das JSON hat Schema `1`. `source_sha256` und `video_stream` identifizieren
die Medienquelle. `slots` enthält `keep` mit Quellindex und `interpolate`
mit Ziel-PTS, Ankerindizes, nativen Anker-PTS, den für die Interpolation
gewählten Ankerzeiten und dem rationalen Faktor
`alpha = (target_pts - left_pts) / (right_pts - left_pts)`.
`anchor_clock` kennzeichnet native Präsentationszeiten oder geschätzte
CFR-Aufnahmezeiten. `protected_holds`, `scene_cut_indices` und
`qualification` begrenzen den Auftrag. Der optionale CFR-Plan kann
Zielslots zur Prüfung markieren. Ein späterer Backendadapter muss die
Quellidentität prüfen, originale Anker über den Quellindex adressieren,
`alpha` genau übernehmen und pro Slot das geplante Ausgabeintervall
erhalten. Phase 2 liefert Plan und Diagnose. Die Messwerte beschreiben
daher die geplanten Operationen und Zeitachsen, keine gerenderte Reparatur.

## Bestandsprüfung des FrameRepair-Workers

Die ursprüngliche Automatik verlangt je nach Rate durchgängige 2er- oder
5er-Muster, einschließlich Framezahl und vollständiger Pixelgleichheit an
jeder vorgesehenen Musterposition. Zusätzlich sperrt sie Eingaben mit
beinahe identischen Bildern. T04 scheitert auch am CFR-Zeitvertrag.
Die Tabelle verwendet die tatsächlich gespeicherten Befunde aus Phase 1.
Die Einordnung unterscheidet den Reparaturbedarf von der Sicherheit einer
Entnahme auf Basis dieses alten Verfahrens.

| Fall | Konkreter Befund des alten Workers | Einordnung |
| --- | --- | --- |
| T01 | Nahezu identische Bilder, kein eindeutiges Muster, 25 fps außerhalb der Reparaturraten | Korrekte Ablehnung des intakten CFR-Clips |
| T02 | Nahezu identische Bilder, kein eindeutiges Muster, 599 Bilder sind kein vollständiger 5er-Zyklus | Triage-Fehlablehnung trotz 84 exakten künstlichen Kopien. Die alte Entnahmeregel bleibt unpassend |
| T03 | Nahezu identische Bilder, kein eindeutiges Muster trotz 600 Bildern. Zusätzliche natürliche Wiederholungen brechen die globale Phasenprüfung | Triage-Fehlablehnung trotz 103 exakten künstlichen Kopien. Ein selektiver Plan kann die Stillstände schützen |
| T04 | 492 auffällige PTS, nahezu identische Bilder, kein Muster und Abweichung vom angenommenen CFR-Laufzeitraster | Korrekte Ablehnung des intakten VFR-Clips |
| T05 | Nahezu identische Bilder, kein eindeutiges Muster und 599 Bilder | Reparaturbedarf. Für die globale Entnahme fehlt ein belastbares ursprüngliches CFR-Raster |
| T06 | Nahezu identische Bilder, kein eindeutiges Muster und 599 Bilder | Reparaturbedarf. 29 ausgelassene Originale begrenzen die Rekonstruktion aus Wiederholungsentnahme |
| T07 | Nahezu identische Bilder, kein durchgehendes Duplikatmuster | Korrekte Ablehnung des intakten CFR-Clips mit Holds |
| T08 | Nahezu identische Bilder, kein eindeutiges Muster und 599 Bilder | Reparaturbedarf. Übergänge zwischen mehreren Kadenzmustern und 80 ausgelassene Originale machen die globale Entnahme unsicher |

## Messvertrag

Precision, Recall und F1 werten sämtliche künstlichen Wiederholungen aus.
Fehlalarme in natürlichen Holds und sonstigen Originalbildern werden
getrennt ausgewiesen. Für die Zusatzsicht auf Beobachtbarkeit legt die
Ground Truth als unabhängigen Proxy eine analytische
Objektverschiebung von mindestens vier Pixeln zwischen Zielbildern
derselben Szene zugrunde. Die kleinere Gruppe und verwechselbare
Einzelfälle bleiben in den Gesamtscores erhalten. Die Zusatzsicht ist
eine geometrische Näherung für Beobachtbarkeit, insbesondere unter starker
Kompression.

Die Auswertung misst auffällige Bewegungszustände gegen analytische
Verschiebungsfehler über drei Pixeln, gegen überhöhte Vorwärtsschritte
und gegen tatsächlich ausgelassene Quell-IDs. Fehler latenter Zeitpunkte
werden in Millisekunden gegen die ursprünglichen PTS ermittelt.
Änderungen an der Zeitachse messen wir unabhängig davon an Slot-PTS,
Intervallen, Start und Ende. Die unabhängigen achtsekündigen
Fixtures verwenden eigene Szenen, Bewegungsprofile, Timingfolgen,
Quellraten und Encoderparameter. Drei Objekte können gleichzeitig
verschieden stark und in verschiedene Richtungen laufen. Eine
sehr langsame Passage ist in H02 enthalten. H04 enthält zwei
absichtliche, visuell nicht sicher unterscheidbare Einzelwiederholungen.
Die vier Rezepte wurden ohne Auswertung zur Detektoroptimierung eingefroren.

## Geprüfter Zwischenstand 2A

Der Detektor und das Zeitmodell wurden auf 24 Phase-1-Eingaben geprüft.
Verlustfrei wurden 543 von 566 künstlichen Kopien erkannt, bei hochwertigem
H.264 530 und bei niedrigbitratigem H.264 524. Es gab zwei natürliche
Fehlalarme in der niedrigen Stufe. Die intakten Kontrollclips erhielten keine
Interpolationsaufträge. Quell-PTS und Clipenden blieben in allen Plänen
exakt gleich. Kein Auftrag überspannte einen bekannten Schnitt. Die
Vollauswertung dieses Schritts steht lokal unter
`test-work/reports/4158fccbf0d84167bcf5f0e90fff8cf9/00-results.json`.

## Vergleichsmatrix

Der geprüfte Detektorstand `3aab998ba23b643aa56fb9b945db8383898c628b` liegt auf
`feature/adaptive-cadence-phase2`. Sein Push wurde anhand der Remote-Ref
verifiziert. Beide Vergleichsläufe verwenden diesen eingefrorenen
Algorithmus. Phase 1 bezeichnet den bisherigen adaptiven Prototyp.
`mpdecimate` bezeichnet die vom Filter verworfenen Eingabeframes vor der
CFR-Rekonstruktion. Die Matrix zeigt **Treffer / Fehlalarme**, jeweils in
der Reihenfolge **Phase 1 · mpdecimate · Phase 2**.

| Fall | Künstliche Kopien je Kodierung | FFV1 | H.264 hoch | H.264 niedrig |
| --- | --- | --- | --- | --- |
| T01 | 0 | 0/4 · 0/72 · 0/0 | 0/4 · 0/72 · 0/0 | 0/3 · 0/69 · 0/0 |
| T02 | 84 | 66/4 · 84/87 · 82/0 | 66/4 · 84/87 · 79/0 | 57/4 · 34/78 · 79/0 |
| T03 | 103 | 82/13 · 103/86 · 100/0 | 82/13 · 103/86 · 98/0 | 58/7 · 42/78 · 99/1 |
| T04 | 0 | 0/4 · 0/74 · 0/0 | 0/4 · 0/74 · 0/0 | 0/2 · 0/67 · 0/1 |
| T05 | 90 | 64/4 · 90/87 · 85/0 | 63/4 · 90/87 · 83/0 | 29/4 · 40/79 · 84/0 |
| T06 | 137 | 81/6 · 137/87 · 130/0 | 81/6 · 137/87 · 128/0 | 33/3 · 63/79 · 125/0 |
| T07 | 0 | 0/4 · 0/88 · 0/0 | 0/4 · 0/88 · 0/0 | 0/0 · 0/80 · 0/0 |
| T08 | 152 | 94/4 · 152/87 · 146/0 | 94/4 · 152/87 · 142/0 | 58/5 · 69/79 · 137/0 |
| H01 | 0 | 0/0 · 0/33 · 0/0 | 0/0 · 0/33 · 0/0 | 0/0 · 0/33 · 0/0 |
| H02 | 49 | 30/0 · 49/47 · 41/0 | 30/0 · 49/47 · 41/0 | 29/0 · 46/47 · 41/0 |
| H03 | 27 | 22/6 · 27/36 · 26/0 | 22/6 · 27/36 · 26/0 | 22/6 · 26/36 · 26/0 |
| H04 | 0 | 0/2 · 0/39 · 0/2 | 0/2 · 0/39 · 0/2 | 0/2 · 0/39 · 0/2 |

Die folgenden Werte sind über alle Fälle pro Serie und Kodierung
mikroaggregiert. Die Zellen geben **Precision / Recall / F1** an.

| Serie | Codec | Phase 1 | mpdecimate | Phase 2 |
| --- | --- | --- | --- | --- |
| Phase 1 | FFV1 | 90,00 % / 68,37 % / 77,71 % | 45,87 % / 100,00 % / 62,89 % | 100,00 % / 95,94 % / 97,93 % |
| Phase 1 | H.264 hoch | 89,98 % / 68,20 % / 77,59 % | 45,87 % / 100,00 % / 62,89 % | 100,00 % / 93,64 % / 96,72 % |
| Phase 1 | H.264 niedrig | 89,35 % / 41,52 % / 56,69 % | 28,94 % / 43,82 % / 34,86 % | 99,62 % / 92,58 % / 95,97 % |
| Unabhängig | FFV1 | 86,67 % / 68,42 % / 76,47 % | 32,90 % / 100,00 % / 49,51 % | 97,10 % / 88,16 % / 92,41 % |
| Unabhängig | H.264 hoch | 86,67 % / 68,42 % / 76,47 % | 32,90 % / 100,00 % / 49,51 % | 97,10 % / 88,16 % / 92,41 % |
| Unabhängig | H.264 niedrig | 86,44 % / 67,11 % / 75,56 % | 31,72 % / 94,74 % / 47,52 % | 97,10 % / 88,16 % / 92,41 % |

### Fehlalarme und Enthaltungen

Die nächste Tabelle enthält ausschließlich den neuen Detektor.
Die Präzision der beobachtbaren Gruppe rechnet weiterhin alle
Fehlalarme an. Pro Codec wurden fünf künstliche Kopien in der
unabhängigen langsam bewegten H02-Passage als geometrisch schwer
beobachtbar annotiert. Der Detektor fand davon keine.

| Serie | Codec | FP natürlich | FP intakt | FP Schnitt | Uneindeutig | Davon echte Kopien | Beobachtbar Precision | Beobachtbar Recall |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Phase 1 | FFV1 | 0 | 0 | 0 | 78 | 17 | 100,00 % | 95,94 % |
| Phase 1 | H.264 hoch | 0 | 0 | 0 | 88 | 30 | 100,00 % | 93,64 % |
| Phase 1 | H.264 niedrig | 2 | 0 | 0 | 76 | 29 | 99,62 % | 92,58 % |
| Unabhängig | FFV1 | 2 | 0 | 0 | 30 | 3 | 97,10 % | 94,37 % |
| Unabhängig | H.264 hoch | 2 | 0 | 0 | 30 | 3 | 97,10 % | 94,37 % |
| Unabhängig | H.264 niedrig | 2 | 0 | 0 | 15 | 3 | 97,10 % | 94,37 % |

H04 enthält die beiden absichtlichen Kopien an den Indizes 86 und 152.
Der Detektor markierte beide in allen drei Kodierungen, jeweils als
künstliche Wiederholung. Die Freigabe hielt alle Bilder. Diese
Fehlalarme sind in den obigen Gesamtscores enthalten.

Die 99-Prozent-Precision wurde im Phase-1-Korpus in allen drei
Kodierungen erreicht. Dort erreicht FFV1 auch das 95-Prozent-Recall-Ziel,
hochwertiges H.264 bleibt darunter. Im unabhängigen Korpus bleiben
Precision und der Recall von FFV1 und hochwertigem H.264 auch in
der Beobachtbarkeits-Zusatzsicht unter den Zielen. Die niedrige
Bitrate erreicht das 85-Prozent-Recall-Ziel in beiden Serien in der
Beobachtbarkeits-Zusatzsicht. Die gemessene niedrige Holdout-Bitrate
lag bei 360–369 kbit/s, die hohe bei 4,938–4,949 Mbit/s.

### Auswahl der Detektorstufen

Die Stufen nutzen dieselben lokalen Beobachtungen. SSIM und Flow
allein zeigen die Leistung im jeweils vorausgewählten Fenster.
Ihre Einzelwerte sind daher keine Messung eines flächendeckenden
SSIM- oder Flow-Laufs. Die Kadenzerweiterung ist eine Diagnosevariante.

| Stufe | Phase 1 Treffer / Fehlalarm | Unabhängig Treffer / Fehlalarm |
| --- | --- | --- |
| Luminanzpaar | 1684 / 2933 | 228 / 573 |
| Mehrskalige Luminanz | 1604 / 5 | 201 / 9 |
| SSIM-Kandidaten | 1603 / 18 | 201 / 12 |
| Flow-Kandidaten | 854 / 3 | 79 / 2 |
| Mehrskalig + SSIM | 1596 / 2 | 201 / 6 |
| Mehrskalig + SSIM + Flow | 1597 / 2 | 201 / 6 |
| Zusätzliche lokale Periodenhinweise | 1597 / 2 | 201 / 6 |

Der Mehrskalenvergleich mit lokalem Kontext senkt die Fehlalarmzahl
gegenüber dem einzelnen Luminanzpaar stark. Die gewählte Kombination
reduziert sie weiter. Flow liefert im Phase-1-Korpus einen zusätzlichen
Treffer und im unabhängigen Korpus dasselbe Ergebnis. Die lokale
Periodensuche bleibt als Evidenz im Bericht. Von 13.752 Phase-1-Paaren
benötigten 1.137 SSIM und 376 Flow. Im unabhängigen Korpus waren es
171 beziehungsweise 45 von 2.784 Paaren.

## Qualifikation, Bewegungszustände und Zeitachsen

In jeder Zelle steht die Freigabe mit der Zahl der geplanten
Interpolationsslots. „Prüfen“ behält sämtliche Originalbilder an
ihren Eingabe-PTS. Die 15 reparaturbedürftigen Phase-1-Kodierungen
und die sechs reparaturbedürftigen Holdout-Kodierungen erhielten
selektive Pläne. Bei den intakten Kontrollclips blieb die
Anzahl automatischer Interpolationsslots null.

| Fall | FFV1 | H.264 hoch | H.264 niedrig |
| --- | --- | --- | --- |
| T01 | Intakt · 0 | Intakt · 0 | Intakt · 0 |
| T02 | Freigegeben · 82 | Freigegeben · 79 | Freigegeben · 79 |
| T03 | Freigegeben · 99 | Freigegeben · 97 | Freigegeben · 97 |
| T04 | Prüfen · 0 | Prüfen · 0 | Prüfen · 0 |
| T05 | Freigegeben · 83 | Freigegeben · 82 | Freigegeben · 82 |
| T06 | Freigegeben · 118 | Freigegeben · 116 | Freigegeben · 116 |
| T07 | Intakt · 0 | Intakt · 0 | Intakt · 0 |
| T08 | Freigegeben · 129 | Freigegeben · 125 | Freigegeben · 119 |
| H01 | Intakt · 0 | Intakt · 0 | Intakt · 0 |
| H02 | Freigegeben · 34 | Freigegeben · 34 | Freigegeben · 35 |
| H03 | Freigegeben · 24 | Freigegeben · 24 | Freigegeben · 26 |
| H04 | Prüfen · 0 | Prüfen · 0 | Prüfen · 0 |

Alle 1.680 ausgewiesenen Interpolationsslots entsprachen in dieser Matrix
künstlichen Wiederholungen. Kein Ankerpaar überspannte einen
annotierten Schnitt. Maximaler lokaler Intervallfehler, maximale
PTS-Verschiebung sowie globale Änderung an Start und Ende betrugen
gegenüber jedem nativen Eingang exakt **0 ms**. Die ursprünglich
vorhandenen Abweichungen zur mathematischen Referenz bleiben damit
erhalten. Die Pläne enthalten die unveränderte Audiozeitbasis. Eine
Mux- und A/V-Exportprüfung folgt mit dem späteren Renderer.

Die Ereignissuche nach großen Bewegungsdistanzen arbeitet konservativ.
Die Zellen zeigen **Treffer / annotierte Ereignisse / Fehlalarme**.

| Serie | Codec | Bewegungsresiduen | Überhöhte Schritte | Ausgelassene Originale | Schnitte |
| --- | --- | --- | --- | --- | --- |
| Phase 1 | FFV1 | 90 / 2128 / 7 | 90 / 1506 / 7 | 48 / 109 / 49 | 24 / 24 / 0 |
| Phase 1 | H.264 hoch | 90 / 2128 / 7 | 90 / 1506 / 7 | 48 / 109 / 49 | 24 / 24 / 0 |
| Phase 1 | H.264 niedrig | 87 / 2128 / 7 | 87 / 1506 / 7 | 46 / 109 / 48 | 24 / 24 / 0 |
| Unabhängig | FFV1 | 17 / 228 / 2 | 17 / 138 / 2 | 5 / 18 / 14 | 4 / 4 / 0 |
| Unabhängig | H.264 hoch | 17 / 228 / 2 | 17 / 138 / 2 | 5 / 18 / 14 | 4 / 4 / 0 |
| Unabhängig | H.264 niedrig | 17 / 228 / 2 | 17 / 138 / 2 | 5 / 18 / 14 | 4 / 4 / 0 |

Die schwache Abdeckung großer Bewegungsresiduen und ausgelassener
Originale begrenzt die automatische Rekonstruktion jenseits der
tatsächlich bestätigten Wiederholungspositionen. Die Pläne behandeln
einen vermuteten Gap als Diagnose. Dazu kommen durch Kompression
oder schwache lokale Bewegung übersehene Kopien und Schnitte, die
bei weniger deutlichem Kontrast unklar bleiben können.

### Latente Aufnahmezeiten

Die optionalen CFR-Pläne weisen die sanierten Raster für T02 und
T03 aus. Die folgenden Werte sind Fehler verglichen mit der erzeugten
Original-PTS. Die Modellspalte betrachtet ausschließlich vom
CFR-Modell zeitlich geschätzte beibehaltene Anker.

| Fall | Codec | CFR-Plan | Native Zeit p95 ms | Schätzung gesamt p95 ms | CFR-Modell p95 / max. ms |
| --- | --- | --- | --- | --- | --- |
| T02 | FFV1 | 25 | 16,31 | 15,05 | 0,00 / 0,00 |
| T02 | H.264 hoch | 25 | 16,31 | 15,05 | 0,00 / 0,00 |
| T02 | H.264 niedrig | 25 | 16,31 | 15,05 | 0,00 / 0,00 |
| T03 | FFV1 | 24000/1001 | 16,68 | 16,68 | 2,61 / 2,61 |
| T03 | H.264 hoch | 24000/1001 | 16,68 | 16,68 | 2,61 / 2,61 |
| T03 | H.264 niedrig | 24000/1001 | 16,68 | 16,68 | 2,61 / 2,61 |

- H02 FFV1 · Fehlermedian 8,22 ms und Maximum 35,02 ms.
- H03 FFV1 · Fehlermedian 11,45 ms und Maximum 25,02 ms.
- H04 FFV1 · Fehlermedian 0,00 ms und Maximum 33,37 ms.

Bei H02 und H03 fehlen belastbare globale Aufnahmezeitmodelle.
Bei H04 verschieben die zwei Fehlklassifikationen einzelne geschätzte
Aufnahmezeiten. Der Prüfen-Status hält die Ausgabe-PTS dennoch exakt.

## CPU-Messung und Prüfnachweise

Wall-Time und Spitzen-RSS wurden mit GNU `time` pro Verfahren
gemessen. Die RSS-Spalte zeigt den größten Einzelprozesswert.
Die Serien liefen teilweise gleichzeitig auf einem AMD Ryzen 9 7950X.
Die Messung gilt für die verwendeten 1080p-Clips mit FFmpeg 8.0.1,
Python 3.14.4, NumPy 2.3.5 und OpenCV 5.1.0.

| Serie | Methode | Wall-Median s | Wall-Spanne s | User-CPU-Median s | RSS max. MiB |
| --- | --- | --- | --- | --- | --- |
| Phase 1 | Phase 1 | 2,63 | 2,17–3,12 | 6,74 | 122,58 |
| Phase 1 | mpdecimate | 2,08 | 1,80–2,99 | 10,20 | 220,55 |
| Phase 1 | Phase 2 | 2,49 | 1,76–3,91 | 5,91 | 124,64 |
| Unabhängig | Phase 1 | 1,17 | 1,00–1,38 | 3,83 | 125,43 |
| Unabhängig | mpdecimate | 0,99 | 0,78–1,55 | 4,48 | 222,44 |
| Unabhängig | Phase 2 | 1,12 | 0,93–1,73 | 3,55 | 126,17 |

Der optionale GPU-Vergleich wurde nicht gemessen. Die lokale
GPU-Abfrage scheiterte an der Treiberkommunikation. Der Analysator
und sämtliche Benchmarks liefen auf der CPU.

| Prüfung | Lokaler Bericht unter `test-work/reports/` |
| --- | --- |
| 24 Phase-1-Kodierungen mit drei Detektoren und Zeitplänen | `5e4d2cda95bc483fa7763cf1d9703a03/00-results.json` |
| 12 unabhängige Kodierungen mit drei Detektoren und Zeitplänen | `d6dec1f6f5c04544bdffc665888d734a/00-results.json` |
| Gezielte Wiederholung T02/T04 mit VFR-Vertragstest ab PTS 11 s | `c1d1a570c256493dacef9be33218d90e/00-results.json` |

Die erste Fassung des isolierten Zeitachsentests erwartete irrtümlich
einen Interpolationsauftrag direkt an einem geschützten Randanker.
Der Plan lehnte ihn ab. Nach Korrektur der Testerwartung bestand die
Prüfung. Das Verhalten des Detektors und des Plans blieb unverändert.
Beide Medienvergleichsläufe und der erneute Vertragstest waren
erfolgreich. Die Pushes der Phase-1-Basis und des Detektorstands wurden
verifiziert.
