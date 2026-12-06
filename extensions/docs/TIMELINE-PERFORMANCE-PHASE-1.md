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
