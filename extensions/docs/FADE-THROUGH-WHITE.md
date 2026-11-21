# Blende über Farbe

Copyright (C) 2026 NanoTank.

Zwei Videoclips auf derselben Timeline-Spur überlappen, den Übergang markieren
und in **Eigenschaften → Video** den Eintrag **Blende über Farbe** auswählen.
Neue Übergänge beginnen mit `#FEFEFE`. **Farbe auswählen…** öffnet
den Qt-Farbdialog. Alternativ einen deckenden Farbwert im Format
`#RRGGBB` eingeben und mit Eingabetaste oder Fokuswechsel übernehmen.
Ungültige Eingaben werden auf den gespeicherten Wert zurückgesetzt.
Farbauswahl, Hex-Eingabe und Farbmuster zeigen denselben Wert.
Farbänderungen sind rückgängig zu machen und werden im Projekt gespeichert.
Die Länge des Übergangs steuert die Dauer. Der unabhängige Audio-Übergang
verwendet weiterhin seine vorhandene Einstellung.

## Upstream-Integration

Der bisherige Fork-Stand `fa91eb0d` und der offizielle Tag `v26.11.15`
(`a95318e7`) hatten `34dde4fc` als gemeinsame Basis. Vor dem Merge lagen
62 Commits nur im Fork und 30 nur im Tag. Der lokale Merge `3f1c98d0`
liegt auf `feature/fade-through-white` und enthält den Tag in seiner
Abstammung. Git hat die Überlappungen in den Timeline-Kommandos, im
Timeline-Modell und im Hauptfenster automatisch aufgelöst. Auch beim
Wiedereinspielen der Weißblende in die Timeline-Kommandos und die deutsche
Übersetzung gab es keine ungelösten Konflikte.

Die drei von Upstream geänderten Windows-Workflow-Dateien wurden auf dem
bisherigen Stand des Forks belassen. Der gesamte Workflow-Baum ist bytegleich
zu `fa91eb0d`. Lokaler Build und SDK-Build melden Version 26.11.15.
Die gepinnte portable Qt-/MLT-/FFmpeg-Laufzeit und der Timeremap-Patch wurden
als bestehende Buildgrundlage beibehalten. Der Upstream-Quellstand der
Anwendung und der Stand ihrer Laufzeitabhängigkeiten sind getrennt gepinnt.

## Umsetzung

Der vorhandene Mix-Tractor behält aus Kompatibilitätsgründen den internen
Video-Dienst `fade_through_white`. Neue und bearbeitete Farbangaben werden als
`fade_color` gespeichert. Bei fehlender Farbangabe gilt `#FFFFFF` mit der
bisherigen Quantisierung. Eine Größenänderung erhält den gespeicherten Wert.
Die Dienstwahl wird wie bei SpeedZoom über das bestehende Undo-Kommando
ausgeführt. Beim Wegtrimmen und Wiederherstellen wird der gespeicherte
Mix-Tractor eingelesen. Die Effektliste aus `lumamixtransition.ui` wird wie
bei SpeedZoom zur Laufzeit ergänzt, sodass die Indizes der mitgelieferten
und benutzerdefinierten Wipes erhalten bleiben.

Der MLT-Dienst übernimmt die ursprünglichen Randframes direkt. Dazwischen
mischt er je ein Quellbild mit der deckenden Zielfarbe. Der mathematische Scheitel liegt zwischen
dem letzten A- und dem ersten B-Frame. Beide Phasen laufen mit abflachender
Steigung in den Scheitel. Bei gerader Länge sind sie symmetrisch. Bei ungerader
Länge erhält die B-Phase ein Sample mehr. Die Dauer des Übergangs und der
Audio-Dienst bleiben erhalten.

Bei RGBA8 bleibt bei Rundung auf die Zielfarbe eine Stufe des
Quellfarbanteils erhalten, wo dieser sich unterscheidet. Die Weißblende
behält ihre bisherige Begrenzung auf `#FEFEFE`. Von sich aus einfarbige
Quellbilder in der Zielfarbe können bereits diese Farbe zeigen.
Bei nur einem Frame bleibt A sichtbar, bei zwei Frames erscheinen
nur die beiden Randframes. Die Verarbeitung ist für den CPU-Modus vorgesehen.
Zum Öffnen eines Projekts mit diesem Effekt wird das NanoTank-Modul benötigt.

## Lokale Abnahme

Den isolierten Testbuild aus dem Checkout starten. Mit den bereits lokal
vorbereiteten Abhängigkeiten kann er über `bash extensions/build/local.sh`
neu gebaut werden.

```bash
SHOTCUT_NANOTANK_APPDATA="$PWD/appdata/fade-through-white" bash extensions/build/run-local.sh
```

In der Vorschau den Start, die Mitte und das Ende prüfen. Dann den Typ
wechseln, die Änderung rückgängig machen und wiederholen. Den Übergang
kürzen oder verlängern, das Projekt speichern und wieder öffnen. Für einen
Exportvergleich dieselbe Timeline einmal mit **Blende über Farbe** und
einmal mit der normalen Überblendung exportieren.

Der Medienregressionstest kann zusätzlich ein lokales Prüfprojekt mit
Medien und Exporten für Full HD und UHD 4K behalten. Der Befehl gibt den
Berichtspfad aus. Die zugehörigen Medien liegen im registrierten Lauf unter
`test-work/fade-through-white/`.

```bash
python3 extensions/tests/fade_through_white.py --keep-for-review
python3 extensions/tests/application.py
```

## Lokale Regression der Farbblende

- 30 Medienfälle bestanden. 18 Altprojektfälle bei 25, 30, 50 und 60 fps
  lieferten dieselben RGB-Messwerte und PCM-Prüfsummen wie der vorherige
  Prüfstand. Der Test öffnete den alten Dienst ohne Farbproperty.
- Die 200-ms-Fälle deckten `#FEFEFE`, `#FFFFFF`, `#000000`, `#FF0000`
  und `#4287D2` ab. Rot wurde zusätzlich in Full HD bei 25 fps und
  `#4287D2` in UHD bei 50 fps exportiert.
- In allen Medienfällen blieben die Randframes und die Dauer erhalten.
  Die Testclips lieferten weder ein Frame in der exakten Zielfarbe noch
  gleiche Nachbarframes. Das PCM war jeweils bitgleich zur normalen
  Überblendung. Die serialisierte Farbe und Vorschau-Seeks wurden geprüft.
- Der Shotcut-Anwendungstest bestand mit Hex-Eingabe, Ablehnung eines
  Alphawerts, Qt-Farbdialog, Undo/Redo, Größenänderung, Wiederöffnung und
  Export mit gespeicherter Farbe. Der zusätzliche SpeedZoom-Exportjob
  mit niedriger Priorität lieferte im ersten Lauf eine leere Datei.
  Im Wiederholungslauf waren beide Job-Exporte dekodierbar und bild- sowie
  tongleich. Alle 17 lokalen CTest-Fälle bestanden.

Der aktuelle manuelle Lauf liegt unter
`test-work/fade-through-white/export-rgdppi0i/`. Der Bericht liegt unter
`test-work/reports/9e0ad785871f4ee995f1f1e9012558b8/`, der
Anwendungsbericht unter `test-work/reports/e6a52a52a72a4a8482fa1d7138d5937f/`.

## Historische Regression der Weißblende nach der Scheitelpunktkorrektur

Der lokale Linux-Build mit MLT 7.36.1 bestand 18 Medienfälle. Die
Kurzzeitmatrix deckt ab:

| Bildrate | Geprüfte Übergangslängen in Frames |
| --- | --- |
| 25 fps | 3, 5, 6, 8 |
| 30 fps | 3, 6, 7, 9 |
| 50 fps | 5, 10, 11, 15 |
| 60 fps | 6, 12, 13, 18 |

Zusätzlich bestanden zwei 200-ms-Exporte in Full HD bei 25 fps und UHD bei
50 fps. In allen Fällen wurden die Dauer, die Quellfarben der Randframes und
die RGB-Kurve geprüft. Die Testclips lieferten weder ein vollständig weißes
Bild noch identische benachbarte Bilder im Übergang. Der dekodierte
48-kHz-PCM-Ton war bitgleich zur jeweiligen normalen Überblendung. Der
Graph-Test prüfte Undo/Redo, XML-Roundtrip sowie Sprünge in der Vorschau.
Der Shotcut-Anwendungstest bestand einschließlich Typwechsel, Trimmen,
Vorschau, Wiederöffnung und Export des gespeicherten Projekts. Die 17
lokalen CTest-Fälle bestanden ebenfalls. Der Anwendungsbericht liegt unter
`test-work/reports/ac8e57fb853e4a3c84b36099aea4b44f/`.

Der aktuelle manuelle Lauf mit Testmedien und Exporten liegt unter
`test-work/fade-through-white/export-0c8ur65u/`. Die Messwerte liegen unter
`test-work/reports/29010309169c42488c6e354be26108fe/`.

## Historische Tests der ursprünglichen Fassung

- MLT 7.36.1 und FFmpeg, jeweils 25 fps. 1920 × 1080 mit 9 Frames und
  3840 × 2160 mit 10 Frames bestanden. Im verlustfreien RGB-Export wurden
  alle Pixel der Übergangsframes geprüft. Der erste und letzte Frame
  entsprechen A und B. Frame 5 beziehungsweise Frames 5 und 6 sind
  vollständig `#FFFFFF`.
- 48-kHz-PCM aus zwei verschiedenen Tonquellen war in beiden Auflösungen
  bitgleich zum jeweiligen Export der normalen Überblendung. Der Graph-Test
  bestätigte dieselbe Audio-Dienstinstanz nach Typwechsel und Undo/Redo,
  den XML-Roundtrip und Sprünge in der Vorschau.
- Geprüfte Ausgabeformate sind FFV1 und PCM. HDR, GPU-Verarbeitung und
  Echtzeitwiedergabe in UHD wurden nicht qualifiziert.
- Der isolierte Shotcut-Anwendungstest prüfte die Auswahl, die
  Audio-Crossfade-Einstellung, Undo/Redo, Größenänderung, Wiederherstellung
  nach Trimmen auf beiden Seiten, Vorschau und Wiederöffnung. Aus dem
  gespeicherten Shotcut-Projekt gerendert entsprachen die Randbilder A/B
  und der mittlere Frame war exakt weiß. Der bestehende SpeedZoom-Test
  und seine beiden exportierten JobQueue-Aufträge bestanden ebenfalls.
- Der lokale Linux-Build mit MLT 7.36.1 bestand 17 von 17 CTest-Fällen,
  einschließlich SpeedZoom, ScrollText, Mix-Reihenfolge und Upstream-Tests.
  Der gemeinsame Qt-Projekttest mit SpeedZoom, ScrollText und neu
  berechnetem 8×-RIFE bestand inkl. Undo/Redo und Wiederöffnung.
- Cleanup bestand 14 Schutztests und den Qt-Test für die
  Seitenverhältnis-Korrektur. FrameRepair bestand 21 Medienfälle sowie
  den Qt-Kontrollfall ohne Bereinigungsempfehlung.
- Der netzlose Linux-SDK-Build mit Qt 6.10.3 und gepinntem MLT 7.41.0
  samt Timeremap-Overlay bestand 11 von 11 nativen CTest-Fällen. Die
  Timeremap-Prüfung mit dem gepatchten Core meldete null Fehler für
  Frameauswahl, konstante Geschwindigkeit und Seek-Reihenfolge. Der
  Weißblenden-Medientest bestand auch mit dieser SDK-Laufzeit in Full HD
  und UHD 4K mit exaktem Mittelweiß und bitgleichem PCM.
- Die vollständige Windows-, macOS- und AppImage-Paketmatrix war kein
  Bestandteil dieses lokalen Prüfstands.

Der frühere manuelle Medienlauf mit weißen Mittelbildern liegt unter
`test-work/fade-through-white/export-f3ylzw37/`. Die lokalen Berichte
für den Shotcut-Anwendungstest, die gemeinsame RIFE-Prüfung, den
Timeremap-Test und den SDK-Medientest liegen unter `test-work/reports/` mit den Kennungen
`825e9060d64949b083655efeb6863b15`,
`a0af559ccf8448a3a3acb14c75d3e8c7`,
`7f71173b8efd4e49b32e873de836899e` und
`57e52df684774b5a9e9e14fcd3430106`.
