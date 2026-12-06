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
MLT basiert auf `0926a754`, FFmpeg auf `c867e135`. Der
Messrechner lief mit Ubuntu 26.04.1 LTS, Kernel 7.0.0-44, einem
Ryzen 9 7950X mit 16 Kernen und 32 Threads sowie 64 GB RAM.
Die Zielumgebung verwendet KDE Plasma, RTX 4070 und einen
3440 × 1440-Bildschirm mit 180 Hz. Die automatisierten Tests
verwenden eine eigene 1280 × 900-Oberfläche und eigene Appdaten.
Tests und Builds laufen mit reduzierter CPU- und I/O-Priorität.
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

## 2.3 · Clip-Operationen und Undo

Ein optionaler Linux-Preload erfasst die Dauer und Anzahl der
Clipinfo- und Cut-Abfragen sowie das Schreiben und Einlesen von
MLT-XML auf dem GUI-Thread. Bei Editierkommandos endet das
Messfenster mit dem ersten `QUndoStack::indexChanged` der Operation.
Das erfasst bei einem Move auch den verzögerten Commit nach
Rückgabe von `TimelineDock::moveClip`. Die Zeiten können
sich bei verschachtelten Aufrufen überlappen. Das Profiling
läuft getrennt von den regulären Latenzvergleichen.

Das Referenzprofil nach der Layoutänderung
(`45b89d25787e4e1cb04ee8d61dd3b0a4`) zeigte in `c500`
folgende Mediane über jeweils drei Operationen. In dieser Messung
stieg die Systemlast. Die Aufrufzahlen dienen zum Zuordnen der
Arbeit innerhalb des Commits.

| Operation | Clipinfo-Aufrufe | Clipinfo ms | XML schreiben Aufrufe / ms | XML einlesen Aufrufe / ms |
| --- | ---: | ---: | ---: | ---: |
| Split | 1339 | 1,306 | 3 / 9,127 | 1 / 0,983 |
| Video-Move | 1263 | 1,765 | 2 / 9,854 | 0 / 0 |
| Audio-Move | 2223 | 4,094 | 2 / 11,359 | 0 / 0 |
| Lift | 1338 | 1,821 | 2 / 10,269 | 0 / 0 |
| Ripple-Löschen | 1330 | 1,683 | 2 / 8,418 | 0 / 0 |
| Undo nach Split | 8 | 0,013 | 0 / 0 | 1 / 1,408 |

Der MLT-Aufruf für vollständige Clipinformationen summiert die
Dauern aller vorherigen Einträge. Eine ID-Suche über eine ganze
Spur hatte dadurch eine quadratische Komponente. Bei der Auswahl
und ID-Suche werden nun Cut und Parent direkt geprüft. Nur der
Treffer einer ID-Suche benötigt die zusätzlichen Positionsdaten.
Im Undo-Diff entfallen Wrapper für Clipinformationen, die
lineare Suche nach den verbliebenen IDs und das Öffnen einer
Playlist für bereits korrekt einsortierte Einträge. Die
gespeicherten Quellbereiche stammen weiterhin aus dem MLT-Clipinfo-Datensatz.

Das Überschreiben erstellte für jeden Aufruf eine temporäre
Ergebnis-Playlist und serialisierte diese in einen Rückgabewert.
Die Aufrufer verwerfen diesen Rückgabewert. Die Undo-Kommandos
verwenden ihre eigenen Snapshots und Positionsdaten. Das
Überschreiben führt jetzt nur die Editieroperation aus. Beim
einzelnen Split kann der Undo-Snapshot desselben Producers als
XML-Quelle für die neue Hälfte dienen. Die Wiederverwendung
prüft die konkrete Spur und Zeile. Mehrfachsplits können
gemeinsam genutzte Producer während des Kommandos verändern
und erstellen den Producer daher weiterhin aus seinem aktuellen
Zustand. Track-Snapshots und Wiederherstellung bleiben erhalten.

Der gepaarte Profillauf `72b796703082422b809aafc9836b85f4` mit
dem neuen Layout in beiden Varianten bestätigt die Arbeitseinsparung.
In `c500` sank der Median der vollständigen Clipinfo-Abfragen vom
Audio-Move von 2223 auf 1067, vom Video-Move von 1263 auf 1061
und vom Undo nach Video-Move von 181 auf 56. Die Anzahl der
XML-Serialisierungen sank je Move von zwei auf eine. Beim Undo
des Video-Moves entfiel die einzige Serialisierung. Ein Split
und sein Redo benötigen zwei statt drei Schreibvorgänge.

| c500, profiliert | Clipinfo ms vorher → nachher | Commit ms vorher → nachher |
| --- | ---: | ---: |
| Split | 0,783 → 0,719 | 23,18 → 18,48 |
| Video-Move | 0,889 → 0,504 | 55,10 → 45,89 |
| Audio-Move | 2,535 → 0,537 | 27,36 → 19,52 |
| Lift | 1,442 → 0,657 | 17,64 → 15,71 |
| Ripple-Löschen | 1,435 → 1,432 | 20,28 → 15,63 |
| Undo nach Video-Move | 0,221 → 0,042 | 65,06 → 35,77 |

Der Profillauf besteht aus drei Wiederholungen pro Projekt
und Variante. Die späteren Latenzvergleiche ohne Preload
dienen zur Bewertung der Zielwerte.

```bash
base=build/timeline-phase2
mlt_source=.local-sdk/sources/mlt-0926a754fcb85b0a1a61a89c56e2a03ff3ea8270
cc -std=c11 -O2 -Wall -Wextra -Werror -fPIC -shared -pthread \
  -I"$mlt_source/src" -I.local-sdk/mlt-config/src/framework \
  extensions/tests/timeline_mlt_probe.c -ldl -o "$base/mlt-probe.so"
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
  --executable "$base/operation-candidate/bin/shotcut" \
  --baseline-executable "$base/operation-reference/bin/shotcut" \
  --bundle "$base/accepted/usr/bin" --cases c100 c500 \
  --mlt-probe "$base/mlt-probe.so" --edit-reference --runs 1 --repeats 3 --timeout 120
```

In den historischen Prüfcheckouts wurden die beiden
abgelösten AppImages von `f5487205` und `71adf028` samt
Sidecars sowie ein temporärer Installationsbaum entfernt.
Paketmanifeste, Prüfsummen, Commit-Erreichbarkeit, Git-Zugehörigkeit
und Dateileases wurden vor der Entfernung geprüft. Das Projekt
belegte 6.506.549.248 Byte davor und 5.729.910.784 Byte danach.
Die entfernten regulären Dateien belegten 775.815.168 Byte.

### Gepaarte Editiermatrix

Alle 36 Prozesse im Lauf `6c78e013a8d942f1a62d539f088ec370`
bestanden. Die Varianten verwendeten dieselben Medien, Bibliotheken
und Zielframes. Die Varianten- und Fallreihenfolge wechselte nach
dem ersten Durchgang. Dadurch liegen je Fall acht Stichproben
pro Editieroperation und 48 pro Undo und Redo vor. Die
1-Minuten-Systemlast bei Prozessstart lag zwischen 8,34 und 18,23.
Die Rechnernutzung im Hintergrund und einzelne Funktionsprüfungen
mit niedrigerer Priorität variierten während des Laufs.

Die Werte sind **Median / P95 / Maximum in ms**. Die Pfeile
führen vom Phase-1-Produktcode zum Stand mit den Optimierungen
aus 2.2 und 2.3. Bei acht Stichproben entspricht das empirische
P95 dem Maximum.

| Fall | Split | Video-Move | Audio-Move |
| --- | ---: | ---: | ---: |
| c10 | 3,86 / 11,02 / 11,02 → 3,53 / 10,33 / 10,33 | 5,58 / 9,69 / 9,69 → 4,42 / 8,97 / 8,97 | 5,14 / 11,75 / 11,75 → 4,99 / 9,76 / 9,76 |
| c100 | 4,86 / 9,33 / 9,33 → 6,89 / 9,91 / 9,91 | 10,43 / 18,77 / 18,77 → 10,51 / 15,03 / 15,03 | 10,47 / 13,38 / 13,38 → 10,39 / 20,30 / 20,30 |
| c500 | 27,38 / 37,72 / 37,72 → 20,94 / 27,89 / 27,89 | 63,71 / 86,20 / 86,20 → 69,28 / 94,46 / 94,46 | 31,92 / 132,33 / 132,33 → 32,74 / 120,53 / 120,53 |
| c500-wide-zoom | 25,09 / 40,76 / 40,76 → 30,65 / 58,09 / 58,09 | 72,04 / 120,85 / 120,85 → 67,28 / 114,90 / 114,90 | 50,30 / 116,62 / 116,62 → 54,02 / 102,49 / 102,49 |
| uhd | 10,81 / 24,49 / 24,49 → 12,38 / 18,06 / 18,06 | 17,98 / 35,72 / 35,72 → 13,46 / 38,61 / 38,61 | 24,81 / 52,26 / 52,26 → 17,20 / 58,66 / 58,66 |
| uhd-c500 | 54,25 / 73,29 / 73,29 → 38,98 / 53,97 / 53,97 | 133,97 / 187,92 / 187,92 → 111,24 / 147,50 / 147,50 | 74,96 / 173,18 / 173,18 → 59,04 / 114,58 / 114,58 |
| filters | 6,77 / 11,28 / 11,28 → 5,19 / 10,69 / 10,69 | 12,18 / 18,92 / 18,92 → 9,60 / 14,87 / 14,87 | 17,10 / 25,54 / 25,54 → 12,02 / 20,59 / 20,59 |
| transitions | 5,88 / 7,81 / 7,81 → 8,15 / 10,54 / 10,54 | 10,97 / 19,09 / 19,09 → 15,00 / 29,69 / 29,69 | 11,11 / 22,36 / 22,36 → 10,11 / 18,98 / 18,98 |
| mixed-edit | 9,58 / 15,52 / 15,52 → 8,32 / 11,55 / 11,55 | 13,73 / 27,40 / 27,40 → 15,46 / 24,93 / 24,93 | 13,94 / 26,23 / 26,23 → 15,10 / 39,12 / 39,12 |

| Fall | Lift | Ripple-Löschen | Undo | Redo |
| --- | ---: | ---: | ---: | ---: |
| c10 | 1,59 / 2,69 / 2,69 → 1,55 / 3,13 / 3,13 | 1,35 / 2,72 / 2,72 → 1,29 / 1,93 / 1,93 | 4,10 / 11,02 / 16,48 → 3,52 / 11,48 / 18,35 | 3,10 / 15,30 / 30,81 → 2,68 / 15,91 / 17,77 |
| c100 | 5,85 / 9,65 / 9,65 → 6,78 / 10,38 / 10,38 | 4,89 / 10,20 / 10,20 → 5,08 / 7,93 / 7,93 | 6,66 / 15,13 / 25,01 → 8,06 / 16,54 / 22,03 | 4,69 / 15,74 / 17,68 → 5,64 / 17,05 / 21,06 |
| c500 | 17,06 / 49,84 / 49,84 → 13,27 / 49,34 / 49,34 | 21,48 / 45,34 / 45,34 → 18,47 / 27,84 / 27,84 | 20,69 / 72,98 / 115,76 → 18,13 / 73,20 / 83,04 | 23,51 / 82,13 / 109,00 → 20,77 / 73,25 / 121,09 |
| c500-wide-zoom | 20,08 / 52,02 / 52,02 → 19,07 / 37,16 / 37,16 | 20,96 / 39,46 / 39,46 → 20,14 / 38,80 / 38,80 | 28,69 / 108,36 / 138,58 → 21,14 / 97,22 / 110,54 | 27,60 / 106,04 / 139,40 → 23,29 / 107,75 / 124,98 |
| uhd | 11,32 / 24,61 / 24,61 → 6,66 / 19,57 / 19,57 | 10,11 / 20,95 / 20,95 → 9,04 / 12,24 / 12,24 | 15,39 / 47,24 / 57,15 → 15,29 / 39,42 / 43,07 | 10,12 / 35,46 / 50,18 → 8,98 / 42,24 / 57,64 |
| uhd-c500 | 33,88 / 96,71 / 96,71 → 35,87 / 70,44 / 70,44 | 47,65 / 84,66 / 84,66 → 35,41 / 83,20 / 83,20 | 38,69 / 130,15 / 139,03 → 29,07 / 108,25 / 179,36 | 46,48 / 143,95 / 183,70 → 37,05 / 105,27 / 146,22 |
| filters | 6,68 / 8,32 / 8,32 → 4,99 / 10,62 / 10,62 | 5,91 / 7,99 / 7,99 → 4,23 / 15,64 / 15,64 | 7,22 / 23,31 / 35,05 → 7,57 / 19,31 / 22,87 | 6,65 / 23,24 / 37,65 → 6,79 / 21,81 / 24,45 |
| transitions | 4,94 / 10,86 / 10,86 → 3,59 / 5,69 / 5,69 | 3,69 / 8,35 / 8,35 → 3,85 / 6,12 / 6,12 | 7,20 / 17,55 / 29,55 → 6,78 / 21,46 / 25,17 | 4,73 / 12,76 / 21,56 → 5,51 / 15,19 / 18,58 |
| mixed-edit | 6,54 / 17,32 / 17,32 → 6,04 / 14,27 / 14,27 | 6,30 / 15,70 / 15,70 → 9,16 / 13,89 / 13,89 | 9,47 / 28,85 / 33,75 → 10,18 / 29,59 / 32,83 | 9,91 / 24,26 / 34,47 → 8,41 / 22,28 / 29,65 |

Die `c500`-Splits committen im Median rund 24 % schneller,
die `uhd-c500`-Splits rund 28 %. Bei `uhd-c500` sinken die
Medianzeiten um 17 % beim Video-Move, um 21 % beim Audio-Move,
um 25 % bei Undo und um 20 % bei Redo. Die Ziele von 40 % für
Moves und Split und 30 % für Undo und Redo werden in dieser
Matrix nicht erreicht. Bei `c500` steigen beide Move-Mediane,
bei weitem Zoom der Split-Median und bei `transitions`
der Split- und Video-Move-Median. `c10` zeigt keinen Anstieg
der Commit-Mediane. Die wiederholten Werte und die reguläre
Grafikmessung unten zeigen, wie stark die End-to-End-Zeiten
zwischen Lastprofilen variieren.

Die GUI-Timerlücken und das erste Qt-Quick-Render-Signal
zeigen die Auswirkung auf die Anwendung im selben Messfenster.
Werte sind jeweils Median / P95 / Maximum in Millisekunden.

| Fall | Aktion | GUI-Timerlücke | Render-Rückmeldung |
| --- | ---: | ---: | ---: |
| c500 | Split | 28,00 / 40,00 / 40,00 → 21,00 / 29,00 / 29,00 | 38,50 / 57,20 / 57,20 → 31,71 / 38,67 / 38,67 |
| c500 | Video-Move | 64,00 / 86,00 / 86,00 → 69,50 / 94,00 / 94,00 | 70,72 / 103,39 / 103,39 → 77,74 / 101,67 / 101,67 |
| c500 | Audio-Move | 33,00 / 133,00 / 133,00 → 33,50 / 121,00 / 121,00 | 38,33 / 142,62 / 142,62 → 41,17 / 139,32 / 139,32 |
| c500 | Undo | 35,50 / 75,00 / 118,00 → 34,00 / 77,00 / 84,00 | 32,11 / 93,51 / 127,60 → 32,21 / 84,65 / 92,59 |
| c500 | Redo | 25,50 / 83,00 / 111,00 → 23,50 / 74,00 / 122,00 | 32,93 / 89,99 / 132,17 → 27,20 / 80,60 / 133,44 |
| c500-wide-zoom | Split | 26,50 / 42,00 / 42,00 → 32,00 / 58,00 / 58,00 | 42,03 / 52,56 / 52,56 → 46,14 / 72,99 / 72,99 |
| c500-wide-zoom | Video-Move | 72,00 / 122,00 / 122,00 → 67,50 / 115,00 / 115,00 | 81,34 / 135,73 / 135,73 → 77,24 / 123,51 / 123,51 |
| c500-wide-zoom | Audio-Move | 50,50 / 117,00 / 117,00 → 54,50 / 104,00 / 104,00 | 65,89 / 129,71 / 129,71 → 61,84 / 112,52 / 112,52 |
| c500-wide-zoom | Undo | 43,00 / 111,00 / 140,00 → 43,50 / 100,00 / 114,00 | 47,79 / 121,97 / 154,92 → 46,86 / 111,21 / 134,64 |
| c500-wide-zoom | Redo | 29,00 / 107,00 / 140,00 → 28,00 / 109,00 / 141,00 | 36,52 / 116,30 / 155,66 → 35,42 / 125,98 / 141,74 |
| uhd-c500 | Split | 55,50 / 75,00 / 75,00 → 39,50 / 55,00 / 55,00 | 69,15 / 94,85 / 94,85 → 49,73 / 72,96 / 72,96 |
| uhd-c500 | Video-Move | 134,50 / 188,00 / 188,00 → 111,00 / 148,00 / 148,00 | 150,05 / 210,37 / 210,37 → 121,62 / 157,23 / 157,23 |
| uhd-c500 | Audio-Move | 75,50 / 174,00 / 174,00 → 59,00 / 115,00 / 115,00 | 97,74 / 187,29 / 187,29 → 65,76 / 140,99 / 140,99 |
| uhd-c500 | Undo | 59,50 / 133,00 / 140,00 → 47,50 / 111,00 / 180,00 | 61,98 / 148,21 / 160,54 → 54,20 / 124,46 / 187,75 |
| uhd-c500 | Redo | 48,50 / 149,00 / 185,00 → 40,50 / 106,00 / 147,00 | 60,33 / 164,86 / 197,03 → 53,61 / 116,08 / 156,38 |

Die CPU-Werte sind die Mediane der pro Prozess gemittelten
Auslastung. 100 % entsprechen einem logischen Kern. RSS ist
der größte Stichprobenwert der beiden Prozesse je Variante.

| Fall | CPU % vorher → nachher | RSS MiB vorher → nachher |
| --- | ---: | ---: |
| c10 | 124,2 → 116,0 | 1233,6 → 1241,1 |
| c100 | 177,3 → 188,1 | 1070,6 → 1044,8 |
| c500 | 158,4 → 157,5 | 1328,4 → 1354,6 |
| c500-wide-zoom | 249,4 → 250,8 | 1352,7 → 1392,2 |
| uhd | 565,2 → 567,6 | 3077,3 → 3038,1 |
| uhd-c500 | 407,6 → 398,7 | 2431,2 → 2435,0 |
| filters | 193,5 → 195,7 | 1102,9 → 1099,2 |
| transitions | 182,8 → 178,7 | 822,1 → 803,9 |
| mixed-edit | 228,9 → 223,8 | 1650,8 → 1635,4 |

Die Zahl der erfassten Layout-Zugriffe über acht `c500`-Splits
fällt im Gesamtvergleich von 1844 auf 32. Die acht
Layoutpässe und acht eingefügten Zeilen bleiben gleich.
Bei Ripple-Löschungen sinken die Zugriffe von 2632 auf 1228
in jeweils acht Pässen bei gleichbleibenden 16 entfernten Zeilen.
Undo und Redo durchlaufen jeweils 48 Layoutpässe.
Die Zugriffe sinken von 11616 auf 1488 bei Undo und
von 14042 auf 1432 bei Redo. Der Layout-Median des Split
sinkt von 0,396 auf 0,051 ms.

Die Zustandsprüfung in `c100`, `transitions` und `mixed-edit`
bestand einschließlich Ripple, Snap, spurübergreifender Moves,
Undo, Redo und Wiederöffnen (`ffa070c176f94103812a61a122ab434a`).
Ein früher Versuch verglich die MLT-Ladealiase `avformat` und
`avformat-novalidate` als unterschiedliche Dienste. Die Prüfung
normalisiert diese Aliase und vergleicht weiterhin Quelle,
Position, Quellbereich, Spuren, Lücken und Markerzustand.

Die gezielte Prüfung zweier Audiocuts mit gemeinsamem Parent
bestand auf Referenz und Kandidat. Der anschließende Split-Undo
eines Videocuts derselben Fixture ließ in beiden Builds dieselbe
12-Frame-Verkürzung zurück. Die Signaturen stimmen nach Abgleich
der Fixture-Pfade und MLT-Ladealiase überein
(`738f3c02675242068e957ff92c923da5`, `5fa6578f385743b79d68f83aebaf6d66`).
Dieser bestehende Undo-Fehler bleibt offen.

Nach den gepaarten Profilen wurden die dafür erzeugten
Referenzstufen entfernt. Die Projektbelegung lag davor bei
6.451.830.784 Byte und danach bei 6.242.103.296 Byte.
Die freigegebenen regulären Dateien belegten 205.778.944 Byte.

### Gepaarte Messung mit regulärer Videoausgabe

Im isolierten virtuellen KWin bestanden alle acht Prozesse
(`65e4de397dbf4ecc9bc7ea3331906f59`). Bei Prozessstart lag die
1-Minuten-Systemlast zwischen 1,64 und 6,16. Je Fall und Programmstand
liefen vier Editiersequenzen. Für Split und Move entspricht das
empirische P95 bei vier Stichproben dem Maximum. Undo und Redo
umfassen je 24 Stichproben. Die Werte sind **Median / P95 / Maximum in ms**.

| Fall | Split | Video-Move | Audio-Move | Undo | Redo |
| --- | ---: | ---: | ---: | ---: | ---: |
| c100 | 4,36 / 5,91 / 5,91 → 4,22 / 4,64 / 4,64 | 6,46 / 12,91 / 12,91 → 6,94 / 14,75 / 14,75 | 8,56 / 13,05 / 13,05 → 7,57 / 10,20 / 10,20 | 5,29 / 9,57 / 10,68 → 4,88 / 8,14 / 10,22 | 4,15 / 11,61 / 19,62 → 4,07 / 7,60 / 13,04 |
| c500 | 17,57 / 29,67 / 29,67 → 15,86 / 31,06 / 31,06 | 47,77 / 71,42 / 71,42 → 54,55 / 66,69 / 66,69 | 26,18 / 49,18 / 49,18 → 18,74 / 80,09 / 80,09 | 19,61 / 44,23 / 64,38 → 17,62 / 50,54 / 70,44 | 19,28 / 54,35 / 64,43 → 20,57 / 43,97 / 48,32 |
| c500-wide-zoom | 21,29 / 30,60 / 30,60 → 14,76 / 17,77 / 17,77 | 34,29 / 48,93 / 48,93 → 35,24 / 55,76 / 55,76 | 21,87 / 39,55 / 39,55 → 19,92 / 36,18 / 36,18 | 14,06 / 40,14 / 53,47 → 15,04 / 42,07 / 54,40 | 15,58 / 39,72 / 47,88 → 15,03 / 44,23 / 62,71 |
| transitions | 4,65 / 9,61 / 9,61 → 4,21 / 7,65 / 7,65 | 9,32 / 13,20 / 13,20 → 10,83 / 19,97 / 19,97 | 5,85 / 11,52 / 11,52 → 7,80 / 13,01 / 13,01 | 4,18 / 9,26 / 12,30 → 4,66 / 11,25 / 22,04 | 3,55 / 8,36 / 10,33 → 4,12 / 12,44 / 16,97 |

Der Split-Median bei weitem Zoom sank um 31 %. Beim Audio-Move
in `c500` sank der Commit-Median um 28 % und die erste
Render-Rückmeldung im Median von 34,34 auf 27,31 ms. Das
langsamste der vier Render-Signale stieg von 60,47 auf 95,95 ms.
Der Video-Move-Median stieg in allen vier Fällen. Die gepaarten
Messungen zeigen geringere Layout-, Clipinfo- und XML-Arbeit
bei weiterhin hohen und schwankenden Latenzen einzelner Bearbeitungen.
Die Zielwerte für Commit und P95 sind insgesamt nicht erreicht.
Die CPU-Mittelwerte in `c500` lagen bei 160,2 und 157,9 % eines
logischen Kerns, der maximale RSS bei 1542,2 und 1522,4 MiB.
Die GPU-Stichproben messen das gesamte Gerät. Eine Zuordnung
der Auslastung oder des VRAM zu Shotcut ist daraus nicht möglich.

```bash
base=build/timeline-phase2
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_wayland.py \
  --timeout 480 -- --executable "$base/operation-candidate/bin/shotcut" \
  --baseline-executable "$base/reference-probe/bin/shotcut" \
  --bundle "$base/accepted/usr/bin" --cases c100 c500 c500-wide-zoom transitions \
  --edit-reference --regular-graphics --sample-gpu --runs 1 --repeats 4 --timeout 100
```

### Sitzung mit 160 aufeinanderfolgenden Schnitten

Referenz und Kandidat bestanden nacheinander in jeweils 15,84 s
(`d07f480abf584020b70b3b91ccd84e57`, `836091aeb6dd471980abac46c2268b3d`).
Die 1-Minuten-Systemlast lag bei 5,59 und 5,09, die CPU-Mittelwerte
bei 198,1 und 197,3 % eines logischen Kerns. Die Undo-Historie blieb
während jedes Laufs im Prozess. Die Split-Zeiten beziehen sich auf
die letzten zehn Schnitte vor dem jeweiligen Kontrollpunkt.

| Zusätzliche Schnitte | Parent-Producer beider Builds | RSS MiB vorher → nachher | Split Median / P95 / Maximum ms vorher → nachher |
| ---: | ---: | ---: | ---: |
| 0 | 1 | 356,3 → 367,6 | – |
| 40 | 41 | 1094,2 → 1074,6 | 33,09 / 36,23 / 36,23 → 28,83 / 34,62 / 34,62 |
| 80 | 81 | 1144,2 → 1135,8 | 29,49 / 32,04 / 32,04 → 38,07 / 46,02 / 46,02 |
| 120 | 121 | 1205,1 → 1239,1 | 35,85 / 39,61 / 39,61 → 34,21 / 36,29 / 36,29 |
| 160 | 161 | 1287,2 → 1310,6 | 41,17 / 49,03 / 49,03 → 31,68 / 35,01 / 35,01 |

Der niedrigere Split-Median am Ende der Sitzung ging mit weiterhin
wachsender Anzahl von Parent-Producern und steigendem Speicherbedarf
einher. Der einzelne gepaarte Lauf zeigt keinen stabilen Vorteil
über alle Kontrollpunkte.

## 2.4 · Regressionen und Abnahme

| Automatisierte Prüfung | Ergebnis auf dem Stand mit Clip- und Undo-Optimierung |
| --- | --- |
| Split, Move, Trim, Lift, Ripple-Löschen, Undo und Redo | Delegate-Geometrie und Modellzustand in `c100`, `transitions` und `mixed-edit` bestätigt. |
| Auswahl, Einrasten und Spurwechsel | Mehrfachauswahl im Modell und in den Delegates, Snap-Suche, spurübergreifende Video- und Audio-Moves sowie absichtlicher Ripple-Move ans Spur-Ende geprüft. |
| Speichern und Wiederöffnen | Gesplitteter Clip, Quellbereiche, Spuren, Lücken und Marker einschließlich clipgebundenem Kapitelmarker verglichen. |
| SpeedRamp | Vorschau, XML und dekodierter Export bei 25 fps sowie Qt- und XML-Prüfungen bei 30000/1001 fps bestanden (`c79a9d7c66b94953bf264aa00e0550af`). |
| SpeedZoom | Timeline, Eigenschaften, Undo/Redo, Wiederöffnen und dekodierter Video-/Audioexport bestanden (`43db2a59f93a4f0aa4e756bebcfc657a`). |
| Foto-Blitz | Vorschau, Clipanker, Verschieben, Ripple, Schnitt, Undo/Redo, Wiederöffnen und Export bestanden (`1d35d0122b2f41fbb656d274253d9276`). |
| Kapitelmarker | Container- und Zeitstempelprüfung bei 25 und 30000/1001 fps bestanden (`f1ebabad95c44f8791e506fa9359dae6`, `60225a5d958e4c3cb9cf171ebcdd972a`). |
| Mehrspur-Audioexport | Beide Bildraten mit dekodierten Spuren, Zuordnungen und Containerprüfung bestanden (`cc93c0e9bc8e4ad5a60846a4b31abfaf`, `28838f8b514c44bbb75dcb3678287f19`). |

Der SpeedRamp-Test kann mit `--appdir` dieselbe entpackte
Paketstruktur wie die anderen Erweiterungstests verwenden. Dieser
Aufruf bestand auch im geprüften Kandidaten-AppDir
(`79f1c5e52f454ca2a8ec2c78a103b219`).

Der Foto-Blitz-Oberflächentest stürzte in einzelnen Läufen im
MLT-AVFormat-Pfad ab. Der Absturz war auch mit dem unveränderten
Layout reproduzierbar. Zwei zusätzliche Läufe mit der kompletten
Optimierung bestanden die Oberflächenprüfung
(`bf946d3067de4f068b5e4b70e3021019`, `34bcd74b07d3458d8762c8a5588b18b1`).
Ein Schnelllauf mit zwei gemeinsam referenzierten Audiocuts
erreichte beide Sollframes einschließlich Undo und Redo.
Der separate Shared-Parent-Split-Undo-Fehler ist in 2.3 dokumentiert.

Alle **80 Audioclip-Drags** der Regressionstestmatrix erreichten
die erwartete Spur und den erwarteten Frame. 48 liefen Offscreen
(`8d3631ff24ef452f98fa8f25de5917e1`), 32 im virtuellen
KWin (`d4626924b9f84820b1e122b58b20c09e`). Der sporadische Sprung
ans Timeline-Ende bleibt als Fehlerbericht offen. Die Geste
enthält die vorgegebenen Bewegungsintervalle. Die Tabelle
zeigt **Median / P95 / Maximum in ms**.

| Fall und Grafikpfad | Gesamte Geste | Release bis Commit | Release bis Render-Signal | GUI-Timerlücke |
| --- | ---: | ---: | ---: | ---: |
| c100, Offscreen | 180,71 / 342,22 / 342,22 | 19,16 / 25,42 / 25,42 | 24,37 / 39,53 / 39,53 | 36 / 43 / 43 |
| c500, Offscreen | 266,24 / 400,92 / 400,92 | 87,45 / 163,50 / 163,50 | 99,90 / 175,73 / 175,73 | 90 / 166 / 166 |
| transitions, Offscreen | 180,92 / 337,35 / 337,35 | 17,52 / 35,22 / 35,22 | 21,08 / 45,72 / 45,72 | 37 / 44 / 44 |
| c100, virtuelles KWin | 271,58 / 451,04 / 451,04 | 28,49 / 46,85 / 46,85 | 38,35 / 66,67 / 66,67 | 49,5 / 69 / 69 |
| transitions, virtuelles KWin | 278,50 / 464,82 / 464,82 | 22,97 / 40,87 / 40,87 | 33,65 / 52,69 / 52,69 | 51,5 / 67 / 67 |

```bash
base=build/timeline-phase2
probe="$base/operation-candidate/bin/shotcut"
bundle="$base/accepted/usr/bin"
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_phase1.py \
  --executable "$probe" --bundle "$bundle" --cases c100 c500 transitions \
  --audio-drags --runs 1 --repeats 1 --timeout 120
nice -n 12 ionice -c 3 python3 -B extensions/tests/timeline_wayland.py \
  --timeout 240 -- --executable "$probe" --bundle "$bundle" \
  --cases c100 transitions --audio-drags --runs 1 --repeats 1 --timeout 120
```

### Abnahmepaket

| Merkmal | Wert |
| --- | --- |
| Datei | `out/Shotcut-NanoTank-22d606ce-x86_64.AppImage` |
| Paketcommit | `22d606cebbd3d850e6b535a85aa90d8d499d7977` |
| SHA-256 | `524262c14fdc8aa5f9f340d08b2311bfdad3ea6c13300b20fea5d7fad2c6bca7` |

Der gepinnte AppImage-SDK-Build bestand CTest 11/11. Zum Bau
wurde der vorhandene Phase-2-Buildbaum mit denselben
Konfigurations-, Installations- und Prüfoptionen wie
`extensions/build/sdk-build.sh` weiterverwendet.
`extensions/build/package-appimage.py` verpackte den sauberen
Quellstand. Prüfsumme, eingebettetes Manifest, Übereinstimmung
der enthaltenen Shotcut-Binärdatei mit dem SDK-Installationsstand,
MLT-Overlay und Timeline-QML wurden geprüft.

| Prüfung am Paket | Lauf-ID |
| --- | --- |
| MLT-Overlay, Start, 643 Ausgabeframes, Quellframes 204/205 und PCM-Abgleich in beiden Pitch-Modi | `1f8a9abbd4c74d868a8639a342379905` |
| Timeline-Zustände in `c100`, `transitions` und `mixed-edit` | `002103cf0bd240be9d6845fb70232995` |
| SpeedRamp mit beiden Bildraten | `dad0d411e4144fa4a85bf3ec33d93b4d` |
| SpeedZoom und Blende über Farbe einschließlich Warteschlangenexport | `a51e8705315c43efa72635017e43d793` |
| Foto-Blitz mit Oberflächenprüfung und Export nach Wiederöffnen | `b8468f61985a4876958167fed69f6cac` |
| Kapitelmarker mit beiden Bildraten | `635beb9545764476a28d14f837149d41`, `b0b857df1d6e47f2a738884fa3f9aa71` |
| Mehrspur-Audioexport mit beiden Bildraten | `dc7a94c7329149c0a621a1bd5e1df0fd`, `11113c43edb4467888748d944ea27369` |

Der Paketprüflauf `590975a35f1c42d4be862ed2d1c3c222`
enthält die sieben Einzelprüfungen. Nach der MLT-Paketprüfung
verwendeten die folgenden Prüfungen dieselbe entpackte Paketstruktur.
Der Mehrspur-Audioexport lief mit `QV4_FORCE_INTERPRETER=1`.

```bash
image="$PWD/out/Shotcut-NanoTank-22d606ce-x86_64.AppImage"
python3 -B extensions/build/prepare-appimage.py --download
python3 -B extensions/tests/mlt_package_regression.py --image "$image"

scratch=$(mktemp -d)
(cd "$scratch" && "$image" --appimage-extract >/dev/null)
appdir="$scratch/squashfs-root"
python3 -B extensions/tests/timeline_phase1.py \
  --executable "$appdir/usr/bin/bin/shotcut" --bundle "$appdir/usr/bin" \
  --cases c100 transitions mixed-edit --verify --runs 1 --repeats 1 --timeout 120
python3 -B extensions/tests/forward_speed.py --appdir "$appdir"
python3 -B extensions/tests/application.py --appdir "$appdir"
python3 -B extensions/tests/camera_flash.py --appdir "$appdir" --application
python3 -B extensions/tests/chapter_markers.py --appdir "$appdir"
QV4_FORCE_INTERPRETER=1 python3 -B extensions/tests/multi_audio.py --appdir "$appdir"
rm -rf -- "$scratch"
```

Die manuellen Tests am produktiven KDE-Desktop stehen aus. Zur
Abnahme eignen sich eine längere pausierte 2160p-Bearbeitung,
Video- und Audio-Drags bei mehreren Zoomstufen, Schnitte und
eine Folge von Undo- und Redo-Schritten. Ein auftretender
Audio-Sprung benötigt Sollframe, Istframe, Spur, Zoom, Scrollposition,
Snap- und Ripple-Zustand sowie die Schritte vor dem Drop.

Für die manuelle Abnahme mit separaten Anwendungsdaten aus dem
Projektverzeichnis starten.

```bash
review_data=$(mktemp -d)
SHOTCUT_NANOTANK_APPDATA="$review_data" ./out/Shotcut-NanoTank-22d606ce-x86_64.AppImage
```

### Speicherbilanz zum Abschluss

| Größe | Belegte Bytes |
| --- | ---: |
| Projekt unmittelbar vor der abschließenden Bereinigung | 6.843.248.640 |
| Projekt nach der Bereinigung einschließlich Auditnachweisen | 3.140.706.304 |
| Rückgang der Projektbelegung | 3.702.542.336 |
| Freigegebene Blöcke regulärer Dateien nach Inode- und Hardlink-Abgleich | 3.690.332.160 |

Der Einzeldateiplan prüfte 25.268 Pfade der Phase-2-Build-,
Diagnose-, Installations- und SDK-Stufen. Die Entfernung
erfolgte nach Abgleich der Git-Zugehörigkeit, Besitzer,
Linkziele und exklusiven Dateileases. Bei 14 diagnostizierten
fehlgeschlagenen Testläufen entfernte die Test-Registry die
reproduzierbaren Arbeitsdaten. Die kompakten Belege einschließlich
der beiden Split-Undo-Repros stehen weiter in `test-work/reports/`.
Ein älterer virtueller KWin-Lauf über rund 1,3 MB blieb erhalten,
weil sein Registry-Eintrag noch als aktiv geführt wird.

Die drei Paketdateien in `out/` umfassen das neue Test-AppImage
mit 266.066.424 Byte, die Prüfsumme und sein revisionsbezogenes
Manifest. Das abgenommene Phase-1-Paket und das separat zur
Abnahme bereitstehende Export-UX-Paket sind weiter vorhanden.
Der Phase-1-Hash wurde erneut geprüft. Historische Prüfcheckouts
enthalten Git-Daten und Quellstände. Ältere Testablagen enthalten
Diagnosebelege und separat geschützte manuelle Prüfläufe.
Die Bereinigungsnachweise liegen lokal unter
`test-work/reports/timeline-phase2-cleanup/`.

### Git-Snapshots

| Teilphase | Commit | Verifizierte Remote-Ref |
| --- | --- | --- |
| 2.1 Referenz | `7e3d133bc4b8dc045e1bb657608176a61f0509bf` | `feature/timeline-performance` |
| 2.2 Layout | `89420837616346075f8c2ed82038e7f6f18dda48` | `feature/timeline-performance` |
| 2.3 Clip und Undo | `92d3c473be58af7655321cac77c03504f72ef50f` | `feature/timeline-performance` |
| 2.4 Regressionen und Paketquellstand | `22d606cebbd3d850e6b535a85aa90d8d499d7977` | `feature/timeline-performance` |
