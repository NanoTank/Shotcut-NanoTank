# ScrollText: HTML-Import und Formatierungstreue (29.10.2026)

Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later

Stand: `feature/nanotank-integration`, HEAD `5d52304`, uncommittet.
Technisch geprüft; endgültige visuelle Abnahme durch NanoTank offen.
Keine Änderung an RIFE, SpeedZoom, MLT-Core-Patch oder ScrollText-Bewegungsrenderer.

## 1. Bestandsaufnahme und belegte Ursachen

ScrollText benutzt weiterhin QTextDocument/QPainter mit festem 96-DPI-Projektlayout.
Es ist ein Rich-Text-Generator, kein Browser. Qt parst Inline-CSS und interne
Stylesheets und serialisiert das Ergebnis für Editor und Projekt wieder als HTML.
Der bisherige Import entfernte Bilder, Linkziele und Hintergrundbild-URLs bewusst;
der Ressourcenlader blockiert externe Ressourcen. Dabei gab es nur einen allgemeinen
Hinweis auf möglichen HTML-Verlust, keine inhaltsspezifische Rückmeldung.

| Eigenschaft | Tatsächlicher bisheriger Befund | Neuer Stand |
|---|---|---|
| Schriftfamilien, pt/px-Größen, Fett/Kursiv/Unterstreichung, `s` | grundsätzlich unterstützt; verfügbare Fonts bestimmen die Glyphen | unverändert |
| CSS-Klassen, interne Stylesheets, Vordergrundfarben | unterstützter Teil wird in explizite Formate aufgelöst | unverändert |
| `letter-spacing` in px/pt | Qt kann es **zeichnen**, aber `toHtml()` lässt es weg: echter Serialisierungsverlust | gezielt erhalten, einschließlich negativer Werte und gemischter Textläufe |
| `word-spacing` | wird von Qt bereits serialisiert | unverändert |
| `<del>`, `<ins>`, `<mark>` | Qt 6.10 ignoriert die jeweilige Standardsemantik | durchgestrichen, unterstrichen, schwarz auf gelber Hervorhebung; explizite innere Stile bleiben wirksam |
| Vorder-/Hintergrundfarben, RGBA, Transparenz | unterstützt; bestehende geringe RGBA-Rundung beim HTML-Rundlauf | unverändert |
| Ausrichtung, Absätze, Überschriften, Zeilenhöhe | grundsätzlich vorhanden, auch `line-height:1.5`; Layoutdetails unterscheiden sich vom Browser | unverändert |
| Tabellen, Zellformatierung, verbundene Zellen | grundsätzlich vorhanden; andere automatische Spalten-/Abstandsberechnung als im Browser | unverändert |
| CSS `text-shadow`, `opacity`, relative `font-size` in em/rem/% | im geprüften Dokument nicht übernommen | konkrete Hinweise für nachweisbar zugeordnete, erkannte Werte |
| Flex/Grid und absolute/fixierte Positionierung | keine entsprechende Browserlayout-Engine | konkrete Hinweise bei erkannten aktiven Deklarationen |
| Unicode, Sonderzeichen, Bidirektionalität | Qt-Shaping, abhängig von installierten Fonts | UTF-8, Griechisch, Hebräisch, kombinierende Zeichen und HTML-Entities geprüft |
| Zeichenkodierung | Qt fiel bei `windows-1252` auf UTF-8 zurück; früher konnten Ersatzzeichen entstehen | explizite Dekodierung, zusätzliche Windows-1252-Abbildung, Ablehnung ungültiger/unkannter Kodierungen |

Qt dokumentiert einen HTML-/CSS-Teilumfang, keine vollständige Browserkompatibilität:
[offizielle Qt-Dokumentation](https://doc.qt.io/qt-6/richtext-html-subset.html).
Diese Seite beschreibt inzwischen auch neuere Qt-Versionen; maßgeblich für obige
Aussagen sind die tatsächlich ausgeführten Tests mit der gebündelten **Qt 6.10.3**.
Die dort inzwischen genannte Unterstützung für `del` seit 6.11 wird nicht für
unsere Laufzeit vorausgesetzt.

### Verlust gegenüber abweichender Darstellung

- **Echter Verlust:** Im direkten Qt-Ausgangsdokument hat „Abstand“ 4 px
  Zeichenabstand; nach dem alten Import fehlt er. Der neue Import ist für das
  gesamte betreffende Qt-Fixture bildgleich zum direkten Qt-Ausgangsdokument.
- **Echter Verlust:** Durchstreichen/Unterstreichen/Markieren fehlen bei den drei
  HTML-Tags. Die neue Darstellung entspricht ihren Browser-Standardstilen besser.
- **Engine-Unterschied:** Tabellenbreite und Zellen bleiben vorhanden, Qt verteilt
  die Spalten aber anders. Überschriften-/Absatzmargen und relative Überschrift-
  Schriftgrößen weichen bereits **vor** unserem Import vom Browser ab.
- **Bestehende Quantisierung:** Im RGBA-Fixture unterscheiden sich direktes Qt-
  HTML und bisheriger Import um maximal 2 RGB-Stufen und 1 Alpha-Stufe durch die
  HTML-Serialisierung der Alpha-Bruchteile. Kein entferntes Hintergrundformat;
  die neue nicht betroffene Importausgabe bleibt zum alten Import bildgleich.
  Diagnose: `test-work/reports/82763ff7422242959c7445b759b5d4a7/pixels.json`.

## 2. Gezielte Änderungen

`scrolltexthtml.h` ergänzt den bestehenden Import, ohne den Renderer zu ersetzen.
Für `del`/`ins`/`mark` werden unterstützte äußere Rich-Text-Tags eingefügt; die
ursprünglichen inneren Tags, Attribute und CSS-Selektoren bleiben beim Parsen
vorhanden. Das unterstützt auch verschachtelte und individuell gefärbte Abschnitte.

`exportHtml()` ergänzt ausschließlich Dokumente mit absolutem Zeichenabstand.
Es markiert betroffene Textläufe auf einer Dokumentkopie mit temporären eindeutigen
Ankern, lässt Qt die komplette Tabellen-/Blockstruktur exportieren und ersetzt
die Marker durch `letter-spacing`-Spans. Die Marker werden nicht gespeichert und
das Editor-Dokument wird nicht verändert. Bei Dokumenten ohne solche Textläufe
bleibt das bisherige `toHtml()`-Ergebnis exakt erhalten. Die gleiche Serialisierung
gilt für Import, Bearbeitungen, Rich-Text-Paste und HTML-Export. Kein eigener
Tabellenrenderer, keine privaten Qt-APIs und keine zusätzliche Browserbibliothek.

Importe speichern zusätzlich `scrolltext.import.original` und
`scrolltext.import.bytes` (Base64) im bestehenden undo-fähigen Quellzustand.
**Original-HTML speichern…** gibt die unveränderten importierten Dateibytes samt
ursprünglicher Kodierung zurück; normale HTML-Exporte enthalten dagegen das
bearbeitete Rich-Text-Ergebnis in UTF-8. Bei Rich-Text-Paste ist die Originalvorlage
der zuletzt eingefügte Unicode-HTML-Ausschnitt, gespeichert als UTF-8.
Spätere Text-/Font-/Tempoänderungen überschreiben die Originalvorlage nicht.
Ein neuer Import ersetzt sie mit einem Undo-Schritt. Projektdateien werden dadurch
um die Vorlage und deren Bytekopie größer; Undo nutzt Qt-Daten mit impliziter Teilung.

UTF-Kodierungen und von QStringConverter erkannte deklarierte Kodierungen werden
explizit geprüft. Windows-1252 wird zusätzlich mit fester Zeichentabelle dekodiert,
einschließlich Euro-/Anführungszeichen. Ungültige oder unbekannte Kodierungen
werden abgewiesen, bevor Editor oder Projekt verändert werden. Keine automatische
Zeichenersetzung und kein Raten einer nicht deklarierten Legacy-Kodierung.

## 3. Import-Rückmeldungen und ihre Grenzen

Unter dem Editor steht bei Bedarf ein nicht modaler **Hinweis zum letzten Import**.
Benannt werden erkannte verlorene CSS-Eigenschaften, tatsächlich entfernte Bilder/
Linkziele und tatsächlich blockierte Ressourcen. Für `text-shadow` wird der bereits
vorhandene native ScrollText-Schatten als Bedienalternative genannt. Er ist ein
globaler Effekt und kein automatischer Ersatz für mehrere lokale CSS-Schatten.

Ein kleiner Lexer unterscheidet Tags, Attribute, Kommentare, Strings und rohe
Script-/Stylesheet-Bereiche. Für bekannte problematische CSS-Deklarationen prüft
ein ausschließlich diagnostischer Farbmarker in einem blockierten Qt-Dokument,
ob der Selektor überhaupt sichtbaren Text erreicht. Der Marker wird gegen bereits
vorhandene Farben abgesichert. Unbenutzte Regeln, Kommentare, Script-Inhalte,
erkannte neutrale/überschriebene Werte und erhaltene Zeichenabstände warnen nicht.
Bei mehrdeutigen `all`-/Font-Shorthand-Kaskaden wird bewusst nicht geraten.

**Dies ist kein vollständiger CSS-Validator.** Unbekannte Eigenschaften, komplizierte
Werte, bedingte Stylesheets, Variablen und komplexe Reset-/Vererbungskaskaden werden
nicht lückenlos diagnostiziert. Ein fehlender Hinweis ist keine Zusage vollständiger
Browsergleichheit. Bei `text-shadow` wird konservativ eine erkannte einzelne
Schattenangabe geprüft. em/rem-Zeichenabstände werden nicht als px-Unterstützung
ausgegeben. Webfonts, externe Stylesheets/Bilder, Browsercontainer und sonstige
Browsertexteffekte bleiben eingeschränkt oder blockiert. Keine spekulativen
Pauschalwarnungen für jedes HTML-Dokument.

Der horizontale Ticker bleibt entsprechend der abgenommenen Gestaltung einzeilig:
Absätze, Zeilenumbrüche und Tabellenzellen werden mit Trennzeichen zusammengeführt.
Das ist eine beabsichtigte Bewegungsdarstellung; gespeichertes vertikales HTML und
Originalvorlage bleiben erhalten. Positionierung erfolgt weiterhin über normale
Shotcut-Filter; keine eigene neue Positions-/Maskenfunktion.

## 4. Tatsächlich ausgeführte Prüfungen

- Gepinnter isolierter SDK-Bau: `build/scrolltext-html-sdk.log`, native Suite
  **11/11 bestanden**. Bestehende Referenztests und deren Testregistrierung erhalten.
- Neuer nativer HTML-Test: Semantik, Klassen/Stylesheets, Format-/Unicode-/RGBA-
  Dokumente, Ressourcenentfernung, Kodierungen, konkrete Hinweise und Gegenbeispiele
  gegen Fehlwarnungen. Zeichenabstand in Tabellen, pt/px, negative Abstände,
  gemischte Fonts/Styles/Entities/Zeilenumbrüche: fünf Rundläufe ohne Bilddrift.
- Neu importiertes Spacing-Dokument: vertikal/horizontal × Loop an/aus ×
  **25/30/50/60 fps**, mit nativem Schatten. Gleiche Bilder bei gleicher Quellzeit,
  Rückwärts-/Vorwärts-Seeks, echte MLT-Cuts und XML-Speichern/Laden geprüft.
- Langes Dokument mit 500 Absätzen und 150 px Schrift, vertikal/horizontal vermessen.
- Echter Qt-/Projektlauf: Dateien und Zwischenablage, korrekte semantische Stile,
  Hinweistext, Originalexport bytegleich (auch Windows-1252), ungültiges UTF-8
  unverändert abgewiesen, atomare Imports mit Undo/Redo, Zeichenabstandsexport/
  Reimport bildgleich, Speichern/Neuladen nach Entfernen der Originaldatei.
- Bestehender echter GUI-/Motionlauf: vier Richtungen, acht Loop-/Once-Exporte
  bei 25/30/50/60 fps, Schatten, Split/Trim, Vorschau-/direkte-/JobQueue-Ausgabe
  und PCM-Audio verglichen. Der alte manuell abgenommene Phase-1C-Projektexport
  bleibt bildbyte- und audiosamplegleich.
- Vollständige erneute Schriftgrößen-/Längenregression: echte Eingaben 20/80/150 pt,
  150-pt-Preview/Export, reale Clipkanten 15→120→30→120 Sekunden mit Undo/Redo,
  **3000 Frames** Queue-/Direktexport, späte Seeks und 50 transparente Endframes
  ohne Loop bestanden. Bericht: `test-work/reports/5323b3f6a3d3416293a4c179574e77a7/`.
- Zwölf neue vollständige Vorher-/Nachher-Alpha-Master, drei HTML-Fixtures ×
  vertikal/horizontal × alter/neuer Import bei 30 fps; vollständig decodiert,
  Frameanzahl geprüft, ohne Loop Anfang und Ende vollständig transparent.
  Zusätzlich 180 Frames neuer Import mit nativem Schatten und Loop.
- Drei echte Headless-Chrome-Screenshots des HTML-Ausgangsdokuments, eigener
  Browserdatenbereich. Ausschließlich im Test wurde der Browser-Bodymargin auf 0
  gesetzt, um Qt-Dokumentmargin 0 zu entsprechen. Sonstige Engine-Unterschiede
  bleiben sichtbar. Screenshots tatsächlich gesichtet, keine Echtzeit-Sichtabnahme
  der Videos durch NanoTank behauptet.

Endgültiger Gesamtbericht:
`test-work/reports/ecda72a8ff184f3bb48667172082ea2b/`.
Abschließende Hashprüfung aller vorherigen WIP-Dateien einschließlich unveränderter
Dokumenthistorie sowie unverändertem Core-Modul/Patch bestanden. Im gemeinsam neu
gebauten Modul zusätzlich der bestehende SpeedZoom-Blend-Test mit **1391 Fällen**
bestanden. Belege: `test-work/reports/2566566533e244509d768baf27b18a57/`.
Zusätzliche direkte Prüfung relativer Font-/Spacing-Werte an der gebündelten Qt-
Laufzeit: `test-work/reports/168542d2843d4e93aef56012b96a32cc/`.
Insbesondere kann Qt em-Zeichenabstände als Prozentabstand interpretieren; deren
Serialisierung wird hier weiterhin nicht unterstützt und deshalb konkret benannt,
statt sie mit der erhaltenen absoluten px/pt-Unterstützung gleichzusetzen.
Der reguläre Längentest wurde zusätzlich zuvor mit Bericht
`4495430d8d3144ac88745d3e77dfc8f0` bestanden; obiger neuerer Lauf qualifiziert den
endgültigen Spacing-Stand. Zwischendiagnosen bleiben erhalten: erster GUI-Lauf
`html-review-9c40t91g` scheiterte am bewusst neu getesteten Windows-1252-Fall;
der anschließende vorzeitige Testabbruch löste einen Qt-QML-Shutdown-Absturz aus.
Die ursprüngliche GUI-Referenz wurde separat erfolgreich kontrolliert. Ein späterer
nativer Zwischenlauf `html-review-qcwbl01r` scheiterte ausschließlich an
containerabsoluten `/work`-Pluginlinks; der Treiber verwendet nun sein privates
hostlokales Repository. Fehlgeschlagene Läufe werden nicht als bestanden gezählt.

## 5. Beispieldateien, Sichtvergleich und Wiederholung

Repositoryrelative Pfade; `test-work/` bleibt absichtlich außerhalb von Git.

- [Gesamte Vergleichsgalerie](../../test-work/scrolltext/html-review-gy5rhqsi/index.html).
- [Unterstützte Formate mit Tabelle/RGBA/Unicode](../../test-work/scrolltext/html-review-gy5rhqsi/supported.html).
- [Semantische Textstile](../../test-work/scrolltext/html-review-gy5rhqsi/semantic.html).
- [CSS-Zeichenabstand und verbleibende Einschränkungen](../../test-work/scrolltext/html-review-gy5rhqsi/losses.html).
- Im gleichen Verzeichnis: `*-browser.png`, `*-qt-source.png`, `*-before.png`,
  `*-after.png`; `*-before.html` und `*-import.html` sind konkrete Importergebnisse.
- `semantic-up-{before,import}.mp4`, `semantic-left-{before,import}.mp4` und
  entsprechende `supported-*`/`losses-*`: zwölf Sichtkopien auf Schwarz.
  Gleichnamige `.mkv` sind verlustfreie BGRA-Master **mit Transparenz**, `.mlt`
  sind die exportierten Generatorgraphen. `semantic-shadow-loop.*` zeigt den
  nativen Schatten und Loop. MP4 ist nur das Anzeigeformat, nicht der Alpha-Master.
- Privates Testprogramm mit unverändertem MLT-Patch:
  `bash test-work/scrolltext/html-review-gy5rhqsi/gui/open-review.sh`.
  Standardmäßig leer; Beispieldateien über **Import HTML…** laden.
  Eigenes Binary und eigene Anwendungsdaten, keine produktive Installation.
- Baseline vor dieser Aufgabe einschließlich WIP-Hashes und altem Modul:
  `test-work/scrolltext/html-baseline-60ai66cw/`.

```sh
python3 extensions/tests/scrolltext_html_review.py --keep-for-review --browser
python3 extensions/tests/scrolltext_e2e.py --application --timeline-length \
  --compare-review build/scrolltext-phase1c-final
```

Der Browservergleich erfordert auf diesem System die Freigabe für Headless-Chrome
außerhalb der Sandbox; Profile bleiben isoliert. Ohne `--browser` laufen die
übrigen Prüfungen mit derselben Workspace-Verwaltung. Erfolgreiche automatische
Läufe werden bereinigt, Diagnoseberichte behalten; ausdrücklich zur manuellen
Abnahme erzeugte Beispiele/Baselines bleiben geschützt, bis NanoTank freigibt.

## Auswirkungen und offene Abnahme

Bestehende Projekte werden beim Öffnen nicht automatisch neu importiert oder
migriert. Es gibt keine Veränderung der Bewegung, Laufdauer, Loop-Geometrie,
Schattenqualität oder nativen Bildrasterung. Sichtbare Änderungen betreffen neu
importierte `del`/`ins`/`mark`-Inhalte und bisher verlorene Zeichenabstände.
Bei gezielten späteren Editoränderungen werden vorhandene absolute Zeichenabstände
nun ebenfalls erhalten. Kein automatisches Vergrößern oder Verschieben der Timeline.

Weitere Browserlayout-/Fontmetriken-, Alpha-Rundungs- und CSS-Teilumfangsunterschiede
bleiben ausdrücklich dokumentiert. Neue Browserengine und Architekturumbauten sind
für die hier belegten Verbesserungen nicht erforderlich. Finale visuelle Abnahme
steht aus. Keine Commits, Pushes, Merges, Releases oder produktiven Änderungen.
