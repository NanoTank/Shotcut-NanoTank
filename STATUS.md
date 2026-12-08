# Adaptive Frame Repair · Videobereinigung

Copyright (C) 2026 NanoTank.

`feature/adaptive-cadence-repair` baut auf dem abgenommenen `main` bei
`8bbbc58e` auf. Die Bereinigung verifiziert die erkannte globale Kadenz,
entfernt die nach Freigabe geplanten Wiederholungspositionen und gibt die
verbleibenden Originalbilder mit der rational berechneten Bildrate aus.
Der Shotcut-Dialog bestand die kontrollierten Fälle 60 → 30 und 30 → 25 fps
einschließlich Dauer, Originalbildfolge und jeweils zweier Audiospuren.

Das kumulative Test-AppImage `out/Shotcut-NanoTank-3a36bb8b-x86_64.AppImage`
bestand die verpackte 2er-GUI-Prüfung. Ein erzeugter 2160p60-AV1-Clip mit
10 Bit ergab 2160p30 bei gleicher Videodauer und zwei übernommenen Audiospuren.
Die manuelle Abnahme steht aus.

[Bedienung, Zeitachse und Prüfnachweise](extensions/docs/ADAPTIVE-CADENCE-REPAIR.md)

---

# Adaptive Frame Repair · Manuell abgenommen

Copyright (C) 2026 NanoTank.

Der kumulative Integrationsbranch übernimmt die Perioden- und
Phasenstatistik der Offline-Diagnose. Er bildet die Hypothese aus
240 aufeinanderfolgenden nativen Frames und prüft sie in getrennten
Fenstern auf derselben absoluten Phase. Konkrete Wiederholungspositionen
werden weiterhin im ausdrücklich gestarteten Vollprüflauf verifiziert.

NanoTank hat die 2er-Kadenz im kumulativen AppImage aus `30dc582f` manuell
abgenommen und den vollständigen Integrationsstand ausdrücklich für `main`
freigegeben. Weitere Kadenzen werden bei konkretem praktischem Bedarf geprüft.
Das abgenommene AppImage liegt nach Umbenennung und erneuter SHA-256-Prüfung
als `out/Shotcut-NanoTank.AppImage` vor. Es enthält Timeline-Performance Phase 2
und die integrierten Erweiterungen.

[Verfahren und Abnahme](extensions/docs/ADAPTIVE-CADENCE-STATISTICAL-QUICK.md)

---

# Adaptive Frame Repair · Lokale Kadenzdiagnose

Copyright (C) 2026 NanoTank.

Das eigenständige Diagnosefenster startet über
`out/NanoTank-Kadenzdiagnose/start.sh` mit der Laufzeit des produktiven
AppImages. Es exportiert Bildpaarmesswerte, Phasenstatistik und
die bisherigen Klassifizierungsentscheidungen als anonymisierten JSON-Bericht
sowie die Bildpaartabelle als CSV. Die statistischen Hinweise gehen von einer
durchgängigen Kadenz aus.

[Start, Datenschutz und Prüfung](extensions/docs/ADAPTIVE-CADENCE-DIAGNOSTICS.md)

---

# Adaptive Frame Repair · Kumulative Integration

Copyright (C) 2026 NanoTank.

`feature/adaptive-cadence-integration` kombiniert Timeline-Performance Phase 2
mit der neuen Kadenzansicht in NanoTank Cleanup. Die Bedienoberfläche umfasst
Schnelldiagnose, ausdrücklich gestartete Vollprüfung, Reparaturplan und
Freigabe einzelner Originalpositionen für eine spätere Reparatur.
Das kumulative Abnahme-AppImage stammt aus `8e97bbdb`. Zehn Kadenz-GUI-Fälle,
56 Phase-3-Medienvergleiche und neun kumulative Paketregressionen bestanden.
Die manuelle Abnahme steht aus.

[Bedienung, Paketstand und Prüfungen](extensions/docs/ADAPTIVE-CADENCE-PHASE-4.md)

---

# Timeline-Performance · Phase 2

Copyright (C) 2026 NanoTank.

Der Entwicklungsbranch `feature/timeline-performance` begrenzt
Timeline-Layoutläufe auf betroffene Zeilen und spart Clip-Abfragen
sowie XML-Serialisierungen beim Bearbeiten. Bei acht Splits in
`c500` gingen die Layout-Zugriffe von 1.844 auf 32 zurück.
Die Commit-Zielwerte wurden insgesamt verfehlt. Die 80 geprüften
Audioclip-Drags erreichten ihre Sollposition. Der sporadische Sprung
in der produktiven KDE-Sitzung und ein bestehender Split-Undo-Fehler
mit gemeinsamem MLT-Parent bleiben offen.

Das lokale Abnahmepaket
`out/Shotcut-NanoTank-22d606ce-x86_64.AppImage` wurde aus
`22d606cebbd3d850e6b535a85aa90d8d499d7977` gebaut. CTest bestand
11/11 und die sieben Paketprüfungen bestanden. Die SHA-256 lautet
`524262c14fdc8aa5f9f340d08b2311bfdad3ea6c13300b20fea5d7fad2c6bca7`.
Die manuelle Abnahme steht aus.

[Vergleichsmessungen, Regressionen und Abnahme](extensions/docs/TIMELINE-PERFORMANCE-PHASE-2.md)

---

# Timeline-Performance · Phase 1

Copyright (C) 2026 NanoTank.

Auf `feature/timeline-performance` liegen die Baseline mit 48
isolierten Prozessläufen, Kontrollmessungen für Modell- und
Darstellungskosten sowie der Upstream-Vergleich mit gleicher
Qt-/MLT-/FFmpeg-Laufzeit. Bei 1080p stieg der Öffnungsmedian
von 1,52 s bei 100 auf 7,78 s bei 500 Cuts. Der größere Teil
der Öffnungszeit blieb bei ausgehängter Timeline-Ansicht bestehen.

80 gezielte Audioclip-Drags und der X11-Mehrfachauswahl-Repro
bestanden. Das sporadische Verhalten der produktiven KDE-Sitzung
bleibt separat zu prüfen. Die Diagnose erfolgte ohne Änderung
der produktiven Timeline-Pfade. Der Optimierungsplan wartet auf
die gemeinsame Auswertung. Adaptive Frame Repair bleibt zurückgestellt.

[Baseline, Reproduktion und Phase-2-Vorschlag](extensions/docs/TIMELINE-PERFORMANCE-PHASE-1.md)

---

# Audio-Ausgabespuren · Stabile Baseline

Copyright (C) 2026 NanoTank.

`main` enthält die visuell abgenommene Audio-Exportoberfläche seit
`e6ded8fad0ce7815e7e86cdfd7e7460f46881685`. Der Fast-Forward von
`feature/audio-export-ui-redesign` wurde auf `origin/main` verifiziert.
Dieser Stand ist die Baseline für Regressionstests der Audio-Ausgabespuren.
Das lokale Abnahmepaket im Hauptcheckout
`out/Shotcut-NanoTank-be5df469-x86_64.AppImage` wurde aus dem sauberen
Commit `be5df469461ac59b5096df5d0530fc54d51b94db` gebaut. Die SHA-256 ist
`60a6d22a2cd8a7969b2cbf8c78a6e4616bd501ef2143f732c055d6125e74c77a`.

NanoTank hat die Oberfläche visuell abgenommen und eine deutlich bessere
Bedienbarkeit bestätigt. Die GUI-Prüfung mit 1, 2, 5 und 10 Spuren, der
FFprobe-Abgleich der MP4- und MKV-Ausgaben bei beiden Bildraten sowie
CTest 11/11 bestanden. Vor der Übernahme wurden die Paketprüfsumme, die
Übereinstimmung der Binärdatei und der MLT-Pakettest erneut geprüft.
Tests, Screenshots und Paketnachweise stehen im
[Abschlussbericht](extensions/docs/AUDIO-EXPORT-UI.md).

---

# Stabilisierte Baseline für SpeedZoom und Blende über Farbe

Copyright (C) 2026 NanoTank.

`main` enthält den manuell abgenommenen Bugfix seit
`4f689a34e5ec46c0ad89313090cddf2ecb521e4c`. Der Merge wurde auf
`origin/main` verifiziert. Dieser Commit ist die Code-Baseline für
Regressionstests. Der Abnahmebericht wurde auf dem Bugfix-Branch mit
`8197ce2881cec692cf66fa0da18c11ed30cdcb50` committet und gepusht.

Das abgenommene AppImage gehört zum Quellcommit
`f5487205e22d7c528d65ff8a75fc1668513435ce`. Seine SHA-256-Prüfsumme ist
`501f0116efcf20064c0722f22daebb46afa6ac120bca420a38f1a403564be4e1`.
Bei der manuellen Abnahme traten beide gemeldeten Abstürze in den geprüften
Abläufen nicht mehr auf. Der Rich-Text-Lebensdauertest bestand erneut nach
dem Merge. Der Anwendungscode des Merge-Commits stimmt mit dem abgenommenen
Paketstand überein. [Abschlussbericht](extensions/docs/SPEEDZOOM-CRASH.md)

Adaptive Frame Repair bleibt zurückgestellt.

---

# Performance und Stabilität · Freigabe zur Übernahme nach main

Copyright (C) 2026 NanoTank.

NanoTank hat den Entwicklungsstand `ea199d3f` auf
`feature/performance-stability` auf Grundlage der bisherigen automatisierten
Prüfungen zur Übernahme nach `main` freigegeben. Dazu gehören die
Timeline- und Paketregressionen sowie die 11 bestandenen CTest-Prüfungen
und die Dialogprüfung auf Deutsch und Englisch im hellen und dunklen Theme.

Die umfangreiche praktische Langzeitabnahme steht aus. Sie wird bei der
Bearbeitung eines entsprechend großen realen Videoprojekts nachgeholt.
Die bekannten offenen Stabilitätsbefunde gelten ausdrücklich nicht als
behoben. Dazu zählen der MLT-Read-ahead-Use-after-free beim Undo nach
Ripple-Löschen, der Glaxnimate-Startbefund und der sporadische Sprung
beim Ziehen unter KDE/Wayland.
[Prüfungen und offene Befunde](PERFORMANCE_STABILITY_REPORT.md)

Das geprüfte AppImage `out/Shotcut-NanoTank-ea199d3f-x86_64.AppImage`
gehört zum Funktionsstand `ea199d3f`. Die Freigabe ergänzt ausschließlich
die Dokumentation. Ein erneuter Paketbau ist dafür nicht erforderlich.

---

# Über Shotcut · Lokale Abnahme

Copyright (C) 2026 NanoTank.

Der Dialog auf `feature/performance-stability` ab `864fdd71` zeigt die
integrierten Erweiterungen in drei Gruppen. Die Funktionsliste folgt den
vorhandenen Build-Bedingungen. Der GitHub-Link verweist auf den NanoTank-Fork.
Der Dialog liest die Revision aus dem AppImage-Manifest und kennzeichnet
Builds mit lokalen Änderungen.

Der SDK-Build des Prüfpakets bestand alle 11 CTest-Tests. Für sämtliche
Dialogtexte wurde die deutsche Übersetzung geprüft. Der Dialog ließ sich
im deutschen dunklen und im englischen hellen Theme über das Hilfemenü
öffnen, bis zu den Danksagungen scrollen und schließen. Im deutschen
hellen Theme wurden auch die Darstellung und der Zugang zu den
Danksagungen bei 448 × 330 Pixeln geprüft.

---

# Audioclip-Drag · Lokaler Abnahmestand

Copyright (C) 2026 NanoTank.

Das AppImage `out/Shotcut-NanoTank-772e0f86-x86_64.AppImage`
enthält die beiden lokal gesicherten Korrekturen auf
`feature/performance-stability`. Die SHA-256 lautet
`be4cea288a6070ccf02935322d3f29f34b0f17afe1c697681561ce04742ea574`.

- `c8cbf6ff` hält den gegriffenen Clip bei einem Strg-Drag in
  der Auswahl und bindet den verzögerten Commit an Auswahl,
  Modellstand und relatives Framedelta bei der Freigabe.
- `772e0f86` unterscheidet Playlist-Cuts mit demselben MLT-Parent
  und sichert getrennte Undo-Schritte für Moves unterschiedlicher Cuts.

Der synthetische Maus-Repro verschob im alten Paket den falschen
Audiocut ans Spurende auf Frame 368. Im neuen Paket erreichen die
beiden ausgewählten Cuts mit und ohne Strg+Alt Frame 160 und 264.
Undo und Redo stellen die vollständigen Spurfolgen wieder her.
CTest- und Paketprüfungen, Prüfsummen und Lauf-IDs stehen im
[Performance-Bericht](PERFORMANCE_STABILITY_REPORT.md#audioclip-drag--reproduktion-mit-mehrfachauswahl).

Der ursprünglich gemeldete sporadische Sprung unter KDE/Wayland
blieb in den automatisierten Tests offen. Die manuelle Abnahme
steht aus.

---

# Abschlussprüfung der Performancephase

Copyright (C) 2026 NanoTank.

Das lokale Abnahme-AppImage `out/Shotcut-NanoTank-661e2aae-x86_64.AppImage`
wurde aus dem sauberen Quellstand `661e2aae` im gepinnten SDK gebaut.
Die geprüfte SHA-256 lautet
`36f97ea78c4beb58b2637f314ddd1920d7d998a39c0b56a4a8b73b73197ada26`.
CTest bestand 11/11 (`0c171a940d35411cbd29f6624a3e683f`).
Die gezielte LongUiTask- und Spurwechsel-Prüfung bestand auch im
fertigen Paket (`2b828a9e134a43c5b43ca01162b2aa40`), mit regulärem
Programmende und maximal 8 ms GUI-Timerlücke beim Worker-Warten.
Die Prüfsummen der vorhandenen Pakete `a61bb7d7`, `c107ae2c` und
`d5c76b54` wurden erneut bestätigt.

Lokaler Vergleich der Abnahmepakete `a61bb7d7` und `d5c76b54`.
Je Paket drei Durchläufe und acht Editierzyklen pro Durchlauf mit
synthetischem 1080p/H.264-Material bei 50 fps im 25-fps-Projekt,
160 Clips, vier Spuren, Filtern und Übergängen. Die Tabelle zeigt
den Median der drei Laufmediane in Millisekunden.

| Vorgang | `a61bb7d7` | `d5c76b54` |
| --- | ---: | ---: |
| Split, Commit | 7,48 | 5,72 |
| Trim, Commit | 1,26 | 1,12 |
| Undo, Commit | 8,15 | 6,43 |
| Redo, Commit | 7,09 | 5,50 |
| Zoom-in, Aufruf | 9,76 | 7,74 |
| Audioclip verschieben, Commit | 15,83 | 11,89 |
| Videoclip verschieben, Commit | 13,73 | 10,58 |

Die Baseline-Läufe sind `00dfcd779dcc483ba80748c2becd088d`,
`d6b6fc90cd854239a4752b318ca0f7db` und
`281d7aefd16e4e2f84f6ea50741d72c0`. Die Kandidatenläufe sind
`9f8f5d6446e848f5a6057067ecc99bee`,
`0939d185acaa4d118dfd76907e6a4aad` und
`398dcca938404c27b623a5dd6ea7a6ca`. Die Testreihen überlappten teilweise
mit der Integration und einem SDK-Build. Die gemessenen Unterschiede
beschreiben die Paketläufe. Ein isolierter Effekt einzelner Commits
und ein belastbarer Gewinn beim Projektöffnen bleiben offen.

Ein zusätzlicher sequenzieller Vergleich ohne parallelen SDK-Build
oder Integrationsexport verwendete dasselbe Profil und acht
Editierzyklen je Paket. Lauf-IDs `e1cf8e133e504baf9e08bf03a119aa29`
für `a61bb7d7` und `e7c6fe00e64145ccbd221727ba38de7c` für
`661e2aae`.

| Vorgang, Median in ms | `a61bb7d7` | `661e2aae` |
| --- | ---: | ---: |
| Split, Commit | 5,95 | 5,72 |
| Trim, Commit | 1,19 | 1,14 |
| Undo, Commit | 6,62 | 7,36 |
| Redo, Commit | 5,56 | 5,92 |
| Zoom-in, Aufruf | 7,87 | 7,46 |
| Audioclip verschieben, Commit | 10,94 | 11,62 |
| Videoclip verschieben, Commit | 10,92 | 11,63 |

Die Differenzen im Zusatzvergleich liegen für alle Editiervorgänge
unter 1 ms und gehen in beide Richtungen. Der allgemeine
Latenzgewinn aus der ersten Reihe wurde so nicht bestätigt.

- Der kombinierte Integrationstest am Paket `d5c76b54` bestand
  einschließlich MLT-Export und Frame-/Audio-Prüfungen
  (`4c586db6ff82435d8e83faff82ee9566`).
- Der Timeremap-Pakettest erzeugt seine 200-fps-Quelle selbst.
  Am Paket `d5c76b54` wurden 643 Ausgabeframes sowie die native
  Framewahl 204/205 an den Ausgabepositionen 134/135 bestätigt.
  Das decodierte PCM stimmte für beide Pitch-Modi mit dem
  Originalmodul überein (`10b62ada38ac40eb806435bee5bc8c09`).
- `LongUiTask` sperrt das Hauptfenster während des Worker-Wartens,
  hält die Qt-Ereignisverarbeitung aktiv und zeigt den bedienbaren
  Fortschrittsdialog nach der konfigurierten Mindestdauer. Der
  Test wies Bearbeitung und Schließen während des Wartens ab.
  Nach dem Ergebnis waren Bearbeitung und reguläres Programmende
  wieder möglich. Die längste gemessene GUI-Timerlücke betrug
  7 ms bei 448 Timerereignissen in rund 2,3 s.
- Im selben Lauf schnappte die echte QML-Snap-Funktion Audio- und
  Videoclips auf der jeweiligen Zielspur bei Frame 236 ein.
  Der reguläre Timeline-Befehl übernahm diese Position. Undo
  stellte jeweils beide Spurfolgen wieder her, Redo reproduzierte
  Zielposition und Quellbereich. Der Lauf prüfte außerdem 4.800
  Snap-Positionen gegen die lineare Suche
  (`9b5ed40e81b84ff5808dbc4c830a031a`). Die automatisierte Prüfung
  ruft QML-Snapping und den Editierbefehl direkt auf. Die manuelle
  Mausprüfung mit Randscrollen unter KDE/Wayland bleibt offen.
- Der Roundtrip mit aktiven, deaktivierten und ungefilterten Clips
  sowie Audiozuordnungen zu Stream 1, Stream 2 und stummgeschalteter
  Quellspur bestand mit 48 Clips auf vier Spuren. Die Quellrate war
  50 fps im 25-fps-Projekt. Clipbereiche, Filterzustände und
  Streamzuordnungen blieben erhalten. Die decodierten Mixframes
  und das PCM stimmten überein (`607a7ea44d7e4f05844b511e1842c6cc`).
  Die Prüfung vergleicht bei Leerstellen deren Timeline-Start und
  Länge, da MLT beim Undo interne Quelloffsets von Leerstellen
  neu aufbauen kann.

Die in der nachfolgenden historischen Prüfung aufgeführten
Sanitizer-Befunde bleiben für die anschließende Stabilitätsphase offen.

---

# Performance und Stabilität · Prüfstand d5c76b54

Copyright (C) 2026 NanoTank.

Entwicklungsstand `d5c76b54` auf `feature/performance-stability`.
Seit `cacc7c34` sind sechs lokale Commits hinzugekommen.

| Commit | Änderung |
| --- | --- |
| `9c62a1e8` | Fragt die Clipposition direkt aus der MLT-Playlist ab und ermittelt beim Kopieren einer Mehrfachauswahl Clipgeometrie und Gruppenzugehörigkeit im selben Durchlauf. |
| `d93a2221` | Wartet mit `QFutureWatcher` und einer Qt-Ereignisschleife auf Medienaufgaben. Das bisherige Abfrageintervall mit 20 ms Schlafzeit entfällt. |
| `5b48fe9f` | Sucht je Fade-Richtung einmal in der Filterliste und behält die Priorität Volume, Brightness, Movit bei. Die Timeline bildet die Auswahl einmal pro Änderung als Mengen je Spur ab. |
| `c107ae2c` | Initialisiert die Ausrichtung des Audio-Loudness-Scopes mit einem gültigen Enum-Wert und führt die Größenanpassung bei der ersten Ausrichtungszuweisung aus. |
| `eb42bc3f` | Korrigiert denselben Enum-Fehler am Audio-Peak-Meter. |
| `d5c76b54` | Erweitert den Timeline-Regressionslauf um die Prüfung ausgewählter QML-Delegates auf mehreren Spuren und um die Prüfung nach Wiederherstellung der vorherigen Auswahl. |

Vorhandener lokaler Kandidat `out/Shotcut-NanoTank-d5c76b54-x86_64.AppImage`.
Die SHA-256-Prüfung und **11 von 11 CTest-Tests** aus dem gepinnten SDK
bestanden. Der Paketbau ist unter
`test-work/reports/533d1eebbfbe4b7c864134114952c/` dokumentiert.

## Bestandene Paketprüfungen

Die folgenden Lauf-IDs verweisen auf lokale Nachweise unter
`test-work/reports/<Lauf-ID>/`. Die Tests verwendeten synthetische Medien.

| Prüfung | Paket und Ergebnis | Lauf-ID |
| --- | --- | --- |
| 50-fps-Quelle im 25-fps-Projekt | `a61bb7d7`, 80 Clips auf vier Spuren. Clipbereiche, Streamzuordnungen, Filterparameter sowie decodiertes Video und PCM nach dem Speichern geprüft. | `9e30513757304fa885e8c397214c85c3`, Bestätigung `f0faf78336784c91bf062587511113f5` |
| Roundtrip mit 160 Clips auf vier Spuren | `d5c76b54`, 1080p/H.264 mit 50-fps-Quelle im 25-fps-Projekt, zwei Audiostreams, Clipfiltern und Übergängen. Timeline-Geometrie und Mehrfachauswahl geprüft. Im gespeicherten Projekt stimmen Clipbereiche, Streamzuordnungen und Filterparameter überein. Hashes der decodierten Mixframes und des PCM sind identisch. | `d9929b46455440a292c2434ecc1bd145`, insbesondere `benchmark.json`, `events.log` und `mix-render.json` |
| Stream-Copy | `d5c76b54`, Exportvorprüfung und Exportpfade einschließlich Remux und gemischter Streambehandlung bestanden. | `d2883530cbbd407a90032b4e1aa16bc5` |
| Integration | `d5c76b54`, gemeinsames Projekt mit SpeedZoom, ScrollText und RIFE. Undo/Redo, Speichern und Wiederöffnen bestanden. Der Lauf prüfte die Anwendung mit `--gui-only`. | `7d914b6f989341d59234f3915cbcd629`, insbesondere `combined.json` |
| Medienbereinigung | `d5c76b54`, acht synthetische Medienfälle mit 25, 30, 50 und 60 fps bei je zwei Seitenverhältnissen. | `0f3aa026aab1423ba7754f1f26d0db8e`, insbesondere `results.json` |

Im 160-Clip-Lauf lagen die Commit-Mediane für Split bei **5,69 ms**,
für Trim bei **1,29 ms**, für Undo bei **6,57 ms** und für Redo bei
**6,25 ms**. Der Zoom-in-Aufruf lag im Median bei **7,68 ms**.
Die Werte stammen aus einem einzelnen Regressionslauf. Ein kontrollierter
Vergleich zur Quantifizierung der jüngsten Änderungen steht aus.

## Offene Prüfungen und Stabilitätsbefunde

- Für `LongUiTask` stehen gezielte Prüfungen von GUI-Reaktionszeit,
  Fortschrittsdialog, Programmende und gleichzeitig ausgelösten
  Bearbeitungsaktionen aus.
- Die Abdeckung weiterer Filterzustände und Streamzuordnungen sowie
  der vollständige MLT-Export im kombinierten Integrationstest stehen aus.
  Der gesonderte Timeremap-Pakettest stoppte beim Zugriff auf das fehlende
  Referenzbinary aus seinem erwarteten Installationsbaum.
- Die automatisierte Timeline-Prüfung deckt Verschieben auf derselben
  Spur und Undo/Redo ab. Die Prüfung per Maus über Spurgrenzen mit
  Snapping, Randscrollen und framegenauer Rückkehr per Undo/Redo
  steht aus. Der 4K-Xvfb-Randtest mit Ripple konnte den erwarteten
  Bearbeitungszustand im Wartefenster nicht bestätigen
  (`6981c32c29654f4886591ef7459c414e`, Paket `c107ae2c`).
- UBSan lief nach den beiden Scope-Korrekturen bis zu einem
  Integerüberlauf bei der Tick-Berechnung in `scrubbar.cpp`
  (`fa05d3b21f5e4bae8def491150b33dd4`). Dieser Befund und ein
  vollständiger UBSan-Durchlauf bleiben offen.
- Der frühere MLT-Read-ahead-Use-after-free aus
  `PERFORMANCE_STABILITY_REPORT.md` und der ASan-Startbefund in
  Glaxnimate bleiben offen. Ein gezielter ASan-Folgelauf mit deaktiviertem
  Typgrößencheck für den Start erreichte einen weiteren
  Use-after-free bei der XML-Serialisierung vor einem Clip-Move
  (`eabcef08c20e404a91e1c24d8f46e6f5`). Die Befunde sind getrennt
  zu prüfen.
- Die manuelle Abnahme unter KDE/Wayland bleibt offen.

---

# Medienverwaltung und Timeline · Gesicherter Zwischenstand

Copyright (C) 2026 NanoTank.

Entwicklung auf `feature/performance-stability` bis `a61bb7d7`.
`main` steht bei `6db0798c`. Der vorige Stand `ec894ae1` wurde
vorläufig technisch akzeptiert. Altes AppImage, SHA-256, separates
Paketmanifest und Prüfnachweise sind erhalten. Die manuelle Abnahme
mit einem größeren Projekt wurde verschoben.

- `00b26333` ergänzt den Runner um 35 Minuten bewegtes H.264- oder
  H.265-Material, zwei Audiostreams, unabhängige Clipfilter und
  Überblendungen. Der Runner prüft das beim pausierten Seek
  tatsächlich gemeldete Frame. Die Messläufe nutzten vier Spuren
  und 160 Clips mit H.264 bei 25 fps.
- `a16141de` verwendet eine lokale Avformat-Prüfung beim
  Projektöffnen mehrfach. Für geeignete Chains wird das ermittelte
  native Frameraster ergänzt. Explizite Stream- und Timing-Overrides
  behalten ihre Behandlung. Filter, Clip-Metadaten und Streamauswahl
  bleiben pro Producer erhalten.
- `a61bb7d7` reduziert die Ermittlung der Clip-Geometrie für
  Foto-Blitz-Anker. Reine Markerbearbeitung fordert kein neues
  Videoframe an.

| 35 Minuten, 160 Clips | Öffnen vorher / nachher | Split-Median vorher / nachher | Vorher / nachher Lauf-ID |
| --- | ---: | ---: | --- |
| 1080p | 9,75 / 2,99 s | 35,6 / 5,6 ms | `52c1b06f0f6d4a23a09412c8c08bd748` / `9dc3a20fbeeb4aa0987d290d5f9ac2a1` |
| 2160p | 11,70 / 3,85 s | 47,9 / 6,0 ms | `b1963050198346f8bfc6bba97b79c425` / `a14a55f3c3b24bacb651f207b5afb668` |

Die Öffnung enthält weiter synchrone Arbeit. Die kürzeren Editierzeiten
aus diesen Einzelreihen sind kein Nachweis für alle Projekte. Isolierte
Validierungsreihen `46a7c6d7e71e4efcb50a8d565228b12c` und
`4a274e268cc749ef98a80a1606281280`. Modell-/Refresh-Zwischenstand
`b81ec7c502b5487bbb8a2e272cefc211` und `c140213769af405e8968599a07d76333`.
Dort lässt sich aus den kleinen Zeitdifferenzen kein eigenständiger
allgemeiner Latenzgewinn ableiten. Im 1080p-Roundtrip mit 80 Clips
`fd82edb266514ab8b3da72a90183a274` blieben Clipbereiche,
Streamzuordnungen, Filterparameter sowie decodierte Mixframes und
PCM gleich. Rohberichte liegen unter `test-work/reports/`.

Der bereits gestartete Paketbau für `a61bb7d7` ist fertig.
`out/Shotcut-NanoTank-a61bb7d7-x86_64.AppImage`, SHA-256 geprüft,
CTest 11/11. Die Messungen und der Roundtrip liefen auf den
vorgelagerten SDK-Diagnosebuilds. Die erweiterte Prüfung am neuen
Paket wurde wegen der Unterbrechung noch nicht ausgeführt.

**Offen bei Wiederaufnahme:** 50-fps-Quelle im 25-fps-Projekt mit
dem vorhandenen `--source-fps 50`-Pfad prüfen. Den bewegten
Projekt-Roundtrip und die Paketregressionen der NanoTank-Erweiterungen
am fertigen AppImage ausführen. Die gemeinsame manuelle KDE/Wayland-
Abnahme steht aus. Weitere Decoder-/Frame-Cache- und GUI-Optimierungen
sind offen. Die früheren Stabilitätsbefunde aus
`PERFORMANCE_STABILITY_REPORT.md` bleiben separat offen.

Arbeitsauftrag auf Wunsch beendet. Kein Push, Merge oder Release.

---

# Timeline-Performance · Lokaler Abnahmekandidat

Copyright (C) 2026 NanoTank.

Auf `feature/performance-stability` wurde der Diagnosestand als
`f9debc27` gesichert. Die getrennten Performance-Commits
`5370de83` und `ec894ae1` reduzieren Arbeit beim Ripple-Undo,
bei Modellrollen, beim QML-Layout und beim Clip-Snapping.
Bei 500 4K-Clips sank der Undo-Median nach einer regulären
Ripple-Löschung von 2,31 s auf rund 32–36 ms. Im
Snap-Regressionscheck stimmen 4.800 verglichene Positionen überein.
Abnahmepaket `Shotcut-NanoTank-ec894ae1-x86_64.AppImage`.
[Messungen, Lauf-IDs und Paketnachweise](PERFORMANCE_STABILITY_REPORT.md#umsetzung--eigenständige-timeline-performance).

---

# Timeline-Performance und Stabilität · Diagnose und Übergabe

Copyright (C) 2026 NanoTank.

Arbeitsstand auf `feature/performance-stability` ab `6db0798c`.
Stabile offizielle Quelle v26.11.15 ist bereits integriert. Die
4K-Matrix bis 1.000 Clips zeigt vergleichbare Skalierung auf NanoTank,
offiziellem Release und geprüftem master. Eine 40-Minuten-Quelle
wurde pro Codec und Auflösung in Zehnerschritten bis 200 Schnitte
gemessen. ASan hat beim Undo einer Ripple-Löschung einen Use-after-free
zwischen MLT-Read-ahead und Property-Änderung nachgewiesen. Die
Schreibstelle und die Reichweite auf der offiziellen MLT-Runtime
sind offen. Diagnosewerkzeuge und Übergabebericht liegen lokal im
Arbeitsbaum. [Messwerte, Lauf-IDs, Repros und offene Aufgaben](PERFORMANCE_STABILITY_REPORT.md).

---

# Exportoberfläche und Vorabprüfung

Copyright (C) 2026 NanoTank.

Lokaler Abnahmebuild auf `feature/export-ux-redesign` ab `66dde1fb`.
Audio-Ausgaben haben einen gemeinsamen Reiter mit Liste und einem
Detailbereich. Die Ausgabeübersicht zeigt den abgeleiteten Exportzustand.
Stream-Copy verwendet bei Vorabprüfung und Export dieselbe Inspektion.
MP3 mit regulärer Videoausgabe wird erkannt und kann per Klick korrigiert
werden. Fehlgeschlagene Exportjobs zeigen Originalmeldungen und eine
Kopieraktion. Der GDB-Repro des Absturzes in der Codec-Suchliste bestätigt
die vorzeitige Freigabe während des Mausereignisses. Die Auswahl wird
jetzt verzögert übernommen. Das aktualisierte Abnahme-AppImage enthält
den Fix. Die kosmetische Nachbesserung richtet die Ausgabeübersicht aus
und trennt Prüfstatus und Hinweiszeile. Das Layout-AppImage ist in beiden
Themes getestet. [Bedienung, Testergebnisse und AppImage](extensions/docs/EXPORT-UX.md).

---

# Eigenständiger lokaler AppImage-Build

Copyright (C) 2026 NanoTank.

`feature/standalone-build` bietet `./build.sh` als Einstieg für die
vorhandene SDK- und AppImage-Pipeline. Der Build verwendet die Lockdatei
des Checkouts, bezieht die offizielle portable Basis und die Werkzeuge per
geprüftem Download und kompiliert Anwendung und Erweiterungen im gepinnten
offiziellen Docker-SDK. Downloads werden per SHA-256 wiederverwendet. Der
Linux-Workflow behält die lokalen Build- und Regressionstests auf dem Runner
bei und lädt keine Binär- oder Diagnoseartefakte hoch. Die Upstream-Ressourcen
einschließlich Sonniss und ihre Lizenzhinweise bleiben erhalten.

**Lokale Abnahme auf Ubuntu 26.04.1 x86_64, Buildstand `71adf028`.**
Ein vollständiger neuer Checkout ohne Download- oder Buildcache und mit
leerem, getrenntem Docker-Image-Speicher baute in 156,74 Sekunden.
Der inkrementelle Folgebuild im selben Checkout brauchte 17,65 Sekunden.
Die Download-Dateien blieben unverändert, Ninja meldete keine ausstehenden
Kompilierungen und beide AppImages hatten die gleiche SHA-256-Prüfsumme.
Nach dem Kaltbuild belegte der Checkout rund 2,0 GiB einschließlich 164 MiB
Download-Cache und 252 MiB AppImage. Der separate Docker-Speicher belegte
weitere 5,2 GiB. Temporäre Paketierdateien kommen während des Builds hinzu.

- AppImage `Shotcut-NanoTank-71adf028-x86_64.AppImage` mit 264.030.712 Bytes.
- SHA-256 `a68e87ad09f0f9e63d8ba70bb8763927351f5ad991fc61e30b54b238c981849c`.
- Checksummenprüfung, Manifestabgleich, direkter FUSE-Start und Start des
  extrahierten Pakets bestätigten Shotcut 26.11.15.
- CTest in beiden Builds 11/11. Am Paket bestanden Qt-Anwendung und
  Export-Auftragswarteschlange, ScrollText, Render-Matrix, HD- und 4K-Smokes,
  Multi-Audio bei 25 und 30000/1001 fps, Foto-Blitz einschließlich eigener WAV,
  CFR-/VFR-Kapitelimport, Kapitelmarker, Stream-Copy und numerische SpeedRamp.
  Die Multi-Audio-Assertion prüft über den gesamten Export auf das Ausbleiben
  des früheren Standard-Shutters. Die Anwendungsfunktion wurde nicht geändert.
- Die Pakettests liefen mit isolierten Anwendungsdaten und Qt Offscreen.
  Hardware-Encoding, weitere Distributionen und der geänderte Actions-Workflow
  wurden in dieser Abnahme nicht ausgeführt.

---

# Veröffentlichungsvorbereitung · Shutter-Sound entfernt

Copyright (C) 2026 NanoTank.

Auf `feature/remove-bundled-shutter` sind der mitgelieferte Shutter-Sound
und seine Build-Einbettung entfernt. Neue Foto-Blitze sind stumm. Eine
eigene PCM-WAV lässt sich pro Blitz auswählen und folgt dem Blitzmaximum
und der Positionsbindung. Altprojekte mit dem früheren Standardton bleiben
stumm. Der neue Host-Build, 11 CTest-Fälle und die Foto-Blitz-Regressionssuite
mit Projekt-Roundtrip und PCM-Export bestanden. Die AppImage-Eingaben
wurden geprüft. [Bedienung und Tonoptionen](extensions/docs/CAMERA-FLASH.md).

---

# Abschluss von Stream-Copy, Kapitelimport und Encoder-Auswahl

Copyright (C) 2026 NanoTank.

NanoTank hat `feature/stream-copy-export` manuell abgenommen. Die
Abschlussregressionen bestanden im getesteten AppImage `b8203a2c` mit
isolierten App-Daten. Host-CTest bestand 11/11. Die Paketprüfungen
deckten Standardexport, SVT-AV1, Stream-Copy, Multi-Audio einschließlich
Import und RNNoise, Kapitelimport und -export für CFR und VFR, manuelle
Kapitelmarker, SpeedRamp, Foto-Blitz und NVENC bei 25 und 30000/1001 fps ab.

Der Quellhash nach dem Paketverfahren stimmt mit dem Buildmanifest überein.
Seit dem Paketbau wurde ausschließlich `STATUS.md` geändert. Die
Dateiprüfsumme wurde bestätigt. Das vorhandene Abnahme-AppImage bleibt gültig.

Abschlussberichte unter `test-work/reports/`.

- Kapitelimport `8e2be30b4bf74fc69e8391a002fe4df4` und `bf2d14b1f69c45139ad0707ee120bc09`.
- Stream-Copy und Encoder-Auswahl `31602768ddc846128b21de2d7ca705ca`.
- Manuelle Kapitel `d322eac862b143afb64936b72ff4dbce` und `9e265e4cac564eb4bcb8f200dc92b93c`.
- Multi-Audio-Import `4fd69ad6f4e64d78a28644ae4fdcf753` und `be904ca85c4f47d9810ee3d49d35745e`.
- NVENC `2c01cebaf01949778ed50c98ffc7d903` und `c7842901446844059d42e74d72be2c4b`.
- Foto-Blitz `4a90e685123e4d67be7af6f1d93f2574` und SpeedRamp `acd75547cf21411899222d5a58f3a4ef`.

---

# Kapitelimport mit einheitlicher Markerdarstellung und Quelltiteln

Copyright (C) 2026 NanoTank.

Der Import erzeugt clipgebundene Punktmarker in der eingestellten Markerfarbe.
Die Quelldauer bleibt in den Exportdaten gespeichert. Ein Kapitel, das vor
dem ersten Videoframe beginnt und den Clipanfang umfasst, erhält seinen
Quelltitel am Clipanfang. Der Import übernimmt Titel auch bei abweichender
Schlüsselschreibweise. Der VFR-Hosttest prüfte Unicode, Sonderzeichen,
Positionsbindung, Projekt-Roundtrip und identische Stream-Copy-Pakete.
Bericht `d901a5be73ec47ff89cb985c69cfc397`.

Das Abnahme-AppImage aus `b8203a2c` liegt unter
`out/stream-copy-export/abnahme/kapitel-korrektur/Shotcut-NanoTank-b8203a2c-x86_64.AppImage`.
Host- und SDK-CTest bestanden je 11/11. Im Paket bestanden Kapitelimport,
Projekt-Roundtrip und vollständiges Stream-Copy für CFR und VFR sowie die
Regression für manuell angelegte Kapitelmarker. Die Anwendungstests liefen
mit isolierten App-Daten und Qt-QML-Interpreter. Paketberichte
`27d5ceec1e8f4c078ae490f285597a82`, `74c219829038417395518f09911a8b6a`,
`ee273a55644d4cd885f1766dc42f506a` und `167fa1ea26474265b1373801c97f84c0`.

---

# Abnahme-AppImage mit Kapitelimport und Encoder-Suche

Copyright (C) 2026 NanoTank.

Paket aus `d34c9682` unter
`out/stream-copy-export/abnahme/kapitel-codecs/Shotcut-NanoTank-d34c9682-x86_64.AppImage`.
Host- und SDK-CTest bestanden je 11/11. Die Paketprüfung bestätigte den
Kapitelimport aus MKV, MP4 und MOV, CFR- und VFR-Paketidentität, alte und
neue Presets sowie Encoding mit SVT-AV1 und NVENC. Multi-Audio,
Kapitelmarker, SpeedRamp und Foto-Blitz bestanden ihre Paketregressionen.
Die manuelle Abnahme dieses Pakets steht aus.
[Prüfnachweise und Bedienung](extensions/docs/STREAM-COPY-EXPORT.md).

---

# Durchsuchbare Encoder-Auswahl

Copyright (C) 2026 NanoTank.

Video, globales Audio und individuelle Audioausgänge verwenden dieselbe
Codec-Auswahl. MLT liefert die unterstützten Encoder. Die gebündelte
FFmpeg-Liste liefert Familien und Beschreibungen; bekannte Implementierungen
erhalten kurze Anzeigenamen. Die Dropdown-Suche filtert nach Namen, IDs,
Beschreibungen und Aliasen. Export und Presets verwenden weiterhin die
technischen IDs. Die bestehende Geräteprüfung für Hardware-Encoding bleibt
erhalten.

Der Host-Anwendungstest bestätigte Sortierung, Suchtreffer, Auswahl per Maus
und Tastatur, technische Werte in alten und neuen Presets, SVT-AV1-Rendering,
Stream-Copy und Wiederherstellung individueller Einstellungen. Bericht
`4fda64c1c00947aa987b24c782f74675`.

---

# Automatischer Kapitelimport

Copyright (C) 2026 NanoTank.

MKV, MP4 und MOV liefern eingebettete Kapitel über den bestehenden FFprobe-Pfad.
Append, Insert und Overwrite erzeugen die gebundenen Marker im Undo-Schritt des
Videoclips. Multi-Audio fügt sie einmal hinzu. Präzise Start- und Endkorrekturen
bleiben für unverändertes Quelltiming erhalten. Das Projekt speichert eine
ausdrückliche Kapitel-Exportauswahl getrennt von der automatischen Vorgabe.

Der VFR-Anwendungstest auf dem Host bestätigt Import, Undo/Redo,
Speichern/Wiederöffnen, Kapitelbearbeitung und identische Paket-Hashes bei
unverändertem, bearbeitetem und deaktiviertem Kapitelexport. Bericht
`8c8678cb02b646d3998feab3f7fb7289`.

---

# Einheitliche Stream-Copy-Checkboxen

Copyright (C) 2026 NanoTank.

Nach der technischen Abnahme verwendet der Export in **Video** und **Audio**
dieselbe Checkbox. Audio erzwingt bei globaler Kopie den angezeigten
Codec-Modus und behält individuelle Encoderwerte für das Ausschalten.
Projekt- und Preset-Migration, unveränderter Standardexport sowie reiner und
gemischter Stream-Copy-Auftrag wurden im aktualisierten Paket geprüft.

Abnahme-AppImage aus `ea0738f2` unter
`out/stream-copy-export/abnahme/ux/Shotcut-NanoTank-ea0738f2-x86_64.AppImage`.
[Bedienung und Prüfnachweise](extensions/docs/STREAM-COPY-EXPORT.md).

---

# Stream-Copy und individueller Audioexport

Copyright (C) 2026 NanoTank.

Feature-Branch `feature/stream-copy-export` ab Main `15e00a5b`. Der bestehende
Multi-Audio-Exportauftrag führt direkte Stream-Zuordnungen und einzeln
gerenderte Ausgänge gemeinsam mit den vorhandenen Timeline-Kapiteln zusammen.
Die Abnahme-AppImage aus `4aedb21a` liegt unter
`out/stream-copy-export/abnahme/Shotcut-NanoTank-4aedb21a-x86_64.AppImage`.
Host- und SDK-CTest bestanden je 11/11. Die Paketprüfung bestätigte
Stream-Copy per Paket-Hash und PTS bei 25, 30000/1001 und 60000/1001 fps
sowie mit 4K und 8K. NanoTank hat diesen Stand technisch abgenommen und
eine einheitliche Checkbox für Video und Audio angefordert. Bedienung, Architektur,
Einschränkungen und Prüfnachweise stehen in
[Stream-Copy-Export](extensions/docs/STREAM-COPY-EXPORT.md).

---

# Multi-Audio-Bedienkonzept zur manuellen Abnahme

Copyright (C) 2026 NanoTank.

Fortsetzung von `1e8443ce` auf `feature/multi-audio-export`. Die Timeline
verwendet wieder das ursprüngliche Layout und den normalen Mix. Die
Pufferkorrektur bleibt für manuelle Stummschaltungen aktiv. Individuelle
Ausgabespuren verwenden ihre explizite Zuordnung unabhängig vom Timeline-Mute.
Neue unzugeordnete Spuren erscheinen als Hinweis im Audio-Accordion. Der
normale Einzelspurpfad folgt weiterhin den Timeline-Stummschaltungen.

Host-CTest 17/17 und SDK-CTest 11/11 bestanden. Das AppImage wurde am
Desktop mit einem, zwei und sechs Accordion-Abschnitten geprüft.
PCM-Tests mit zwei, drei und sechs importierten Streams bestätigten den
Normalmix und die manuelle Stummschaltung während der Wiedergabe. Export-
und Roundtrip-Tests bei 25 und 30000/1001 fps, NVENC, RNNoise, SpeedRamp,
Foto-Blitz und Kapitelmarken bestanden.

Abnahme-AppImage unter
`out/multi-audio-accordion/abnahme/Shotcut-NanoTank-1e8443ce-wip-770a2995-x86_64.AppImage`.
SHA-256 `6180efe7676e3fc531b90bef85f5aff5a0596accdbfd873e983e585a9aa4d391`.
[Bedienung und aktuelle Prüfnachweise](extensions/docs/MULTI-AUDIO-EXPORT.md).

---

# Multi-Audio-Import und Wiedergabe nachgebessert

Copyright (C) 2026 NanoTank.

Fortsetzung von `7e85e85f` auf `feature/multi-audio-export`. Die
Dateivorbereitung schließt ihren Fortschrittsdialog vor der Streamauswahl.
Beim Wechsel des Vorschaumixes und bei manuellen Stummschaltungen verwirft
der Player gepufferte Frames mit der vorherigen Mischung. Die eigene
Vorschauzeile zeigt den Grund, wenn im gewählten Mix keine Timeline-Spur
freigegeben ist.

Der Baseline-Fehler wurde mit echtem QML-Dateidrop im entpackten AppImage
am Desktop reproduziert. Desktop-Tests der korrigierten Fassung bestanden
mit zwei, drei und sechs Audiostreams. PCM aus dem laufenden Player,
Track-Meter, Wellenformdaten, einzelne Gain-Filter und erneutes Öffnen
wurden geprüft. Host-CTest 17/17 und SDK-CTest 11/11 bestanden.
Die Paketregressionen für Import-/Export-Roundtrip, Kapitelmarken,
Foto-Blitz, SpeedRamp, RNNoise und NVIDIA NVENC bestanden.

Abnahme-AppImage unter
`out/multi-audio-playback/abnahme/Shotcut-NanoTank-7e85e85f-wip-40fefc91-x86_64.AppImage`.
SHA-256 `490a0c8a4c96cabc1b78632954aa664143d52ec7640b2d228bd1f43f4f896273`.
[Ursachen, Messungen und Testprojekte](extensions/docs/MULTI-AUDIO-IMPORT.md).

---

# Multi-Audio-Import zur manuellen Abnahme

Copyright (C) 2026 NanoTank.

Fortsetzung von `e08eb6cc` auf `feature/multi-audio-export`. Der
Timeline-Import unterstützt Standardton, Video ohne Ton und getrennte
Audiospuren mit Originaldatei-Referenzen, wählbarer Gruppierung und
Exportzuordnung. Die Audio-Vorschau übernimmt die importierte
Standardfassung. Der Über-Dialog führt „Multi-Audio-Import und -Export“ auf.

Host-CTest 17/17 und SDK-CTest 11/11 bestanden. Der Roundtrip im AppImage
bei 25 und 30000/1001 fps verwendete echte Shotcut-Exporte in MP4 und MOV
sowie ein MKV mit sechs Audiostreams und unterschiedlichen Zeitgrenzen.
ffprobe und Signalmessung prüften die bearbeiteten MKV-Ausgaben. Export
mit NVIDIA NVENC, Kapitelmarken, Foto-Blitz, SpeedRamp und RNNoise wurden
im neuen Paket erneut geprüft.

Abnahme-AppImage unter
`out/multi-audio-import/abnahme/Shotcut-NanoTank-e08eb6cc-wip-781039b6-x86_64.AppImage`.
SHA-256 `928b5f97220362cc746caf51eef1560aac62c8094028b032385dacfce1065bb8`.
[Bedienung, technische Entscheidungen und Testprojekte](extensions/docs/MULTI-AUDIO-IMPORT.md).

---

# Multi-Audio-Export und Über-Dialog zur manuellen Abnahme

Copyright (C) 2026 NanoTank.

Entwickelt auf `feature/multi-audio-export` ab `2d7986d8`. Der Dateiexport
unterstützt überlappende Audio-Ausgabemischungen mit Projektspeicherung und
Undo/Redo. Die Timeline bietet eine sitzungsbezogene Audio-Vorschau. Der
bestehende Über-Dialog zeigt die zweisprachige NanoTank-Herkunftsangabe und
die Liste der integrierten Erweiterungen.

Host-CTest 17/17 und gepinnter SDK-CTest 11/11 bestanden. Pakettests bei
25 und 30000/1001 fps prüften MKV, MP4, MOV, Audioinhalte, Vorschau,
Kapitel, Fehler und Abbruch. NVIDIA NVENC mit sechs Audio-Ausgabespuren
bestand in beiden Bildraten. Foto-Blitz, Kapitelmarken, RNNoise und
numerische SpeedRamp wurden auch im Paket geprüft.

Abnahme-AppImage unter
`out/multi-audio-export/abnahme/Shotcut-NanoTank-2d7986d8-wip-577d60c3-x86_64.AppImage`.
SHA-256 `0933a8117bda71140cc93fbc5e186cae0bd22941682dac6cf318af3cbfdf7716`.
[Bedienung, Testprojekte, Prüfnachweise und Grenzen](extensions/docs/MULTI-AUDIO-EXPORT.md).

---

# Timeline-Marker und Kapitelmarken manuell abgenommen

Copyright (C) 2026 NanoTank.

Entwickelt auf `feature/chapter-markers` ab `51f9d1ca8736b90303eadfaf69850f7ed057a017`.
Phase 1 führt Clipbindung über das Foto-Blitz-Modul und eine Kapitelkennzeichnung
im Marker-Editor ein. Phase 2 übernimmt gekennzeichnete aktive Marker beim
Timeline-Export in Matroska, MP4 und MOV. Der normale Exportauftrag schließt
erst nach der Kapiteleinbettung ab. Die manuelle Funktion bleibt verfügbar.
SDK 11/11 sowie Kapiteltests mit dem paketierten ffprobe bei 25 und
30000/1001 fps bestanden. Foto-Blitz, Farbblende, SpeedRamp, SpeedZoom und
JobQueue im Test-AppImage geprüft. NanoTank hat die erweiterte Markerfunktion
und den Kapitelmarkenexport manuell abgenommen und für main freigegeben.
Hardwareencoding steht in der automatisierten Testumgebung weiterhin aus.

Test-AppImage `out/Shotcut-NanoTank-51f9d1ca-wip-dc7f019e-x86_64.AppImage`.
SHA-256 `399282fa48eb6ee939272fc62395da0f2772f29aea64f97deb3bb0c9718f643f`.
[Implementierung, Bereichsregeln und Prüfberichte](extensions/docs/CHAPTER-MARKERS.md).

---

# Foto-Blitz mit Positionsbindung manuell abgenommen

Copyright (C) 2026 NanoTank.

NanoTank hat die abschließende manuelle Abnahme erfolgreich abgeschlossen
und die lokale Übernahme nach `main` mit anschließendem Push freigegeben.

Neue Blitze beziehen sich standardmäßig auf einen geeigneten Videoclip.
Absolute Positionen bleiben wählbar und ältere Projekte werden als
absolut geladen. Der gespeicherte Clipanker folgt dem Quellbild bei
Timeline-Bearbeitungen. Die Timeline-Leiste kennzeichnet Bindung und
inaktive Quellframes. Clip-ID und Quellframeabbildung liegen getrennt
vom Foto-Blitz in `extensions/timeline/clipanchor`. [Architektur und Bedienung](extensions/docs/CAMERA-FLASH.md).

SDK 11/11 und Paketprüfungen für Foto-Blitz, Bloom, Timeline-Leiste,
Farbblende und numerische SpeedRamp bestanden. Geprüft sind Clip-/Spurwechsel,
Ripple-Bearbeitung, echte Erweiterung nach Trim, Split, Clip-Kopie und
Quellzeit-SpeedRamp. 27 Frames Clipverschiebung verschoben beide
Shutters bei 25 fps und 48 kHz samplegleich um 51.840 Samples.

AppImage `out/camera-flash-positionsbindung/Shotcut-NanoTank-943f57ab-wip-475edddc-x86_64.AppImage`.
SHA-256 `0ce83383acd966e36da5e7f52b69b7b560c4d75d11421f4ee818ab59830034c0`.

---

# Foto-Blitz: Bloom und Timeline-Leiste

Copyright (C) 2026 NanoTank.

Die manuelle Abnahme des ersten AppImages führte zu zwei Nachbesserungen.
Bloom extrahiert Highlights vor dem Clipping und mischt einen engen Kern
und einen breiteren Lichtsaum nach der Belichtung ein. Der Standard bleibt
25 %. Die globale Timeline-Leiste zeigt die Peak-Position und bei genügend
Zoom die Dauer. Sie verwendet den vorhandenen Editor und dieselben
Undo-Kommandos für Bild und Shutter. Der Feature-Branch ist die Basis der
neuen lokalen Abnahme. [Bedienung und Prüfbericht](extensions/docs/CAMERA-FLASH.md).

SDK 11/11, Foto-Blitz-Pakettest und Paket-Regressionen für Farbblende
und numerische SpeedRamp bestanden. Alle fünf Bloom-Stufen
sind im Export messbar und auf Vergleichsbildern sichtbar. Die
Timeline-Prüfung deckte Zoom, Scrollen, Maus-Editor, Kontextmenü, Undo/Redo
und erneutes Öffnen ab. Der Drag um drei Frames verschob den Shutter
exakt um 5.760 Samples bei 48 kHz und 25 fps. 1080p-/2160p-Laufzeiten und
Previewvergleich sind im Prüfbericht dokumentiert.

AppImage `out/camera-flash-nachbesserung/Shotcut-NanoTank-943f57ab-wip-90ca1104-x86_64.AppImage`.
SHA-256 `c2fe5abdca542ff22b35e4ccc80a6760e4b235d07493c78dd09fc8faadcc80d2`.

---

# Foto-Blitz zur lokalen Abnahme

Copyright (C) 2026 NanoTank.

Entwicklung auf `feature/camera-flash` ab `943f57ab`. Der native
`nanotank_camera_flash`-Filter arbeitet auf der bereits zusammengesetzten
Timeline und verwaltet Bild, Shutter und absolute Position als einen
undo-fähigen Eintrag. Die PCM-Aufnahme ist bytegleich im Modul eingebettet.
Die Zeitachse und die vorhandene Farbblende sowie SpeedRamp bleiben intakt.
Reproduzierbarer Prüfablauf, Bedienung und Grenzen stehen unter
[Foto-Blitz](extensions/docs/CAMERA-FLASH.md).

SDK 11/11 bestanden. Der Pakettest prüfte alle Dauern und Kurven,
Audio-Sync bei acht Frameraten, Komposition, Projektgrenzen, Dialoge,
Undo/Redo, erneutes Öffnen und Export. Die bestehenden Paket-Regressionen
für Farbblende und numerische SpeedRamp bestanden. 1080p und 2160p wurden im Kurzexport
gemessen. Die visuelle und akustische Abnahme mit echtem Material steht aus.

AppImage `out/camera-flash-abnahme/Shotcut-NanoTank-943f57ab-wip-cbd261d5-x86_64.AppImage`.
SHA-256 `f8108024934f5848381bbb3b24ea5d8a03df96318ddb037a0a3308099b9910ca`.

---

# Quellzeitbasierte SpeedRamp mit automatischer Clipverkürzung

Copyright (C) 2026 NanoTank.

NanoTank hat die Quellzeit-SpeedRamp im unten dokumentierten Abnahmeumfang
interaktiv geprüft und vollständig abgenommen. Freigegeben für den lokalen
Merge nach `main` und den finalen lokalen AppImage-Bau.

`Quellzeit` ist die Vorgabe für den Rampengenerator. Die Geschwindigkeit
steigt und fällt linear über die gewählten Abschnitte des ursprünglichen
Quellbereichs. Aus `dt = ds / v(s)` wird die Ausgabedauer berechnet. Die
inverse Abbildung liefert die pro Ausgabeframe von MLT verwendeten
Geschwindigkeiten. Die Rundung verteilt den Rest über die Rampenintervalle
und erhält die Gesamtlänge der durchlaufenen Quelle. Bei darstellbaren
Geschwindigkeiten ist die Summe binär exakt. Der ursprüngliche Quellschnitt
und die Rampenparameter sind zusammen mit der nativen `speed_map` gespeichert.

Für die Daueränderung wird der vorhandene `Timeline::UpdateCommand` aus
`Eigenschaften → Geschwindigkeit` mit deaktiviertem Ripple verwendet.
Die Lücke kann anschließend manuell gelöscht werden. Eine spätere Verlängerung
nutzt nur verfügbaren Platz. Gesperrte oder gruppierte Clips, angrenzende
Übergänge und weitere Zeitfilter lehnt der Generator ab. `Ausgabezeit`
bleibt als Modus für vorhandene Keyframe-Workflows verfügbar.

Der synthetische Test schneidet 60 Sekunden bei 10 und 50 Sekunden und
berechnet 40 Sekunden Quelle bei 25 fps auf 77 Ausgabeframes (3,08 s).
Er prüft Undo/Redo, erneutes Öffnen, erneute Berechnung, die stehen gelassene
Lücke und den Export nach ihrem manuellen Schließen. Der vorhandene gepinnte
MLT-Core-Patch wurde weiterverwendet.

Der gepinnte SDK-Build bestand 11/11 CTest-Fälle. Die separate
MLT-Overlay-Regression bestand 11/11 Fälle. Der GUI-Test bestand mit
25 und 30000/1001 fps im SDK und im AppImage auf dem Desktop. Bei 25 fps
wurde der gesamte 577-Frame-Export nach manuellem Schließen der Lücke
gegen die ursprünglichen Quellframe-Kennungen verglichen. Auch bei
aktivem Timeline-Ripple blieb die Lücke erhalten. Nach Entfernen der
Lücke wurde eine kollidierende Verlängerung atomar abgelehnt.
Der Pakettest für SpeedZoom, Farbblende und JobQueue-Exporte sowie die
gemeinsame Qt-Regression mit ScrollText und tatsächlicher 8×-RIFE-Interpolation
bestanden ebenfalls.

AppImage `out/speed-ramp-quellzeit/Shotcut-NanoTank-0eb6afce-wip-29f60df2-x86_64.AppImage`.
SHA-256 `9e658087dc9f6641b3692211ddabeca4f0ef171c72cf51eeaa4cb10d4fa5e2bd`.
Versionsausgabe `Shotcut 26.11.15`. GUI-Test mit isolierter Konfiguration und
alter Videoausgabe, Start über AppImage-Extraktion. Die vorhandene Abnahme-AppImage
aus der vorherigen Phase stimmt mit ihrer Prüfsumme überein. Das hier
aufgeführte AppImage ist das manuell abgenommene Vorabpaket.

---

# Numerische SpeedRamp bis 30× für „Geschwindigkeit: nur vorwärts“

Copyright (C) 2026 NanoTank.

Lokale Entwicklung auf `feature/numeric-speed-ramp` ab `0eb6afce`.
Die numerische Rampe schreibt die native MLT-`speed_map` mit monotoner
Sinus-Ease-in/out-Interpolation. Die Zeitfelder beziehen sich auf Frames der
Ausgabe. Die Bremsdauer endet am letzten Ausgabeframe. Eine Plateauphase ergibt
sich aus der verbleibenden Cliplänge. Die Prüfung summiert die native Kurve
inklusive des letzten Audiointervalls. Sie verwirft Anträge, deren Kurve über
die verfügbare Quelle hinausreicht. Bei Bedarf den Clip vor dem Anwenden
manuell kürzen. Die numerischen Aktionen ändern die Timeline-Geometrie nicht.

Der numerische Keyframe-Editor bearbeitet Position und Geschwindigkeit gemeinsam
in einem Undo-Schritt. Die Projektdatei enthält den gewählten Frame, den
Geschwindigkeitswert mit Double-Roundtrip-Präzision und die MLT-Interpolation.
Die grafischen Keyframes bleiben der normale Bearbeitungspfad.

Gepinnter SDK-Build mit 11/11 CTest-Fällen, separater MLT-Overlay-Regression
mit 11/11 Fällen und Qt-Test im installierten SDK-Stand bestanden. Der Qt-Test
prüft 25 und 30000/1001 fps, 1–20–1, 30×, ungültige Werte und Quellgrenzen,
einen 10×-Altprojekt-Roundtrip, numerische Präzision, Undo/Redo und Vorschau.
Der 25-fps-FFV1/PCM-Export verglich alle 351 Quellframe-Abtastungen, 12
nachfolgende Frames und die native Audiostummschaltung oberhalb 10×.
Automatische Tests unter `extensions/tests/forward_speed.py`.

Das AppImage zur manuellen Abnahme liegt unter
`out/speed-ramp-30x-abnahme/Shotcut-NanoTank-0eb6afce-wip-c2fbb1ad-x86_64.AppImage`.
SHA-256 `5e255f44e825e860ff9a26930622d5537b3fc32a52a30af2b6e841dd075f6451`.
Version `Shotcut 26.11.15`, Start per AppImage-Extraktion, bytegleiche QML-Dateien
und Desktop-Qt-Test einschließlich Vorschau und FFV1/PCM-Export bestanden.
Der Desktop-Test verwendete ein isoliertes Profil mit alter Videoausgabe.
Der Pakettest für SpeedZoom, Farbblende und JobQueue-Exporte bestand.
Auch die gemeinsame Qt-Regression für SpeedZoom, ScrollText und tatsächliche
8×-RIFE-Interpolation bestand im Abnahmepaket. Der vorangehende Paketstand
durchlief zusätzlich den gemeinsamen FFV1/PCM-Export mit und ohne ScrollText.
Die frühere lokale AppImage stimmt weiterhin mit ihrer vorhandenen SHA-Datei
überein. Der Arbeitsstand ist uncommittet, alle Aktionen erfolgten lokal.

---

# Blende über Farbe für Shotcut 26.11.15 manuell abgenommen

Copyright (C) 2026 NanoTank.

NanoTank hat die Farbblende vollständig abgenommen und den lokalen Merge
nach `main` sowie den finalen lokalen AppImage-Bau freigegeben.
Die bestehende Weißblende unterstützt jetzt eine deckende Zielfarbe.
Der Qt-Farbpicker und die validierte Hex-Eingabe teilen den gespeicherten
Wert. Neue Übergänge verwenden `#FEFEFE`, alte Projekte ohne Farbproperty
behalten `#FFFFFF` und die bisherige Weißdarstellung. Die Kurve und die
Audioüberblendung folgen weiterhin der bestehenden Übergangsdauer.
30 Medienfälle einschließlich Full HD, UHD 4K und Altprojektvergleich
bestanden. Shotcut-Anwendungstest und 17 lokale CTest-Fälle bestanden.
[Abnahme und Nachweise](extensions/docs/FADE-THROUGH-WHITE.md).

---

# Blende über Weiß auf feature/fade-through-white

Copyright (C) 2026 NanoTank.

Offizieller Upstream-Tag `v26.11.15` (`a95318e7`) lokal integriert
(`3f1c98d0`). Workflow-Baum bytegleich zum bisherigen Fork-Stand. Host-Build
mit 17 CTest-Fällen und gepinnter SDK-Build mit 11 CTest-Fällen bestanden.
SpeedZoom, ScrollText, neue 8×-RIFE-Interpolation, Cleanup und FrameRepair
wurden lokal geprüft. Der Timeremap-Overlay-Test meldete null Fehler.

Eigener CPU-Videodienst im vorhandenen Übergangsobjekt mit separater
Audio-Überblendung. Lokaler MLT-Test mit XML-Roundtrip, Undo/Redo und
Vorschau-Seeks bestanden. Der Scheitel liegt jetzt zwischen zwei Frames.
18 Medienfälle bei 25, 30, 50 und 60 fps einschließlich Full HD und UHD 4K
bestanden ohne erzeugtes Vollweiß oder wiederholte Übergangsbilder bei den
Testclips. PCM zur Standardüberblendung bitgleich. Shotcut-Anwendungstest
und alle 17 Host-CTest-Fälle nach der Korrektur erneut bestanden.
[Bedienung, Architektur und lokale Abnahme](extensions/docs/FADE-THROUGH-WHITE.md).

---

# NanoTank Cleanup Phase 2C – manuell abgenommen und lokal abgeschlossen

Copyright (C) 2026 NanoTank.

NanoTank hat Phase 2C ausdrücklich manuell abgenommen. Oberfläche und Funktionen
bleiben unverändert; dieser lokale Abschlusscommit sichert ausschließlich den
abgenommenen Quell-, Test- und Dokumentationsstand. Die VFR-/MLT-Einschränkung
bleibt akzeptiert und dokumentiert: VFR-Übernahme gesperrt, CFR-Freigaben
profilgebunden, unsichere Eingriffe nur nach ausdrücklicher Bestätigung.

Abschlussprüfung: Quellmanifest und AppImage-SHA unverändert bestätigt,
bestehende Analyse-/Reparaturfunktionen per AST-Vergleich unverändert,
Python-Syntax und Patch-Format geprüft; vorhandene 14/22/21-Fall- und sieben
Paket-GUI-Belege verifiziert. Keine erneute vollständige Medien-Testserie
behauptet. Test-/Reviewbestände bleiben unberührt.

Nach diesem Commit stoppen. Optionale RIFE-Anbindung erst nach separatem Auftrag
und gemeinsamer Architekturentscheidung; hier keine entsprechende Entwicklung.

Phase 2B auf ausdrücklichen Wunsch vollständig lokal als `26fb18a` gesichert.
Phase 2C ergänzt kompakte Standardansicht mit **Clip analysieren** →
**Video automatisch bereinigen** → Ergebnis ansehen/übernehmen/verwerfen.
Alle bisherigen FrameRepair-Werkzeuge bleiben unter erweiterten Einstellungen;
AspectRepair/Details/Rohbericht unverändert erreichbar.

Eigener abbrechbarer MLT-Kompatibilitätsprüfer mit nativen Originalpixeln,
vollständiger Bildauswahl im Projekttakt, fortlaufendem Ton und unabhängigen
Seek-Stellen. VFR-Vorgriff reproduziert und eingegrenzt; kein globaler Decoder-
Patch. VFR-Übernahme bleibt gesperrt. CFR nur explizit nach bestandener Prüfung,
abweichende Toneinstiege zusätzlich experimentell bestätigen. Ressourcenwechsel
bewahrt Trim und ist rückgängig zu machen; Originaldateien bleiben erhalten.
[Vertrag](extensions/docs/CLEANUP-PHASE-2C.md),
[finale Prüfnachweise](extensions/docs/CLEANUP-PHASE-2C-TESTS.md).

Finale AppImage: `Shotcut-NanoTank-26fb18a6-wip-a26cf4d8-x86_64.AppImage`.
Bestanden: neue14, bisherige22/21, fünf Standard-Qt-Szenarien, beide bisherigen
FrameRepair-Qt-Abläufe, neun unveränderte Aspect-Diagnosen/acht identische
Bild-/Audioexporte, native11/11, Schutz14/14 und gemeinsame Erweiterungs-GUI
mit wiederverwendetem RIFE. VFR-Übernahme weiterhin ausdrücklich gesperrt.

Prüfstart: `python3 extensions/build/run-cleanup-review.py --phase2c`.
Featurebranch bleibt isoliert; manuelle Abnahme erteilt, mit diesem Commit lokal gesichert.
Kein Push, Merge oder Release. Historische Phasenstände folgen unverändert.

---

# NanoTank Cleanup Phase 2B – zur manuellen Abnahme

Copyright (C) 2026 NanoTank.

Phase 2A vollständig lokal als `f391f92` gesichert (Phase 1: `9b295f4`).
Phase 2B ergänzt Frame-Inspektor, nachvollziehbare Einzelentscheidungen mit
lokalem Undo/Redo/Verwerfen, Zeitbereiche und konservative Erkennung
unregelmäßiger/wechselnder Wiederholungen. Separate VFR-Dateiausgabe erhält
Original-PTS exakt und kopiert verifiziertes PCM bzw. AAC-LC mit H.264/MP4.
Unterschiedliche Bilder nur ausdrücklich experimentell entfernbar. Keine
RIFE-Interpolation, keine implizite Projektänderung und kein globaler MLT-Patch.

Wichtige nachgewiesene Grenze: MLT kann beim VFR-Reimport im festen
Projektraster ein nachfolgendes Bild vorziehen. Der Frame-Inspektor vergleicht
stattdessen direkt am Original-PTS. Präzise VFR-Präsentation nach MLT-Reimport
ist **nicht freigegeben**; sie wird nicht als bestandene Regression ausgegeben.
Feineres Originaltiming, das Matroska neu runden würde, wird abgelehnt.
[Vertrag und Grenzen](extensions/docs/CLEANUP-PHASE-2B.md),
[finale Prüfnachweise und Beispiele](extensions/docs/CLEANUP-PHASE-2B-TESTS.md).

Finale AppImage: `Shotcut-NanoTank-f391f923-wip-ea4d9c07-x86_64.AppImage`.
Paketprüfung: neue22/22, bisherige21/21, beide Qt-Abläufe, neun unveränderte
Aspect-Diagnosen/acht bild-/audiogleiche Exporte, native11/11, Schutz14/14,
gemeinsame GUI mit wiederverwendetem RIFE und tatsächliche 4K-Reparatur bestanden.
Die nachgewiesene MLT-VFR-Bildabweichung bleibt ausdrücklich nicht freigegeben.

Isolierter Start: `python3 extensions/build/run-cleanup-review.py --phase2b`.
Ausschließlich Featurebranch, Originale und produktive Installation unverändert.
Kein Push, Merge oder Release. Phase 2B bleibt uncommitted zur manuellen Abnahme.
Frühere Statusabschnitte folgen als historischer Verlauf.

---

# NanoTank Cleanup Phase 2A vorläufig abgenommen und lokal gesichert

Copyright (C) 2026 NanoTank.

NanoTank hat Phase 2A nach 21 erfolgreichen FrameRepair-Fällen, vollständigen
Bild-/Tonreferenzprüfungen und Sichtung der Galerie vorläufig abgenommen und
den lokalen Sicherungscommit ausdrücklich beauftragt. Dieser Commit erhält den
vollständigen Phase-2A- und Galerie-Dokumentationsstand vor Beginn von Phase 2B.
Kein Push, Merge oder Release; main und master unverändert.

---

# NanoTank Cleanup Phase 2A – FrameRepair im Paketprüfstand

Copyright (C) 2026 NanoTank.

Abgenommenen Phase-1-Stand vollständig als 9b295f4 lokal gesichert. Anschließend
FrameRepair-Tab mit vollständigen Originalframe-Hashes, Bewegungs-/Zeitprüfung,
eng qualifizierter Kadenzreparatur und explizit experimentellem manuellen Raster.
Separate verlustfreie Ausgabe mit vollständiger Bild-/Ton-/Zeitnachprüfung,
Frame-Zuordnung und vorgerendertem Testbereich. Keine Projektänderung durch
FrameRepair und kein Eingriff in produktive Installation oder Originale.
[Vertrag, Grenzen und Testnachweise](extensions/docs/CLEANUP-PHASE-2A.md).
Paketprüfung bestanden: 21 FrameRepair-Fälle, tatsächliche Qt-Reparatur/Abbruch,
Phase-1-Rohberichte unverändert und acht Exporte bild-/audiogleich; native11/11,
Schutz14/14 und gemeinsame Erweiterungs-GUI. Jetzt zur manuellen Abnahme stoppen.
Isolierter Start: python3 extensions/build/run-cleanup-review.py --phase2a.
Kein Push, Merge oder Release. Phase-2A-Arbeitsstand noch nicht committed.

---

# NanoTank Cleanup Phase 1 manuell abgenommen

Copyright (C) 2026 NanoTank.

NanoTank hat Phase 1 einschließlich AspectRepair, Diagnoseoberfläche,
Details/Rohbericht und Vorher-/Nachher-Vorschau vollständig manuell abgenommen
und die lokale Sicherung auf feature/nanotank-cleanup ausdrücklich freigegeben.
Dieser Commit sichert den vollständigen bisherigen Arbeitsstand. Phase 2A
(FrameRepair) beginnt danach getrennt. Kein Push, Merge oder Release.

---

# NanoTank Cleanup – Diagnoseoberfläche zur manuellen Abnahme

Copyright (C) 2026 NanoTank.

NanoTank hat Analyse und projektinternes AspectRepair der ersten Phase manuell
bestätigt. Jetzt ausschließlich Diagnoseansicht überarbeitet: kompakte deutsche
Zusammenfassung, sichtbarer Detailschalter im gleichen Fensterbereich,
separate vollständige Rohansicht und vollständiges JSON-Kopieren. Analyse und
Reparatur unverändert: neun Diagnosefälle wie zuvor, acht Exporte bild-/audiogleich.
Neue Qt-Prüfungen, native11/11, Schutz14/14 und gemeinsame GUI-Regression bestanden.
[Prüfbelege und isolierter Start](extensions/docs/CLEANUP-DIAGNOSIS-UI.md).
Bestehender Featurebranch, kein Commit/Push/Merge/Release. Jetzt wieder zur
manuellen Abnahme stoppen. Frühere Statusabschnitte folgen unverändert.

---

# NanoTank Cleanup – Phase 1 im isolierten Prüfstand (30.10.2026)

Copyright (C) 2026 NanoTank.

Neue native Werkstatt auf `feature/nanotank-cleanup`, Basis main/origin/main
798552b. Originalanalyse, asynchrone Zeitstempeldiagnose und projektinternes
AspectRepair mit 4:3/16:9/21:9/frei, Bildvergleich und Undo/Redo.
Experimenteller manueller FrameRepair-Modus und 4K-/8K-Variantenvorschau sind
verbindlich entworfen, in dieser Phase nicht implementiert. Keine Frame-Löschung,
kein freigegebenes Datei-Remuxing und keine Änderung produktiver Einstellungen.
[Architektur, Risiken, Prüfbelege und Abnahme](extensions/docs/CLEANUP-PHASE-1.md).
Paketprüfung bestanden: acht Anamorphiefälle plus H.264/MP4-Widerspruch,
native11/11, interneCleanup14/14 und gemeinsame GUI-Regression.
Jetzt zur manuellen Abnahme stoppen. Kein Commit, Push, Merge oder Release.
Die folgenden Statusabschnitte sind historische Stände.

---

# PR #4: Cherry-pick gesichert; AppImage nur manuell auf main

Copyright (C) 2026 NanoTank. Stand: 29.10.2026.

Remote-Aufbewahrungsänderung 42bbf32 erhalten. Freigegebener Zusatzfix ff44ee4
auf feature/ci-backup-ff44ee4 gesichert und als 0c1afaa konfliktfrei übernommen;
Patchgleichheit und Erhalt der veröffentlichten Historie geprüft.
AppImage-Automatik auf Pull Requests ausdrücklich aufgehoben: nur workflow_dispatch,
Job ausschließlich für refs/heads/main. Bestehende Schritte und Aufbewahrung7/3Tage
unverändert. Kein vollständiger AppImage-Bau dieses Featurestands ausgelöst.
[CI-Reparatur, tatsächliche Tests und verbleibende Grenzen](extensions/docs/CI-REPAIR-PR4.md).
Kein Rebase, Force-Push, Merge nach main, Release oder Branchlöschen.

---

# PR #4: CI-Reparatur und frischer AppImage-Bau (29.10.2026)

Copyright (C) 2026 NanoTank.

clang-format-14 korrigiert ausschließlich die drei gemeldeten Integrationsdateien;
vollständige Prüfung aller 395 ausgewählten src-Dateien bestanden. Die zwei
continuous-Packwerkzeuge sind durch feste offizielle Releases samt SHA-256,
Quellcommit und Asset-ID ersetzt. Hashprüfung unverändert verpflichtend;
extrahierter Werkzeugcache an Image-Hash gebunden.
Frischer Download-/SDK-/Paketbau aus sauberem Commit 75e89f1 bestanden, ebenso
native11/11, Paket-Core204/205, Referenzexporte bei25/30/50/60fps (Oraclefehler0),
GUI-/Undo-/Speicher-/HTML-/Mehrspurtests sowie HD-/4K-Smokes. Renderer und
MLT-Patch unverändert. Neue Commits/Push für PR#4 ausdrücklich freigegeben;
GitHub-Checks nach Push separat auswerten. Kein Merge oder Release.
[Herkunft, Hashes, Kompatibilität, Prüfbelege und verbleibende Risiken](extensions/docs/CI-REPAIR-PR4.md).
Frühere Statusabschnitte bleiben als datierte Historie erhalten.

---

# Commitphase G1–G7 und Mergevorprüfung (29.10.2026)

Copyright (C) 2026 NanoTank.

NanoTank hat den technischen und visuellen Integrations-/Optimierungsstand ausdrücklich
abgenommen und die sieben lokalen Commits freigegeben. G1–G6 sind separat erstellt:
b67b307 Speicherpflege, 4643b4f RIFE-Dauerhinweis, e7c009c MLT-Core/Bauweg,
e34e1a7 SpeedZoom, 7c23528 ScrollText, f334de8 Regressionen. G7 ist dieser
Dokumentationsstand. Arbeitsdateien der Funktionen/Tests bleiben bytegleich zur Abnahme;
scrolltext_e2e.py wurde ausschließlich im Index zwischen G1 und G6 aufgeteilt.
Fetch origin bestätigt main8c5c252 und unveränderten entfernten Feature-HEAD5d523043;
keine unerwarteten Remote-Änderungen. Lokaler main bleibt unverändert und veraltet.
Nach G7 folgen neuer commitbezogener Build, Schlussregression und konfliktfreie
Merge-Vorprüfung ohne Branchänderung; Ergebnisse zentral und im Abschlussbericht.
Bekannte Linux-/Legacy-Videoausgabe-, HTML- und RIFE-Grenzen bleiben akzeptiert.
Kein Push, kein tatsächlicher Merge, kein Rebase, kein Release; Produktinstallation
und vorhandene Referenz-/Reviewbestände bleiben unverändert.
[Umsetzung, Gruppen, Voraussetzungen und geplanter Merge](extensions/docs/INTEGRATION-MERGE-PLAN.md).
Die folgenden Statusangaben dokumentieren frühere Phasen und Freigabestände.

---

# Mergevorbereitung: Plan und abschließende Regression (29.10.2026)

Copyright (C) 2026 NanoTank.

Sieben logische Commit-Gruppen, vollständige Dateizuordnung und Mergeablauf
vorbereitet; einschließlich Plan 51 WIP-Pfade. Früheren Speicherpflege-WIP separat
zugeordnet, geteilten ScrollText-Testtreiber hunkweise vorgesehen. GitHub-main
lesend als 8c5c252 verifiziert; der lokale main ist 15 Commits älter. Feature-HEAD
5d523043 liegt zwölf vorhandene Commits vor der tatsächlichen GitHub-main.
Index unverändert leer, keine Commits/Pushes/Merges/Releases oder Produktänderungen.
Neue Schlussregression: native11/11, Storage5/5, Cleanup14/14, Paket-Core204/205,
SpeedZoom-/ScrollText-GUI, nativer HTML-Test und gemeinsamer8×-RIFE-GUI-Lauf bestanden.
Vorhandene vollständige HD-/4K-Master per Hash unverändert bestätigt.
Bekannte Backend-/HTML-/RIFE-/Plattformgrenzen und finale Sicht-/Hörabnahme bleiben
offen bzw. dokumentiert. Einige lokale Reviewtests benötigen ignorierte Fixtures;
das ist keine automatische vollständige CI-Abdeckung. Aktuelle Git-Freigabe offen.
[Commit-Gruppen, sämtliche Dateien, Prüfbelege und Mergeplan](extensions/docs/INTEGRATION-MERGE-PLAN.md).
Frühere Statusabschnitte folgen unverändert.

---

# Gemeinsame AppImage-Integrationsprüfung bestanden (29.10.2026)

Copyright (C) 2026 NanoTank.

feature/nanotank-integration / HEAD5d523043, kein Commit. Gemeinsame AppImage
wip-73c80aeb gebaut und am tatsächlichen Paket geprüft: alle drei Erweiterungen,
Core-Patch, frischer Core-Neubau/negative Guards, echte 8×-Worker/Cache/Abbruch,
erweiterungsübergreifendes Undo/Redo, deutsche GUI, zwei Projekt-Speicher-/Laderunden.
1080p25/30/60 vollständig (643/771/1542 Frames) und 4K25-Ausschnitt150 Frames bestanden;
Audio-only-Mix identisch, Reexport nach GUI-Laden bild-/audiosamplegleich.
Bekannter Fall134/135→204/205 direkt im Paket bestätigt, exakte Seekingmatrix korrekt.
Desktopvorschau mit alter Videoausgabe sichtbar; bekannte neue Ausgabe bleibt einfarbig.
Nur QA-Treiber/Testhooks/Dokumentation verändert, sämtlichen vorherigen WIP erhalten.
Technisch Merge-prüfbereit unter den dokumentierten Linux-/Legacy-Ausgabegrenzen;
finale Sicht-/Hörabnahme und ausdrückliche Git-Freigabe durch NanoTank stehen aus.
Keine produktiven Änderungen, Commits, Pushes, Merges oder Releases.
[Buildidentifikation, Belege, Projekt, Exporte und Empfehlung](extensions/docs/INTEGRATION-ACCEPTANCE.md).
Vorherige Abschnitte bleiben historische Stände.

---

# ScrollText: HTML-Import zur Sichtabnahme optimiert (29.10.2026)

Copyright (C) 2026 NanoTank.

Auf feature/nanotank-integration, vorhandenen WIP erhalten. Echte Verluste bei
CSS-Zeichenabständen (px/pt) und del/ins/mark behoben; Originalvorlage samt Bytes
undo-fähig im Projekt erhalten und separat exportierbar. Deklarierte Kodierungen
geprüft, Windows-1252 ergänzt, ungültige Eingaben ersetzen keinen bestehenden Text.
Konkrete nicht modale Importhinweise statt pauschaler Verlustwarnung.
SDK/native11/11, neue HTML-/FPS-/Seek-/Trim-/XML-Tests, echte GUI/Paste/Undo/Reopen,
120s/3000-Frame-Regression und vollständige Vergleichsexporte bestanden.
Abgenommene Referenz bild-/audiogleich; SpeedZoom, RIFE und MLT-Patch unverändert.
Galerie und endgültige visuelle Abnahme offen. Keine produktiven Änderungen,
Commits, Pushes, Merges oder Releases. Folgende Abschnitte sind historisch.
[Bestandsaufnahme, Grenzen, Tests und Beispiele](extensions/docs/SCROLLTEXT-HTML-OPTIMIZATION.md).

---

# SpeedZoom: optionale Überblendung zur Sichtabnahme (28.10.2026)

Copyright (C) 2026 NanoTank.

Neuer Parameter Überblendung 0–20 Projektframes, Standard 0. Alter Renderpfad bei
0 unverändert; unabhängig gewarpte Quellen mit Smoothstep-/Alpha-Mischung.
Presets behalten ihre Werte und setzen Blend auf 0; Änderungen führen zu Custom.
SDK/native 11/11 plus 1391 neue Bildfälle, FPS-/Switch-Matrix und echte Qt-/
Undo-/Reopen-/JobQueue-Tests bestanden. 28 Nullblend-Exporte bildbytegleich zur
alten Modulreferenz; 20 konkrete Vergleichsvideos zur endgültigen Sichtabnahme.
Vorläufige Empfehlung 5 Frames, für knackige Extreme-Wechsel 3; 8/12 zeigen mehr
überlagerte Konturen. Bestehende RGB-Vorschau/YUV-Export-Farbabweichung dokumentiert.
RIFE-/ScrollText-/MLT-Patch und gesamter vorheriger WIP erhalten. Kein Commit,
Push, Merge, Release oder produktiver Eingriff. Frühere Abschnitte sind historisch.
[Entscheidungen, Testbelege und Vergleichsexporte](extensions/docs/SPEEDZOOM-BLEND.md).

---

# RIFE Qualitätsphase 2: MLT-Rundungsfehler korrigiert (28.10.2026)

Copyright (C) 2026 NanoTank.

Auf `feature/nanotank-integration` / `5d52304`, vorhandenen WIP erhalten.
Versionierter MLT7.41-Core-Patch: kompensierte Integration in Projektframes,
rationale Profilraten, getrennter Restvergleich an Framegrenzen, konsistenter
Frame-Snapshot und Invalidierung bei Trim-/Längenänderung. Keine Epsilon-
Zuschläge, Bildlöschung oder Speed-/RIFE-Qualitätsänderung. Originaldoppler
134/135 behoben; auch zusätzliche Sprünge wie90→92 statt91→92 korrigiert.
Unveränderte Pfade ohne Speed-Mapping geprüft; SpeedZoom/ScrollText unverändert.

Exakte FPS-/Rampen-/Grenzwert-/Seek-/Trim-Matrix einschließlich24k/1001 und30k/1001,
zusätzliche Faktoren2/4/16, statische Bilder, native11/11, echter Qt-/Worker-/
Undo-/Reopen-/Cache-/Abbruchtest und beide vollständigen643-Frame-Pitchexporte
bestanden. Tatsächliche neue AppImage zusätzlich extrahiert und geprüft:
Ausgabe134/135 entspricht Quell204/205; beide Pitch-Audios zum alten Core
samplegleich. Alter Referenzcachehash bestätigt, alte Reviewpakete erhalten.

SDK/Paketbau führt nun reproduzierbar nur das eigene gepatchte Core-Modul mit;
offizielles Framework und gemeinsame portable Laufzeit unverändert. Linux x86_64
mit64 Long-double-Mantissenbits qualifiziert. Andere Ziele/Upstream-Review offen.
Im geprüften Rampenfall488 korrigierte Bilder; Anfang/Ende/Dauer unverändert.
Keine Migration, kein neuer automatischer Keyframe-Dauerabgleich.
[Patch, Belege, Paketpfad und Pflegegrenzen](extensions/docs/RIFE-QUALITY-PHASE-2.md).
Keine produktive Installation, Commits, Pushes, Merges oder Releases verändert.
Keine neue manuelle Sicht-/Hörabnahme. Folgende Berichte sind historisch.

---

# RIFE Qualitätsphase 1: Ursachen belegt, Dauerhinweis ergänzt (28.10.2026)

Copyright (C) 2026 NanoTank.

Auf `feature/nanotank-integration` vorhandenen WIP vollständig erhalten.
Originaler643-Frame-Doppler frisch reproduziert: Ausgabe134/135 zeigt beide
Quellframe204; RIFE-Nachbarbilder selbst verschieden. Ursache MLT7.41:
double-Zeitintegration plus floor an204,99999999999997, mitten im Plateau.
78 begrenzte Zeitabbildungs-/FPS-/Rampen-/Seek-/Static-Diagnosen bestanden;
kein Rendererworkaround oder Qualitätswechsel, Fehler ausdrücklich weiter offen.
Spätere Keyframeänderungen verändern Quellabdeckung, aber keine Playlistlänge.
Keine automatische Timeline-Anpassung ohne klare Trim-/Kollisions-/Undo-Semantik.
Einziger Produktcodeeingriff: dauerhafter RIFE-Dialoghinweis zur einmaligen
Dauerplanung und erneuten Planung am Originalausschnitt mit Cachewiederverwendung.
SDK-Build, native11/11 und aktueller echter Qt-/8×-Worker-/643-Frame-Pitchexporttest
einschließlich Undo/Cache/Abbruch bestanden. Alte Referenzen und produktive
Installation unverändert. Kein Commit/Push/Merge/Release, keine neue AppImage.
[Ursachen, tatsächlich ausgeführte Tests und offene Grenzen](extensions/docs/RIFE-QUALITY-PHASE-1.md).
Die folgenden Berichte sind historische Nachweise.

---

# Speicherbestand konsolidiert (26.10.2026)

Copyright (C) 2026 NanoTank.

Projektordner von25,21 auf18,56GiB verkleinert. Netto6,66GiB Artefaktblöcke
freigegeben, einschließlich Abzug neu angelegter Symlinkblöcke; neue Auditbelege
separat berücksichtigt. Alte Runtime-Kopien auf gemeinsamen gepinnten Bestand
verwiesen, reproduzierbare Altobjekte und verifizierten Paketbaum entfernt.
Aktuelle Integrations-AppImage, Launcher, gemeinsames Projekt/Medien, alle
RIFE-Ergebnisse, Modelle, Referenzen und ältere Reviewprogramme erhalten.

Ein gemeinsamer portabler SDK-/Installationsbestand für alle Build-Einstiege;
Paketbäume und direkte Fließtext-Testläufe standardmäßig zentral verwaltet.
Speicher-Schutztests5/5, Cleanup14/14 und kurzer Qt-/Export-/Cleanup-Test bestanden.
Unveränderte AppImage nach Bereinigung über Review-Launcher mit gemeinsamem
Projekt gestartet; Medien und Audio-Consumer geprüft. Keine vollständige Matrix.
[Exakte Bilanz, erhaltene Bestände und dauerhafte Maßnahmen](extensions/docs/STORAGE-MAINTENANCE.md).
Manuelle Integrationsabnahme weiterhin offen. Keine Produktcodeänderungen,
kein Commit/Push/Merge/Release/Force-Push. Die folgenden Berichte sind historisch.

---

# Gemeinsame Integration aller drei Erweiterungen (26.10.2026)

Copyright (C) 2026 NanoTank.

SpeedZoom aus `origin/main`, Fließtext Phase1C und RIFE Phase3 mit Framerate-Fix
und zentraler Cleanup-Verwaltung auf `feature/nanotank-integration` vereinigt.
Bestehende Renderer/Bedienquellen unverändert; Dokumentationshistorien erhalten.
Native11/11, Cleanup14/14, gezielte Qt-/Worker-Regressionen und gemeinsames
Projekt mit Undo/Redo, Save/Reopen, vollständigem343-Frame-Export und identischem
Audio mit/ohne Textebene bestanden. Alte Videoausgabe auf Kubuntu weiterhin nötig.
[Integrationsentscheidungen, Nachweise und verbleibende Grenzen](extensions/docs/NANOTANK-INTEGRATION.md).
Gemeinsame Review-AppImage aus `05e8806` gebaut und getestet:
`out/nanotank-integration/Shotcut-NanoTank-05e8806e-x86_64.AppImage`.
Tatsächlicher Paket-Qt-Test bestanden, Binary/Modul identisch zum Voll-Exporttest.
Finaler Launcher ohne FUSE mit leerem Desktopprojekt geprüft; alte Videoausgabe
in eigenen Anwendungsdaten vorbelegt. Start aus dem Repository:
`bash extensions/build/run-integration-review.sh`.
Manuelles Projekt und Exporte unter `test-work/integration/combined-o_p95l4b/`
sowie die AppImage ausdrücklich bis zur gemeinsamen Abnahme behalten.
Gemeinsame Benutzerabnahme offen; bisherige Einzelabnahmen bleiben gültig.
Vorherige Branches, main, produktive Installation und persönliche Medien unverändert.
Die folgenden Einzelberichte sind historische Nachweise.

---

# ScrollText Phase 1C abgeschlossen und manuell abgenommen

Stand 25.10.2026, Branch `feature/scrolltext`. NanoTank hat vier Laufrichtungen,
horizontalen Rich-Text-Ticker, nahtlose Schleife/Abstand, Schriftgrößen 20/80/150 pt,
HTML-Formatierung, Textschatten, Timeline-Länge, Undo/Redo, Speichern/Laden und
Export abgenommen und den Abschlusscommit beauftragt. Schriftgrößen- und Längenfix
vollständig erhalten. Keine weiteren Funktionen beginnen.

Eigene Positionssteuerung gezielt zurückgenommen; alle Quellhashes stimmen wieder
mit dem manuell abgenommenen Längenfix-Manifest überein. Positionierung mit Shotcuts
„Größe, Position & Drehen“ von NanoTank praktisch als ausreichend bestätigt.
Freiformmasken und Objektverdeckung zunächst ebenfalls über bestehende Filter.

Abschlussregression nach Bereinigung bestanden: SDK-Build, CTest 11/11 in 3,76 s,
echter UI-/Projekt-/Undo-/Fonttest, echter 15→120-Sekunden-Kantentest und vollständiger
3000-Frame-Queue-/Direktexport einschließlich später Seeks. Ohne Loop sind 50 späte
Frames transparent über Video. Acht Richtungs-/Loop-Exporte bei 25/30/50/60 fps und
alte 1A/1B/1B.1/Längenfix-Projekte bytegleich in Video und PCM. Nachweise:
`build/scrolltext-final-ctest.log`, `build/scrolltext-phase1c-final/results.json`.

Aktueller isolierter Start: `bash build/scrolltext-phase1c-final/open-review.sh`.
120s-Projekt: `build/scrolltext-phase1c-final/length.mlt`.
[Abschluss, technische Details und Grenzen](extensions/docs/SCROLLTEXT-PHASE-1C.md). Hashmanifest bezeichnet den
vor dem Abschlusscommit tatsächlich getesteten WIP auf 51a53d7. Alte Reviewbäume
und produktive Installation/Einstellungen unverändert. SpeedZoom und freigegebene
Schattenqualität unverändert. Kein Push, Merge oder Release beauftragt.
Folgende Einträge dokumentieren historische Zwischenstände.

---

# ScrollText Phase 1C – Timeline-Längenfix zur manuellen Abnahme

Stand 25.10.2026 auf `feature/scrolltext`, uncommittierter WIP auf `51a53d7`.
Schriftgrößenkorrektur von NanoTank manuell bestätigt. Neue Quellkapazität getrennt
von der Clipauswahl: echte Timeline-Kante 15→120→30→120 Sekunden geprüft,
normal zusammengefasstes Undo/Redo und eigene Schritte nach Speichergrenze.
Speichern/Laden, Phase und späte Seeks bestanden. Vollständiger Queue-/Direktexport
mit 3000 Frames bytegleich, PCM unverändert; ohne Loop 50 späte Frames transparent
über Video. Native Suite 11/11 und Font-/Schatten-/Motion-/Altprojektregressionen
bestanden. Kein Timeline-Core-Fix, keine neue automatische Dauerfunktion.

Start: `bash build/scrolltext-phase1c-length/open-review.sh`.
Projekt zum direkten Öffnen: `build/scrolltext-phase1c-length/length.mlt`.
[Ursache, Nachweise, Grenzen und Abnahme](extensions/docs/SCROLLTEXT-LENGTH-FIX.md). Ergebnisse/Manifest im Prüfbaum.
Alle bisherigen WIP-Dateien und alten isolierten Reviewbäume erhalten. SpeedZoom
und Schattenqualität unverändert. Jetzt zur manuellen Abnahme stoppen.
Keine neuen Commits/Pushes/Merges/Releases. Nachfolgende Einträge sind historisch.

---

# ScrollText Phase 1C – Schriftgrößenfehler gezielt behoben (25.10.2026)

Echte UI-Reproduktion: nominale 20 pt, tatsächlich weiterhin 18 pt durch Qt-
FontSizeAdjustment aus HTML-Heading/relativem CSS. PointSize allein genügte nicht.
Explizite Größenänderung ersetzt jetzt pro markiertem Formatlauf nur Größenwerte;
Heading-Metadaten werden für betroffene Absätze normalisiert, damit HTML-Reopen
keine Relativgröße reaktiviert. Farben/Fonts/Stile/Absatzgeometrie bleiben erhalten.
Größenanzeige verwendet aufgelöste Schrift statt pauschalem 36-pt-Fallback.
Keine Änderung am nativen Renderer oder Layoutcache nötig; Modul bytegleich
zum vorigen Phase-1C-Prüfstand. Schatten und SpeedZoom unverändert.

Neuer Tastatur-UI-Test 20/80/150/20 pt bestanden: Editor, tatsächliche Font-
Auflösung, HTML-Reimport, Tickerbreite/Loop-Periode, native Bilder, Cache gegen
frischen Producer, gemischte Größen, Undo/XML geprüft. Native Schrifthöhen
21/77/145 px, Rückkehr zu 20 pt bytegleich. Echter 150-pt-Export mit 100 Frames,
Frame 50 bytegleich zur nativen Komposition; PCM unverändert. Phase-1C-E2E,
native ScrollText-/Schatten-/Motion-Prüfungen und acht Exporte bestanden.
Alte Phase-1A-/1B-/1B.1-/1C-Exporte weiterhin bytegleich. Fehlgeschlagener
Reproduktionslauf vor dem Fix separat erhalten, kein Erfolg behauptet.

Korrigierter Start: `bash build/scrolltext-phase1c-fontsize/open-review.sh`.
Bericht/Messwerte: extensions/docs/SCROLLTEXT-FONTSIZE-FIX.md.
Alten Phase-1C-Prüfbaum als Vergleich erhalten. Keine neuen Funktionen,
kein Commit/Push/Merge/Release; jetzt zur manuellen Nachprüfung stoppen.

---

# ScrollText Phase 1C – Prüfstand bereit, manuelle Abnahme ausstehend (25.10.2026)

Der abgenommene Commit 51a53d7 wurde auf ausdrücklichen Auftrag nach
origin/feature/scrolltext gepusht. Neue Phase 1C als lokaler WIP darauf:
vier Richtungen, horizontaler Rich-Text-Ticker ohne Umbruch, Endlosschleife mit
Abstand und mehreren sichtbaren Kopien, zwei atomare Presets. Original-HTML
bleibt bei Moduswechsel bytegleich erhalten. Quellzeit statt Clip-/Animulations-
zustand; Schattenkernel/-qualität und bisheriger Aufwärtslauf unverändert.

SDK-Build, native Suite 11/11 in 3,89 s und echter UI-/Projekt-/Exportlauf
bestanden. 96 native Richtung-/Loop-/Tempo-/FPS-Kombinationen, unabhängiges
Bildoracle, Seeks/Zyklusgrenzen, 100-Millionen-Zyklen-Geometrie, lange Tickerzeile,
Fonts, Shadow, Cut/Split/XML/Snapshot bestanden. Presets/HTML-Erhalt/Undo und
Reopen in echter Qt-Anwendung geprüft. 100-Frame-Queue-/Direktexport vollständig
bytegleich. Acht weitere vollständige Videoexporte, vier Richtungen je Loop
an/aus bei 25/30/50/60 fps: ausgewählte native Frames bytegleich, PCM identisch.
Alte Phase-1A-/1B-/1B.1-Projekte mit neuem Renderer exportiert: Video und Audio
bytegleich, einschließlich aktivem Schatten. Vergleichsvorlauf mit isoliertem
Seek zum letzten duplizierten Hintergrundframe fehlgeschlagen; Referenzdecoder
auf kontinuierliche Dekodierung korrigiert, danach bestanden. Kein avformat-Fix.

Start: `bash build/scrolltext-phase1c/open-review.sh`.
Anleitung/Nachweise/Grenzen: extensions/docs/SCROLLTEXT-PHASE-1C.md.
SpeedZoom unverändert. Alte Reviewbäume und produktive Installation unberührt.
Jetzt zur manuellen Abnahme stoppen; keine weiteren Funktionen. Nur der zuvor
abgenommene Commit ist gepusht; Phase 1C nicht committen/pushen ohne Folgeauftrag.
Kein automatischer Merge oder Release.

---

# ScrollText Phase 1B / 1B.1 – manuell abgenommen (25.10.2026)

NanoTank hat den aktuellen Stand einschließlich optionalem Textschatten manuell
abgenommen und den lokalen Commit ausdrücklich beauftragt. Phase-1B-Editor,
HTML-Import/-Export, Tempo, Projekt-Undo und nativer Schatten werden zusammen
mit Tests, Berichten und dem ausschließlich dokumentierten Zukunftsbacklog
auf feature/scrolltext gesichert. Keine weiteren Funktionen beauftragt.

Vorhandene technische Nachweise: SDK-Build, native Suite 10/10, echter UI-/
Projekt-/Exportlauf; alte Phase-1A-/1B-Projektexporte ohne Schatten bytegleich.
Für diesen Commitauftrag keine neuen Builds oder Tests erforderlich/ausgeführt.
Prüfstand: `bash build/scrolltext-phase1b1/open-review.sh`.
Das Manifest bleibt Nachweis des tatsächlich getesteten WIP auf bac794f;
ein Commit allein erzeugt kein neues Binary. Build-/Appdaten bleiben ignoriert.
SpeedZoom unverändert. Kein Push, Merge oder Release. Die folgenden Einträge
beschreiben den zeitlichen Verlauf vor dieser manuellen Abnahme.

---

# ScrollText Phase 1B.1 – optionaler Textschatten zur manuellen Abnahme (25.10.2026)

Auf ausdrücklichen Auftrag auf dem vorhandenen Phase-1B-WIP ergänzt:
nativer Konturschatten, standardmäßig aus, Schwarz/75 %, ±X/Y-Versatz,
Blur einschließlich hartem Radius 0. Eigene Alpha-Abdeckung, endlicher Gauß-Blur,
premultiplizierte Komposition hinter der unveränderten Textebene. Keine Filter
oder zusätzlichen Spuren. Optionale MLT-Properties, gemeinsame Defaults,
Frame-Snapshot und normales Projekt-Undo. Durchlaufzeit berücksichtigt Nachlauf.

SDK-Build und Schatten-E2E bestanden; native Suite 10/10 in 3,38 s.
Unabhängiges Kontur-/SourceOver-Oracle, Deckkraftgrenzen, signed offsets,
Preview-Skalierung, Blur, Snapshot/XML/Transparenz bestanden. Echter Qt-Test
inklusive Farbdialog, Reglern, Undo/Redo, Reopen und Phase-1B-Regression bestanden.
100-Frame-Queue-/Direktexport mit aktivem Schatten bytegleich, Hintergrund-PCM
unverändert. Gespeicherte Phase-1A-/1B-Projekte mit neuem Renderer erneut exportiert:
Video und Audio jeweils bytegleich zu den alten Exporten. Keine manuelle Abnahme.

Start: `bash build/scrolltext-phase1b1/open-review.sh`.
Anleitung/Nachweise/Grenzen: extensions/docs/SCROLLTEXT-PHASE-1B1.md.
Alter Phase-1A-/1B-Prüfstand bleibt erhalten, produktive Installation unberührt.
Bestehenden WIP samt Zukunftsbacklog erhalten. SpeedZoom unverändert.
Jetzt stoppen zur manuellen Abnahme; keine weiteren Funktionen und kein
Commit/Push/Merge/Release im Rahmen dieses Auftrags.

---

# ScrollText Phase 1B – Prüfstand bereit, manuelle Abnahme ausstehend (25.10.2026)

Ausdrücklich beauftragte Phase 1B auf feature/scrolltext, Basis bac794f plus WIP.
QTextEdit-RichText-Eigenschaften mit Fonts/Größe/Bold/Italic/Underline/Farbe,
Absatzausrichtung/-abstand, Offline-HTML-Import/-Export und Tempo in px/s.
HTML vollständig im Projekt, Version 1 kompatibel; bestehende Clipgrenzen und
Tempo unabhängig. Benötigte Durchlaufzeit angezeigt. Gemeinsamer Offline-
QTextDocument-Typ; Ressourcen blockiert. Projekt-Undo mit UUID-Auflösung,
atomarem Import und zusammengefassten Tippfolgen; sofortiger Preview-Refresh.

SDK-Build, Phase-1B-E2E und separater Phase-1A-E2E bestanden. Native SDK-CTest
9/9 in 3,33 s. Fonts/Formatierung, 40/80/160 px/s bei 25/30/50/60 fps,
Snapshot-/Alpha-/Dauer-/XML-Regression, HTML-Export/Reimport pixelgleich,
Undo/Redo auch nach Lift/Clip-Rekonstruktion; Quell-HTML vor Reopen gelöscht.
Echter Menü-Mausklick/Quellmonitor/Eigenschaften/Vorschau und 100-Frame-
JobQueue-/Direktexport bestanden; Video bytegleich, Hintergrund-PCM unverändert.
Offscreen-UI/Dummy-Audio; Timeline per Modell, kein automatisierter Drag-and-drop.
Fehlgeschlagene Vorläufe, GDB-Befunde und Grenzen im Phase-1B-Bericht dokumentiert;
Test synchronisiert Graphänderungen und verwendet normalen Shotcut-Schließpfad.
Keine allgemeine Upstream-Audiomix-Reparatur oder manuelle Abnahme behauptet.

Start: `bash build/scrolltext-phase1b/open-review.sh` → Generate → ScrollText.
Bericht/Anleitung: extensions/docs/SCROLLTEXT-PHASE-1B.md.
Quell-/Binärhashes im ignorierten Prüfstand verifiziert. Phase-1A-Prüfbaum und
produktive Installation/Einstellungen unberührt. SpeedZoom unverändert.
Zukunftsplanung separat in SCROLLTEXT-BACKLOG.md, nichts davon implementiert.
Jetzt zur manuellen Abnahme stoppen; keine weiteren Funktionen, kein Commit/Push,
kein Merge oder Release.

---

# ScrollText Phase 1A – vollständige Standarddauer (25.10.2026)

NanoTank bestätigt manuell korrekte HTML-Darstellung und flüssigen Aufwärtslauf.
Restproblem behoben: neue Quellen verwenden tatsächliche QTextDocument-Höhe,
Bildhöhe und unveränderte 80 Projektpixel/s statt fester 30 Sekunden.
Out wird auf den ersten vollständig transparenten Frame aufgerundet, Länge ist
Out + 1. Gespeicherte Clipgrenzen bleiben erhalten; neue Quelle zum Prüfen anlegen.

SDK-Build und `python3 extensions/tests/scrolltext_e2e.py --application` bestanden.
Neue native Dauer-/Alpha-Prüfung für HD, 4K, schmales Format und 30000/1001 fps:
Schluss sichtbar vor Abschluss, Ende transparent, nach Verlängerung weiterhin
transparent, mittleres Bild und XML-Roundtrip bytegleich. 4K-Beispiel nun
805 Frames bei 25 fps (32,20 s); Tests rendern Stichproben in 320×180.
Bestehender Menü-/Quellmonitor-/Timeline-/Exporttest ebenfalls bestanden,
100 Frames Queue/Direkt bytegleich, Hintergrund-PCM unverändert.
Prüfstand und Hashmanifest aktualisiert. Start wie bisher mit
`bash build/scrolltext-phase1a/open-review.sh` → Generate → ScrollText → Öffnen.
Details: extensions/docs/SCROLLTEXT-PHASE-1A.md, Abschnitt Standarddauer.
Keine Phase 1B, SpeedZoom unverändert, kein Merge/Release/Push.

---

# ScrollText Phase 1A – Generate-Menü korrigiert (25.10.2026)

Die bisherige Integration erreichte nur den älteren OpenOtherDialog; im separat
aufgebauten Generate-Menü fehlte ScrollText. Serviceabhängige Aktion ergänzt,
inklusive Generate-Werkzeugleistenmenü und normalem Generator-/Quellmonitorpfad.
Launcher zeigte bereits auf den isolierten Build. SDK-Binary und Prüfstand jetzt
aktualisiert; Launcher/Hashmanifest werden vom E2E-Treiber gepflegt.

SDK-Build und `python3 extensions/tests/scrolltext_e2e.py --application` bestanden:
echter Qt-Menü-Mausklick, sichtbare/aktive Aktion, Dialog-Öffnen per Maus,
nativer Quellmonitor-Producer, obere Videospur, Split/Trim/Save/Reopen/Vorschau,
100-Frame-Queue-/Direktexport bytegleich und Hintergrund-PCM unverändert.
UI offscreen; Timeline per Modell, kein automatisierter Drag-and-drop-Nachweis.
Erster Lauf mit alten Testdaten ohne Marker fehlgeschlagen; frische Testdaten
pro Lauf eingeführt, vollständiger Folgelauf bestanden. Keine manuelle Abnahme.

Start: `bash build/scrolltext-phase1a/open-review.sh`, dann
Generate → ScrollText → Öffnen; Quellclip auf V2 ziehen.
Details: extensions/docs/SCROLLTEXT-PHASE-1A.md (Korrekturabschnitt).
SpeedZoom unverändert. Keine Phase 1B, kein Merge, kein Release, kein Push.

---

# ScrollText – Phase 1A End-to-End bestanden (25.10.2026)

Phase 0 durch NanoTank akzeptiert; minimale native Integration ausdrücklich
freigegeben und umgesetzt, ausschließlich feature/scrolltext. Eigener Producer
nanotank_scrolltext mit Qt-Renderworker, transparentem HTML-Beispielabspann,
Öffnen Andere/eigenen Eigenschaften, absoluter Quellzeit und normalem Projektformat.
SpeedZoom-Quellen/-Referenz unverändert; lokale native Regression 9/9 bestanden.
Gebündeltes Qt 6.10.3 / MLT 7.41: echter Shotcut-Dialog, zwei Videospuren,
Split/Trim, Save/Reopen, Vorschauframes, normaler EncodeJob und Headless-Export
bestanden. 100 Frames 320×180/25 fps; Queue-/Direktvideo und Hintergrund-PCM
bytegleich. Keine vollständige Matrix oder AppImage, keine manuelle Benutzerabnahme.

Bericht/Bedienung/Grenzen: extensions/docs/SCROLLTEXT-PHASE-1A.md.
Prüfstand: bash build/scrolltext-phase1a/open-review.sh
Prüfbasis a46a595 plus damaliger Phase-1A-WIP, Hashmanifest im Prüfverzeichnis.
Phase-1A-Quellen, Tests und Dokumentation werden auf ausdrücklichen Auftrag
lokal gemeinsam committiert. Keine produktive Installation, kein Push/Merge/Release. Jetzt stoppen;
Phase 1B erst nach neuer Freigabe. Folgende Phase-0-/SpeedZoom-Einträge historisch.

Sitzungsabschluss: Fortsetzungshinweise inklusive WIP-/Artefaktstatus und
Manifestpflege stehen im Abschnitt „Sitzungsabschluss und sichere Wiederaufnahme“
von extensions/docs/SESSION-HANDOFF.md. Dieser Dokumentationsauftrag ist keine
Freigabe für Phase 1B; keine neuen Tests/Builds. Der nachfolgende ausdrückliche
Commitauftrag sichert den zusammengehörigen Phase-1A-Stand lokal.

---

# ScrollText – ausschließlich Phase 0 abgeschlossen (25.10.2026)

PR #3 ist inzwischen gemergt; origin/main steht auf 8c5c25239167e37319999eada39d548ee858c9a4.
Eigener Branch feature/scrolltext ab diesem Stand; lokales main unverändert.
SpeedZoom nicht verändert. Vollständige neue ScrollText-Spezifikation gelesen,
nur Architektur geprüft und kleiner isolierter Qt-Rendernachweis ausgeführt.
Entscheidung und offene Nachweise: extensions/docs/SCROLLTEXT-ARCHITECTURE.md.
Eigener MLT-Producer mit QTextDocument bevorzugt; keine vollständige Integration.
Stopp nach Phase 0, weitere Umsetzung erst nach ausdrücklicher Freigabe.
Phase-0-Dokumentation wird auf ausdrücklichen Auftrag lokal gesichert.
Keine Implementierung, keine weiteren Builds/Tests, kein Push, Merge oder Release.
Die darunterstehenden SpeedZoom-Mergevorbereitungen sind historisch.

# RIFE Phase 3 – Funktionalität abgenommen (26.10.2026)

Copyright (C) 2026 NanoTank.

NanoTank hat Phase 3 mit echtem Videomaterial manuell geprüft und für den
getesteten Workflow ausdrücklich freigegeben. Bestätigt wurden RIFE-Interpolation,
sauberes Abbremsen und Beschleunigen, Tonhöhenkorrektur sowie automatische
SpeedRamp und Clipverlängerung. Diese Benutzerabnahme erweitert die dokumentierten
automatisierten Testergebnisse nicht auf ungeprüfte Workflows.

Die abgeschlossene Implementierung einschließlich zentraler Cleanup-Verwaltung
ist bereits mit `086b662` auf `feature/rife-interpolator` committet und gepusht.
Die abschließende Dokumentation der konkreten Benutzerabnahme wird auf demselben
Branch ergänzt. Bekannte Einschränkungen bleiben dokumentiert und unverändert.
Der Branch umfasst die zusammengehörige RIFE-Pipeline, automatische SpeedRamp,
begrenzte Quellanalyse, Framerate-Korrektur und zuvor geprüfte zentrale
Testartefaktverwaltung. Keine weitere Funktions- oder Performancearbeit.
Prüfergebnisse: [RIFE-FRAMERATE-FIX.md](extensions/docs/RIFE-FRAMERATE-FIX.md).
Lokale Reviewdateien bleiben erhalten; diese Freigabe löst keine Bereinigung aus.
Merge nach `main` und Release sind nicht freigegeben.

---

# RIFE Phase 3 – Quellframerate unabhängig vom Projekt (26.10.2026)

Copyright (C) 2026 NanoTank.

Ursache bestätigt: CLI verlangte ganzzahlige Quellframe-Indizes für gültige
Projekt-Schnittpunkte. Jetzt Originalfolge mit Randkontext gleichmäßig per RIFE
interpolieren und nur bei rasterfremden Grenzen das dichte Ergebnis exakt auf den
gewählten Zeitraum abtasten; samplegenaues PCM automatisch für diesen Fall.
Bisherige quellframe-genaue CFR-/Audiocopy-Verarbeitung erhalten. Lokale PTS-Prüfung,
begrenzte Analyse/Extraktion, Fortschritt, Abbruch und Cacheintegrität erhalten.
Echte VFR weiterhin mit klarer Fehlermeldung abgewiesen.

Echte lange Original-MKV erfolgreich über isolierte Shotcut-GUI verarbeitet:
31,560–34,720s,25-fps-Projekt,30000/1001-fps-Quelle,8×,Phasen20/25.
758 RIFE-Bilder/3,16s, automatische475-Frame-Rampe/19s,1→0,125→1,
Undo/Redo und beide Pitchmodi bestanden. Beide Exporte475 progressive Frames,
je912000 Audiosamples/Kanal mit kontinuierlichen PTS. 13 unabhängige Bildreferenzen
exakt, gesamte gewählte Quellzeit abgedeckt, keine benachbarten Doppelbilder.
Gespeichertes Projekt separat geöffnet und Wiedergabe vorangeschritten.
Originalanalyse142 Frame-Datensätze/0,308s; Vorbereitungsabbruch0,214s.
Zusätzlich sechs übliche Quellframeraten mit echtem RIFE und kurzer echter25-fps-
GUI-Regression bestanden. Keine Wiederholung der gesamten bisherigen Testmatrix.

Manuelle Abnahme: `bash build/rife-framerate-review/open-review.sh` öffnet das
fertige Projekt. Original-GUI-Lauf `test-work/rife/gui-g4l6a8do/` ausdrücklich
bis zur Abnahme geschützt; automatische Erfolge zentral bereinigt.
[Ursache, exakte Ergebnisse, Berichte und Grenzen](extensions/docs/RIFE-FRAMERATE-FIX.md).
Sicht-/Hörabnahme durch NanoTank offen. Produktive Installation, persönliche
Quelldateien, SpeedZoom und Fließtext unverändert. Branch/WIP erhalten;
kein Commit, Push, Merge oder Release. Frühere Prüfstände folgen historisch.

---

# RIFE Bugfix – Voranalyse auf Quellausschnitt begrenzt (25.10.2026)

Copyright (C) 2026 NanoTank.

Gesamte-Quelle-Frameprobe und implizites `-count_frames` aus Metadatenabfragen
entfernt. Begrenzte lokale PTS-Prüfung mit `-read_intervals`, direktes Seeking und
zeit-/framebegrenzte PNG-Extraktion. Präzise Nicht-Keyframe-Schnitte, MKV-Tickrundung,
Container-/Videobeginn und Endkontext geprüft; begrenzte Nachlese bei B-Frame-Pufferung; lokale VFR-Abweichungen abgewiesen.
Metadaten-/PTS-/Extraktionsphasen mit Heartbeats; vorhandene vollständige SHA256-
Integritätslesung getrennt mit MiB-Fortschritt sichtbar. Keine Cache-/Timeline-/
SpeedRamp-/GPU-Neuentwicklung, keine anderen Erweiterungen verändert.

Gezielter Test `extensions/tests/rife_range.py` bestanden: 120s/3600s MKV, gleicher
4s-Bereich jeweils148 Frame-Datensätze und ca.0,06s Voranalyse; auch spätes Seeking.
PNG-Frameindex-Orakel, EOF, 29,97fps, +5s Offset, VFR-Ablehnung; echte8×-RIFE-Verarbeitung
liefert800 Frames/200fps/4s mit unveränderten Audiopaketen. Analyse-Abbruch0,264s
inklusive Kindprozess-/Temp-Cleanup. Keine umfassenden Regressionen ausgeführt.
Belege `test-work/reports/09cb8d19ea06499d91cf5e9cbca420e9/`, erfolgreiche Medien
automatisch bereinigt. Kleine Diagnosen erhalten. Alte manuelle Prüfläufe geschützt.

Separater aktualisierter GUI-Start: `bash build/rife-range-fix-review/open-review.sh`.
Bestehendes Testbundle/aktive Benutzerprozesse unverändert, produktive Installation
und persönliche Videos unberührt. Persönliche lange MKV mangels Pfad nicht getestet.
[Ursache, genaue Messgrenzen, Tests und Anleitung](extensions/docs/RIFE-RANGE-ANALYSIS-FIX.md).
Branch feature/rife-interpolator erhalten, kein Push/Merge/Release.

---

# NanoTank RIFE Phase 3 – automatische vollständige SpeedRamp (25.10.2026)

Copyright (C) 2026 NanoTank.

Bestehender RIFE-Dialog erweitert: Zeitlupe2/4/8/16×, unabhängige Brems-/
Beschleunigungsframes und Tonhöhenkorrektur. Gleichmäßige kanonische RIFE-CLI und
unveränderter Cache; anschließend native editierbare Speed-Forward-Keyframes.
Der ausgewählte Quellausschnitt wird mit einem normalen Overwrite-Undo-Schritt
ersetzt und vollständig verlängert, ohne andere Clips zu verschieben. Freier
Spurraum, Sperre, Projekt/Profil und unverändertes Ziel vor/nach dem Job geprüft.
Bestehende Benutzerfilter/-links werden sicher abgewiesen, keine stillen Verluste.
Keine Änderungen an Timeline-/Filter-Grundklassen, SpeedZoom oder ScrollText.

Abnahmefall: 100 Quellframes / vier Sekunden bei25fps, Faktor8, Phasen20/25:
643 Ausgabe-Frames /25,72s, vier native sinusförmige Keyframes. Gesamte Quellzeit
abgedeckt, erster/letzter Originalframe und zusätzliche RIFE-Frames nachgewiesen.
Beide Audio-Modi haben identische Videobilder, unterschiedliche Audiosamples und
je1234560 Samples bei48kHz. FFV1-Metadaten im Testpfad verlustfrei progressiv korrigiert;
alle643 Frames beider Varianten geprüft. Einzelnes identisches Nachbarbildpaar
bei Ausgabeindex134/135 dokumentiert, keine aufwendige Korrektur.

Tatsächlich bestanden: echter neuer 8×-GUI-Durchlauf und Cache-Wiederverwendung,
Undo/Redo beider Pitchvarianten, Kollisions-/Sperr-/Fehler-/Abbruch-/Zieländerungsfälle,
14 unabhängige native200-fps-Bildreferenzen und acht bestehende native Regressionstests.
Frischer GUI-Lauf `test-work/reports/49731e9ec6b849a7bcb25eee6857bd73/` nach Erfolg
zentral aufgeräumt (1126891520 belegte Bytes). Diagnostizierte Fehlversuche nach
vollständiger Dateiliste/Archivierung zentral entfernt; manuelle Abnahmen geschützt.

[Architektur, genaue Testbilanz, Grenzen und manuelle Anleitung](extensions/docs/RIFE-PHASE-3.md).
Isolierter Start: `bash build/rife-phase3-review/open-review.sh`.
Produktive Installation, vorhandene Benutzerprojekte und persönliche Videos unverändert.
Primärer manueller Prüflauf: `test-work/rife/gui-qcm31skj/`, technischer Bericht
`test-work/reports/6ff6d48c471c42ffb9e394a92ff4adbb/`. Finaler GUI-Abbruch-Race-Test
`413883b1276f422a9ec1c55f460b6a17` bestanden und automatisch bereinigt; seine Chains
stimmen mit den auditierten Exportparametern überein. Launcher/Mediaverweise geprüft.
Acht diagnostizierte Fehlversuche nach Archivierung beseitigt: 7701053440 belegte
Bytes frei; erfolgreiche manuelle Abnahmen nicht freigegeben.
Manuelle Sicht-/Hörabnahme bleibt offen. Branch feature/rife-interpolator erhalten;
kein Commit, Push, Merge oder Release. Frühere Phasenberichte folgen historisch.

---

# Projektweite Testbereinigung und gemeinsame Ablage (25.10.2026)

Copyright (C) 2026 NanoTank.

Vollständiger Dry-Run der Entwicklungsablagen einschließlich SpeedZoom, ScrollText,
RIFE und alten Builds gespeichert unter `test-work/reports/initial-cleanup-20261025/`:
komprimierte vollständige Dateiliste, Größen nach Verzeichnis/Dateityp, Besitzer,
Git-Zugehörigkeit, exakter Löschplan und zurückgestellte Vorschläge. Danach nur
5932 verifizierte RIFE-Zwischen-PNGs per Einzelliste entfernt. 3308724224 belegte
Bytes frei (3,08 GiB), unmittelbarer Dateisystemzuwachs 3308646400 Bytes.
Hardlinks berücksichtigt, keine Ordner-Pauschallöschung. Quellbild-Anker, fertige
RIFE-MOVs, manuelle Prüfstände, SDKs, Referenz-/Buildstände und Git-Dateien erhalten.
Unklare SpeedZoom-/ScrollText-/Altbuild-Kandidaten nur Vorschläge, keine Freigabe fingiert.

Zentrale `Workspace`-/Registry-/Kernel-Lease-Verwaltung unter `extensions/tests/`:
`test-work/{speedzoom,scrolltext,rife,...}` von Git ignoriert, nur registrierte Testdaten.
Erfolg löscht eigene Arbeitsdaten, kleine Berichte bleiben; Fehler hält Diagnose,
manuelle Abnahme hält Dateien bis Freigabe. Aktive/ersetzte/fremde/verlinkte oder
getrackte Bestände werden geschützt. Prozessgruppen über Sessions kontrolliert;
exklusive Kernel-Dateileases schützen auch geöffnete/gemappte Dateien ohne Root.
SIGKILL-Reste bewusst nicht unklar automatisch entfernen. AGENTS.md dauerhaft ergänzt.

Umgestellt und tatsächlich geprüft: RIFE-Worker, vollständiger RIFE-GUI-Test,
SpeedZoom-Anwendung/JobQueue sowie 23er-Render-/Reviewablauf. RIFE-GUI-Arbeitsdaten
nach neuem Regressionstest automatisch entfernt: 242 Dateien/542859264 Byte,
manueller Phase-2-Prüfstand unter `build/rife-phase2-review/` bleibt geschützt.
14/14 Cleanup-Schutztests; SpeedZoom 23/23 mit maximalem Kanalfehler 0 und identischem Ton.
Reviewmodus bleibt explizit geschützt, kein Remote-CI-Erfolg behauptet.
Historische Benchmark-/Studien- und ScrollText-Referenzabläufe werden schrittweise
nach gemeinsamer Abhängigkeitsprüfung migriert, nicht blind umgebogen.

[Bereinigungsbilanz, Sicherheitsnachweise, Freigabe und Migrationsstand](extensions/docs/TEST-CLEANUP.md).
[RIFE-GUI-Anleitung](extensions/docs/RIFE-PHASE-2.md) bleibt gültig.
Persönliche Videoablagen, andere Projekte und produktive Installation unberührt.
Bestehender Branch feature/rife-interpolator/WIP erhalten; kein Commit/Push/Merge/Release.
Die nachfolgenden Einträge sind frühere Prüfstände.

---

# RIFE Phase 2 – GUI-Prüfstand zur manuellen Abnahme (25.10.2026)

Copyright (C) 2026 NanoTank.

Werkzeuge → NanoTank RIFE Interpolator: ausgewählter Timeline-Clip mit tatsächlichem
Quell-In/Out, Faktoren 2/4/8/16, nicht modaler Dialog, persistentes Ergebnisverzeichnis,
Fortschritt/Abbruch und automatische Wiedergabelistenaufnahme mit Undo. Dieselbe
eingebettete Phase-1-CLI, keine zweite Interpolation oder eigener Zeitfilter.
Hashbasierte Wiederverwendung; Timeline unverändert. Produktionsinstallation unberührt.

Finaler echter GUI-Test bestanden: `build/rife-gui-0ohlf5ui/gui-passed.json`.
Quelle Test.mp4 1440×1080/25 fps, Auswahl Frames 125–224 = 5–9 s, Ergebnis
800 progressive Intra-Frames/200 fps/4 s; Original-AAC-Pakete gleich, Audio 4,003 s.
Importdauer100 Projektframes, Wiederverwendung ohne Neuberechnung, Fehler und
Abbruch samt Bereinigung bestanden; beide Timeline-Clips unverändert. Timer5774.
Speed-Forward-Metadaten vorhanden, danach echter Vollrampenexport dieses GUI-Ergebnisses
mit beiden Audio-Modi erfolgreich: `build/rife-phase2-ramp/` (134 Frames/5,36 s).
Faktoren2/4/16, Cacheintegrität und Aufräumen separat geprüft; SDK/nativ8/8 bestanden.

Manueller Start: `bash build/rife-phase2-review/open-review.sh`.
[Anleitung, Nachweise und Grenzen](extensions/docs/RIFE-PHASE-2.md).
Der Prüfstand samt Ergebnissen bleibt bis zur manuellen Sicht-/Hörabnahme erhalten.
Die neue projektweite Cleanup-Aufgabe darf diesen Prüfstand nicht automatisch löschen.
Bestehender Branch/WIP, SpeedZoom und ScrollText unverändert; kein Commit/Push/Merge/Release.
Folgende Einträge sind historisch.

---

# RIFE – progressive FFV1-Korrektur und vollständiger Rampentest (25.10.2026)

Copyright (C) 2026 NanoTank.

Externe Phase-1B-Prüfung bestätigt Kurve/Bilder/Audio-Modi, findet aber falsche
Interlaced-Flags. Reproduziert: timeremap übernimmt progressive Frame-Property
nicht; FFV1 interpretiert fehlend als interlaced, auch bei progressivem Profil.
CLI-Exportpfad korrigiert jetzt per verlustfreiem FFV1/setfield=prog und expliziter
Field Order, Audio kopiert. Alle Framehashes/Audio-Pakete vor/nach gleich.
Keine installierte MLT-Binary geändert; direkter GUI-/MLT-Export außerhalb dieses
CLI-Pfads kann den unveränderten Laufzeitfehler weiterhin zeigen.

Beide kurzen Varianten: 100/100 Frames progressiv, auch Bilder/Audio zu bisherigen
Exporten gleich. Neuer vollständiger Rampentest über alle vier Quellsekunden:
beide Varianten 134 Frames/25 fps/5,36 s, je 257280 Audiosamples/Kanal,
Field Order progressive und 0/134 Interlaced-Flags. Rechnerisch 5,33 s,
auf Frameperiode aufgerundet. Neun native Bildreferenzen einschließlich
Quellframe 798 am Ende exakt getroffen; Quellende zeitlich abgedeckt.
Ein bekanntes Doppelbild: Frame 55 = 54, unverändert und dokumentiert.

Dateien: `build/rife-progressive-full/ramp-pitch{0,1}.mkv`.
Kurzer Vergleich: `build/rife-progressive-short/`.
Aktualisierter synthetischer Verifier vollständig bestanden, alle Field-Flags
ebenfalls geprüft. OpenCV fehlt lokal; kein eigener OpenCV-Test behauptet.
[Ursache, Nachweise, Grenzen und Aufruf](extensions/docs/RIFE-PROGRESSIVE-EXPORT.md).
Bestehender Branch/WIP, produktive Installation und andere Erweiterungen erhalten.
Kein Commit/Push/Merge/Release. Die nachfolgenden Prüfstände sind historisch.

---

# RIFE Phase 1B – echter Clip technisch bestanden (25.10.2026)

Copyright (C) 2026 NanoTank.

Ausdrücklich gewählte aktualisierte `Test.mp4`: 1920×1080/25 fps/AAC-Stereo,
Quellbereich 5–9 s. Echte RIFE-Interpolation mit vorhandenem rife-v2.3, GPU 0
(RTX 4070 außerhalb der Sandbox), festen Threads; keine Optimierung.
101 Bilder inklusive Endkontext → 202/404/808 → genau 800 Ausgabe/200 fps/4 s.
Alle Originalanker exakt; 3/3 echte Zwischenbildstichproben; keine erzwungenen
Endkopien. Audio-Pakete identisch, AAC-Dauer paketbedingt 4,002 s.

Echte Shotcut-26.9.27-MLT-Exporte: normal und Rampe mit/ohne Pitch,
je 100 Frames/25 fps/4 s und 192000 Stereosamples pro Kanal. Gewünschte
Ausgabezeitachsenpositionen 6–8,5 s im Testauszug lokal 1–3,52 s (20 ms Rundung).
Acht unabhängige MLT-Bildreferenzen treffen die erwarteten 200-fps-Quellindizes
exakt, einschließlich zusätzlicher RIFE-Frames. Beide Pitch-Videos bytegleich.
Erste/letzte Encodesamples per Seek gegen kontinuierliches Dekodieren geprüft.

Dateien: `build/rife-phase1b-real/`, isolierter Start:
`bash build/rife-phase1b-real/open-review.sh`.
[Realer Test, Dateien, Zeitbezug und Grenzen](extensions/docs/RIFE-PHASE-1B-REAL.md).
Rampenexport ist ein viersekündiger Ausgabetest, kein vollständiger Export aller
Quellsekunden nach Zeitdehnung. Zwei Einzelbilder angesehen; laufende Sicht-/
Hörprüfung, GUI-/JobQueue-/Lip-Sync-Abnahme offen. AAC-Decoderwarnung dokumentiert.
Quelle vor/nach Verarbeitung hashgleich. RifeShell/Binary unverändert.
Bestehenden WIP und Branch erhalten, keine produktive Installation oder anderen
Erweiterungen geändert. Kein Commit/Push/Merge/Release. Folgendes historisch.

---

# RIFE Phase 1B – eigener Clip per CLI vorbereitet (25.10.2026)

Copyright (C) 2026 NanoTank.

Weiter auf `feature/rife-interpolator`, bestehenden Phase-1-WIP vollständig erhalten.
`review.py --input DATEI --start SEKUNDEN --work-dir NEUER_PRÜFBAUM` führt vier
Sekunden/8×/200 fps, Originalton-Paketprüfung und echte Shotcut-26.9.27-MLT-Exporte
mit 1→0,125→1 samt Pitch an/aus aus. Kein neuer Zeitfilter oder GUI.
Optionales nächstes Quellbild als Endkontext vermeidet sieben pauschale Endkopien;
bei tatsächlichem EOF bleibt die begründete Haltestrategie erhalten.

Neuer vollständiger synthetischer Kontrolllauf bestanden: versetzter Start,
202/404/808 RIFE-Bilder → 800 Ausgabe/4 s/200 fps, 100 Originalanker exakt,
3/3 Zwischenbildstichproben echt verschieden, keine Endkopien im Kontextfall,
Audio-Pakete identisch; paketbedingt Audio 4,003 s wie unveränderte Referenz.
Drei echte MLT-Exporte je 100 Frames/25 fps/4 s und 192000 Audiosamples;
beide Rampenvideos trotz Pitch-Wechsel bytegleich. EOF-Fall separat bestanden.
Erster Lauf erkannte Audioverlust durch Muxer-Framebegrenzung; Eingabesequenz
statt Muxer begrenzt, vollständiger neuer Lauf danach bestanden.

Artefakte: `build/rife-phase1b-check/final/`, ausschließlich synthetischer
Funktionstest. Reale Quelldatei/Startzeit weiterhin nicht benannt; keine
Realmedien-/Sicht-/Hörabnahme behauptet. [Aufruf, Tests und Grenzen](extensions/docs/RIFE-PHASE-1B.md).
RifeShell/Binary, produktive Installation und andere Erweiterungen unverändert.
Kein Commit/Push/Merge/Release. Nachfolgende Einträge sind frühere Nachweise.

---

# RIFE Interpolator Phase 1 – technischer Exportnachweis (25.10.2026)

Copyright (C) 2026 NanoTank.

Neuer eigenständiger CLI-Prototyp auf `feature/rife-interpolator`, Basis vorhandenes
`origin/main` bei `8c5c252`. ScrollText-Branch `a88e394` erhalten, lokale main-/master-
Branches unverändert. Lokale RIFE-Binary/Modell wiederverwendet, RifeShell unverändert.
Keine neue GUI/Timeline-Automatik, keine Änderungen an bestehenden Erweiterungen.

Synthetischer 4-s-/25-fps-/1-kHz-Test: 8× → 800 Frames/200 fps, Video und kopiertes
PCM exakt 4 s, Ton bytegleich, all-intra ProRes HQ. Echte Exporte mit separat
entpackter Shotcut-26.9.27-Laufzeit: 25 fps/0,125× → 800 Frames/32 s,
792 unterschiedliche Bilder; Rampe 1→0,125→1 mit/ohne Pitch geprüft.
Konstante Tonhöhe ohne Pitch ca. 125 Hz, mit Pitch 1000 Hz. Kleine bestehende
MLT-Rundungsgrenze: maximal 5 ms, ein zusätzliches Doppelbild. Kein perfekter
Frame-für-Frame-Durchlauf behauptet. Faktoren 2/4/16 an kurzem versetztem Ausschnitt
und sechs Eingabe-/Überschreibschutzfälle ebenfalls bestanden.

Prüfdatei: `build/rife-phase1/diagnostic-200fps.mov`.
Finale Exporte/Messwerte: `build/rife-phase1/mlt-final/`.
Isolierter manueller Start: `bash build/rife-phase1/open-review.sh`.
[Testbericht, Grenzen und Abnahme](extensions/docs/RIFE-PHASE-1.md),
[CLI-Bedienung](extensions/prototypes/rife/README.md).
Realer Quellclip nicht benannt; GUI-/JobQueue-/Sicht-/Hörabnahme offen.
Produktive Installation/Einstellungen unverändert. Kein Commit/Push/Merge/Release.
Die nachfolgenden Einträge sind historische Stände.

---

# SpeedZoom P2 – Benutzerabnahme abgeschlossen, PR #3 zur Merge-Prüfung (24.10.2026)

NanoTank hat die konkrete Review-AppImage mit eigenen Clips erfolgreich geprüft:
Effekt funktioniert, Bildqualität freigegeben. Die native extreme-Abnahme und
vereinfachte Bedienung sind bestätigt. Keine weitere Funktions-/Performancearbeit.
Merge nach main ausschließlich durch NanoTank auf GitHub; kein automatischer Merge.

**Bekannte Kubuntu-Grenze:** Für dieses Review-Paket ist unter
Einstellungen → Player **„Alte Videoausgabe verwenden“ / “Use Old Video Output”**
erforderlich; anschließend Shotcut neu starten. Neue Videoausgabe nicht als
funktionsfähig/behoben ausweisen. Produktive Einstellungen werden nicht verändert.

**Deutsche Sprache geprüft:** Der enthaltene shotcut_de.qm-Katalog lädt auch mit
de_DE-Fallback. „Übergang“ und „Vorschau“ werden deutsch angezeigt. Neue SpeedZoom-
Texte (Preset, Custom, Advanced, Skalen/Blur) und Use Old Video Output fehlen im
Katalog und fallen auf Englisch zurück. Keine vollständige deutsche Übersetzung
behaupten; diese Prüfung verändert weder Algorithmus noch Oberfläche.
Lokaler Nachweis: build/ae-warp-german-check.json.

Fertiger Umfang: ein nativer AE-Warp-Algorithmus als SpeedZoom; reference als
Standard, gentle/extreme/Custom, frei editierbare Parameter, normale Clipüberlappung,
Undo/Redo und XML-Persistenz. Dokumentierte V1→V2-Custom-Migration mit geänderter
Bildwirkung. Transform-Shutter (48 Samples), Linse, virtuelle Ränder, Alpha und
kleine bytegleiche Optimierungen; keine Streak-Schicht und kein Crossfade.

Tatsächliche technische Nachweise: je Optimierung 182 RGBA-Frames bytegleich;
8/8 native Tests lokal und im SDK; 23 Paketexporte bei 25/30/50/60 FPS plus
HD-/4K-Smokes pixelidentisch zum eingefrorenen Oracle, Audio bytegleich zur
Luma/Mix-Baseline. Gepackte Qt-Anwendung/JobQueue normal und low vollständig
geprüft, ASan/UBSan/LSan separat auf Host bestanden. Details in USER-REVIEW.md.
Host-MLT 7.36.1 hat weiterhin den bekannten Kurzexport-Timeout; Paket-MLT 7.41
bestand separat. Keine Echtzeitgarantie, keine Thread-/CUDA-Experimente.

Alle fertigen Projektquellen, Testquellen und Dokumentation werden gemeinsam auf
feature/speedzoom-p2 veröffentlicht. Builddaten, Medien, AppImages, Appdaten und
private Quellen bleiben ignoriert und außerhalb von Git. Autor/Committer nur
NanoTank <2279938+NanoTank@users.noreply.github.com>.

PR: https://github.com/NanoTank/shotcut/pull/3.
Aktuellen Remote-CI-Status und Mergefähigkeit auf dem veröffentlichten PR prüfen;
lokale Erfolge sind kein vorweggenommener GitHub-CI-Erfolg. Der folgende Verlauf
ist historisch und ersetzt diese abgeschlossene Benutzerabnahme nicht.

---

# Funktionalität vor Performance – Reviewstand bereit (24.10.2026)

Verbindlich: **Neue Funktionen vor Performanceoptimierung.** Weitere Thread-
Benchmarks/CUDA/aufwendige Performanceexperimente zurückgestellt; keine neuen
Algorithmen oder Presetänderungen. Produktvision entsprechend aktualisiert.

- Begonnene einfache Optimierungen abgeschlossen: Sample-Metadaten vorberechnen,
  Koordinatensummen/Zentrum wiederverwenden, unnötiges fmod vermeiden. Je Änderung
  alle 182 RGBA-Frames bytegleich zur eingefrorenen nativen Referenz. Samplezahl,
  Mipmaps, Shutter, Linse und Presets unverändert. Kleine Medianmessung zeigt
  rund 36–43 % kürzere Kernel-Wandzeit; keine weitere Optimierung begonnen.
- Native Regression lokal und gepinntes SDK jeweils 8/8. ASan/UBSan/LSan separat
  auf Host bestanden. Paket: 23 reale Video/Audio-Fälle bei 25/30/50/60 FPS,
  zusätzlich HD/4K-Smokes: 0 Kanalabweichung zum eingefrorenen Oracle und Audio
  bytegleich zur Luma/Mix-Baseline. Details/fehlgeschlagene Vorläufe unten verlinkt.
- Vollständiger echter AppImage-Anwendungstest bestanden: Presets/Custom,
  Undo/Redo, stabile UI, beidseitiges Trimmen/Wiederherstellen, Save/Reopen,
  Vorschau und 75-Frame-Export. JobQueue normal/low nice 0/3, vollständiges Video
  und identisches PCM. appdata/application-test-crl4qy0t/ mit frischem Marker.
- Review-AppImage: out/Shotcut-NanoTank-01d9028f-wip-d65102ad-x86_64.AppImage
  SHA-256: d2a596dba6ed11f3abe436b0a27a3bb68cdc04565aa224cd0eba66a85d0652a1
  Quellstand dirty=true, HEAD 01d9028f; Quellfingerabdruck im Manifest.
  Nicht nur der alte Commitinhalt. Kein Commit/Push/Remote-CI/Merge/Release.
- Host-MLT-7.36.1-Kurzexport-Timeout bleibt offen; nicht durch Wiederholen als
  behoben deklarieren. Getestetes Paket verwendet getrennt MLT 7.41.
- Neue V2-Export-/Review-Tests ersetzen alte V1-Bildannahmen. FFmpeg-Launcher-
  Umgebung und kurze Audio-Fixtures korrekt abgegrenzt; fehlerhafte Erstläufe
  ausdrücklich kein Erfolg. Testquellen und bestehender WIP erhalten.

Einstieg zur Benutzerprüfung: extensions/docs/USER-REVIEW.md.
Vergleichsseite: build/ae-warp-review/index.html.
Paket-/Payloadnachweis: build/ae-warp-review/package-verification.json.
Weitere Optimierung zurückgestellt; nächste Freigabe durch NanoTank nach eigener
Prüfung des konkreten Review-Pakets. Produktive Installation unverändert.

---

# SpeedZoom: native Abnahme, ein Algorithmus, Performanceplan (24.10.2026)

NanoTank hat extreme mit eigenen bewegten Clips und vollständigem Export visuell
freigegeben. Keine gestalterischen Änderungen. Neue Produktentscheidung:
**nur AE-Warp als SpeedZoom**, ohne Versions-/Stilauswahl. Diese Entscheidung
ersetzt die älteren Legacy-Kompatibilitäts-/Freigabeangaben weiter unten.

- Normale Übergangseigenschaften bieten weiterhin gentle/reference/extreme,
  Custom und alle V2-Werte. Neuer Übergang startet mit reference.
- V1-Projekte werden deterministisch zu Custom migriert (v1-to-v2-1): A 1→Zoom,
  B 1/Zoom→1, bisheriger Blur; Rest reference, Switch/Dauer erhalten. Sichtbare
  Bildwirkung ändert sich bewusst. UI-Hinweis und Herkunftskennung; alte zoom/
  motion_blur bleiben erhalten. Bei Änderung werden aufgelöste V2-Werte gespeichert.
  Renderer und UI verwenden dieselbe Zuordnung; vorhandene V2-Werte haben Vorrang.
- V1-Abhängigkeiten per rg geprüft: alter Pixelpfad nur statische Funktionen in
  transition_speedzoom.c, historische Pixeltests erwarten alte Wirkung. Keine
  externen Produktionsaufrufer. Alten Pixel-/Streak-Code aus Produktionsdatei
  entfernt; Frameauswahl und historische Testquellen/Timinghilfen bleiben.
  Alte V1-Pixeltests nicht mehr am neuen Produktionsdienst registriert; neue
  eingefrorene V2-Vertragsprüfung ersetzt die aufgegebene Bildanforderung.
- Freigegebener Renderer/Header unverändert eingefroren unter
  extensions/tests/approved-warp-v2, SHA-256-Prüfung beim Testbuild. Lokaler
  Modul-/Review-Snapshot: build/ae-warp-approved-20261024. Keine privaten Clips kopiert.
- Keine Renderer-Performanceänderung. Erste Kernelmessung extreme vor Schnitt:
  ungefähr 95–99 ms/540p, 374–383 ms/1080p, 1479–1496 ms/4K bei 25/30/60 FPS.
  Einzelstichproben ohne Decoder/GUI/Encoder; keine Echtzeitgarantie. Pixelkernel
  dominiert (1080p etwa 94,5 % Wandzeit). Plan und genaue Daten:
  extensions/docs/AE-WARP-PERFORMANCE.md.
- Gezielte Prüfungen: 7×26 native RGBA-Frames bytegleich zur eingefrorenen
  Referenz, außerdem neun Performanceframes bytegleich. CTest-Auswahl 3/3
  bestanden inklusive Alt-XML-/Migrations-/erneutem XML-Roundtrip und Audio-
  Serviceidentität. Fokussierter UI-Hosttest mit isolierten Daten bestanden:
  appdata/warp-ui-9nm1z3ke/project.mlt.warp-passed. Kein Versionsdropdown,
  Presets/Custom, Undo/Redo, Save/Reopen und Vorschau geprüft.

Nächster Schritt: begrenzte, einzeln verglichene Kerneloptimierungen nach dem
Performanceplan; erst danach breite Regression, Video/Audio/JobQueue und AppImage.
Keine Sample-/Blur-/Lens-/Mipmap-Qualitätsreduktion. Bestehender Featurebranch/PR #3,
kein Commit/Push/Merge/Release, keine Änderung an produktiver Installation.
Vorhandene andere WIP-Dateien erhalten; Produktvision aktualisiert.

---

# Native AE-Warp-v2-Integration – kleiner Prüfstand (24.10.2026)

NanoTank hat die Offline-Studie v2 einschließlich gentle/reference/extreme ausdrücklich
visuell freigegeben. PRODUCT-VISION.md ist die verbindliche gestalterische Grundlage.
Die älteren Aussagen über ausstehende **Prototyp**-Freigabe weiter unten sind überholt.
Die native Integration benötigt weiterhin ihre eigene manuelle Abnahme.

- Bestehender Branch feature/speedzoom-p2; kein Commit/Push/Merge/Release.
- Explizite Transition-Property `warp_style=ae-warp-v2`; fehlende/unbekannte
  Stilkennung bleibt im unveränderten Legacy-Pfad. `zoom`, `motion_blur`,
  `switch_point` und `speedzoom_version` werden nicht umgedeutet.
- Native Umsetzung in `extensions/mlt/speedzoom/warp_v2.{c,h}`: freigegebene
  Kurven, B-Key-Vorlauf, 48 Transform-Belichtungssamples, premultiplizierte
  Float-Mipmap-Pyramide, bilineare Abtastung, Linse nach Transform, mirror/clamp.
  Kein Streak-/Advektionslayer, kein Crossfade. Parameter-Snapshot pro Frame.
- Normale SpeedZoom-Eigenschaften: explizite Stilwahl, drei Presets, separate
  A/B-Skalen, Blur/Linsenstärke, aufklappbare erweiterte Parameter. Presets schreiben
  konkrete Werte atomar über den bestehenden Undo-Pfad und erhalten den Switch.
  Einzeländerung ergibt Custom; Speicherung über normale Transition-Properties.
  Eigene speicherbare Presets sind noch nicht implementiert.
- Bewegtes Video: jeder aktuelle A/B-Frame wird verarbeitet. Shutter integriert
  Transformationen dieses aktuellen Quellframes wie im freigegebenen Prototyp;
  keine zusätzlichen Decoder-Seeks/subframe Quellzeitinterpolation. Dies ist
  keine zusätzliche Bewegungsunschärfe der im Quellclip selbst bewegten Objekte.
- Randbehandlung virtuell gespiegelt, ohne großes Tile-Bild. Automatische
  Ausdehnung wie in den drei freigegebenen Presets; kein separater nativer
  Tile-Ausdehnungsregler. Pyramidenallokationen lokal pro Bild, noch nicht optimiert.

Tatsächlich geprüft:

- Isolierter inkrementeller Modul-/Shotcut-Build und Installation nur in staging.
- `check.py`: bestanden. Einheitliches rotes Alpha-Fixture bleibt für Alpha erhalten;
  strukturierte Marker prüfen nun Blur/Linse und Konvergenz. 48/96-Sample-Maxima
  0/1/0/1 pro sichtbarem Kanal; Renderer/Settings/abgenommene PNGs nicht verändert.
- `warp_parity.py`: alle 30 originalen v2-PNGs der drei Presets bei 640×360,
  maximal 1/255 Kanalabweichung. Dazu 26 frameveränderliche RGBA-Eingaben mit
  Alpha/unsichtbarem RGB für reference und Custom (65×37, Switch 25 %, clamp):
  maximal 1/255 sichtbare premultiplizierte Farb-/Alphaabweichung. Snapshot- und
  Quellpuffer-Unverändertheit geprüft. Erstversuch verglich undefinierte Straight-
  RGB-Werte bei Alpha 0; durch Vergleich sichtbarer Farben korrigiert.
- `warp_video.py`: echter avformat/MLT-Graph mit zwei bewegten FFV1-Clips,
  26 Frames bei 30 FPS / 160×90, verlustloser BGRA-Export vollständig dekodiert,
  maximal 1/255 gegen Python-Referenz des jeweiligen Quellframes.
- Gezielte Legacy-CTest-Auswahl: 5/5 bestanden (Timing, Zoom, Blur, Transition,
  Graph), 1,41 s. Kein Stress/HD/4K, keine volle Export-/CI-/AppImage-Matrix.
- Neuer Testtreiber hatte zunächst einen falschen MLT-Repository-API-Aufruf;
  korrigiert, danach kompiliert und obige Bildprüfungen bestanden.
- Erster fokussierter UI-Test: Sandbox-Audiofehler und 45-s-Timeout, nicht bestanden.
  Separater Host-Lauf erfolgreich: frischer `.warp-passed`-Marker, Stilwahl, alle
  drei Presets, sofortige Custom-Änderung, Undo/Redo, Legacy-Werte erhalten,
  tatsächliches Save/Reopen und Preview-Start/Stop geprüft. Isolierte Appdaten:
  `appdata/warp-ui-oqebgj_u/` (application.log und shotcut-log.txt).

Review: `build/ae-warp-native/index.html` (Studie links / nativ rechts),
`{gentle,reference,extreme}.mp4`, `parity.json`, `moving-native.mp4`,
`moving.mlt`, `moving-parity.json`; Logs `build/ae-warp-native-{parity,video}.log`.
Originale Studie und sämtliche anderen vorhandenen WIP-Dateien erhalten;
`check.py` gezielt ergänzt. PRODUCT-VISION.md unverändert erhalten.

Nächste Grenze: nativen Stand mit eigenen Clips über normale Überlappung prüfen
lassen. Erst danach Performanceoptimierung und große Matrix. PR #3 nicht mergen.

---

# SpeedZoom P2 – AE-Referenzstudie, visuelle Freigabe ausstehend

Aktueller Auftrag: konkrete AE-Effektkette statt weiterer freier Warp-Interpretation.
Die früheren P2-Abnahmen/Artefakte darunter sind historisch und bestätigen keine
Übereinstimmung mit dem neu benannten Tutorial.

- Kleine Offline-Studie unter `extensions/prototypes/ae-warp/`; 26 Frames bei
  30 FPS (0,867 s), A 100→300 %, B 25→100 %, Mirror Tile 400 %, Transform-
  Shutter 360° und zusätzliche optische Linsenabbildung bis FOV 160.
- Keine neue Streak-/Advektionsschicht. Bildinhalt wird direkt transformiert und
  zeitlich gemittelt. Die zwei noch unbestätigten Effektreihenfolgen werden
  getrennt gezeigt; Kurve, Phase und Linsenmodell sind explizite Annahmen.
- Noch kein bestätigter Tutorial-Link/Originalvergleich. Keine Behauptung eines
  pixelgleichen oder visuell freigegebenen AE-Nachbaus. Details und Primärquellen
  in `extensions/prototypes/ae-warp/README.md`.
- Native MLT-/UI-/Projekt-/Audio-/Exportpfade unverändert. Keine endgültige
  Integration, Performanceoptimierung, vollständige Testmatrix oder AppImage-CI
  vor visueller Freigabe durch NanoTank. Prototype-Commit mit `[skip ci]`.
- Architekturvorschlag: expliziter versionierter Referenzstil; fehlende Stil-
  Property behält Legacy-Verhalten. Legacy + Blur 0 bleibt P1, keine verdeckte
  Migration. Die zwei ungleichen Skalierungen werden nicht in die alte
  symmetrische Zoomdefinition gezwungen.

Fokussierte Prüfungen bestanden: A/B-Skalen und Richtung, endliche 400-%-Tiles,
scharfe Endpunkte, Premultiplied-Alpha, unveränderte Eingaben. 48/96-Sample-
Vergleich maximal 1/255 Differenz in sichtbaren premultiplizierten Farb-/Alpha-
Kanälen an den vier geprüften Frames. Keine Aussage zur vollständigen Regression.
Acht kurze Kandidaten-/Stufen-/Reihenfolge-Sequenzen (zwei Motive × vier Varianten)
in 640×360 gerendert; Offline-NumPy-Wandzeit 248,9 s, ausdrücklich kein nativer
Performancewert. Dazu vier kleine native P1-/Alt-P2-Baseline-Exporte, gleiche
Motive, Dauer, FPS und Schnitt. Bilder vor/nach dem Schnitt tatsächlich inspiziert:
weiche inhaltsabhängige Trails, ohne alte Max-/Screen-Fächer. Der harte
Farb-/Motivwechsel bleibt sichtbar; keine visuelle Übereinstimmung mit dem noch
unbestätigten Originalvideo behauptet.

Lokale Vorlage zur Abnahme: `build/ae-warp-prototype/index.html`,
`photo/comparison-loop.mp4`, `card/comparison-loop.mp4`, frameweise PNGs,
`parameters.csv` und `review-bundle.zip`. Logs: `build/ae-warp-prototype.log`,
`build/ae-warp-prototype-baselines.log`, `build/ae-warp-prototype-check.log`.
PR #3 bleibt offen, kein Merge/Release. Erst nach NanoTanks visueller Freigabe
native Integration, Optimierung und vollständige Testmatrix.

---

# SpeedZoom P2 – finale Zieldefinition: Bild wird selbst zu Speed-Streaks

Stand 24.10.2026, weiter `feature/speedzoom-p2` / PR #3. Kein Merge/Release.
Die gerade zuvor gepushte Fassung `cda7eae` ist nach der zusätzlichen Zieldefinition
überholt: Sie hielt einen vollständig lesbaren P1-Kern unter dem Effekt.

- Zusätzliche räumliche Advektion des **gesamten** ausgewählten Bildes: A streckt
  Konturen nach außen, B zieht sie nach innen. Am Peak bei 100 % bleibt keine
  unverzerrte P1-Ebene erhalten; Ausgabe stammt vollständig aus dem radial
  transportierten Streak-Bild. Keine dekorativen Strahlen, kein A/B-Crossfade.
- Fortschreitende Bildauflösung mit `amount^0.6 * phaseProgress^6`:
  60 % ergeben am Peak 73,6 % räumlich transportiertes Bild, 100 % ergeben 100 %.
  Frühe Bewegung bleibt lesbar; P1-Zoomkurve und Switch sind unverändert.
  Der Streak selbst beginnt weiterhin mit der Zoombewegung, ohne Zeitfenster.
- Bounded monotone radiale Lookups innerhalb des Bildes, gemeinsame Tabelle
  mit 1025 Einträgen statt einer Potenz pro Pixel. Premultiplied-Alpha auch
  bei der räumlichen Bildauflösung; keine Veränderung der Eingangsframes.
- Erneute synthetische/fotografische Vergleiche 3 s / 8x / 50 % / 0/60/100 %:
  am Peak echte radiale Bildstreifen statt lesbarer Motivebene, deutlich stärkere
  Auflösung bei 100 %. Bildfolgen tatsächlich inspiziert, einschließlich frühem
  Zoom und getrennt A/B am Peak. Dunkler Turm mit Einzellicht erzeugt naturgemäß
  wenige breite Strahlen; die dichte Nachtstadt viele feinere radiale Streifen.
- Alle 19 frühen Markerzentren bei 60/100 % exakt an den P1-Positionen im
  fotografisch ergänzten Test (`build/p2-dissolve-final-visual/early-tracking.csv`).
  Der Marker wird am hellsten Plateau verfolgt; am Peak soll er sich auflösen.
- Native Regression ersetzt die alte "Kern immer erhalten"-Vorgabe durch
  tatsächlichen Kernverlust/Transport am Peak. Blur 0 weiterhin bytegleich P1;
  Alpha, unsichtbare Farben, Ränder, Seeks und kurze Übergänge bleiben geprüft.

- CTest nun 6/6 (inklusive versioniertem HD-/4K-Stress), skalare Exportreferenz
  bei allen FPS erfolgreich. ASan/UBSan/LSan inklusive ungerader HD-/4K-Puffer
  und Valgrind erfolgreich, 0 Fehler/0 verbleibende Bytes.
- Zusätzlicher direkter Host-Export hing einmal ohne Ausgabe (60-s-Timeout),
  während beide echten Queue-Dateien vollständig waren. Isolierte Wiederholung
  bestand inklusive UI/Undo/Save und identischen normalen/niedrigen Exporten.
- Pixelpfad optimiert: unnötige libm-Min/Max-Aufrufe durch Inline-Vergleiche für
  nachweislich endliche Bildwerte ersetzt, ohne Fast-Math-Compilerflags. Die
  vollständigen 75 RGBA-Frames des Referenzfalls bei 60 und 100 % sind vor/nach
  Optimierung bytegleich (SHA-256-Vergleich). Kernel-CPU bei 25 FPS je nach
  Auflösung um ca. 8–10 % geringer; keine visuelle Abschwächung.

## Finale lokale Nachprüfung der Bildauflösung (4b37580)

CTest 6/6 in 3,61 s: Timing, Bild/Blur, eingefrorenes P1, Übergang, Graph und
ungerade HD-/4K-Alpha-Puffer. Skalare Exportreferenz plus alle bisherigen
P1-/Audiofälle bei 25/30/50/60 FPS erfolgreich. ASan/UBSan/LSan einschließlich
1921×1081 und 3841×2161, Wechsel 25/50/75 %: keine Meldung. Valgrind:
0 Fehler, 0 Bytes verbleibend, 2867881 Allokationen/Freigaben.

Pixelgenauigkeit der CPU-Optimierung: komplette 75-Frame-RGBA-Sequenzen
bei 60/100 % vor/nach Inline-Min/Max bytegleich; zusätzlich native vollständige
RGBA-Matrix mit fraktionalem Alpha, Zoom 1/3/8/12, Blur 0/60/100, kurzen und
asymmetrischen Phasen sowie jeder Frameposition bytegleich.

**Referenzfall:** Ryzen 9 7950X, 75 Frames / 25 FPS / 3 s / Zoom 8 / Wechsel 50 %.
Detailkarte mit weißem Marker, FFV1/BGRA-Decodierung, MLT-null-Consumer
`real_time=-1`, vollständiges RGBA-Bild; keine GUI/GPU/VSync. Je ein Lauf,
CPU-Zeit über alle Prozess-Threads, RSS einschließlich Laufzeit/Decoder/Pool.
RSS-Schwankungen sind kein Beleg für einen stärkebedingten Speichergewinn.

| Auflösung | Blur | Wandzeit (s) | CPU (s) | RSS (MiB) |
|---|---:|---:|---:|---:|
| 960×540 | 0 % | 0.565 | 1.13 | 91.97 |
| 960×540 | 60 % | 1.116 | 4.93 | 94.55 |
| 960×540 | 100 % | 1.115 | 5.06 | 95.49 |
| 1920×1080 | 0 % | 1.065 | 3.78 | 118.95 |
| 1920×1080 | 60 % | 3.169 | 18.15 | 122.56 |
| 1920×1080 | 100 % | 3.369 | 19.12 | 130.25 |
| 3840×2160 | 0 % | 2.918 | 13.91 | 190.08 |
| 3840×2160 | 60 % | 10.530 | 69.22 | 215.54 |
| 3840×2160 | 100 % | 10.881 | 71.11 | 215.14 |

Die 36 Decode-/Transition-Kombinationen aus 540p/1080p/4K, 25/30/50/60 FPS
und Blur 0/60/100 % sowie acht vollständige kurze HD-/4K-FFV1-Exporte mit
Dekodierprüfung sind erfolgreich. Separate reine Kernelmessung (synthetisches
RGBA, 1 s, Zoom 8, ohne Decoder/GUI): 540p bei 100 % etwa 9–10 ms/Frame;
1080p/25 etwa 32,5 ms/Frame, 4K/25 etwa 120,3 ms/Frame. 4K ist deutlich
unter Echtzeit, 1080p bei hoher FPS ebenfalls; 540p lässt wesentlich mehr
Vorschaureserve. Keine interaktive Echtzeitgarantie; keine GPU-Optimierung.

**Lokale fehlgeschlagene Läufe:** Host-MLT 7.36.1 lieferte in zwei Läufen
eine leere Low-Datei trotz Exit 0 und einmal einen Timeout im zusätzlichen
direkten Export. Die Dateiprüfungen haben diese Läufe zurückgewiesen.
Eine vollständige Wiederholung vor der pixelgleichen CPU-Optimierung bestand
inklusive normal/low-Video-/Audioidentität. Die sporadische Host-Leerausgabe
ist nicht als behoben ausgewiesen; AppImage und dessen gebündelter Renderer
wurden gesondert auf dem Host geprüft (Ergebnis unten). Kein automatisches Wiederholen im Test,
kein Abschwächen der Erfolgskriterien. Upstream-JavaScript-Tests lokal nicht
ausgeführt: Node.js fehlt; die sechs nativen und die Pakettests sind separat.

Lokale Belege: `build/p2-dissolve-fast-render.log`,
`build/p2-dissolve-fast-asan{,-stress}.log`,
`build/p2-dissolve-fast-valgrind.log`,
`build/p2-fast-equivalence.log`,
`build/p2-dissolve-fast-alpha-equivalence.log`,
`build/p2-dissolve-reference-benchmark/results.json`,
`build/p2-dissolve-preview-benchmark/results.json`,
`build/p2-dissolve-fast-kernel-benchmark.jsonl`.

## Getestete finale AppImage

Implementierung `4b3758082fed4c6ee944de8b1b4c893e451faee5`.
[AppImage-CI #26](https://github.com/NanoTank/shotcut/actions/runs/40116582857)
vollständig erfolgreich, ebenso Linux-Build und Formatprüfung. Native SDK-Tests
6/6 in 21,15 s; Paket-Exportreferenz, echte JobQueue normal/low und visuelle
synthetische/fotografische Vergleiche erfolgreich. Der Download wurde lokal
gegen die mitgelieferte SHA-256-Datei geprüft.

- [Getestete AppImage samt SHA-Datei und Manifest](https://github.com/NanoTank/shotcut/actions/runs/40116582857/artifacts/12570397316)
- [CI-Diagnosen einschließlich fotografischer Vergleichsvideos, Peak-Frames und HTML](https://github.com/NanoTank/shotcut/actions/runs/40116582857/artifacts/12569407515)
- Dateiname: `Shotcut-NanoTank-0d25534a-x86_64.AppImage`
- SHA-256: `23f7c3b81905c60e5c329dded8b9a796171168b81bcd3147e7424f18459fc056`

Manifest `dirty=false`, Commit `0d25534a1449449167039e4ff47f4700ef2cbe81`:
das ist ausschließlich GitHubs synthetischer PR-Prüfmerge mit den überprüften
Eltern `main=f67db69` und `feature/speedzoom-p2=4b37580`, kein erfolgter Merge.
PR #3 bleibt offen. Keine Veröffentlichung als Release; Artefakt 30 Tage.

**Zusätzliche Kubuntu-Prüfung genau dieses Pakets:** Zwei vollständige isolierte
Qt-Anwendungs-/JobQueue-Läufe erfolgreich. Jeweils nice 0/3, echte normale und
niedrige EncodeJobs, beide vollständigen Ausgaben mit identischen dekodierten
75 Video-Frames und PCM-Prüfsummen. Undo/Redo, stabile UI-Liste, Speichern/Öffnen,
Preview-Start/Stop ebenfalls erfolgreich. Die vollständige Paket-Exportmatrix
mit skalarem Bild-Oracle und Audiovergleich bei 25/30/50/60 FPS ebenfalls
lokal erfolgreich. Keine leere Datei und kein Timeout in diesen Paketläufen.
Damit wird die sporadische Host-MLT-Leerausgabe ausdrücklich **nicht** als
behoben ausgegeben; der gebündelte Renderer hat seine gesonderten Tests bestanden.

Lokale Paketbelege: `build/p2-final-appimage-application-{1,2}.log`,
`build/p2-final-appimage-render.log`, die zugehörigen isolierten Projekte
`appdata/application-test-l73b8l4n` und `appdata/application-test-8zpvrmez`.
Das geprüfte Paket liegt unter `build/p2-final-tested-artifact`, die vollständigen
CI-Diagnosen unter `build/p2-final-diagnostics`. Tatsächlich inspizierter
fotografischer Paketvergleich: `build/p2-final-diagnostics/build/p2-visual/photographic/review.html`.
Alle 19 frühen Markerpositionen im CI-Paket bei 60/100 % exakt P1 (0 Pixel Fehler).

Der Abschlusscommit ergänzt ausschließlich STATUS/Handoff; der oben genannte
Quellstand bleibt die nachvollziehbare Grundlage des lokal und in CI geprüften
Artefakts. Manuelle visuelle Abnahme durch NanoTank bleibt erforderlich.

---

# SpeedZoom P2 – räumlicher Warp-Streak-Stil

Stand 24.10.2026, `feature/speedzoom-p2`, PR #3, kein Merge/Release. Die bisherigen
Standberichte darunter dokumentieren verworfene Vorstufen.

- 55/45-Mittelwert ersetzt: vollständiger P1-Kern plus abfallender radialer
  Peak-Transport. Tatsächliche Lichtpunkte/Konturen erzeugen lange Trails;
  kein künstlich erzeugter Stern-/Strahlenhintergrund und kein Crossfade.
- Zoomkurve/Switch unverändert. Bewegung aus gültiger P1-Belichtung treibt den
  räumlichen Span. Keine 1x-Sample-Dominanz, kein erfundener historischer Zoom.
- Adaptiv 3–10 rekursive Durchgänge auf halber Breite/Höhe statt hoher
  Vollbild-Samplezahl; drei wiederverwendete Pool-Puffer, acht Zeilenslices.
  Zusatzspeicher 4K 23,73 MiB plus P1-Ausgabe; Premultiplied-Alpha durchgehend.
- Native Lichtpunktprobe vor Schnitt: 60/100 % Tail 104/144 Pixel nach innen;
  nach Schnitt 208/385 Pixel nach außen (960-Pixel-Bild, unterschiedliche
  Markerabstände zur Mitte, Schwellwert 16/255). Kein falscher Gegenschweif.
- 19 frühe Frames mit 0/60/100 % exportiert; voller weißer Kern folgt P1 innerhalb
  2 Pixel monoton. Halbhelligkeitskonturen werden absichtlich zu langen Trails.
- Echte NASA-Nachtstadt-/Startturmfotos zusätzlich zu Raster/Ringen: Bilder und
  Storyboards visuell geprüft, 60 % deutlich gerichtete lange Lichtspuren,
  100 % wesentlich stärkere/weitere Fächer. Vergleichsvideos/HTML mit Credits.
  Quellen und Hashes versioniert; Fotodateien bleiben außerhalb Git/AppImage.
- CTest 5/5; unabhängige skalare RGB-Exportreferenz und bisherige P1-/Audiofälle
  bei 25/30/50/60 FPS erfolgreich. Alpha-/unsichtbare-Farben-/Rand-/Seek-Matrix
  erweitert. Blur 0 bytegleich eingefrorenem P1, Zoom 1/Endpunkte scharf.
- Qt-Test inklusive Undo/Redo, Save/Reopen und echte normale/niedrige JobQueue-
  Exporte erfolgreich wiederholt. Erster lokaler Low-Auftrag lieferte trotz Exit 0
  einen leeren Container; die Dekodierprüfung hat ihn korrekt zurückgewiesen.
  Kein Testerfolg daraus abgeleitet. Wiederholung mit vollständigen identischen
  Video-/Audio-Prüfsummen erfolgreich (`build/p2-warp-application-retry.log`).
- Linux-Exportfix unverändert; keine Änderungen an produktiver Software,
  neuer Videoausgabe, Parametern oder UI-Anordnung.
- Grenzen: Halbauflösung verbreitert sehr feine Trails; dichte Konturen können
  helle Fächer bilden. Quellbildabhängig, keine künstlichen Spuren bei fehlenden
  Details. Starker Motiv-/Farbwechsel und Bildzentrum bleiben sichtbar.

Finale Speicher-/Leistungsnachprüfung und AppImage-CI werden nach Abschluss
mit konkreten Ergebnissen und Artefaktlinks ergänzt.

---

# SpeedZoom P2 – Shutter folgt der tatsächlichen Zoomkurve

Stand: 24.10.2026, weiterhin `feature/speedzoom-p2` und PR #3, kein Merge.
Die erneute manuelle Abnahme meldete bei 3 s / 8x / 50 % / Blur 100 % einen
optischen Zoomverzug. Die früheren Standberichte darunter sind historisch.

- Ursache bestätigt: Der unabhängige Span konnte schon früh größer als die
  zurückgelegte Bewegung sein. Viele frühere Samples wurden auf 1x geklemmt und
  überlagerten dadurch den aktuellen Zoom. Die bisherige Binärversion scheitert
  am neuen weißen Marker-Regressionsfall (`build/p2-shutter-old-regression.log`).
- Neue Samples werden aus der unveränderten P1-Kurve über einen simulierten
  Belichtungszeitraum berechnet. Sie bleiben vollständig in der jeweiligen
  A-/B-Phase; kein Extrapolieren oder Clamping von Zoomfaktoren auf 1x.
- Halbbreite: Amount × min(0,45 s, 25 % Abstand zum äußeren Phasenendpunkt).
  Ganze Belichtung am Schnitt innerhalb der Phase verschieben, nicht Samples
  über den Clipwechsel ziehen. A-Zooms steigen, B-Zooms fallen chronologisch.
- 55 % aktueller Zoomkern, 45 % Bewegungsintegration; adaptive 4–24 Samples.
  Kein künstlich verspäteter Blur-Beginn; frühe mittlere Vergrößerung mindestens
  P1. Blur 0 bleibt bytegleich P1, Zoom 1/Endpunkte/<=2 Frames scharf.
- Weißer Marker, Ringe und Raster statt alleiniger Farbflächen: alle 19 frühen
  Frames des Referenzfalls mit Blur 0/60/100 % exportiert. Kernpositionen bei
  60/100 % jeweils maximal 0,5 Pixel von P1 entfernt, monotoner Fortschritt
  von x=580 zu x=746,5. Der alte Algorithmus besteht dieselbe Prüfung nicht.
- Bildfolge tatsächlich visuell inspiziert: klare Vergrößerung von Anfang an
  entsprechend P1, gleichzeitig wachsende radiale Spuren. Frame 1 folgt bereits
  der P1-Bewegung von 0,5 Pixel; die langsame P1-Anfangskurve wurde nicht geändert.
- CTest 5/5 erfolgreich (2,07 s), neue geometrische Frühphasenprüfung, getrennte
  Richtungen, Phasengrenzen, echte Curve-Samples, asymmetrische Wechselpunkte,
  Alpha/Ränder/kurze Übergänge, P1-Referenz und Snapshot-/Seek-Prüfungen.
- Vollständiger Qt-Anwendungs-/Auftragstest inklusive normaler/niedriger
  Priorität, Undo/Redo und Speichern/Öffnen erfolgreich
  (`build/p2-shutter-application.log`). Linux-Exportkorrektur unverändert.
- Vollständige P1-/P2-Paket-Renderprüfung bei 25/30/50/60 FPS erfolgreich
  (`build/p2-shutter-render-rgb.log`). Der erste neue Export-Oracle-Vergleich
  überschritt mit zusätzlich subsampelter YUV-Referenz die Toleranz (6,27/255).
  P2-Referenz und Ergebnis nun beide verlustlos RGB; der native RGBA-Oracle
  bestand bereits. Die bisherigen YUV-/P1-Exportfälle bleiben erhalten.
- Valgrind: 0 Fehler, 0 Bytes verbleibend, 2112933 Allokationen/Freigaben,
  31,027 s CPU. Address-/UndefinedBehavior-/LeakSanitizer ohne Meldung,
  3,557 s CPU (`build/p2-shutter-valgrind.log`, `build/p2-shutter-asan.log`).
- Visuelle Artefakte: `build/p2-visual/early-comparison.png`,
  `early-review.html`, `early-tracking.csv`, Einzelbilder für alle 19 Frames,
  vollständige Videos 0/60/100 %. CPU-/RSS-Nachprüfung und neue AppImage-CI
  sind im Abschluss unten dokumentiert.

## Nachmessung des kurvengebundenen Shutters

Implementierung `83ffcb6`, Ryzen 9 7950X. Referenzfall: 75 Frames/25 FPS,
Zoom 8, Wechsel 50 %, Blur 0/60/100 %. Aktuelle Detailkarte mit weißem Marker,
FFV1/BGRA-Decodierung und MLT-null-Consumer (`real_time=-1`, RGBA, Video an,
Audio aus). Ohne GPU/GUI/VSync; ein Lauf pro Kombination, kein interaktiver
Langzeit-FPS-Nachweis. Die frühere Farbkarte hat andere Decode-Eigenschaften;
absolute Zahlen beider Fassungen deshalb nicht als reiner A/B-Codebenchmark lesen.

| Auflösung | Blur | Wandzeit (s) | CPU (s) | Prozess-RSS (MiB) |
|---|---:|---:|---:|---:|
| 960×540 | 0 % | 0.966 | 0.92 | 95.4 |
| 960×540 | 60 % | 1.216 | 5.64 | 94.4 |
| 960×540 | 100 % | 1.466 | 7.52 | 94.0 |
| 1920×1080 | 0 % | 2.969 | 3.69 | 131.2 |
| 1920×1080 | 60 % | 3.520 | 21.22 | 130.8 |
| 1920×1080 | 100 % | 4.420 | 28.38 | 130.4 |
| 3840×2160 | 0 % | 10.481 | 13.44 | 220.0 |
| 3840×2160 | 60 % | 12.234 | 82.37 | 190.4 |
| 3840×2160 | 100 % | 15.938 | 111.69 | 221.7 |

Mit Blur 60 % etwa Faktor 5,8–6,1 CPU-Arbeit gegenüber Blur 0; Wandzeit +17–26 %.
Bei 100 % etwa Faktor 7,7–8,3 CPU-Arbeit und ungefähr +50 % Wandzeit. Die begrenzte
Samplezahl und MLT-Slices halten die Kosten kontrolliert, 4K ist hier weiterhin
nicht echtzeitfähig. Für Vorschau mit hohem Blur ist reduzierte Auflösung sinnvoll.
RSS ist der ganze Decoder-/MLT-Prozess einschließlich Framequeues/Pools; hier
maximal etwa 222 MiB. Der eigene zusätzliche Vollbild-Ausgabepuffer bleibt wie
P1 (7,91 MiB 1080p / 31,64 MiB 4K). Der feste Frame-Snapshot für Samplepositionen
und Gewichte belegt 400 Bytes; kein Bildcache oder Blur-Zwischenbild.

Die vollständige zusätzliche Decode-Matrix (25/30/50/60 FPS, 540p/1080p/4K,
Zoom 8, eine Sekunde, Blur 0/60 %) und acht kurze HD-/4K-FFV1/BGRA-Exporte sind
erfolgreich. Logs: `build/p2-shutter-benchmark.log`,
`build/p2-shutter-reference-benchmark.log`,
`build/p2-preview-benchmark/results.json`,
`build/p2-revision-reference-benchmark/results.json`.
Die vorherigen Messdateien wurden unter `build/p2-pre-shutter-*-benchmark/`
aufbewahrt. AppImage-CI und finale Downloadlinks stehen im Abschluss unten.

## Erfolgreicher Abschluss der Shutter-Korrektur

Vollständiger [Actions-Lauf 40102309926](https://github.com/NanoTank/shotcut/actions/runs/40102309926)
erfolgreich, getesteter Implementierungsstand
`83ffcb63bddc3d669d8fb4a1884ff15a0f2149b3`. Der anschließende STATUS-Commit
ändert nur die Dokumentation, keine Implementierungs-/Build-/Testquellen.

- SDK-Build und alle fünf nativen CTests, Packaging und Extraktion erfolgreich.
- Gepackte P1-/P2-Video-/Audio-Exportmatrix bei 25/30/50/60 FPS erfolgreich.
- Tatsächlicher Qt-Anwendungs-/JobQueue-Test inklusive normaler und niedriger
  Priorität, Undo/Redo und Projekt-Roundtrip erfolgreich. Exportkorrektur erhalten.
- Visueller Test im neu gebauten Paket erfolgreich: für alle 19 frühen Frames
  jeweils Blur 0/60/100 %, Kernposition monoton und innerhalb der geforderten
  Zwei-Pixel-Grenze zu P1. Alle 57 Einzelbilder plus CSV/HTML und Videos gesichert.
- Zusätzlicher GitHub-Linux-Build und Codeformatcheck erfolgreich.
- [Getestete AppImage mit SHA-256-Datei und Buildmanifest](https://github.com/NanoTank/shotcut/actions/runs/40102309926/artifacts/12563701458)
  (GitHub-Anmeldung, rund 249 MB ZIP, verfügbar bis 23.11.2026).
- [Frameweiser Frühphasenvergleich, CSV, HTML, Videos und Auftragsdiagnosen](https://github.com/NanoTank/shotcut/actions/runs/40102309926/artifacts/12563786231)
  (rund 17 MB ZIP; `build/p2-visual/early-review.html` nach Extraktion öffnen).

PR bleibt [#3](https://github.com/NanoTank/shotcut/pull/3), Branch
`feature/speedzoom-p2`, nicht gemergt. Kein Crossfade/Release. Produktive
Installation/Einstellungen und main/master unverändert. Alle eigenen Commits
verwenden NanoTank als Autor und Committer mit der festgelegten Noreply-Adresse.
Die Bildfolgenprüfung hier ersetzt keine interaktive Kubuntu-Abnahme mit eigenen
Clips; die gezielte frühe Geometrieregression ist jetzt jedoch messbar abgesichert.

Historischer Stand der vorherigen P2-Korrektur folgt.

# SpeedZoom P2 – korrigierte Bewegungsdefinition und Exportpriorität

Stand: 24.10.2026, weiterhin `feature/speedzoom-p2` / PR #3, Basis `f67db69`.
Die manuelle Abnahme hat das bisherige ±20-%-Konzept ausdrücklich aufgehoben.
Die älteren P2-Berichte darunter beschreiben den vorherigen Stand.

- Blur begleitet jetzt die gesamte Zoombewegung und folgt der quadratischen
  Zoomgeschwindigkeit in Sekunden. Asymmetrische Peak-Geschwindigkeiten werden
  zum identischen Maximalwert am Schnitt angeglichen; kein Intensitätssprung.
- Größerer logarithmischer Shutter-Span, adaptive 4–24 bilineare Samples.
  Zoom 1 und Anfang/Ende bleiben scharf; Blur 0 bleibt bytegenau P1. Kein Crossfade.
- Referenz 3 s / Zoom 8 / Wechsel 50 % mit Blur 0/60/100 % neu erzeugt und die
  Bildfolgen visuell gegen das bisherige Modul verglichen. Frühe deutliche Spuren
  bei 60 %, stärkere bei 100 %. Harte Wechsel großer Farbflächen und Zentrum
  bleiben sichtbar; diskrete Echos bei langen Spuren möglich.
  Neu: `build/p2-visual/`, bisheriger Algorithmus: `build/p2-window-visual/`.
- Linux-Jobpriorität ohne Host-nice: getpriority/setpriority im QProcess-Kind
  vor exec; Renderer erhält weiterhin die gebündelte Bibliotheksumgebung.
- Fehler tatsächlich reproduziert: Host-`/usr/bin/nice` mit AppImage-LD_LIBRARY_PATH
  scheitert an `LIBSYSTEMD_254` (`build/p2-nice-reproduction.log`).
- Echter Qt-Auftragstest über JobQueue/EncodeJob erfolgreich: Normal nice=0,
  Niedrig nice=3, reale Exit-Codes 0, vollständig erzeugte Dateien, dekodierte
  Video-Frameprüfsummen und PCM-Audio-SHA256 identisch. Kein bloßer melt-Aufruf.
  Log: `build/p2-revision-application.log`, Appdaten `application-test-pvbozp8j`.
- CTest 5/5 erfolgreich (2,04 s), einschließlich monotoner vollständiger Phasen,
  Zeitdauer/FPS, asymmetrischen Peaks, P1-Referenz und radialem Alpha-Oracle.
- Valgrind: 0 Fehler, 0 Bytes verbleibend, 2108693 Allokationen/Freigaben,
  31,617 s CPU-Zeit (`build/p2-revision-valgrind.log`). Drei Sanitizer ohne
  Meldung, 3,478 s CPU-Zeit (`build/p2-revision-asan.log`).
- Ein erster Zeittest hatte einen zu strengen Float-Gleichheitsvergleich;
  durch numerische Toleranz ersetzt, danach erfolgreich. Erster Paket-Renderlauf
  stockte in einem unveränderten Blur-0-Fall (45-s-Timeout). Wiederholung ohne
  parallelen Anwendungstest besteht: komplette P1-/P2-Exportmatrix bei allen
  vier FPS einschließlich Audio (`build/p2-revision-render-retry.log`).
- Vollständiger AppImage-/Auftragstest für Implementierung `458f95d` erfolgreich;
  Codeformatcheck und zusätzlicher Linux-Build ebenfalls erfolgreich. Frühere Performancewerte unten gelten für den
  schwächeren Fenster-Blur.

## Leistung der korrigierten Fassung

Ryzen 9 7950X, identischer Referenzfall: 75 Frames bei 25 FPS (3 Sekunden),
Zoom 8, Wechsel 50 %. FFV1-Testkarten, Decodierung + Skalierung + Transition,
MLT-null-Consumer `real_time=-1`, RGBA, Video an, Audio aus. Ohne GPU-Upload,
Qt-Display oder VSync. Je ein Prozess pro Messung, ungebremste Verarbeitung,
keine Behauptung einer interaktiv gemessenen GUI-Framerate.

| Auflösung | Blur | Wandzeit (s) | CPU-Zeit (s) | Prozess-RSS (MiB) |
|---|---:|---:|---:|---:|
| 960×540 | 0 % | 0.915 | 0.87 | 90.1 |
| 960×540 | 60 % | 0.965 | 4.60 | 88.1 |
| 960×540 | 100 % | 1.216 | 6.07 | 87.7 |
| 1920×1080 | 0 % | 2.969 | 3.63 | 125.3 |
| 1920×1080 | 60 % | 2.968 | 17.61 | 124.4 |
| 1920×1080 | 100 % | 3.720 | 23.38 | 125.7 |
| 3840×2160 | 0 % | 10.631 | 13.67 | 185.3 |
| 3840×2160 | 60 % | 10.230 | 68.64 | 218.1 |
| 3840×2160 | 100 % | 13.285 | 92.36 | 249.5 |

Bei 60 % bleibt die Wandzeit dank Slice-Parallelisierung ungefähr bei P1; die
CPU-Arbeit steigt etwa auf Faktor 4,9–5,3. Bei 100 % steigt sie auf etwa 6,4–7,0,
die Wandzeit ungefähr um ein Viertel bis ein Drittel. Der stärkere Blur über
sämtliche Bewegungsframes kostet bewusst mehr als der vorige kurze Fensterblur.
540p bietet auf diesem Rechner Reserve, 1080p/60-%-Blur ist bereits knapp, 100 %
und 4K überschreiten das Echtzeitbudget. Reduzierte Vorschauauflösung ist dafür
sinnvoll; produktive Einstellungen wurden nicht geändert.

RSS enthält den gesamten Decoder-/MLT-Prozess einschließlich asynchroner
Framequeues und Pool-Caches; beim langsameren 4K-Fall werden mehr Frames zugleich
gehalten (hier bis etwa 250 MiB). Der eigene Kernel hat weiterhin nur einen
RGBA-Ausgabepuffer (7,91 MiB 1080p / 31,64 MiB 4K), keine weiteren Vollbilder
für Blur. Kein Leak im nativen Valgrind-/Sanitizer-Nachweis.

Zusätzlich gesamte Decode-Benchmarkmatrix bei 25/30/50/60 FPS, 540p/1080p/4K,
Zoom 8 mit einer Sekunde Transition und Blur 0/60 % erfolgreich. Kürzere Dauer
bedeutet dabei stärkere Geschwindigkeit als im Dreisekundenfall. Acht zusätzliche
fünf-Frame-FFV1/BGRA-Exporte in 1080p/4K bei allen vier FPS erfolgreich dekodiert.
Ergebnisse: `build/p2-revision-benchmark.log`,
`build/p2-preview-benchmark/results.json`,
`build/p2-revision-reference-benchmark/results.json` und `.log`.
Referenzmessungen verwenden die XMLs aus `visual.py`, angepasst auf die jeweilige
Auflösung, und `/usr/bin/time` für CPU/RSS. Mittelwerte/Varianz und langes
interaktives Playback wurden nicht behauptet.

## Abschluss der P2-Korrektur

[Actions 40097221086](https://github.com/NanoTank/shotcut/actions/runs/40097221086)
ist vollständig erfolgreich, getestete Implementierung
`458f95dd3e8a6acc1c96fdb3d923c5e1693d9e49`. Der nachfolgende STATUS-Commit
ändert ausschließlich Dokumentation. SDK-Build/CTest, Packaging, Extraktion,
P1-/P2-Renderprüfungen, echter Qt-Anwendungstest und Erzeugung der 3-Sekunden-/8×-
Vergleichsvideos sind bestanden. Der Anwendungstest enthält jetzt zwingend
normale und niedrig priorisierte EncodeJobs in der echten JobQueue: OS-Priorität,
Exit-Code und identische dekodierte Video-/PCM-Prüfsummen sind geprüft.
Ein direkter melt-Erfolg allein zählt dafür ausdrücklich nicht als Nachweis.

- [Aktuelle getestete AppImage, SHA-256-Datei und Manifest](https://github.com/NanoTank/shotcut/actions/runs/40097221086/artifacts/12561304257)
  (GitHub-Anmeldung, rund 249 MB ZIP, verfügbar bis 23.11.2026).
- [3-Sekunden-/8×-Vergleichsvideos, Storyboard und Auftragsdiagnosen](https://github.com/NanoTank/shotcut/actions/runs/40097221086/artifacts/12561533067).
- PR bleibt [#3](https://github.com/NanoTank/shotcut/pull/3) auf
  `feature/speedzoom-p2`, nicht gemergt. Kein Release/Crossfade.
- Alle eigenen Commits ausschließlich NanoTank als Autor und Committer mit der
  festgelegten Noreply-Adresse. `main`/`master` und produktive Installation/
  Einstellungen wurden bei dieser Korrektur nicht verändert.

Historische P2-Dokumentation folgt.

# NanoTank Shotcut – SpeedZoom P2

Stand: 24.10.2026. Branch `feature/speedzoom-p2`, Basis `main` nach Merge von
PR #2 (`f67db69`). Checkout `~/Projekte/ShotcutNanoTank`. P1 wurde laut
Kubuntu-Abnahme von NanoTank erfolgreich getestet. Kein eigener Merge/Release.

## Implementiert

- Nativer räumlicher radialer Motion Blur, 0–100 %, Standard 60 %, direkt im
  bestehenden Videoübergang. Keine zusätzlichen Filter, Spuren oder Fenster.
- Weiches Raised-Cosine-Fenster ungefähr ±20 % der gesamten Übergangsdauer um
  den bestehenden diskreten Wechselindex. Endframes immer scharf; <=2 Frames
  ohne Blur/Zoompeak. Zoomfaktor 1 hat keine Zoombewegung und bleibt scharf.
- Acht bilineare Shutter-Samples direkt aus dem Quellbild, Alpha-gewichtete
  Akkumulation, radiale Zoombewegung nach außen für A und nach innen für B (Spuren an
  den vorherigen Positionen). Keine
  Randauffüllung oder Quellpixeländerung. Nur ein Vollbild-Ausgabepuffer.
- Blur 0 % durchläuft den unveränderten P1-Resampler. Pro Frame eingefrorene
  Parameter sichern unabhängige Seeks und verzögerte Bildanforderungen.
- Motion-Blur-Regler unter den bestehenden SpeedZoom-Parametern; reservierter
  Panelplatz erhält Geometrie und Scrollposition der Übergangsliste.
- Speicherung/Undo/Redo über die vorhandene Transition-State-Verarbeitung;
  Videoausgabe-Backends und Audio-Transition unverändert.

## Tatsächlich ausgeführte lokale Prüfungen

- Vor Implementierung: P1-CTest 4/4 erfolgreich (1,21 s).
- Vollständiger inkrementeller Build/Installation isoliert im Checkout.
- P2-CTest zuletzt 5/5 erfolgreich (1,54 s): eingefrorene echte P1-Referenz mit
  bytegenauem Bildvergleich bei Blur 0; unabhängiger radialer Pixel-/Alpha-
  Oracle, Rand-/Einpixeltests, Zoom 1/3/6/12, Blur 0/20/60/100 %, Wechselpunkte
  25/50/75 %, kurze Übergänge, wechselnde Seeks, Parameter-Snapshots und
  unveränderte Quellbilder. Zeitkurve zusätzlich bei Wechselpunkten 0/100 %.
- Tatsächlicher Qt-Anwendungstest auf dem Host: Default 60 %, Änderung auf
  85 %, Undo/Redo, stabile Liste, Trimmen von beiden Seiten, Wiederherstellung,
  Vorschau starten/stoppen, Speichern/Öffnen und kompletter Timeline-Export:
  erfolgreich (`build/p2-application.log`).
- Gepinnte MLT-7.41-Testlaufzeit mit aktuellem Modul: gesamte P1-Exportmatrix
  und 16 zusätzliche P2-Kombinationen bei 25/30/50/60 FPS erfolgreich,
  einschließlich Richtung, Zeitfenster, scharfer Endpunkte und bytegleichem Audio
  (`build/p2-package-render.log`). Der vollständige AppImage-Nachweis steht im Abschluss unten.
- Valgrind für native Blur-Matrix: 0 Fehler, 0 Bytes verbleibend, zuletzt 2557253
  Allokationen/Freigaben, 14,703 s CPU-Zeit (`build/p2-valgrind.log`).
- AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer auf dem Host:
  zuletzt erfolgreich ohne Meldung, 1,649 s CPU-Zeit (`build/p2-asan.log`).
- Ein erster Build des erweiterten Zeittests scheiterte an einer unter `-Werror`
  gemeldeten Integer-/fabs-Konvertierung. Expliziten Cast ergänzt; danach grün.

## Optik und Performance

Reproduzierbare Testsequenzen: `python3 extensions/tests/visual.py --bundle
build/p1-runtime/usr/bin`. Die Laufzeit dort ist eine isolierte Testkopie mit
aktuellem Modul, keine produktive Installation. Bewegte Testkarte A und andere
Farbbalken B, Zoom 3, Blur 0/60/100 %. Videos und Vergleichsbild liegen unter
`build/p2-visual/`. Das Vergleichsbild wurde tatsächlich visuell inspiziert:
radiale Kantenspuren und mitlaufendes Zeitfenster sichtbar; der Wechsel zwischen
stark verschiedenen Farbflächen bleibt auch bei 100 % deutlich erkennbar.
Die Mitte hat keinen radialen Weg, große homogene Bereiche werden nicht
angeglichen. Acht Samples können bei feinen kontrastreichen Details diskrete
Spuren zeigen. Keine zusätzliche Überblendung implementiert. Künftige Optionen
wären mehr/adaptive Samples (CPU-Kosten) oder eine ausdrücklich abzustimmende
kurze Mischung beider Clips; das ist nicht Teil dieses Auftrags.

Native Benchmarkmatrix: `build/local/extensions/extension_blur_image
build/local/extensions --benchmark`. 540p/1080p/4K, 25/30/50/60 FPS, Blur
0/60/100 %, jeweils eine Sekunde Transition, Zoom 3/Wechsel 50 %. RGBA-Eingang,
kein Decoder/GPU/Audio. Ryzen 9 7950X, MLT-Slices (höchstens acht Zeilenaufträge).
Erster Lauf: Wandzeit bei Blur ungefähr P1, CPU-Arbeit etwa Faktor 3–3,4;
540p erfüllt sämtliche Framebudgets, 1080p wird bei 50/60 FPS bereits mit P1
zu langsam, 4K ist hier auch ohne Blur nicht echtzeitfähig. Prozess-RSS-Peak
über den gesamten Lauf 86984 KiB. Ein RGBA-Ausgabebuffer benötigt bei 1080p
8294400 Bytes, bei 4K 33177600 Bytes; gegenüber P1 kein weiterer Bildpuffer,
Snapshot und acht Samplekoordinaten sind klein. MLT verwendet seinen vorhandenen
Workerpool; keine zusätzlichen eigenen Threads oder globalen Bildcaches.
Für opake Videoquellen wurde zusätzlich ein schneller Weg nach einmaliger
Alpha-Prüfung ergänzt. Die finale Native-/Exportmatrix einschließlich beiden
Alpha-Pfaden, Valgrind und Sanitizern besteht erneut. Abschließende Benchmarks
mit diesem Stand und vollständige AppImage-CI folgen unten.

PR: [#3](https://github.com/NanoTank/shotcut/pull/3), zur Review, nicht gemergt.
GitHub-Codeformatcheck für den finalen Implementierungsstand erfolgreich.

## Abschließende Vorschau-Näherung und HD-/4K-Exporte

Stand der Implementierung: `211f998`. Nach der Optimierung wurden Kernel- und
Decode-Messungen nacheinander ohne andere lokale Tests wiederholt.
`python3 extensions/tests/benchmark.py --bundle build/p1-runtime/usr/bin --exports`
fordert für jede Kombination eine Sekunde Material verlustfrei ohne Framedrops
vom MLT-null-Consumer an (`real_time=-1`, RGBA, Video aktiv). Eingaben sind
komprimierte FFV1-Testkarten; Decodierung, Skalierung, Framegraph und Transition
sind enthalten, Audio/GPU-Upload/Qt-Display/VSync ausdrücklich nicht. Die
Wandzeit ist ungebremste Verarbeitungszeit, nicht ein behaupteter GUI-FPS-Wert.
CPU-Sekunden summieren die Arbeit aller Threads; sie entsprechen nicht Prozent
aller 32 logischen Kerne des Testrechners. Ein Lauf pro Kombination, kein
statistisch belastbarer Langzeitbenchmark.

| Auflösung/FPS | Wandzeit 0 % / 60 % (s) | CPU 0 % / 60 % (s) | RSS 60 % (MiB) |
|---|---:|---:|---:|
| 540p/25 | 0,364 / 0,364 | 0,33 / 0,69 | 89,8 |
| 540p/30 | 0,414 / 0,464 | 0,38 / 0,85 | 88,1 |
| 540p/50 | 0,665 / 0,615 | 0,60 / 1,38 | 88,5 |
| 540p/60 | 0,715 / 0,715 | 0,67 / 1,61 | 88,4 |
| 1080p/25 | 1,015 / 0,965 | 1,24 / 2,59 | 126,1 |
| 1080p/30 | 1,215 / 1,165 | 1,51 / 3,21 | 125,2 |
| 1080p/50 | 1,967 / 1,867 | 2,41 / 5,18 | 124,5 |
| 1080p/60 | 2,367 / 2,267 | 2,90 / 6,28 | 125,4 |
| 4K/25 | 3,469 / 3,169 | 4,57 / 9,54 | 184,0 |
| 4K/30 | 4,170 / 3,820 | 5,44 / 11,58 | 183,6 |
| 4K/50 | 6,975 / 6,374 | 9,02 / 19,64 | 184,9 |
| 4K/60 | 8,426 / 7,775 | 10,89 / 23,93 | 184,3 |

Ergebnis: CPU-Arbeit mit Defaultblur etwa Faktor 2,1–2,4, Wandzeit ungefähr P1
oder durch parallele Samples etwas kürzer. 540p hat auf diesem Rechner Reserve;
1080p/25 ist bereits grenzwertig, 1080p/30 und darüber sowie 4K sind in dieser
Messung auch mit P1 nicht echtzeitfähig. Für flüssige Vorschau ist reduzierte
Vorschauauflösung sinnvoll; keine produktive Einstellung wurde dafür verändert.
Interaktive GPU-/Audiowiedergabe kann weitere Kosten und Framedrops hinzufügen.

Reiner RGBA-Kernel zuletzt: Prozess-RSS-Peak 87616 KiB (85,6 MiB), gegenüber
86984 KiB im Erstlauf. Das ist kein zusätzlicher Blur-Bildpuffer, sondern die
RSS des ganzen Prozesses einschließlich MLT-Pools/Worker; Messwerte schwanken.
Die Decode-Prozesse oben sind jeweils separat gemessen; Quell-/Decodercaches
und Consumerbuffer sind enthalten. Kein Anstieg über wiederholte Seeks als
Leck festgestellt (Valgrind/Sanitizer-Nachweis oben).

Acht tatsächliche zusätzliche FFV1/BGRA-Exporte nach der finalen Optimierung:
1080p und 4K × 25/30/50/60 FPS, jeweils fünf Frames mit Zoom 3/Blur 60 %,
Wechsel 50 %, erfolgreich dekodiert und Framezahl geprüft. Umfangreiche Pixel-
Oracles laufen zusätzlich nativ bzw. im 160×90-Pakettest. Alle Resultate:
`build/p2-benchmark-final.jsonl`, `build/p2-preview-benchmark/results.json`,
`build/p2-preview-benchmark-final.log`; kurze Exporte im selben Build-Verzeichnis.

## Erfolgreicher P2-AppImage-Abschluss

Vollständiger [Actions-Lauf 40093892740](https://github.com/NanoTank/shotcut/actions/runs/40093892740)
vom 24.10.2026 erfolgreich. Getesteter Implementierungsstand:
`211f998bfda43f78d4a87c4951205829be0251c2`. Ein anschließender STATUS-Commit
ändert ausschließlich die Dokumentation, keine Implementierungs-/Build-/Testquellen.

- SDK-Build einschließlich aller fünf nativen CTests, Packaging und Extraktion:
  erfolgreich.
- Gepackte Laufzeit: sämtliche 25 bisherigen FFV1/PCM-Fälle und P1-Pixel-Exporte
  erfolgreich, dazu die 16 P2-Exportkombinationen bei 25/30/50/60 FPS mit
  Richtung/Fenster/Endpunkten und unverändertem Audio.
- Gepackte echte Qt-Anwendung: Blur-Parameter, Undo/Redo, stabile Übergangsliste,
  Wiederherstellung nach Trimmen von beiden Seiten, Vorschau starten/stoppen,
  Speichern/Öffnen und vollständiger Timeline-Export erfolgreich.
- Vergleichsvideos für Blur 0/60/100 % und das Storyboard wurden auch mit der
  vollständig neu gebauten AppImage erzeugt und im Diagnoseartefakt gespeichert.
- Zusätzlicher GitHub-Linux-Build und Codeformatcheck erfolgreich.
- [Getestete P2-AppImage mit SHA-256-Datei und Buildmanifest herunterladen](https://github.com/NanoTank/shotcut/actions/runs/40093892740/artifacts/12560531834)
  (GitHub-Anmeldung, rund 249 MB ZIP, verfügbar bis 23.11.2026).
- [Vergleichsvideos, Storyboard und Diagnosen](https://github.com/NanoTank/shotcut/actions/runs/40093892740/artifacts/12560049122).

Alle eigenen Commits verwenden NanoTank als Autor UND Committer mit der
festgelegten Noreply-Adresse. `main` bleibt auf `f67db69`; `master`, produktive
Installation und deren Einstellungen wurden nicht geändert. Kein Merge/Release.
Die visuelle Abnahme hier besteht aus synthetischen Bildfolgen; interaktives
Abspielen der AppImage mit realen Clips unter Kubuntu bleibt die manuelle
Abnahme. Die dokumentierte Sichtbarkeit des harten Schnitts ist keine behobene
Eigenschaft und wird ausdrücklich nicht als unsichtbarer Wechsel ausgegeben.

Historischer P1-/P0-Nachweis folgt; frühere Branch-/Merge-Angaben sind überholt.

# NanoTank Shotcut – SpeedZoom P1

Stand: 24.10.2026. Aktiver Branch `feature/speedzoom-p1`, auf Basis des gemergten
P0 in `main` (`5560c985b351887384fb35b918584606528de1ab`).
Checkout: `~/Projekte/ShotcutNanoTank`. `main`/`master` werden nicht verändert.

## P1-Implementierung und Prüfung

- Sichtbarer zentrierter bilinearer Zoom, Faktor 1–12 (Default 3), Peak exakt
  am bestehenden Wechselindex, feste quadratische Beschleunigung/Abbremsung.
- Eigener verwalteter MLT-Ausgabebuffer, alpha-gewichtete Interpolation,
  MLT-Formatkonversion, deterministische framebezogene Zeitlogik.
- Zoomregler unter der Übergangsliste; deren stabile P0-Anordnung bleibt erhalten.
- Parameter in Undo/Redo und Projektserialisierung integriert.
- Lokaler Build nach Verzeichnisumzug neu konfiguriert; alte lokale und Plain-
  Buildcaches unter `build/*-before-move` archiviert. SDK verwendet weiter `/work`
  im Container. SDK-Overlay neu erzeugt; aktive Skripte enthalten keinen alten Pfad.
- Lokaler vollständiger Build und CTest: zuletzt 4/4 erfolgreich, 1,22 s.
  Pixeltests: ganze Bilder, Faktoren 1/3/12, Wechselpunkte 0/25/50/75/100,
  kurze Übergänge und Seek-Reihenfolgen; HD/4K bei 25/30/50/60-Zeitbasen.
- Valgrind für native Pixel-/Alpha-Tests: 0 Fehler, 0 Bytes verbleibend,
  137078 Allokationen/Freigaben; zuletzt 26,91 s instrumentierte CPU-Zeit.
- Tatsächlicher Qt-Anwendungstest auf dem Host erfolgreich: Zoom 4,5,
  Undo/Redo, Geometrie der Liste, Trimmen von beiden Seiten, Wiederherstellung,
  Vorschau, Speichern/Öffnen und kompletter 75-Frame-Export.
  Log: `build/p1-application-host.log`.
- Sandbox-Anwendungstest: Timeout, nicht bestanden. Render-Suite hatte auch auf
  dem Host sporadische Timeouts des asynchronen Consumers bei sehr kurzen Clips;
  synchroner Consumer wird separat geprüft. Ein verfrühter Graph-Test vor
  Repository-Erzeugung schlug fehl; nach vollständigem Build erfolgreich.
- Einschränkungen: RGBA8, keine Echtzeitgarantie für 4K/60; <=2 Frames ohne
  separaten Peak. Neue Videoausgabe nicht verändert/untersucht. Interaktive
  Kubuntu-Abnahme und normale Desktop-/FUSE-Nutzung bleiben manuell zu prüfen.

Zusätzliche lokale Paketprüfung mit MLT 7.41 aus der gepinnten Laufzeit und
aktuellem Modul: alle 25 FFV1/PCM-Fälle erfolgreich (Audio bytegleich), außerdem
16 Muster-Exporte bei 25/30/50/60 FPS mit Faktoren 1/3/4,5/12 und Peaks 25/50/75 %.
Log: `build/p1-runtime-render.log`. Dies ist eine isolierte Modulprüfung, noch
kein Nachweis einer vollständig neu gebauten P1-AppImage. Host-MLT 7.36 zeigt
weiterhin sporadische Kurzexport-Timeouts, auch mit synchronem Consumer,
einem Decoder-Thread und direkter Logdatei; dieselben Fälle bestehen mit der
gepinnten MLT-7.41-Laufzeit. Die Ursache im Host wurde nicht abschließend geklärt.

Weitere tatsächlich ausgeführte P1-Prüfungen:

- AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer auf dem Host:
  erfolgreich, keine Meldung, 3,84 s CPU-Zeit; `build/p1-asan-host.log`.
  LeakSanitizer unter der Sandbox konnte wegen Tracing nicht arbeiten und wurde
  dort ausdrücklich nicht als bestanden gewertet.
- Abschließender Pixeltest verändert den Transition-Parameter nach `process()`,
  vor der Bildanforderung: das bereits erzeugte Bild behält seinen Snapshot.
  Beide Quellbilder werden vollständig auf unveränderte Pixel geprüft.
- Acht zusätzliche tatsächliche HD-/4K-Exporte mit MLT 7.41, je fünf Frames,
  Faktor 12, Wechsel 50 %, bei 25/30/50/60 FPS: erfolgreich. Zusätzlich je ein
  Identitätsexport gleicher Auflösung. FFV1/BGRA, dekodierte Bildstichproben
  gegen zentriert transformierte RGB-Referenz; maximal 1,31/255 Kanalabweichung.
  Fünf Frames: 1080p 0,31–0,36 s, 4K 0,97–1,02 s. Kurze synthetische Messung,
  keine Echtzeitgarantie und kein Langzeittest. Resultate:
  `build/p1-highres/results.json`, `build/p1-highres-rgb.log`.
- Ein erster HD-Vergleich gegen eine niedrig aufgelöste YUV-Referenz überschritt
  die Toleranz (8,47/255). Dieser Vergleich enthielt zusätzliche Skalierungs-/
  Farbumwandlungen und wurde durch Referenzen gleicher Auflösung mit verlustlosem
  RGB ersetzt. Der fehlgeschlagene Erstversuch ist `build/p1-highres.log`.
- Codeformatprüfung und zusätzlicher GitHub-Linux-Build für `daaddf3` erfolgreich.

## Erfolgreicher P1-AppImage-Nachweis

PR: [#2](https://github.com/NanoTank/shotcut/pull/2), zur Review, nicht gemergt.
Vollständiger erfolgreicher [Actions-Lauf 40090571575](https://github.com/NanoTank/shotcut/actions/runs/40090571575)
vom 24.10.2026, getesteter Implementierungsstand
`daaddf3ded376c06a1bc149d04f391abdd907e0e`. Ein nachfolgender STATUS-Commit
ändert ausschließlich diese Dokumentation und keine Build-/Testquellen.

- SDK-Build einschließlich CTest, Packaging und Extraktion: erfolgreich.
- Gepackte Laufzeit: 25 FFV1/PCM-Fälle einschließlich 1/2/3-Frame-Übergängen,
  framegenauer Clipwechsel und bytegleiches Audio gegenüber Luma/Mix erfolgreich.
- Musterexporte mit Zoom 1/3/4,5/12, Peaks 25/50/75 % und 25/30/50/60 FPS:
  erfolgreich. Jede exportierte Animation wird gegen den Pixel-Oracle geprüft.
- Gepackte Qt-Anwendung: Zoomregler, stabile Listenanordnung, Undo/Redo,
  Trimmen/Entfernen/Wiederherstellen von beiden Seiten, Speichern/Öffnen,
  Vorschau starten/stoppen und vollständiger 75-Frame-Export erfolgreich.
- Getestete AppImage, SHA-256-Datei und Buildmanifest hochgeladen (rund 249 MB
  als Artefakt-ZIP), Aufbewahrung bis 23.11.2026, kein Release.
- [Getestete AppImage herunterladen](https://github.com/NanoTank/shotcut/actions/runs/40090571575/artifacts/12558858990)
  (GitHub-Anmeldung erforderlich).
- [Diagnoseartefakt](https://github.com/NanoTank/shotcut/actions/runs/40090571575/artifacts/12558604900).
- Zusätzlicher Linux-Build und korrigierter Codeformatcheck ebenfalls erfolgreich.
  Der erste Formatcheck hatte einen Zeilenumbruchfehler gemeldet.

Alle eigenen Commits verwenden NanoTank als Autor und Committer mit
`2279938+NanoTank@users.noreply.github.com`. `main` bleibt auf `5560c98`;
keine produktive Installation oder deren Einstellungen verändert, kein Merge,
kein Release. Die neue Videoausgabe wurde nicht geändert. Die interaktive
Kubuntu-Abnahme (Desktop/FUSE, reale Bedienung, eigene Clips) bleibt manuell.

Historischer P0-Nachweis folgt; dort genannte offene Merge-/Pfadangaben sind veraltet.

# NanoTank Shotcut – Entwicklungsstand

Stand: 24.10.2026. Aktive Entwicklung ausschließlich in **NanoTank/shotcut**,
Branch **feature/speedzoom**, auf Basis von `main` bei
`34dde4fce394652c00d8f7af9ac2ce37dab1ed92` (22.10.2026).
`master` und `main` wurden nicht verändert. Kein automatischer Merge.
Review: [Pull Request #1](https://github.com/NanoTank/shotcut/pull/1).
Die [AppImage-Actions](https://github.com/NanoTank/shotcut/actions/workflows/nanotank-linux.yml)
sind im Fork aktiviert. Der vollständige PR-Lauf vom 24.10.2026 ist erfolgreich;
Testnachweis und Download stehen im Abschlussabschnitt unten.

## Verbindliche Repository-Zuordnung

Alle zukünftigen Eigenentwicklungen einschließlich nativer MLT-Dienste liegen
in diesem Fork. Ihre aktive Quelle ist `extensions/`. `NanoTank/ShotcutPlugins`
und dessen PR #1 sind historische Übernahmequellen und werden später archiviert;
sie werden von unserem Build nicht als bewegliche Abhängigkeit verwendet.
Die organisatorische Festlegung und die Architekturentscheidung sind in
[extensions/docs/ARCHITECTURE.md](extensions/docs/ARCHITECTURE.md) dokumentiert.

Lokaler aktiver Checkout in der bestehenden Entwicklungsumgebung:
`~/Projekte/Shotcut-SpeedZoom/fork/shotcut`.
Der übergeordnete Checkout gehört weiterhin zum alten Repository und enthält
noch nicht veröffentlichte frühere Versuche. Neue Arbeit dort nicht fortsetzen
und diese Versuche nicht ungeprüft übernehmen.

## Implementiert: P0

- Nativer MLT-Videoübergang `speedzoom_transition` im gemeinsamen Modul
  `libmltnanotank.so`, mit Zugriff auf beide Videostreams und Wechselpunkt.
- Auswahl in Shotcuts normalen Übergangseigenschaften; Wechsel zurück zu
  Dissolve, Cut und Wipes; Audio-Transition bleibt erhalten.
- Undo/Redo für Dienst-/Parameterwechsel und framebezogene Daueränderungen.
- Wiederherstellung eigener Übergänge nach Entfernen durch Trimmen von beiden
  Seiten, einschließlich Audio, Parametern und Live-Mix-Referenzen.
- Korrekte erneute Serialisierung des wiederhergestellten Mix-Tractors.
- Isolierter lokaler Build und eigener AppImage-Build für den **aktuellen Fork**.
- Gepinnter SDK-Container, offizielle portable Abhängigkeitsbasis, exakter
  MLT-Headerquellstand, AppImage-Packwerkzeuge und Buildmanifest.
- GitHub-Actions-Workflow für getestete Review-Artefakte; kein automatisches
  Release, Upstream-Update oder Merge.

**P0 ist ein harter A/B-Schnitt, noch kein sichtbarer Zoom.** P1 (Zoom 1–12,
Zoommaximum/Clipwechsel, deterministische Kurve ohne Blur) und P2 (Blur, Kurven,
Presets, Optimierungen) sind nicht implementiert. Es gibt keine wirkungslosen
Zoom-/Blur-Regler im P0-Panel.

## Tatsächlich ausgeführte Prüfungen

- Vollständiger lokaler Fork-Build mit Host-Qt 6.10.2 und MLT 7.36.1.
  Fehlende Entwicklungspakete ausschließlich im Projekt entpackt.
- Vollständiger SDK-Build mit Qt 6.10.3 und MLT 7.41.0 im offiziellen
  Shotcut-Container mit festem OCI-Digest.
- Vollständiger zusätzlicher Linux-Build mit `SHOTCUT_OWN_EXTENSIONS=OFF`
  einschließlich erfolgreicher Versionsabfrage; die Eigen-UI ist dann ausgeblendet.
- CTest in beiden Builds: Zeitlogik, native Instanziierung/Frame-Auswahl und
  echter Playlist-/Mix-Tractor-Graph erfolgreich. Assertions bleiben auch
  unter RelWithDebInfo aktiv.
- Graph-Test: 50 wiederholte Dienstewechsel, Audio-Objektidentität, zufällige
  Seeks mit Bildanforderung, XML-Klon und Erhalt geänderter In-/Out-Grenzen.
- Lokale reale FFV1/PCM-Renders mit Rot-/Blauclips und 440-/880-Hz-Tönen:
  25 Kombinationen aus 1/2/3/24/25 Frames und fünf Wechselpunkten erfolgreich.
  Audio der 25-Frame-Fälle bytegleich zum normalen Luma-/Mix-Baseline-Export.
- Zusätzlicher Export eines durch den C++-Helfer ausgetauschten echten Mixes:
  Audio ebenfalls bytegleich.
- Isolierter nativer Transition-Test unter Valgrind: **0 Fehler, 0 verbleibende
  Allokationen**. Kein solcher Nachweis für sämtliche geladenen Fremdmodule.
- Tatsächlicher Qt-Anwendungstest lokal und aus der extrahierten eigenen
  AppImage: Überlappung erzeugen, normales Eigenschaften-Widget auswählen,
  Wechselpunkt, Undo/Redo, Größenänderung, Entfernen/Undo von beiden Seiten,
  eingebettete Vorschau starten/stoppen, speichern und erneut öffnen: erfolgreich.
- Danach tatsächlicher Export des gespeicherten vollständigen Shotcut-Projekts:
  75 Frames, Wechsel auf Frame 30, alle dekodierten Farben geprüft: erfolgreich.
- Eigene AppImage **erzeugt** (etwa 239 MiB); Test ohne FUSE nach Extraktion.
  Dieselben 25 Renderfälle mit dem gepackten MLT-/FFmpeg-Modul erfolgreich.

Der Anwendungstest benötigt eine nicht restriktive Host-Umgebung: Unter der
Sandbox blockierte die Audio-Anbindung beim Projektwechsel. Tests wurden dort
nicht als bestanden gewertet und auf dem Host mit isolierten Daten wiederholt.
Ein frischer Erfolg-Marker ist Pflicht; der Upstream-Watchdog kann einen
Kindprozess-Fehler beim Prozess-Exit verdecken.

Die AppImage wurde aus ihren entpackten Inhalten getestet. Ein normaler
FUSE-/Desktopstart sowie physische Mausbedienung mit eigenen Testclips wurden
noch nicht interaktiv abgenommen. GitHub Actions sind vorbereitet; deren
entferntes Ergebnis ist getrennt vom lokalen Erfolg zu beurteilen.

## Artefakte und Wiederaufnahme

- Build-/Testbefehle: [extensions/README.md](extensions/README.md).
- AppImage und Prüfsumme: `out/`, nicht versioniert.
- Manifest: `out/nanotank-build.json`; benennt Commit, Dirty-Status,
  SDK-/Assethashes und originale Quellenliste der Laufzeit.
- Lokale Logs: `build/local/`, `build/sdk-build.log`,
  `build/package-render-test.log`, `build/package-application-test.log`.
- Anwendungstestprojekte/-logs: `appdata/application-test-*/`.
- Quellen-/Buildentscheidungen: `extensions/docs/ARCHITECTURE.md`.
- Übernahmeprüfung: `extensions/docs/PR1-REVIEW.md`.

## Nächste Schritte

1. PR prüfen und die AppImage unter Kubuntu interaktiv mit zwei Testclips
   abnehmen. Keine produktiven Projekte für erste Versuche verwenden.
2. Actions-Build nach PR-Eröffnung verfolgen; erst bestandene Review-Artefakte
   explizit für eine Release-Veröffentlichung freigeben.
3. P1 im selben Fork/Build ergänzen: eigene Bildbuffer, bilinearer Zoom um die
   Bildmitte, 1–12, Wechsel im Peak-Frame, feste Kurve ohne Blur.
4. Pixel-/Alpha-/Speichertests für P1 erweitern, danach 1080p/4K und
   25/30/50/60 FPS einschließlich sehr kurzer Übergänge prüfen.
5. Erst anschließend P2 und Leistungsoptimierungen.

MLT und FFmpeg werden für diese AppImage nicht aus Quellen neu kompiliert,
sondern als festgelegte offizielle Binärbasis wiederverwendet. Deren Quellstände
sind identifiziert; die offiziellen vollständigen Buildskripte bleiben erhalten.
Die produktive Shotcut-AppImage und deren Konfiguration wurden nicht verändert.

## Nachprüfung: Identität und CI-FFmpeg

Die ersten beiden eigenen Commits wurden einschließlich ihrer Nachfolger
inhaltsgleich neu geschrieben: Autor und Committer sind ausschließlich
`NanoTank <2279938+NanoTank@users.noreply.github.com>`. Die Quellbäume blieben
identisch; `main` und `master` bleiben unverändert. Alte lokale Klone dürfen die
frühere Historie nicht erneut veröffentlichen. Alte GitHub-Commitansichten,
PR-Verweise und Actions-Logs können separat fortbestehen; ein Force-Push löscht
solche Daten nicht zuverlässig. Eine vollständige Entfernung kann eine Anfrage
an GitHub Support erfordern.

Der AppImage-Test verwendet jetzt ausdrücklich den FFmpeg-Launcher aus der
per Hash fixierten portablen Laufzeit, sowohl für die synthetischen Clips als
auch für die Exportprüfung. Kein Host-FFmpeg und keine zusätzliche Paketquelle
sind im Pakettest erforderlich. Actions protokolliert FFmpeg-Version sowie
Render-/Anwendungstests und lädt diese auch bei Fehlern als Diagnose hoch.
Der entfernte Erfolg ist im Abschlussabschnitt unten nachgewiesen.

Der erste korrigierte Actions-Lauf baute und entpackte die AppImage erfolgreich,
zeigte danach aber die fehlende Host-Bibliothek `libva.so.2`. Der Ubuntu-24.04-
Runner erhält deshalb ausdrücklich `libva2`, `libva-drm2` und `libva-x11-2` aus
seinem Distributionsarchiv; die aufgelösten Paketversionen werden protokolliert.
Diese Host-Pakete sind nicht per Versionsnummer fixiert; FFmpeg und seine
gebündelten Bibliotheken bleiben über den Runtime-Hash festgelegt.

Der Folgelauf bestand alle 25 Video-/Audio-Renderfälle mit dem gebündelten
FFmpeg. Der Qt-Start zeigte zusätzlich die fehlende Host-Bibliothek
`libOpenGL.so.0`; `libopengl0` ist nun ebenfalls explizite Runner-Abhängigkeit.

Die Prüfung der gepackten Qt-Anwendung zeigte außerdem den Bedarf an EGL.
Die expliziten Grafik-Loader-Pakete im Runner umfassen jetzt `libopengl0`,
`libegl1`, `libgl1` und `libglx0`; ihr Bedarf wurde am gepackten Binary geprüft.

## Abschluss der Nachprüfung: 24.10.2026

**Erfolgreicher vollständiger PR-AppImage-Lauf:**
[Actions 40084727495](https://github.com/NanoTank/shotcut/actions/runs/40084727495),
Feature-Quellstand `15c762128e65cf8a78c044a7773073480733a68d`.
Der anschließende Dokumentationscommit ändert keine Build-/Testquellen.

- SDK-Build, Packaging und Extraktion: erfolgreich.
- Gebündeltes FFmpeg `n9.0.2-12-gc867e13549`: gestartet und protokolliert.
- Alle 25 FFV1/PCM-Renderfälle: erfolgreich; framegenauer A/B-Wechsel und
  Audio bytegleich zum normalen Luma-/Mix-Übergang.
- Tatsächlicher Qt-Anwendungstest: Eigenschaften, Trimmen/Entfernen von beiden
  Seiten, Undo/Redo, Speichern/Öffnen, Vorschau und kompletter Timeline-Export
  erfolgreich. Frischer Erfolgsmarker und exportierte Frames wurden geprüft.
- AppImage, SHA-256-Datei und Buildmanifest wurden als getestetes Review-Artefakt
  hochgeladen, rund 249 MB als Download. Aufbewahrung: 30 Tage, kein Release.

[AppImage-Artefakt herunterladen](https://github.com/NanoTank/shotcut/actions/runs/40084727495/artifacts/12556623386)
(GitHub-Anmeldung erforderlich).
[Diagnoseartefakt](https://github.com/NanoTank/shotcut/actions/runs/40084727495/artifacts/12556508963).

Alle eigenen Commits im PR tragen Autor **und** Committer `NanoTank` mit der
festgelegten Noreply-Adresse; dies wurde über die GitHub-API geprüft. `main`
und `master` bleiben bei `34dde4fce394652c00d8f7af9ac2ce37dab1ed92`.
Alte GitHub-Verweise und Logs wurden nicht gelöscht; deren mögliche Entfernung
bleibt eine separate Datenschutz-Nacharbeit. Keine Änderung im historischen
Repository, kein PR-Merge, kein P1-Beginn, keine produktive Installation verändert.

Offen bleibt die interaktive Kubuntu-Abnahme (normaler AppImage-/Desktopstart
und Mausbedienung mit eigenen Testclips). Dafür isolierte Testdaten verwenden;
die automatischen Pakettests verwenden die extrahierte AppImage ohne FUSE.

## Separate UI-Korrektur: SpeedZoom-Parameterbereich

`speedZoomPanel` liegt im normalen Parameter-Grid unter der Übergangsliste.
Sein Platz bleibt bei Builds mit Eigen-Erweiterungen auch ausgeblendet
reserviert: Das verhindert Größenänderungen des Listenfensters und damit
Scrollsprünge beim Umschalten. SpeedZoom blendet sein Panel nur für den eigenen
Typ ein; Wipe-/Cut-Parameter bleiben wie bisher passend aktiviert/deaktiviert.
Transition-Dienste und Undo-Kommandos wurden nicht geändert.

Separat lokal geprüft: inkrementeller Build und tatsächlicher Qt-Anwendungstest
mit isolierten Daten. Der erweiterte Test klickt sechsmal zwischen SpeedZoom und
Dissolve/Cut/Wipe, prüft die unveränderte Geometrie von Überschrift und Liste,
die Scrollposition beim Klick, die gewünschte Auswahl, Parameterzustände und
wiederholtes Undo/Redo. Das Panel liegt nachweislich unterhalb der Liste.
Auch der komplette bisherige Anwendungstest einschließlich Trimmen von beiden
Seiten, Vorschau, Speichern/Öffnen und 75-Frame-Export besteht weiterhin.
Log: `appdata/application-test-l2jb9uop/shotcut-log.txt` (nicht versioniert).
Dieser Nachweis gilt für den lokalen Build; die zuvor verlinkte CI-AppImage
enthält diese spätere UI-Korrektur noch nicht. P1 ist weiterhin nicht begonnen.
