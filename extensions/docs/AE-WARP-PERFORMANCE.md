# Abgeschlossene einfache Stufe; Funktionalität hat Vorrang (24.10.2026)

**Neue Funktionen vor Performanceoptimierung.** NanoTank akzeptiert längere Exporte.
Keine weiteren Thread-Benchmarkreihen, CUDA-Arbeit oder aufwendigen Performance-
Experimente. Die zuletzt angefragte Untersuchung von 8/16/24/32 Threads wurde
aufgrund der ausdrücklichen Prioritätsänderung **nicht begonnen**. Produktion
bleibt bei acht MLT-Zeilenslices; keine neuen Einstellungen dafür.

Zwei einfache Änderungen einzeln abgeschlossen:

1. Low/High-Mipmapzeiger, Mix/1-Mix und Skalierung als Sample-Metadaten einmal
   je Frame vorberechnen. Danach alle 182 eingefrorenen RGBA-Frames bytegleich.
2. fmod nur außerhalb der ersten positiven Spiegelperiode aufrufen; die
   ursprüngliche Additions-/Reflexions-/Subtraktionsfolge bleibt erhalten.
   Bildzentrum/Halbgrößen und identische Koordinatensummen vorberechnen bzw.
   zwischen Low/High-Taps wiederverwenden. Danach erneut alle 182 Frames bytegleich.

Keine reziproken Näherungen, kein Fast-Math, keine Änderung an 48 Samples,
Shutter, Kurven, Presets, Linse, Alpha oder Mipmaps. Referenzdateien/Hashes erhalten.

Ergänzende kleine Messung: derselbe extreme-A-Frame vor Schnitt bei 30 FPS,
540p/1080p/4K, drei Wiederholungen, Median, explizit acht Poolthreads. Beide
Implementierungen vor jeder Messung aufgewärmt. Kein Decoder/GUI/Encoder,
keine Aussage über durchschnittliche Exportdauer oder interaktive FPS.

| Stufe | Auflösung | Referenz ms | Kandidat ms | Referenz CPU-s | Kandidat CPU-s |
|---|---|---:|---:|---:|---:|
| 1 | 960×540 | 92.58 | 91.12 | 0.695 | 0.691 |
| 1 | 1920×1080 | 364.82 | 359.01 | 2.784 | 2.774 |
| 1 | 3840×2160 | 1466.74 | 1464.20 | 11.047 | 11.059 |
| 2 | 960×540 | 96.57 | 62.06 | 0.701 | 0.408 |
| 2 | 1920×1080 | 363.96 | 206.55 | 2.783 | 1.545 |
| 2 | 3840×2160 | 1462.80 | 859.89 | 11.038 | 6.242 |

Die erste Stufe bringt nur etwa 0–2 %, die zweite insgesamt etwa 36–43 % kürzere
Kernel-Wandzeit in dieser Stichprobe. Keine Threadskalierung/Synchronisations-
Kostenanalyse durchgeführt. Rohdaten: build/ae-warp-opt-stage{1,2}/measurements.json,
Vertragslogs contract.log; Zusammenfassung build/ae-warp-opt-summary.json.

Danach funktionale Absicherung und Review-AppImage abgeschlossen; aktuelle
Nachweise und Benutzeranleitung in USER-REVIEW.md, STATUS.md und SESSION-HANDOFF.md.
Die folgenden Abschnitte dokumentieren die frühere Analyse und den inzwischen
zurückgestellten weitergehenden Plan, keine Aufforderung ihn jetzt auszuführen.

---

# AE-Warp: erste Performanceanalyse und begrenzter Plan

Stand 24.10.2026. NanoTank hat den nativen extreme-Export mit eigenen bewegten
Clips visuell abgenommen. Diese Bildwirkung ist verbindlich. In dieser Runde
wurde **keine Performanceoptimierung des Renderers** vorgenommen.

## Referenz und Messaufbau

Eingefrorene native Renderquelle und Header: `extensions/tests/approved-warp-v2/`,
SHA-256 und Presetwerte in `manifest.json`. Der Testbuild kontrolliert die Hashes.
`approved_warp_reference.c` kompiliert die Originalquelle mit anderem Symbol;
keine automatische Aktualisierung der Referenz aus dem Kandidaten.
Zusätzlich lokale Modul-/Testbinärkopie und vorhandene Review-Ergebnisse:
`build/ae-warp-approved-20261024/`, lokale Prüfsummen `sha256.json`.
Keine privaten Nutzerclips kopiert oder veröffentlicht.

Ryzen 9 7950X, 32 logische CPUs, Linux/MLT 7.36.1, C -O2 ohne Fast-Math,
bis zu acht MLT-Zeilenslices. Deterministisches strukturiertes opakes RGBA8.
Gemessen wird ein aufwendiger **A-Frame unmittelbar vor dem Schnitt**, extreme,
48 Samples, Dauer ungefähr 0,867 s: 22/26/52 Frames bei 25/30/60 FPS.
Wandzeit umfasst Pyramidenaufbau, Transform/Lens-Sampling und Freigaben.
CPU-Zeit summiert alle Threads. Kein Decoder, Audio, GUI, GPU oder Encoder.

Je Kombination eine erste Stichprobe, kein Mittelwert, keine Varianz und kein
Durchschnitt über die gesamte Transition. Der eingefrorene Renderer läuft im
selben Prozess zuerst und wärmt den Workerpool; die Tabelle zeigt danach den
aktuellen unveränderten Renderer. Unterschiede zu den Referenzzeiten sind
**kein Optimierungsgewinn**. Jeder gemessene Frame ist bytegleich zur Referenz.

| Auflösung | FPS | ms/Frame (Wandzeit) | CPU-s/Frame | Echtzeitbudget ms |
|---|---:|---:|---:|---:|
| 960×540 | 25 | 99.4 | 0.715 | 40.0 |
| 960×540 | 30 | 97.8 | 0.706 | 33.3 |
| 960×540 | 60 | 94.9 | 0.705 | 16.7 |
| 1920×1080 | 25 | 375.5 | 2.792 | 40.0 |
| 1920×1080 | 30 | 382.7 | 2.828 | 33.3 |
| 1920×1080 | 60 | 374.2 | 2.777 | 16.7 |
| 3840×2160 | 25 | 1479.2 | 11.086 | 40.0 |
| 3840×2160 | 30 | 1495.8 | 11.132 | 33.3 |
| 3840×2160 | 60 | 1480.3 | 11.062 | 16.7 |

Diese schweren Einzelbilder sind auf diesem Rechner deutlich außerhalb der
Echtzeitbudgets. FPS verändert hier die Kurvenposition/Übergangslänge, aber nicht
die feste Samplezahl; Pixelzahl dominiert die Kosten. Daraus keine interaktive
Vorschau-FPS oder vollständige Exportdauer ableiten.

## Eingrenzung der Kosten

Eine ausschließlich unter `build/ae-warp-performance/profile_warp_v2.c` erzeugte
Messkopie setzt Zeitmarken zwischen Pyramide, Parametern und Pixelkernel; der
Produktionsrenderer bleibt unverändert. Auch die Messkopie ist bytegleich.

| Auflösung / 30 FPS | Pyramide ms | Parameter ms | Pixelkernel ms |
|---|---:|---:|---:|
| 960×540 | 5,105 | 0,009 | 92,776 |
| 1920×1080 | 20,752 | 0,014 | 356,157 |
| 3840×2160 | 84,658 | 0,014 | 1380,860 |

Bei 1080p entfallen etwa 94,5 % Wandzeit und 99,3 % CPU-Arbeit auf den Pixelkernel.
Dort werden pro Pixel 48 Samples mit einer oder zwei bilinearen Mipmap-Abtastungen
berechnet, inklusive Koordinatenbegrenzung/-spiegelung. Low/High-Level, Mixwert,
Levelgrößen und weitere Sampledaten werden wiederholt ausgewertet. Der zeitliche
Kurvenaufbau ist gegenüber diesem Loop vernachlässigbar. Die Lens-Projektion
wird bereits nur einmal je Pixel berechnet. Speicheroptimierung der Pyramide
allein kann den dominierenden Kernelaufwand nicht lösen.

## Begrenzter nächster Optimierungsplan

1. Messbasis auf wiederholte Läufe, mehrere Phasen vor/nach Schnitt, alle drei
   Presets und ausgewählte Custom-Werte erweitern. 25/30/50/60 FPS, 540p/HD/4K;
   Kernel und echten Decoder-/Exportpfad getrennt ausweisen.
2. Zuerst ausschließlich samplekonstante Metadaten (Levelzeiger, Low/High, Mix,
   Größen) vor den Pixel-Loop ziehen. Gleiche arithmetische Auswertungsreihenfolge
   erhalten; keine reziproken Näherungen oder neuen Compiler-Matheflags.
3. Danach getrennt einen exakt geprüften Koordinatenpfad für bereits im Bild
   liegende Taps untersuchen, der unnötiges fmod vermeidet. Halb-Pixel-/Spiegel-
   Grenzfälle und Alpha besonders prüfen. Nur bei nachgewiesener Bildgleichheit
   übernehmen; sonst zurückstellen und Abweichungen ausdrücklich dokumentieren.
4. Opake Quellkonversion und Vektorisierung erst anschließend untersuchen;
   allgemeiner Premultiplied-Alpha-Pfad bleibt Referenz. Pyramidenpuffer-/Thread-
   Tuning nur bei weiterem Messbeleg. Kein globaler Cache ohne eigenes Konzept.

Nach **jeder** Änderung: vollständige RGBA-Frames gegen die eingefrorene native
Version vergleichen, zunächst Bytegleichheit verlangen, dann denselben Benchmark
wiederholen. Kein Herausmitteln von Pixelabweichungen. `warp_contract` deckt
reference, gentle, extreme, Custom mit Alpha/clamp/asymmetrischem Switch sowie
Altprojektmigration ab. Auf hohe Auflösungen, Rand-/Kurz-/Seekfälle ausweiten,
bevor größere Optimierungen akzeptiert werden.

Unverhandelbar: 48 Shutter-Samples, Presetwerte, Kurven, FOV, Shutter-Phase,
B-Key-Vorlauf, Mipmap- und bilineare Qualität bleiben erhalten. Keine versteckte
Reduktion von Blur, Warp oder Auflösung. Nach der begrenzten Optimierungsphase:
volle Regression, Sanitizer/Speicher, reale Video-/Audioexporte und JobQueue,
Speichern/Laden/Undo/Redo sowie AppImage/CI. Kein Merge ohne NanoTanks Freigabe.

## Tatsächliche Prüfungen dieser Runde

- Eingefrorene Referenzhashes geprüft, V2-Renderquelle unverändert.
- Sieben native Fälle × alle 26 bewegten RGBA-Frames (65×37) bytegleich:
  neue Defaults, gentle, extreme, Custom, drei alte Property-Konstellationen.
- Alle neun HD-/4K-/FPS-Messframes ebenfalls bytegleich zur Referenz.
- Gezielte CTests 3/3 bestanden: Warp-Vertrag, Transition-Auswahl, echter
  Playlistgraph einschließlich V1→V2-Migration, Audio-Serviceidentität,
  Undo/Redo, altem XML-Laden und erneutem Speichern/Laden der aufgelösten Werte.
- Fokussierter echter Shotcut-UI-Test erfolgreich, frischer Marker unter
  `appdata/warp-ui-9nm1z3ke/project.mlt.warp-passed`: kein Versionsdropdown,
  keine alten Regler, Presets/Custom, Werte/Undo/Redo, Save/Reopen und Vorschau.
- Keine große Regression oder AppImage gestartet. Alte V1-Pixeltests erwarten
  bewusst aufgegebene Bildwirkung und sind nicht mehr am Produktionsdienst
  registriert; Quellen bleiben als historischer Nachweis. Sie sind keine neuen
  V2-Regressionstests. Auch render.py/visual.py/benchmark.py enthalten alte
  Parameterannahmen: vor der großen Matrix auf den neuen Vertrag umstellen,
  nicht unverändert als gültige V2-Regression ausgeben. Die breite neue Matrix
  steht ausdrücklich noch aus.

Lokale Rohdaten: `build/ae-warp-performance/initial.json`, `profile.log`;
Befehle: `build/local/extensions/extension_warp_benchmark WIDTH HEIGHT FPS`.
Tests: `ctest --test-dir build/local -R 'extension_(warp_contract|transition|graph)$' --output-on-failure`.
Logs: `build/ae-warp-single-{contract,ctest,install}.log`.
