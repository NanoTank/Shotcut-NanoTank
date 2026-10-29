# ScrollText Phase 1B.1 – optionaler Textschatten

Stand: 25.10.2026, `feature/scrolltext`, auf dem vorhandenen uncommittierten
Phase-1B-Arbeitsstand. Von NanoTank ausdrücklich beauftragte Zwischenphase.
Technische Prüfungen bestanden; NanoTank hat den aktuellen Stand einschließlich
Phase 1B.1 am 25.10.2026 manuell abgenommen und den lokalen Commit beauftragt.
Die folgenden Prüfstandsangaben dokumentieren den tatsächlich getesteten WIP.

## Isolierter Prüfstand und Bedienung

```bash
bash build/scrolltext-phase1b1/open-review.sh
# Geprüftes Projekt mit aktiviertem Schatten über bewegtem Video:
bash build/scrolltext-phase1b1/open-review.sh "$PWD/build/scrolltext-phase1b1/shotcut.mlt"
```

Generate → ScrollText → Öffnen, dann wie bisher auf V2 über V1 legen.
In den normalen Eigenschaften unter **Text shadow**:

| Einstellung | Standard | Bereich / Bedeutung |
|---|---|---|
| Enable shadow | aus | Schatten aktivieren/deaktivieren |
| Color | Schwarz `#000000` | Farbdialog; Deckkraft separat |
| Opacity | 75 % | 0–100 % |
| Horizontal offset | +3 px | −1000…+1000 Projektpixel, positiv nach rechts |
| Vertical offset | +3 px | −1000…+1000 Projektpixel, positiv nach unten |
| Blur radius | 4 px | 0…100 Projektpixel; 0 = harter Schlagschatten |

Die Regler sind bei ausgeschaltetem Schatten deaktiviert und behalten ihre Werte.
Änderungen werden sofort in der Vorschau wirksam. Sie verändern weder HTML-
Formatierung noch Scrollgeschwindigkeit. Shadow-Einstellungen sind Clipzustand,
kein Bestandteil exportierter HTML-Vorlagen.

Bestehende Clipgrenzen bleiben beim Bearbeiten erhalten. Die angezeigte volle
Durchlaufzeit berücksichtigt einen nachlaufenden Schatten; bei Bedarf den Clip
normal verlängern. Neue Quellen mit aktiviertem Schatten erhalten bereits eine
entsprechend ausreichende Standarddauer. Nach dem vollständigen Durchlauf bleibt
die Ausgabe transparent. Bei ausgeschaltetem Schatten gelten unverändert die
bisherigen Dauer- und Darstellungsregeln.

Die Editorfläche zeigt weiterhin den Rich-Text-Inhalt; der Schatten ist im
Quell-/Projektmonitor und im Videoexport sichtbar. Das automatisch geprüfte
Projekt verwendet zum Vergleich −8/+5 px, 60 % Deckkraft und 4 px Blur.

## Native Umsetzung und Persistenz

Der vorhandene `nanotank_scrolltext` rendert den Effekt selbst. Keine externen
Filter, zusätzlichen Videospuren oder Änderungen an SpeedZoom.

Der Renderer zeichnet das formatierte QTextDocument auf einen transparenten,
um den Blur-Radius erweiterten Ausgabepuffer. Dessen gerenderte Alpha-Abdeckung
liefert die Schattenkontur einschließlich Fontwechseln, Zeichenformaten,
Unterstreichung und Kantenglättung. Es entsteht keine Schattenbox aus der
Dokumentgeometrie. Bei HTML mit eigenen sichtbaren Hintergrundflächen gehören
auch diese zum sichtbaren Inhalt und damit zu dessen Alpha-Abdeckung.

Versatz wird vor der endgültigen Begrenzung auf das Bildfenster angewendet;
auch außerhalb des Fensters liegende Glyphen können Schatten ins Bild werfen.
Die Weichzeichnung ist ein separierbarer, endlich begrenzter Gauß-Kernel mit
Sigma = Radius/3. Radius 0 überspringt die Weichzeichnung. Versatz und Radius
werden von Projektpixeln auf die jeweilige Ausgabeauflösung skaliert.

Nur die Schattenabdeckung wird weichgezeichnet und anschließend mit Schattenfarbe
und Deckkraft eingefärbt. Berechnung und Komposition erfolgen premultipliziert.
Die ursprüngliche Textebene mit ihren eigenen Farben und Alpha bleibt erhalten
und wird per SourceOver **über** den Schatten gezeichnet. Opaque Schriftpixel
bleiben exakt unverändert; bei teiltransparenter Schrift ist der darunterliegende
Schatten entsprechend sichtbar. Erst das fertige Ergebnis wird wie zuvor als
Straight-RGBA an MLT übergeben.

Bei deaktiviertem Schatten oder 0 % Deckkraft wird der bisherige Zeichenpfad
ohne zusätzliche Komposition verwendet. Fehlende Schattenproperties bedeuten
immer „aus“. Die Formatkennung bleibt `scrolltext.version=1`; kein Umschreiben
alter Inhalte allein beim Öffnen.

Optionale, normale MLT-Properties:

- `scrolltext.shadow.enabled`
- `scrolltext.shadow.color` als `#RRGGBB`
- `scrolltext.shadow.opacity` als 0…1
- `scrolltext.shadow.offset_x`, `.offset_y` und `.blur` in Projektpixeln

UI und Renderer teilen den Property-/Defaultvertrag in
`extensions/scrolltext/scrolltextshadow.h`. Schattenparameter sind Teil des
bestehenden Zustands- und Frame-Snapshots. Alle Werte werden unter dem gemeinsamen
MLT-Service-Lock angewendet; bereits erzeugte Frames behalten ihren alten Zustand.
Die vorhandene UUID-Auflösung und der normale Projekt-UndoStack tragen auch
Schattenänderungen. Es gibt keinen zweiten Effektzustand im Filterpanel.

Bei positivem Nachlauf ergänzt die Dauerberechnung `max(0, offset_y + blur)`
Projektpixel zur bisherigen Bild-/Texthöhe. Geschwindigkeit und Quellzeit bleiben
unabhängig von der Cliplänge. Die Verarbeitung verwendet nur Fensterpuffer, keine
Textur in vollständiger Abspannhöhe. Dies ist eine CPU-Implementierung ohne
Echtzeitgarantie; es wurde keine GPU-/Performanceoptimierung begonnen.

## Tatsächlich ausgeführte gezielte Prüfungen

| Prüfung | Ergebnis |
|---|---|
| Inkrementeller isolierter SDK-Build, Qt 6.10.3 / MLT 7.41 | bestanden |
| Native SDK-Suite einschließlich neuem Schattentest und unveränderten SpeedZoom-Tests | 10/10 bestanden, 3,38 s |
| Fehlende/deaktivierte Schattenwerte, aktiv bei 0 % | bytegleich zum bisherigen Textbild |
| Harte Kontur, gemischte Fonts/Bold/Italic/Underline und teiltransparente Schrift | gegen unabhängiges SourceOver-/Kontur-Oracle bestanden |
| Positive, negative und Null-Versätze; 0/50/100 % Deckkraft; farbiger Schatten | bestanden |
| Opaque Originalschrift | jedes ursprüngliche RGBA-Pixel unverändert |
| Halbierte Vorschauauflösung | Projektpixel-Versatz korrekt skaliert, gegen unabhängig gerenderte Kontur geprüft |
| Weicher Schatten und Ausbreitung über harte Glyphenkanten | bestanden |
| Frame-Snapshot trotz später geänderter Schattenparameter | ursprüngliches Bild bytegleich |
| Schatten-XML-Roundtrip | Werte und gerendertes Bild bytegleich |
| Verlängerter Clip nach Durchlauf sowie Schattennachlauf nach Textaustritt | bestanden |
| Checkbox, Farbdialog, Deckkraft, negative Versätze, Blur 0/4 in echter Qt-Anwendung | bestanden |
| Undo/Redo mit Aktualisierung von Eigenschaften und nativen Vorschauframes | bestanden |
| Neue Quelldauer einschließlich Schattennachlauf | bestanden |
| Normales Projekt speichern/öffnen | sämtliche Schattenwerte und aktivierte Checkbox erhalten |
| Phase-1B-Editor-/HTML-/Undo-/Timeline-/Preview-Tests im selben Lauf | bestanden |
| Echter EncodeJob über JobQueue und direkter Headless-Export | je 100 Frames 320×180/25 fps, FFV1/BGRA; dekodiertes Video bytegleich |
| Export über bewegtem Hintergrundvideo | sichtbarer Konturschatten; 38.160 von 57.600 Hintergrundpixeln in Frame 50 unverändert |
| Stereo-Hintergrundaudio | Queue-/Direkt-PCM bytegleich zum Hintergrund |
| Tatsächlich gespeicherte Phase-1A- und Phase-1B-Prüfprojekte mit neuem Renderer exportiert | Video und PCM jeweils bytegleich zu ihren bisherigen Exporten |

Das Kontur-/Kompositions-Oracle prüft Alpha und premultiplizierte Farbwerte mit
höchstens der dokumentierten 8-Bit-Rundungstoleranz (1,1 Alpha-/2,1 Farbwerte).
Die Bytegleichheitsprüfungen verwenden keine Toleranz. UI-/Exporttests laufen
isoliert offscreen; Eigenschaftenansicht und Exportframe 50 wurden zusätzlich
visuell inspiziert. Das ersetzt nicht NanoTanks manuelle Abnahme oder einen Hörtest.

Ein erster Integrationslauf verwendete noch das Binary ohne den neu ergänzten
Schatten-UI-Testhook; er ist kein Schatten-UI-Nachweis. Nach Neubau wurde der
vollständige Lauf wiederholt. Der Treiber prüft zusätzlich die tatsächlich
aktivierten Schattenwerte im gespeicherten Projekt, bevor er Erfolg meldet.

Nicht ausgeführt: breite HD/4K-/FPS-Exportmatrix für Schatten, Sanitizer/Valgrind,
1.000-Zeilen-/Performanceabnahme oder neue AppImage. Die bisherigen Zeit-/FPS-
Regressionen laufen weiterhin in der nativen Suite. Vorschau und Export verwenden
denselben nativen Schattenpfad; keine gesonderte UI- oder Encoder-Imitation.

## Wiederholung, Artefakte und Abnahmegrenze

```bash
# Erst nach vollständig abgeschlossenem passenden SDK-Build:
python3 extensions/tests/scrolltext_e2e.py --application --shadow \
  --output build/scrolltext-phase1b1 \
  --compare-review build/scrolltext-phase1a \
  --compare-review build/scrolltext-phase1b
```

Ignorierte Artefakte unter `build/scrolltext-phase1b1/`: `open-review.sh`, `bundle/`,
`build-manifest.json`, `results.json`, `shadow-native.log`, `native.log`,
`application.log`, `appdata-*/`, `shotcut.mlt`, frischer `.passed`-Marker,
Queue-/Direktexporte, `legacy-0.mkv` / `legacy-1.mkv`, `frame50.png` und
`shotcut.mlt.shadow-properties.png`. CTest-Log:
`build/scrolltext-phase1b1-ctest.log`. Der Reviewbaum kopiert nur das getestete
Shotcut-Binary und das Modul; unveränderte Abhängigkeiten kommen per Symlink aus
dem SDK. Kein eigenständig verteilbares Paket und keine neue AppImage.

Bitte an hellem oder bewegtem Material Ein/Aus vergleichen, eine Schattenfarbe
wählen, 0/100 % Deckkraft, negative Versätze, harten und weichen Schatten testen.
Gemischte Fonts und transparente Textfarben prüfen, Undo/Redo verwenden und das
Projekt neu öffnen. Normal exportieren und bei verlängertem Clip das vollständig
transparente Ende kontrollieren.

**Manuelle Abnahme erfolgt; keine weiteren Funktionen beauftragt.** Keine zusätzlichen ScrollText-Funktionen,
keine Umsetzung des Zukunftsbacklogs. Vorhandene Phase-1A-/1B-Prüfstände und
produktive Installation/Einstellungen unberührt. SpeedZoom unverändert.
Lokaler Commit auf ausdrücklichen Folgeauftrag; kein Push, Merge oder Release.
