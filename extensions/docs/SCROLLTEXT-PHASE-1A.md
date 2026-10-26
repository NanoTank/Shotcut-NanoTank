# ScrollText – Phase 1A: minimale native End-to-End-Integration

Stand: 25.10.2026, `feature/scrolltext`. Phase 0 wurde durch NanoTank akzeptiert;
Phase 1A ausdrücklich beauftragt. Nach diesem Nachweis stoppen, Phase 1B erst nach
neuer Freigabe. Keine vollständige ScrollText-Abnahme oder AppImage-Abnahme.

## Umgesetzt

- Eigener Producer `nanotank_scrolltext` im bestehenden `libmltnanotank.so`,
  C-kompatible Registrierung, separater C++-Renderer. SpeedZoom-Quellen,
  Transition-UI, Presets und eingefrorene Referenz unverändert.
- QTextDocument/QPainter mit fest eingebautem mehrzeiligem UTF-8-HTML-Beispiel,
  weißer/gelber Schrift, Überschrift und Kursivschrift. Ein Durchlauf aufwärts,
  80 Projektpixel/s, Standarddauer aus Bildhöhe und tatsächlicher Texthöhe berechnet. Danach transparent;
  Daueränderung beeinflusst das Tempo nicht. Noch keine Parameterbedienung.
- Eigenständiger Eintrag unter Datei → Öffnen Andere → Generator → ScrollText
  und eigenes einfaches Eigenschaftenwidget. Kein Filterworkflow.
- Normale In-/Out-Punkte, XML-Serialisierung des eingebetteten HTML und der
  `scrolltext.version=1`, `.direction=up`, `.speed`-Properties. Keine externe
  Textdatei. `resource=<producer>` als Shotcuts üblicher Generator-Platzhalter;
  die Servicekennung steht separat in `mlt_service`. Kein falscher Relinkdialog.
- Absolute Quellzeit aus `mlt_producer_frame() * fps_den / fps_num`, am Frame
  eingefroren. Keine akkumulierte Animation und kein Neustart durch Cut-In.
- Transparenter Ausgabepuffer, Clipping am vollständigen Bildfenster, Qt-
  Premultiplied-RGBA → Straight-RGBA8888 vor MLT-Übergabe. Projektpixel-Layout
  bei 96 DPI, Ausgabeskalierung erst beim Zeichnen. Externe Dokumentressourcen
  über überschriebenes `loadResource()` verweigert.

## Qt- und MLT-Lebensdauer

Vorhandene Shotcut-QApplication wird verwendet und niemals vom Producer gelöscht.
Headless erzeugt der Producer bei Bedarf eine QApplication auf dem initialen
Linux-Prozessthread; ohne Display wird offscreen verwendet. Eine vorhandene reine
QCoreApplication wird abgelehnt. Die selbst erzeugte Anwendung wird bei
`mlt_factory_close()` aufgeräumt; Factory-Initialisierung/-Shutdown gehören auf
den Hauptthread. Bereits initialisierte Gui-Anwendung kann weiterverwendet werden.

Pro Producer ein QThread mit serieller QObject-Ausführung. Dokument, Layout-
Paintdevice und Cache entstehen/vergehen ausschließlich auf diesem Worker.
Synchrone Aufrufe benötigen keinen laufenden Hauptthread-Eventloop; Aufrufe vom
Worker selbst werden direkt ausgeführt. Keine MLT-Locks im Worker. Layoutcache
nach HTML und Projektbreite; keine Textur in vollständiger Dokumenthöhe.
Frame-Snapshots halten den Worker über shared_ptr bis zur letzten Bildanforderung
am Leben. Producer-Close führt MLT-Abbau aus und gibt die Producerstruktur frei;
Worker-Shutdown löscht das Dokument, beendet und joint den Thread.

Noch kein allgemeiner Thread-Stress-/Sanitizernachweis. Paralleles erstmaliges
Erzeugen einer QApplication durch andere MLT-Qt-Services ist kein unterstützter
Bootstrapweg: Initialisierung vor den Renderthreads auf dem Hauptthread halten.
Künftige UI-Änderungen benötigen einen gemeinsamen Service-/Snapshot-Vertrag;
MLTs nicht rekursiven Property-Mutex nicht um dessen eigene Getter legen.

## Tatsächlich ausgeführte Prüfungen

| Prüfung | Ergebnis |
|---|---|
| Inkrementeller Modul-/Shotcut-Build Host Qt 6.10.2 / MLT 7.36.1 | bestanden |
| Matching SDK-Build Qt 6.10.3 / gebündeltes MLT 7.41 | bestanden |
| Lokales CTest inklusive bestehender SpeedZoom-Tests | 9/9 bestanden, 3,39 s |
| Nativer ScrollText-Test im Host und gebündelter Laufzeit | bestanden |
| Transparenter Start/Schluss, sichtbares RGBA samt teiltransparenten Kanten | bestanden |
| Beliebige Seek-Reihenfolge, wiederholte Frames, Verlängerung | bytegleich |
| Echte MLT-Cuts mit In 25, Split 0–49/50–99, XML-Roundtrips | Phase bytegleich |
| Acht verzögerte Frames parallel nach Löschen/Ändern ihrer Quelle | bytegleich; sauberer Shutdown |
| Rationale Quellzeit 25000/1001 gegen 50000/1001 | bytegleich bei gleicher Zeit |
| Echter Shotcut-Dialog, eigenes Eigenschaftenwidget, zwei Videospuren | bestanden |
| Shotcut-Split, Trim-In 50→55→50 mit normaler Lücke, Save/Reopen | bestanden |
| Reale Vorschau in isolierter offscreen-Anwendung | Frameauslieferung nach Play/Seek bestätigt |
| Vollständiger Headless-Export des gespeicherten Shotcut-Projekts | 100 Frames, 320×180, 25 fps, FFV1/BGRA |
| Normaler EncodeJob über Shotcuts JobQueue und gebündeltes melt-7 | erfolgreich; dekodiertes Video bytegleich zum direkten Export |
| Bewegtes testsrc2-Hintergrundvideo und Stereo-Sinus/PCM | Startbild unverändert; Text sichtbar; PCM beider Exporte bytegleich zum Hintergrund |

Exportframe 50 besitzt 49.245 unveränderte Hintergrundpixel von 57.600;
keine opaque Ganzbildfläche. Einzelbild zusätzlich tatsächlich visuell angesehen.
Headless-Vorschautest verwendet ausschließlich im Test `SDL_AUDIODRIVER=dummy`;
das ersetzt keinen Hörtest oder manuelle Desktop-Vorschauabnahme. Alte Videoausgabe
bleibt für Kubuntu aktiviert. Neue Videoausgabe wurde nicht repariert.

Fehlgeschlagene Vorläufe: Testtarget zunächst mit C++11 statt C++17; erster
Property-Snapshot deadlockte durch doppelte Property-Mutex-Sperre (GDB eingegrenzt,
entfernt); ursprünglicher Audiovergleich hatte Mono/Stereo-Fixture-Mismatch
(auf explizites Stereo korrigiert). Erster UI-Trimtest übersah die eingefügte
Lücke, danach falscher Datei-Relink wegen Generator-Ressource; beides korrigiert.
Ein offscreen-Lauf ohne zugängliches PulseAudio lieferte keine Vorschauframes;
mit isoliertem Dummy-Audiotreiber bestanden. Diese Vorläufe gelten nicht als Erfolge.

Nicht ausgeführt: manuelle Benutzerabnahme, vollständige HD/4K-/FPS-Matrix,
1.000-Zeilen-Test, Font-Vollprüfung, Sanitizer/Valgrind, große Thread-/Lasttests,
AppImage-Bau oder -Paketprüfung, Remote-CI. Keine Performance-/Echtzeitbehauptung.

## Einstieg und lokale Prüfung

```bash
# Vorhandenen isolierten SDK-Prüfstand öffnen; produktive Einstellungen unberührt:
bash build/scrolltext-phase1a/open-review.sh
# Optional direkt das geprüfte Projekt öffnen:
bash build/scrolltext-phase1a/open-review.sh "$PWD/build/scrolltext-phase1a/shotcut.mlt"
# Wiederholung nach passendem SDK-Build, kein Download/keine Installation:
python3 extensions/tests/scrolltext_e2e.py --application
```

Im geöffneten Shotcut: eigenes Hintergrundvideo auf V1 legen, V2 anlegen,
Generate → ScrollText → Öffnen wählen und den Quellclip
auf V2 ziehen. Abspielen, nach Bedarf normal trimmen/teilen. Projekt normal
speichern/öffnen und über Exportieren exportieren. Die Standarddauer neuer Quellen umfasst den vollständigen Durchlauf einschließlich
eines transparenten Schlussframes.

Artefakte ignoriert unter `build/scrolltext-phase1a/`: `results.json`,
`native.log`, `application.log`, `appdata/shotcut-log.txt`, `shotcut.mlt`,
`shotcut.mlt.passed`, `shotcut.mlt.job.log`, `shotcut.mlt.queued.mkv`,
`export.mkv`, `frame50.png`, `build-manifest.json`, `open-review.sh`.
Der Reviewbaum `bundle/` verwendet unveränderte Dateien aus dem lokalen SDK über
Symlinks und ersetzt nur Shotcut/Modul; kein eigenständig verteilbares Paket.
Basiscommit `a46a595658803dada61dfd9d244f69c1f305417c` plus uncommittierter Phase-1A-
Quellstand; SHA-256 der geprüften Quell-/Binärdateien im Manifest. Keine neue
AppImage und keine produktive Installation geändert. Quellen, Tests und Dokumentation
werden nach dem technischen Abschluss auf ausdrücklichen Folgeauftrag gemeinsam
lokal committiert; kein Push/Merge/Release. Das Manifest bezeichnet weiterhin
den tatsächlich getesteten damaligen WIP auf Basis des Phase-0-Commits.

## Dateien und Übergabe für Phase 1B

Kern: `extensions/mlt/scrolltext/producer_scrolltext.cpp`, `mlt/factory.c`,
`extensions/CMakeLists.txt`. UI: `extensions/scrolltext/scrolltextproducerwidget.*`,
`src/openotherdialog.cpp`, `MainWindow::loadProducerWidget()`. Tests:
`extensions/tests/scrolltext.cpp`, `scrolltext_selftest.cpp`, `scrolltext_e2e.py`;
abgeschalteter Testhook in `src/main.cpp` nur bei Extensions-Testbuild.

Nach neuer Freigabe: zuerst bearbeitbaren Zustands-/Undo-Vertrag und Renderer-
Snapshots erweitern; dann WYSIWYG auf bestehendem RichText-Kern, HTML-Import/
Export mit Offline-Ressourcenregeln, alle Richtungen, Loop/Gap und Warnungen.
Eigene Region/Balken und Daueranpassung später auf derselben Engine. UI-Texte sind
mit tr() vorbereitet, neue deutsche Katalogeinträge noch offen. Keine Änderungen
an SpeedZoom. Phase-0-Architektur bleibt als historische Entscheidungsgrundlage
unverändert; dieser Bericht konkretisiert ausschließlich den geprüften Phase-1A-Stand.

## Korrektur der manuellen Abnahme: Generate-Menü (25.10.2026)

Ursache: Die ursprüngliche Integration registrierte ScrollText ausschließlich im
OpenOtherDialog. `MainWindow::setupOpenOtherMenu()` baut das heutige Generate-Menü
separat auf; dort fehlten Aktion und Aufruf. Der Launcher startete bereits das
isolierte SDK-Binary, nicht die produktive Installation. Ein bloßer Neubau hätte
die fehlende Registrierung nicht behoben.

ScrollText wird jetzt bei verfügbarem `nanotank_scrolltext`-Service sowohl im
Generate-Menü als auch im Generate-Werkzeugleistenmenü eingetragen. Die Aktion
öffnet das eigene Generatorwidget über den üblichen Shotcut-Dialog. „Öffnen“ lädt
den Beispielabspann in den Quellmonitor; von dort kann er auf V2 gezogen werden.

Tatsächlich geprüft: inkrementeller SDK-Build erfolgreich; anschließend
`python3 extensions/tests/scrolltext_e2e.py --application` erfolgreich. Der echte
Qt-Anwendungstest öffnet das Generate-QMenu, prüft Sichtbarkeit, Aktivierung und
Aktionsgeometrie, sendet Maus-Press/Release auf ScrollText und auf „Öffnen“ und
prüft den nativen Producer im Quellmonitor. Dieselbe Quelle wird auf die obere
Videospur gesetzt, geteilt, getrimmt, gespeichert und neu geöffnet. Vorschau und
100-Frame-EncodeJob/Headless-Export bestanden, Video bytegleich und Hintergrund-PCM
unverändert. Der Timeline-Teil verwendet Modellaufrufe; ein tatsächlicher
Drag-and-drop-Mausablauf wurde nicht automatisiert. UI-Test weiterhin offscreen,
keine vorweggenommene manuelle Desktop-Abnahme.

Ein erster Lauf mit wiederverwendeten Test-Appdaten endete ohne Erfolgsmarker;
kein bestandener Test. Der Treiber verwendet nun pro Lauf frische Appdaten.
Der nachfolgende vollständige Lauf hat einen frischen Erfolgsmarker erzeugt.
Launcher und Hashmanifest werden jetzt vom erfolgreichen Testlauf aktualisiert;
Bundle-Binary und SDK-Binary werden per SHA-256 verglichen. Aktuelle Quellen und
Binärhashes stehen in `build/scrolltext-phase1a/build-manifest.json`. Ältere
Manifestangaben weiter oben beschreiben den ursprünglichen Stand.
SpeedZoom unverändert, keine Phase 1B, kein Merge/Release.

## Standarddauer des vollständigen Beispielabspanns (25.10.2026)

NanoTank bestätigt die grundsätzliche manuelle Phase-1A-Abnahme: HTML korrekt,
flüssiger Lauf von unten nach oben. Die feste 30-s-Dauer konnte den Schluss
abschneiden. Neue Quellen erhalten jetzt die Dauer aus dem identischen
QTextDocument-Layout wie der Renderer (Projektbreite, 96 DPI, tatsächliche
HTML-Höhe). Berechnung: `out = ceil((Bildhöhe + Texthöhe) / 80 * fps)`,
`length = out + 1`, da Out inklusive ist. Damit ist das letzte Frame bereits
vollständig transparent. Scrollgeschwindigkeit und zeitabhängiger Zeichenpfad
bleiben unverändert. Manuelle Verlängerung startet den Text nicht erneut;
vorhandene gespeicherte Clipgrenzen werden nicht nachträglich umgeschrieben.

Tatsächlich ausgeführt: isolierter SDK-Build und anschließend erneut
`python3 extensions/tests/scrolltext_e2e.py --application`, beide bestanden.
Der ergänzte native Dauertest misst das HTML unabhängig mit QTextDocument,
prüft die Framedauer, sichtbare Schlusszeile kurz vor Abschluss und vollständig
transparente Ausgabe am Ende sowie an mehreren späteren Zeitpunkten nach
Verlängerung um 250 Frames. Sichtbares mittleres Bild bleibt bytegleich,
auch nach XML-Speichern/Öffnen. Geprüfte Projektformate (Ausgabestichproben
320×180, kein vollständiger 4K-Export):

| Projektformat | Texthöhe | Standardlänge |
|---|---:|---:|
| 1920×1080, 25 fps | 411 px | 467 Frames / 18,68 s |
| 3840×2160, 25 fps | 411 px | 805 Frames / 32,20 s |
| 320×180, 25 fps | 873 px durch Umbruch | 331 Frames / 13,24 s |
| 1080×1920, 30000/1001 fps | 411 px | 875 Frames |

Texthöhen sind Messwerte der gebündelten Testlaufzeit und ihrer Fonts; die
Produktionsberechnung verwendet stets das tatsächliche Layout. Menü-/Quellmonitor-
UI-Test und bestehender 100-Frame-Queue-/Direktexport ebenfalls bestanden, Video
bytegleich und Hintergrund-PCM unverändert. Bundle und Manifest aktualisiert.
Für die erneute manuelle Kontrolle eine neue Quelle über Generate → ScrollText
anlegen. Keine Phase 1B, SpeedZoom unverändert.
