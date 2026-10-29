# ScrollText Phase 1C – Laufrichtungen und Endlosschleife: abgeschlossen

Stand 25.10.2026, `feature/scrolltext`. NanoTank hat vier Richtungen,
horizontalen Rich-Text-Ticker, nahtlose Schleife mit Wiederholungsabstand,
20/80/150-pt-Schriftgrößen, HTML-Formatierung, Schatten, Timeline-Verlängerung
und -Verkürzung, Undo/Redo, Speichern/Laden und Export manuell abgenommen.
Phase 1C wird auf ausdrücklichen Auftrag mit den beiden Fehlerkorrekturen
committiert. Ausgangscommit 51a53d7 bleibt erhalten; kein Merge oder Release.

Die abgebrochene eigene Positionssteuerung ist gezielt entfernt. Alle erfassten
Quell-Dateien stimmen wieder mit dem manuell abgenommenen Längenfix-Manifest
überein. Positionierung erfolgt über Shotcuts „Größe, Position & Drehen“, von
NanoTank praktisch als ausreichend bestätigt. Masken und Objektverdeckungen
zunächst ebenfalls über bestehende Filter. Keine weitere Clipping-Untersuchung,
keine eigene Positions-/Maskenimplementierung. [Produktentscheidung](SCROLLTEXT-POSITION.md).

[Schriftgrößenfix](SCROLLTEXT-FONTSIZE-FIX.md) und
[Längenfix](SCROLLTEXT-LENGTH-FIX.md) sind vollständig erhalten.
Abschlussregression nach Bereinigung bestanden: SDK-Build und native Suite 11/11
in 3,76 s (`build/scrolltext-final-ctest.log`). Vollständiger echter UI-/Font-/Undo-/
Reopen-/120s-/Exportlauf unter `build/scrolltext-phase1c-final` erfolgreich:
15→120→30→120 Sekunden durch echte Kantenereignisse, gespeicherte 3000 Frames,
späte Frames 2950/2999 bytegleich zur nativen Vorschau, vollständiger Queue-/
Direktexport bytegleich und PCM unverändert. Ohne Loop sind 50 späte Exportframes
bytegleich zum reinen Hintergrund. Acht Richtungs-/Loop-Exporte bei 25/30/50/60 fps
und alte 1A/1B/1B.1/Längenfix-Projekte ebenfalls bestanden. Ergebnisse:
`build/scrolltext-phase1c-final/results.json`. Manifest erfasst den getesteten WIP
auf 51a53d7 vor dem Abschlusscommit, keine neue Buildrevision nach dem Commit.
Keine weiteren Funktionen beginnen.

Aktueller Start: `bash build/scrolltext-phase1c-final/open-review.sh`.
Vorbereitetes 120-s-Projekt: `build/scrolltext-phase1c-final/length.mlt`.

Die folgenden Abschnitte dokumentieren den ursprünglichen Phase-1C-Prüfstand;
die spätere Schriftgrößen-/Längenkorrektur und der Abschluss haben Vorrang.

## Prüfstand und Bedienung

```bash
bash build/scrolltext-phase1c/open-review.sh
# Geprüftes Shotcut-Projekt mit Ticker, Schleife und Schatten:
bash build/scrolltext-phase1c/open-review.sh "$PWD/build/scrolltext-phase1c/shotcut.mlt"
```

Generate → ScrollText → Öffnen. Den Quellclip wie bisher auf V2 über V1 legen.
In der normalen Eigenschaftenansicht stehen zusätzlich zur bisherigen
Rich-Text-/HTML-/Tempo-/Schattenbedienung folgende Einstellungen bereit:

| Einstellung | Verhalten |
|---|---|
| Unten nach oben | Bisheriger Filmabspann; unveränderter Standard |
| Oben nach unten | Gesamtes Dokument tritt oberhalb des Bildes ein und läuft nach unten |
| Rechts nach links | Einzeiliger Ticker tritt rechts ein und läuft nach links |
| Links nach rechts | Einzeiliger Ticker tritt links ein und läuft nach rechts |
| Endlosschleife | Wiederholungen bis zum Ende des Clips; standardmäßig aus |
| Abstand zwischen Wiederholungen | Freier Abstand in Projektpixeln, 0…100.000, Standard 100; nur bei Loop aktiv |
| Filmabspann | Setzt atomar Richtung nach oben und Loop aus |
| Nachrichtenticker | Setzt atomar Richtung nach links und Loop ein |

Presetwechsel löschen weder Text noch Formatierungen, Geschwindigkeit,
Wiederholungsabstand oder Schattenwerte. Änderungen sind über den normalen
Projekt-UndoStack rückgängig zu machen. Richtungs-/Loopwechsel verändern die
bestehenden Clipgrenzen nicht. Neue Quellen erhalten weiterhin eine aus der
aktuellen Textausdehnung, Richtung, Geschwindigkeit und dem Schattennachlauf
abgeleitete Standarddauer. Die Schleife selbst hängt von keiner Cliplänge ab.

Die Geschwindigkeit bleibt in Projektpixeln pro Sekunde. Einmaliger Lauf beginnt
außerhalb des Bildes und endet vollständig transparent. Loop beginnt ebenfalls
mit dem Eintritt von außen; folgende Kopien kommen im Abstand
`Dokumentausdehnung + Wiederholungsabstand`. Nach dem anfänglichen Füllen können
kurze Texte mehrfach gleichzeitig im Bild stehen. Ein bewusst großer Abstand
kann sichtbare Leerstrecken verursachen; es gibt keine zusätzliche Pause an
einer Zyklusgrenze.

Horizontaler Text läuft vertikal zentriert durch das gesamte Bildfenster.
Absatzgrenzen und explizite Zeilenumbrüche werden im abgeleiteten Tickerlayout
zu `   •   `, Tabs zu Abständen. Schriftarten, Größen, Farben und Zeichenformate
bleiben erhalten. Das Tickerlayout enthält genau einen Absatz und eine
ungebrochene Zeile, unabhängig von der Bildbreite. Absatzabstände, Ausrichtung
und Tabellenstruktur werden für diese Zeile abgeflacht; die Eigenschaften zeigen
einen entsprechenden Hinweis. Beim Zurückschalten in den vertikalen Modus ist
das ursprüngliche mehrzeilige HTML einschließlich Absatzformatierung wieder da.
HTML-Export exportiert weiterhin dieses Original, keine abgeflachte Tickerkopie.

## Architektur und Kompatibilität

Neue optionale Properties:

- `scrolltext.direction`: `up`, `down`, `left`, `right`; fehlend/unbekannt → `up`.
- `scrolltext.loop`: fehlend → aus.
- `scrolltext.gap`: Abstand in Projektpixeln; fehlend → 100.

Die bestehende Formatkennung bleibt `scrolltext.version=1`. Der Zustands- und
Frame-Snapshot enthält die drei Werte zusätzlich zu HTML, Geschwindigkeit und
Schatten. Anwendung erfolgt unter demselben MLT-Service-Lock; bereits erzeugte
Frames behalten ihre Einstellungen. Die vorhandene UUID-Auflösung, Projekt-
Persistenz und Undo/Redo gelten für alle Richtungen. Presets sind atomare
Zustandsänderungen, keine zweite Quelle für Effektparameter.

Das ursprüngliche HTML wird bei Richtungs-, Tempo-, Loop-, Gap- oder Schatten-
änderungen nicht erneut aus dem Editor serialisiert. Der Renderer erstellt
nur für horizontale Richtungen ein separates QTextDocument aus formatierten
Fragmenten. Original und Ticker verwenden denselben Offline-Ressourcenvertrag.
Der Layoutcache berücksichtigt HTML, Projektbreite und vertikal/horizontal.
Keine vollständige Bitmap der langen Tickerzeile wird angelegt.

Bewegung aus absoluter Quellzeit `source_frame * fps_den / fps_num`:

| Richtung | Einmalige Position auf der Bewegungsachse |
|---|---|
| up / left | Fensterausdehnung − Geschwindigkeit × Zeit |
| down / right | −Dokumentausdehnung + Geschwindigkeit × Zeit |

Für Loop ist `P = Dokumentausdehnung + gap`. Kopie k startet um k×P weiter
außerhalb des Bildes; k ist nichtnegativ. Sichtbare Kopien werden aus der
Schnittmenge ihrer Dokument-/Schattenbounds mit dem Bildfenster bestimmt.
Zyklus und Restphase werden direkt mit Long-double-Arithmetik aus der Quellzeit
berechnet. Es wird kein Animationszustand akkumuliert, keine Einzelkopie am
Rand sichtbar zurückgesetzt und nicht über alle vergangenen Wiederholungen
iteriert. Aufwand und Anzahl gezeichneter Kopien hängen von sichtbarem Bereich,
Textausdehnung und Abstand ab, nicht von vergangener Laufzeit.

Trim-In und Split verändern die Quellzeit nicht. Die Schleife startet bei solchen
Schnitten nicht neu. Die bisherige Aufwärtsbewegung ohne Loop verwendet weiterhin
dieselbe Gleitkommarechnung und denselben vertikalen Dokumentaufbau wie zuvor.

Der abgenommene Schattenkernel, die Blurqualität und die premultiplizierte
Komposition sind unverändert. Für mehrere Kopien werden deren Glyphen in dieselbe
Alpha-Abdeckung gezeichnet; anschließend folgt unverändert der vorhandene Blur
und die originale Textebene darüber. Die Kopienauswahl berücksichtigt auch
Schatten außerhalb des Fensters. Der volle Durchlauf verwendet je nach Richtung
den Schattennachlauf auf der jeweiligen Achse.

## Tatsächlich ausgeführte Prüfungen

| Prüfung | Ergebnis |
|---|---|
| Isolierter SDK-Build, Qt 6.10.3 / MLT 7.41 | bestanden |
| Native SDK-CTest-Suite inklusive vorhandener Schatten-/SpeedZoom-Regression | 11/11 bestanden, 3,89 s |
| Vier Richtungen × Loop an/aus × 40/80/160 px/s × 25/30/50/60 fps | 96 Kombinationen bestanden |
| Unabhängige direkte Kopien-Enumeration als Bildreferenz | bytegleiche Bilder bei den geprüften Quellzeiten |
| Beliebige Seek-Reihenfolge und Frames um Zyklusgrenzen, auch fraktionaler Abstand | bytegleich zur Referenz |
| Kurzer Text, mehrere gleichzeitig sichtbare Wiederholungen, Gap 0 | bestanden |
| 3.000 Zeichen lange Tickerzeile | eine Zeile, Breite über 10.000 px; kein automatischer Umbruch |
| Gemischte Fonts, Größen, Farben, fett/kursiv/unterstrichen | Formate im Tickerlayout erhalten |
| Leerer/whitespace-only Text mit Loop | transparent, keine endlosen Kopien/Separatoren |
| Geometrische Phase nach weiteren 100 Millionen Zyklen | gleiche Positionen und begrenzte Kopienzahl; direkter Helpertest, kein entsprechend langer Videolauf |
| Alle vier Richtungen mit Schatten, echtem MLT-Cut/Split und XML-Roundtrip | gleiche Quellphase und bytegleiche Bilder |
| Änderung von Richtung/Loop/Gap nach Frameerzeugung | Snapshot unverändert |
| Echte Qt-Eigenschaften: Richtung, Loop, Gap und beide Presets | bestanden |
| Presets als einzelner Undo-Schritt, Undo/Redo, Vorschauframes | bestanden |
| Modus-/Presetwechsel | Original-HTML bytegleich erhalten, Schattenwerte unverändert; Rückkehr zu ursprünglichem vertikalem Bild bytegleich |
| Shotcut-Save/Reopen, ursprüngliche HTML-Datei entfernt | HTML, Shadow, Richtung, Loop, Gap und UI-Zustand korrekt |
| Echter EncodeJob/JobQueue und direkter Export des UI-Projekts | je 100 Frames, 320×180/25 fps; vollständig dekodiert und bytegleich |
| Bisherige gespeicherte Phase-1A-/1B-/1B.1-Projekte mit neuem Renderer exportiert | Video und Audio jeweils bytegleich zu den bisherigen Exporten, auch mit aktiviertem Schatten |

Zusätzliche tatsächliche Videoexporte mit Schatten über bewegtem
`testsrc2`-Hintergrund und Stereo-Sinus:

| Richtung | Loop aus / ein | FPS | Frames pro Export |
|---|---|---:|---:|
| Unten nach oben | beide | 25 | 100 |
| Oben nach unten | beide | 30 | 120 |
| Rechts nach links | beide | 50 | 200 |
| Links nach rechts | beide | 60 | 240 |

Alle acht Exporte vollständig dekodiert, richtige Frameanzahl. Je vier
Referenzframes (Start, 1 s, 2 s, letztes Frame) sind bytegleich zur separat
angeforderten nativen Frameausgabe desselben Graphen. PCM ist in allen Fällen
bytegleich zum Hintergrund. Dies ist keine vollständige Exportmatrix jeder
Richtung bei jeder FPS; diese Kombinationen sind nativ geprüft. Der zusätzliche
100-Frame-UI-Export wurde zwischen Queue und direktem Export vollständig
byteweise verglichen.

Ein erster Exportvergleich scheiterte am letzten duplizierten Hintergrundframe
bei Konversion des 25-fps-Quellvideos in ein 50-fps-Projekt: Ein isolierter
avformat-Seek jenseits des letzten originären Videotimestamps behielt einen
früheren Decoderpuffer. Die Abweichung betraf das Hintergrundbild, die vorherigen
Stichproben stimmten überein. Der Referenzgraph wird nun wie der Export
kontinuierlich dekodiert und behält die ausgewählten Vergleichsframes. Der
nachfolgende vollständige Vergleich ist bytegleich; keine ScrollText-
Fehlerkorrektur oder allgemeine avformat-Reparatur daraus ableiten.

UI-Tests weiterhin offscreen mit frischen isolierten Appdaten, Dummy-Audio,
frischem Marker und regulärem Shotcut-Schließpfad. Timeline-Manipulationen
verwenden Modellaufrufe; kein automatisierter Drag-and-drop-Mausablauf.
Editoransicht und Tickerexport mit mehreren sichtbaren Kopien wurden tatsächlich
visuell inspiziert. Keine vorweggenommene manuelle Abnahme, kein manueller
Hörtest, keine neue AppImage, kein Sanitizer-/Last-/HD-/4K-Exportnachweis und
keine Echtzeitgarantie. Keine größere Performanceoptimierung begonnen.

## Wiederholung und Artefakte

```bash
# Erst nach vollständig abgeschlossenem passenden SDK-Build:
python3 extensions/tests/scrolltext_e2e.py --application --motion \
  --output build/scrolltext-phase1c \
  --compare-review build/scrolltext-phase1a \
  --compare-review build/scrolltext-phase1b \
  --compare-review build/scrolltext-phase1b1
```

Ignorierte Artefakte unter `build/scrolltext-phase1c/`:
`open-review.sh`, `bundle/`, `build-manifest.json`, `results.json`, `native.log`,
`shadow-native.log`, `motion-native.log`, `application.log`, `appdata-*/`,
`shotcut.mlt`, frischer `.passed`-Marker, Queue-/Direktvideo, `motion-cases.json`,
`motion-*.mlt`, `motion-*.rgba`, acht `motion-*.mkv`, `legacy-*.mkv`,
`shotcut.mlt.motion-properties.png` und extrahierte PNGs.
CTest-Log: `build/scrolltext-phase1c-ctest.log`.

Der Reviewbaum verwendet unveränderte SDK-Abhängigkeiten per Symlink sowie
Kopien des getesteten Binarys und Moduls. Kein eigenständig verteilbares Paket.
Frühere Prüfstände und produktive Installation/Einstellungen bleiben erhalten.
Das Hashmanifest bezeichnet den getesteten WIP auf `51a53d7`.

## Manuelle Abnahme und Grenze

Bitte alle Richtungen mit eigenem Rich-Text prüfen. Für die Schleife zunächst
einen kurzen Text wie „ABC“ und einen kleinen Abstand verwenden; nach dem
anfänglichen Eintritt sollen mehrere Kopien gleichzeitig sichtbar sein.
Anschließend längeren HTML-Text, unterschiedliche Geschwindigkeiten, Gap 0 und
größere Abstände probieren. Modus-/Presetwechsel und Rückkehr zum Filmabspann
müssen Text und Formate erhalten. Mit Schatten wiederholen, trimmen/teilen,
Undo/Redo sowie Save/Reopen prüfen und normal exportieren.

**Manuelle Abnahme inzwischen bestanden; Phase 1C abschließen.** Keine
Freiformmasken, Perspektive, erweiterten Animationen, GPU-Beschleunigung oder
anderen Funktionen des Zukunftsbacklogs. SpeedZoom und abgenommene Schattenqualität
unverändert. Phase-1C-Commit beauftragt; kein Push, Merge oder Release.
