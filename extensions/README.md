# NanoTank Cleanup – Phase 2C

Copyright (C) 2026 NanoTank.

Automatik als Standard: Clip analysieren, Empfehlung lesen, **Video automatisch
bereinigen**, Ergebnis ansehen und ausdrücklich übernehmen oder verwerfen.
Inspektor, Schwellen und manuelle/experimentelle Verfahren bleiben vollständig
unter **Erweiterte Einstellungen**. Der bestehende AspectRepair-Tab bleibt erhalten.

VFR-/MLT-Bildauswahl nun eigenständig reproduzierbar geprüft; kein globaler
MLT-Patch. VFR bleibt für Timeline-Übernahme gesperrt. CFR-Übernahme ist
profilgebunden, Undo-fähig und bei abweichendem Toneinstieg nur experimentell
bestätigbar. Dateisamples und Originale bleiben unverändert.
[Architektur/Bedienung](docs/CLEANUP-PHASE-2C.md),
[Testversion und Nachweise](docs/CLEANUP-PHASE-2C-TESTS.md).
Start: `python3 extensions/build/run-cleanup-review.py --phase2c`.
Phase 2B lokal gesichert als `26fb18a`; Phase 2C ausdrücklich manuell abgenommen
und mit dem lokalen Abschlusscommit gesichert. Keine weitere UI-/Funktionsänderung.
Kein Push, Merge oder Release. Frühere Abschnitte sind historische Stände.

---

# NanoTank Cleanup FrameRepair – Phase 2B

Copyright (C) 2026 NanoTank.

Phase 2A lokal in `f391f92` gesichert. Frame-Inspektor für Originalindex, PTS,
Pixel-ID, Begründung und individuelle Behalten-/Entfernen-Entscheidung.
Unregelmäßige und wechselnde Duplikate, lokale Undo/Redo-Entwürfe und Bereiche,
explizite experimentelle Eingriffe, gekapselte VFR-Reparatur mit exakten
Original-PTS und verifiziert kopiertem PCM bzw. AAC-LC in H.264/MP4.

**Grenze:** MLT-Projektraster kann VFR-Bildwechsel beim Reimport vorziehen.
Maßgeblicher positionssynchroner Vergleich ist deshalb der direkte Originalframe-
Inspektor. Keine qualifizierte exakte VFR-Doppelwiedergabe im MLT-Player,
keine Interpolation; unqualifizierte Quellen bleiben Diagnose.
[Architektur/Unterstützung](docs/CLEANUP-PHASE-2B.md),
[Testversion und Prüfnachweise](docs/CLEANUP-PHASE-2B-TESTS.md).
Start: `python3 extensions/build/run-cleanup-review.py --phase2b`.
Jetzt zur manuellen Abnahme stoppen; kein Push, Merge oder Release.
Frühere Abschnitte sind historische Phasenstände.

---

# NanoTank Cleanup FrameRepair (Phase 2A)

Copyright (C) 2026 NanoTank.

Phase 1 manuell abgenommen und lokal in 9b295f4 gesichert. Neuer FrameRepair-Tab
im selben Cleanup-Fenster: Originalanalyse, konservative regelmäßige Kadenzen,
separate geprüfte FFV1/Matroska-Ausgabe mit unverändertem PCM-Audio und explizitem
Frameplan, vorgerenderter kurzer Vergleich und bewusstes experimentelles Raster.
AAC/VFR/Mischmuster zunächst Diagnose. Original und Projekt unverändert.
[Architektur, Grenzen und tatsächliche Prüfbelege](docs/CLEANUP-PHASE-2A.md).
Paketprüfung bestanden (21 FrameRepair-Fälle und bestehende Regressionen).
Start: python3 extensions/build/run-cleanup-review.py --phase2a.
Jetzt zur manuellen Phase-2A-Abnahme stoppen; kein Push, Merge oder Release.

---

# NanoTank Cleanup – Diagnoseoberfläche zur manuellen Abnahme

Copyright (C) 2026 NanoTank.

NanoTank hat Analyse und projektinternes AspectRepair der ersten Phase manuell
bestätigt. Jetzt ausschließlich Diagnoseansicht überarbeitet: kompakte deutsche
Zusammenfassung, sichtbarer Detailschalter im gleichen Fensterbereich,
separate vollständige Rohansicht und vollständiges JSON-Kopieren. Analyse und
Reparatur unverändert: neun Diagnosefälle wie zuvor, acht Exporte bild-/audiogleich.
Neue Qt-Prüfungen, native11/11, Schutz14/14 und gemeinsame GUI-Regression bestanden.
[Prüfbelege und isolierter Start](docs/CLEANUP-DIAGNOSIS-UI.md).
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
[Architektur, Risiken, Prüfbelege und Abnahme](docs/CLEANUP-PHASE-1.md).
Paketprüfung bestanden: acht Anamorphiefälle plus H.264/MP4-Widerspruch,
native11/11, interneCleanup14/14 und gemeinsame GUI-Regression.
Jetzt zur manuellen Abnahme stoppen. Kein Commit, Push, Merge oder Release.
Die folgenden Statusabschnitte sind historische Stände.

---

# Technisch und visuell abgenommen; lokale Commitphase (29.10.2026)

Copyright (C) 2026 NanoTank.

NanoTank hat den gemeinsamen Optimierungsstand ausdrücklich technisch und visuell
abgenommen. Die sieben freigegebenen Gruppen werden lokal auf feature/nanotank-integration
versioniert; dieser Dokumentationsstand gehört zu G7. Keine neue Produktfunktion.
Nach G7 werden commitbezogener Bau, Schlussregression und Merge-Fähigkeit geprüft.
Push, tatsächlicher Merge, Rebase und Release sind ausdrücklich nicht freigegeben.
Bekannte Einschränkungen, insbesondere die alte Videoausgabe unter Linux und externe
RIFE-Abhängigkeiten, bleiben wie dokumentiert bestehen.
[Commitphase und Mergevorprüfung](docs/INTEGRATION-MERGE-PLAN.md).
Ältere Abschnitte behalten ihre historischen Aussagen zur damals offenen Abnahme.

---

# Gemeinsame Integrationsabnahme: technischer Nachweis (29.10.2026)

Copyright (C) 2026 NanoTank.

AppImage wip-73c80aeb enthält die drei optimierten Erweiterungen und den verifizierten
MLT-Core-Patch. Gemeinsames Mehrspurprojekt, reale Worker-/GUI-/Undo-/Cache-/Abbruch-
Tests und vollständige1080p25/30/60- sowie4K-Ausschnittsexporte bestanden.
Bekannte alte Videoausgabe weiterhin erforderlich; finale Sicht-/Hörfreigabe offen.
Keine Produktfunktionen geändert, keine Git-Veröffentlichung oder produktive Installation.
[Bericht, isolierter Start, Projektdateien und Exportgalerie](docs/INTEGRATION-ACCEPTANCE.md).
Die folgenden Abschnitte beschreiben frühere Einzelstände.

---

# ScrollText: formatgetreuerer HTML-Import (29.10.2026)

Copyright (C) 2026 NanoTank.

CSS-Zeichenabstände px/pt bleiben beim Import/Editor/Export erhalten; del/ins/mark
werden korrekt formatiert. Originalvorlage separat im Projekt, Originalexport,
explizite Kodierungsprüfung einschließlich Windows-1252 und konkrete Importhinweise.
Native, echte GUI- und vollständige Videoregressionen bestanden; finale Sichtabnahme
steht aus. Renderer, Positionierungsworkflow und freigegebene Bewegungen erhalten.
[Bestandsaufnahme, verbleibende Grenzen und Vergleichsexporte](docs/SCROLLTEXT-HTML-OPTIMIZATION.md).
Frühere Stände folgen unverändert.

---

# SpeedZoom: einstellbare Überblendung (28.10.2026)

Copyright (C) 2026 NanoTank.

Optional 0–20 Frames, standardmäßig 0 mit unverändertem bisherigen Renderpfad.
Presets setzen auf 0 zurück, individuelle Änderungen werden Custom.
Native und echte GUI-/Exportregressionen bestanden; endgültige visuelle Abnahme
steht aus. RIFE-/MLT-Patch und vorhandener WIP unverändert erhalten.
[Bedienung, technische Grenzen, Tests und Sichtvergleiche](docs/SPEEDZOOM-BLEND.md).
Die folgenden Abschnitte beschreiben frühere Stände.

---

# RIFE: präzise MLT-Frameauswahl (28.10.2026)

Copyright (C) 2026 NanoTank.

Der reguläre AppImage-Bauweg integriert nun einen verifizierten, separat gebauten
MLT-Core-Patch für den belegten Rampen-Doppler und zusätzliche Frame-Sprünge.
Keine Speed-/Interpolationsänderung oder neue Projektmigration. Ursprüngliche
SDK-Laufzeit und Reviewreferenzen bleiben erhalten; SpeedZoom/ScrollText unverändert.
[Ursache, Paketprüfung und bekannte Grenzen](docs/RIFE-QUALITY-PHASE-2.md),
[Build und Patchpflege](mlt-patches/README.md). Keine Veröffentlichung erfolgt.
Die folgenden Abschnitte dokumentieren die bisherigen Einzelstände.

---

# Gemeinsame ShotcutNanoTank-Integration (26.10.2026)

Copyright (C) 2026 NanoTank.

SpeedZoom, Fließtext Phase1C und RIFE SpeedRamp Phase3 einschließlich Cleanup
sind gemeinsam integriert. Freigegebene Renderer/Parameter/Bedienung bleiben
unverändert. Separate SDK-/Installations-/Paketpfade und ein gemeinsamer Qt-Test
prüfen das Zusammenwirken mit Undo/Redo, Save/Reopen, Videoexport und Audio.
[Prüfbelege, Paketstart und bekannte Einschränkungen](docs/NANOTANK-INTEGRATION.md).
Review-AppImage gebaut und Paket-/Launcherprüfung bestanden.
Start: `bash extensions/build/run-integration-review.sh` (standardmäßig leer,
eigene Anwendungsdaten, alte Videoausgabe für Kubuntu). Gemeinsame Abnahme offen.
RIFE benötigt weiterhin externe Binary/Modell, Host-Python/FFmpeg und Vulkan-GPU.
Die folgenden Abschnitte dokumentieren die bisherigen Einzelstände.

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
[Abschluss, technische Details und Grenzen](docs/SCROLLTEXT-PHASE-1C.md). Hashmanifest bezeichnet den
vor dem Abschlusscommit tatsächlich getesteten WIP auf 51a53d7. Alte Reviewbäume
und produktive Installation/Einstellungen unverändert. SpeedZoom und freigegebene
Schattenqualität unverändert. Kein Push, Merge oder Release beauftragt.
Folgende Einträge dokumentieren historische Zwischenstände.

---

# Aktuell: ScrollText Phase 1C mit verlängerbaren Timeline-Clips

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
[Ursache, Nachweise, Grenzen und Abnahme](docs/SCROLLTEXT-LENGTH-FIX.md). Ergebnisse/Manifest im Prüfbaum.
Alle bisherigen WIP-Dateien und alten isolierten Reviewbäume erhalten. SpeedZoom
und Schattenqualität unverändert. Jetzt zur manuellen Abnahme stoppen.
Keine neuen Commits/Pushes/Merges/Releases. Nachfolgende Einträge sind historisch.

---

# Aktuell: ScrollText Phase 1C – Schriftgrößenkorrektur zur Nachprüfung

Qt-Relativgrößen aus HTML-Überschriften/CSS überschrieben die gewählte Punktgröße.
Die gezielte Korrektur und ein echter 20/80/150-pt-UI-/Render-/Exporttest sind
abgeschlossen. Keine neuen Funktionen; Renderer, Schatten und SpeedZoom unverändert.

Neuer Prüfstand: `bash build/scrolltext-phase1c-fontsize/open-review.sh`.
[Ursache, Messwerte und Nachprüfung](docs/SCROLLTEXT-FONTSIZE-FIX.md).
Jetzt zur manuellen Nachprüfung stoppen. Kein Commit/Push/Merge/Release.

---

# Aktuell: ScrollText Phase 1C zur manuellen Abnahme

Vier Laufrichtungen, einzeiliger Rich-Text-Ticker, Endlosschleife mit Abstand
und mehrere sichtbare Kopien. Filmabspann-/Ticker-Preset erhalten den Text.
SDK-Build, native Suite 11/11, UI-/Projekt- und Videoexporttests bestanden.
Bisherige Projekte und Schattenqualität bleiben bytegleich erhalten.

Start: `bash build/scrolltext-phase1c/open-review.sh`.
[Abnahme und Nachweise](docs/SCROLLTEXT-PHASE-1C.md). Jetzt zur manuellen Prüfung
stoppen. SpeedZoom unverändert. 51a53d7 ist gepusht, Phase 1C bleibt lokaler WIP.
Kein Merge/Release. Die folgenden Einträge beschreiben frühere Entwicklungsstände.

---

# Aktuell: ScrollText Phase 1B / 1B.1 manuell abgenommen

NanoTank hat den aktuellen Rich-Text-/HTML-/Tempo-/Schattenstand am 25.10.2026
manuell abgenommen und den lokalen Commit beauftragt. Technische Nachweise und
Bedienung: [SCROLLTEXT-PHASE-1B1.md](docs/SCROLLTEXT-PHASE-1B1.md).
Prüfstand: `bash build/scrolltext-phase1b1/open-review.sh`.
Keine weiteren Funktionen beauftragt. SpeedZoom unverändert, kein Push/Merge/Release.
Die nachfolgenden Einträge beschreiben frühere Entwicklungsstände.

---

# Aktuell: ScrollText Phase 1B.1 – optionaler Textschatten

Nativer Schatten hinter der formatierten Schrift, standardmäßig aus; Farbe,
Deckkraft, Versatz und Blur in den Eigenschaften, inklusive Undo/Projektpersistenz.
SDK-Build, native Tests 10/10 und echter UI-/Exportlauf bestanden. Alte Phase-1A-/
1B-Projektexporte bleiben ohne Schatten bytegleich.

Start: `bash build/scrolltext-phase1b1/open-review.sh`.
[Abnahme und Nachweise](docs/SCROLLTEXT-PHASE-1B1.md). Jetzt zur manuellen
Prüfung stoppen. SpeedZoom und Zukunftsbacklog unverändert, kein Merge/Release.

---

# Aktuell: ScrollText Phase 1B zur manuellen Abnahme

Editierbare Rich-Text-Eigenschaften, HTML-Import/-Export, Tempo und Projekt-Undo
sind im isolierten Prüfstand umgesetzt. SDK-Build, native Suite 9/9 und
Phase-1B-/Phase-1A-End-to-End-Läufe bestanden. Bedienung, Nachweise und Grenzen:
[SCROLLTEXT-PHASE-1B.md](docs/SCROLLTEXT-PHASE-1B.md).

Start: `bash build/scrolltext-phase1b/open-review.sh`. Danach zur manuellen
Abnahme stoppen. SpeedZoom unverändert; kein Merge/Release. Freiformmasken,
Occlusion und Perspektive bleiben ausschließlich [Zukunftsplanung](docs/SCROLLTEXT-BACKLOG.md).
Die folgenden älteren Einträge beschreiben frühere Entwicklungsstände.

# RIFE Phase 3 – Framerate-Bugfix (26.10.2026)

Copyright (C) 2026 NanoTank.

Projekt-Schnittpunkte werden unabhängig vom Quellraster unterstützt; RIFE erhält
die Originalframes samt Kontext, nur die dichte Ausgabe wird bei Bedarf auf den
exakten Schnitt abgetastet, Audio dabei samplegenau als PCM. Begrenzte Quellanalyse
und bisheriger quellframe-genauer Pfad bleiben erhalten. VFR bleibt begrenzt.
Echte lange29,97-fps-MKV in25-fps-GUI, Export, Undo/Redo, Pitch und Wiedergabe
bestanden; sechs Quellframeraten und echte25-fps-GUI-Regression geprüft.
[Nachweise, Grenzen und Abnahme](docs/RIFE-FRAMERATE-FIX.md).
Start: `bash build/rife-framerate-review/open-review.sh`.
NanoTank hat Phase 3 mit echtem Videomaterial für den getesteten Workflow
abgenommen: Interpolation, Abbremsen/Beschleunigen, Tonhöhenkorrektur, automatische
Rampe und Clipverlängerung funktionieren. Bekannte Einschränkungen bleiben bestehen.
Die nachfolgenden Prüfstände sind historisch.

---

# NanoTank RIFE Phase 3 – automatische SpeedRamp

Copyright (C) 2026 NanoTank.

[Aktueller Bugfix: begrenzte MKV-Voranalyse statt Stillstand bei3%](docs/RIFE-RANGE-ANALYSIS-FIX.md).
Neuer isolierter Start: `bash build/rife-range-fix-review/open-review.sh`.

[Anleitung und Testbericht](docs/RIFE-PHASE-3.md): ausgewählten Quellausschnitt
interpolieren, native editierbare Speed-Forward-Kurve automatisch einrichten und
Clip mit einem Undo-Schritt vollständig verlängern. Beispiel4s/25fps,8×,20/25
Phasenframes →643 Frames/25,72s. Bestehender Cache bleibt verwendbar.
Start ausschließlich isoliert: `bash build/rife-phase3-review/open-review.sh`.
Manuelle Sicht-/Hörabnahme offen. Die nachfolgenden Phasenstände sind historisch.

---

# RIFE Interpolator Phase 1 (25.10.2026)

Copyright (C) 2026 NanoTank.

[Gemeinsame Testablage und Cleanup-Regeln](docs/TEST-CLEANUP.md): `test-work/`,
zentrale Besitz-/Lease-Verwaltung, Default-Cleanup nach Erfolg, Diagnose und
manuelle Abnahmen geschützt. Erste Bestandsbereinigung: 3,08 GiB frei.

[RIFE Phase 2 – GUI-Prüfstand](docs/RIFE-PHASE-2.md): Werkzeuge-Menü,
ausgewählter Timeline-Quellbereich, Faktoren2/4/8/16, Fortschritt/Abbruch,
persistente Dateien und Wiedergabelistenimport. Vollständiger GUI-Test bestanden;
manuelle Abnahme offen. Start: `bash build/rife-phase2-review/open-review.sh`.

[Progressive FFV1-Korrektur und vollständiger Rampentest](docs/RIFE-PROGRESSIVE-EXPORT.md):
beide Audio-Varianten mit 134 progressiven Frames/5,36 s über alle vier
Quellsekunden; verlustfreie Flagkorrektur im CLI-Pfad, unveränderte MLT-Binary.

Phase 1B: [gemeinsamer CLI-Aufruf für eigenen Clip/Ausschnitt, RIFE und MLT-Review](docs/RIFE-PHASE-1B.md).
[Echter 1080p-/25-fps-Test mit Test.mp4](docs/RIFE-PHASE-1B-REAL.md) technisch bestanden;
manuelle Sicht-/Hörabnahme offen.

Eigenständiger Offline-Prototyp: Ausschnitt mit konstant 2/4/8/16× RIFE verarbeiten,
Laufzeit erhalten, erhöhte Framerate in ProRes HQ/MOV, Audio standardmäßig kopieren.
Kein eigener Zeitfilter, keine GUI/Timeline-Automatik. Technischer MLT-Export mit
Shotcut 26.9.27 auch mit realem Material bestanden; manuelle Abnahme noch offen.
[Aufruf](prototypes/rife/README.md), [Ergebnisse und Grenzen](docs/RIFE-PHASE-1.md).
SpeedZoom und ScrollText unverändert. Folgende Einträge sind historisch.

---

# Aktuell: SpeedZoom P2 abgenommen, PR #3 zur Merge-Prüfung

NanoTank hat die Review-AppImage mit eigenen Clips erfolgreich abgenommen.
Keine weiteren Funktions-/Performanceänderungen. Fertige Quellen, Tests und
Dokumentation gehören in PR #3; Merge ausschließlich durch NanoTank auf GitHub.

Kubuntu: **Einstellungen → Player → „Alte Videoausgabe verwenden“** aktivieren
und Shotcut neu starten. Der Eintrag kann noch “Use Old Video Output” heißen.
Deutscher Katalog ist ladbar; neue SpeedZoom-Texte sind teilweise unübersetzt.
Bedienung, Prüfnachweise und Paketdaten: [USER-REVIEW.md](docs/USER-REVIEW.md).
Alle älteren Einträge darunter sind historisch.

---

# Aktuell: SpeedZoom-Reviewpaket bereit (24.10.2026)

**Neue Funktionen vor Performanceoptimierung.** Begonnene einfache Optimierungen
sind pixelidentisch abgeschlossen; weitere Performanceexperimente zurückgestellt.
Funktionale Regression und AppImage-Prüfung bestanden. Genaues Paket,
Prüfsumme, verbleibende Grenzen und isolierter Start:
[USER-REVIEW.md](docs/USER-REVIEW.md).

Clips überlappen → normale Eigenschaften → SpeedZoom. Keine Versionsauswahl;
gentle/reference/extreme und Custom, Werte frei editierbar. Kein Merge/Release.
Die folgenden Einträge sind historisch; aktuelle Testergebnisse stehen in STATUS.

---

# Aktuell: SpeedZoom ausschließlich mit freigegebenem AE-Warp (24.10.2026)

Clips überlappen → normale Übergangseigenschaften → **SpeedZoom**.
Keine Versionswahl. gentle/reference/extreme auswählen und Werte frei anpassen;
weitere Werte unter Advanced. Neue Übergänge starten mit reference.
Alte V1-Projekte werden zu Custom übernommen; die Bildwirkung ändert sich
bewusst. Der Hinweis im Panel und PRODUCT-VISION.md beschreiben diese Migration.

Native extreme-Bildwirkung ist visuell abgenommen. Referenz eingefroren,
UI/Migration gezielt geprüft. Erste Messung und begrenzter nächster Plan:
[AE-WARP-PERFORMANCE.md](docs/AE-WARP-PERFORMANCE.md). Noch keine größere
Optimierung oder volle CI/AppImage-Matrix dieser Phase.
Die folgenden älteren Bedien-/Buildberichte sind historisch.

---

# Aktuell: nativer AE-Warp-v2-Prüfstand (24.10.2026)

Offline-v2 ist visuell freigegeben. In den normalen SpeedZoom-Eigenschaften
**Style → AE Warp v2** wählen, dann gentle/reference/extreme; einzelne Werte
sind danach frei änderbar (Custom). Weitere Parameter unter Advanced.
Bestehende Projekte bleiben beim Legacy-Stil. Kein zusätzlicher Filter/Track.

Kleiner isolierter nativer Stand gebaut; große Matrix/AppImage noch ausstehend.
Vergleich: `build/ae-warp-native/index.html`. Details und tatsächliche
Testnachweise stehen am Anfang von STATUS.md und SESSION-HANDOFF.md.
Der folgende ältere P2-Text beschreibt Legacy, nicht die neue v2-Bildwirkung.

---

# NanoTank-Erweiterungen

Dieser Fork baut **ein gemeinsames Shotcut-Binary** mit nativen Erweiterungen.
Aktuelle Entwicklungsphase: **SpeedZoom P2** (zentrierter Zoom mit radialer Bildauflösung in Warp-Streaks).
Zusätzliche Kurven und Presets sind nicht implementiert.
Der vorhandene Übergang wird über die normalen Übergangseigenschaften bedient;
es gibt keinen zusätzlichen Filter-Workflow.

## Unter Kubuntu lokal bauen

Im Checkout des Forks:

```bash
extensions/build/local.sh --download
ctest --test-dir build/local --output-on-failure
python3 extensions/tests/render.py
python3 extensions/tests/application.py
extensions/build/run-local.sh
```

Das SDK-Skript lädt die festgelegten **Entwicklungspakete** herunter und entpackt
sie unter `.local-sdk/`. Es installiert keine Systempakete. Die vorhandenen
Host-Pakete müssen zu `build/kubuntu-26.04.lock.json` passen; insbesondere dürfen
private Qt-Header nicht mit einer anderen Qt-Laufzeit gemischt werden.
Inkrementelle Builds: `cmake --build build/local --parallel 6`, danach
`cmake --install build/local`. Konfiguration/Testprojekte liegen unter `appdata/`.

Der Anwendungstest verwendet Qt `offscreen`, betätigt die echten Eigenschaften-
Controls und Undo-Kommandos und prüft anschließend einen tatsächlich gerenderten
Export. Er muss außerhalb restriktiver Sandboxes laufen: Die Qt-/Audio-Anbindung
kann dort beim Projektwechsel blockieren. Ein frischer `.passed`-Marker ist
zwingend; der Exit-Code allein reicht wegen des Upstream-Watchdogs nicht aus.

## Eigene AppImage

Wir verwenden das **offizielle Shotcut-Buildimage**, die offizielle portable
Laufzeit und das AppDir-Layout aus `packaging/linux/appimage/appimage.yml`.
Unser aktueller Fork wird gegen die passenden SDK-/MLT-Header neu gebaut;
das alte Shotcut-Binary und die QML-Dateien der Laufzeitbasis werden ersetzt.
Die Quellen des Forks werden dabei nicht auf den Stand der Laufzeitbasis gesetzt.

```bash
# Docker muss verfügbar sein. Alle Builddaten bleiben im Checkout.
python3 extensions/build/prepare-appimage.py --download
IMAGE=$(python3 -c 'import json; print(json.load(open("extensions/build/appimage.lock.json"))["sdk_image"])')
docker pull "$IMAGE"
extensions/build/appimage.sh
```

Ergebnis: `out/Shotcut-NanoTank-<commit>-x86_64.AppImage`, SHA-256-Datei und
`nanotank-build.json`. Das Manifest enthält Commit, Dirty-Status, Eingabehashes
und die Quellenliste der Laufzeit. Keine Binärdatei wird in Git aufgenommen.
Die AppImage verwendet einen eigenen Datenbereich `shotcut-nanotank`; mit
`SHOTCUT_NANOTANK_APPDATA` lässt er sich explizit festlegen:

```bash
SHOTCUT_NANOTANK_APPDATA="$PWD/appdata/appimage-manual" out/Shotcut-NanoTank-*-x86_64.AppImage
```

Test ohne FUSE:

```bash
mkdir -p build/package-test
(cd build/package-test && ../../out/Shotcut-NanoTank-*-x86_64.AppImage --appimage-extract)
python3 extensions/tests/render.py --bundle build/package-test/squashfs-root/usr/bin
python3 extensions/tests/application.py --appdir build/package-test/squashfs-root
```

Nur eine gewünschte AppImage im Glob belassen oder den Dateinamen ausdrücklich
angeben. Normaler Mount-/Desktopstart und die Bedienung mit eigenen Testclips
sind zusätzliche lokale Abnahmeschritte.

## Bedienung von P2

1. Zwei Clips auf derselben Videospur überlappen.
2. Übergangsregion auswählen und ihre normalen Eigenschaften öffnen.
3. **SpeedZoom** auswählen, Zoomfaktor, Wechselpunkt und Motion Blur ändern.
4. Bei Bedarf auf Dissolve, Cut oder einen vorhandenen Wipe zurückwechseln.

P2 zoomt zum Bildwechsel hinein und danach wieder heraus. Motion Blur (Standard
60 %) begleitet die gesamte Zoombewegung über simulierte Belichtungspositionen
auf der echten P1-Kurve. Der aktuelle Zoomzustand bleibt der dominante Bildkern;
Samples verlassen weder Zoom-in- noch Zoom-out-Phase. Bei 0 % ist das
Bild pixelgenau P1; Zoomfaktor 1 bleibt scharf. Der separate
Audioübergang bleibt bestehen. SpeedZoom wird im GPU-Modus oder bei fehlendem
nativem Modul nicht zur Neuauswahl angeboten. Fehlende Module werden beim Öffnen
eines entsprechenden Projekts als Fehler erkannt.

## Automatischer Build und Pflege

`.github/workflows/nanotank-linux.yml` erstellt auf PRs nach `main` und bei
manuellem Start eine AppImage und prüft die gepackte Laufzeit. Nur nach bestandenen
Tests wird sie als Review-Artefakt hochgeladen. Es gibt keinen automatischen Merge,
kein automatisches Release und keine Übernahme neuer Upstream-Versionen.

`master` bleibt die Upstream-Spur. Upstream-Updates zunächst in einem eigenen
Integrationsbranch gegen `main` prüfen. Bei neuen ABI-Anforderungen SDK, portable
Laufzeit, MLT-Header und `appimage.lock.json` gemeinsam aktualisieren. Erst nach
Tests einen PR nach `main` stellen. Freigegebene AppImages separat als GitHub
Releases mit Prüfsummen und Buildmanifest archivieren; Actions-Artefakte laufen ab.

Details: [Architektur](docs/ARCHITECTURE.md), [PR-Review](docs/PR1-REVIEW.md),
[Entwicklungsstand](../STATUS.md).

## P2-Zusatzprüfungen

```bash
# Reproduzierbare visuelle Sequenzen mit der extrahierten eigenen AppImage
python3 extensions/tests/visual.py --bundle build/package-test/squashfs-root/usr/bin
# Decode + Transition ohne GPU-/Desktopausgabe; zusätzliche HD-/4K-Exporte
python3 extensions/tests/benchmark.py --bundle build/package-test/squashfs-root/usr/bin --exports
# Reiner RGBA-Kernel, JSON-Zeilen mit CPU-, Wandzeit und Prozess-RSS
build/local/extensions/extension_blur_image build/local/extensions --benchmark
```

Visuelle Testsequenzen und Vergleichsbild liegen unter `build/p2-visual/`.
Ein stark abweichender Bildinhalt bleibt trotz Blur als Schnitt wahrnehmbar;
es gibt keine implizite Überblendung. Konkrete Grenzen und Messwerte: `STATUS.md`.

Unter Linux setzt die Auftragsverwaltung die gewünschte Nice-Priorität direkt
im Kindprozess vor dem Rendererstart. Ein Host-`nice` wird nicht mit gebündelten
AppImage-Bibliotheken geladen. Der Anwendungstest führt echte normale und niedrig
priorisierte EncodeJobs durch JobQueue aus und vergleicht Video-/Audio-Prüfsummen.

Der visuelle Test enthält jetzt einen weißen Zoom-Marker: Alle 19 Frames der
ersten 25 % eines 3-s-/8x-Übergangs werden für Blur 0/60/100 % gespeichert.
`build/p2-visual/early-review.html` zeigt den frameweisen Vergleich;
`early-tracking.csv` enthält die Kernpositionen und P1-Abweichungen.

## Visuelle P2-Vergleiche

```bash
python3 extensions/tests/prepare-visual.py --download
python3 extensions/tests/visual.py --bundle build/package-test/squashfs-root/usr/bin
```

Synthetische Marker und echte Nacht-/Startplatzfotos, 3 Sekunden / 8x / 50 %,
Blur 0/60/100 %. `build/p2-visual/photographic/review.html` und die Videos zeigen
die Spurlänge und Richtung vor/nach dem Wechsel. Fotos sind hash-gepinnt und
liegen ausschließlich in ignorierten Testdaten; Quellen/Credits in
`tests/visual-media.json`. Keine Lichtstrahlen unabhängig vom Bildinhalt, kein
Crossfade. P1 bleibt bei Blur 0 bytegleich. Aktuelle Grenzen und Messwerte in STATUS.md.

Bei 100 % Motion Blur löst sich das Bild am Peak vollständig in räumlich
transportierte Streaks auf; ein lesbarer P1-Kern bleibt dort nicht erhalten.
Das ist Bildverarbeitung innerhalb des ausgewählten Clips, keine A/B-Überblendung.
Die frühe Geometrie und die zugrunde liegende P1-Zoomkurve bleiben erhalten.
