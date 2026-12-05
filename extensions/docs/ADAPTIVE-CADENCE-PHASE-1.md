# Adaptive Frame Cadence · Phase 1

Copyright (C) 2026 NanoTank.

Der verbindliche Git-Snapshot für Vergleichs- und Regressionstests ist
`992d2a2b798688f35c28d333b61cf5fc65528610` auf
`origin/feature/adaptive-cadence-phase1`. Der Snapshot umfasst diesen
Prüfstand, seine Messergebnisse und die Git-Strategie des Projekts.

## Lokale Reproduktion

Der Referenzgenerator benötigt Linux, FFmpeg/ffprobe mit FFV1, libx264 und
AAC, GNU `time` sowie Python 3.11 oder neuer mit Pillow. Die Auswertung nutzt NumPy. Für den
Adaptive-Cadence-Prototyp wird zusätzlich eine vorhandene lokale
Python-Umgebung mit OpenCV und NumPy benötigt. Mit
`--baseline-python /pfad/zur/lokalen/venv/bin/python` lässt sich ihr Interpreter
auswählen. `--method input --method fps --method mpdecimate` führt
die Medienvergleiche ohne OpenCV aus.

```bash
python3 -B extensions/tests/cadence_phase1/corpus.py \
  --export-fixtures build/adaptive-cadence-fixtures

python3 -B extensions/tests/adaptive_cadence_phase1.py \
  --corpus build/adaptive-cadence-fixtures
```

Der Exportpfad muss neu sein. Die Referenzen, Testclips und Ground Truth werden
dort als dauerhaft nutzbarer Prüfdatensatz abgelegt. Ohne `--corpus` erzeugt der
Benchmark seine Eingaben selbst. `--case T06`, `--variant lossless` und weitere
wiederholbare Auswahloptionen verkürzen einzelne Regressionen. Automatische
Läufe verwenden `Workspace` unter `test-work/adaptive-cadence/` und räumen bei
`success()` ihre Arbeitsdaten auf. Die ausgegebene Lauf-ID verweist auf
`test-work/reports/<lauf-id>/00-results.json` und die Detailberichte. Fehlgeschlagene
Läufe behalten ihre Diagnose.

Eine Phase-2-Implementierung erhält nur den Clip aus `media/`. Der Tester
liest die Manifest- und Ground-Truth-Dateien nach der Verarbeitung. Eine
JSON-Liste mit nullbasierten Befundindizes bezeichnet jeweils das Paar
`[i-1, i]`. Die tatsächliche Reparaturdatei und die Liste lassen sich unabhängig
bewerten. Der Zielvertrag für eine externe Reparatur ist 1920 × 1080 bei
CFR 30000/1001. Für den Pixelfehler wird die Ausgabe in YUV 4:2:0 verglichen.

```bash
python3 -B extensions/tests/adaptive_cadence_phase1.py \
  --corpus build/adaptive-cadence-fixtures --case T06 --variant low \
  --candidate /tmp/repaired.nut --detections /tmp/detections.json
```

## Material und Messvertrag

- Alle Bilder haben 1920 × 1080 Pixel. Die Szene umfasst 20 s mit vier
  Einstellungen, horizontaler und vertikaler Bewegung, einem rotierenden
  Rechteck, kontinuierlicher Beschleunigung und zwei Kameraschwenks über
  texturierte Flächen. Vier bewusst eingefrorene Bewegungsphasen enthalten
  auch einen kurzen Hold von 160 ms. Drei harte Schnitte liegen bei 5, 10 und
  15 s. Acht optische Blitze sind mit hörbaren Tonbursts bei 1, 4, 6, 9,
  11, 14, 16 und 19 s gekoppelt.
- Ein Szenentakt von 120.000 Hz stellt die Test-PTS ganzzahlig dar. Der
  Generator wertet die kontinuierliche Szene separat bei 120, 25, 24,
  24000/1001, 30000/1001 fps und an den VFR-PTS aus. Die Referenzen bleiben
  FFV1/PCM in NUT. Die H.264/AAC-Versionen in MP4 behalten jede Präsentationszeit.
  Die hohe Variante verwendet 8 Mbit/s mit CBR-Füllung, die niedrige Variante
  ein VBV-Limit von 550 kbit/s. Der H.264-Encoder arbeitet mit einem Thread.
  Bitraten, Containerzeiten und SHA-256 stehen im
  Manifest.
- Die Ground Truth enthält die Original-ID und deren PTS, den Ziel-PTS, die
  Original- und Idealpose, bewusst gesetzte Haltephasen, Schnitte und
  Audio-Samplepositionen. Für jeden `fps`-Schritt liest der Generator
  FFmpegs tatsächliche Eingabe- und Ausgabewahl. `showinfo` verifiziert
  Prüfsummen der dekodierten Pixelebenen auf beiden Seiten, `ffprobe` die exakten PTS. T08
  komponiert die drei Zuordnungen bis zur 25-fps-Original-ID. Das Manifest
  ordnet alle Codecvarianten derselben Ground Truth zu.
- Rohkopien behalten die ursprüngliche Sample-ID. Kopien innerhalb einer
  in Quelle und Ziel deckungsgleichen natürlichen Haltephase werden beim
  Detektorscore als natürliche Wiederholungen gewertet. Der JSON-Bericht
  weist echte Treffer, übersehene künstliche Wiederholungen sowie
  Fehlalarme in Haltephasen und außerhalb davon separat aus.
- Die Reparaturmessung verfolgt die markierten Objektzentren in den
  **dekodierten** Bildern und vergleicht sie mit den analytischen
  Positionen. Bei der Sprungmetrik kalibriert die unabhängige Referenz
  denselben Tracker, um Einflüsse durch Rasterung und teilweise
  Überdeckung zu mindern. Ein Übergang zählt bei einem
  Verschiebungsresiduum über 3 px für mindestens ein Objekt. Schnitte
  sind ausgenommen. Der Benchmark protokolliert auch unkorrigierte
  Residuen und fehlende Objektmessungen. Die
  Vollbild-Pixelabweichung über Y/U/V wird als RMSE und PSNR nur für
  übereinstimmende PTS ausgewiesen.
- `ffprobe` erfasst je Datei die nativen PTS, Intervallhäufigkeit und
  Dauer von Bild-, Tonspur und Container. Für jeden Cue werden Bildbeginn
  und Tonbeginn aus dem dekodierten Signal ermittelt. Der lokale
  A/V-Fehler zieht die Quantisierung des idealen Bildrasters ab. Global
  werden Median, Drift und die Differenz zwischen letztem und erstem
  Marker ausgewiesen. AAC-Trackdauer und dekodierte Samples werden
  getrennt ausgewiesen. GNU `time` erfasst Wall-Time, User/System-CPU
  und Spitzen-RSS pro Verarbeitungsschritt. Alle Vergleiche laufen
  auf der CPU und benötigen keinen VRAM.

## Bestandsanalyse

| Eigenschaft | Adaptiver Prototyp `6c876226` | Vorhandener FrameRepair-Worker |
| --- | --- | --- |
| CFR | Sequenzielles natives Decoding; schätzt aus periodischen Wiederholungen die Dichte verschiedener Bilder. | Automatik qualifiziert durchgängige 2er-/5er-Zyklen bei fest vorgegebenen Eingaberaten. |
| VFR | Liest native PTS und bewertet Zeitabstände; Periodensuche erfolgt in Frameindizes. | Automatik für VFR-Diagnose; separater Inspektor bietet explizit geplante Entnahmen und geprüfte VFR-Dateiausgabe für qualifizierte Quellen. Der MLT-Reimport kann Frames auf dem festen Projektraster vorziehen. |
| Lokal und wechselnd | Optischer Fluss, lokaler Blockunterschied, Umgebungsfenster und periodische Segmente; neue Phasen und Perioden sind möglich. | Paarvergleich und Szenenmetriken; reguläre Automatik verlangt ein global konsistentes Muster. |
| Nicht periodisch | Isolierte visuelle Befunde sind möglich; Vorhersagen benötigen belastbare Wiederholungsmuster und können wechselnde Abstände verfehlen. | Paarindikatoren und Einzelentscheidungen im Inspektor. Vollautomatische Freigabe erfordert einen regelmäßigen Zyklus. |
| Interpolation | Analyse, Vorschauen und Befundlisten. | Bildentnahme mit neuem CFR-Raster oder VFR-Haltezeiten. Fehlende Bewegungsbilder werden nicht rekonstruiert. |
| Stillstände und Schnitte | Heuristiken für ruhige Phasen, Richtungswechsel und Schnittschwellen. Bewegung nur kleiner Objekte oder Kompressionsreste erschweren die Einordnung. | Strenge Anforderungen an Bewegungsanteil und Muster; der Inspektor schützt Stillstand und Schnittnähe bei standardmäßigen Entscheidungen. |
| Dauer und A/V | Zeitstempelbefunde für die Quellvideospur; keine Ausgabe und damit kein A/V-Reparaturwert. | Datei-Reparatur validiert Dauer und PCM bzw. für qualifizierte VFR-MP4-Dateien auch AAC einschließlich Paket-/Sampleprüfung. |

## Messergebnisse

FFmpeg 8.0.1, Python 3.14.4, Pillow 12.1.1, NumPy 2.3.5 und OpenCV 5.1.0.
Für die Erkennung steht jede Vierergruppe für **Treffer / übersehen /
Fehlalarm in natürlicher Haltephase / sonstiger Fehlalarm**. Der Prototyp
kombiniert visuell bestätigte Befunde und vorhergesagte Positionen.
`mpdecimate` meldet die Bildpositionen, die es vor der CFR-Rekonstruktion
verwirft. `fps` liefert eine Vergleichsausgabe ohne Detektor.

### Verlustfreie Eingaben

| Fall | Eingabe · Bilder | Künstlich / natürlich / Originale ausgelassen | Prototyp | mpdecimate |
| --- | --- | ---: | ---: | ---: |
| T01 | CFR 25 · 500 | 0 / 71 / 0 | 0 / 0 / 3 / 1 | 0 / 0 / 71 / 1 |
| T02 | 25 → 29,97 · 599 | 84 / 86 / 0 | 66 / 18 / 4 / 0 | 84 / 0 / 86 / 1 |
| T03 | 23,976 → 29,97 · 600 | 103 / 85 / 0 | 82 / 21 / 13 / 0 | 103 / 0 / 85 / 1 |
| T04 | VFR 20–30 · 496 | 0 / 74 / 0 | 0 / 0 / 4 / 0 | 0 / 0 / 74 / 0 |
| T05 | T04 → 29,97 · 599 | 90 / 87 / 0 | 64 / 26 / 4 / 0 | 90 / 0 / 87 / 0 |
| T06 | VFR 15–40 → 29,97 · 599 | 137 / 86 / 29 | 81 / 56 / 5 / 1 | 137 / 0 / 86 / 1 |
| T07 | CFR 29,97 · 600 | 0 / 87 / 0 | 0 / 0 / 4 / 0 | 0 / 0 / 87 / 1 |
| T08 | 25 → 29,97 → 24 → 29,97 · 599 | 152 / 86 / 80 | 94 / 58 / 4 / 0 | 152 / 0 / 86 / 1 |

Bei T04 misst `ffprobe` neun verschiedene Abstände bei 33,33–50,00 ms.
Für die 469 Originalbilder von T06 beträgt die Spanne 25,00–66,67 ms.
T01, T04 und T07 stimmen verlustfrei bei sämtlichen nativen PTS mit den
direkt gerenderten Referenzbildern überein. T08 lässt 80 Original-IDs beim
Zwischenschritt auf 24 fps aus.

Die folgende Tabelle vergleicht **Eingabe / fps / mpdecimate + fps**.
Die letzten vier Spalten beschreiben die Ausgabe von `mpdecimate + fps`.
`Δ Video` bezieht sich auf das mathematische Zielraster und `A/V max.`
auf den betragsgrößten gitterbereinigten Cue-Fehler.

| Fall | Sprünge Eingang / fps / mp+fps | Künstliche Kopien fps / mp+fps | Positionsfehler Ø px | PSNR dB | Δ Video ms | A/V max. ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| T01 | 0 / 410 / 410 | 84 / 85 | 3,75 | 36,93 | −33,37 | 33,51 |
| T02 | 410 / 410 / 410 | 84 / 85 | 3,75 | 36,93 | −33,37 | 33,51 |
| T03 | 452 / 452 / 451 | 103 / 103 | 4,35 | 36,67 | 0 | 0,19 |
| T04 | 0 / 423 / 423 | 90 / 90 | 4,37 | 35,70 | −33,37 | 33,20 |
| T05 | 423 / 423 / 423 | 90 / 90 | 4,37 | 35,70 | −33,37 | 33,20 |
| T06 | 457 / 457 / 457 | 137 / 138 | 5,22 | 32,62 | −33,37 | 33,20 |
| T07 | 0 / 0 / 0 | 0 / 1 | 1,52 | 63,47 | 0 | 0,19 |
| T08 | 446 / 446 / 446 | 152 / 153 | 5,17 | 35,47 | −33,37 | 33,51 |

### H.264/AAC-Eingaben

Die gemessene Videobitrate beträgt 7,958–7,961 Mbit/s in der hohen und
535–538 kbit/s in der niedrigen Stufe. Die Reihenfolge der Sprungwerte ist
erneut **Eingabe / fps / mpdecimate + fps**.

| Fall | Hoch Prototyp | Hoch mpdecimate | Hoch Sprünge | Niedrig Prototyp | Niedrig mpdecimate | Niedrig Sprünge |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| T01 | 0 / 0 / 3 / 1 | 0 / 0 / 71 / 1 | 0 / 410 / 410 | 0 / 0 / 3 / 0 | 0 / 0 / 69 / 0 | 6 / 423 / 423 |
| T02 | 66 / 18 / 4 / 0 | 84 / 0 / 86 / 1 | 410 / 410 / 410 | 57 / 27 / 4 / 0 | 34 / 50 / 77 / 1 | 418 / 418 / 418 |
| T03 | 82 / 21 / 13 / 0 | 103 / 0 / 85 / 1 | 452 / 452 / 451 | 58 / 45 / 7 / 0 | 42 / 61 / 78 / 0 | 453 / 453 / 453 |
| T04 | 0 / 0 / 4 / 0 | 0 / 0 / 74 / 0 | 0 / 423 / 423 | 0 / 0 / 2 / 0 | 0 / 0 / 67 / 0 | 2 / 430 / 430 |
| T05 | 63 / 27 / 4 / 0 | 90 / 0 / 87 / 0 | 423 / 423 / 423 | 29 / 61 / 4 / 0 | 40 / 50 / 79 / 0 | 430 / 430 / 430 |
| T06 | 81 / 56 / 5 / 1 | 137 / 0 / 86 / 1 | 457 / 457 / 457 | 33 / 104 / 3 / 0 | 63 / 74 / 78 / 1 | 457 / 457 / 457 |
| T07 | 0 / 0 / 4 / 0 | 0 / 0 / 87 / 1 | 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 79 / 1 | 4 / 4 / 4 |
| T08 | 94 / 58 / 4 / 0 | 152 / 0 / 86 / 1 | 445 / 445 / 445 | 58 / 94 / 5 / 0 | 69 / 83 / 79 / 0 | 449 / 449 / 449 |

Bei niedriger Bitrate fallen die Treffer des Prototyps auf 235 von 566
und die von `mpdecimate` auf 248 von 566. `mpdecimate` markiert dabei
zusätzlich 606 natürliche Wiederholungen. Die drei sauberen Kontrollfälle
T01, T04 und T07 ergeben in der niedrigen Stufe 6, 2 und 4
Sprungmessungen. Diese Kontrollwerte zeigen den Einfluss von Kompression
und Tracking auf die 3-px-Schwelle. Die Cue-Paare sind in allen
24 Eingaben und 48 Vergleichsausgaben vollständig. Die AAC-Spur hat
eine deklarierte Dauer von 20 s. FFmpeg dekodiert 512 zusätzliche
Samples am Ende, entsprechend 10,667 ms. Der Bericht hält beide Werte
fest, damit Endpadding und Synchronitätsdrift unterscheidbar bleiben.

### Schwächen der vorhandenen Verfahren

- Der Prototyp findet 387 von 566 künstlichen Kopien in den verlustfreien
  Eingaben. Bei T06 fehlen 56 und bei T08 58 Treffer. T05 liefert vier
  zusätzliche Vorhersagen, alle innerhalb natürlicher Haltephasen.
  Bei T06 bringt die Vorhersagestufe einen zusätzlichen Treffer und
  sechs Fehlalarme. Geschätzte Raten aus solchen lokalen Perioden
  beschreiben die Wiederholungsdichte. Eine eindeutige ursprüngliche
  CFR-Rate ist für die beiden VFR-Quellen nicht ableitbar.
- Der Prototyp erkennt alle 24 harten Schnitte der verlustfreien Fälle.
  Im konvertierten Material liegt die beobachtete Schnittphase in T05
  für ein Bild und in T06 für zwei Bilder neben der direkten Referenz.
  Der Prototyp liefert Befunde und Vorschauen. Der automatische
  FrameRepair-Worker qualifiziert 0 von 8 verlustfreien Eingaben für
  die CFR-Reparatur. Seine Hash-Rohbefunde zählen natürliche Halteframes
  mit. Auch der separate VFR-Inspektor erzeugt aus Einzelentscheidungen
  keine neuen Bewegungsbilder.
- `mpdecimate` findet alle 566 verlustfreien künstlichen Kopien und
  verwirft 662 natürliche Wiederholungen sowie sechs weitere Bilder.
  `fps` füllt entstehende Lücken erneut durch Halten. Die
  Bewegungsfehler der betroffenen Clips bleiben damit fast vollständig
  erhalten. T07 bleibt mit reinem `fps` bildidentisch. Nach
  `mpdecimate + fps` hat derselbe saubere Clip bereits eine künstliche
  Kopie.
- T02, T05, T06 und T08 enden im Video nach rund 19,987 s. Die
  600-Frame-Referenz endet nach 20,020 s, der PCM-Ton nach 20,000 s.
  Bei diesen Konvertierungen springt der lokale A/V-Fehler einzelner
  Marker auf etwa 33 ms, obwohl der globale gitterbereinigte Median
  aller verlustfreien Eingaben bei etwa −0,17 ms liegt. Die Messung
  erkennt eine Kontrollverschiebung des Tons um 100 ms mit −100,167 ms
  Median und unveränderter Videospur.

### Laufzeit der verlustfreien Baselines

Wall-Time reicht vom Start des jeweiligen Verfahrens bis zu dessen Bericht
oder Medienausgabe. Die anschließende Qualitätsauswertung ist darin
ausgenommen. Die Werte stammen aus lokalen, teilweise gleichzeitig
laufenden Benchmark-Durchgängen. Spitzen-RSS bezeichnet den größten
gemeldeten Einzelprozesswert.

| Verfahren | Wall-Time Median (Spanne) | User-CPU Median | Spitzen-RSS max. |
| --- | ---: | ---: | ---: |
| Adaptiver Prototyp | 2,70 s (2,46–2,98) | 7,83 s | 93,7 MiB |
| FrameRepair-Analyse | 21,54 s (17,53–23,81) | 26,41 s | 142,2 MiB |
| FFmpeg fps | 2,49 s (1,86–3,22) | 12,13 s | 190,1 MiB |
| mpdecimate + fps | 2,66 s (2,13–3,15) | 12,57 s | 189,9 MiB |

## Architektur für Phase 2

1. **Native Zeitachse und lokale Evidenz.** Dekodierte Frames als
   geordnete Ereignisse mit rationalen PTS, Haltedauer, Bildidentität,
   Schnittgrenzen und Bewegungskontext führen. Exakte Gleichheit,
   Kompressionsähnlichkeit, lokale Bewegung, Zeitlücken und
   Musterwahrscheinlichkeit getrennt speichern. Perioden dienen als
   Evidenz für einen Abschnitt. Bei T05 und T06 müssen wechselnde und
   nicht periodische Intervalle ohne globale Ursprungsrate erklärbar
   bleiben.
2. **Konservativer Entscheidungsplan pro Einstellung.** Haltephasen
   und Schnittgrenzen schützen. Unsichere oder widersprüchliche
   Zeitpunkte kennzeichnen, statt diese automatisch zu entfernen.
   Reparaturplan mit Quellankern, Ziel-PTS, Entscheidung und
   Konfidenz maschinenlesbar ausgeben. Die stark unterschiedliche Bilanz
   der Vorhersagen in T05, T06 und T08 rechtfertigt eine getrennte
   Freigabe visueller Befunde und nur periodisch gestützter Vermutungen.
3. **Zeitbasierte Rekonstruktion.** Für einen Ziel-PTS zwischen
   unterschiedlichen, zuverlässig zugeordneten Ankern derselben
   Einstellung den Interpolationsfaktor aus der tatsächlichen Zeitspanne
   berechnen. Bekannte Originale direkt verwenden und natürliche
   Stillstände in ihrer Dauer erhalten. In T06 und T08 fehlen echte
   Bewegungsbilder. Interpolation ist dort eine Schätzung, deren
   Positions- und Pixelfehler gegen die unabhängigen Referenzen geprüft
   werden. Ein lokaler GPU-Backendversuch kann RIFE mit frei wählbarem
   Zwischenzeitpunkt prüfen. Inferenz auf begrenzten Framefenstern und
   Messung des VRAM-Peaks qualifizieren den Betrieb innerhalb von 12 GB.
4. **Dauer und Audio als eigenes Ausgabekriterium.** Videoraster
   und Clipende ausdrücklich festlegen. Audio anhand seiner Sampleuhr
   durchreichen und die Containerregeln für AAC-Priming und Endpadding
   prüfen. Alle Cue-Abweichungen sowie Video-/Audioende vor einer
   Übernahme verifizieren. Die Dateiausgabe und den späteren
   MLT-Reimport separat messen.
5. **Freigabe mit den drei Codecstufen.** Phase 2 muss bei den
   betroffenen Fällen sowohl künstliche Kopien als auch geometrische
   Fehler reduzieren. Die sauberen Kontrollfälle müssen ihre
   beabsichtigten Holds, Schnitte und A/V-Positionen erhalten.
   Trefferzahlen der Analyse, Qualität der tatsächlichen Ausgabe und
   Ressourcen der CPU- bzw. GPU-Verarbeitung getrennt ausweisen.

## Prüfnachweise

| Lauf | Lokaler Bericht unter `test-work/reports/` |
| --- | --- |
| Acht FFV1/PCM-Eingaben, beide FFmpeg-Verfahren, adaptiver Prototyp und FrameRepair-Analyse | `028361d9c3334458918aedf9320fc357/00-results.json` |
| Acht H.264-Eingaben mit hoher Bitrate, beide FFmpeg-Verfahren und adaptiver Prototyp | `f5c256cfef154b3aad688db7a7d715eb/00-results.json` |
| Acht H.264-Eingaben mit niedriger Bitrate, beide FFmpeg-Verfahren und adaptiver Prototyp | `ebf79550c93b40ccbc7c558e4f1098ee/00-results.json` |
| Externe Kandidatenbewertung mit bewusst gesetztem Erkennungstreffer und natürlichem Fehlalarm | `119969b104fc44da9c35b4dc0061f8dd/00-candidate.json` |
| Kontrollton um 100 ms verschoben | `8d10c5d65e59465ca3cb5cad9fae8d12/sync-control.json` |

Alle drei Varianten von T01 und T04 wurden in zwei unabhängigen
Generatorläufen mit jeweils identischer SHA-256 erzeugt. Alle sieben
direkten Referenzrenderings und alle acht FFV1-Testclips des ausgelieferten
Datensatzes stimmen mit dem verlustfreien Messkorpus byteweise überein.
Die automatischen Läufe haben ihre temporären Medien bereinigt.
Der dauerhaft exportierte Datensatz steht lokal unter
`build/adaptive-cadence-fixtures/`. Die Phase-1-Werkzeuge verwenden CPU,
einschließlich der H.264-Erzeugung und sämtlicher Baselines.
