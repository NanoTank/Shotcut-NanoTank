# Timeline-Performance und Bedienbarkeit · Phase 2

Copyright (C) 2026 NanoTank.

Entwicklungsbranch `feature/timeline-performance`. Die Software-Referenz
beruht auf dem Produktcode von `c8fd54fe2a0937c27a8c5117d9833d3f4b19c756`.
Die stabile Basis auf `main` ist
`711bc0bf80619af18b5d71955811a2d87a274185`. Gemessen werden pausierte
Bearbeitung, Layout, Undo und Redo. Öffnungszeiten dienen der Einordnung.

## 2.1 · Referenz und Messverfahren

Die Matrix verwendet `c10` als kleine Kontrolle, `c100`, `c500`,
`c500-wide-zoom`, `uhd`, `uhd-c500`, `filters` und `transitions`.
`mixed-edit` ergänzt 300 Cuts, drei Video- und drei Audiospuren,
drei farblich unterschiedliche H.264-Quellen und drei PCM-Quellen
von je 60 Sekunden. Effekte und Übergänge bleiben beim Bearbeiten
aktiv. Die Zielframes liegen in regulären Clips und Lücken. Die
Kontrolle mit kontinuierlichen Schnitten behält Historie und Anwendung
zwischen den Kontrollpunkten bei.

Der Messaufbau verwendet den gepinnten Qt-6.10.3-SDK-Container und
die aus dem Phase-1-Abnahmepaket extrahierten MLT-/FFmpeg-Bibliotheken.
Das Paket hat die SHA-256
`60a6d22a2cd8a7969b2cbf8c78a6e4616bd501ef2143f732c055d6125e74c77a`.
Der Diagnosecode ist über `SHOTCUT_EXTENSIONS_TESTS` an den Testbuild
gebunden. Die Layout-Staging-Variante misst die Summe tatsächlicher
JavaScript-Aufrufe mit einer monotonen Qt-Uhr. Sie zählt Layoutpässe,
Repeater-Zugriffe, Dauerlesevorgänge und Schreibvorgänge für Starts.

Die Zeitskalen unterscheiden den Undo-Commit, den Eintritt in
`QEvent::Paint`, den nächsten Event-Loop-Durchgang nach diesem Paint und
ein vorhandenes Qt-Quick-`afterRendering`-Signal. Eine ausbleibende
Rückmeldung innerhalb des festen Beobachtungsfensters wird als fehlende
Stichprobe behandelt. Die Paint-Daten zeigen die Anwendungsseite der
Darstellung. Die physische Bildausgabe auf dem KDE-Desktop gehört zur
manuellen Abnahme. Die Drag-Prüfung sendet Mausereignisse durch das
Timeline-Widget, erfasst die vollständige Geste, GUI-Timerlücken und
den Commit nach dem Release und prüft Sollspur, Sollframe und Undo.

Reproduktion setzt die vorbereiteten SDK-Eingaben und den
MLT-Exportheader voraus. Das Setup folgt Phase 1 mit
`NANOTANK_TIMELINE_BUILD_ROOT=/work/build/timeline-phase2`.
[SDK- und Paketvorbereitung](TIMELINE-PERFORMANCE-PHASE-1.md#durchführung-der-messungen)

```bash
base=build/timeline-phase2
python3 -B extensions/tests/timeline_layout_probe.py \
  "$base/runtime-fork-none" "$base/reference-probe"
probe="$base/reference-probe/bin/shotcut"
bundle="$base/accepted/usr/bin"
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
  --executable "$probe" --bundle "$bundle" --edit-reference \
  --cases c10 c100 c500 c500-wide-zoom uhd uhd-c500 filters transitions mixed-edit \
  --runs 3 --repeats 4 --timeout 120
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_diagnostics.py \
  --executable "$probe" --bundle "$bundle" --long-cuts 160 \
  --resolution 1080 --runs 1 --dwell-ms 32 --timeout 180
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_wayland.py \
  --timeout 240 -- --executable "$probe" --bundle "$bundle" \
  --cases c100 c500 --edit-reference --regular-graphics --sample-gpu \
  --runs 2 --repeats 3 --timeout 90
```

### Software-Referenz

Lauf `20bb6ca88fae4d24b87cfe09a88ac46c`. Alle 27 Prozesse bestanden.
Je Fall liefen drei Prozesse mit je vier Editiersequenzen. Die
1-Minuten-Systemlast lag beim Start zwischen 2,66 und 5,93. In
der Tabelle stehen Mediane in Millisekunden. Die Zeilenzugriffe
sind über jeweils zwölf Split- beziehungsweise Audio-Move-Operationen
summiert.

| Fall | Split | Video-Move | Audio-Move | Lift | Ripple-Löschen | Undo | Redo | Layout Split ms / Zeilen | Layout Audio-Move ms / Zeilen |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| c10 | 2,65 | 3,88 | 4,58 | 1,17 | 0,86 | 3,02 | 2,04 | 0,024 / 53 | 0,024 / 76 |
| c100 | 4,31 | 7,65 | 8,83 | 4,35 | 3,22 | 5,20 | 4,38 | 0,036 / 446 | 0,044 / 794 |
| c500 | 15,2 | 29,3 | 23,2 | 11,9 | 13,4 | 15,1 | 14,6 | 0,145 / 2420 | 0,186 / 3663 |
| c500-wide-zoom | 19,6 | 30,6 | 33,5 | 13,6 | 17,3 | 15,6 | 15,6 | 0,223 / 2420 | 0,297 / 3330 |
| uhd | 7,05 | 9,06 | 10,6 | 6,68 | 3,97 | 6,93 | 6,61 | 0,062 / 446 | 0,097 / 794 |
| uhd-c500 | 20,8 | 40,4 | 52,1 | 23,2 | 21,8 | 20,5 | 21,8 | 0,291 / 2420 | 0,212 / 1998 |
| filters | 4,53 | 7,49 | 9,21 | 4,00 | 3,42 | 5,11 | 4,85 | 0,040 / 446 | 0,049 / 794 |
| transitions | 4,73 | 8,82 | 8,06 | 3,30 | 2,46 | 4,63 | 4,10 | 0,043 / 464 | 0,042 / 789 |
| mixed-edit | 7,39 | 11,4 | 12,6 | 5,83 | 5,21 | 6,62 | 6,61 | 0,040 / 576 | 0,086 / 1189 |

Der instrumentierte JavaScript-Lauf beanspruchte bei `c500` pro
Audio-Move im Median 0,186 ms bei 23,2 ms bis zum Commit. Das
rechtfertigt einen gezielten Abbau der vielen unveränderten
Zeilenzugriffe. Der Layoutlauf allein erklärt die Commitkosten kaum.
Die gemessene erste Qt-Quick-Render-Rückmeldung nach dem Audio-Move
lag bei 28,9 ms in `c500` und 61,5 ms in `uhd-c500`, sofern im
Wartefenster ein Frame gerendert wurde. Der P95 der längsten
GUI-Timerlücke betrug 78 bzw. 111 ms.

Die kontinuierliche 1080p-Sitzung
`5f572b7983e747128c4df896a3f2031e` bestand in 15,54 s. Die folgenden
Werte enthalten weiterhin die Undo-Historie des Prozesses.

| Zusätzliche Schnitte | Parent-Producer | RSS MiB | Split Median / P95 ms im Zehnerblock | Zusatzprobe Split / Undo ms |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 368,2 | – | – |
| 40 | 41 | 1087,8 | 25,92 / 29,91 | 26,81 / 25,13 |
| 80 | 81 | 1158,1 | 31,77 / 36,19 | 27,92 / 32,32 |
| 120 | 121 | 1237,3 | 33,92 / 35,93 | 33,06 / 36,19 |
| 160 | 161 | 1300,1 | 32,66 / 39,48 | 32,67 / 31,55 |

### Oberfläche und vollständige Drags

Im privaten, virtuellen KWin-Prozess mit regulärem Videoausgabepfad
meldete Qt Quick OpenGL. Die Appdaten, der Wayland-Socket und der
D-Bus waren pro Lauf isoliert. Zwei Prozesse pro Projekt mit je
drei Editiersequenzen bestanden
(`fc61b1c2683c4015a920549ceb8c3375`). Bei `c100` und `c500`
lagen die Split-Mediane bei 4,22 bzw. 14,91 ms. Beim Audio-Move
lagen die Commit-Mediane bei 9,92 bzw. 18,19 ms, die Render-Mediane
bei 19,07 bzw. 25,35 ms. In `c500` lagen Audio-Move-P95 und Maximum
bei 70,54 ms bis zum Commit und 77,43 ms bis zur Render-Rückmeldung.
Die Prozess-CPU lag bei etwa 1,43 bis 1,68 logischen Kernen,
der höchste gemessene RSS bei 1533 MiB. GPU-Gerätewerte
umfassen andere Anwendungen auf der Arbeitsstation.

Die 48 Offscreen-Drags und 32 Wayland-Drags erreichten exakt
die gewünschten Positionen, einschließlich der vorhandenen
Snap-, Ripple- und Übergangsfälle. Die Läufe sind
`d83754051a064813b3048aeaca7c82d1` und
`320dc65567774b2a819e4b40725fa77e`. Bei den 16 Offscreen-Drags
in `c500` betrug der Median der vollständigen Geste 191,6 ms
(P95 346,8 ms). Die Geste enthält die absichtlich eingeplanten
Mausbewegungsintervalle. Die Zeit vom Release bis zum Commit
lag bei 48,43 ms im Median (P95 58,46 ms). Die längste
GUI-Timerlücke je Geste lag bei 59 ms im Median und 77 ms im P95.
Ein separater Lauf mit Render-Signal nach dem Commit
(`0faf036974e5459588f523b735f264b3`, wiederum 16 genaue Drags)
ergab 58,85 ms vom Release bis zum Render-Signal im Median und
98,53 ms im P95 und Maximum. Der zugehörige Commit-Median
betrug 51,24 ms.

### Speicherprüfung zu Beginn

Vor dem Aufbau der neuen Diagnoseumgebung belegte das Projekt
10.142.371.840 Byte. Größere Altbestände lagen in den registrierten
Adaptive-Cadence-Läufen, verschachtelten Shotcut-Prüfcheckouts und
einem SDK-Build. Die Abnahmepakete machten zusammen rund 530 MB aus.

Bei den zehn Adaptive-Cadence-Ordnern war jeweils nur die gespeicherte
Gerätenummer veraltet. Inodes, Besitzer-IDs und Registrierungsmarker
entsprachen den bestehenden Einträgen. Ihre eingebetteten
Prototyp-Skripte entsprachen bytegenau der gepinnten Git-Revision
`6c87622682279c46b52177b99e1fc32ea96ce1cf`. Beide lokalen synthetischen
Kopien des Corpus enthielten elf gleich benannte Mediendateien, davon
zehn byteidentisch. Die beiden Kopien von `T01-low.mp4` hatten je
500 Bilder in 1080p25 und einen SSIM von 0,998895 über die ersten zwölf
Bilder. Die untersuchten Ordner waren fehlgeschlagene registrierte
Automatikläufe mit archivierten Diagnosen. Der gespeicherte
Einzeldateiplan prüfte Git-Zugehörigkeit, reguläre Dateitypen und
unveränderte Metadaten. Nach Korrektur der Gerätezuordnung entfernte die
reguläre Registry-Bereinigung mit exklusiven Leases alle zehn Läufe.
Der Teilbaum sank von 4.278.652.928 auf 4.096 Byte.
Freigegebene reguläre Dateien belegten 4.278.153.216 Byte.

Bei PhotoRestoration sank die sichtbare Projektbelegung um
20.856.332.288 Byte. Die protokollierte Freigabe lag bei
13.524.262.912 Byte. Von der Differenz über 7.332.069.376 Byte
liegen 7.313.977.344 Byte weiterhin als 21.910 Hardlinks im
gemeinsam genutzten uv-Cache vor. Belegt wurde das durch Abgleich
von Inode, Dateigröße und Änderungszeit mit dem früheren Plan.
Die restlichen 18.092.032 Byte lassen sich in der alten Messung
nicht je Verzeichnisblock und Hardlink nachträglich auflösen.

Eine separat geprüfte Altbereinigung entfernte 1.184.370.688
Byte. Die Kandidaten waren ein erneut erzeugter synthetischer
Testcorpus, ein extrahiertes Paket aus einem fehlgeschlagenen Lauf
und ein durch den abgenommenen Exportstand abgelöstes AppImage.
Der per Datei geprüfte Plan liegt lokal unter
`test-work/reports/timeline-phase2-cleanup/`.

Der vorgefundene SDK-Build enthielt CMake-, Objekt- und
MOC-Ausgaben, teilweise mit Containerbesitzkennung. Der Werkbaum
wurde getrennt geprüft und mit exklusiven Leases bereinigt.
Freigegeben wurden weitere 833.011.712 Byte. Historische
verschachtelte Shotcut-Quellstände und Git-Daten bleiben
für die belegte Historie erhalten. Das zuletzt bereitgestellte
separate Export-UX-Layoutpaket liegt weiter zur Abnahme vor.

Nach Teilphase 2.1 belegte das Projekt 6.435.069.952 Byte.
Die drei geprüften Altbereinigungen und die abschließend entfernten
generierten Berichtskopien gaben zusammen 6.295.543.808 Byte frei.
Die Testläufe räumten ihre Arbeitsverzeichnisse über die Registry ab.
Der Referenzbuild, die entpackte Laufzeit und SDK-Eingaben werden
für die nächsten Vorher-/Nachher-Messungen und den Paketbau verwendet.

## 2.2 · Layout nach lokalen Änderungen

`Track.qml` bündelt die gemeldeten Änderungen bis zum nächsten
Event-Loop-Durchgang. Einfügungen, Entfernungen, Zeilenverschiebungen
und Daueränderungen markieren den betroffenen Bereich. Ab dessen
Ende genügt der erste Delegate mit unverändertem Start als Nachweis,
dass die folgenden Positionen und die Gesamtdauer gleich bleiben.
Ändert Ripple die Länge vor dem nachfolgenden Abschnitt, läuft die
Neuberechnung bis zur letzten betroffenen Zeile weiter. Ein Wechsel
des Modell-Roots und ein Drag-Platzhalter lösen einen vollständigen
Lauf aus. Bereits korrekte Startwerte werden beibehalten, die
Dauerbindung bleibt am jeweiligen Modellwert.

Gemessen wurde dieselbe Binärdatei mit zwei getrennt gestagten
QML-Bäumen. Die Reihenfolge war Referenz, Layout, Layout, Referenz.
Je Durchgang liefen fünf Projekte mit je vier Editiersequenzen.
Alle 20 Prozesse bestanden. Die 1-Minuten-Systemlast lag zwischen
3,19 und 31,03. Die Laufzeiten dieser Messfolge streuen entsprechend.
Die Tabelle zählt Repeater-Zugriffe über acht Operationen bzw.
48 Undo- oder Redo-Schritte je Fall. Bei einzelnen Moves fiel
ein später Layoutlauf außerhalb des Beobachtungsfensters.

| Fall | Split | Video-Move | Audio-Move | Ripple-Löschen | Undo | Redo |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| c10 | 35 → 25 | 42 → 38 | 53 → 43 | 26 → 16 | 227 → 186 | 211 → 165 |
| c100 | 298 → 32 | 520 → 56 | 530 → 56 | 505 → 307 | 2659 → 545 | 2702 → 514 |
| c500 | 1844 → 32 | 1655 → 56 | 2331 → 49 | 2632 → 1228 | 11616 → 1467 | 14042 → 1432 |
| c500-wide-zoom | 1844 → 32 | 1324 → 28 | 1665 → 49 | 2632 → 1228 | 11616 → 1479 | 14042 → 1432 |
| uhd-c500 | 1844 → 32 | 1655 → 35 | 1665 → 35 | 2632 → 1228 | 11616 → 1482 | 14042 → 1432 |

Die beiden `c500`-Varianten schrieben bei den acht Splits jeweils
16 Startwerte und bei Ripple-Löschungen jeweils 1212. Die Einsparung
betrifft vor allem Abfragen unveränderter Delegates. Bei einem
Ripple-Löschen werden die Zeichenpositionen des gesamten
verschobenen Abschnitts weiterhin aktualisiert. In beiden Builds
wurden acht Split-, sieben Audio-Move-, acht Ripple-Lösch- und je
48 Undo- und Redo-Layoutpässe erfasst. Der instrumentierte
Layout-Median beim Split lag in den beiden `c500`-Durchgängen bei
0,027 bis 0,032 ms mit dem neuen Code. Auf der Referenzseite lag
der erste Durchgang bei 0,300 ms. Der Anteil an der Commit-Zeit
bleibt klein.

Messläufe in Reihenfolge
`782656f27e5b41d18743a3ec93b169af`,
`2432670f8cad47b7a4ce6f4294d745e6`,
`d299dc551a9244d0ba0539749a0c9f55`,
`d0d82805f3064ac1a221288408355d16`.
Die erste Geometrie- und Undo-Prüfung bestand in `c100`, `c500`,
`transitions` und `mixed-edit`
(`817b5ae66b2849ce9af633db7d22b377`).

Alle 80 framegenauen Audioclip-Drags bestanden erneut. 48 liefen
Offscreen (`9c3099661aaa4e38a5f10235d058867b`), 32 im virtuellen
KWin (`3b707bd0e7b847d69c9356ccdff4467a`). Bei den 16 Drags in
`c500` lagen der Release-Commit bei 54,14 ms im Median und
93,77 ms im P95 und Maximum. Das Render-Signal folgte nach
65,55 ms im Median und 104,00 ms im P95 und Maximum. Der
sporadische Sprung ans Timeline-Ende trat in dieser Matrix nicht auf.

Die Test-Registry räumte die erfolgreichen Testprojekte auf.
Zwei byteidentische Binärkopien der Layout-Messumgebungen wurden
durch Hardlinks auf den weiterhin benötigten Diagnosebuild ersetzt.
Die Projektbelegung sank dabei von 6.650.372.096 auf 6.263.218.176
Byte. Die beiden Kopien belegten zusammen 387.502.080 Byte. Die
ausstehenden Vergleichstests verwenden die beiden gestagten
QML-Varianten und denselben Bibliothekssatz weiter.
