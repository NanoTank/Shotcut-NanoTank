# Phase 2B – finale Paketprüfung und manuelle Abnahme

Copyright (C) 2026 NanoTank.

## Stand und Start

- Branch: `feature/nanotank-cleanup`.
- Phase-2A-Sicherung: `f391f923364668690885aa33dd6276b52103f66b`.
- Autor/Committer: NanoTank, `2279938+NanoTank@users.noreply.github.com`.
- Phase 2B bleibt als überprüfbarer Arbeitsstand uncommitted. Kein Push, Merge
  oder Release. `main`/`origin/main` weiterhin
  `798552b476d584c4889b364e9dc73f4ecb16515d`; kein lokaler `master`.
- Produktive Installation, Einstellungen und Originaldateien unverändert.

Aus dem Repository starten:

```sh
python3 extensions/build/run-cleanup-review.py --phase2b
```

Der Launcher prüft die AppImage-Prüfsumme, extrahiert in einen eigenen
registrierten manuellen Prüfstand und verwendet eigene deutsche Einstellungen,
Appdaten und Caches. Das gespeicherte Prüfprojekt enthält ausschließlich den
synthetischen Originalclip. Clip auswählen → NanoTank Cleanup → FrameRepair →
Bildfolge analysieren → Frame-Inspektor. Er startet keine automatische Reparatur.

Finale Testversion:
`out/cleanup-phase2b/Shotcut-NanoTank-f391f923-wip-ea4d9c07-x86_64.AppImage`

SHA256:
`1a405d2c2ec0781321d1a4dbfdf781b9cacdc8a7307a373930fe4991803f83ae`

Quellmanifest:
`ea4d9c073508a91926fd62ef14a92d861320861976f69e468402158381e49ea9`

Eingebetteter Worker:
`8ddc16763d95d5a0203168ec6993dbde401947c714d5c333f6a3eeedd1b3b079`

Eingebettetes Phase-2B-Modul:
`5ecdd419dd795d09267344e5695412d80549079931aea1f921f026a18282efb6`

`out/cleanup-phase2b/APPIMAGE` und `REVIEW_WORK` zeigen auf diesen finalen Stand.
Ältere Zwischenpakete sind nicht der freizugebende Prüfstand.

## Tatsächlich durchgeführte Prüfungen

| Prüfung | Ergebnis / Beleg |
| --- | --- |
| Phase-2B-Referenzreihe mit aus der finalen AppImage extrahiertem Worker und Modul | **22 Fälle bestanden**; `test-work/framerepair/phase2b-w6ymyyj2/result.json`; Archiv `test-work/reports/cd8656ee67a44db680bd7050ec21e46d/` |
| Phase-2A-Referenzreihe mit denselben eingebetteten Skripten | **21 Fälle bestanden**; `test-work/framerepair/phase2a-6o13qa9b/results.json`; Archiv `test-work/reports/d97d28549b35408a816fc927ada26ace/` |
| Tatsächliche Qt-Oberfläche der finalen AppImage: Inspektor, Bestätigen/Ablehnen, lokale Undo/Redo-/Verwerfen-Entscheidungen, Bereich, Vorschau, AAC-Reparatur, Warnung mit Vorgabe Nein, Schwellenwechsel-Sperre, Abbruch | Bestanden; `test-work/framerepair/gui-yy9af6i4/frame-gui.json`; Archiv `test-work/reports/d81b07ec9fc0472d8d218184dc2d976a/` |
| Bisheriger Phase-2A-Qt-Ablauf im finalen Paket: Analyse, regelmäßige CFR-Reparatur, Vorschau, Abbruch, unverändertes Projekt | Bestanden; `test-work/framerepair/gui-0avt7ycf/frame-gui.json`; Archiv `test-work/reports/cf46450f410c40f4aa1be4defd00f40d/` |
| AspectRepair im finalen Paket, Wiedergabe, Undo/Redo, Speichern/Laden, Diagnoseoberfläche/Details/Kopieren und Exporte | Acht Anamorphie/FPS-Fälle plus H.264/MP4-Widerspruch bestanden; `test-work/cleanup-media/phase1-0c1wob54/`; Archiv `test-work/reports/b2b2b559a5dd48aebb16e8fc5c7778f8/` |
| Vergleich der Phase-1-Rohdiagnosen und Exporte mit abgenommenem Phase-2A-Prüfstand | Neun Diagnosen unverändert nach Normalisierung ausschließlich von Workspace-Pfaden und Erstellungs-/Änderungszeitpunkten; acht Exporte bild-/audiogleich; `test-work/framerepair/phase2b-validation-9_eilqis/result.json`; Archiv `test-work/reports/d67d5b1f26b84fb687f3b472be98adc4/` |
| SpeedZoom/ScrollText/RIFE im gemeinsamen Qt-Projekt des finalen Pakets, aktuelle Abnahme- und Undo-Interaktionen | Bestanden; `test-work/integration/combined-plstgs0x/combined.json`; Archiv `test-work/reports/e8be846de7d54a14bc7fa8e57124b216/`. Bereits qualifizierte RIFE-Ergebnisse wiederverwendet; **kein neuer GPU-Inferenzlauf und kein erneuter gemeinsamer Volltexport** |
| Native unveränderte Erweiterungsmodule | **11/11 CTest bestanden**; `build/framerepair-phase2b-ctest.log` |
| Interne Testartefakt-Cleanup-Schutztests (andere Funktion als Benutzer-Cleanup) | **14/14 bestanden**; `build/framerepair-phase2b-safety14.log`; Archiv `test-work/reports/d898e24aa02543aeb988a51139fec015/` |
| Tatsächliche 4K-Originalanalyse und VFR-Reparatur mit finalem eingebettetem Worker | 32 Frames bei 3840×2160 vollständig untersucht, 17 erhalten einschließlich Endanker, alle nativen Pixelhashes/PTS/Videoende geprüft; `test-work/framerepair/phase2b-4k-8qxx5nik/`; Archiv `test-work/reports/03e135850f0849e7bb63e6f59ce62e67/` |
| Paketidentität | Eingebettete Skripte bytegleich mit Quellen; installiertes Shotcut bytegleich mit extrahiertem Paketbinary; berechnetes Quellmanifest stimmt überein. Paketarchiv `test-work/reports/6d0020734d6241e3aa24d0398e199371/` |

Die neuen 22 Fälle umfassen die sieben Raten 25/30/50/60, 24000/1001,
30000/1001 und 60000/1001; unregelmäßige Duplikate, Einzelduplikat, wechselnde
Kadenzen, AAC/H.264 RGB, einen 60,06-s-AAC-Clip mit Tonmarken, ausdrücklich
experimentelle Entfernung unterschiedlicher Bilder, Standbild, Schnitt,
fehlerfreie Bewegung, VFR-Eingabesperre, veränderbare Near-Schwellen,
H.264/YUV420/AAC, manuell bestätigtes Standbild mit nur zwei verbleibenden
Vorschaubildern und dennoch fünf Vergleichspositionen, falscher Quellenhash,
Sperre gegen neue Container-Zeitrundung und absichtlich fehlerhafte Encoder-
Ausgabe mit verifizierter Nichtveröffentlichung.

Für jede positive Referenzreparatur werden vollständige decodierte RGB-Bilder,
ursprüngliche und neue Framepositionen, **exakte** ursprüngliche PTS, Paket-/
Haltezeiten einschließlich expliziter bzw. impliziter Deklaration, Videoende,
Containerlaufzeit und sämtliche Audiosamples überprüft. Zwei Durchläufe liefern
dieselbe Bild-/Zeit-/Tonzuordnung. Eine byteidentische Containerdatei ist wegen
Muxer-IDs nicht zugesagt. Bestehende Ziele werden abgelehnt. Source-SHA bleibt
unverändert. AAC wird zusätzlich intern paketweise einschließlich Priming/
Discard/PTS/DTS geprüft. Präziser Seek/Trim und erneute Decodierung werden
mit unabhängig decodiertem Ton verglichen; schnelle Seek-Abweichungen werden
separat aufgezeichnet, nicht verdeckt.

4K-Messung mit GNU `time -v`: Analyse 5,97 s, max RSS 253456 KiB; gecachte
Analyse plus vollständige Reparatur/Nachprüfung 2,38 s, max RSS 435496 KiB.
Das ist der größte einzelne Prozess/Kindprozess, **keine** gleichzeitige
Gesamtspeicher-Obergrenze des gesamten Prozessbaums. Kurzer 32-Frame-Smoke auf
diesem Prüfstand, kein allgemeines Performanceversprechen und kein 8K-Test.

## Demonstration und Abnahmebeispiele

Screenshot des tatsächlich getesteten Inspektors:
`test-work/framerepair/gui-yy9af6i4/frame-inspector.png`

Er zeigt Originalbild 11 bei `11/30 s`, Bild-ID K wie Originalbild 10,
„Pixelidentisch“, eine manuell bestätigte Entfernung und beide tatsächlichen
Vergleichsbilder am selben Originalzeitpunkt. Der lokale Verlauf lautet
sinngemäß `… J K K L M …` → `… J K L M …`. Die angezeigte Absicht bleibt
„unklar“, auch wenn die Pixelidentität sicher ist.

Aktuelle mit finalen eingebetteten Skripten erzeugte Galerie:
`test-work/framerepair/gallery2b-3d159d0h/README.md`

| Beispiel | Original | Geprüftes Ergebnis / Erwartung |
| --- | --- | --- |
| Einzelne/unregelmäßige Wiederholungen | `test-work/framerepair/gallery2b-3d159d0h/01_einzelne_unregelmaessige/01_original.mp4` | `02_repariert.mp4` im selben Verzeichnis; Originalpositionen 11, 22, 39, 51, 70, 97 entfernen, alle anderen PTS erhalten |
| Wechselnde Kadenzen | `test-work/framerepair/gallery2b-3d159d0h/02_wechselnde_kadenzen/01_original.mp4` | `02_repariert.mp4` im selben Verzeichnis; zunächst 2er-, dann 5er-Muster, dann volle Bewegung; vollständige Sollpositionen in `soll.json` |
| Bewusstes Standbild zwischen bewegten Abschnitten | `test-work/framerepair/gallery2b-3d159d0h/03_standbild_und_bewegung/01_original.mp4` | Keine Datei als notwendige Reparatur ausgegeben; gehaltene Mitte absichtlich nicht entfernen. „Absicht nicht entscheidbar“ beachten |

Alle Originale: 640×360, 30-fps-Eingaberaster, 4 Sekunden, verlustfreies H.264
mit AAC-Ton. Bewegungsbildzähler, bewegter Ball, Bild-/Tonmarken stammen aus der
bereits abgenommenen Galerie. Die Quellen wurden anhand einer unabhängigen
vorherigen 30-fps-Referenz aufgebaut und die decodierten nativen YUV-Bilder
jeder erfolgreichen Reparatur gegen deren Soll-IDs geprüft. Keine unnötige
Neuentwicklung von Produktfunktionen für die Galerie.

Pro Beispiel: `analyse.json`, `03_entscheidungen.json`, `soll.json`; pro
Reparatur zusätzlich `*.frames.jsonl` und `*.framerepair.json`. `result.json`
und `SHA256SUMS.json` im Galerieverzeichnis dokumentieren Herkunft und Dateien.
Galeriearchiv: `test-work/reports/bdacfa4e71ea41cebbd9f8acb8347ec7/`.

Empfohlene manuelle Prüfung:

1. Original aus dem Prüfprojekt auswählen, analysieren und Inspektor öffnen.
2. Abschnitt/Originalbild 11 anspringen; vor/zurück navigieren, Bild-ID/PTS und
   Begründung prüfen. Einzelbildvergleich ausdrücklich berechnen.
3. Entfernung bestätigen oder ablehnen, Undo/Redo und Verwerfen prüfen.
4. Bereich beschränken, Entscheidungen prüfen, kurzen Testbereich berechnen.
5. Separate Datei erzeugen und Zuordnungsnachweis prüfen. Für unterschiedliche
   Bilder experimentellen Modus bewusst aktivieren; ein Nein darf nichts starten.
6. Das Standbild-Beispiel prüfen: technische Identität ist kein Fehlernachweis.

## Bekannte Grenzen – ausdrücklich kein Bestehen behauptet

- **Exakte MLT-VFR-Präsentation nach Reimport nicht qualifiziert.** Im finalen
  Qt-Test ist bei Projektbild 9 eine vom Original abweichende Bildauswahl
  nachgewiesen, obwohl Datei-PTS, Haltezeiten und Audio stimmen. Das wird als
  `mlt_exact_vfr_presentation_supported=false` und Liste konkreter Positionen
  dokumentiert. Die direkt decodierte Inspektoransicht ist die Sichtreferenz.
  Späterer CFR-Projektexport kann erneut Wiederholungen erzeugen.
- VFR-**Eingaben** und nicht exakt darstellbare Matroska-Zeitpunkte bleiben
  gesperrt; AAC nur für den eng geprüften MP4/H.264/AAC-LC-Vertrag. Technische
  Integritätsgrenzen gelten auch experimentell. Fehlende Bewegungsbilder,
  Absicht von Standbildern und komplexe Interpretation bleiben unentscheidbar.
- FFmpegs schneller Matroska-/PCM-Seek kann aufgrund geänderter Keyframe-Indizes
  anderen Preroll liefern. Der Test begrenzt und protokolliert dies getrennt;
  native Audiopakete/PTS und präzise decodierte Samples bleiben identisch.
  AAC blieb auch beim späten Seek sampleidentisch. Details und maximal
  beobachtete Abweichung siehe [Architekturvertrag](CLEANUP-PHASE-2B.md).
- Keine gekoppelte präzise VFR-Doppelwiedergabe über zwei MLT-Player, keine
  Mehrvarianten-Verwaltung, keine RIFE-Interpolation, höchstens 100.000 Frames
  je Analyse. Skalierte Vorschau ist kein Originalraster-Analyseersatz.
- Erste/letzte Originalbilder bleiben Zeitanker; ein vorhandenes Endduplikat
  kann deshalb bewusst erhalten bleiben. Es wird kein neuer Frame erfunden.

Alle erfolgreichen manuellen Prüfläufe bleiben registriert bis zur ausdrücklichen
Abnahme erhalten. Frühere Fehlversuche sind Diagnose und zählen nicht als
bestandene Prüfungen. Nach diesen Prüfungen endet die Entwicklung zur manuellen
Abnahme. Kein Push, Merge oder Release.
