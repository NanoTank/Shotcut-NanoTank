# Produktentscheidung zum Phase-1C-Abschluss

Phase 1C einschließlich Schriftgrößen- und Längenfix von NanoTank manuell
abgenommen. Keine eigene Positionssteuerung; der vorhandene Filter „Größe,
Position & Drehen“ ist praktisch als ausreichend bestätigt. Freiformmasken und
Objektverdeckungen zunächst ebenfalls über vorhandene Shotcut-Filter. Der frühere
Zukunftsbacklog bleibt historische Planung, keine Implementierungsfreigabe.
[Entscheidung und gezielte Rücknahme](SCROLLTEXT-POSITION.md).
[Phase-1C-Abschluss](SCROLLTEXT-PHASE-1C.md). Folgende Architekturstände bleiben erhalten.

---

# ScrollText – Phase 0: Architekturentscheidung

Stand 25.10.2026. Grundlage: NanoTanks vollständige ScrollText-Spezifikation v1.0
vom 24.10.2026. Auftrag hier ausschließlich Architekturprüfung; Phase 1 erst nach
neuer Freigabe. Keine vollständige Implementierung oder AppImage dieser Phase.

## Aktueller Umfang und langfristige Erweiterungen

Ergänzung vom 25.10.2026: Phase 1A ist implementiert, manuell abgenommen und
committiert (zuletzt `bac794f`). Phase 1B wurde separat beauftragt und befindet
sich in Entwicklung. Die folgenden Phase-0-Entscheidungen und damaligen
Prüfnachweise bleiben als historischer Architekturstand erhalten; sie ersetzen
nicht die spätere Phasenfreigabe oder deren konkrete Umfangsgrenzen.

Die Zukunftsplanung für freie Scrollbereiche, Freiformmasken, Vordergrund-
Verdeckung und perspektivische Textanimation steht im
[ScrollText-Produktbacklog](SCROLLTEXT-BACKLOG.md). Sie ist **kein Bestandteil
von Phase 1B und keine Implementierungsfreigabe**. Bei späteren Entscheidungen
Inhalt/Formatierung, Scrollbewegung/Geschwindigkeit, Sichtbereich/Clipping,
Verdeckungsmaske und Perspektive unabhängig kombinierbar halten; alle Erweiterungen
bauen auf `nanotank_scrolltext` auf. Der Backlog hält Prioritäten und die noch
zu entscheidenden Details fest, ohne den aktuellen Renderer zu verändern.

## Ergänzung Phase 1C

Phasen 1A/1B/1B.1 sind manuell abgenommen. Commit `51a53d7` wurde auf
NanoTanks ausdrücklichen Auftrag gepusht. Phase 1C implementiert jetzt vier
Richtungen, abgeleitetes einzeiliges Rich-Text-Layout und die zeitbasierte Schleife
mit Gap und gleichzeitig sichtbaren Kopien. Zustand, Original-HTML und
Frame-Snapshot bleiben getrennt von der Layoutableitung. Details und tatsächlich
bestandene Prüfungen: [SCROLLTEXT-PHASE-1C.md](SCROLLTEXT-PHASE-1C.md).
Manuelle Phase-1C-Abnahme inzwischen bestanden. Masken, Occlusion und Perspektive bleiben
unverändert [Zukunftsplanung](SCROLLTEXT-BACKLOG.md).

## Repository und geprüfte Basis

- NanoTank/shotcut, eigener Branch feature/scrolltext ab origin/main
  `8c5c25239167e37319999eada39d548ee858c9a4`.
- PR #3 ist laut GitHub am 24.10.2026 um 21:40:30 UTC durch den vorherigen
  Benutzerablauf gemergt worden; SpeedZoom-Head war `31162f051acd03f9f6569bcb75483400d876ef60`.
  Wir haben keinen Merge ausgeführt. Lokales main bleibt unverändert auf f67db69.
- Bestehende Featurebranches speedzoom/p1/p2 bleiben erhalten. Arbeitsbaum vor
  Untersuchung sauber. Fetch aktualisierte nur origin/main.
- Host Qt 6.10.2 / MLT 7.36.1; gepinnte AppImage Qt 6.10.3 / MLT 7.41.0.
  Der tatsächlich vorhandene gepinnte MLT-Qt-Quellcode wurde gelesen.
- SpeedZoom-Quellen und Verhalten bleiben unverändert.

## Entscheidung

**Eigener nativer MLT-Producer `nanotank_scrolltext` mit QTextDocument/QPainter**,
registriert im vorhandenen Modul libmltnanotank.so. C++-Implementierung unter
extensions/mlt/scrolltext/, C-kompatibler Factory-Einstieg. Qt6 Gui für Renderer,
vorhandenes Qt Widgets/Quick für die Bedienung; kein Browser und kein neues Paket.
Im ersten Implementierungsschritt Qt-Abhängigkeiten des gemeinsamen Moduls in
beiden SDKs prüfen; bestehende SpeedZoom-Tests müssen unverändert bestehen.

| Möglichkeit | Befund / Entscheidung |
|---|---|
| Bestehender qtext-Producer | producer_qtext.cpp zeichnet einen QPainterPath aus einfachem Text und einem gemeinsamen Fontsatz; kein HTML-Dokumentrenderer für gemischte Fonts/Tabellen. Als alleiniger Kern ungeeignet. |
| Farbquelle plus qtext-Filter | Bestehender TextProducerWidget macht genau dies und öffnet anschließend das Filterpanel. qtext-Filter kann HTML/QTextDocument und cached Layout, verwendet aber einen globalen Dokument-Mutex und eigene Geometrie-/Filterzeitlogik. Ressourcenpfade werden direkt gelesen. Wrapper wäre möglich, bräuchte trotzdem eigene Scroll-/Sicherheits-/Eigenschaftenlogik. |
| Eigener QTextDocument-Producer | Direkte Kontrolle über Quellzeit, Layoutausdehnung, Wiederholungen, Fenster, Alpha und Ressourcenverbot. Ein eigener Clip mit normaler Serialisierung, ohne verborgene Filterketten als zweite Zustandsquelle. Bevorzugt. |

MLT-qtext dient als Referenz für Qt-Initialisierung und RGBA-/Alpha-Verträge,
nicht als zu verändernde Abhängigkeit. Keine Änderung seiner Upstream-Quellen.

## Konkrete Shotcut-Anschlüsse

- src/openotherdialog.cpp / .ui: zusätzlicher Generator ScrollText, nur bei
  verfügbarem Service. Vorbild vorhandene Generatorauswahl und newProducer().
- src/mainwindow.cpp: Generator-Aktion analog onOpenOtherTriggered/Generatorauswahl;
  loadProducerWidget() anhand Servicekennung vor dem generischen Fallback.
  Vorhandene QScrollArea im Eigenschaften-Dock nutzen.
- Eigener ScrollTextProducerWidget als AbstractProducerWidget, mit newProducer()
  und setProducer(). Quelle im Quellmonitor öffnen, danach wie andere Clips auf
  V2 legen. Nicht den TextProducerWidget-Sonderpfad verwenden, der Filter öffnet.
- Vorhanden: src/qmltypes/qmlrichtext.{h,cpp}, QmlRichTextMenu und
  src/qml/filters/richtext/vui.qml mit Font-, Größen-, Farb-, Absatz- und
  Zeichenformatierung. Wiederverwendbarer Kern: QmlRichText mit eigenem QML-
  Editor über QQuickWidget im Eigenschaftenwidget; das filtergebundene vui.qml
  nicht unverändert einbetten. Seine Toolbar-/Filterkopplung zuerst entkoppeln.
  Falls die Kopplung zu groß ist: QTextEdit mit QTextCursor als kleiner Widgets-
  Editor, gleiche QTextDocument-Semantik; Entscheidung im ersten UI-Spike begründen.
- Kein manueller Filter, keine zusätzliche Spur außer der vom Benutzer gewählten
  Textspur, keine externe Oberfläche. Neue UI-Texte tr()/qsTr() und deutscher Katalog.

## Zustands-, Zeit- und Layoutvertrag

Eigene persistente Properties `scrolltext.version=1`, `.html`, `.preset`,
`.direction`, `.speed`, `.loop`, `.gap`, `.region_x/y/w/h`, `.background_enabled`,
`.background_color`, `.background_opacity`, `.ticker_separator`.
HTML ist eingebettetes UTF-8, niemals notwendiger Dateipfad. In/Out/length bleiben
normale MLT-Clipdaten. Kein Umschreiben gespeicherter Inhalte allein beim Öffnen.
Unbekannte zukünftige Formatversion nicht stillschweigend als Version 1 behandeln.

**Quellzeit:** Beim Erzeugen eines Frames absolute Quellposition und alle Properties
atomar erfassen, danach nicht erneut den aktuellen Producerzustand lesen.
`mlt_producer_frame()` repräsentiert laut framework/mlt_producer.c den absoluten
Frame inklusive In; `mlt_producer_position()` ist relativ zum In. Die dortige
Cut-Weiterleitung sucht den Parent bei position+cut_in. Für Scrollbewegung den
absoluten Parent-Quellframe einfrieren, keinen Timeline-/Filter-In abziehen.
`t = source_frame * fps_den / fps_num`, ohne akkumulierte Framefortschreibung.
Trim/Split/Clone-In konkret durch echte MLT-Cuts bestätigen, nicht nur anhand der
Formel als bestanden ausweisen. Daueränderung verändert nie die Geschwindigkeit.

Layout in Projektpixeln mit festgelegter Dokument-DPI (zunächst 96); Preview-
Skalierung erst beim Zeichnen, damit Vorschauauflösung weder Tempo noch Umbruch
ändert. Region normalisiert 0..1 gegen Projektgröße; Geschwindigkeit/Abstand in
Projektpixeln. Fontgrößen und Pixel-/Punktumrechnung explizit konsistent halten;
SAR, 4K und niedrige Vorschauauflösungen benötigen eigene Vergleichstests.

Vertikal Dokumentbreite auf Fensterbreite setzen, natürliche volle Höhe bestimmen.
Horizontal eine ungebrochene Rich-Text-Zeile layouten; Absatzfragmente mit
QTextCursor/QTextDocumentFragment und Separator verbinden, keine toPlainText-
Umwandlung mit Verlust der Inline-Formatierung. Tabellen beim Tickerimport mit
klarer Umwandlungswarnung behandeln; vertikale Credits erhalten Tabellen.

Position aufwärts: region.bottom-speed*t; rechts→links entsprechend right-speed*t.
Gegenrichtungen starten bei region.top-textHeight bzw. left-textWidth und addieren
speed*t. Außerhalb der Box bzw. nach einem vollständigen Durchlauf transparent.
Schleife: Abstand zwischen Textanfängen P=textExtent+gap. Sichtbare Kopien aus
Schnittmenge des verschobenen Dokumentrechtecks mit der Region bestimmen; bei
negativer Bewegung z.B. Startposition=right-speed*t+k*P. Nur passende ganzzahlige
k zeichnen, Startphase mit k>=0 respektieren. Eine reine Modulo-Rücksetzung einer
Einzelkopie reicht nicht! Phase/Index gemeinsam aus absoluter Zeit ableiten.
Anzahl bleibt durch Fenstergröße/P begrenzt, unabhängig von vergangener Laufzeit.
Leere Texte, P<=0, ungültige/nichtendliche Werte und sehr große Quellzeiten abfangen.

Dauerbutton: ceil((Dokumentausdehnung+Fensterausdehnung)/speed * fps_num/fps_den).
Für bereits links getrimmte Clips verbleibende absolute Laufzeit berücksichtigen,
nicht den Ursprung neu setzen. Über vorhandene Trim-/Resize-Kommandos anbieten;
bei Konflikt zunächst Vorschlag anzeigen/ablehnen, niemals still überschreiben
oder ripplen. Kein künstliches 30-/60-s-Limit; tatsächliche MLT-Positionsgrenzen beachten.

## Ressourcen, Alpha und Threads

- Eigenes Offline-QTextDocument: loadResource() für alle externen Ressourcen
  verweigern. Import/Editor/Renderer müssen dieselben Regeln verwenden. Bilder,
  externe Stylesheets/URLs, CSS-url/@import und Skripte nicht unterstützen;
  unterstützte HTML/CSS-Untermenge normalisieren und wesentliche Verluste melden.
  Kein bloßer Regex als alleinige HTML-Sicherheitsprüfung, keine URL-Öffnung im Editor.
- Import atomar HTML und Formatierung übernehmen, Export als UTF-8-Datei. Danach
  ursprüngliche Datei entfernbar. Fontfamilien prüfen, definierter generischer
  Fallback und Warnung; keine Garantie identischer Layouts mit fehlenden Fonts
  auf anderen Maschinen. Keine automatische Font-/Web-Ressourceninstallation.
- QImage nur für Ausgabefenster/Frame, transparent initialisieren; setClipRect(),
  Translation und drawContents() mit sichtbarem Dokumentausschnitt. Keine Textur
  in voller Höhe eines 1.000-Zeilen-Dokuments. Layout nur bei HTML-/Font-/Breiten-
  relevanter Änderung invalidieren; Geschwindigkeit/Frame verschieben nur den Painter.
- Premultipliziert zeichnen, vor Übergabe in den vereinbarten MLT-RGBA-Vertrag
  korrekt umwandeln, ggf. getrennte Alphaebene wie im MLT-Qt-Vorbild bedienen.
  Hintergrundbalken ausschließlich in der Region; Standard aus. Kein eigener
  Audioinhalt; Audio der unteren Tracks muss im Kompositionstest unverändert bleiben.
- Qt-Dokumente nicht zwischen beliebigen MLT-Threads hin- und herreichen. Vorschlag:
  ein eigener serieller Qt-Renderworker pro lebendem Producer mit dessen Dokument,
  Layoutcache und sauberem Shutdown; Framepuffer/Snapshots unabhängig. Keine
  MLT-Service-Locks während blockierender Workeraufrufe halten. Gleicher Worker-
  Thread muss direkt ausführen können, um Selbst-Deadlocks zu vermeiden.
- QApplication/QGuiApplication vor Workerstart: vorhandene Shotcut-App verwenden,
  headless analog geprüftem MLT-Qt-Bootstrap mit offscreen initialisieren. Eine
  vorhandene reine QCoreApplication reicht für Fonts nicht aus. Initialisierung,
  Threadaffinität, parallele Instanziierung und Destruktion im echten melt-Prozess
  sind noch Pflichtnachweise; der kleine Qt-Test beweist diese Integration nicht.

## Persistenz und Undo

Eigenes Zustandsobjekt als Snapshot aller scrolltext.*-Werte. QUndoCommand nutzt
bestehenden UndoStack; Ziel über stabile Clip-/Produceridentität im Modell neu
auflösen, nicht veralteten Widgetpointer speichern. Vorbild extensions/transitions
und commands/filtercommands.cpp; kein Transitionkommando zweckentfremden.
Import/Presets atomar, Tippfolgen zusammenfassen, Dokumentinternes Undo nicht als
konkurrierenden zweiten Projekt-UndoStack anbieten. Neues Preset schreibt konkrete
Werte, Einzeländerung wird Custom. refreshConsumer/producerChanged-/modified-Pfad
und Modellaktualisierung nach Undo wie bestehende Producer integrieren.

## Phase-0-Nachweis und Grenzen

Tatsächlich durchgeführt: ein kleiner standalone C++/Qt-Gui-Compile, kein Shotcut-
oder MLT-Modulbuild. Quelle/Log/Bild ausschließlich unter build/scrolltext-phase0/.
Qt 6.10.2, QT_QPA_PLATFORM=offscreen, QGuiApplication, abgeleitetes QTextDocument.
Bestanden: formatierter Unicode-Text, sichtbare Textpixel bei transparentem Rand,
vollständig transparenter Start/Schluss, rechteckiges Clipping, gleicher Frame
bei gleicher rationaler Zeit (25000/1001 und 50000/1001), beliebiges Anspringen
aller vier Richtungen, geprüfte periodische Wiederholungs-/Grenzframes sowie
abgewiesene externe Ressourcenanforderung. Keine Fehler im abschließenden Probelauf.
Der Probe-Code ist bewusst kein verwendbarer ScrollText-Producer/Editor.

Nicht durchgeführt: eigener MLT-Service, echtes Video-/Audio-Compositing,
Trim/Split/XML-Roundtrip/Undo, Thread-/Headless-MLT-Lebensdauer, 1.000-Zeilen-
Export, HD/4K-/FPS-Matrix, AppImage, Font-/Tabellen-Vollabnahme oder Performance-
Benchmarks. Keine Produktionsfunktion und keine Echtzeitgarantie behaupten.

## Nächste Schritte nach ausdrücklicher Freigabe

1. Minimalen Producer samt Qt-/Worker-Lebensdauer und Alpha-Komposition im echten
   MLT-Graph absichern; Quellzeit/Cut/Split und rationales Timing zuerst testen.
2. Eigener Clip über Öffnen Andere und eigene scrollbar eingebettete Eigenschaften,
   WYSIWYG, vier Richtungen, Loop/Gap, interne HTML-Persistenz und Import/Export.
   Undo/Redo von Anfang an mitführen. Das ergibt praktisch verwendbare Phase 1.
3. Auf derselben Engine Region/Balken, Vorlagen und sichere Daueranpassung als
   Phase 2; Datenmodell berücksichtigt diese Einstellungen bereits.
4. Phase 3: Spezifikationstests A–J inklusive mindestens 1.000 Zeilen, Fonts,
   Zeitbasen/Alpha/Audio/Seeks/Projektzyklen, AppImage mit Prüfsumme und Manifest.

**Stopp nach Phase 0.** Die Dokumentation wird auf NanoTanks ausdrücklichen
Auftrag lokal committet. Kein Push, Merge/Release und keine weitere
Implementierung ohne neue Freigabe. SpeedZoom bleibt unverändert.

## Phase 1C: Quellkapazität und Clipauswahl

`nanotank_scrolltext` trennt die endliche virtuelle Generator-Kapazität
(vier Stunden wie Shotcuts normale Generatoren) von der anfänglichen In-/Out-
Auswahl. Alte kurze XML-Längen werden ohne Änderung der Clipauswahl erweitert;
Parent-`ignore_points=1` erhält absolute Seeks jenseits des initialen Out. Cuts
behalten ihre normalen Grenzen. Keine Vorberechnung der virtuellen Quelle,
keine Wellenformanalyse für den stummen Producer. Scrollbewegung, Schatten und
ursprüngliche Dauerberechnung unverändert. Echter15→120-Sekunden-Kanten-/Undo-/
Reopen-Test und vollständiger Export bestanden; Details:
[SCROLLTEXT-LENGTH-FIX.md](SCROLLTEXT-LENGTH-FIX.md).
