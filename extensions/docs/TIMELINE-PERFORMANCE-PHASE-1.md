# Timeline-Performance und Bedienbarkeit · Phase 1

Copyright (C) 2026 NanoTank.

Die Codebasis ist `711bc0bf80619af18b5d71955811a2d87a274185` auf
`main`. Das abgenommene Paket wurde aus `be5df469461ac59b5096df5d0530fc54d51b94db`
gebaut. Zwischen dieser Paketrevision und der Codebasis änderte sich nur die
Abnahmedokumentation. Die geprüfte Paket-SHA-256 lautet
`60a6d22a2cd8a7969b2cbf8c78a6e4616bd501ef2143f732c055d6125e74c77a`.
Entwicklungsbranch ist `feature/timeline-performance`. Adaptive Frame Repair
bleibt zurückgestellt.

## Testprojekte

```bash
nice -n 10 ionice -c 3 python3 extensions/tests/timeline_fixtures.py
nice -n 10 ionice -c 3 python3 extensions/tests/timeline_fixtures.py \
  --cases c100 uhd-ntsc uhd-proxy --keep-for-review
```

Der Generator benötigt Python-Standardbibliothek, FFmpeg mit libx264 und
FFprobe. Er erzeugt bewegtes H.264-Material und eine PCM-Tonquelle mit
jeweils zwölf Sekunden Dauer. Mehrere Projekte und alle Clips eines
Quellprofils nutzen dieselben Dateien. Jeder reguläre Timeline-Clip hat
einen eigenen MLT-Parent sowie einen deterministisch gewählten Abschnitt
der Quelle. Die Clipzahl bezeichnet die Zahl der Medien-Cuts über alle
Spuren. Lücken, Schwarzspur und Übergänge zählen zusätzlich. Die Spuren
laufen zeitlich parallel. Die Dauer wächst mit der Zahl der Clips pro
Spur. Zwischen den Clips liegt Platz für einen kontrollierten Move.

| Fälle | Abweichung von `c100` |
| --- | --- |
| `c10`, `c50`, `c100`, `c250`, `c500` | 10 bis 500 Cuts, 1080p25, eine Video- und zwei Audiospuren, Zoom 4 px/Frame, beide Vorschauen an |
| `uhd`, `uhd-c500` | 2160p25 bei 100 bzw. 500 Cuts |
| `uhd-ntsc` | 2160p mit 30000/1001 fps in Projekt und Quelle |
| `uhd-wide` | 2160p25 mit drei Video- und drei Audiospuren |
| `filters` | Lautstärke, Helligkeit und Größenänderung auf einzelnen Producenten |
| `transitions` | Überblendung zwischen den ersten beiden Videoclips |
| `uhd-proxy` | 2160p25-Projekt mit vorab erzeugter 540p-Proxyquelle und Originalreferenz im Projekt |
| `uhd-no-thumbs`, `uhd-no-waves`, `uhd-no-previews` | 2160p25 mit einer oder beiden deaktivierten Vorschauen in der Diagnosekonfiguration |
| `c500-wide-zoom` | `c500` mit 1 px/Frame |

`test-work/timeline/` enthält die registrierten Arbeitsläufe. Ein normaler
erfolgreicher Generatortest entfernt Medien und Arbeitsdaten. Das Manifest
mit Hashes und Profilen bleibt unter `test-work/reports/<Lauf-ID>/` erhalten.
Der explizite Review-Aufruf hält die synthetischen Projekte für die
manuelle Prüfung. Bei Vorschauvarianten gelten die im Manifest benannten
Timeline-Einstellungen. Der Projekt-XML speichert die Zoomstufe.

### Prüfung des Generators

Alle 16 Fälle bestanden FFprobe- und XML-Prüfungen im Lauf
`f76887a648494871ae9446be3405291d`. Die 1080p- und 2160p-Matrix wurde
mit FFmpeg 8.0.1 erzeugt. Eine unabhängige Neugenerierung von fünf
repräsentativen Fällen ergab byteidentische Medien und Projekte.
Der MLT-Consumer des unveränderten Abnahmepakets renderte je einen
Frame dieser fünf Fälle, einschließlich 2160p bei 30000/1001 fps,
Proxy, Filter und Übergang. Lauf `7a65f731fe3a4359912824d74ea84560`.

## Durchführung der Messungen

Der SDK-Diagnosebuild verwendet die Entwicklungsquellen, Qt 6.10.3 und
die MLT-/FFmpeg-Laufzeit aus dem entpackten Abnahmepaket. Die Diagnose
wird nur über `SHOTCUT_EXTENSIONS_TESTS` einkompiliert und über
`NANOTANK_TIMELINE_DIAGNOSTICS` gestartet. Die Baseline nutzt die
Qt-Offscreen-Plattform, Qt Quick Software, den alten Videoausgabepfad
und SDL-Dummy-Audio bei 1280 × 900. Pro Fall und Wiederholung startet
ein eigener Prozess mit neuen Appdaten und XDG-Verzeichnissen.
Gemessen wurde auf Ubuntu 26.04.1 mit KDE Plasma auf einem Ryzen 9 7950X
(16 Kerne, 32 logische Prozessoren, 64 GB RAM) und einer RTX 4070 mit
12.282 MiB VRAM und Treiber 595.112.07. Im Paket stehen MLT
`0926a754fcb85b0a1a61a89c56e2a03ff3ea8270` mit NanoTank-Core-Overlay
und FFmpeg `c867e135494d97b27158d17837d254bbbb8d4f7b`. Die Software-Baseline
verwendet kein physisches Display. Die 180-Hz-Ausgabe des Zielmonitors
gehört deshalb zur Desktop-Abnahme.

`python3 -B extensions/build/prepare-appimage.py` bereitet das SDK
aus den gepinnten lokalen Download-Eingaben vor. Bei einem frischen
Checkout ohne diese Eingaben unterstützt das Skript beim erstmaligen
Bezug `--download`. Der Diagnosebuild benötigt den generierten
MLT-Exportheader unter `.local-sdk/mlt-config`. Den Header erzeugt
die MLT-Konfiguration in `extensions/build/sdk-build.sh` im
gepinnten Container.

```bash
mkdir -p build/timeline-phase1
offset=$(out/Shotcut-NanoTank-be5df469-x86_64.AppImage --appimage-offset)
nice -n 10 ionice -c 3 unsquashfs -processors 4 -o "$offset" \
  -d build/timeline-phase1/accepted out/Shotcut-NanoTank-be5df469-x86_64.AppImage
docker run --rm --network none --entrypoint /bin/bash \
  -e NANOTANK_TIMELINE_BUILD_ROOT=/work/build/timeline-phase1 -e SHOTCUT_JOBS=8 \
  -v "$PWD:/work" -w /work \
  mltframework/shotcut-build@sha256:75f7cb2998b194864578b8c3bec13b621bd3bb5da9508ad993c16c3a4244b738 \
  -c 'nice -n 10 ionice -c 3 bash extensions/build/timeline-diagnostics-sdk.sh fork'
nice -n 10 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
  --executable build/timeline-phase1/runtime-fork-none/bin/shotcut \
  --bundle build/timeline-phase1/accepted/usr/bin --runs 3 --repeats 3
```

Der erste Projektaufruf beginnt mit neuem Shotcut-Cache. Beim zweiten
Öffnen verwendet ein byteidentisches Projekt unter anderem Namen den
gleichen Prozess, Medienpfad und Appcache. Der Betriebssystem-Dateicache
wurde nicht geleert. Der Diagnoseprozess misst `MainWindow::open` ab
Aufruf und erfasst bei Modelländerungen zusätzlich Signale und den
ersten Paint-Event des Timeline-Widgets.

Die Bearbeitung erfolgt pausiert über die regulären Timeline-,
Player- und Filtermethoden. Die Uhr stoppt beim Rücksprung der Methode
bzw. beim Wechsel des Undo-Index. Die Suche und die Einzelschritte
erfassen zusätzlich die Rückmeldung zum erwarteten Vorschauframe.
Nachweise für Video- und Audiomoves vergleichen Zielspur, Timeline-Frame
und Medienbereich. Diese Aufrufe erfassen den Commit eines Moves.
Mausgesten und Koordinatenumrechnung werden separat geprüft.

`gui_gap_ms` erfasst die längste Lücke eines 10-ms-GUI-Timers während
des Aufrufs und der 40-ms-Nachbeobachtung. `observed_ms` enthält dieses
Wartefenster und ist eine Diagnosegröße. Der erste Paint-Event zeigt
den Eintritt in den Paint-Pfad. Er enthält weder Compositor noch
physische Anzeige. Die Wiedergabeprobe zählt zunehmende Positionen
aus `frameDisplayed` über 1,5 s zuzüglich Aufruf und Nachbeobachtung.
Positionen zwischen zwei Rückmeldungen und MLTs `drop_count` werden
getrennt erfasst. CPU und RSS stammen aus /proc mit ungefähr 100 ms
Abtastintervall. CPU-Prozent sind auf einen logischen Kern normiert.

Die Laufordner enthalten Rohereignisse, Einzelzusammenfassungen und
eine je Fall gepoolte `summary.json` mit Anzahl, Mittelwert, Median,
P95 nach Nächstrang und Maximum. Die Startreihenfolge wechselt bei
jedem Durchlauf. Fehlgeschlagene Läufe behalten ihren Arbeitsordner
und werden bei der gepoolten Statistik ausgelassen.

Der erste Diagnose-Smoke bestand für zehn und hundert Cuts, Filter und
Übergänge (`290b0e2986204a53b68f26230cb62ba7`). Der Proxy-Check schlug
dort fehl, weil der Test die Proxy-Funktion in den isolierten Appdaten
noch nicht eingeschaltet hatte. Der nachfolgende Lauf
`60a2e6675050485ba563bf2c1dcf4e53` bestätigte die tatsächliche
540p-Ressource im geladenen Modell. Auch 500 Cuts in UHD, 30000/1001 fps,
sechs Spuren und die kleinere Zoomstufe mit 500 Cuts bestanden.

## Baseline

48 erfolgreiche Prozessläufe mit je drei Wiederholungen der Editier- und
Vorschausequenz. Der erste Lauf `fc3403cd1dfb4290a2f9e5e02dc2f9d0`
lieferte 28 vollständige Fälle. Beim 29. fehlte Speicherplatz für die
abschließende Protokollierung. Die vier fehlenden Fälle des zweiten
Durchgangs wurden in `e030db60f8be4391bc0f61319bc6cd4a` nachgeholt.
Der dritte Durchgang `9b8c2bcd8a424f6985a36e77c8da59a6` bestand
vollständig. Die Binär-SHA-256 stimmt in den drei Laufabschnitten überein
(`e4ab63f8a323dc6630d82acf1ab9528bc8b22d2938b3126c14ef6200c9c01b9a`).
Die gepoolte Baseline liegt im ersten Laufordner als `pooled-summary.json`.
Bei der Nachmessung wurde jede abgeschlossene App-Instanz einzeln
bereinigt. Der Maschinen-Load beim Start der 21 erfassten Instanzen
lag zwischen 1,66 und 46,61. Die Ausreißer sind daher Lastmessungen
der Arbeitsstation. Der Median und kontrollierte Varianten eignen sich
für die Einordnung besser als einzelne Extremwerte.

Die erste Tabelle enthält Millisekunden. Öffnen, Split und Audio-Move
zeigen Mediane. Scrollen und Seek zeigen P95. Der Scroll-Bereich bei
`c10` war in X kleiner als der Viewport.

| Fall | Öffnen kalt | Warm | Split | Audio-Move | Scroll X bis Paint | Seek bis Frame |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `c10` | 232,9 | 346,0 | 3,5 | 4,4 | – | 60,3 |
| `c50` | 796,0 | 887,7 | 3,8 | 6,1 | 10,8 | 37,1 |
| `c100` | 1524,1 | 1593,3 | 4,7 | 8,5 | 18,5 | 42,2 |
| `c250` | 3720,4 | 3660,2 | 6,7 | 17,0 | 41,3 | 55,4 |
| `c500` | 7780,2 | 7754,3 | 24,4 | 24,2 | 53,2 | 184,8 |
| `uhd` | 1651,1 | 1780,6 | 10,1 | 33,5 | 72,7 | 447,8 |
| `uhd-ntsc` | 1712,9 | 1771,2 | 9,0 | 23,0 | 37,2 | 644,8 |
| `uhd-wide` | 1440,8 | 1786,1 | 7,5 | 17,2 | 35,1 | 319,0 |
| `filters` | 1668,5 | 1731,5 | 5,6 | 11,3 | 30,4 | 213,0 |
| `transitions` | 1664,2 | 1663,7 | 6,7 | 8,2 | 27,3 | 187,3 |
| `uhd-proxy` | 2868,1 | 3044,1 | 13,1 | 9,4 | 28,2 | 140,8 |
| `uhd-no-thumbs` | 1644,5 | 1813,3 | 5,5 | 10,1 | 26,5 | 496,2 |
| `uhd-no-waves` | 1786,2 | 1674,1 | 9,7 | 16,6 | 31,4 | 552,8 |
| `uhd-no-previews` | 1630,2 | 2291,6 | 5,4 | 9,6 | 20,1 | 463,4 |
| `c500-wide-zoom` | 12010,3 | 12853,5 | 36,0 | 55,6 | 136,3 | 274,9 |
| `uhd-c500` | 8119,8 | 9692,7 | 26,6 | 36,1 | 107,5 | 407,4 |

| Fall | Vorschau fps, Median | Positionslücken, max. | MLT-Drops, max. | Ø CPU je Lauf, Median % | Peak-RSS, max. MiB | Delegates gesamt / im Viewport |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `c10` | 24,0 | 0 | 0 | 68 | 1201 | 17 / 12 |
| `c50` | 24,0 | 0 | 0 | 113 | 1180 | 97 / 22 |
| `c100` | 24,0 | 0 | 0 | 125 | 1146 | 197 / 22 |
| `c250` | 24,0 | 0 | 0 | 123 | 1343 | 497 / 22 |
| `c500` | 24,0 | 0 | 0 | 120 | 1901 | 997 / 22 |
| `uhd` | 23,3 | 0 | 0 | 412 | 3660 | 197 / 22 |
| `uhd-ntsc` | 28,5 | 0 | 0 | 462 | 3910 | 197 / 18 |
| `uhd-wide` | 23,3 | 0 | 0 | 654 | 5554 | 194 / 22 |
| `filters` | 24,0 | 0 | 0 | 138 | 1292 | 197 / 22 |
| `transitions` | 24,0 | 5 | 5 | 137 | 1190 | 197 / 22 |
| `uhd-proxy` | 23,3 | 0 | 0 | 79 | 1129 | 197 / 22 |
| `uhd-no-thumbs` | 23,4 | 0 | 0 | 96 | 2507 | 197 / 22 |
| `uhd-no-waves` | 23,3 | 0 | 0 | 432 | 3621 | 197 / 22 |
| `uhd-no-previews` | 23,4 | 0 | 0 | 99 | 2520 | 197 / 22 |
| `c500-wide-zoom` | 23,4 | 0 | 0 | 178 | 1979 | 997 / 84 |
| `uhd-c500` | 23,4 | 0 | 0 | 324 | 4793 | 997 / 22 |

Die vollständige Aktionsfolge für das Referenzprojekt beantwortet
die Latenzfragen bei pausierter Wiedergabe. Eingriffe verwenden
Commit-Zeitpunkte, der Bildtransport die Frame-Rückmeldung und
Scrollen und Zoomen den ersten Paint-Event. Pause und Speichern
verwenden den Rücksprung des Aufrufs. Alle Werte außer N in Millisekunden.

| Aktion | N bei c100 | Mittel c100 | Median c100 | P95 c100 | Max c100 | Median / P95 c500 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Öffnen kalt | 3 | 1582,9 | 1524,1 | 1710,2 | 1710,2 | 7780,2 / 12475,8 |
| Öffnen warm | 3 | 1636,7 | 1593,3 | 1732,3 | 1732,3 | 7754,3 / 12228,6 |
| Abspielkopf | 9 | 30,9 | 31,4 | 42,2 | 42,2 | 45,1 / 184,8 |
| Einzelschritt vor | 9 | 5,5 | 4,7 | 11,3 | 11,3 | 5,9 / 18,2 |
| Einzelschritt zurück | 9 | 5,0 | 4,6 | 6,8 | 6,8 | 5,3 / 20,0 |
| Start bis Bild | 9 | 26,5 | 26,4 | 34,4 | 34,4 | 30,7 / 68,6 |
| Pause | 9 | 3,3 | 3,0 | 5,8 | 5,8 | 3,8 / 5,3 |
| Schnitt | 9 | 4,8 | 4,7 | 5,4 | 5,4 | 24,4 / 32,9 |
| Löschen (Lift) | 9 | 4,4 | 4,1 | 6,2 | 6,2 | 16,7 / 35,6 |
| Ripple-Löschen | 9 | 3,2 | 3,4 | 3,8 | 3,8 | 14,9 / 37,7 |
| Videoclip bewegen | 9 | 8,0 | 7,9 | 13,3 | 13,3 | 33,5 / 112,4 |
| Audioclip bewegen | 9 | 8,5 | 8,5 | 10,2 | 10,2 | 24,2 / 99,9 |
| Scroll X | 9 | 14,7 | 14,2 | 18,5 | 18,5 | 31,6 / 53,2 |
| Scroll Y | 9 | 8,4 | 7,8 | 12,4 | 12,4 | 13,9 / 26,4 |
| Zoom in | 9 | 10,9 | 10,7 | 17,0 | 17,0 | 41,7 / 75,6 |
| Zoom out | 9 | 10,7 | 10,9 | 12,3 | 12,3 | 41,9 / 73,9 |
| Filter hinzu | 9 | 33,7 | 8,4 | 86,5 | 86,5 | 42,7 / 151,8 |
| Filter weg | 9 | 3,0 | 2,9 | 3,6 | 3,6 | 9,9 / 17,0 |
| Undo | 54 | 5,5 | 5,1 | 9,8 | 10,8 | 15,6 / 63,9 |
| Redo | 54 | 5,2 | 4,6 | 10,3 | 18,6 | 17,4 / 98,3 |
| XML speichern | 9 | 19,0 | 20,1 | 20,3 | 20,3 | 37,9 / 55,9 |

Beim Skalieren von 100 auf 500 Cuts stieg der Öffnungsmedian rund
fünffach. Schnitt und Moves wurden auch bei pausierter Wiedergabe
langsamer, obwohl die Vorschaufrequenz im 1080p-Vergleich bei 24,0 fps
blieb. Je neun Splits änderten bei 100 und 500 Cuts genau neun
Modellzeilen und fügten neun Zeilen ein. Audio-Moves lösten 54 bzw.
52 Datenänderungen sowie in beiden Fällen je 27 Einfügungen und
Löschungen aus. In diesen Edit-Sequenzen trat kein `modelReset` auf.
Die Kosten pro Operation steigen damit bei ähnlichem äußerem
Signalumfang. Bei Scrollen und Zoomen kam es ohne Modellzeilensignale
zu längerer Darstellungslatenz. Der erste Öffnungsaufruf ließ
den GUI-Timer im P95 bei 100 bzw. 500 Cuts für 1,71 bzw. 12,47 s
ohne Rückmeldung. Kalt und warm lagen im Öffnungsmedian häufig
dicht beieinander. Bei N = 3 bzw. N = 9 entspricht der angegebene
P95 nach Nächstrang dem Maximum.

## Codepfade für die Ursachenanalyse

| Bereich | Beobachtung im Quellcode | Messindikator |
| --- | --- | --- |
| Projektöffnung | `MainWindow::open` prüft und lädt MLT-XML. `MltXmlChecker::reuseAvformatValidation` kann die wiederholte Medienvalidierung für geeignete Producer mit identischem lokalem Pfad aufschieben. `MultitrackModel::load` übernimmt den Tractor, baut die Spurliste auf, konsolidiert Lücken und stößt Waveforms an. | Aufrufdauer, Modellreset und Spureinfügungen, sichtbare und erzeugte Delegates, Öffnen mit ausgehängter QML-Ansicht. |
| Clip-Darstellung | Repeater halten Clip- und Lücken-Delegates über die Projektlänge. `Clip.qml` begrenzt Vorschauarbeit über die horizontale Sichtbarkeit. `Track.applyClipLayout` fasst Änderungen per `Qt.callLater` zusammen und läuft ab der frühesten betroffenen Zeile bis zum Ende der Spur. | Anzahl vorhandener und sichtbarer Delegates, Layoutdurchläufe, Zeilenzugriffe, Start-/Dauer-Bindungen und Paint-Event. |
| Vorschauen | `ThumbnailProvider::requestImage` arbeitet asynchron. Ein Cache-Miss fordert ein MLT-Bild an. `AudioLevelsTask` bündelt laufende Aufträge nach Ressource und Audioindex und meldet das Ergebnis für betroffene Modellzeilen zurück. | UHD-Paare mit identischem XML und getrennt deaktivierten Thumbnails und Waveforms. |
| Modell und Undo | Split und Lift erfassen Zustände der betroffenen Spur. Ripple-Befehle können die ganze Spur als XML sichern und wiederherstellen. Der reguläre Move ohne Ripple hebt Teilbereiche aus, setzt Clips am Ziel ein und spart den ganzen XML-Snapshot. | Dispatch, Undo-Index und Signalumfang je Operation, Unterscheidung der Undo-/Redo-Kosten nach dem auslösenden Edit. |
| Player und MLT | Frameanforderung, Audio- und Videodekodierung, Filter, Mischung und Bildübergabe laufen im Vorschaupfad zusammen. Auch pausiertes Suchen bedient den MLT-Consumer. Ein Thumbnail-Miss kann zugleich unabhängige Dekodierarbeit verursachen. | Frame-Rückmeldung nach Seek bzw. Einzelschritt, Wiedergaberate, Positionslücken, Verbraucher-Drops und FFmpeg-Referenz je Einzelstream. |
| Projektzustand | XML-Speichern serialisiert den MLT-Service. Automatisches Speichern und Änderungen der Medienspeicher können eigene Worker- bzw. Synchronisationskosten erzeugen. | Getrennter `save`-Aufruf und RSS über wiederholte Edits. Der Autosave-Anteil und mögliche Sperrzeiten bleiben separat zu prüfen. |

Die Quellen für diese Pfade liegen in
[MainWindow](../../src/mainwindow.cpp),
[XML-Prüfung](../../src/mltxmlchecker.cpp),
[MultitrackModel](../../src/models/multitrackmodel.cpp),
[Track-Layout](../../src/qml/views/timeline/Track.qml),
[Clip-Darstellung](../../src/qml/views/timeline/Clip.qml),
[ThumbnailProvider](../../src/qmltypes/thumbnailprovider.cpp),
[AudioLevelsTask](../../src/models/audiolevelstask.cpp),
[Timeline-Befehlen](../../src/commands/timelinecommands.cpp) und
[UndoHelper](../../src/commands/undohelper.cpp).

## Kontrollmessungen zur Architektur

```bash
base=build/timeline-phase1
cc -std=c17 -O2 -shared -fPIC extensions/tests/timeline_codec_probe.c \
  -o "$base/codec-probe.so" -ldl -pthread
python3 -B extensions/tests/timeline_layout_probe.py \
  "$base/runtime-fork-none" "$base/runtime-layout"
run_timeline() {
  nice -n 10 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
    --bundle "$base/accepted/usr/bin" "$@"
}
run_timeline --executable "$base/runtime-fork-none/bin/shotcut" \
  --cases c100 c500 uhd uhd-ntsc uhd-proxy --open-only --decode-probe \
  --codec-probe "$base/codec-probe.so" --runs 2 --repeats 1
run_timeline --executable "$base/runtime-fork-none/bin/shotcut" \
  --cases c100 c500 uhd --open-only --detach-view \
  --codec-probe "$base/codec-probe.so" --runs 2 --repeats 1
run_timeline --executable "$base/runtime-layout/bin/shotcut" \
  --cases c100 c500 --runs 1 --repeats 3
run_timeline --executable "$base/runtime-fork-none/bin/shotcut" \
  --cases c500 --runs 1 --repeats 2 --stress 100 --sample-gpu
```

In den Kontrollläufen `f550465189314cf1a5920ee34628faf4` (normal)
und `1e5e8c90fa18419ba0e358e733f8e035` (QML-Ansicht ausgehängt)
blieben die Projektdaten und der MLT-Graph erhalten. Der zweite Lauf
prüfte auch nach dem Wiederöffnen, dass die Timeline-QML fehlte.
Die Mediane stammen aus je zwei frischen Prozessen.

| Fall | Kalt normal, ms | Kalt ohne Ansicht, ms | Warm normal / ohne Ansicht, ms | Externe Codec-Allokationen normal / ohne Ansicht |
| --- | ---: | ---: | ---: | ---: |
| 1080p, 100 Cuts | 1666,0 | 1395,5 | 1729,6 / 1427,7 | 655 / 457 |
| 1080p, 500 Cuts | 7778,6 | 6126,5 | 7676,7 / 6466,3 | 2257 / 2059 |
| 2160p, 100 Cuts | 1718,7 | 1460,5 | 2059,6 / 1661,1 | 511 / 457 |

Die ausgeschaltete Ansicht spart beim großen 1080p-Projekt rund
1,65 s. Rund 6,13 s und ein großer Zuwachs an Codec-Kontext-Aufrufen
bleiben auch ohne QML-Delegates bestehen. Beide Projekte verwenden
dieselben zwei Medienpfade. Die Zahl der Parent-Producer steigt von
100 auf 500. Das belegt einen skalierenden
Aufwand beim Projekt-/Modellaufbau einschließlich der Medienzustände.
Die LD_PRELOAD-Probe zählt externe Aufrufe von
`avcodec_alloc_context3` und `avcodec_free_context`. Sie misst weder
interne Aufrufe noch die Dauer der einzelnen Initialisierung. Im
gezählten Fenster lagen die Freigaben jeweils etwa 13 bis 15 unter
den Allokationen. Ein dauerhaft wachsender Bestand an Decodern
lässt sich daraus nicht ableiten.

Die 12-Sekunden-Streams wurden mit demselben Paket-FFmpeg separat in
einen Null-Output dekodiert. Die CPU-Zeit ist User plus System.
Je Quelle drei Wiederholungen mit `-threads 4`, Median in ms.

| Stream | Laufzeit | CPU-Zeit |
| --- | ---: | ---: |
| PCM, 48 kHz mono | 2 | 3 |
| H.264, 540p25 | 60 | 218 |
| H.264, 1080p25 | 220 | 765 |
| H.264, 2160p25 | 799 | 2801 |
| H.264, 2160p30000/1001 | 936 | 3254 |

Die Kontrolle isoliert den Aufwand der synthetischen Videodekodierung
vom PCM-Stream. Sie enthält keinen Shotcut-Seek, kein Compositing und
keine Timeline. Im GUI-Paar `uhd`/`uhd-no-thumbs` ging die CPU-Last
von 412 auf 96 % eines logischen Kerns zurück. Das belegt einen
großen Anteil der Thumbnail-Arbeit am CPU-Verbrauch bei diesem Material.
Der kalte Öffnungsmedian änderte sich um rund 7 ms und der Seek-P95
zeigte keinen Vorteil. PCM-Wellenformen hatten bei der wiederverwendeten
einzelnen Tonquelle einen kleineren Einfluss. Aufnahmen mit vielen
unterschiedlichen Audioquellen können davon abweichen.

Der verifizierte 540p-Proxy drückte den Seek-P95 von rund 448 auf 141 ms.
Der Öffnungsmedian stieg im separaten Öffnungsvergleich von 1,72 auf
2,95 s. Zugleich stiegen die beobachteten Allokationen von 511 auf 1193.
Die Proxy-Einstellung führt zu einem anderen Pfad der Medienprüfung
und umgeht die normale Wiederverwendung dieser Validierung. Die
Messung belegt den Trade-off in diesem Testprojekt. Der Zeitanteil
zwischen Proxy XML, Medienprüfung und Producer-Aufbau bleibt offen.

Die separaten QML-Zähler aus `61ca7730ed944c37933ba2a1d46a2c78`
erfassen Aufrufe in `Track.applyClipLayout` und die Start- und
Dauer-Bindungen. Diese Staging-Variante dient als Arbeitsmengennachweis.
Die Zeitwerte dieser Variante fließen nicht in die Latenz-Baseline ein.

| Aktion | Anzahl bei 100 / 500 Cuts | Layout-Zeilenzugriffe bei 100 / 500 Cuts | Start-Bindungen bei 100 / 500 Cuts | Dauer-Bindungen bei 100 / 500 Cuts |
| --- | ---: | ---: | ---: | ---: |
| Erstes Öffnen | 1 / 1 | 197 / 997 | 394 / 1994 | 197 / 997 |
| Split | 3 / 3 | 69 / 787 | 9 / 9 | 6 / 6 |
| Audioclip bewegen | 3 / 3 | 199 / 999 | 18 / 18 | 21 / 21 |
| Undo | 18 / 18 | 985 / 4679 | 174 / 488 | 69 / 69 |
| Zoom in | 3 / 3 | 0 / 0 | 0 / 0 | 0 / 0 |
| Scroll X | 3 / 3 | 0 / 0 | 0 / 0 | 0 / 0 |

Ein lokal beschränkter Edit kann viele nachfolgende Delegates
durchlaufen, obwohl derselbe Ablauf ähnlich wenige Zeilen ändert.
Das zeigt sich beim Move und Split. Die beiden gemessenen Bindungen
und dieser Layoutlauf wurden bei Scrollen und Zoom nicht aufgerufen.
Als Kandidaten für deren Zeit bleiben andere Geometrie- und
Sichtbarkeitsbindungen, der Grafikpfad und asynchrone Vorschauarbeit.
Die Lebensdauer der vollständigen Delegate-Menge folgt aus den
Repeatern und den Zählungen nach dem Öffnen. Eine genaue Zeitzerlegung
aller einzelnen QML-Bindungen, des Layouts und des Renderers fehlt.

Der Lauf `ad95da15b52d4402be79cc9dfa1ef594` führt 100 zusätzliche
pausierte Edit-/Undo-Zyklen bei 500 Cuts in insgesamt 44,6 s aus.
Der RSS stieg an den Kontrollpunkten 0/25/50/75/100 von
1350 über 1367, 1412 und 1463 auf 1491 MiB. Der Peak lag bei
1829 MiB. Die Zahl der Parents lag an allen fünf Punkten bei 500.
Die Messung begründet einen längeren Wiederholungs- und Freigabetest,
aber noch keinen Speicherleckbefund.

| Undo nach | N | Median ms | P95 ms |
| --- | ---: | ---: | ---: |
| Split | 19 | 20,8 | 47,3 |
| Lift | 22 | 14,8 | 20,3 |
| Ripple-Löschen | 12 | 13,8 | 29,4 |
| Audiomove | 21 | 33,7 | 71,1 |
| Videomove | 21 | 23,7 | 50,8 |

Die höchsten Undo-Zeiten in dieser Sequenz folgten den Moves.
Der vorhandene Snapshot-Pfad bleibt als mögliche Ursache in anderen
Ripple-Szenarien relevant. Die vorliegende Messung priorisiert den
gesamten Move- und Undo-Pfad vor einer pauschalen Ripple-Änderung.

44 NVIDIA-Gerätestichproben ergaben 99 % Median der GPU-Auslastung,
0 % Decoder-Auslastung und 9733 MiB Median der belegten VRAM-Menge
(9842 MiB Maximum). Das sind Werte der gesamten Arbeitsstation. Der
gemessene Prozess verwendete Qt-Software-Rendering und CPU-Videodekodierung.
Die Gerätewerte lassen sich ihm nicht zurechnen. Für einen belastbaren
GPU-/VRAM-Anteil von Shotcut braucht es eine separate, prozessbezogene
Messung mit der Zielgrafikausgabe.

Die Cleanup-Prüfsuite bestand 14/14
(`69b4e72f61bf493a9e73cb9f6563f420`). Nach der letzten Nutzung der
separaten Layout- und Codec-Proben sank der belegte Projektplatz von
42.838.056.960 auf 42.632.273.920 Byte. Die Lease-Prüfung bestätigte
205.139.968 Byte freigegebene reguläre Dateien. Die entpackte
Paketlaufzeit und der Basis-Diagnosebuild dienen noch den
Maus- und Vergleichstests.

## Audioclips beim Ziehen

```bash
base=build/timeline-phase1
nice -n 10 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
  --executable "$base/runtime-fork-none/bin/shotcut" \
  --bundle "$base/accepted/usr/bin" --cases c100 c500 transitions \
  --audio-drags --runs 1 --repeats 1
nice -n 10 ionice -c 3 python3 -B extensions/tests/timeline_stock.py \
  --executable "$base/accepted/AppRun" --clips 10 100 --resolution 1080 \
  --scenario selection --snap false --ripple true --repeats 2
```

Der zweite Befehl nutzt Xvfb und xdotool aus dem lokalen Testpfad.
Die Qt-Matrix führt Mausereignisse durch den `QQuickWidget`-Eingabepfad
in die reale QML-Drag-Logik. Sie erfasst den geometrisch gewählten
Zielframe, die Clipposition des Delegates kurz vor dem Loslassen
und den endgültigen Modellzustand des Clips. Überprüft werden beide
Richtungen auf zwei Audiospuren, Bewegungen auf derselben Spur,
1/4/12 px pro Frame, bis zu 4292 px horizontaler Scroll-Offset,
Einrasten, Ripple und schnelle bzw. langsame Mauswege. Ziele liegen
an einer Clipgrenze oder zwei Frames dahinter. Die Übergangsfälle
haben einen Videoübergang im Bereich des Audioziels. Undo
stellt die vollständigen Zustände beider betroffener Spuren wieder her.

Die native Wayland-Variante verwendet denselben Runner mit
`--platform wayland --cases c100 transitions`, einem privaten
`XDG_RUNTIME_DIR`, einem eigenen Wayland-Socket und einem
frischen D-Bus. Der Compositor startet über
`kwin_wayland --virtual --width 1280 --height 900 --no-lockscreen --no-kactivities`.
Diese Variante prüft die Wayland-Qt-Anbindung mit synthetischen
Qt-Mausereignissen. Der reale Maus-/Compositor-Eingabepfad der
produktiven KDE-Sitzung bleibt eine eigene Abnahme.

| Automatisierter Lauf | Geprüfte Drags | Abweichung Frame oder Spur | Sprung ans Ende | Zeit Loslassen bis Undo-Commit, ms |
| --- | ---: | ---: | ---: | ---: |
| Offscreen, 100 Cuts | 16 | 0 | 0 | 9,8–32,0 |
| Offscreen, 500 Cuts | 16 | 0 | 0 | 44,5–126,9 |
| Offscreen, mit Übergang | 16 | 0 | 0 | 12,2–33,1 |
| Virtuelles KWin, 100 Cuts | 16 | 0 | 0 | 9,0–26,4 |
| Virtuelles KWin, mit Übergang | 16 | 0 | 0 | 9,2–41,7 |

Die Lauf-IDs sind `e0bc4c8ba8ac42afa3353374106dc746` und
`5057fdf6e51c4e41904d759b478eac5d`. In allen 80 Fällen stimmten
gewünschter Frame, Position des Delegates vor dem Release und
Modellposition nach dem Commit überein. Das gilt auch bei Commits
über 100 ms. Die Verzögerung allein löste in diesem Versuchsaufbau
keinen Positionsfehler aus.

Der X11-Test prüfte zusätzlich den früheren Mehrfachauswahl-Repro
mit Strg+Alt. Die Cuts mit Quell-In 4 und 8 landeten bei
Frame 160 und 264. Ohne Modifikator, mit Modifikator und nach Redo
ergab sich dieselbe Spursequenz. Undo stellte die Ausgangsspur
wieder her. Je zwei Wiederholungen mit zehn und hundert Cuts am
abgenommenen Paket, Läufe `007bdd70785540249637c10b612e35c6` und
`7d8e3cac6dac461f9d06cd1ecacd4938`. Ein erster Aufruf mit Snap an
wurde vom Stock-Treiber vor Teststart abgewiesen, da dieser
Mehrfachauswahl-Fall Snap aus voraussetzt.

Der ergänzende 2160p-X11-Randlauf mit 100 Cuts, Snap und Ripple
bewegte den Audioclip nach Scrollbewegung am Rand zu Frame 56
und nach Undo zu Frame 0 (`5279446f040044c6a14722835c2a2e42`).
Der Commit brauchte 89,7 ms. Für diesen Randlauf ist die
Zielprüfung ein erwarteter Positionsbereich. Er ergänzt die
framegenauen Fälle aus der Qt-Matrix.

Der sporadische Sprung bei gewöhnlichem Ziehen ist in Phase 1
nicht reproduziert. `Track.qml` rechnet das Release-X in Frames um.
`TimelineDock::moveClip` validiert Clip, Auswahl und Ziel und legt
den Commit in die Qt-Warteschlange. Der vorhandene Revisionsschutz
bindet ihn an den Modellstand. Autoscroll an einer Viewportkante
und verspätete Änderungen von Auswahl oder Modell bleiben plausible
Prüffälle für eine echte Desktop-Reproduktion. Eine Ursache des
sporadischen Fehlers lässt sich aus den bestandenen Drags nicht
ableiten.

Nach den X11-Tests wurde die temporäre Xvfb-/xdotool-Extraktion
entfernt. Das Projekt belegte vorher 29.793.624.064 und danach
29.790.961.664 Byte. 2.592.768 Byte regulärer Dateien wurden
freigegeben. Der Basis-Diagnosebuild bleibt bis zum Vergleich
mit der ursprünglichen Shotcut-Quelle im Einsatz.

## Vergleich mit ursprünglichem Shotcut

Der Vergleich verwendet die offizielle stabile Shotcut-Quelle
`a95318e778bb1552118c0e7087012b24cae7bddc` (26.11.15), die bereits
in der Git-Historie des Forks liegt. Für den Vergleich werden nur
der Diagnose-Einstieg und der Objektname des Timeline-Viewports
in die temporäre Upstream-Quelle übernommen. Beide Anwendungen
verwenden denselben SDK-Compiler und Buildtyp sowie dieselben
Bibliotheken aus dem abgenommenen AppImage. Die MLT- und
FFmpeg-Unterschiede zu einem offiziellen Distributionspaket
werden damit aus diesem Vergleich herausgehalten. Der Vergleich
misst Unterschiede des Shotcut-Quellstands mit gemeinsamer
NanoTank-Laufzeit.

```bash
mkdir -p build/timeline-phase1/upstream
git archive a95318e778bb1552118c0e7087012b24cae7bddc |
  tar -xf - -C build/timeline-phase1/upstream
docker run --rm --network none --entrypoint /bin/bash \
  -e NANOTANK_TIMELINE_BUILD_ROOT=/work/build/timeline-phase1 \
  -e NANOTANK_TIMELINE_UPSTREAM_SOURCE=/work/build/timeline-phase1/upstream \
  -e SHOTCUT_JOBS=8 -v "$PWD:/work" -w /work \
  mltframework/shotcut-build@sha256:75f7cb2998b194864578b8c3bec13b621bd3bb5da9508ad993c16c3a4244b738 \
  -c 'nice -n 10 ionice -c 3 bash extensions/build/timeline-diagnostics-sdk.sh stable'
base=build/timeline-phase1
measure_variant() {
  nice -n 10 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
    --executable "$base/runtime-$1-none/bin/shotcut" \
    --bundle "$base/accepted/usr/bin" --cases c100 c500 \
    --first-run "$2" --runs 1 --repeats 2 --timeout 90
}
measure_variant fork 1
measure_variant stable 1
measure_variant stable 2
measure_variant fork 2
```

Alle acht Prozessfälle bestanden. Mediane in Millisekunden. Öffnen
hat je Variante und Projekt zwei Stichproben. Edit- und Paint-Mediane
haben vier Stichproben, Undo hat 24. Die 1-Minuten-Systemlast
lag beim Start der acht Prozesse zwischen 46,5 und 54,2.

| Vorgang | NanoTank 100 | Original 100 | NanoTank 500 | Original 500 |
| --- | ---: | ---: | ---: | ---: |
| Öffnen kalt | 2773,8 | 5523,5 | 12845,4 | 27472,0 |
| Öffnen warm | 2780,6 | 5735,5 | 12491,2 | 28071,9 |
| Split, Commit | 8,8 | 20,9 | 36,7 | 49,2 |
| Videomove, Commit | 22,1 | 15,8 | 75,6 | 72,1 |
| Audiomove, Commit | 33,2 | 23,9 | 77,2 | 63,3 |
| Undo, Commit | 12,9 | 22,0 | 35,6 | 46,9 |
| Redo, Commit | 10,8 | 14,9 | 39,1 | 40,7 |
| Scroll X bis Paint | 42,5 | 26,3 | 56,0 | 59,2 |
| Zoom in bis Paint | 24,1 | 26,1 | 62,5 | 59,3 |
| Seek bis Vorschauframe | 129,7 | 212,3 | 148,8 | 141,1 |
| Vorschau fps | 23,4 | 23,4 | 23,3 | 23,3 |

Die beiden Quellstände erzeugten je 197 bzw. 997 Delegates.
Skalierende Öffnungs- und Timeline-Kosten sind in beiden Ständen
vorhanden. NanoTank öffnete unter dieser Last wiederholt ungefähr
doppelt so schnell. Das passt zur vorhandenen Wiederverwendung
der lokalen Medienvalidierung. Der Vergleich variiert gemeinsam
alle Unterschiede zwischen den beiden Shotcut-Quellständen und
isoliert den Beitrag dieser einzelnen Funktion nicht.
Audio-Moves waren in beiden Projektgrößen im NanoTank-Median
langsamer. Wegen der hohen Systemlast und der Stichprobengröße
bleibt die allgemeine Regressionsaussage offen. Die Resultate liefern
einen konkreten Vergleichsfall für eine Wiederholung unter geringer Last.

Die Lauf-IDs in Messreihenfolge sind
`72f47854ed594858a51ad980ff74275e`,
`214386c48f0b4696ab9327f4c85dbcec`,
`6523d908888f4e7a942b1c5bffab4ada` und
`36035a8106604cfc84ec4839e7e6d3a5`.

Beide Diagnoseinstallationen, die entpackte Laufzeit und der
temporäre Upstream-Quellbaum wurden nach dem Vergleich entfernt.
Der belegte Projektplatz sank von 17.430.523.904 auf
14.759.026.688 Byte. Für die Dateien des Prüfstands sind
2.667.843.584 Byte Freigabe über exklusive Leases belegt.
Das AppImage unter `out/` wurde danach mit seiner dokumentierten
SHA-256 geprüft.

## Prioritäten und offene Fragen

| Priorität | Messbefund und nächster Ansatz | Erwartbarer Nutzen und Risiko |
| --- | --- | --- |
| 1 · Projekt- und Mediengraph | Bei 500 Cuts blieben rund 6,13 s nach Aushängen der Timeline-Ansicht. XML-Prüfung, MLT-XML-Aufbau, Medienvalidierung, Producer-Initialisierung und `MultitrackModel::load` separat messen. Dann die teuerste wiederholte Arbeit gezielt reduzieren. | Größtes Potenzial beim Öffnen. Eine Reduktion des verbleibenden Aufwands um ein Viertel entspräche ungefähr 1,5 s in diesem Kontrollfall. Hohes Risiko für Streamauswahl, Frameraten, fehlende Medien, Proxy, VFR und unabhängige Clipfilter. |
| 2 · Einzelne Edits und Undo | Bei 500 Cuts durchliefen drei Audio-Moves 999 statt 199 Layoutpositionen. Die Move-/Undo-Pfade und ihre Wiederherstellungskosten nach Edittyp messen. Nur erforderliche Zeilen oder Positionen berechnen und bestehende Modellrollen prüfen. | Potenzial bei Move, Split und Rückgängig. Der mittlere Nutzen hängt davon ab, wie viel der Commitzeit tatsächlich in Modell, MLT und QML entfällt. Risiken bei Clipidentität, Lücken, Übergängen, Markern und Ripple. |
| 3 · Darstellung am Viewport | 997 Delegates bei 22 sichtbaren. Die Scroll-/Zoommessung zeigt zusätzliche Darstellungskosten außerhalb der zwei gezählten Bindungen. Lebensdauer, weitere Bindungen und den Zeichenpfad profilieren. Sichtbare Delegates mit Randpuffer als begrenzten Prototyp vergleichen. | Potenzial für flüssigere Navigation in langen Projekten. Mittleres bis hohes Risiko für Snap, Selektion, Auto-Scroll, Drag über Spuren und Fokus. Die komplette Entfernung der Ansicht lieferte eine Obergrenze von rund 1,65 s für ihren Beitrag zum Öffnen im großen Kontrollfall. |
| 4 · Vorschauarbeit in UHD | Beim Abschalten der Thumbnails sank die Prozess-CPU von 412 auf 96 % eines logischen Kerns. Cache-Miss-Kosten, mehrfach angeforderte Bilder und Priorisierung der sichtbaren Vorschauen untersuchen. | Erhebliches CPU-Entlastungspotenzial. Der Seek-P95 gewann in diesem Paar nicht. Risiken bei veralteten Vorschaubildern, Proxywechsel, Cache-Schlüsseln und Abbruch. |
| 5 · Audioclip-Integrität | 80 framegenaue Qt-Drags und der reale X11-Repro bestanden. Bei einer erneuten Desktop-Reproduktion Pointer, Viewport, Snap, Clip-ID und Modellrevision zwischen Release und Commit gemeinsam erfassen. | Hoher Nutzen bei bestätigtem Fehler. Eine Änderung am Drop-Verhalten benötigt vorher einen reproduzierbaren Fehlschlag und Tests für Gruppen, Snap, Ripple und Undo. |

Der Anteil von Serialisierung und Autosave an einzelnen GUI-Ausreißern
ist offen. Dasselbe gilt für Prozess-GPU-Auslastung und spezifischen
VRAM-Verbrauch im produktiven Grafikpfad, hochfrequente Interaktion bei
180 Hz, viele unterschiedliche und lange komprimierte Audioquellen
sowie realistische Materialmixe mit H.265 oder VFR. Die synthetische
Clipdichte und die Auflösung sind getrennt variiert. Der Codec-Mix
ist in dieser Baseline bewusst auf H.264 und PCM begrenzt.

## Vorschlag für Phase 2

Phase 2 zunächst auf das Öffnen des 500-Cut-Projekts konzentrieren.
Für die unveränderte Referenz und jeden Kandidaten die synchronen
Zeiten von XML-Prüfung, MLT-Graph und Timeline-Modell erfassen.
Dann den größten wiederholten Teilaufwand in einer isolierten
Teilphase ändern. Als Zielgröße dienen mindestens 25 % weniger
Öffnungszeit bei 500 Cuts und gleichbleibende Clippositionen,
Quellbereiche, Filter und Streamzuordnung nach Speichern und
Wiederöffnen. Die getestete 10-Cut-Referenz und UHD mit sowie ohne Proxy
decken die beiden Enden der relevanten Projekt- und Medienkomplexität ab.
Die Zielgröße wird gegen denselben aktuellen Ausgangsstand unter
geringer Stationslast bewertet.

Für wiederkehrende Regressionstests eignen sich `c100`, `c500`,
`uhd` und der jeweilige Proxyfall. Drei frische Prozesse und
alternierende Kandidatenreihenfolge machen Laständerungen sichtbar.
Das Dashboard sollte Öffnen kalt/warm, Split-Commit, Audio-Move-Commit,
P95 der GUI-Timerlücke beziehungsweise des ersten Paints sowie
gemessene Stationslast speichern. Ein separates längeres
Edit-/Undo-Profil prüft RSS nach Worker-Leerlauf und erneutem Öffnen.
Der Audioclip-Test kann Zielgleichheit, vollständiges Undo und
Stabilität von Clip-IDs als Funktionsassertionen prüfen. Für eine
physische Desktop-Abnahme auf Wayland gehören der Randdrag, die
Mehrfachauswahl und der 180-Hz-Monitor in dieselbe Prüfung.

## Git-Snapshots und Aufbewahrung

| Teilphase | Commit | Push |
| --- | --- | --- |
| Generator und Testumgebung | `539a600f0a44b077c3866b544574b6dbe18c2263` | Remote-Ref verifiziert |
| Automatisierter Messaufbau | `3e0a37a587400102c78747395b0b5ff6fb38c16c` | Remote-Ref verifiziert |
| Baseline und Architektur | `058f674244fd7ed8e4f6321eca5124b3cbd4196a` | Remote-Ref verifiziert |
| Audioclip-Verhalten | `46cc630f5aa7a8871640262806b37ece15d39571` | Remote-Ref verifiziert |
| Vergleich mit Upstream | `c5e96b1a8c0b50b80a1da3b2e634ca82ea27d68a` | Remote-Ref verifiziert |

Der Abschlusscommit ist über `git log -1 --format=%H --`
mit dem Pfad dieses Berichts auffindbar. Die Branch-Spitze lässt sich
mit `git ls-remote --heads origin refs/heads/feature/timeline-performance`
abgleichen. Die Generator- und native Smoke-Prüfung entfernten
20.856.832 und 22.437.888 Byte eigener temporärer Dateien. Der
erfolgreiche Automatisierungs-Smoke entfernte 35.442.688 Byte.
Die Bestandsmessung des Projektordners begann mit der später
eingeführten globalen Bereinigungsregel. Die nachfolgenden Teilphasen
enthalten ihre gemessenen Vorher-/Nachher-Werte im jeweiligen Abschnitt.
Das ausdrücklich abgenommene AppImage bleibt für die weitere Abnahme
und Reproduktion verfügbar.

Die Schlussprüfung glich die archivierten 48 Baseline-Prozesse,
80 framegenauen Audioclip-Drags und acht Upstream-Vergleichsprozesse
mit dem Bericht ab. Die Generatorkontrolle
`d072b74eb02c437da8d1ebf5a4447dfb` bestätigte, dass der automatische
Lauf nur Manifest und kleine Diagnosebelege archiviert. Bei der
abschließenden Bereinigung der generierten Projektkopien ging die
Projektbelegung von 10.147.786.752 auf 10.142.240.768 Byte zurück.
5.541.888 Byte regulärer Dateien wurden freigegeben.
Der separate projektübergreifende Audit liegt lokal unter
`test-work/reports/project-cleanup-20261206/`.
