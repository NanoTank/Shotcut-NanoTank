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
