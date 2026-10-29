# ScrollText Phase 1C – Korrektur der Schriftgrößensteuerung

Stand: 25.10.2026, `feature/scrolltext`, gezielte Fehlerkorrektur auf dem
vorhandenen Phase-1C-Stand. Von NanoTank manuell bestätigt und Bestandteil des
beauftragten Phase-1C-Abschlusscommits. Keine neuen Produktfunktionen.
Die folgenden Messwerte dokumentieren den ursprünglichen Korrekturprüfstand.

## Ursache und Korrektur

Der Fehler ist im echten Eigenschaftenwidget reproduziert: nach Auswahl und
Eingabe von 20 pt meldete `QTextCharFormat::fontPointSize()` zwar 20, die
aufgelöste Schrift `format.font().pointSizeF()` aber weiterhin 18. Qt behielt
`FontSizeAdjustment=3` aus einer HTML-Überschrift. Relative CSS-Größen wie
`small` können denselben Konflikt mit negativem Adjustment erzeugen.

Die bisherige Steuerung verwendete QTextEdit::setFontPointSize(). Das setzt
die nominelle Punktgröße, entfernt aber die konkurrierenden relativen Angaben
nicht. Das HTML kann deshalb bereits `font-size:150pt` enthalten, obwohl der
Editor weiterhin eine kleine Schrift verwendet. Zudem führt ein erhaltenes
`<h1>` beim erneuten Qt-Import wieder das relative Heading-Adjustment ein.
Der Ticker übernahm genau diese konkurrierenden Zeichenformate; er verliert
keine Formate durch eine Klartextkonvertierung. Der Layoutcache war nicht die
Ursache.

Bei einer expliziten Größenänderung werden jetzt die ausgewählten Formatläufe
einzeln aktualisiert: nur `FontSizeAdjustment` und die alternative Pixelgröße
werden entfernt, danach wird die gewählte absolute Punktgröße gesetzt. Fonts,
Farben, Fett/Kursiv/Unterstrichen bleiben pro Lauf erhalten. Betroffene Heading-
Blöcke werden mit erhaltenen Margen und Ausrichtung als normale Absätze
serialisiert. Dadurch führt ein HTML-/Projekt-Roundtrip die relative
Überschriftengröße nicht erneut ein. Bei Teilmarkierungen bleiben andere
Zeichenformate und Größen erhalten. Dies betrifft ausschließlich ausdrücklich
bearbeitete Absätze; alte Dokumente werden beim Öffnen nicht global normalisiert.

Die Größenanzeige verwendet die tatsächlich aufgelöste Schrift. Importierte
Pixelgrößen werden für die Anzeige mit dem bestehenden 96-DPI-Vertrag in Punkt
umgerechnet; der bisherige pauschale 36-pt-Anzeigefallback entfällt. Es werden
keine festen Schriftgrößen in den Renderer eingebaut.

**Der native Renderer, das einzeilige Tickerlayout und der Schattenkernel wurden
für diese Korrektur nicht verändert.** Das MLT-Modul im korrigierten Prüfstand
ist bytegleich zum bisherigen Phase-1C-Modul. Geändertes HTML invalidiert den
vorhandenen Layoutcache und liefert damit auch neue Tickerbreite und Loop-Periode.

## Echter UI-Test und tatsächliche Ergebnisse

Der neue Test führt im laufenden Shotcut aus:

1. HTML mit Überschrift, relativer CSS-Größe, mehreren Fonts, Farben und
   Zeichenformaten importieren; Ticker, Loop und Schatten aktiviert lassen.
2. Per Ctrl+A im echten Editor markieren, im echten QDoubleSpinBox-Feld
   20, 80 und 150 eingeben und mit Enter bestätigen.
3. Jeden tatsächlichen Formatlauf, Editor-Layout, HTML-Serialisierung,
   erneuten HTML-Import und das abgeleitete einzeilige Tickerlayout prüfen.
4. Native gerenderte Pixel, Breite, Loop-Periode und Cacheverhalten prüfen;
   nach Rückkehr zu 20 pt muss das ursprüngliche 20-pt-Bild bytegleich sein.
5. Eine Teilmarkierung auf 80 pt setzen; gemischte Größen, Farben und
   Fett/Kursiv/Unterstrichen erhalten, Undo/Redo und XML-Roundtrip prüfen.
6. Ein echtes Shotcut-Projekt mit 150-pt-Text speichern und exportieren;
   Frame 50 mit der nativen Ausgabe des vollständigen Graphen vergleichen.

Der Test scheiterte vor der Korrektur an „angefordert 20, nominal 20,
aufgelöst 18, Adjustment 3“. Der anschließende Qt-Abbau des fehlgeschlagenen
Testprozesses endete ebenfalls fehlerhaft; dieser Vorlauf zählt nicht als Erfolg.
Die bisherige Prüfung des nominellen PointSize-Feldes allein konnte diesen
Fehler nicht nachweisen.

Der vollständige UI-/Exportlauf nach der Korrektur ist bestanden. Messwerte aus
`shotcut.mlt.size-input.html.json` (320×180-Projekt, Abstand 40 px):

| Auswahl | Editor-Zeilenhöhe | Tickerbreite | Loop-Periode | Native sichtbare Schrifthöhe |
|---|---:|---:|---:|---:|
| 20 pt | 37 px | 279,33 px | 319,33 px | 21 px |
| 80 pt | 125 px | 1107,52 px | 1147,52 px | 77 px |
| 150 pt | 233 px | 2070,23 px | 2110,23 px | 145 px |
| erneut 20 pt | 37 px | 279,33 px | 319,33 px | 21 px, Bild bytegleich |

Schattenpixel werden bei der Schrifthöhenmessung über den Alpha-Schwellwert
von der eigentlichen Schrift unterschieden. Die Bilder und Editoransichten
wurden zusätzlich visuell inspiziert. Große Schrift kann im kleinen Editor-
oder Videofenster erwartungsgemäß nur ausschnittsweise sichtbar sein.

Weitere tatsächlich bestandene Nachweise:

- Gemischte 20-/80-pt-Textbereiche mit Farben und Zeichenformaten; natives Bild
  nach Undo/Redo sowie Projekt-Roundtrip bytegleich.
- Layout und Loop-Phase nach Schriftänderung stimmen am späteren Quellframe 250
  mit einem frisch erzeugten Producer desselben HTML bytegleich überein.
- 150-pt-Videoexport: 100 vollständig dekodierte Frames, Frame 50 bytegleich
  zur nativen Ausgabe über Video; Hintergrund-PCM unverändert.
- Bisheriger kompletter Phase-1C-UI-/HTML-/Schatten-/Undo-/Projektlauf bestanden.
- Bisherige native ScrollText-, Schatten- und Motion-Prüfprogramme bestanden;
  die 96 Motion-/Loop-/Tempo-/FPS-Kombinationen bleiben enthalten.
- Acht tatsächliche Richtungs-/Loop-Exporte bei 25/30/50/60 fps: Vergleichsframes
  bytegleich zur nativen Ausgabe, alle Frames dekodierbar, PCM unverändert.
- Alte Phase-1A-/1B-/1B.1-/1C-Projekte mit dem korrigierten Prüfstand exportiert:
  Video und PCM jeweils bytegleich zu ihren bisherigen Exporten.
- Quell-/Binär-/Launcherhashes des neuen Prüfstands verifiziert; natives Modul
  bytegleich zum vorherigen Phase-1C-Modul, SpeedZoom-Quellen unverändert.

UI-Tests sind isolierte offscreen-Tests. Keine vorweggenommene manuelle
Nachprüfung und keine neue AppImage-/HD-/4K-/Performanceabnahme.

## Korrigierten Prüfstand starten

```bash
bash build/scrolltext-phase1c-fontsize/open-review.sh
# Optional das tatsächlich geprüfte 150-pt-Projekt öffnen:
bash build/scrolltext-phase1c-fontsize/open-review.sh \
  "$PWD/build/scrolltext-phase1c-fontsize/shotcut.mlt.size-150.mlt"
```

Bitte diesen neuen Launcher verwenden; der bisherige
`build/scrolltext-phase1c/`-Baum bleibt als Vergleichsstand erhalten.
Mit eigenem HTML im Nachrichtenticker den Text markieren, Größen 20/80/150 pt
setzen und die numerische Eingabe wie üblich mit Enter abschließen. Editor und
Video müssen sich deutlich ändern. Anschließend einzelne Textbereiche anders
größieren, Schatten und Loop prüfen und das Projekt speichern/neu öffnen.
Bereits früher mit konkurrierenden relativen Angaben gespeicherten Text bitte
explizit erneut größenformatieren; es gibt keine automatische Projektmigration.

Wiederholung nach vollständig abgeschlossenem SDK-Build:

```bash
python3 extensions/tests/scrolltext_e2e.py --application --font-size \
  --output build/scrolltext-phase1c-fontsize \
  --compare-review build/scrolltext-phase1a \
  --compare-review build/scrolltext-phase1b \
  --compare-review build/scrolltext-phase1b1 \
  --compare-review build/scrolltext-phase1c
```

Der Treiber verlangt eine frisch erzeugte Messdatei mit der Folge 20/80/150/20;
ein altes Erfolgsartefakt genügt nicht. Artefakte bleiben ignoriert im Prüfbaum:
`results.json`, `build-manifest.json`, `application.log`, `appdata-*/`,
`shotcut.mlt.size-input.html.json`, zugehörige Größen-/Editor-PNGs,
`shotcut.mlt.size-150.mlt`, `.size-150.rgba`, `font-size-150.mkv` sowie die
bisherigen Queue-/Richtungs-/Legacy-Exporte. Fehlerreproduktion separat unter
`build/scrolltext-fontsize-before/`, Qt-Diagnose unter
`build/scrolltext-fontsize-probe/`.

**Manuelle Nachprüfung bestanden.** Abschluss zusammen mit Phase1C beauftragt.
Keine weiteren Funktionen, kein Merge oder Release; SpeedZoom,
Schattenqualität und produktive Installation unverändert.
