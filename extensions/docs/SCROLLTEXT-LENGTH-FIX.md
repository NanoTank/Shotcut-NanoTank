# ScrollText Phase 1C – Timeline-Längenfix manuell abgenommen

Stand 25.10.2026. NanoTank hat Verlängern, Verkürzen und Undo/Redo manuell
bestätigt. Der geprüfte Längenfix bleibt vollständig im Phase-1C-Abschluss
enthalten. Die folgenden technischen Nachweise dokumentieren seinen ursprünglichen
Prüfstand; aktueller Abschlussstand unter [SCROLLTEXT-PHASE-1C.md](SCROLLTEXT-PHASE-1C.md).

## Ursache und implementierte Korrektur

Shotcuts `MultitrackModel::trimClipOutValid` begrenzt das rechte Clipende anhand
der Producer-Quelllänge. ScrollText setzte bisher `length = out + 1`; damit war
die anfängliche Auswahl zugleich die dauerhafte Verlängerungsgrenze. Der echte
UI-Reproduktionslauf blieb beim Ziehen von 15 auf 120 Sekunden bei 375 Frames
(25 fps), Quelllänge ebenfalls 375.

Der native Producer stellt jetzt eine endliche virtuelle Quellkapazität von
vier Stunden bereit, entsprechend Shotcuts normalen Generatoren. Die bisherige
anfängliche In-/Out-Auswahl bleibt erhalten. Im Eigenschaftenwidget wird die
Kapazität nicht mehr durch `length = out + 1` überschrieben. Ein idempotenter
Property-Listener normalisiert auch aus alten XML-Projekten geladene kurze
`length`-Werte und `ignore_points = 0`; `ignore_points = 1` erlaubt dem Parent
Seeks jenseits seiner anfänglichen Out-Auswahl, während Cuts normal begrenzt
bleiben. Explizit größere Quelllängen werden nicht verkürzt.

`AudioLevelsTask` überspringt den stummen `nanotank_scrolltext`, damit keine
vierstündige virtuelle Quelle für Wellenformen durchlaufen wird. Keine Frames
werden vorab materialisiert. Bewegungs-/Layout-/Schattenalgorithmen wurden für
diese Korrektur nicht verändert. Keine neue automatische Abspanndauerberechnung.

Betroffene Implementierung: `extensions/mlt/scrolltext/producer_scrolltext.cpp`,
`extensions/scrolltext/scrolltextproducerwidget.cpp`,
`src/models/audiolevelstask.cpp`. Tests:
`extensions/tests/scrolltext.cpp`, `scrolltext_selftest.cpp`, `scrolltext_e2e.py`.
Alle übrigen vorhandenen Phase-1C-/Schriftgrößen-WIP-Dateien erhalten.

## Bestandene Prüfungen

- SDK-Build erfolgreich: `build/scrolltext-length-sdk-build.log`.
- Volle native CTest-Suite **11/11**, 3,91 s:
  `build/scrolltext-length-ctest.log`, einschließlich unveränderter SpeedZoom-Tests.
- Native Kapazitätsprüfung: alter XML-Producer mit length 375/Out 374 und
  ignore_points 0 wird auf Kapazität 360000 normalisiert, ohne Auswahländerung.
  15→120 Sekunden, Cut/In-Trim, unveränderte Phase, bewegter Loop bei 119 Sekunden,
  transparenter Nicht-Loop-Tail. `build/scrolltext-phase1c-length/native.log`.
- Echter QML-Mauskantentest: **15→120→30→120 Sekunden**, unveränderter In-Punkt,
  HTML/Tempo/Bewegungszustand und Phase. Mausereignisse erreichen die echte
  Timeline-Kante; die Qt-Drag-Schwelle wird durch weitere Mausbewegungen korrigiert.
- Shotcuts normale Undo-Gruppierung ausdrücklich geprüft: aufeinanderfolgende
  Trims derselben Kante werden zusammengefasst (15→120→30, Undo15/Redo30).
  Nach normaler Speichergrenze entsteht ein eigener Schritt (30→120,
  Undo30/Redo120). Kein Eingriff in allgemeinen Timeline-/Undo-Code.
- Projekt speichern/laden: V2 bleibt 3000 Frames lang; Frame 2975 hat dieselbe
  Phase, Frame 2976 bewegt sich weiter. Kein Audio-Wellenformdatenblock für die
  stille virtuelle Quelle. Loop aus ergibt vollständig transparentes RGBA bei 119 s;
  Undo stellt identischen Loop-Frame wieder her.
- Echter vollständiger **120-Sekunden-Queue- und Direktexport**, 25 fps,
  320×180, FFV1/BGRA über bewegtem Video mit aktivem nativen Schatten:
  alle **3000 Frames** bytegleich nach Dekodierung, PCM-SHA256 unverändert.
  Frames 2950/2999 bytegleich zur nativen Projektgraph-Referenz.
- Nicht-Loop-Projekt: separater tatsächlicher Export Frames 2950–2999,
  alle 50 Frames bytegleich zum reinen Videohintergrund. Kein festgehaltener Text.
- Vorausgehende Font-/HTML-/Schatten-/UI-Regression inklusive 20/80/150 pt und
  echtem 150-pt-Export bestanden. Acht Richtungs-/Loop-Exporte bei 25/30/50/60 fps
  und native Motion-Matrix bestanden. Alte Projekte aus 1A/1B/1B.1 und dem manuell
  bestätigten Phase-1C-Schriftgrößenstand: dekodiertes Video und PCM bytegleich.

Gesamtbericht: `build/scrolltext-phase1c-length/results.json`.
UI-Bericht: `length.mlt.length.json`; Screenshot: `length.mlt.timeline.png`.
Erfolgreicher detaillierter UI-Log:
`build/scrolltext-phase1c-length/length-appdata-25_f9v6q/shotcut-log.txt`.
Manifest `build-manifest.json` enthält Quell-/Binär-/Launcherhashes und bezeichnet
den tatsächlich getesteten WIP, keinen neuen Commit. Alle Artefakte isoliert und
außerhalb von Git; produktive Installation/Einstellungen unverändert.

## Manuelle Abnahme

Aus dem Repository starten:

```bash
bash build/scrolltext-phase1c-length/open-review.sh
```

Für das fertige 120-Sekunden-Projekt mit Video auf V1 und Ticker auf V2:

```bash
bash build/scrolltext-phase1c-length/open-review.sh "$PWD/build/scrolltext-phase1c-length/length.mlt"
```

Einen neuen Ticker z.B. auf 15 Sekunden kürzen und seine rechte Timeline-Kante
auf 120 Sekunden ziehen. Geschwindigkeit und Formatierung vergleichen, bei 119 s
suchen und abspielen. Verkürzen, Undo/Redo sowie Speichern/Laden prüfen.
Bei ausgeschalteter Endlosschleife muss nach dem Durchlauf der Hintergrund
unverändert sichtbar bleiben. Aufeinanderfolgende Trims derselben Kante können
wie bei anderen Shotcut-Clips in einem Undo-Schritt zusammengefasst werden.
Die virtuelle Generator-Kapazität beträgt endlich vier Stunden; dies ist keine
unbegrenzte Clipdauer und keine Vorberechnung von Frames oder Textkopien.

Alte Reviewbäume einschließlich `scrolltext-phase1c-fontsize` bleiben erhalten.
Keine neue Komfortfunktion zur automatischen Abspanndauer, keine Masken oder
Perspektive. Schattenqualität und SpeedZoom unverändert. Phase-1C-Abschlusscommit von NanoTank beauftragt; kein Push, Merge oder Release.
Manuelle Abnahme bestanden.

## Reproduktion und Entwicklungsverlauf

Der Vorfix-UI-Lauf `build/scrolltext-length-before` bestätigte die harte 375-Frame-
Grenze. Ein erster korrigierter Lauf erreichte wegen der Qt-Drag-Schwelle nur
2900 statt 3000 Frames; der echte Maushelfer korrigiert jetzt die Mausposition
anhand der tatsächlichen Dauer. Keine direkten Modell-Trim-Aufrufe als Ersatz.
Der nächste Lauf scheiterte an einer unzutreffenden Undo-Erwartung nach erneutem
Verkürzen (`length-appdata-xv_ikvr9/shotcut-log.txt`). Gemeinsamen
`TrimClipOutCommand::mergeWith` geprüft und den Test auf die normale Semantik
präzisiert; beide Gruppierungsfälle bestehen jetzt. Die fehlgeschlagenen Läufe
sind keine Erfolgsnachweise; beim Assertion-Abbruch trat zusätzlich ein Teardown-
SIGSEGV auf. Der vollständige abschließende Lauf schloss normal und erfolgreich.

Wiederholung des bestandenen Gesamtlaufs:

```bash
python3 extensions/tests/scrolltext_e2e.py --application --timeline-length \
  --output build/scrolltext-phase1c-length \
  --compare-review build/scrolltext-phase1a \
  --compare-review build/scrolltext-phase1b \
  --compare-review build/scrolltext-phase1b1 \
  --compare-review build/scrolltext-phase1c-fontsize
```

Milestones wurden im laufenden Arbeitsstand dokumentiert: zuerst Ursache und
noch fehlgeschlagener Test, dann Undo-Eingrenzung, bestandene Kanten-/native
Tests und abschließend obiger vollständiger Export-/Regressionsnachweis.
