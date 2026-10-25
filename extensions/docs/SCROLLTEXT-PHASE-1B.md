# ScrollText Phase 1B – Prüfstand zur manuellen Abnahme

Stand: 25.10.2026, `feature/scrolltext`, Basis `bac794f` plus lokaler
Phase-1B-Arbeitsstand. Phase 1A ist durch NanoTank manuell abgenommen.
Phase 1B ist ausdrücklich beauftragt. Der Gesamtstand einschließlich Phase 1B.1
wurde am 25.10.2026 durch NanoTank manuell abgenommen; siehe
[Phase-1B.1-Bericht](SCROLLTEXT-PHASE-1B1.md). Die folgenden Angaben halten den
ursprünglichen Phase-1B-Prüfstand fest.
Keine automatische Veröffentlichung, kein Merge oder Release.

## Bedienung

```bash
bash build/scrolltext-phase1b/open-review.sh
# Optional das automatisch geprüfte Projekt mit formatiertem Beispiel öffnen:
bash build/scrolltext-phase1b/open-review.sh "$PWD/build/scrolltext-phase1b/shotcut.mlt"
```

Generate → ScrollText öffnet den Generator. Der vorhandene Beispielabspann dient
als editierbarer Startinhalt. „Öffnen“ lädt die Quelle in den Quellmonitor;
anschließend den Clip wie bisher auf V2 über ein Hintergrundvideo auf V1 ziehen.
Die normale Eigenschaftenansicht des ausgewählten ScrollText-Clips enthält:

- Visuellen Rich-Text-Editor mit mehreren Schriftarten im selben Dokument,
  Schriftgröße in Punkt, fett/kursiv/unterstrichen und individuellen Farben.
- Absatzweise Links-/Mitte-/Rechts-/Blocksatzausrichtung sowie Abstand nach
  dem Absatz in Projektpixeln. Textbereiche auswählen, um sie zu formatieren.
- Import HTML / Export HTML für lokale Vorlagen. Export ist UTF-8; die
  unterstützte Qt-Rich-Text-Formatierung wird erhalten.
- Geschwindigkeit in Projektpixeln pro Sekunde, unabhängig von der Cliplänge.
  Der bisherige Standard bleibt 80 px/s.
- Anzeige der benötigten Zeit für den vollständigen Durchlauf. Nach einer
  Text- oder Tempoänderung gegebenenfalls die Cliplänge normal verlängern.

Änderungen wirken sofort auf die Vorschau an der aktuellen Quellposition.
Bei Quellposition 0 liegt der Text noch vollständig unterhalb des Bildes;
zur Kontrolle eine spätere Stelle anspringen. Nach dem Durchlauf bleibt die
Ausgabe transparent, auch bei längeren Clips. Keine Schleife und kein Neustart
beim Split/Trim-In. Neue Quellen erhalten eine aus ihrem Text und Tempo berechnete
Standarddauer einschließlich transparentem Schlussframe. Bestehende Clipgrenzen
werden beim Bearbeiten nicht automatisch verändert.

Die Textdarstellung im Editor ist eine Bearbeitungsansicht mit dunklem Hintergrund;
maßgeblich für Umbruch und Bildkomposition ist der Quell-/Projektmonitor.
Der dunkle Editorhintergrund wird nicht in den Videoclip übernommen.

## HTML, Persistenz und Undo

HTML und Geschwindigkeit bleiben in `scrolltext.html` / `scrolltext.speed`
innerhalb des normalen Shotcut-Projekts gespeichert. Die ursprüngliche HTML-Datei
kann nach dem Import entfernt werden; kein Dateipfad oder erneutes Nachladen ist
erforderlich. `scrolltext.version=1` und die bestehende Aufwärtsbewegung bleiben
erhalten. Phase-1A-Inhalte werden beim bloßen Öffnen nicht umgeschrieben.

Qt QTextEdit/QTextCursor verwendet dieselbe QTextDocument-Rich-Text-Semantik wie
Shotcuts QML-RichText-Kern. Der bestehende QML-Filtereditor ist an QQuickItem,
Filterzustand und Video-UI gebunden; für das Widgets-Eigenschaftenpanel wird der
in der Phase-0-Architektur vorgesehene QTextEdit-Weg verwendet. Shotcuts
ColorDialog wird wiederverwendet. Die UI wird direkt in das gemeinsame Shotcut-
Target gebaut; die MLT-Erweiterung bleibt im vorhandenen Modul.

Im gebundenen Clip-Editor laufen Änderungen über Shotcuts Projekt-UndoStack:
HTML-Import atomar, Formatierungs- und Tempoänderungen separat, zusammenhängende
Tippfolgen innerhalb einer Sekunde zusammengefasst. Ctrl+Z/Redo und das
Kontextmenü verwenden denselben Stack. Im noch ungebundenen Generatorentwurf
verwendet QTextEdit sein lokales Undo; nach Bindung an einen Clip ist dieses
deaktiviert. Undo-Kommandos speichern keinen Widgetpointer, sondern suchen die
aktuelle Quelle per Shotcut-UUID in Timeline, Playlist oder Quellmonitor.
Das funktioniert auch nach Wiederherstellung eines entfernten Clips.

Text und Geschwindigkeit werden beim Anwenden unter dem MLT-Service-Lock
zusammen gesetzt. Die schon vorhandenen Frame-Snapshots erfassen sie unter
demselben Lock und halten ihren eigenen Renderzustand. Layout/Painting läuft
weiterhin auf dem seriellen Qt-Renderworker, ohne MLT-Lock im Worker. Vorschau-
Refresh und Projekt-Änderungsbenachrichtigung verwenden Shotcuts bestehende Wege.

Editor, Importer, Höhenmessung und Renderer verwenden denselben Offline-
QTextDocument-Typ. `loadResource()` verweigert jede Ressourcenart und URL,
auch lokale Dateien, relative Pfade und data-URLs. Qt führt keine Skripte aus;
es gibt keinen Browser oder Linköffner. Der HTML-Importer normalisiert über den
Qt-Parser, entfernt Bildobjekte, Links und Frame-Hintergrundbild-URLs.
HTML-Paste benutzt denselben Importweg. Direkter Datei-/Bild-Drop in den Editor
ist deaktiviert. Unbekannte HTML-/CSS-Funktionen können verloren gehen;
die Eigenschaften zeigen die Qt-Untermenge und Ressourcenbeschränkung an.
Fehlende Schriftfamilien werden mit Hinweis auf Qt-Fallback gemeldet. Keine
Fontinstallation oder Garantie identischen Layouts mit fehlenden Fonts.

## Tatsächlich ausgeführte Prüfungen

| Prüfung | Ergebnis |
|---|---|
| Isolierter inkrementeller SDK-Build, Qt 6.10.3 / MLT 7.41 | bestanden |
| Native SDK-CTest-Suite einschließlich unveränderter SpeedZoom-Tests | 9/9 bestanden, 3,33 s |
| Mehrere Fonts, Größen, fett/kursiv/unterstrichen, orange/grüne Schrift, Unicode | native Formatprüfung und tatsächliche Darstellung bestanden |
| Geschwindigkeit 40/80/160 px/s bei 25/30/50/60 fps | gleiche Bilder bei gleicher Verschiebung, bytegleich |
| HTML-/Tempo-Frame-Snapshot nach späterer Änderung | ursprüngliches Bild bytegleich |
| Verlängerte Clips und transparente Ausgabe nach dem Durchlauf | bestanden |
| Echter Generate-Menü-Mausklick → Öffnen → Quellmonitor | bestanden |
| Eigenschaften: HTML-Import, Schriftwahl, Fett-/Größenformatierung, Texteingabe, Tempo | bestanden |
| Sofortige native Frameänderung nach HTML-/Tempoänderung | bestanden |
| Import-/Tempo-/Format-/Texteingabe-Undo/Redo, Tippfolgen-Merge | bestanden |
| Undo/Redo nach Lift/Wiederherstellung eines Timeline-Clips | live Quelle korrekt geändert |
| HTML-Export und erneuter Import | gerendertes Bild bytegleich, UTF-8 erhalten |
| Fehlgeschlagener Dateiimport | vorhandenes Dokument unverändert |
| Originale HTML-Datei vor Projekt-Neuladen gelöscht | eingebettetes HTML und Tempo korrekt wiederhergestellt |
| Normales Projekt mit V1/V2, Split/Trim, Save/Reopen und Preview-Frames | bestanden |
| Echter EncodeJob/JobQueue und direkter Headless-Export | je 100 Frames 320×180 / 25 fps, FFV1/BGRA; vollständig dekodiert und bytegleich |
| Hintergrundvideo mit Stereo-Sinus | PCM beider Exporte bytegleich zum Hintergrund |
| Transparenzkomposition | Start unverändert; 50.594 von 57.600 Hintergrundpixeln in Frame 50 unverändert; Text sichtbar |
| Phase-1A-End-to-End-Ablauf ohne Phase-1B-Bearbeitung | bestanden, 49.245 unveränderte Hintergrundpixel wie vor Phase 1B |

Die native Suite enthält weiterhin die bisherigen Dauer-/Alpha-/Cut-/Seek-/
XML-/Worker-Lebensdauerprüfungen. Ressourcentests prüfen abgewiesene lokale und
HTTPS-Ressourcenanfragen sowie das Entfernen von Ressourcen-/Linkreferenzen beim
HTML-Import. Das ist kein eigenständiger Netzwerk-Syscall-Audit.
Editoransicht und exportiertes Frame 50 wurden zusätzlich visuell inspiziert.

UI-Tests laufen offscreen mit SDL-Dummy-Audio, frischen isolierten Appdaten und
einem frischen Erfolgsmarker. Der Test umgeht den Start-Watchdog, sodass ein
Child-Absturz nicht durch dessen Exit 0 verborgen wird. Der Launcher für die
manuelle Prüfung benutzt den normalen Desktop-/Watchdogpfad.
Die Timeline-Prüfung verwendet Modellaufrufe; kein automatisierter Drag-and-drop-
Mausablauf. Der Audiovergleich ist ein Exportnachweis, kein manueller Hörtest.
Keine neue AppImage-, HD/4K-Exportmatrix, 1.000-Zeilen-, Sanitizer- oder
Echtzeitabnahme dieser Phase.

Fehlgeschlagene Vorläufe sind keine Erfolge: zunächst unpassende UI-Target-
Include-Anbindung und veralteter MOC-Zwischenstand beim Verschieben des Widgets;
behoben durch direkte Anbindung an das Shotcut-Target und erneute MOC-Erzeugung.
Der neue native Rich-Text-Test griff vor Qt-Bootstrap auf QTextDocument zu;
Initialisierungsreihenfolge korrigiert. UI-Vorläufe hatten Abstürze im MLT-Audiomix
bei direktem Graphaufbau/Projekt-Neuladen beziehungsweise beim direkten
QApplication-Exit. GDB-Logs liegen im ignorierten Prüfbaum. Der Test stoppt nun
Vorschau vor direkten Modelländerungen, unterdrückt Zwischen-Seeks beim Aufbau,
schließt den Consumer vor synchronem Reopen und verwendet Shotcuts regulären
Schließpfad. Kein allgemeiner MLT-Audiomix-Fix behauptet. Ein Aufruf kopierte
vor Abschluss des Linkens ein noch nicht ausführbares Binary und wurde abgewiesen;
der Test wurde erst nach Buildabschluss wiederholt. Der erste CTest-Aufruf fand
das vorhandene offscreen-Plugin mangels QT_PLUGIN_PATH nicht; mit dem korrekten
gebündelten Pluginpfad bestand die komplette Suite.

## Wiederholung und Artefakte

```bash
# Nur nach abgeschlossenem passenden SDK-Build ausführen:
python3 extensions/tests/scrolltext_e2e.py --application --phase1b \
  --output build/scrolltext-phase1b
python3 extensions/tests/scrolltext_e2e.py --application \
  --output build/scrolltext-phase1b-regression
```

`build/scrolltext-phase1b/` enthält Bundle, Launcher, Hashmanifest,
`results.json`, `native.log`, `application.log`, frische `appdata-*/`,
`shotcut.mlt`, frischen `.passed`-Marker, Queue-/Direktvideo,
`import.html.export.html`, `import.html.properties.png` und `frame50.png`.
Der HTML-Importtest löscht absichtlich seine `import.html`-Eingabedatei;
die unveränderte Vorlage liegt in `extensions/tests/scrolltext-formatted.html`.
CTest-Log: `build/scrolltext-phase1b-ctest.log`.

Der Reviewbaum nutzt unveränderte Abhängigkeiten per Symlink aus der lokalen
SDK-Laufzeit und enthält Kopien des getesteten Shotcut-Binarys und Moduls.
Kein eigenständig verteilbares Paket. Quell-/Binärhashes passen zum getesteten
Arbeitsstand; Builddaten/Appdaten bleiben ignoriert. Produktive Installation und
Einstellungen sowie der bisherige Phase-1A-Reviewbaum bleiben unberührt.

## Manuelle Abnahme und Grenze

Bitte Fonts/Zeichen-/Absatzformate ausprobieren, eine eigene HTML-Vorlage
importieren, bearbeiten, exportieren und wieder importieren. Text und Tempo auf
V2 ändern, Undo/Redo prüfen, Projekt speichern und ohne ursprüngliche HTML-Datei
wieder öffnen. Bei langsamerem Tempo die Clipdauer verlängern und den vollständigen
Durchlauf sowie Transparenz danach prüfen. Anschließend normal exportieren.

**Hier stoppen bis zur manuellen Abnahme.** Kein horizontaler Ticker, keine
Schleife, keine umfangreiche Presetverwaltung, keine GPU-Optimierung und keine
Funktionen des [Zukunftsbacklogs](SCROLLTEXT-BACKLOG.md). SpeedZoom-Quellen,
Preset-/Transitionverhalten und eingefrorene Referenz unverändert. Kein Commit,
Push, Merge oder Release im Rahmen dieses Implementierungsauftrags.
