# Zwischenbericht zur Performance und Stabilität von Shotcut-NanoTank

Copyright (C) 2026 NanoTank.

Diagnose am 3. Dezember 2026 auf `feature/performance-stability` ab
`6db0798c`. Der Ausgangscheckout war sauber. `main` und der lokal
vorliegende Stand `origin/main` zeigten auf denselben Commit. Der Origin ist
`git@github.com:NanoTank/Shotcut-NanoTank.git`. Die Änderungen beschränken sich auf Diagnoseinstrumentierung,
Testwerkzeuge und diese Dokumentation.

## Zusammenfassung

**Priorität haben stabile, framegenaue Eingriffe bei pausierter Timeline.**
Die 4K-Messmatrix zeigt die steilen Öffnungs- und Undo-Kosten auch in
offiziellem Shotcut. Der geprüfte master zeigt keinen konsistenten
Skalierungsvorteil. Empfohlen ist, den bereits integrierten stabilen
Shotcut-Stand beizubehalten und die nachgewiesenen Probleme gezielt zu
beheben.

- **Stabilität:** ASan hat beim Undo einer Ripple-Löschung einen
  Heap-use-after-free im MLT-Read-ahead-Thread nachgewiesen. Die konkrete
  schreibende Editoroperation innerhalb des Undo und die Reichweite auf
  neuerer offizieller MLT-Runtime sind offen.
- **Bedienbarkeit:** Bei 500 gleichartigen 4K-Clips dauern Öffnungen in
  allen drei Varianten rund 21–23 s. Im 1.000-Clip-Fall erreicht der
  Undo-P95 mehrere Sekunden. Vier pausierte 40-Minuten-Läufe zeigen
  zudem steigende Split-Zeiten und einen deutlich höheren Speicherbedarf
  bei 2160p.
- **Arbeitsstand:** Diagnoseinstrumentierung und Werkzeuge liegen im
  lokalen Arbeitsbaum. Die Untersuchungen sind auf Anweisung unterbrochen.
  Dieser Zwischenbericht fasst vorhandene Daten zusammen.

## Phase 0 und Entscheidung zur Upstream-Basis

**Die stabile Quellbasis beibehalten und gezielte Korrekturen prüfen.**
Die lokale Historie enthält `a95318e778bb1552118c0e7087012b24cae7bddc`
seit Merge `02e5c8f9`. Der Merge-Base zwischen `main` und dem offiziellen
Tag ist genau dessen Commit. Ein erneuter Merge desselben Releases hätte
keinen Quellcodegewinn. Die AppImage-Lockdatei referenziert einen früheren
Anker `34dde4fc` für die Paketpipeline sowie das portable Laufzeitarchiv
v26.9.27. Quelle, Runtime und MLT-Overlay sind separat zu qualifizieren.

Das offizielle Repository wurde separat mit Tags und `master` abgerufen.
Der höchste stabile Tag war v26.11.15. Der abgerufene `master` endete
bei `bdf31cfb8684b77ac07185d523d9ca51cfd89403`, 33 Commits nach dem Tag.
Der offizielle Linux-AppImage-Download wurde gegen die veröffentlichte
SHA-256 geprüft. [Release](https://github.com/mltframework/shotcut/releases/tag/v26.11.15)
· [Linux-Assets](https://github.com/mltframework/shotcut/releases/expanded_assets/v26.11.15)
· [Offizieller Vergleich](https://github.com/mltframework/shotcut/compare/v26.11.15...bdf31cfb8684b77ac07185d523d9ca51cfd89403)

| Variante | Anwendungsquelle | Qt | MLT | FFmpeg |
| --- | --- | --- | --- | --- |
| A · NanoTank | `6db0798c`, Shotcut 26.11.15 | 6.10.3 | `0926a75`, gepinnter Kern mit Timeremap-Overlay und Erweiterungsmodulen | `c867e13`, n9.0.2-12 |
| B · offiziell stabil | `a95318e`, Original-Linux-AppImage und instrumentierter Nachbau | 6.10.3 | `2a51ed9`, v7.42.0-61 | `d838f9f`, n9.0.2-57 |
| C · offiziell master | `bdf31cfb`, separater SDK-Build | 6.10.3 | Laufzeit von B | Laufzeit von B |

Die Varianten verwenden dieselben synthetischen Eingaben und getrennte
Programmkonfigurationen. B und C laufen mit derselben Linux-Runtime, um
den Effekt der Shotcut-Quelländerungen einzugrenzen. Sie teilen RNNoise
`70f1d25` und whisper.cpp v1.8.3 mit A. Der C-Build benötigt für den
Timeline-Test keinen lokalen llama-Server. Ein Vergleich A gegen B
umfasst sowohl Code als auch Unterschiede in MLT und FFmpeg. Er kann
diese beiden Ursachen allein nicht auseinanderhalten.

### Bereits integrierte Korrekturen

- Gleichspuriges Ziehen und Clip-Layout wurden vor dem Tag in `7cefca4d`
  optimiert. `Track.applyClipLayout()` berechnet die aufsummierten
  Positionen einmal pro eingeplantem Layoutlauf. `fc0d2774` korrigiert
  einen Absturz bei der Bewegung hinter eine Transition und `ea0a7517`
  einen Absturz beim Umordnen von Mix-Transitions während der Wiedergabe.
- `0d30d391` verbessert Snapping an Playhead und Marker bei geringem Zoom.
  `c49caa48` und `a82c60a5` betreffen den Spurwechsel und die folgenden
  Clips. `2deb5ca2` behandelt Kopieren und Einfügen mehrerer Dissolves.
  Der Merge-Base-Nachweis bestätigt diese offiziellen Quellkorrekturen.
- Die 30 Commits zwischen Lock-Anker und Release umfassen außerdem
  `134ec2fe` für Windows UI Automation, `835dc9fe` und `2a1caf5b` für
  Zoom-Sync und Clipdarstellung, `360b5a50` für Tastaturbelegung und
  `2ef710ef` mit `2f85cdff` sowie `05553481` für den Audio-Assistenten.
  Der UI-Automation-Pfad betrifft den gemeldeten Linux-Fall nicht direkt.
- Die übrigen Änderungen betreffen Export und B-Frames
  (`b67ea656`, `c560a94a`), Untertitel und Filter
  (`1429e92f`, `7743617c`, `7a025adb`, `53f89cf7`, `f291f3f2`),
  Overlay- und Tooltipkorrekturen samt Reverts
  (`3b10bbdc`, `22363a15`, `ccc664bf`, `cadf3a6b`, `27e0c04d`),
  Markersuche (`4f72e928`), QML-Formatierung (`d46d92ce`),
  Windows-Build und Übersetzungen sowie die Filter-Skill-Dokumentation.
  Der Release enthält auch Korrekturen für Konvertierungsdialoge beim Drop,
  AppImage-Dateidialoge und bestimmte Hardwaredecoder-Konfigurationen.
  Diese Szenarien wurden in der Messmatrix nicht gezielt ausgelöst.
  [Offizielle Release-Notizen](https://github.com/mltframework/shotcut/releases/tag/v26.11.15)

### Unveröffentlichte Änderungen

- `94badff5` beschränkt Delete und Backspace auf die fokussierte Timeline.
  Der Fix betrifft versehentliches Löschen bei anderem Fokus. Er ist
  klein und nach einer Prüfung der NanoTank-Tastaturzuordnungen als
  eigenständige Übernahme geeignet.
- `4bff50eb` ändert die GPU-Pipeline für die Proxy-Erzeugung. Geändert
  werden dafür unter anderem ProxyManager, FFmpeg-Job und Exportdock.
  Der ruhende Originalmedien-Editierpfad profitiert davon voraussichtlich
  kaum. Konflikte sind bei Exportvorabprüfung, Stream-Copy und
  Multi-Audio-Routing möglich.
- `0503cb3e`, `3a990be7` und `bdf31cfb` betreffen Keyframe-Loops,
  Ghost-Display und bedingtes Canvas-Painting im **Keyframes**-Viewport.
  Der letzte Commit verändert weder die Clip-Repeater noch den
  Wellenform-Worker. Ein späterer Import muss RIFE-/SpeedRamp-Keyframes,
  Undo und Zoom-Sync abdecken. `63c7e551` und `7f7fab38` sind
  der frühere Loop-Versuch mit Revert. `95cc8e22` stellt den
  Playhead-Schatten wieder her. `2eba56a7` korrigiert die Lage von
  Filter-Overlays beim Wiederladen im Zoom. `7162e336` ändert die
  Bedienbarkeit der Lautstärkeanzeige.
- `05bda753` und der Großteil der folgenden Commits führen das
  Coproducer-Dock und verwandte UI, Modellverwaltung, Projektinspektion,
  optionale Anbieter und den lokalen Server-Lebenszyklus ein
  (`0f7a3bf5`, `bbd63239`, `1c04e1a6`, `9ee02742`, `285295c0`,
  `3ed80e53`, `8f19df2d`, `9ab94ea1`, `b85e7ae0`, `314905e6`,
  `02f13cb1`, `156f126c`, `64d31c9f`, `5c5045c0`, `89206cd2`,
  `ed6f0378`, `ab2ad32c`). Die Buildänderungen `76c63857` und
  `a4f36dee` betreffen Server- und Whisper-Pakete unter Windows.
  Linux-Qt, MLT und FFmpeg wurden in diesem Quellbereich nicht neu
  gepinnt. Das Linux-Buildskript ergänzt optional llama.cpp.
- `e0474394` vereinheitlicht Clipnamen und die Anzeige verschachtelter
  Projekte in Timeline, Playlist und Projektinspektion. Das berührt die
  Namensdarstellung von Timewarp-Clips, stellt aber keine allgemeine
  Timeline-Beschleunigung dar. `8c082ee2` und `198a9f66` ändern
  Handbuchhinweis und Ignore-Regeln.
  [Commits seit dem stabilen Tag](https://github.com/mltframework/shotcut/compare/v26.11.15...bdf31cfb8684b77ac07185d523d9ca51cfd89403)

| Option | Bewertung |
| --- | --- |
| Neueste stabile Quelle übernehmen | Bereits integriert. Eine getrennte Neubewertung der offiziellen stabilen Bibliotheken ist sinnvoll, insbesondere des Avformat-Pfads. Vor einer Übernahme müssen die Timeremap-Overlay-Verträge und Paket-Regressionen bestehen. |
| Aktuellen master übernehmen | Der geprüfte Diff bietet keinen klaren Fix für die gemeldete Clipanzahl-Skalierung und erweitert Build, UI, Netzwerk- und Helferprozesse. Der zusätzliche Wartungsaufwand ist für diese Diagnose nicht gerechtfertigt. |
| Einzelne Korrekturen übernehmen | Fokus-Fix `94badff5` bei passendem Repro. Keyframes- oder Proxy-Commits nur bei einem dazugehörigen Anwendungsfall und abgedeckten Erweiterungstests. |
| Auf stabiler Basis gezielt optimieren | Empfohlen. Repros und Benchmarks zuerst sichern, Änderungen klein halten und allgemein gültige Fixes so gestalten, dass sie auch auf unverändertem Upstream testbar bleiben. |

Die Konfliktflächen sind `TimelineDock`, `MultitrackModel`, Timeline-QML,
`timelinecommands.cpp`, Player/Export und die MLT-Paketierung.
Die Regressionen müssen SpeedRamp-Time-Mapping und Keyframes,
Foto-Blitz-Anker, Kapitelmarker und Split/Lift, Multi-Audio-Routing bei
Wiedergabe und Export, RNNoise und Frame-Kadenzerkennung einschließlich
VFR/Rundung und Projekt-Roundtrip abdecken. Eine neue MLT-Runtime ist als
eigene Änderung mit diesen Tests zu behandeln.

## Versuchsaufbau und Wiederholung

`timeline_diagnostics.py` verwendet den zentralen Workspace-Registry-Pfad
`test-work/timeline/`. Erfolg räumt temporäre Medien auf. Auswertungen
liegen unter `test-work/reports/<Lauf-ID>/`. Abgebrochene und fehlgeschlagene
Läufe haben getrennte Zustände. Die Runner verwenden synthetisches Video und
Sinuston, private Medien sind entbehrlich.

- Kurze Matrix mit 10, 50, 100, 250, 500 und 1.000 Clips. Video- und
  Audiospuren sind vorhanden. `shared` hält den Ressourcenpfad gleich,
  erstellt aber separate Parent-Producer wie ein regulärer Split.
  `files` variiert Pfad und Dateihash bei identischer Bild- und Tonfolge.
  `shared-parent` erzeugt bewusst zusätzliche Cuts auf denselben
  Parent-Producern für die Undo-Diagnose.
- Der lange Fall erzeugt eine ungefähr 40 Minuten lange MP4-Quelle mit
  wiederholtem kurzen synthetischen Segment und AAC-Ton. Bildrate und
  Projektmodus sind auf 25 fps ausgelegt. Wiederholte GOPs und die sehr
  geringe Bildentropie begrenzen die Übertragbarkeit auf reale Kameraformate.
  Ein echter Split je 295 Projektframes lässt die Clips und die Undo-Historie
  kontinuierlich wachsen. Alle zehn Schnitte entstehen Ressourcenmessung,
  Pilot-Split bei einem festen Frame und optional eine Snapshot-Datei.
  Ein frischer Prozess öffnet jeden ausgewählten Zwischenstand mit separaten
  App-Daten. Der Test bleibt bei pausierter Wiedergabe. Er respektiert die
  Einstellung zum Undo-Limit. Auf dem leeren Profil sind es 50 Kommandos.
- Gemessen werden synchrone Dispatch-Zeit, bei Undo-Kommandos die Zeit bis
  `QUndoStack::indexChanged`, und die größte Lücke eines 10-ms-GUI-Timers.
  Das Beobachtungsfenster enthält die eingestellte Verweilzeit. Es ist
  deshalb keine Eingabe-zu-Pixel-Latenz. Scrollen wird nur bei positiver
  Scrollspanne geprüft. Seek und Wiedergabe messen die Aufrufpfade.
  Der Xvfb-Test am Original-AppImage nutzt echte Eingaben und prüft
  die gekürzten Roundtrips anhand der geschriebenen XML-Datei.
- CPU ist auf einen logischen Kern normiert, Werte über 100 % sind bei
  mehreren Threads möglich. Linux-RSS und Threadzahl werden in 100-ms-
  Intervallen erfasst. Bei den langen Checkpoints kommen sichtbare
  MLT-Parents/Cuts, Ressourcenzahl und offene Deskriptoren hinzu. Eine
  Stichprobe der aktiven Qt-Pool-Threads erfasst unter anderem
  Wellenformarbeit. QML-Thumbnailarbeit kann auch bei Poolstand null laufen.
- Frische App-Daten und Öffnen einer identischen Projektkopie im laufenden
  Prozess unterscheiden Anwendungscaches. Die Dateien werden zuvor
  generiert. Der Linux-Dateicache wird nicht geleert. Der `--wait-ms`-Faktor
  lässt Hintergrundarbeit abklingen, garantiert aber allein keinen
  abgeschlossenen Thumbnail-Batch.
- Das Hauptprotokoll läuft unter Qt Offscreen, der Eingabevergleich unter
  isoliertem Xvfb mit Software-OpenGL. KDE/Wayland und GPU-Zähler sind
  damit noch nicht charakterisiert. Die Messreihen teilweise überlappender
  Diagnoseprozesse sind als Ausgangsmessungen zu lesen. Für kleine
  Variantendifferenzen sind serielle Wiederholungen nötig.

Beispiel mit einem instrumentierten, gestagten Programm und einem
extrahierten AppImage. `--bundle` zeigt auf dessen `usr/bin` mit
Bibliotheken und Plugins.

```bash
python3 extensions/tests/timeline_diagnostics.py \
  --executable "$DIAG_BINARY" --bundle "$PORTABLE_RUNTIME" \
  --clips 10 50 100 250 500 1000 --resolution 2160 --tracks 4 \
  --sources shared files --repeats 8 --timeout 280

python3 extensions/tests/timeline_diagnostics.py \
  --executable "$DIAG_BINARY" --bundle "$PORTABLE_RUNTIME" \
  --clips 100 --resolution 1080 2160 --tracks 2 4 12 --wait-ms 0 3000 --runs 3

python3 extensions/tests/timeline_diagnostics.py \
  --executable "$DIAG_BINARY" --bundle "$PORTABLE_RUNTIME" \
  --long-cuts 200 --resolution 1080 2160 --codec h264 h265 \
  --fresh-checkpoints {10..200..10} --timeout 180

python3 extensions/tests/timeline_diagnostics.py \
  --executable "$DIAG_BINARY" --bundle "$PORTABLE_RUNTIME" \
  --clips 100 --resolution 1080 --stress 220 --seed 20261203 --dwell-ms 5

python3 extensions/tests/timeline_stock.py \
  --executable "$APPDIR/AppRun" --clips 10 100 500 --resolution 2160
```

Der SDK-Helfer `extensions/build/timeline-diagnostics-sdk.sh` akzeptiert
`fork`, `stable` und `master` und optional `address` oder `undefined`.
Er läuft im gleichen gepinnten Docker-SDK wie der AppImage-Build. Der
vorbereitete SDK-MLT-Header und das pkg-config-Staging stammen aus der
normalen Buildpipeline. Für offiziell stabile Quelle und master zunächst
die geprüften Git-Revisionsstände per `git archive` nach
`build/timeline-diagnostics/upstream/stable` bzw. `master` auspacken.
Der Helfer fügt nur den Diagnoseeinstieg und gegebenenfalls den
QML-Objektnamen für die Scrollmessung hinzu. Die Laufzeit wird beim Start
gewählt. Die Produktivkonfiguration bleibt außerhalb dieser Testpfade.

Der optionale Decoder-Probe zählt externe Aufrufe von
`avcodec_alloc_context3` und `avcodec_free_context` über einen Linux-Preload.
Das Delta ist eine Prozesszahl einschließlich temporärer Probe- und
Audio-Kontexte. Es misst keine exakten Cachegrößen und zählt keine rein
intern aufgelösten Bibliotheksaufrufe. Probe-Zahlen getrennt von
Latenz-Baselines auswerten.

```bash
cc -std=c17 -O2 -shared -fPIC extensions/tests/timeline_codec_probe.c \
  -o build/timeline-diagnostics/codec-probe.so -ldl -pthread
```

Für nachfolgende Core-Dump-Diagnosen die passende Binärdatei vor einem
Neuaufbau erhalten. Nur den konkreten synthetischen Testprozess über
`coredumpctl` wählen. `gdb -nx -batch -ex 'thread apply all bt' BIN CORE`
liefert Threads und Symbolnamen. Roh-Dumps und Logs können Pfade enthalten
und bleiben im isolierten, ignorierten Arbeitsbereich.

## Architektur und erste Befunde

| Pfad | Beobachtung | Auswirkung und Prüfung |
| --- | --- | --- |
| `src/qml/views/timeline/timeline.qml`, `Track.qml`, `Clip.qml` | Track- und Clip-Repeater halten auch Instanzen außerhalb der sichtbaren Fläche. Elision und Loader sparen einen Teil der Grafik- und Thumbnailarbeit. `applyClipLayout()` läuft zusammengefasst, traversiert aber beide Male alle Zeilen der betroffenen Spur. | Objekt- und Binding-Kosten wachsen mit Clips und Blanks. Zoom und Scrollen können sichtbarkeitsabhängige Bindings vieler Delegates auslösen. Zuerst QML-Profil pro Clip/Blank erstellen, dann Viewport-Materialisierung mit Randpuffer prüfen. |
| `Track.js::snapClip()` und `timeline.qml::onCheckSnap` | Pro Drag-Update lineare Suche über die Delegate-Listen der Spuren, bis je Spur ein Treffer gefunden ist. Pixelgrenzen und Zoom bestimmen die Nähe. | Entkoppelte, sortierte Schnittkanten-Abfrage wäre ein gezielter Ansatz, wenn das Mausprofil Snap als Hotspot bestätigt. Reihenfolge und Priorität der Snap-Kandidaten müssen erhalten bleiben. |
| `MultitrackModel::data()`, `getClipInfo()`, `findClipByUuid()` | Rollen greifen wiederholt über MLT-Track, Playlist und ClipInfo auf dieselbe Zeile zu. Die UUID-Auflösung scannt Spuren und Cuts. | Bei Modell-/Delegate-Neuaufbau steigt MLT-Aufwand mit der Zeilenzahl. `dataChanged` ist häufig rollenspezifisch. Der volle Reset ist in `load()` und `reload()` nachgewiesen. Einen Rollencache oder `multiData()` erst nach einem Profil und mit Invalidierungsvertrag einführen. |
| `TimelineDock::moveClip()` und `onClipMoved()` | Prüfung und eigentlicher Undo-Commit liegen auf beiden Seiten einer queued Qt-Verbindung. Der spätere Slot liest die aktuelle Auswahl und sucht daraus den ursprünglichen Clip. | Zwischendurch veränderte Auswahl oder Zeilen sind eine Hypothese. Bei Repro stabile Clip-ID, Quell- und Zielspur, Koordinaten und Auswahl am Signal und am Slot erfassen. |
| `AudioLevelsTask::start()`, `run()`, `closeAll()` | Die Task-Liste dedupliziert laufende Arbeit nach Ressource und Audioindex. Der Worker verwendet aber `m_producers` und `m_isCanceled` auch außerhalb des Mutex, unter dem andere Threads sie ändern. QObject-Empfänger sind rohe Zeiger. | Konkreter statischer Race-/Lifetime-Befund. Eine Zuordnung zu den gemeldeten CTDs erfordert einen passenden Stack, TSan oder einen reproduzierbaren Crash. Task-Abbruch und verspätete Ergebnisse beim Projektwechsel gezielt prüfen. |
| `ThumbnailProvider::requestImage()`, `Database::getThumbnail()` | Cache nach Quelle/Hash und Quellzeit. Bei Miss erzeugt der asynchrone Provider einen Producer und fordert ein decodiertes Bild an. | Auch pausierte Schnitte, Zoom und Scrollen können neue Thumbnail-Frames anfordern. Videoauflösung wirkt sich über Decoder-, Frame- und Konvertierungskosten aus. Ein kontrollierter Vergleich mit kaltem und warmem Thumbnail-Cache quantifiziert den Anteil. |
| `MultitrackModel::splitClip()`, `Timeline::SplitCommand`, `UndoHelper` | Ein Split kopiert den Producer über XML und vergibt eine eigene UUID. `SplitCommand` nimmt Vorher-/Nachher-Zustände der betroffenen Spur auf. Ripple-Wege können ganze Track-XML-Snapshots wiederherstellen. | Der gleiche Dateipfad genügt nicht zum Teilen aller Producentzustände. Clip- und Undo-Kosten wachsen auch bei nur einer Datei. Die MLT-Decoder- und Frame-Caches sind dabei separat zu betrachten. |
| `Controller::updateAvformatCaching()`, gepinntes MLT `producer_avformat.c` | Der Cache für Avformat-Zustand ist servicebezogen. MLT hält Audio-/Videokontexte, Puffer und getrennte Frame-Caches im privaten Producer-Zustand. Shotcut setzt die Kapazität aus Qt-Pool und Spurzahl. | Ein Timeline-Parent ist kein dauerhaft offener Decoder. Kontextlebensdauer, Cache-Eviction und Decoderthreads erklären mögliche RSS-Schwankungen bei gleicher Clipzahl. Eine indexierte oder gepoolte Lösung muss Seeks und unabhängige Filterzustände bewahren. |
| `MainWindow::onAutosaveTimeout()`, `doAutosave()`, `Controller::saveXML()` | Periodischer 60-s-Timer, bei Dirty ein QtConcurrent-Job. Der XML-Pfad serialisiert unter einem Mutex und verbindet einen XML-Consumer mit dem Live-Service. | Der zuletzt vorgenommene Edit kann vor dem nächsten Autosave verloren gehen. Untersuchen, ob Workerzugriff mit Timeline-Mutationen überlappt oder manuelles Speichern am Mutex wartet. Kein Crash aus diesem Pfad bestätigt. |

### Audio-Drag und Absturzstatus

`Clip.qml` merkt auf Press Ursprungsspur, Zeile und X. Der bewegte Delegate
kann bei Spurwechsel umgehängt werden. `Track.qml::onMoved` wandelt das
aktuelle X über `Math.round(clip.x / timeScale)` in den Ziel-Frame um.
Darauf folgen die C++-Validierung und der queued Commit. `Timeline.qml`
verschiebt beim Auto-Scrollen zugleich `contentX` und das Drag-Item.
Der Timer stoppt links bei 0. Der Release-Pfad für reguläre Moves muss
separat vom Pfad `onClipDropped` darauf geprüft werden, ob er nach
erfolgreicher Bewegung noch einen Tick zulässt. Ein hoher Framewert kann
im Ripple-Pfad von `MultitrackModel::moveClip()` absichtlich zu
`moveClipToEnd()` führen. Der gemeldete unerwartete Sprung ist allein
durch diesen Code noch nicht belegt.

- **Reproduziert:** Ein Projekt mit mehreren Cuts auf gemeinsamen
  MLT-Parents hat die Move/Undo/Redo-Positionsprüfung verletzt
  (720p, 10 Clips, Seed 20261203, Lauf
  `59bd63c9d2f54c4180fba7ff854a93e7`). Der Move traf das Ziel.
  Die Position nach Undo–Redo–Undo wich ab. `MoveClipCommand::addClip()`
  speichert die Parent-UUID und `findClipByUuid()` liefert den ersten
  passenden Parent oder Cut. Bei gemeinsamem Parent ist diese Identität
  mehrdeutig. Der normale Split vergibt in dieser Basis eigene
  Parent-UUIDs. Die Reichweite für regulär gespeicherte und ältere
  Projekte sowie die mögliche Beteiligung am Audio-Drag bleiben separat
  zu prüfen.
- **Reproduziert im frühen Prüfprogramm:** Nach vollständigem Test und
  erneutem Öffnen beendete ein direkter Qt-Exit den Prozess mit SIGSEGV
  (Lauf `2e2752e2937542a38e3c6c3d394f446e`). Kurzer Core-Stack:
  `QMetaTypeInterfaceWrapper<QString>::metaType` →
  `QQmlAdaptorModel::rowCount` →
  `QQmlAdaptorModel::columnAt` →
  `QQmlDelegateModel::modelIndex` →
  `QV4::QObjectMethod::callPrecise`. QML-Warnungen über null-Modelle
  traten während des Abbaus auf. Der normale Fenster-Schließpfad
  bestand den Wiederholungslauf `5bc050e876de452ab3a7c7e1f30ad26b`.
  Der Stack belegt einen Absturz im Diagnose-Shutdown. Die
  sporadischen CTDs während normaler Bedienung sind damit nicht erklärt.
- **Statistische Hypothesen:** Live-MLT-Zugriff beim Autosave,
  Waveform-Task-Abbruch, Clip-Identität während queued Moves und
  fehlgeschlagene Drop-Resets sind reproduktionswürdige Pfade.
  RSS-Anstieg ist allein kein Nachweis eines Lecks. Einen Lecktest
  mit mehreren Öffnen–Schließen-Zyklen, Worker-Drain und
  getrenntem Heap-/Decoder-Sampling durchführen.

## Entscheidung und Umsetzung nach der Unterbrechung

**Direkt implementierbar:** Der Loudness-Scope kann statt eines
ungültigen Enum-Sentinels einen expliziten Leerzustand verwenden.
Die Änderung ist klein und hat ein geringes Risiko, wenn Start und
beide Orientierungen geprüft werden. Der Upstream-Fokus-Fix
`94badff5` ist ebenfalls lokal begrenzt. Er kann nach einem
gezielten Tastaturtest übernommen werden. Beide Maßnahmen sind
Stabilitäts- bzw. Integritätsfixes mit geringem Einfluss auf die
Timeline-Latenz.

**Direkt als Regressionstest festschreibbar:** Der
Shared-Parent-Undo-Fall und der ASan-Repro liegen mit Seed, Fixture und
Diagnoseartefakten vor. Die Korrektur der Clip-Identität erfordert
zusätzlich die Prüfung von Save/Reopen, Gruppen, gebundenen Markern,
Foto-Blitz und Übergängen. Der UAF-Fix benötigt zuerst den
symbolisierten Schreibpfad. Eine breite Sperre um alle Edits
könnte die Hauptthread-Latenz weiter verschlechtern.

**Größtes Verbesserungspotenzial:** Den Aufbau von Medienzuständen
und Ripple-Undo aus dem seriellen GUI-Pfad herauslösen oder
vermeiden. Die Öffnungsrampe liegt in der 4K-Matrix grob bei
40–45 ms je zusätzlichem Clip. Würde ein belastbarer Ansatz die
Hälfte der tatsächlich zeitdominanten Arbeit vermeiden, läge die
Größenordnung bei etwa 20 s Ersparnis für 1.000 Clips. Das ist
eine Abschätzung, kein Messergebnis einer implementierten
Optimierung. Die Undo-Ausreißer im Sekundenbereich begründen
den zweiten Schwerpunkt. Für die Bedienbarkeit sollten Edit-Commit
und GUI-Reaktion getrennt gemessen werden. Mehr Wiedergabe-FPS
ist dafür keine Voraussetzung.

**Filter und Übergänge:** Es gab noch keine kontrollierte Matrix
mit steigender Zahl an Benutzerfiltern und Clip-Übergängen.
Das Testprojekt enthält die für Audio-Mixing nötigen MLT-Transitions.
Der ASan-Stack durchläuft den Transition-/Tractor-Graph. Das erlaubt
keine Aussage darüber, wie stark ein Effektfilter oder eine
Überblendung die Editierzeit erhöht. Für den nächsten kausalen
Vergleich eignen sich zuerst wenige realistische Kombinationen
bei fixer Auflösung und Clipzahl. Die bestehenden Zoom-, Snap- und
Undo-Zeitwerte aus den reinen Clipmatrizen dienen als Referenz.

### Priorisierte Maßnahmen

| Rang | Konkrete Maßnahme | Erwartetes Potenzial und Regressionsrisiko |
| --- | --- | --- |
| 1 | Readahead-Use-after-free am MLT-Editierübergang eingrenzen und beheben. Erst Schreibzugriff symbolisieren und auf offizieller Runtime vergleichen, dann Consumer- und Edit-Ownership gezielt absichern. | Hoch für Stabilität. Hohes Risiko für Wiedergabe, Audio und Übergänge bei Änderungen an der MLT-Synchronisierung. |
| 2 | Cut-Identität bei Move/Undo und queued Drop absichern. Erst gemeinsamer Parent und danach echte Zugbewegung mit Snap, Ripple, Auto-Scroll, Spurwechsel, Gruppe und Transition testen. | Hoch für Integrität. Mittel bis hoch für Gruppen, Marker, Foto-Blitz und Transitionen. |
| 3 | Worker-Subskriptionen und Abbruch synchronisieren, Ergebnisse mit Modell-/Clipgeneration validieren. Autosave-Snapshot mit tatsächlicher Edit-Version messen. | Hoch für Robustheit, potenziell weniger wiederholte Arbeit. Mittel für Projekte und Hintergrund-Updates. |
| 4 | Teure Producer-Initialisierung beim Öffnen, Undo und Split per Source-/Clipinstrumentierung auseinanderhalten. Wenn vertretbar eine gemeinsame unveränderliche Medienbeschreibung oder Lazy-Validierung nutzen. | Das größte Potenzial für Öffnen und große 4K-Projekte. Hoches Risiko bei Timewarp, unabhängigen Cut-Filtern, mehreren Audiostreams, VFR und Projektkompatibilität. |
| 5 | Clip-Rollen/ClipInfo bündeln und QML nur bei tatsächlichen Geometrieänderungen aktualisieren. Snap-Kandidaten bei großen Timelines indizieren. | Mittel bis hoch für Zoom, Scroll und Drag. Mittleres Risiko durch Invalidierung und Snap-Prioritäten. |
| 6 | Viewport-Culling der Delegates, falls der QML-Profiler trotz der kleineren Maßnahmen weiter hohen Aufwand zeigt. Selektion, Drag-Placeholder und Fokus separat testen. | Hoch bei Tausenden von Zeilen. Hohes UI-Regressionsrisiko. |
| 7 | Bibliotheken separat qualifizieren. `94badff5` bei Bedarf als kleine offizielle Korrektur testen. | Geringes direktes Potenzial für die gemeldete Performance. Niedriges Risiko beim Fokus-Fix, höher bei MLT-/FFmpeg-Wechsel. |

Numerische SpeedRamp, Frame-Kadenzerkennung, Foto-Blitz, Kapitelmarker,
Multi-Audio und RNNoise bleiben Teil der Freigabematrix. Die geplanten
Optimierungen setzen keine erzwungenen Proxies, geringere Vorschau- oder
Exportauflösung und keine Kürzung der Undo-Historie voraus.

## Ausgangsmessungen

### 4K-Matrix und Upstream-Vergleich

Vier Spuren mit derselben Ressource und getrennten Clip-Parents.
Öffnen steht in Sekunden, die Operationszeiten in Millisekunden.
Pro Zeile acht Wiederholungen der jeweiligen Bearbeitung und je ein
erster und erneuter Open. Der P95 ist bei acht Werten zugleich das Maximum.

| Variante | Clips | Öffnen / erneut (s) | Split Median / P95 | Audio-Move Median bis Commit | Undo P95 | Zoom-in Median | Spitzen-RSS MiB / Threads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| A | 10 | 0,53 / 0,58 | 22,9 / 33,2 | 3,7 | 67,0 | 1,4 | 3601 / 187 |
| A | 50 | 2,16 / 2,24 | 24,4 / 28,6 | 7,8 | 294,0 | 5,4 | 2640 / 218 |
| A | 100 | 4,27 / 4,51 | 27,3 / 36,0 | 11,1 | 550,2 | 11,6 | 2710 / 202 |
| A | 250 | 10,68 / 10,79 | 28,5 / 38,1 | 17,5 | 1218,8 | 22,1 | 2989 / 201 |
| A | 500 | 21,67 / 20,34 | 34,9 / 43,8 | 27,3 | 2476,1 | 31,9 | 3499 / 201 |
| A | 1000 | 44,43 / 41,68 | 53,7 / 73,9 | 66,1 | 4943,1 | 56,0 | 4266 / 199 |
| B | 10 | 0,67 / 0,62 | 27,0 / 35,8 | 4,3 | 87,9 | 1,6 | 3790 / 203 |
| B | 50 | 2,18 / 2,37 | 28,7 / 34,1 | 7,9 | 332,6 | 6,0 | 2525 / 218 |
| B | 100 | 5,07 / 4,98 | 27,2 / 43,5 | 15,6 | 672,8 | 15,3 | 2718 / 202 |
| B | 250 | 16,30 / 11,44 | 34,5 / 49,1 | 22,0 | 1444,1 | 27,0 | 2972 / 201 |
| B | 500 | 22,29 / 26,38 | 41,5 / 54,8 | 25,2 | 2705,3 | 39,0 | 3437 / 204 |
| B | 1000 | 43,46 / 40,10 | 45,7 / 70,7 | 46,9 | 4967,7 | 52,2 | 4119 / 198 |
| C | 10 | 0,50 / 0,58 | 21,6 / 30,1 | 3,4 | 58,2 | 1,3 | 3865 / 197 |
| C | 50 | 2,14 / 2,34 | 23,0 / 34,8 | 6,8 | 274,8 | 5,2 | 2530 / 218 |
| C | 100 | 4,36 / 4,26 | 26,6 / 35,3 | 11,0 | 600,4 | 14,8 | 2713 / 202 |
| C | 250 | 10,60 / 10,98 | 30,0 / 39,9 | 16,7 | 1287,1 | 26,0 | 2902 / 201 |
| C | 500 | 22,70 / 22,07 | 37,1 / 41,3 | 23,2 | 2551,8 | 36,0 | 3383 / 202 |
| C | 1000 | 43,03 / 44,50 | 59,5 / 70,7 | 61,4 | 5044,8 | 56,1 | 4113 / 199 |

Bei 500 Clips liegen alle drei Varianten beim Öffnen um 21–23 Sekunden.
Die Editier- und Undo-Ausreißer wachsen schon auf den offiziellen
Quellständen. Die Stichproben zeigen keinen konsistenten
Skalierungsvorteil des aktuellen master. Das unveränderte offizielle
AppImage bestand die Xvfb-Editiersequenz bei 10 und 100 Clips. Der
erste 500er Lauf überschritt den damaligen 30-s-Warteschwellwert für
den Fenstertitel. Das ist kein nachgewiesener Absturz.

Im Xvfb-Test umfasst Öffnen den Programmstart bis zum ersten
sichtbaren Projekttitel. Der Split- und Undo-Logmarker zeigt
Kommandobeginn. Save prüft den Abschluss über den XML-Inhalt.
Die absoluten Latenzen sind deshalb getrennt vom internen Benchmark
zu betrachten.

| Original-/Xvfb-Variante | Clips | Start + Öffnen (s) | Undo Median (ms) | Speichern Median (ms) |
| --- | ---: | ---: | ---: | ---: |
| A | 10 | 3,73 | 26,5 | 27,3 |
| A | 100 | 8,49 | 53,0 | 90,8 |
| A | 500 | 25,83 | 102,8 | 309,5 |
| B | 10 | 4,69 | 27,0 | 53,2 |
| B | 100 | 9,55 | 51,6 | 65,5 |
| C | 10 | 3,76 | 26,6 | 27,6 |
| C | 100 | 9,96 | 103,4 | 128,5 |
| C | 500 | 29,00 | 101,6 | 206,3 |

**Getrennte Faktoren.** Bei 500 Clips und vier Spuren dauerte der erste
Open in A 21,67 s bei einer Ressource und 21,57 s bei 500 Dateien.
Split-Median stieg dabei von 34,9 auf 43,9 ms, Audio-Move von 27,3
auf 45,3 ms. Die Schnittanzahl und die Zahl der Parent-Instanzen erklären
in diesem Fixture einen großen Teil der Öffnungsskalierung. Viele
Quellen können zusätzliche Kosten bei Editieroperationen und feinen
Latenzspitzen verursachen. Dateiinhalt und Codec wurden hier bei
wechselnder Dateianzahl kontrolliert.

Bei 100 Clips und vier Spuren stieg in A der erste Open von
1,68 s (1080p) auf 4,16 s (2160p) und der Split-Commit von
10,6 auf 24,2 ms. Zoom-in stieg von 9,6 auf 10,8 ms. Das
passt zu Medienarbeit zusätzlich zum Modellaufwand. Es beweist
noch nicht, welcher Anteil auf Thumbnail-Decoder, Producer-Validierung,
Render-Refresh und Undo fällt. Der Vergleich 2/4/12 Spuren bei fixen
100 Clips verändert die Öffnungszeit in der jeweiligen Auflösung
wenig. 4K-Spitzen-RSS ging im 12-Spur-Fall auf etwa 5,5 GiB,
gegenüber 2,4 GiB bei zwei Spuren. Mehr Spuren erhöhen in diesem
Parallelmaterial den Medienbedarf. Kürzere Zeilen pro Spur können
gleichzeitig den Move-Aufwand je Spur senken.

Nach 3 s Wartezeit lag der 4K-Split-Median mit vier Spuren bei
23,6 ms gegenüber 24,2 ms ohne Wartezeit. Dieses Paar liefert keinen
Hinweis, dass Hintergrundarbeit allein den Effekt erklärt.
Ein GUI-Timer-Gap bis in den Sekundenbereich fällt mit Undo großer
Ripple-Löschungen zusammen. Auf 1.000 Clips meldete B für Undo
einen P95 von rund 4,97 s. Initiale 1.000-Clip-Läufe in A erreichten
Bearbeitungsschritte, überschritten aber die erste Zeitgrenze.
Die Einzeltraces erlauben, die letzte begonnene Operation zu prüfen.

### 40 Minuten, eine Datei, pausierte Wiedergabe

Jede vollständige Kurve enthält zehn Einzel-Splits je Intervall,
20 beobachtete Ressourcenzustände und Wiederöffnungen in 20 separaten
Prozessen. Auszug mit Schritt 10, 100 und 200. Der P95 eines zehnstufigen
Intervalls fällt nach der Nearest-Rank-Regel mit dem Maximum zusammen.

| Codec / Auflösung | Schnitte | Split Median / P95 (ms) | GUI-Gap Maximum (ms) | RSS MiB / Threads kontinuierlich | Frischer Open (s) | Probe-Split kontinuierlich / frisch (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| H264 1080p | 10 | 26,9 / 30,4 | 31 | 697 / 72 | 0,30 | 21,4 / 24,7 |
| H264 1080p | 100 | 34,0 / 35,8 | 36 | 1151 / 72 | 2,07 | 28,8 / 33,9 |
| H264 1080p | 200 | 41,3 / 45,2 | 46 | 1279 / 72 | 4,28 | 39,6 / 44,0 |
| H265 1080p | 10 | 26,3 / 32,4 | 35 | 776 / 71 | 0,33 | 28,9 / 35,4 |
| H265 1080p | 100 | 38,9 / 44,1 | 46 | 1377 / 88 | 2,51 | 41,9 / 44,9 |
| H265 1080p | 200 | 44,8 / 51,2 | 51 | 1546 / 71 | 5,62 | 41,9 / 67,0 |
| H264 2160p | 10 | 34,2 / 45,0 | 45 | 1582 / 88 | 0,44 | 29,6 / 56,3 |
| H264 2160p | 100 | 42,3 / 69,5 | 70 | 2892 / 71 | 2,62 | 41,8 / 45,8 |
| H264 2160p | 200 | 71,3 / 96,2 | 97 | 3218 / 88 | 5,43 | 55,5 / 54,2 |
| H265 2160p | 10 | 34,2 / 40,2 | 41 | 1937 / 72 | 0,36 | 37,0 / 34,2 |
| H265 2160p | 100 | 38,9 / 54,2 | 55 | 3393 / 89 | 2,74 | 37,5 / 44,4 |
| H265 2160p | 200 | 43,3 / 90,6 | 93 | 3806 / 89 | 5,37 | 36,9 / 70,3 |

Alle vier Läufe erreichten 201 Cuts und 201 unterschiedliche
Timeline-Parents für einen Dateipfad. Bei 200 Schnitten lagen die
offenen Dateideskriptoren trotz der 201 Parents je nach Variante
bei 28 bis 30. Das spricht gegen eine einfache Eins-zu-eins-Zuordnung
von Timeline-Cut und aktuell offener Datei. In H.264 stieg der
kontinuierliche Split-Median von 27 auf 41 ms (1080p) und von 34
auf 71 ms (2160p). Bei H.265 schwankten die Mediane stärker. Das
4K-RSS lag nach 200 Schnitten bei 3,2 bis 3,8 GiB und in 1080p bei
1,3 bis 1,5 GiB. Große Frames und die Lebensdauer von Mediendaten
sind daher auch beim pausierten Test relevant. Der frische
Probe-Split ist bei gleicher Clipzahl teils schneller und teils
langsamer. Ein allgemeiner Vorteil des erneuten Öffnens ist aus
diesem Einzelvergleich nicht ableitbar.

Unter 4K nahm bei H.264 die GUI-Lücke im letzten Zehnerblock bis
97 ms zu, bei H.265 bis 93 ms. Die Benchmark-Dateien enthalten
alle Zwischenschritte. Die reine Wiedergabezeit des Mediums wurde
für die Schnittsequenz nicht benötigt. Preview-Frames und Waveforms
blieben aktiviert.

### Laufnachweise

| Reihe | Lauf-IDs in Messreihenfolge |
| --- | --- |
| A | `fe0acde4be91438c83a974629f86f9a5`, `9c0992e5b21a4d0c9f14b09129909e4b`, `dc94c64cd6004828b875e69f82f9feed`, `864ae6f0686a4e049c9c75168dc329c2`, `31a27ea8e2474635a3b9e7983e1dadc1`, `f1efecac54b947d0af61fe66fc588201` |
| B | `cf301ce2645e46f3ae4996ff1a717e52`, `7fac8e5ae0b64ae3bbfd4320ac3792a6`, `0dc533625b0e4ea4b2301917d24f8a2a`, `bd926e5396d64923baec36d812cbcbd7`, `4a596ccc2ab244c494a862601dbab26f`, `afcb36f9c26f402ea9395ba59e972e48` |
| C | `de5865b28fde4368b3ced929851ccf49`, `8a7fcc660f67455992cafda699e49a9e`, `fdd5b118bbf7475795a6bf7682ee57d6`, `4aeeec09ca2f4a3a99144ddaf6f71be2`, `5d1c778597d74a468273a1d8ef5c88ee`, `5bf4bb7f5b6848e487537fc307dee428` |
| A · separate Dateien | `e3b0867483324a77a616e8c75bb44704`, `3aa998143f5a4d3cb4ca27002f6f9ac6`, `db6954cf83644ccaab2b9fdbecd1e95d`, `56cf86d0a2c9479d90c2c5a629e1baa5`, `bc9db768ebc84db4ad065ffaa088c936`, `b49a3ec0effb4bd8aa97b35d6bd533f1` |
| A · 40 Minuten | `b74f75b883924106b7dd4c73a8e03423`, `254f9df7a7b44caf83296ad960f93afd`, `12cdbfac958f47149b519e98596ea875`, `44e0b8da20734fbab244677b5abb5246` |
| A · Faktoren | `ab6f0381452445348d08304c4f7ffd30`, `2eabeeae4d1c4901b40ad82e330bdfa9`, `471ce7a09adb462aade777fea0e86f25`, `8716b686473947dabd7e5494a79612c8`, `50020e939e694a53bd85d4a6003187c6`, `5a673b3f20d842d9b96d58bb2eb8c28a`, `f200804aca6a45858990691a38bac201`, `7a4b781230ff4bf8969171fd60dea8a3`, `a67fa1cd290a426ea6915c35082f439f`, `ccce602c54954fa7964480a3f5eb7c4f`, `5250ff4cedb14ba68aab34e19820c70f`, `3eda9325ce2d42dba5e0a4190f8cc2fc` |
| A · Stress | `4d571d0521cf43c8a8c632461d54a5a3` |

## Bestätigte Sanitizer-Befunde

| Lauf | Ergebnis | Einordnung |
| --- | --- | --- |
| ASan, Standard-Start `860b6f77af56432d940539b93360a606` | `new-delete-type-mismatch` in gebündeltem Glaxnimate. `ElementsThumbnailTask::run()` führt in `glaxnimate::model::DocumentNode::~DocumentNode()`. | Reproduzierbarer Startbefund mit vorgefertigter Laufzeitbibliothek. Die Größe des Objekts passt nicht zum verwendeten sized delete. Separat vom Editierfehler qualifizieren. |
| UBSan, Standard-Start `d5d63f4834d84f739eca5d3c70e295ce` | Ungültiger `Qt::Orientation`-Wert in `AudioLoudnessScopeWidget::resetQview()`, ausgelöst vom Cast des Sentinels `-1` beim Start. | Bestätigtes undefiniertes Verhalten im Scope. Mit einem gültigen Initialwert oder einem expliziten Leerzustand korrigierbar. Der Standard-UBSan-Lauf endete vor der Timeline-Sequenz. |
| ASan, Timeline `dd15a9a96f1647c7bc6345f3047619b0` | **Heap-use-after-free beim Undo nach Ripple-Löschen.** 1080p, 100 Clips, vier Spuren, Seed 20261203, 5 ms Beobachtungsfenster. Der Glaxnimate-Startpfad war über ein leeres Elements-Verzeichnis im gesonderten Diagnosestaging ausgeblendet. | Letzte protokollierte Operation `undo` nach `ripple_delete` auf Spur 1, Quell-Frame 728. Lesen in `strcmp` aus `mlt_producer_seek()` im MLT-Consumer-Read-ahead. Thread T0 gab den Speicher in `mlt_property_set_string()` frei. Der parallele Lese-/Schreibzugriff ist belegt. |

Der Read-ahead-Stack verläuft über Playlist/Transitions und
`mlt_consumer_get_frame()`. In der gepinnten MLT-Quelle liest
`mlt_producer_seek()` die Property `eof` als String-Zeiger und
vergleicht sie anschließend. Der Stack des Freigebenden endet im
gestrippten Bibliotheksbuild bei `mlt_property_set_string()`.
Die konkrete Editor-Schreibstelle und die Gültigkeit für die offizielle
MLT-Runtime sind noch offen. Die Symptome können zu sporadischen CTDs
passen. Der beobachtete Use-after-free beweist nicht, dass er alle
gemeldeten CTDs erklärt. Der unsanitisierte Stresstest mit 220
zufallsgetriebenen Editieriterationen bestand
(`4d571d0521cf43c8a8c632461d54a5a3`).

Analysiert wurden die getrennten ASan- und UBSan-Anwendungsbuilds.
Der geplante UBSan-Folgelauf mit einem auf die Scope-Datei begrenzten
Enum-Ausnahmecheck wurde nicht ausgeführt. Qt, MLT und FFmpeg stammten für diese Runs aus der vorhandenen
AppImage-Runtime. ASan hat den Zugriff über die libc-Interzeptoren
erkannt. Der normale Schließpfad ruft `_Exit()` auf. Ein vollständiger
LeakSanitizer-Abschluss gehört deshalb in eine gesonderte
Lebensdauermessung. `perf stat` war in der Testumgebung durch
Perf-Event-Berechtigungen begrenzt. Ein Qt Quick Profiler- oder
Heaptrack-Ergebnis liegt noch nicht vor.

## Ergänzende Diagnosemessungen

- **FFmpeg-Workload bei pausierten 4K-Schnitten.** Probe
  `0439b99cdcc44f7e900b4b25ed37bba1` (H.264, 40 Minuten). Bei
  10/100/200 Schnitten lagen die kumulierten Allocation/Free-Zähler bei
  279/261, 3472/3459 und 7260/7252. Frisch geöffnet bei 200 Schnitten
  waren es 2682/2664. Die hohen kumulierten Zahlen zeigen Kontext-Churn
  trotz eines einzigen Dateipfads. Die Differenz blieb klein und
  stieg nicht proportional zu den 201 Timeline-Parents. Das sind
  beobachtete externe Aufrufe einschließlich Probe- und Audiokontexten.
  In diesem Lauf wäre die Zahl der Parent-Producer ein schlechter
  Ersatz für die Anzahl gleichzeitig beobachteter Codec-Kontexte.
- **Audio-Drag am unveränderten NanoTank-Paket.** Xvfb, 1080p,
  100 Clips, zwei Spuren, ohne Snap und Ripple. Drei echte
  Mausbewegungen versetzten den Audioclip jeweils von Frame 0
  nach Frame 22. Nach Undo stand er wieder bei Frame 0
  (`e4a15e30179f470a824b42b6d5c1abf2`). Eine 4K-Randvariante mit
  Snap, Ripple und Auto-Scroll kam bis zum Move und Speichern, konnte
  die Rückkehr zum Ausgangsframe nach Undo im Wartefenster nicht
  bestätigen (`692d01204d49474187d59854520cdf5e`). Das ist ein
  offener Befund im Undo-/UI-Test, kein bestätigter Sprung ans Ende.
  Der Stock-Treiber verwendet eine feste Geometrie im Standardlayout.
- **Diagnostische Ausblendung.** Drei getrennte 4K/100-Clip-Läufe
  mit Standardvorschau, ohne Thumbnail-Erzeugung und ohne Waveforms
  bestanden (`5ba1a4f7e3b14a82a9d89aca6c8275f2`,
  `8403e7d42fb24f43ac947ab828f66c4d`,
  `49a43981c7aa42faa9962424819646c8`). Der Split-Commit-Median betrug
  **28,0 / 22,6 / 23,5 ms**, der Zoom-in-Median **12,1 / 10,1 / 8,5 ms**.
  Erstes Öffnen benötigte **4,06 / 3,95 / 4,04 s** und Peak-RSS lag bei
  **2683 / 2251 / 2704 MiB**. Die drei Einzelruns zeigen einen Beitrag
  der Vorschauarbeit zu einigen Operationen. Die Größenordnung des
  Öffnungsproblems bleibt bestehen. Diese Einstellungen gelten
  nur in der isolierten Testkonfiguration. Die Run-JSONs erfassen
  die jeweiligen Einstellungen und Zeiten.

## Arbeitsstand für die nächste Sitzung

- Die offiziellen Tags und master wurden in ein separates lokales
  Repository unter `/tmp/shotcut-performance-official.git` geholt.
  Laufzeit und SDK-Builds liegen unter `build/timeline-diagnostics/`
  und sind ignoriert. Git-Hashes, Asset-Checksumme und Buildpfade
  lassen sich aus Bericht, Lockdatei und offiziellen Assets erneut
  herstellen. Die AppImage-Linux-SHA-256 von B lautet
  `5e2324f32eafc72de0cbd5f1882c54b058ec94efd6973e3f197b844ca4311c4a`.
- Quelländerungen im Arbeitsbaum: `extensions/CMakeLists.txt` bindet
  den C++-Test nur mit `SHOTCUT_EXTENSIONS_TESTS` ein. `src/main.cpp`
  aktiviert ihn über `NANOTANK_TIMELINE_DIAGNOSTICS`. Neu sind
  `extensions/tests/timeline_diagnostics.cpp` und `.py`,
  `timeline_stock.py`, der optionale `timeline_codec_probe.c` und
  `extensions/build/timeline-diagnostics-sdk.sh`.
  Die synthetischen Testprojekte werden aus den Parametern neu erzeugt.
  Die langen Varianten enthalten 1080p und 2160p mit H.264 und H.265,
  je 200 aufeinanderfolgende Schnitte und 20 frische Checkpoints.
- Zuerst den ASan-Timeline-Lauf mit derselben Seed-/Runtime-Kombination
  wiederholen und MLT mit Debug-Symbolen einbinden. Aufrufkette des
  Schreibers für `mlt_property_set_string()` mit tieferem
  Allokationsstack oder gezieltem Instrumentierungspunkt erfassen.
  Danach die Repro-Sequenz minimieren und identisch auf B/C bzw.
  offizieller MLT-Runtime durchführen. Den Scope-Enum und Glaxnimate
  als getrennte Repros behandeln.
- Audio-Repro am echten KDE/Wayland-Inputpfad mit vertikalem
  Spurwechsel, mehreren selektierten Clips, Zoomanker und Randscroll
  wiederholen. Auf Press, Move, Release und queued C++-Commit
  dieselbe Clip-Identität, Soll-/Ist-Frame sowie Vor-/Nachher-XML
  protokollieren. Den offenen Xvfb-Ripple-Undo-Fall sowohl auf
  NanoTank als auch auf Upstream prüfen.
- Per-Thread-CPU, Frame-/Audiopuffer-Bytes, Qt-Quick-Binding- und
  Paint-Kosten sowie GPU-Auslastung erfordern weitere Profile.
  Produktionsnahe 40-Minuten-Medien mit bewegtem Muster, exakt
  25 fps und repräsentativen GOPs ergänzen. Ein `ffprobe`-Check
  des derzeitigen H.265-Loops ergab ungefähr 2400 s mit leichter
  Segment-Timestamp-Drift. Die Checkpoints verwenden das feste
  Projektframeraster. Die vorliegenden Messungen gelten für diese
  synthetische Eingabe.
- Autosave-Wiederherstellung mit kontrolliertem Unterbruch vor,
  während und nach dem 60-s-Sicherungstakt testen. Den gespeicherten
  Edit-Stand per XML prüfen. Die beobachteten Live-Graph- und
  Codec-Effekte getrennt von Autosave und Medienvorschau messen.
- **Git zum Übergabezeitpunkt:** aktiver Branch
  `feature/performance-stability` bei `6db0798c` auf Grundlage
  von `main`. Diagnosewerkzeuge, Bericht und Status-Notiz sind
  lokale Arbeitsbaumänderungen. In dieser Phase gab es keinen
  Commit, Merge, Rebase, Cherry-Pick, Push oder Release. Testdaten
  und bisherige Ergebnisse bleiben im Workspace bzw. in den
  vorhandenen Build-Verzeichnissen erhalten.

## Umsetzung · Eigenständige Timeline-Performance

Der vereinbarte Diagnosestand ist unter `f9debc27` gesichert.
Die Performance-Änderungen liegen in `5370de83` und `ec894ae1`.
Die Quellbasis bleibt v26.11.15. Das Abnahme-AppImage enthält die
gepinnten Laufzeitbibliotheken und das vorhandene Timeremap-Overlay.

- `RemoveCommand` merkt sich bei einer regulären Ripple-Löschung
  auf einer Spur das XML des entfernten Producers. Undo erstellt
  daraus diesen Clip wieder. Die vollständige Spur bleibt als
  Fallback verfügbar. Bei Transitionen in der betroffenen
  Nachbarschaft sowie bei Ripple auf allen Spuren gelten die
  vorhandenen Wiederherstellungspfade.
- `UndoHelper` läuft bei unveränderten Zeilen am MLT-Zugriff vorbei.
  Falls ein einzelnes Clip-XML sich nicht lesen lässt, steht das
  vorherige Spur-Abbild weiter zur Verfügung.
- `MultitrackModel::data()` liest Medien- und Filterrollen direkt
  aus Cut und Parent. Der bisher für jede Rolle berechnete
  Playlist-Präfix wird nur für die Rollen mit Frame-Geometrie
  ermittelt. Es gibt keinen neuen persistenten Metadaten-Cache.
- `Track.qml` fasst Layoutsignale zusammen und beginnt an der
  ersten betroffenen Zeile. Wenn der Präfix noch nicht
  vertrauenswürdig ist, etwa bei der Initialisierung oder einem
  Drag-Platzhalter, wird die ganze Spur berechnet. Rollenbindungen
  lesen jede angeforderte Eigenschaft einmal.
- `Track.js` sucht auf bereits sortierten Spuren per binärer Suche
  in der Nähe beider Clipkanten. Die ursprüngliche Reihenfolge
  der Kandidaten, die Priorität der Kanten und die Rundung auf
  das Frameraster bleiben erhalten. Bei einem ausstehenden Layout
  und bei Drag-Platzhaltern greift die lineare Suche.

### Gezielte Messung

Vier Spuren, 2160p/H.264, eine Ressource mit getrennten Timeline-Parents,
acht Wiederholungen und die originale Vorschaukonfiguration. Die
Zeitwerte der Tabelle sind Millisekunden. P95 und Maximum fallen bei
acht Stichproben zusammen. Das Paket der kombinierten Messung war
der erste Abnahmekandidat. Der finale Build ergänzt einen defensiven
Voll-Layout-Fallback nach einem unvollständigen Layout-Update.

| Konfiguration | Clips | Ripple-Undo Median | Ripple-Undo P95/Max | Längste GUI-Timerlücke beim Ripple-Undo | Lauf-ID |
| --- | ---: | ---: | ---: | ---: | --- |
| Referenz | 250 | 1131,1 | 1404,9 | 1406 | `635313e05a8f4c8d8368dcf2b2a6ed77` |
| Nur Undo-Änderung | 250 | 31,9 | 48,5 | 55 | `d49f145661604241a2222a0eaceedbb0` |
| Kombinierter Kandidat | 250 | 28,0 | 45,9 | 58 | `720d82fee1aa43c4bd3f6ee9f3cc7307` |
| Referenz | 500 | 2307,0 | 2665,2 | 2668 | `f726d7d811e5435ca1b31d0edcb7d837` |
| Nur Undo-Änderung | 500 | 32,0 | 41,4 | 45 | `99bc2784fdc549dca3946809702c3574` |
| Kombinierter Kandidat | 500 | 35,8 | 43,6 | 47 | `344f02c749784fd490757a9584bf2e82` |

Bei 500 Clips lagen Split und Trim im kombinierten Lauf im Median
bei 34,7 ms und 2,7 ms. Der Zoom-in-Median ging von 31,9 auf 28,2 ms.
Diese kleine Zoomdifferenz reicht als Einzelvergleich nicht für eine
belastbare Aussage zur Beschleunigung. Die Öffnungszeit lag weiter
um 20 s. Der wesentliche gemessene End-to-End-Gewinn betrifft das
Undo einer regulären Ripple-Löschung.

Ein zusätzlicher 250-Clip-Vergleich isolierte Modellrollen und
QML-Änderungen auf dem bereits optimierten Undo. Die Reihen liefen
teilweise parallel zu Paketprüfungen. Kleine Zeitdifferenzen sind
deshalb nicht belastbar. Ein eigenständiger End-to-End-Zoomgewinn
durch die QML-Änderung ist hier nicht nachgewiesen.

| 250 Clips, Undo bereits optimiert | Öffnen (s) | Split (ms) | Zoom-in (ms) | Scroll-X (ms) | Lauf-ID |
| --- | ---: | ---: | ---: | ---: | --- |
| Referenz | 10,23 | 31,4 | 22,1 | 17,4 | `d49f145661604241a2222a0eaceedbb0` |
| Zusätzlich Modellrollen | 10,13 | 35,5 | 21,5 | 15,9 | `a7879a40155f49469b17cee24013596e` |
| Zusätzlich QML | 10,49 | 35,0 | 30,1 | 17,6 | `8e691d93c8584b2ea9d883e4a06a171a` |

Der Snap-Regressionscheck verglich 4.800 Positionen bei vier Zoomstufen
einschließlich sehr breiter Clips und überlappender Snap-Fenster.
Lineare Suche und Indexsuche bestimmten in allen Fällen dieselbe
Position. Die Delegate-Abfragen sanken von 2.936.305 auf 103.486
(−96,5 %). Das ist eine Zählung des Suchaufwands. Die End-to-End-
Eingabelatenz hängt zusätzlich von Drag-Events, Darstellung und
Modell-Updates ab.

### Abnahmekandidat und Grenzen

`out/Shotcut-NanoTank-ec894ae1-x86_64.AppImage`, gebaut aus
`ec894ae16613a0806f7673ef3af3748fbccc55b1`. Das Paketmanifest
kennzeichnet den Quellstand als sauber. Die geprüfte SHA-256 lautet
`1b0df8c3a7d27b541b853aa29c90f26e5993f65968df55613c1ae5c1223f74a2`.

- CTest im gepinnten SDK bestand 11/11. Am finalen Paket bestand die
  Frame- und Layoutprüfung mit 100 Schnitten aus einer Datei und mit
  100 verschiedenen Dateien (`679aeadbabbc4665b413b8ad60df1a58`,
  `4917637dcb7647d39c733c7339dffb17`). Nach Ripple-Undo und
  Redo–Undo prüft der Runner die vollständige Spurfolge, Zeitpunkte,
  Quellen, Filteranzahl und Gruppenzuordnung. Er vergleicht die QML-Geometrie nach den Bearbeitungs- und
  Undo-/Redo-Zyklen mit dem Timeline-Modell.
- Im Xvfb-Test am finalen AppImage erreichten drei echte Audioclip-
  Drag-Vorgänge mit Snapping Frame 28 und ließen sich jeweils auf
  Frame 0 zurücknehmen (`83e90a680d5e4df68ca15e9406e7d27e`).
  Der Median zwischen Release und gemeldetem Commit lag bei 30,4 ms.
- Am finalen Paket bestanden außerdem SpeedZoom/Fade Through Color
  samt Export und Frame-/PCM-Vergleich (`b0ef88558ee34bddb701f54e20e0fed5`),
  Kapitelmarker bei 25 und 30000/1001 fps
  (`6c2749849c4149f59b38d32ab2487654`, `99e3df66a06f4af9b8d7f20bf6c3b8e1`),
  Multi-Audio-Wiedergabe mit 2, 3 und 6 Streams
  (`81f1514ef1b54c91b5830b55a1cfd81f`, `9cd39bc5f4c84df9961a9bef0f6c7700`,
  `b881aaa29bd2495f820917d164a8ed0e`), Foto-Blitz mit Dialog,
  Undo/Redo, Projekt-Roundtrip und Export
  (`e8e6c055a879468588194ee42e6bc310`) sowie SpeedRamp mit
  XML-, Frame- und Audioverifikation
  (`ad4b8be63c4145a887ed29c571c9af9d`).
- Die Änderungen vermeiden das Laden unbeteiligter Medien in dem
  optimierten Undo-Pfad. Allgemeine Decoder-Wiederverwendung und
  Projektöffnung sind separate Aufgaben. Der offizielle Quellenstand,
  das Projektformat und die Wiedergabe- und Exportqualität bleiben
  Teil derselben Paketbasis. Der frühere Stabilitätsbefund und die
  Prüfung unter KDE/Wayland bei komplexen Projekten sind offen.
## Audioclip-Drag · Reproduktion mit Mehrfachauswahl

Ausgangsstand `a11b1483`, bisheriges AppImage `661e2aae`.
Der Xvfb-Test erzeugt ein 25-fps-Projekt mit synthetischem H.264/AAC
und zwei Spuren. Die Audiocuts verwenden dieselbe Datei mit getrennten
Parents. Zwei Cuts mit Quell-In 4 und 8 starten bei Frame 104 und 208.
Die Mausfolge zielt im Ripple-Modus auf Frame 160 und 264.

Mit Strg+Alt am bereits ausgewählten Cut entfernte der Press-Handler
den gegriffenen Cut vor Beginn des Drags aus der Auswahl.
Beim Commit fand der verzögerte C++-Slot den Anker nicht mehr.
Er verwendete den absoluten Frame 160 als Delta. Der gegriffene Cut
blieb auf Frame 104. Der andere sprang auf Frame 368 ans Spur­ende
(`c5a8f45a52164a129a7251e8daf47c42`). Der alte Spurinhalt reichte
bis Frame 231.

Die Auswahl wird bei einem Strg-Klick auf einen ausgewählten Cut
erst beim Loslassen ohne Drag umgeschaltet. Der Move-Commit übernimmt
Clipauswahl und relatives Framedelta bei der Freigabe. Ein inzwischen
bearbeitetes oder zurückgesetztes Modell verwirft den verzögerten
Auftrag. Der Qt-Workaround für den verzögerten Commit bleibt aktiv.
Am SDK-Kandidaten erreichten beide Cuts in zwei Wiederholungen
Frame 160 und 264. Undo und Redo reproduzierten die vollständige
gespeicherte Spurfolge (`01c6657342134a15b1abe003dbc8a2a1`).
Der 100-Clip-Lauf bestand ebenfalls mit zwei Wiederholungen
(`39c1556303364d67bfb4d63791b14930`).

Der zuvor offene 4K-Randlauf mit Snapping und Ripple gelang am alten
AppImage in einem vollständigen Zyklus mit Frame 84 und Undo auf
Frame 0 (`4ccbe38da44c432e881e98b96826bffd`). Der Xvfb-Treiber
wartet auf die abgeschlossene Änderung und fokussiert das Hauptfenster
vor dem Speichern erneut. Der frühere Timeout entstand beim
Speichern nach Undo. Mehrere Randgesten im selben Lauf hängen zudem
von der nach dem ersten Drag gescrollten Ansicht ab.

Der ursprüngliche sporadische Sprung bei gewöhnlichem Drag unter
KDE/Wayland ist offen. Die Reproduktion belegt einen Sprung bei
Mehrfachauswahl mit Modifikatortasten.

### Cuts mit gemeinsamem MLT-Parent

Im synthetischen 720p-Projekt mit zehn Clips auf vier Spuren reproduzierte
das alte Paket den protokollierten Undo-Fehler
(`5a4743b7fa76499ab7bf3dfc609771b3`). Ein ausgewählter Clip von
Frame 52 erreichte Frame 78. Bei der Suche über die Parent-UUID konnte
der Move einen anderen Cut desselben Parents aus der Playlist nehmen.
Nach Undo fehlte der erwartete Cut bei Frame 52.

Der Befehl unterscheidet beim Entfernen und bei der Auswahl der
verschobenen Clips einzelne Playlist-Cuts. Beim Undo prüft er
Zielspur und Position. Falls ein anderer Undo-Schritt den Cut
aus einem XML-Abbild neu aufgebaut hat, prüft er zusätzlich den
Quellbereich und die Parent-UUID. Beim Sichern überschriebener
Einträge verwendet er Spur und Zeile zur Unterscheidung.
Der bisherige Test mit gemeinsamem Parent bestand nach der
Korrektur (`d01ab506ebc249ae89d90e6b7e227b57`).

Ein zusätzlicher Test verschiebt zwei unterschiedliche Audiocuts
eines Parents jeweils um zwei Frames. Bei korrekten Zielpositionen
führte die alte Merge-Bedingung beide Moves zu einem Undo-Eintrag
zusammen (`dde479504e7f43918de25ffc6c26dafb`). Die
Zusammenführung setzt jetzt voraus, dass der zweite Befehl auf
derselben Spur an der erreichten Position des ersten beginnt.
Der kombinierte Lauf bestätigte zwei getrennte Undo-Schritte,
die Audio-Zielpositionen 2 und 54, vollständiges Undo/Redo
und den Audio-/Video-Spurwechsel
(`3c6722d64d8840dd8a534056acff70d1`). CTest im gepinnten SDK
bestand 11 von 11 Tests.

Die automatisierte Audio-/Video-Spurwechselprüfung ändert die
Auswahl zwischen Drop-Aufruf und verzögertem Commit. Der
100-Clip-Lauf bestätigte die ursprünglichen Ziele und vollständiges
Undo/Redo auf beiden Spuren (`5d3e698d69e04e80a1fcb5b9f9337532`).

### Lokales Abnahme-AppImage

`out/Shotcut-NanoTank-772e0f86-x86_64.AppImage` wurde aus dem
sauberen Code-Stand `772e0f86` im gepinnten SDK gepackt.
SHA-256 `be4cea288a6070ccf02935322d3f29f34b0f17afe1c697681561ce04742ea574`.
Die Prüfung bestätigt auch die Prüfsumme des zuvor verwendeten Pakets
`661e2aae`.

| Prüfung am extrahierten Paket | Ergebnis | Lauf-ID |
| --- | --- | --- |
| Xvfb-Mausdrag mit und ohne Strg+Alt, 10 Clips | Je zwei Wiederholungen mit Frames 160 und 264 sowie vollständigem Undo/Redo | `7b3b5cc48e9c4076bbd6f37d4d29fb3d` |
| Xvfb-Mausdrag mit und ohne Strg+Alt, 100 Clips | Je zwei Wiederholungen mit Frames 160 und 264 sowie vollständigem Undo/Redo | `fa525c1cbd534bf4a3cdad7ab2f10dee` |
| Xvfb-Randdrag mit Snapping und Ripple, 100 Clips in 4K | Frame 74, Undo auf Frame 0 | `3fed8a3d86b349b6bd98b795d32a1633` |
| Gemeinsamer Parent und verzögerter Spurwechsel, 10 Clips auf vier Spuren | Getrennte Undo-Schritte für Audio-Frames 2 und 54. Spurwechsel mit Snap auf Audio-Frame 28 und Video-Frame 80. Spurfolgen nach Undo/Redo geprüft. | `944dfccf0607495aa5e9e51050f21c98` |
| 160 Clips auf vier Spuren mit 50-fps-Quelle im 25-fps-Projekt | Audio- und Video-Spurwechsel, Clipbereiche, Filter und Streamzuordnungen nach Undo/Redo und erneutem Öffnen geprüft. Decodierte Mixframes und PCM vor und nach dem Speichern identisch. | `adc5accc1c23458e8e5ea3d1ed10b751` |

Der Randdrag enthält einen zeitgesteuerten Scroll-Abschnitt. Die Zahl
der Timer-Ticks bestimmt dort die Zielposition. Der Test mit fester
Mausfolge für die Mehrfachauswahl prüft die Sollframes exakt.

Der paketbasierte Test nutzt für den Audio-/Video-Spurwechsel die
QML-Snap-Funktion und den verzögerten C++-Commit. Die Mausläufe
decken das Verschieben innerhalb einer Spur ab. Der sporadische
Drag-Befund unter KDE/Wayland und die manuelle Abnahme bleiben offen.
