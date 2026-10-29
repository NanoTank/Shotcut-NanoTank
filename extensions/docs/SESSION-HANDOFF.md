# Freigegebene Fortsetzung: 42bbf32 + Cherry-pick; main-only AppImage

Copyright (C) 2026 NanoTank. Stand: 29.10.2026.

ff44ee4 lokal auf feature/ci-backup-ff44ee4 gesichert, als 0c1afaa auf dem
unveränderten Remote-Stand42bbf32 übernommen. Keine veröffentlichte Historie
umgeschrieben; zusätzlicher Commit begrenzt den AppImage-Workflow auf manuelle
Auslösung und main-Jobbedingung. Keine automatischen vollständigen PR-Bauten mehr.
Restliche Jobstruktur einschließlich7/3Tage-Aufbewahrung identisch. Nach normalem
Push die verbleibenden automatischen Linux-/Formatprüfungen gesondert auswerten.
Keine Freigabe für Merge nach main, Rebase, Force-Push, Release oder Branchlöschen.
[Prüfbelege und aktueller Ablauf](CI-REPAIR-PR4.md).

---

# PR #4: CI-Reparatur (29.10.2026)

Copyright (C) 2026 NanoTank.

Neue Freigabe umfasst CI-Korrekturen, neue Commits und normalen Push auf denselben
Integrationsbranch. Kein Merge, Rebase, Squash, Release oder Branchlöschen.
8a3f83f formatiert ausschließlich drei Dateien mit clang-format14.0.6;
75e89f1 pinnt appimagetool1.9.1 und Runtime20251108 samt geprüfter Provenienz.
Frischer Download-/SDK-/Paketbau und native/GUI-/Oracle-/Paketregression bestanden;
dieser Nachtrag dokumentiert die tatsächlich ausgeführten Prüfungen.
GitHub-CI nach Push separat prüfen, bisherige 19 Commits bleiben unverändert.
[CI-Reparatur und Nachweise](CI-REPAIR-PR4.md). Produktive Installation unverändert.

---

# Commitphase: G1–G7 freigegeben, Push/Merge untersagt (29.10.2026)

Copyright (C) 2026 NanoTank.

NanoTank hat den gesamten technischen und visuellen Stand abgenommen. Aktiver Branch
feature/nanotank-integration; keine Historie umgeschrieben. G1 b67b307, G2 4643b4f,
G3 e7c009c, G4 e34e1a7, G5 7c23528, G6 f334de8; G7 ist dieser Dokucommit.
Fetch origin: main8c5c252 bleibt gemeinsamer Vorfahr; entfernter Integrationsbranch
bleibt5d523043. Keine unerwartete Remoteänderung. Lokalen main nicht als aktuelle
Basis verwenden und nicht eigenmächtig verändern. Nur passende ScrollText-Hunks im
Index getrennt; sämtliche abgenommenen Nicht-Doku-Dateien unverändert übernommen.
Nach G7 Schlussregression, neuer commitbezogener AppImage-Bau und Mergeprüfung;
abschließende IDs/Befunde in test-work/reports und im Abschlussbericht dieser Phase.
Vorbereitungsaudit:8357a827c13e40f1aa3f45efc400f517; je Gruppe eigener Staging-Diff.
Bekannte Video-/HTML-/RIFE-Grenzen unverändert; lokale Review-Fixtures nicht committen.
Keine Push-/Merge-/Releasefreigabe. Reviewpakete, Referenzen und produktive Installation
erhalten. [Konkreter Plan und Ausführungsstand](INTEGRATION-MERGE-PLAN.md).
Ältere Aussagen über noch offene visuelle Abnahme sind historisch überholt.

---

# Mergevorbereitung: aktuelle Übergabe (29.10.2026)

Copyright (C) 2026 NanoTank.

Auf feature/nanotank-integration / HEAD5d523043. Noch keine Commits, kein Staging,
Push, Merge oder Release. Sieben Commit-Gruppen mit vollständiger Partition aller
51 WIP-Pfade und gesamter PR-Dateiliste im neuen Mergeplan. Historischen Speicher-
WIP erhalten; scrolltext_e2e.py zwischen Infrastruktur und HTML-Tests hunkweise teilen.
GitHub-main ist 8c5c252, lokal gespeicherter main f67db69 ist 15 Commits dahinter.
Bestehende zwölf Branchcommits nicht umschreiben oder erneut committen.
Abschließende neue native/Paket-/Speicher-/GUI-/8×-RIFE-Regression bestanden;
Gesamtreport ae6a8a8d6ccf4c1abf62adfc3d06d55c, HTML-Nachlauf4ed78da5a937424d8c8991cc210ca39f.
Keine Produktquellen geändert. Alte HD-/4K-Master unverändert; Reviewdaten behalten.
Lokale artefaktabhängige QA-Treiber sind nicht alle voraussetzungsfreie CI-Tests.
Bekannte Grenzen und manuelle Sicht-/Hörabnahme bleiben wie im Integrationsbericht.
Vor echten Git-Aktionen Freigabeumfang und Remote-/Arbeitszustand erneut prüfen.
[Konkreter Commit- und Merge-Plan](INTEGRATION-MERGE-PLAN.md).
Vorherige Übergaben bleiben unverändert als Historie erhalten.

---

# Gemeinsame Integrationsabnahme: aktuelle Übergabe (29.10.2026)

Copyright (C) 2026 NanoTank.

Branch `feature/nanotank-integration`, HEAD `5d523043`, kein Commit. Technische QA bestanden.
Empfohlenes Paket: out/integration-acceptance/Shotcut-NanoTank-5d523043-wip-73c80aeb-x86_64.AppImage.
SHA-256: `50950758dee7c3212482e43f8594119e28a2ad6c164d268bfa2da82281f93b76`.
Alle Produktquellen/WIP einschließlich Core-Patch erhalten; nur Testhooks/Treiber und Doku.
Hauptprojekte/isolierter Launcher: test-work/integration/acceptance-uuiqt50s/.
Galerie/1080p25/30/60+4K6s-Master: acceptance-exports-414yqs47/ im selben Komponentenbaum.
Echter Reexport nach zwei GUI-Speicher-/Laderunden: reopened-export-shn10nym/, bild-/
audiosamplegleich. Worker8×, Cache, Abbruch/Neustart, Cross-Undo, deutsche GUI, native11/11,
Paket134/135→204/205, exakte Seekmatrix bei drei Bildraten und frischer Core-/Negativguardtest bestanden.
Desktop: alte Videoausgabe funktioniert, neue bleibt bekannte einfarbige Fläche.
4K qualifiziert Komposition/Export mit HD-Referenzcache, nicht native4K-RIFE-Neuberechnung.
Original-Test.mp4 fehlt mittlerweile; alter realer 800-Frame-RIFE-Cachehash bestätigt.
Erster Testfehler war fehlende Auswahl im Test; nur Test korrigiert, kein Produktbug.
Manuelle Sicht-/Hörabnahme durch NanoTank sowie ausdrückliche Git-Freigabe offen.
Reviewdaten und ältere Pakete bis zur Freigabe erhalten; kein Commit/Push/Merge/Release.
[Gesamter Integrationsbericht](INTEGRATION-ACCEPTANCE.md). Historische Übergaben folgen.

---

# ScrollText-HTML-Optimierung: aktuelle Übergabe (29.10.2026)

Copyright (C) 2026 NanoTank.

feature/nanotank-integration / HEAD5d52304, kein Commit. Implementiert: px/pt-
Zeichenabstand über Qt-HTML-Rundläufe, del/ins/mark, Originalbytes im Projekt mit
Originalexport, Kodierungsprüfung/Windows-1252, konkrete nicht modale Hinweise.
Renderer-/Bewegungsquellen, SpeedZoom und RIFE/MLT-Patch bleiben unverändert.
SDK11/11, neue native HTML-/FPS-/Seek-/Trim-/XML-Tests, echter GUI/Paste/Undo/Reopen-
Lauf, alter Referenzexport und 3000-Frame-/Schriftgrößenregression bestanden.
Finale Galerie/13 Videomaster: test-work/scrolltext/html-review-gy5rhqsi/.
Isolierter Start: dort gui/open-review.sh. Baseline: html-baseline-60ai66cw/.
Manuelle Sichtabnahme durch NanoTank offen; Reviewdaten nicht vor Freigabe löschen.
Qt-/Browsermetriken, relative Schriftgrößen, komplexes CSS und Alpha-Rundung bleiben
begrenzt; Diagnostik ist bewusst kein vollständiger CSS-Validator. Erster Testfehler
betraf Windows-1252, ein weiterer nur containerabsolute Pluginlinks; beide behoben.
[Gesamter Bericht und Wiederholung](SCROLLTEXT-HTML-OPTIMIZATION.md).
Vorherige Übergaben bleiben unverändert als Historie erhalten.

---

# SpeedZoom-Überblendung: aktuelle Übergabe (28.10.2026)

Copyright (C) 2026 NanoTank.

Branch feature/nanotank-integration, HEAD 5d52304, kein Commit. Implementiert:
Überblendung 0–20 Frames (Default 0), getrennte Warps + Smoothstep-/Alpha-Mix,
Presetreset auf 0, Custom/Undo/Redo/Speichern/Neuladen und Queue-Exporte getestet.
SDK 11/11, 1391 native Bildfälle, 152 neue Testexporte und voller alter GUI-Test
bestanden. Alte 0-Bilder/Vorschau bytegleich. RIFE-/ScrollText-/MLT-Core-WIP erhalten.
Offen: endgültige Sichtabnahme; vorhandene RGB-Vorschau/YUV-Farbdifferenz bleibt.
Privates Reviewprogramm und 20 Videos: test-work/speedzoom/blend-review-szkh6wsp/.
Geschützte Baseline: test-work/speedzoom/blend-baseline-bh222w5s/.
Sichtvergleiche nicht vor ausdrücklicher Abnahme bereinigen. Keine produktiven
Einstellungen geändert, keine neue AppImage oder Veröffentlichung erstellt.
[Gesamter Bericht mit Wiederholungsbefehlen](SPEEDZOOM-BLEND.md).
Die folgenden Übergaben sind unverändert als Historie erhalten.

---

# RIFE Qualitätsphase 2: aktuelle Übergabe (28.10.2026)

Copyright (C) 2026 NanoTank.

Weiterhin `feature/nanotank-integration` / HEAD `5d52304`; kein Commit.
Sämtlichen vorherigen WIP erhalten, insbesondere Speicher-/Cleanupänderungen
und Phase1-Dauerhinweis/Tests. Neuer MLT-Patch unter extensions/mlt-patches/;
SDK-/Paketintegration und Regressionstreiber unter extensions/build/ bzw.tests/.
Keine Änderungen an SpeedZoom-/ScrollText-Quellen oder RIFE-Interpolationsquellen.

Originaldoppler und zusätzliche übersprungene Frames durch mathematisch
begründete Frameintegration/Restklassifikation korrigiert. Ein Zwischenkandidat
scheiterte an großen Trim-Offsets und wurde vor Produktintegration nachgebessert.
Endgültiges Modul: build/mlt-timeremap/cbe85141c7be28ca/libmltcore.so.
Regulärer SDK-Bauweg/11 native Tests, exakte Matrix inklusive rationaler Raten,
Faktoren2/4/16, echte Qt-Anwendung samt Save/Reopen/Undo/Cache/Abbruch und beide
vollständigen Rampenexporte bestanden. Tatsächliches AppImage-Payload ebenfalls
getestet; Audio beider Pitchmodi samplegleich zum alten Modul.

Lokales neues Paket unter out/rife-timeremap-phase2/; alter Integrationslauncher
und alte Reviewpakete unverändert. Die gemeinsame portable Laufzeit enthält
weiterhin das alte Core-Modul, um Referenzen zu erhalten. Der reguläre Paketbau
übernimmt das verifizierte Overlay aus dem eigenen Installationsbaum.
Nicht einfach den alten Launcher als Nachweis für den neuen Patch verwenden.
Buildcachefingerabdruck enthält auch das Buildrezept. Nur Linux x86_64 mit
mindestens64 Mantissenbits für long double qualifiziert. Kein neuer UI-Automatismus
für spätere Rampen-Keyframelängen. Keine manuelle Sicht-/Hörabnahme.

[Vollständiger Bericht und konkrete Belege](RIFE-QUALITY-PHASE-2.md),
[reproduzierbarer Bauweg/Patchpflege](../mlt-patches/README.md).
Bestehende Referenzen und diagnostische Fehlversuche erhalten. Erfolgreiche neue
Testmedien zentral entfernt. Keine Commits/Pushes/Merges/Releases ohne Auftrag.
Ältere Übergaben darunter bleiben historische Nachweise.

---

# RIFE Qualitätsphase 1: aktuelle Übergabe (28.10.2026)

Copyright (C) 2026 NanoTank.

Branch `feature/nanotank-integration`, HEAD weiterhin `5d52304`, kein Commit.
Vorhandener Speicher-/Test-WIP und QUALITY-OPTIMIZATION-PLAN.md erhalten.
Neuer eigener WIP: RIFE-Dialog-Dauerhinweis, ergänzter Qt-Selbsttest,
rife_time_probe.c, rife_timing_diagnosis.py, rife_quality_regression.py,
RIFE-QUALITY-PHASE-1.md sowie dieser Vorspann und STATUS-Vorspann.
Keine Änderungen an SpeedZoom/ScrollText oder Interpolations-/Rampenquellen.

Originaldoppler reproduziert und auf MLT-double-Integration/floor zurückgeführt,
nicht behoben. Keine automatische Clipverlängerung bei späteren Keyframeänderungen;
sichere Bedienlösung im Dialog erklärt. Keine experimentellen Workarounds.
78 native Zeitabbildungsdiagnosen mit25/30/50/60-Projekt-/Quellraten plus
rationalen Quellen, Rampenvarianten/Seeks/Static bestanden. Echter Qt-/8×-Worker-
und vollständiger643-Frame-Export mit beiden Pitchvarianten bestanden.
SDK-Build und native11/11 bestanden. Erfolgreiche neue Testmedien zentral entfernt;
Referenzen und manuelle Reviewläufe erhalten. Kein neuer UI-Reopen-/Hör-/Sichttest.

[Vollständiger Bericht, Beleg-IDs, Grenzen und weitere Entscheidung](RIFE-QUALITY-PHASE-1.md).
MLT-Fix und explizite spätere Rampenneuplanung wären getrennte Arbeiten.
Keine weitere Umsetzung oder Commits/Pushes/Merges/Releases ohne Auftrag.
Ältere Übergaben darunter sind historische Einzelstände.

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
[Abschluss, technische Details und Grenzen](SCROLLTEXT-PHASE-1C.md). Hashmanifest bezeichnet den
vor dem Abschlusscommit tatsächlich getesteten WIP auf 51a53d7. Alte Reviewbäume
und produktive Installation/Einstellungen unverändert. SpeedZoom und freigegebene
Schattenqualität unverändert. Kein Push, Merge oder Release beauftragt.
Folgende Einträge dokumentieren historische Zwischenstände.

---

# Aktuelle Übergabe: Längenfix bestanden, manuelle Abnahme ausstehend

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
[Ursache, Nachweise, Grenzen und Abnahme](SCROLLTEXT-LENGTH-FIX.md). Ergebnisse/Manifest im Prüfbaum.
Alle bisherigen WIP-Dateien und alten isolierten Reviewbäume erhalten. SpeedZoom
und Schattenqualität unverändert. Jetzt zur manuellen Abnahme stoppen.
Keine neuen Commits/Pushes/Merges/Releases. Nachfolgende Einträge sind historisch.

---

# Aktuell: Phase 1C – Schriftgrößenfix zur manuellen Nachprüfung

WIP auf feature/scrolltext / HEAD 51a53d7 erhalten. Gezielte UI-Korrektur für
Qt FontSizeAdjustment/Heading-Roundtrip, keine Renderer-/Schattenänderung.
Der neue echte UI-Test reproduzierte den Fehler vor dem Fix und besteht danach
mit 20/80/150 pt, HTML-/Projekt-Roundtrip, nativen Bildern und 150-pt-Export.

Start: `bash build/scrolltext-phase1c-fontsize/open-review.sh`.
Bericht: [SCROLLTEXT-FONTSIZE-FIX.md](SCROLLTEXT-FONTSIZE-FIX.md). Alte Reviewbäume
bleiben als bytegleich geprüfte Vergleichsbasis erhalten. Neues Manifest
bezeichnet den getesteten WIP, keinen neuen Commit. Jetzt keine weitere
Implementierung vor manueller Nachprüfung. SpeedZoom unverändert; kein
Commit/Push/Merge/Release.

---

# Aktuell: ScrollText Phase 1C – zur manuellen Abnahme stoppen

Branch feature/scrolltext, HEAD 51a53d7. Dieser abgenommene 1B-/1B.1-Commit
ist auf ausdrücklichen Auftrag nach origin/feature/scrolltext gepusht. Phase 1C
liegt als uncommittierter WIP darauf; kein neuer Push/Commit ohne Folgeauftrag.

Bericht/Start: [SCROLLTEXT-PHASE-1C.md](SCROLLTEXT-PHASE-1C.md),
`bash build/scrolltext-phase1c/open-review.sh`. SDK-Build, native Suite 11/11,
UI-/Projekt-/Queue- und acht Richtungs-/Loop-Exporte bestanden. Die bisherigen
1A-/1B-/1B.1-Exporte wurden mit dem neuen Renderer bytegleich reproduziert.
Neuen Motion-Header und Testquelle sowie sämtliche WIP-Dateien erhalten.
Manifest bezeichnet tatsächlich getesteten WIP auf 51a53d7, keine neuere Revision.
Keine größeren Optimierungen, Masken oder Perspektive beginnen. SpeedZoom und
Schattenqualität unverändert. Jetzt zur manuellen Abnahme stoppen. Kein Merge/Release.

---

# Aktuell: ScrollText Phase 1B / 1B.1 manuell abgenommen und lokal sichern

NanoTank hat am 25.10.2026 den aktuellen Gesamtstand manuell abgenommen und
den lokalen Commit auf feature/scrolltext ausdrücklich beauftragt. Gesichert
werden zusammengehörige Quellen, Tests und Dokumentation einschließlich des
separaten Zukunftsbacklogs. Weitere Funktionen benötigen einen neuen Auftrag.
Kein Push/Merge/Release; SpeedZoom unverändert.

Prüfstand: `bash build/scrolltext-phase1b1/open-review.sh`.
Tests und Grenzen: [SCROLLTEXT-PHASE-1B1.md](SCROLLTEXT-PHASE-1B1.md).
Das lokale Hashmanifest bezeichnet weiterhin den tatsächlich getesteten WIP
auf bac794f; nach dem Commit keine neuen Build-/Testbehauptungen ergänzen.
Buildoutputs, Medien und isolierte Appdaten bleiben außerhalb von Git.
Die folgenden Übergaben sind historisch und ersetzen diese Abnahme nicht.

---

# Aktuell: ScrollText Phase 1B.1 – zur manuellen Abnahme stoppen

Branch feature/scrolltext, HEAD weiterhin bac794f mit erhaltenem Phase-1B-WIP
und ausdrücklich beauftragtem optionalem Textschatten. Bericht und Start:
[SCROLLTEXT-PHASE-1B1.md](SCROLLTEXT-PHASE-1B1.md),
`bash build/scrolltext-phase1b1/open-review.sh`.

SDK-Build, native Suite 10/10 und finaler Schatten-UI-/Exportlauf bestanden.
Die bisherigen gespeicherten Phase-1A-/1B-Projekte wurden mit dem neuen Renderer
exportiert und sind ohne Schatten bytegleich. Gemeinsamen Shadow-Header, neue
native Testquelle und alle bisherigen WIP-Dateien erhalten. Manifest beschreibt
den getesteten WIP, keine Behauptung eines neuen Commits. Frühere Reviewbäume
sind unverändert. Kein Commit/Push/Merge/Release; SpeedZoom unverändert.
Jetzt keine weitere Implementierung vor manueller Abnahme.

---

# Aktuell: ScrollText Phase 1B – zur manuellen Abnahme stoppen

Branch feature/scrolltext; HEAD bac794f, darauf uncommittierte Phase-1B-Quellen,
Tests und Dokumentation. Nicht auf Phase-0-/1A-Stopptexte weiter unten zurückfallen: 'Phase 1B'
wurde ausdrücklich beauftragt und ist jetzt technisch geprüft. Keine weitere
Funktion vor NanoTanks manueller Abnahme. Details und Start:
[SCROLLTEXT-PHASE-1B.md](SCROLLTEXT-PHASE-1B.md),
`bash build/scrolltext-phase1b/open-review.sh`.

SDK-Build, native CTest 9/9, Phase-1B-E2E und Phase-1A-E2E bestanden; letzter
Stand und Artefaktpfade im Bericht. WIP einschließlich gemeinsamem Offline-
Dokumentheader und HTML-Testvorlage erhalten. Der gesondert beauftragte
Zukunftsbacklog ist reine Dokumentation. SpeedZoom und Phase-1A-Reviewbaum
unverändert. Kein Commit/Push/Merge/Release. Manifest beschreibt getesteten
WIP auf bac794f; nach einem späteren Commit nicht ungeprüft als neuen Build ausweisen.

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


## Sitzungsabschluss und sichere Wiederaufnahme

Aktueller Auftrag ist ausschließlich Dokumentation des erreichten Stands.
Phase 1A ist technisch abgeschlossen, aber noch nicht manuell durch NanoTank
abgenommen. Keine Freigabe für Phase 1B aus diesem Dokumentationsauftrag ableiten.
Keine weiteren Builds oder Tests in diesem Dokumentationsschritt ausgeführt.

- Branch `feature/scrolltext`, HEAD
  `a46a595658803dada61dfd9d244f69c1f305417c` (Phase-0-Dokumentationscommit).
  Phase-1A-Quellen, Tests und Dokumentation werden nach ausdrücklichem Folgeauftrag
  gemeinsam lokal committiert (Nachfolger dieses Basiscommits);
  insbesondere neue Dateien unter extensions/mlt/scrolltext/,
  extensions/scrolltext/ sowie die drei scrolltext*-Testdateien erhalten.
- Zuerst STATUS.md, PRODUCT-VISION.md, SCROLLTEXT-ARCHITECTURE.md und
  SCROLLTEXT-PHASE-1A.md lesen, dann Git-Status prüfen. Alte Phase-0-Stopps und
  SpeedZoom-PR-Angaben darunter sind historische Einträge; PR #3 ist gemergt.
- Den vorhandenen Prüfstand zuerst verwenden:
  `bash build/scrolltext-phase1a/open-review.sh`.
  Er benutzt separate review-appdata und die alte Videoausgabe. Keine produktive
  Installation oder deren Einstellungen zum Testen verwenden.
- Nachweise: build/scrolltext-phase1a/results.json, build-manifest.json,
  shotcut.mlt.passed, shotcut.mlt.job.log und beide Exporte. Lokale Regression:
  build/scrolltext-phase1a-ctest.log; SDK-Build:
  build/scrolltext-phase1a-sdk-build.log. Quellen-/Binärhashes wurden abschließend
  gegen das Manifest geprüft. Builddaten sind ignoriert und nicht Git-gesichert.
- open-review.sh und build-manifest.json wurden für den konkreten Prüfstand
  separat erzeugt. scrolltext_e2e.py aktualisiert Ergebnisse und Review-Binaries,
  erzeugt diese beiden Zusatzdateien derzeit jedoch nicht neu. Nach späteren
  Änderungen Launcher/Manifest bewusst aktualisieren; alte Hashes nicht als
  Nachweis für einen neuen Build verwenden.
- Vor Phase 1B neue Freigabe abwarten. Dann Zustands-/Undo-Vertrag zuerst,
  anschließend Editor und weitere Bewegungsmodi schrittweise entwickeln.
  Keine vollständige Phase-1B-Implementierung aus alten Gesamtanforderungen
  ohne neuen konkreten Auftrag starten. SpeedZoom unverändert lassen.

Ausführliche Implementierungsdetails, tatsächliche Tests, korrigierte Vorläufe,
noch offene Prüfungen und Bedienung stehen in SCROLLTEXT-PHASE-1A.md.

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


## Übergabe für Phase 1A – noch nicht zur Umsetzung freigegeben

**Ziel nach neuer Freigabe:** kleinster eigener MLT-Producer mit nachgewiesener
Transparenz, Quellzeit und sicherer Qt-Lebensdauer; noch kein vollständiger Editor.

- Geprüfte Entscheidung: nanotank_scrolltext, QTextDocument/QPainter, eingebettetes
  HTML und eigener scrolltext.*-Namensraum. qtext-Producer ist kein HTML-Renderer;
  qtext-Filter und bisheriger Farbclip-/Filterpanel-Workflow genügen nicht allein.
- Der isolierte Qt-Nachweis bestand Alpha/Clipping, Unicode, rationale Zeit,
  reproduzierbare Richtungs-/Loopframes und blockierte Ressourcen. Er ist kein
  Nachweis eines MLT-Services, Exports, Threadmodells oder Timeline-Roundtrips.
- Zuerst Qt-/C++-Anbindung und C-Factory-Brücke im vorhandenen Modul prüfen;
  Headless-Initialisierung vor Renderworker, Affinität/Shutdown und parallele
  Frameanforderungen absichern. Serieller Worker je Producer ist ein Vorschlag,
  dessen Lebensdauer und Lockreihenfolge noch praktisch zu validieren sind.
- Absolute Quellposition über mlt_producer_frame() einfrieren, rationale FPS nutzen;
  echte Parent/Cut-/Trim-/Splitfälle testen. Keine Geschwindigkeit aus Cliplänge.
- Anschließend sichtbaren Ausschnitt/Alpha in einem echten MLT-Overlay über
  bewegtem Hintergrund prüfen, Audio unverändert. HTML-Ressourcen auch im
  Renderer verweigern; lange Dokumente nur bei Layoutänderung neu layouten.
- Einstiegspunkte: extensions/mlt/factory.c und extensions/CMakeLists.txt;
  gepinnte MLT-Quellen modules/qt/{producer_qtext,filter_qtext,common}.cpp und
  framework/mlt_producer.c; danach src/openotherdialog.{cpp,ui},
  MainWindow::loadProducerWidget(), src/abstractproducerwidget.h,
  src/qmltypes/qmlrichtext.{h,cpp}, src/commands/{filtercommands,timelinecommands}.
- Neue Quellen/Tests unter extensions/mlt/scrolltext/ bzw. extensions/tests/;
  SpeedZoom nicht verändern. Erst nach Kernnachweis UI/Import/Undo schrittweise
  ergänzen. Keine automatische Dauer-/Rippleaktion oder Projektmigration einführen.

Vollständiger Architekturvertrag und offen gebliebene Tests:
[SCROLLTEXT-ARCHITECTURE.md](SCROLLTEXT-ARCHITECTURE.md).
Der lokale Probequellcode und seine Ergebnisse liegen ignoriert unter
build/scrolltext-phase0/; sie gehören nicht in diesen Dokumentationscommit.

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

# Sitzungsübergabe – SpeedZoom P2 / AE-Warp-Prototyp

Stand: 24.10.2026. Diese Übergabe ersetzt die früheren, teilweise widersprüchlichen
P0-/P2-Handoff-Abschnitte. Zuerst `AGENTS.md`, `STATUS.md`,
`extensions/README.md` und `extensions/docs/ARCHITECTURE.md` lesen.
Ältere Beschreibungen des P2-Streak-Kernels beschreiben den bestehenden Code,
**keine visuell akzeptierte Umsetzung der aktuellen AE-Referenz**.

## Auftrag und verbindliche Arbeitsgrenze

Die bisherige native P2-Warp-Implementierung trifft NanoTanks gewünschte
After-Effects-Referenz weiterhin nicht. Nicht als fertig oder abgenommen melden.
Zunächst einen kleinen, parametrisierbaren visuellen Prototyp für etwa
0,7–1 Sekunde entwickeln und anhand desselben Bildmaterials vergleichen:
getrennte A-/B-Skalierung, echte transformationsbasierte zeitliche
Bewegungsintegration, radiale Linsenverzerrung und geeignete Randbehandlung.
Keine zusätzlichen künstlichen Streak-Layer.

**Erst nach ausdrücklicher visueller Freigabe durch NanoTank:** endgültige native
Integration, Performanceoptimierung und vollständige CI-/AppImage-Testmatrix.
Bis dahin keinen vollständigen Produktionsbuild starten. PR #3 nicht mergen,
keinen Release veröffentlichen. Kein Crossfade; dieser bleibt P3.
Der jüngste Auftrag betrifft ausschließlich diese vollständige Übergabe;
zusätzliche Tests oder Builds wurden dafür nicht gestartet.

## Git und lokale Kontinuität

- Repository: `NanoTank/shotcut`, Checkout `~/Projekte/ShotcutNanoTank`.
- Aktiver Branch: `feature/speedzoom-p2`,
  [PR #3](https://github.com/NanoTank/shotcut/pull/3).
- HEAD und zuletzt bekannter Origin-Stand:
  `01d9028f92183b5d8589704b956f2c1a05a64f29`,
  `Prototype AE-style transform blur, mirrored bounds and optics for visual review [skip ci]`.
- Lokales `main`: `f67db69d972d8bc6a7bb98f7cda83fafdc20313c` (gemergtes P1/PR #2).
  Kein neuer Remote-Fetch für diesen Dokumentationsauftrag.
- Letzter nativer P2-Code: `4b3758082fed4c6ee944de8b1b4c893e451faee5`;
  danach `22263d6` Dokumentation, dann `01d9028` erste Offline-Studie.
- Origin Fetch: `https://github.com/NanoTank/shotcut.git`,
  Push: `git@github.com:NanoTank/shotcut.git`.
- Upstream Fetch: `https://github.com/mltframework/shotcut.git`, Push `DISABLED`.
- Nur Featurebranch bearbeiten. `main`/`master` nicht überschreiben,
  keine History-Umschreibung oder Force-Push.
- Eigene Commits ausschließlich Autor **und** Committer
  `NanoTank <2279938+NanoTank@users.noreply.github.com>`.
  Keine privaten Identitätsdaten in Artefakten oder Dokumentation.

**Unfertiger lokaler Arbeitsstand, noch nicht committet/staged:**

```text
 M extensions/prototypes/ae-warp/check.py
 M extensions/prototypes/ae-warp/reference.py
?? extensions/prototypes/ae-warp/calibrate_lens.py
?? extensions/prototypes/ae-warp/prepare_reference.py
?? extensions/prototypes/ae-warp/settings.py
?? extensions/prototypes/ae-warp/study.py
```

Dazu kommt die Änderung dieser Handoff-Datei. Diese Dateien unbedingt erhalten;
ein frischer Checkout von PR #3 enthält die neue Studie noch nicht vollständig.
Kein `reset --hard`, `clean` oder Überschreiben der WIP-Dateien.
Native MLT-Verarbeitung, Produktions-UI und Workflows wurden für diese zweite
Studie nicht verändert. Dokumentationsauftrag führt keinen Commit/Push aus.

## Tatsächliche Referenz und beobachtete Effektkette

NanoTank hat das Original lokal bereitgestellt; **nicht erneut nach einem Link
fragen**. Datei nur lesen, nicht verändern und nicht ins Repository aufnehmen:

```text
~/Videos/4K Video Downloader+/Warp Zoom Transition Tutorial in After Effects   Zoom Warp Transition.mkv
SHA-256: a1dab13acb5d124cdae4a53f00fdce22a8a6c978c5679e0bf8dd144cd9f63b4c
```

2560×1440, 60 FPS, VP9/AAC, 183,763 s; gezeigte AE-Komposition
1920×1080 / 30 FPS. Der früher gefundene YouTube-Link war nicht bestätigt;
maßgeblich ist jetzt die tatsächlich untersuchte lokale Aufnahme.
Fertige Vorschau ungefähr bei Videozeit **178–183,76 s**. Der AE-Zeitcode
bleibt während dieser Vorschau stehen; Aufnahmezeit ist nicht Kompositionszeit.
Motive: Waldstraße (A), See/Turm (B), im Original bewegtes Material.

Visuell belegte Einstellungen:

- A Transform Scale 100→300 %, Kompositionsframes 20→30.
- B Transform Scale 25→100 %, erster Key zuletzt auf Frame 29 verschoben,
  letzter auf 40; sichtbarer Clipwechsel bei 30. B ist beim ersten sichtbaren
  Frame deshalb bereits etwa 56,8 %, nicht 25 %.
- B: Motion Tile **vor** Transform, Output Width/Height 400 %, Mirror Edges.
- Transform: Shutter Angle 360°, Composition-Shutter deaktiviert, Bilinear.
- Optics Compensation auf eigener übergeordneter Einstellungsebene,
  effektiv **nach** Transform; Reverse Lens Distortion, Horizontal FOV,
  Zentrum 960/540, Resize Off, Optimal Pixels aus.
- FOV ungefähr 0→160→0 über Frames 20/30/40; F9/Easy Ease sichtbar.
  Exakte temporale Lens-Handles und Shutter-Phase nicht ausgelesen.
- Stark zugespitzte Scale-Geschwindigkeit am Schnitt, entscheidende Bewegung
  ungefähr zehn Frames vorher und zehn danach.

Nicht alle Zwischenstände beim Editieren sind finale Einstellungen. Beispiele:
Videozeit 43 s zeigt noch lineare A-Skalierung; 113 s einen Handle während des
Ziehens. Bei 135 s zeigt A am Kompositionsframe 25 bereits 122,0 %.
Bei 150 s zeigt B am Frame 37 etwa 97,9 %. Besonders hilfreich:
165 s und 168 s zeigen denselben pausierten Frame 30 mit FOV 0 bzw. 160.

## Architektur: bestehender Produktionspfad und neuer Prototyp

Bestehender nativer Pfad:

- `extensions/mlt/speedzoom/speedzoom_timing.h`: zeitliche Funktionen.
- `extensions/mlt/speedzoom/transition_speedzoom.c`: Bildpuffer/Transformation.
- `extensions/mlt/factory.c`: Dienstregistrierung.
- `extensions/transitions/videotransition.{cpp,h}`: Zustand, Dienstwechsel,
  Undo/Redo und Projektparameter.
- `src/widgets/lumamixtransition.*`: normale Übergangseigenschaften.
- Audio bleibt ein separater unveränderter Übergang.

Die akzeptierte P1-Zoomkurve und Bedeutung bestehender Parameter dürfen nicht
heimlich geändert werden. Der AE-Stil hat eine grundsätzlich andere Geometrie
(A 1→3, B 0,25→1 statt symmetrisch 1→8→1).
**Geplanter, noch nicht integrierter Kompatibilitätsweg:** expliziter versionierter
Warp-Stil mit eigenen Properties; fehlende Stil-Property erhält bisherigen
Legacy-Pfad einschließlich bestehender P2-Projekte. Vorhandene `zoom`,
`switch_point`, `motion_blur` und Versionskennungen nicht umdeuten.
Legacy Blur 0 bleibt bytegleich P1. Im ausdrücklich gewählten neuen Stil
können eigene Geometrie/Linse auch ohne Shutter-Blur aktiv sein.

Bedienung weiterhin normale Clipüberlappung und Übergangseigenschaften.
Übergangsliste bleibt an ihrer P0-korrigierten Position, Parameter darunter.
Keine weiteren Filter, Keyframes, Spuren oder separaten Produktionsfenster.

### Gewünschte Parametrisierung

Die spätere UI muss die wesentlichen Größen unabhängig einstellbar machen:
A-/B-Start- und Endskalierung einschließlich B unter 1×, Motion Blur,
Warp-/Linsenstärke und Beschleunigung um den Schnitt. Optional erweiterte
Shutter- und Randparameter. Dauer kommt ausschließlich aus der Überlappung.
Presets einschließlich referenznah und extrem sind inzwischen ausdrücklich
gewünscht; frühere Verbote von Presets/Kurven gelten hierfür nicht mehr.
100 % darf extrem sein, 60 % muss keine bloße abgeschwächte Bildmischung sein.

Vorschlag für spätere Integration: Presets schreiben konkrete Werte atomar
undo-fähig; manuelle Änderung ergibt Custom, gespeichert werden aufgelöste
Werte statt nur eines Presetnamens. Dauer und bestehenden Switch Point beim
Presetwechsel erhalten. UI/Property-Namen und genaue Bereiche noch abstimmen.

### Lokale Offline-Studie v2 – noch WIP

`extensions/prototypes/ae-warp/`:

- `settings.py`: validierte unveränderliche Settings, Presets gentle/reference/extreme.
- `reference.py`: inverse Bildabtastung, getrennte Scale-Kurven, begrenzte
  zeitliche Integration, Premultiplied-RGBA, Mipmap-Downsampling,
  Lens-Mapping nach Transform; kein Max-/Screen-/Advektions-Layer.
- `study.py`: kleine Renderstudie, Videos/Frames/CSV/HTML und Konfigurationseditor.
  HTML-Parametereditor rendert nicht live. `reference.py` delegiert nun hierhin.
- `prepare_reference.py`: lokale Originalausschnitte, Metadaten und Vergleichsclip.
- `calibrate_lens.py`: optische Anpassung anhand des pausierten FOV-Paars.
- `check.py`: gezielte Prototypprüfungen, derzeit **fehlgeschlagen**, siehe unten.

Referenz-Preset aktuell: A 1→3, B 0,25→1, Blur/Warp 1,
FOV 160, Kurven 1, Shutter 360°/Phase −180°, Mirror, automatische Tile-Ausdehnung,
aktive Phasen je 0,4 der Gesamtlänge, B-Key-Vorlauf 0,1 seiner Phase,
Switch 0,5. Extrem: A-Ende 8, B-Start 0,125, FOV 174, Shutter 720°/−360°.
Gentle ist eine schwächere eigenständige Geometrie. **Kein Preset visuell freigegeben.**

Aktuelle Prototypbereiche (keine verbindlichen Produktions-UI-Grenzen):
Skalierungen 0,01–32, Blur/Warp/Kurven/B-Vorlauf 0–1,
FOV 0–175°, Shutter Angle 0–1440°, Phase −1440–1440°,
Rand mirror/clamp; Tile-Ausdehnung 0=automatisch oder 1–128.
Virtuelle Spiegelung ohne riesige Tile-Bildallokation.

Rekonstruierte scharfe Kurve:
`F_B(p)=3*cbrt(p)^2−2*p`, `F_A(p)=1−F_B(1−p)`.
Die Näherung trifft die beobachteten Scale-Werte (A 122,02 %, B 58,47 % vor
Key-Verschiebung, danach 56,85 % und 97,87 %). Kein Beweis für sämtliche
internen AE-Handles. Kurvenregler interpolieren aktuell zwischen linear und
scharfer Kurve. FOV-Zeitkurve Smoothstep und Shutter-Phase sind Annahmen.

Lens-Projektion aktuell `r_source=f*atan(r_output/f)` mit
`f=calibration*(width/2)/tan(FOV/2)`, FOV 0 ist Identität.
Einzelpaar-Fit bei FOV 160: f=38,75 px bei 640×360,
Kalibrierung etwa 0,686757, mittlerer Fehler 2,9577/255 statt 19,6801/255
mit unkalibriertem Faktor 1. **Keine verifizierte Adobe-Formel und keine
Validierung aller FOVs**, insbesondere nicht 174°. Kleine Rundungsdifferenz
zwischen Settings und Fit-Metadaten noch vereinheitlichen.

Scale-Samples bleiben innerhalb der gültigen Phase/des ausgewählten Clips;
keine Extrapolation über Schnitt oder Zoomphase, keine A/B-Überblendung.
Lens wird gemäß Effekt-Reihenfolge nach der Scale-Integration angewandt.
Statische Stills im Prototyp ersetzen noch keine vollständige zeitliche
Integration bewegter Quellclips; diese Einschränkung beim Vergleich benennen.

## Lokale Ergebnisse und tatsächlicher Prüfstatus

Alle Medien/Outputs unter `build/` sind ignoriert und nicht Teil von Git.
Tutorialaufnahme und extrahierte Bilder nicht veröffentlichen/committen.

- `build/ae-reference-analysis/`: `source-manifest.json`, saubere
  `road-source.png` (Video 0 s), `lake-source.png` (5 s),
  `lens-input.png` (165 s), `lens-output.png` (168 s), `lens-fit.json`,
  `lens-calibrated.png`, Screenshots und `reference-transition.mp4`.
  Frühere Viewport-Crops wurden korrigiert: anfangs 648/130/1440/810,
  spät 700/130/1440/810. Vergleichsexzerpt ab 180,883 s, 26 Frames/30 FPS;
  Schnittzuordnung nur näherungsweise, kein exakter Source-Timecode.
- **Aktuelle Studie:** `build/ae-warp-study-v2/index.html`,
  `presets-loop.mp4`, `original-vs-prototype-loop.mp4`,
  `gentle.mp4`, `reference.mp4`, `extreme.mp4`, repräsentative PNGs,
  `parameters.csv`, JSON/Manifest und `review-bundle.zip` (etwa 12 MB).
- Renderlauf v2 abgeschlossen (Exit 0): 3×26 Frames, 640×360,
  48 Samples, etwa 121,69 s NumPy-Wandzeit. Endpunkt-/Opaque-Alpha-/Tile-
  Assertions dieses Renderlaufs bestanden. **Kein nativer Performancewert.**
- V2 noch nicht systematisch visuell begutachtet und nicht durch NanoTank
  freigegeben. Original bewegt sich, Kandidat nutzt Stills; Alignment nur grob.
- `build/ae-warp-study-v2-check.log`: aktueller `check.py`-Lauf **fehlgeschlagen**
  bei `assert not np.array_equal(base, render(...ref.changed(blur=0)))`.
  Vermutung: einheitlich roter Rechteck-Fixture füllt nach starker Lens-Abbildung
  das ganze sichtbare Feld, weshalb Blur keinen Unterschied erzeugt.
  Mit strukturiertem Markerbild prüfen, Alpha-Fixture separat behalten;
  Ursache noch nicht bestätigt. Assertion nicht einfach entfernen/aufweichen.
  Nachfolgende 48/96-Sample-Konvergenzprüfung wurde nicht erreicht.
- `build/ae-reference-prepare.log` und `build/ae-reference-calibration.log`
  enthalten die abgeschlossene Extraktion bzw. Kalibrierung.
- Ältere Studie v1: `build/ae-warp-prototype/index.html`,
  `{card,photo}/review.html`, Videos und Bundle. Damals kleine Checks und vier
  native Baselines bestanden; diese Ergebnisse validieren **nicht** WIP v2.

`extensions/prototypes/ae-warp/README.md` ist noch veraltet (Referenz angeblich
unbestätigt, quartische Kurve, alternative Effekt-Reihenfolgen).
`compare_mlt.py` erwartet die alte v1-Ausgabestruktur. Nicht blind alte
README-Befehle auf v2 anwenden. Auch STATUS/Architektur enthalten ältere
Studienannahmen; diese bei Wiederaufnahme konsistent nachziehen.

## Verworfene beziehungsweise überholte Ansätze

1. Nur P0-Frameauswahl: kein sichtbarer Zoom; durch akzeptierte P1-
   Bildtransformation mit eigenem Ausgabepuffer ersetzt.
2. Blur-Fenster nur ±20 % um den Schnitt: optisch zu spät und zu schwach.
3. Unabhängig berechneter räumlicher Blur-Span mit Clamping vieler Samples
   auf 1×: überdeckte frühen Zoomfortschritt, deshalb verworfen.
4. Fester Mix 55 % aktuelles Bild / 45 % Integration: zu wenig gerichtete
   Bewegung, lesbarer Bildkern wirkte wie Effektauflage.
5. Highlight-Pooling, rekursives Max/Screen und separate lange Streaks:
   künstliche Fächer statt Referenzwirkung.
6. Ganze-Bild-Advektion/radialer Peak-Kollaps mit Auflösungskurve:
   trotz stärkerer Streifen keine AE-Referenz. Bestehenden Legacy-Code nicht
   ungefragt entfernen; für den neuen Stil nicht weiter als Grundlage ausbauen.
7. Symmetrische Geometrie 1→8→1: entspricht nicht A 1→3 / B 0,25→1.
8. Erste Offline-Annahmen (quartische Kurven, Lens-Faktor 1, beide Reihenfolgen)
   waren explorativ; inzwischen durch Originalbeobachtungen präzisiert.
9. Mathematische Tests oder erfolgreiche alte AppImage-CI sind keine visuelle
   Abnahme. Keine volle CI vor Freigabe als Ersatz für Bildvergleich starten.

## Buildumgebung und Befehle für spätere Arbeit

Jetzt keine Produktionsbuilds oder vollständigen Tests starten. Folgende
Befehle dienen der nächsten Sitzung, nicht als Aufforderung zum sofortigen Lauf.
Checkout wurde aus `~/Projekte/Shotcut-SpeedZoom/fork/shotcut` verschoben.
Keine alten `*-before-move`-Caches oder absoluten Altpfade weiterverwenden.
SDKs/Builds/Tests ausschließlich isoliert (`.local-sdk`, `build`, `staging`,
`appdata`, `out`), keine produktive Installation/Einstellungen verändern.

### Kleine Prototypbefehle nach Wiederaufnahme

NumPy und FFmpeg sind vorhanden, keine Systeminstallation erforderlich.

```bash
python3 extensions/prototypes/ae-warp/prepare_reference.py --video "$HOME/Videos/4K Video Downloader+/Warp Zoom Transition Tutorial in After Effects   Zoom Warp Transition.mkv"
python3 extensions/prototypes/ae-warp/calibrate_lens.py
python3 extensions/prototypes/ae-warp/study.py --presets reference --samples 48 --output build/ae-warp-next
python3 extensions/prototypes/ae-warp/study.py --presets reference --set a_end=6 --set b_start=.2 --set blur=.7 --set warp=.9 --output build/ae-warp-custom
# Erst Fixture-Problem bearbeiten; derzeit kein grüner Check:
python3 extensions/prototypes/ae-warp/check.py
```

Vorhandene Ergebnisse zuerst ansehen statt unnötig erneut rendern.
`--config` erlaubt JSON, `--frames` kleine Dauerstudien; mehrere Presets mit
individuellen Overrides sind aktuell nicht vorgesehen.

### Isolierter nativer Build – erst nach visueller Freigabe

Host: Kubuntu, Qt 6.10.2 / MLT 7.36.1,
`extensions/build/kubuntu-26.04.lock.json`. Nicht mit AppImage-SDK mischen.
Der Upstream-Preset `cc-debug` verlangt Qt 6.10.3 und ist nicht der passende
lokale Weg für die hier verwendeten privaten Qt-Header.

```bash
# Nur falls SDK fehlt; Download ist keine Systeminstallation:
extensions/build/local.sh --download
cmake --build build/local --parallel 6
cmake --install build/local
python3 extensions/build/repository.py
extensions/build/run-local.sh
```

Runner nutzt `staging/bin/shotcut` und isolierte Anwendungsdaten (`appdata`
oder `SHOTCUT_NANOTANK_APPDATA`). Alte Videoausgabe funktionierte bei NanoTanks
Kubuntu-Abnahme; neue Ausgabe anfangs schwarz. Diesen funktionierenden Weg
bewahren, Untersuchung des neuen Backends separat halten.

AppImage: gepinntes offizielles SDK Qt 6.10.3 / MLT 7.41.0,
`extensions/build/appimage.lock.json`; Seed `.local-sdk/runtime/Shotcut.app`.
Containerpfade `/work` sind beabsichtigt, nicht als Umzugsfehler ersetzen.

```bash
# Ausschließlich nach visueller Freigabe:
python3 extensions/build/prepare-appimage.py --download
extensions/build/appimage.sh
```

Workflow `.github/workflows/nanotank-linux.yml` nutzt die SDK-Buildtreiber.
Prototyp-Commit 01d9028 trug `[skip ci]`; dafür wurde keine volle Matrix gestartet.

### Spätere Testbefehle und Grenzen

```bash
ctest --test-dir build/local --output-on-failure
# module-dir passend zum tatsächlichen Build wählen:
# extension_blur_image <module-dir> --stress
python3 extensions/tests/render.py
python3 extensions/tests/application.py
# Alternativ gepinnte Laufzeit/AppImage explizit wählen:
# python3 extensions/tests/render.py --bundle <bundle>
# python3 extensions/tests/application.py --appdir <AppDir>
# python3 extensions/tests/visual.py --bundle <bundle>
# python3 extensions/tests/benchmark.py --bundle <bundle> --exports
```

Native Suite umfasst sechs Tests; `extensions/tests/reference_p1.c` bleibt
unabhängige P1-Referenz. Später Alpha/Ränder/Seeks/kurze Übergänge,
25/30/50/60 FPS und HD/4K, Audio, UI/Persistenz/Undo sowie ASan/UBSan/LSan
und Valgrind absichern. LSan unter ptrace-Sandbox kann selbst scheitern;
entsprechende Läufe gegebenenfalls mit erforderlicher Freigabe außerhalb.

Echter Anwendungstest muss JobQueue-Export normal/niedrig, tatsächliche
Priorität, frischen Erfolgsmarker **und** vollständig dekodierbares Video plus
Audiohash prüfen. Exit 0 allein reicht nicht: lokale Host-MLT-7.36.1-Läufe
lieferten sporadisch leere Low-Dateien/Timeouts. Nicht als behoben deklarieren
oder durch bloßes Wiederholen kaschieren. Gebündeltes MLT 7.41 bestand separat.
Upstream-Node-Tests für EDL/Kapitel wurden mangels Node.js nicht lokal ausgeführt;
für diesen Prototyp keine zusätzlichen Pakete installieren.

## Exportfix und historischer Testnachweis

Unbedingt erhalten: `src/jobs/abstractjob.cpp` startet unter Linux den Renderer
direkt, setzt Priorität im QProcess-Kind mit getpriority/setpriority
(Low +3, High −3 best effort). Kein Host-`/usr/bin/nice`, das mit AppImage-
Bibliothekspfaden eine inkompatible `libsystemd.so.0` ohne `LIBSYSTEMD_254` lud.
Nicht global LD_LIBRARY_PATH entfernen, keine Hostbibliotheken austauschen.
Audio-Transition unverändert lassen.

Historische native Implementierung 4b37580 bestand AppImage-CI #26:
[Workflow-Lauf](https://github.com/NanoTank/shotcut/actions/runs/40116582857),
[AppImage/Prüfsumme/Manifest](https://github.com/NanoTank/shotcut/actions/runs/40116582857/artifacts/12570397316),
[Diagnosen](https://github.com/NanoTank/shotcut/actions/runs/40116582857/artifacts/12569407515).

```text
Shotcut-NanoTank-0d25534a-x86_64.AppImage
SHA-256: 23f7c3b81905c60e5c329dded8b9a796171168b81bcd3147e7424f18459fc056
```

0d25534a war ein synthetischer PR-Prüfmerge, kein tatsächlicher Merge.
Historisch bestanden native Tests 6/6, Sanitizer, Valgrind ohne Fehler/Leaks,
Exportmatrix und isolierte AppImage-Auftragstests mit normal/niedrig auf Kubuntu.
Keine 4K-Echtzeitgarantie; alte 3-s-100%-Wandzeiten etwa 1,1 s/540p,
3,4 s/1080p, 10,9 s/4K. Diese Zahlen und Artefakte betreffen den alten Kernel,
**nicht** den neuen AE-Stil oder dessen visuelle Abnahme.

## Konkrete nächste Schritte

1. Git-Status prüfen, alle oben genannten lokalen WIP-Dateien bewahren.
2. Vorhandenes `build/ae-warp-study-v2/index.html` und Vergleichsvideo ansehen;
   frühe Zoomphase, Peak direkt vor/nach Schnitt, Richtung und Konturtransport
   anhand identischer Motive prüfen. Stills-/Alignment-Grenzen berücksichtigen.
3. Fehlgeschlagenes gezieltes Fixture in `check.py` untersuchen und sinnvoll
   korrigieren; keine vollständige Matrix starten und Kriterien nicht abschwächen.
4. Prototyp-Parameter, B-Key-Vorlauf, Belichtungsphase und Lens-Kalibrierung
   kritisch prüfen. Beobachtetes und noch angenommene AE-Details unterscheiden.
5. Veraltete Prototyp-README/STATUS-Aussagen nachziehen; versionierte native
   Stil-/Property-Architektur konkretisieren, WIP vor Veröffentlichung prüfen.
6. Kleines Vergleichspaket mit Frames, Video und genauen Parameterwerten für
   NanoTanks visuelle Freigabe bereitstellen. Diese Freigabe liegt noch nicht vor.
7. Erst danach endgültige Integration, UI/Persistenz/Undo, Optimierung und volle
   Export-/Qualitäts-/AppImage-Regression. Weiterhin PR #3, kein automatischer Merge.
