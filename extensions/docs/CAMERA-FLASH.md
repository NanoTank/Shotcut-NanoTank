# Foto-Blitz / Camera Flash

Copyright (C) 2026 NanoTank.

## Positionsbindung

Im Editor legt **Positionsbindung** fest, ob der Foto-Blitz einem Clip folgt
oder einen absoluten Timeline-Frame verwendet. Bei **An Clip verankern**
listet **Bezugsclip** die geeigneten Videoclips unter dem Peak auf. Ein
ausgewählter Clip hat Vorrang. Am Schnitt gehört der erste Frame hinter
dem Schnitt zum folgenden Clip. Ein neuer Blitz ohne geeigneten Bezugsclip
erhält eine absolute Position. Einträge aus älteren Foto-Blitz-Projekten
bleiben absolut gebunden.

Die Clipbindung verschiebt Bild und Shutter gemeinsam, wenn sich der Clip
durch Ziehen oder Ripple-Operationen bewegt. Beim Trimmen bleibt der
Quellframe erhalten. Liegt er außerhalb des Ausschnitts, erscheint das
Symbol ausgegraut mit einem kleinen Kreuz an der Clipgrenze. Wird der
Quellframe erneut Teil des Clips, aktiviert sich der Blitz automatisch.
Beim manuellen Ziehen in einen anderen Videoclip wird die Quellposition
am Ziel neu bestimmt. Ist dort kein geeigneter Clip, bleibt der Blitz
am bisherigen Anker und Shotcut zeigt eine Statusmeldung.

### Architektur der Verankerung

`extensions/timeline/clipanchor.{h,cpp}` enthält die dauerhafte Clip-ID,
deren deterministische Ableitung beim Kopieren und Teilen sowie die
Quellframeabbildung. Das Modul kennt keine Foto-Blitz-Parameter. Die
Timeline-Kommandos verwenden seine ID-Funktionen zusammen mit den
vorhandenen Undo-UUIDs. Ein späterer Verbraucher kann dieselben IDs und
Abbildungen verwenden.

Ein clipgebundener Foto-Blitz speichert seine Instanz-ID, den Quellframe, die
bevorzugte Ausgabeposition für wiederholte Quellbilder und seine Parameter
am Clip-Producer. Wenn die bevorzugte Ausgabeposition noch denselben
Quellframe zeigt, hat sie Vorrang. Andernfalls wird das erste verbleibende
passende Quellbild gewählt. Playlist- und Spurindizes sind bei der
Auflösung nur die aktuellen Fundorte.

Beim Split werden die Einträge nach Quellframe auf die Hälften verteilt.
Kopieren erhält die Parameter und Quellframes. Eine neue Clip-ID macht
die resultierenden Einträge unabhängig. Entfernen des Clips entfernt
seine Einträge aus der Projekt-Timeline. Shotcuts vorhandene XML-Snapshots
und Clip-Kommandos übernehmen Wiederherstellung und Redo. Automatische
Positionsänderungen erzeugen keine weiteren Undo-Kommandos.

Der Projekt-Tractor enthält die aufgelösten aktiven Bild-/Tonfilter für
Vorschau und eigenständigen MLT-Export. Nach einer Änderung rekonstruiert
Shotcut diese Filter aus den Clipdaten. Bei absoluten Blitzen ist der
Projektfilter selbst weiterhin der gespeicherte Eintrag. Die Auswertung
der Bindung findet bei Modell- oder Zeitabbildungsänderungen statt.

Für positive konstante Geschwindigkeit folgt die Abbildung der
veränderten Decoder-Framerate von MLT. Bei der numerischen SpeedRamp
werden die tatsächlich interpolierten Werte aus dem MLT-`speed_map`
ab der In-Marke des Links in Quellframe-Einheiten integriert. XML-Zeitcodes
werden mit dem Profil des Clips konvertiert, auch vor der ersten
Bildanforderung. Überspringt die Rampe das verankerte Bild, bleibt der
Blitz deaktiviert. Rückwärtslauf, mehrere verkettete Timeremap-Links,
freie `time_map`-Abbildungen und Retiming von VFR-Quellen werden bei einer
bestehenden Verankerung als nicht eindeutig behandelt. Unverändert
abgespielte VFR-Clips können ihren Quell-Zeittakt im Projektprofil
beibehalten. Bei importierten Projekten mit demselben MLT-Producer für
mehrere Cut-Instanzen steht diese Clipbindung erst nach einer eindeutigen
Zuordnung zur Verfügung.

### Abnahme der Positionsbindung

Die automatisierte Shotcut-Prüfung verwendete ein Video mit eindeutig
unterscheidbaren Quellbildern. Nach dem Verschieben eines Clips mit zwei
Blitzen, verschiedenen Splits und zwei Geschwindigkeitsänderungen
verglich sie decodierte Quellpixel am errechneten Frame. Das Verschieben
des Clips um 27 Frames verschob beide Shutters bei 25 fps und 48 kHz
samplegleich um 51.840 Samples. Der absolute Blitz behielt seinen Frame
und seine PCM-Samples. Das direkte Ziehen eines Symbols um drei Frames
verschob seinen Shutter um 5.760 Samples.

| Prüfung | Ergebnis im Test-AppImage |
|---|---|
| Clip, Spur und Ripple | Verschieben mit zwei Blitzen, Videospurwechsel, Ripple-Kürzen, -Löschen und -Einfügen samt Undo/Redo bestanden |
| Trimmen und Teilen | Anfang über den Anker gekürzt, inaktiven Marker gesehen, explizit wieder erweitert. Ende mit erhaltenen Ankern gekürzt. Splits vor, auf und nach dem Peak geprüft |
| Clip- und Blitzkopien | Clip mit beiden Blitzen aus der Zwischenablage eingefügt, unabhängige Instanzen geprüft. Einzelblitze über das Kontextmenü kopiert und dupliziert |
| Bindung | Standard am Folgeschnitt, Wechsel auf absolut und Undo geprüft. Ein Zielclip bindet beim Ziehen neu, eine Lücke lässt den Anker bestehen |
| Geschwindigkeiten | Positiver 2×-Zeitraffer und die mit dem numerischen Generator erzeugte Quellzeit-SpeedRamp samt Undo/Redo gegen decodierte Bilder geprüft |
| Vorschau und Export | Projekt-Roundtrip, RGB-Abgleich der fünf Bloom-Stufen, Bild- und PCM-Export sowie Shutter-Synchronisation bei acht Projektframeraten bestanden |
| SDK | 11 von 11 CTest-Fällen bestanden |

- AppImage `out/camera-flash-positionsbindung/Shotcut-NanoTank-943f57ab-wip-475edddc-x86_64.AppImage`
- SHA-256 `0ce83383acd966e36da5e7f52b69b7b560c4d75d11421f4ee818ab59830034c0`
- Positionsbindung, Foto-Blitz, Bloom und Timeline-Leiste `test-work/reports/649e52fcc338416f911c9180b1097e81/`
- Numerische SpeedRamp `test-work/reports/5eccf04994c0463abdaf187b86073b29/`
- Blende über Farbe, SpeedZoom und JobQueue-Export `test-work/reports/2baae84db54047cc951cfaa9b3cfcd40/`

## Nachbesserung nach der manuellen Abnahme

Die alte Pipeline hat den Prozentwert korrekt bis zum MLT-Filter weitergegeben.
Sie extrahierte die Highlights aus der bereits mit dem Blitzfaktor multiplizierten
Luminanz, begrenzte sie auf 0–1 und verteilte sie mit einem engen Fünf-Tap-Kern.
Die Beimischung war auf 0,23 begrenzt und erfolgte vor dem Clipping. Deshalb
lag ein großer Teil des Scheins auf ohnehin weiß geclippten Pixeln.

Die neue Pipeline extrahiert das Bloom-Signal aus der ursprünglichen Luminanz
mit einer weichen Schwelle zwischen 0,29 und 0,81 in linearem Licht. Ein zweiter
Faktor markiert die durch die eingestellte Blitzbelichtung überstrahlenden
Highlights. Zwei unterschiedlich breite, separierbare Weichzeichner bilden
einen engen Lichtkern und einen breiteren Lichtsaum. Das Raster und die
Radien skalieren mit der Bildhöhe. Screen-Mischung nach der Belichtung hebt
die ungesättigten Nachbarpixel an. Ein bereits weißer Kern bleibt weiß.
0 % verwendet den Bloom-freien Renderingpfad. Die Stärke bleibt von 0 bis
100 % einstellbar, mit 25 % als Standard.

Die Timeline zeigt vorhandene Blitze in einer globalen Leiste zwischen
Zeitskala und Spuren. In der Leiste liegen die Symbole auf den Peak-Frames.
Ab drei Pixeln pro Frame markiert ein Balken den aktiven Framebereich.
Die Symbole behalten ihre Größe beim Zoomen. Überlappungen weichen in eine
zweite Zeile aus. Noch enger beieinanderliegende Einträge sind dort über das
gruppierte Symbol einzeln anwählbar. Die Auswahl ist farbig markiert.

Klick setzt den Abspielkopf auf den Peak. Doppelklick öffnet den Editor.
Ziehen verschiebt Bild und Shutter gemeinsam und erzeugt einen Undo-Schritt.
Rechtsklick öffnet Bearbeiten, Kopieren, Duplizieren und Löschen. Bei einer
Gruppe zuerst den gewünschten Eintrag aus der Liste auswählen. Der Tooltip
zeigt Frame, Modus, Dauer, Intensität und Shutter-Status. Die Verwaltung
**Foto-Blitze…** verwendet dieselben Projektfilter. Gemeinsame
Modellbenachrichtigungen aktualisieren die Leiste auch bei Undo/Redo und
beim Laden. Die Leiste belegt eine oder zwei kompakte Zeilen. Ihre Höhe ist
bei Projekten ohne Foto-Blitz null.

Die Vergleichsbilder verwenden dieselbe synthetische Kontrastszene am
Intensitätshöhepunkt bei 100 % Blitzintensität, jeweils mit 0, 25, 50, 75 und
100 % Bloom. Der Test vergleicht zusätzlich RGB-Anforderungen für die
Vorschau mit dem decodierten FFV1-Export. Die Performanceprüfung rendert
24 durchgehend blitzaktive Frames in 1080p und 2160p mit 0 und 100 % Bloom.
Anlauf und Encoding sind in der Laufzeit enthalten.

### Prüfstand und AppImage

| Bloom | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---:|---:|---:|---:|---:|
| Grüner Kanal am Lichtsaum, decodierter Export | 117 | 131 | 144 | 155 | 166 |
| Grüner Kanal an derselben Stelle im RGB-Vorschaubild | 118 | 133 | 145 | 157 | 167 |

Der helle Kern blieb in allen fünf Exporten bei RGB 255/255/255.
Eine dunkle Messstelle außerhalb des Lichtsaums blieb bei RGB 105/117/135.
Vorschau und Export lagen am Lichtsaum maximal zwei 8-Bit-Stufen pro Kanal
auseinander. Farbraumwandlung und Quantisierung sind in dieser Differenz
enthalten.

| Export von 24 aktiven Frames | Bloom 0 % | Bloom 100 % |
|---|---:|---:|
| 1080p | 0,466 s | 0,566 s |
| 2160p | 1,217 s | 1,317 s |

Die Laufzeiten sind einzelne FFV1-Kurzläufe mit synthetischer Szene.
Sie dienen der technischen Prüfung des Aufwands.

Die AppImage-Prüfung deckte die ursprünglichen Foto-Blitz-Fälle erneut ab.
Die QML-Prüfung verwendete die kleinste und größte Zoomstellung, scrollte
horizontal, wählte das Symbol per Maus und öffnete den Dialog per
Doppelklick. Drei benachbarte Blitze wurden bei minimalem Zoom in zwei
Zeilen dargestellt und bei maximalem Zoom einzeln angezeigt.
Kopieren, Duplizieren und Löschen liefen über das Rechtsklickmenü.
Die Leiste wurde nach Undo/Redo und Projekt-Roundtrip geprüft. Ein
Mauszug um drei Frames verschob den Shutter im decodierten 48-kHz-Export
samplegleich um 5.760 Samples. Der SDK-Lauf bestand 11 von 11 CTest-Fällen.
Die Paket-Regressionen für Blende über Farbe und numerische SpeedRamp
bestanden ebenfalls. Farbblende umfasste Vorschau, Projekt-Roundtrip und
Export. Die SpeedRamp lief mit 25 und 30000/1001 fps einschließlich
Quellzeitmodell.

- AppImage `out/camera-flash-nachbesserung/Shotcut-NanoTank-943f57ab-wip-90ca1104-x86_64.AppImage`
- SHA-256 `c2fe5abdca542ff22b35e4ccc80a6760e4b235d07493c78dd09fc8faadcc80d2`
- Vergleichsbilder und Messwerte `out/camera-flash-nachbesserung/bloom-vergleich/`
- Zentraler Foto-Blitz-Prüfbericht `test-work/reports/406a6fb804f448019c956a7f81891fb0/`
- Paket-Regression Farbblende und SpeedZoom `test-work/reports/ccfa30ac914f4553a0f7088dd43e9369/`
- Paket-Regression numerische SpeedRamp `test-work/reports/d3b8486ca7584f7c93b63dfcfe561eb0/`

Prüfung reproduzieren:

```sh
python3 extensions/tests/camera_flash.py --appimage <Pfad-zum-AppImage> --bloom-gallery <Zielordner>
```

Neue Timeline-Anbindung in `src/qml/views/timeline/CameraFlashBar.qml`,
`timeline.qml`, `src/docks/timelinedock.{cpp,h}` und dem bestehenden
`extensions/camera-flash/cameraflashdialog.cpp`. Die Rendereränderung liegt
in `extensions/camera-flash/filter_camera_flash.c`. Die beiden vorhandenen
Foto-Blitz-Tests enthalten jetzt die Bild-, Timeline- und Tonevidenz für die
Nachbesserung.

## Bedienung

1. Den Abspielkopf auf das gewünschte Blitzmaximum setzen. Bei einem Schnitt ist
   das der erste Frame der neuen Einstellung.
2. Im Timeline- oder Clip-Kontextmenü **Foto-Blitz einfügen…** wählen.
3. **Natürlich**, **Transition** oder **Cinematic** auswählen oder die Parameter
   direkt einstellen. Mit **OK** übernehmen. **Anwenden und wiedergeben** startet
   die Projektwiedergabe mit kurzem Vorlauf für Bild und Ton.
4. **Foto-Blitze…** im selben Menü öffnet die nach Frame sortierte Liste. Die
   Vorschau spielt den gewählten Eintrag im Projektkontext ab. Zum Verschieben
   **Bearbeiten…** wählen und den Frame des Blitzmaximums ändern. **Duplizieren…**
   sowie **Kopieren** und **Einfügen…** übernehmen die Parameter an eine wählbare
   Position. **Löschen** entfernt den gesamten Eintrag einschließlich Shutter.

Bei eigenen Vorgaben **Speichern…** wählen und einen Namen eingeben. Ein bereits
verwendeter Name kann nach Bestätigung überschrieben werden. **Vorgabe löschen**
entfernt den gewählten benutzerdefinierten Eintrag. Die eingebauten Vorgaben
lassen sich nach dem Laden in jeder Instanz frei bearbeiten. Eigene Vorgaben
speichert Shotcut im üblichen Profilverzeichnis unter `presets/nanotank_camera_flash`.
Vorgaben enthalten alle Blitz- und Tonparameter. Der Frame gehört zur jeweiligen
Instanz im Projekt.

## Position und Dauer

Das Maximum liegt in beiden Modi auf dem eingestellten Frame. Die Tabelle zeigt
die Anzahl aktiver Frames vor und nach diesem Maximum. Bei gerader Dauer hat
der symmetrische Verlauf einen zusätzlichen Frame vor dem Maximum. Die
übrigen Frames mit gleichem Abstand verwenden dieselbe Stärke.

| Dauer | Symmetrisch davor / danach | Asymmetrisch davor / danach |
|---:|---:|---:|
| 3 | 1 / 1 | 1 / 1 |
| 4 | 2 / 1 | 1 / 2 |
| 5 | 2 / 2 | 1 / 3 |
| 6 | 3 / 2 | 1 / 4 |
| 7 | 3 / 3 | 1 / 5 |

Der asymmetrische Verlauf hat einen kurzen Vorlauf mit 15 % des Maximums und
einen nichtlinearen Abfall. Die Zeitachse verwendet Frames des Projektprofils.
An den Projektgrenzen ist nur der im Projekt liegende Teil des Effekts sichtbar
und hörbar. Ein negativer Shutter-Versatz sehr nahe am Anfang oder ein positiver
Versatz sehr nahe am Ende kann den Hauptimpuls aus dem Projekt hinausschieben.

## Architektur

Die Farbblende bleibt ein Videodienst im vorhandenen A/B-Mix-Tractor mit
separater Audioblende. Die numerische SpeedRamp arbeitet mit der nativen
`speed_map` auf der Quellkette. Der Foto-Blitz sitzt als eigener MLT-Filter auf
dem Projekt-Tractor. Der Dienst erhält nach der Komposition das Projektbild und
nach dem Track-Mix die Projektaudiosamples. Ein Filter trägt UUID, Peak und alle
Parameter. Vorschau, Speicherung und Export verwenden diesen selben Dienst.

Die Timeline-Verwaltung liest die Filter vom aktuellen Tractor. Das
Undo-Kommando adressiert die UUID und erhält beim Wiederherstellen die
ursprüngliche Filterreihenfolge. Einfügen, Ändern oder Verschieben, Kopieren
durch Einfügen, Duplizieren und Löschen ändern jeweils den vollständigen
Bild-/Ton-Zustand in einem Undo-Schritt. Bei absolut gebundenen Blitzen ist der Peak direkt als Projektframe gespeichert. Die Spurkomposition und deren Sperren gelten weiterhin.
Die Funktion greift direkt auf den Ausgang zu und benötigt keine SFX-Spur.

Weißblitz mischt jeden RGB-Kanal zu 255. Überbelichtung verwendet lineares
Licht, bis zu +2,4 Blendenstufen, sanftes Fülllicht für Schatten, teilweise
Entsättigung und Highlight-Clipping. Optionales Bloom verwendet ein
herunterskaliertes, weichgezeichnetes Helligkeitsraster und bilineare
Interpolation. Die Rastergröße folgt der Bildhöhe. Während aktiver Frames
arbeitet der Dienst in RGBA8 und verwendet MLT-Zeilenslices. Der Effekt ist für
SDR vorgesehen. Innerhalb inaktiver Frames bleiben nur die Positionsprüfungen
pro Eintrag, ohne Bild- oder Audio-Callback.

Neue Blitze und eingebaute Vorgaben sind stumm. Über **Shutter-Sound** und
**Durchsuchen…** kann pro Blitz eine eigene PCM-WAV-Datei ausgewählt werden.
Unterstützt sind Mono und Stereo mit 16, 24 oder 32 Bit, 8 bis 192 kHz und bis zu
10 Sekunden Dauer. Das Projekt speichert den lokalen Dateipfad. Die Audiodatei
muss am gespeicherten Ort verfügbar bleiben. Fehlt sie oder enthält ein
Altprojekt nur die frühere Standardton-Einstellung, wird der Blitz stumm
gerendert.

Die erste Stelle mit dem höchsten absoluten Samplepegel wird auf das visuelle
Blitzmaximum plus Frameversatz gelegt. Die Mischung übernimmt die bisherige
samplegenaue Zeitzuordnung und lineare Interpolation bei abweichender
Samplerate. Bei einem clipgebundenen Blitz folgen Ton und Bild gemeinsam dem
aufgelösten Quellframe.

Bei knapper Reserve begrenzt der Mixer die hinzuaddierte Komponente
sampleweise und gemeinsam für links/rechts. Das vorhandene Signal dient als
unveränderter Summand. Bei überlappenden Shutters addiert jeder Eintrag in
Filterreihenfolge seinen Anteil aus der verbleibenden Reserve. Bereits
übersteuertes Eingangsmaterial behält seinen Pegel. Mono verwendet den
Stereomittelwert, Mehrkanalton die vorderen Links-/Rechtskanäle.

## Geänderte Komponenten

- `extensions/camera-flash/filter_camera_flash.c` implementiert Bildverarbeitung
  und Mischung der gewählten PCM-WAV-Datei.
- `extensions/camera-flash/cameraflashdialog.{cpp,h}` enthält Einfüge-,
  Bearbeitungs- und Verwaltungsdialoge sowie die Undo-Kommandos.
- `extensions/CMakeLists.txt` baut und paketiert den Dienst,
  `extensions/mlt/factory.c` registriert ihn.
- `src/docks/timelinedock.cpp` bindet die Kontextaktionen ein.
  `src/qmltypes/qmlfilter.cpp` stellt die bestehende Preset-Implementierung
  auch für den Dialog ohne QML-Metadaten bereit.
- `translations/shotcut_de.ts` enthält die deutsche Übersetzung.
- `extensions/tests/camera_flash.py` prüft echte Video- und Audioexporte.
  `extensions/tests/camera_flash_selftest.cpp` und der bestehende
  Integration-Testdispatcher prüfen die Shotcut-Dialoge.

## Technische Abnahme

Aufruf des paketierten Tests mit isoliertem App-Profil und zentralem
Test-Workspace:

```sh
python3 extensions/tests/camera_flash.py --appimage <Pfad-zum-AppImage>
```

Der Test rendert eine Diashow mit Weißblitz am Schnitt und mehreren Blitzen
innerhalb derselben Einstellung. Er prüft einen Mehrspurschnitt mit
Brightness-Filter, Überbelichtung auf bewegtem Material, ein über zwei
Sekunden gehaltenes Bild und anschließend fortgesetzte Bewegung. Alle zehn
Kombinationen aus Framezahl und Verlauf werden gegen einen Export ohne
Effekt verglichen. Zusätzlich prüft er deaktivierten Shutter, überlappende
Shutters bei lautem Originalton, Projektgrenzen, Exportdauer sowie
Audio-Synchronisation bei 24000/1001, 24, 25, 30000/1001, 30, 50,
60000/1001 und 60 fps.

Der Dialogtest verwendet ein deutsches Shotcut-Profil. Er prüft
Einfügen am Abspielkopf, Laden der integrierten Vorgabe, Speichern,
Überschreiben, Laden und Löschen einer eigenen Vorgabe, Bearbeiten,
Verschieben, Kopieren in den Einfügedialog, Duplizieren, Löschen, Undo/Redo
und Speichern/erneut Öffnen. Die beiden Clips behalten Länge, Position und
Sperre. Der Anschluss-Export des gespeicherten Projekts prüft Peak-Frame,
Shutter und Gesamtlänge.

Die Laufzeitmessung verwendet kurze synthetische 1080p-/2160p-Exporte.
Ihre Wallclock-Zeit enthält MLT-Anlauf und FFV1-Kodierung. Für belastbare Echtzeitwerte sind längere Läufe mit echtem
Bildmaterial erforderlich. Die subjektive
Bewertung von Bloom-Artefakten, Peak-Stärke und Shutter-Klang auf realem
Bildmaterial ist Teil der manuellen Abnahme.

Die Projektdatei benötigt eine Shotcut-Distribution mit dem nativen
Foto-Blitz-Dienst. Der Editor ist über das Timeline-Symbol und die Verwaltung erreichbar.

### Messergebnisse des Test-AppImages

| Prüfung | Ergebnis |
|---|---|
| Gepinnter SDK-Build | 11 von 11 CTest-Fällen bestanden |
| Foto-Blitz und Export | 10 Kurvenfälle, Mehrspur/Filter, Standbildphase, Projektgrenzen und vollständiger Shutter im PCM-Export bestanden |
| Foto-Blitz und Originalton | Zwei überlappende Shutters mit +6 dB auf Synthesizerton mit 0,98 Spitzenamplitude geprüft. Original außerhalb des Shutterfensters samplegleich |
| Synchronisation | Alle acht Frameraten mit −2 Frames Versatz geprüft. 0 Samples Abweichung bei 48 kHz, decodiertes Shutter-Signal samplegleich mit der Quelldatei bei 0 dB |
| Diashow | Vier Standbilder, drei Schnittblitze, drei Shutters und 40 unveränderte Projektframes im Export |
| Anwendung | Deutscher Kontextmenü- und Dialogtest, Vorgaben, Clippositionen/Sperre, Undo/Redo, Projekt-Roundtrip und Export bestanden |
| 1080p, 12 Frames | 0,267 s ohne Filter und 0,252 s mit drei Bloom-Frames |
| 2160p, 12 Frames | 0,817 s ohne Filter und 0,753 s mit drei Bloom-Frames |
| Blende über Farbe | Bestehender Pakettest mit Eigenschaften, Undo/Redo, Projekt-Roundtrip und Export bestanden |
| Numerische SpeedRamp | Paket-Regression bei 25 und 30000/1001 fps mit Qt, Export und Quellzeitmodell bestanden |

Die Laufzeitdifferenzen dieser kurzen Exporte liegen im Messrauschen.
AppRun wurde nach Extraktion gestartet und meldete `Shotcut 26.11.15`.

AppImage `out/camera-flash-abnahme/Shotcut-NanoTank-943f57ab-wip-cbd261d5-x86_64.AppImage`.

SHA-256 `f8108024934f5848381bbb3b24ea5d8a03df96318ddb037a0a3308099b9910ca`.

Zentrale Berichte unter `test-work/reports/`:

- Foto-Blitz einschließlich Anwendung und Export `7961a4c1d5554ea8b6ab4ac82939d224`
- Diashow und Versionsstart `5402719fea1848c6b699c9a5714a1fe2`
- Numerische SpeedRamp `1d7db6b1f0f142bb903713d7fa11595a`
- Blende über Farbe, SpeedZoom und JobQueue-Export `91be0412959d47e38b568ce0248a81ec`
- Paketbau `b015c0715e2e455bab65e15c55f776c8`
