# NanoTank RIFE Interpolator – Phase 2

Copyright (C) 2026 NanoTank. Stand: 25.10.2026.

## Bedienung

Die isolierte Review-Anwendung starten:

```bash
bash build/rife-phase2-review/open-review.sh
```

Die produktive Installation und deren Einstellungen werden nicht verwendet.
Das vorbereitete Projekt enthält einen auf Quellsekunden 5–9 getrimmten Clip
und einen zweiten Clip als Kontrolle gegen unbeabsichtigte Timeline-Änderungen.

1. Genau einen Video-Clip in der **Timeline** auswählen.
2. **Werkzeuge → NanoTank RIFE Interpolator…** öffnen.
3. Angezeigte Quelldatei und Quellbereich kontrollieren. Out ist hier das exklusive
   Ende in Sekunden; Shotcuts interner letzter Frame ist inklusive.
4. Faktor **2×, 4×, 8× oder 16×** und ein dauerhaftes **Ergebnisverzeichnis** wählen.
   Vorgabe ist `Videos/NanoTank RIFE` im Benutzerverzeichnis. Für den manuellen
   Test kann das bereits befüllte Prüfverzeichnis verwendet werden.
5. Die vorhandene RIFE-Binary und das Modellverzeichnis sind vorbelegt:
   `Rife/rife/rife-ncnn-vulkan` und `Rife/rife/rife-v2.3` im Benutzerverzeichnis.
   Bei anderer Ablage über **Auswählen…** ändern. Kein RifeShell-Aufruf nötig.
6. **Berechnen / wiederverwenden** startet die Verarbeitung. Fortschritt und
   aktuelle Verarbeitungsstufe werden angezeigt. Der Dialog ist nicht modal;
   Shotcut bleibt bedienbar. **Abbrechen**, Escape oder Schließen des laufenden
   Dialogs fordert einen kontrollierten Abbruch an und wartet auf die Bereinigung.
7. Nach Erfolg erscheint die persistente `.mov` automatisch in der **Wiedergabeliste**.
   Der Timeline-Clip wird nicht ersetzt, verschoben oder verlängert. Das Einfügen
   in die Wiedergabeliste ist normal rückgängig zu machen; die Datei bleibt erhalten.
8. Das Ergebnis bei Bedarf selbst in die Timeline legen und den vorhandenen Filter
   **Speed: Forward Only** benutzen. Änderungen seiner Kurve starten kein RIFE.

Die Verarbeitung verwendet die unveränderten Quellbilder und Originaltonspuren
des gewählten Bereichs. Clipfilter, Compositing und die Projektauflösung werden
nicht in das Zwischenvideo eingerechnet. Das Zwischenformat ist ProRes HQ/MOV,
all-intra, mit Faktor × Quellframerate und unveränderter Videodauer. Kopiertes
komprimiertes Audio bleibt paketgebunden; wenige Millisekunden Differenz an einer
Schnittgrenze sind möglich. Keine Audio-Verlangsamung oder Pitch-Korrektur in RIFE.

Ein bereits zeitveränderter Clip wird ausdrücklich abgewiesen: zunächst den
unveränderten Quellclip interpolieren und danach die Geschwindigkeitskurve setzen.
Übergänge, Generatoren, reine Audioclips und Mehrfachauswahl sind nicht unterstützt.
Es gibt keine Rampenpresets und keine automatische Timeline-Anpassung.

## Wiederverwendung und Fehler

Dateiname und JSON-Begleitdatei identifizieren ein Ergebnis anhand von Quellinhalt,
Quell-In/Dauer, Faktor, Binary, Modell und dem bestehenden CLI-Code. Eine spätere
Speed-Kurve gehört nicht zu diesem Schlüssel. Ein identisches Ergebnis im selben
Verzeichnis wird nach Hashprüfung erneut importiert, ohne RIFE zu starten.
Das kann mehrere Wiedergabelisteneinträge auf dieselbe Datei erzeugen, aber keine
zweite Mediendatei. Die JSON-Datei mit der `.mov` zusammen aufbewahren.

Fehlende Programme, nicht passende Schnittgrenzen, ungeeignete Quellen oder eine
beschädigte Cachedatei werden gemeldet. Bestehende Ergebnisse werden nicht
überschrieben. Bei beschädigten Dateien ein anderes Ergebnisverzeichnis wählen
oder die betroffenen eigenen Dateien bewusst selbst entfernen.

Während der Berechnung liegen Bilder und Encoderdateien ausschließlich in einem
eigens erzeugten `.nanotank-rife-*`-Unterverzeichnis des gewählten Ausgabeordners.
Bei Erfolg, Fehler und normalem Abbruch wird nur dieses eigene Verzeichnis entfernt.
Das Abbrechen beendet die CLI sowie deren RIFE-/FFmpeg-Unterprozesse als eigene
Prozessgruppe. Ein bereits vollständig veröffentlichtes Ergebnis bleibt erhalten.
Bei hartem Systemabbruch/Stromausfall kann ein solches Arbeitsverzeichnis liegen
bleiben; es wird nicht pauschal beim nächsten Start gelöscht.

Ein Projektwechsel während der Berechnung wird erkannt: das Ergebnis wird
gespeichert, aber nicht automatisch in ein inzwischen anderes Projekt importiert.
Die Statusmeldung nennt den Dateipfad zum manuellen Öffnen. In-/Out-Punkte sind
ein Snapshot beim Öffnen des Dialogs, keine Bindung an spätere Trim-Änderungen.
Wird die Quelldatei selbst während der Berechnung ersetzt, wird das Ergebnis
vor Veröffentlichung abgewiesen.

## Architektur

`extensions/rife/rifedialog.*` ist ein kleiner Qt-Widgets-Dialog im gemeinsamen
Shotcut-Binary. Die Aktion wird in `MainWindow::setupActions()` registriert.
`MultitrackModel::getClipInfo()` liefert In und Frameanzahl; Sekunden werden exakt
als Brüche aus der Projektframerate gebildet. Die originale Datei wird mit Shotcuts
bestehendem Ressourcenpfad-Helfer ermittelt. Das Modell wird dabei nicht verändert.

Der Dialog startet `gui_worker.py` per `QProcess`, ohne Shell und ohne blockierendes
Warten während der Berechnung. Der Adapter übernimmt nur Fortschrittsprotokoll,
Prozessgruppenabbruch, Prüfung und Cache-Veröffentlichung. Die Interpolation selbst
führt **dieselbe `interpolate.py` aus Phase 1** aus. Beide Python-Dateien werden
beim Build als Qt-Ressourcen eingebettet und für den Prozess vorübergehend entpackt;
keine zweite Interpolationsimplementierung oder Abhängigkeit vom Quellcheckout.

Nach Prüfung wird die fertige Datei atomar ohne Überschreiben veröffentlicht und
über Shotcuts normale `Playlist::AppendCommand` mit Undo importiert. Projektidentität
und Quellauswahl bleiben festgehalten. Der Adapter prüft außerdem die progressiven
Frame-Flags und die Original-Audiopakete, getrennt pro Audiospur.

Die Lösung benötigt derzeit **Linux/POSIX, Python 3.11+ sowie Host-FFmpeg/ffprobe**
mit ProRes-Unterstützung und die vorhandene RIFE-ncnn-Vulkan-Installation. Python
und Host-FFmpeg erben nicht die Qt-/Bibliothekspfade der portablen Shotcut-App.
Es werden keine Systempakete installiert oder automatisch nachgeladen.
RIFE-Gerät 0 und Threads 2:2:2 bleiben unverändert; keine automatische Optimierung.

Die bekannten Phase-1-Grenzen bleiben: progressive CFR-SDR-Quellen mit PTS-Anfang 0,
mindestens zwei Frames, Quellframe-genaue Schnittgrenzen. Bei unterschiedlicher
Projekt-/Quellframerate können nicht ausgerichtete Grenzen sauber fehlschlagen.
RIFE arbeitet mit RGB8, keine zusätzliche HDR-/10-Bit-/Alpha-/Rotationsgarantie.
Die Quellframeperiode am Ende nutzt nach Möglichkeit das folgende Bild als Kontext.

Die neue GUI verändert den bestehenden Zeitfilter nicht. Der bekannte FFV1-
Metadatenfehler eines direkten MLT-/GUI-Exports mit `timeremap` bleibt von der
ProRes-Zwischendatei zu unterscheiden. Der bereits geprüfte progressive CLI-
Exportpfad steht weiterhin zur Verfügung; kein allgemeiner GUI-FFV1-Fix behauptet.

## Testnachweise

Die RIFE-Testtreiber verwenden inzwischen die [zentrale Testverwaltung](TEST-CLEANUP.md):
neue Regressionen laufen unter `test-work/rife/` und räumen nach Erfolg auf.
`--keep-for-review` hält einen ausdrücklich benötigten neuen Reviewlauf zurück.
Der unten genannte ältere Phase-2-Prüfstand bleibt für NanoTanks manuelle Abnahme erhalten.

**Vollständiger GUI-Weg bestanden**, mit frischem Marker
`build/rife-gui-0ohlf5ui/gui-passed.json`. Testtreiber ist nur im SDK-Testbuild aktiv.
Er benutzt echte Qt-Mausereignisse für Menü und Schaltflächen, den normalen
Timeline-Auswahlpfad, den echten Prozessadapter und die tatsächliche RIFE-Binary.
Timeline-Testdaten und die Auswahl werden per Modell aufgebaut; kein automatisierter
Drag-and-drop-Nachweis und kein automatisierter nativer Dateiauswahldialog.

Die finale ausgewählte `Test.mp4` ist 1440×1080/25 fps, progressiv, zehn Sekunden,
mit AAC-Stereoton/48 kHz. Sie wurde zwischen früheren Prüfläufen ersetzt; der
bestandene finale Lauf bezieht sich auf SHA256
`7b3ad2b41083668ac905b487a514d161b80a2fc5b6f6bb90cac02f889b6fe835`.
Quelle beim abschließenden Vergleich unverändert. Die Projektframerate ist 25 fps.

| Prüfung | Tatsächliches Ergebnis |
|---|---|
| Timeline-Auswahl | Clip 0, Quell-In 125, Out 224 inklusive, 100 Frames = 5–9 s |
| Echter Menüweg | Werkzeuge-Aktion per Maus → sichtbarer Dialog → Start per Maus |
| Faktoren im Dialog | alle vier Werte 2/4/8/16 vorhanden |
| Vollständiger GUI-Rechenlauf | 8× mit bestehendem rife-v2.3, Gerät 0, keine Optimierung |
| GUI-Ergebnis | 800 Frames / 200 fps / 4,000000 s, alle progressiv und Intra |
| Video-Zeitstempel | alle 800 PTS geprüft, 0–3,995 s in 5-ms-Schritten |
| Originalaudio | AAC-Pakete pro Spur unverändert zum gleichen Quellausschnitt; Dauer 4,003 s |
| Automatischer Import | neuer Eintrag, in Shotcut genau 100 Projektframes / vier Sekunden |
| Wiederverwendung | zweiter Start importiert dieselbe persistente Datei, ohne erneutes RIFE |
| Fehler | absichtlich nicht vorhandene RIFE-Binary gemeldet, kein Import |
| Abbruch | laufender zusätzlicher 16×-Job in RIFE-Phase beendet, eigene temporäre Dateien entfernt |
| Persistenz | ausschließlich fertige 8×-Datei mit JSON bleibt nach Abbruch erhalten |
| UI reagiert | 5774 Qt-Timer-Ereignisse während des Tests, Abbruch per Schaltfläche erreichbar |
| Timeline unverändert | beide Clips behalten In/Out/Dauer/Position, zweiter Clip startet weiterhin bei Frame 100 |
| Speed-Filter in Review-App | Metadaten `speedForward` vorhanden |

Unabhängiger Vergleich der ersten und letzten Originalbild-Anker nach ProRes-
Kodierung: Ausgabezeit 0 ↔ Quelle 5,00 s und Ausgabezeit 3,96 ↔ Quelle 8,96 s.
RGB-MAE 1,108/1,096 und PSNR 45,41/45,32 dB, bei absichtlich verlustbehaftetem
ProRes-Zwischenformat. Dies ist keine Behauptung bytegleicher Videoneukodierung.
Messwerte: `build/rife-gui-0ohlf5ui/independent-check.json`.

Aus genau dieser GUI-Datei wurde anschließend ein echter vollständiger
MLT-Rampenexport mit der bereits geprüften unveränderten Shotcut-26.9.27-Laufzeit
erzeugt: `build/rife-phase2-ramp/`. Beide Audio-Modi 134 Frames/25 fps/5,36 s,
257280 Samples/Kanal, progressive Field Order und keine Interlaced-Frames.
Die unabhängigen Bildreferenzen weisen zusätzliche RIFE-Bilder und zeitliche
Abdeckung des Quellendes nach. Kein RIFE-Neulauf für die Kurve; `--full-source`
betrifft hier ausschließlich das separate Testprojekt, keine GUI-Timeline-Automatik.
Bekannte Rundungsgrenze des Zeitfilters bleibt unverändert.

Weitere tatsächlich ausgeführte Prüfungen:

- Frischer isolierter SDK-Build, Qt 6.10.3 / MLT 7.41; acht bestehende native Tests
  bestanden (3,29 s). Review-Binary ist der neue Fork-Build 26.10.25, keine
  vorgetäuschte 26.9.27-Oberfläche. Runtime-Basis und separater Exporttest sind 26.9.27.
- `build/rife-worker-0psvhf__/passed.json`: echte RIFE-Faktoren 2/4/16 auf einem
  ausdrücklich synthetischen 64×36-/25-fps-Testbereich von zwei Frames, Start 0,04 s,
  Dauer 0,08 s. 4/8/32 Frames bei 50/100/400 fps, Audio-Pakete erhalten.
  Wiederverwendung aller Varianten, Ablehnung einer absichtlich beschädigten
  Cachedatei ohne Überschreiben und temporäre Bereinigung bestanden.
- Vorheriger vollständiger GUI-Lauf `build/rife-gui-8w15zc67/` ebenfalls bestanden.
  Danach wurden Quelländerungsschutz, explizite Importdauer und Filterverfügbarkeit
  ergänzt und der komplette finale GUI-Lauf mit neuem Arbeitsbaum wiederholt.
- Erster GUI-Prüflauf `build/rife-gui-6f633bgo/` ohne Erfolg-Marker; kontrolliert
  beendet, nicht als bestanden ausgewiesen. Damalige Logs erlauben keine belastbare
  Ursachenfeststellung. Der Test erkennt einen frühen GUI-Fehler jetzt sofort und
  protokolliert ihn; die beiden nachfolgenden vollständigen Läufe bestanden.
- Erster Buildfehler durch falschen MLT-Enum-Namen korrigiert; neuer Build erfolgreich.
  VAAPI-Probe-Warnungen der normalen Shotcut-Thumbnail-/Decoderinitialisierung stehen
  im Testlog; der tatsächliche RIFE-Prozess verwendet die vorhandene Binary/GPU 0.
- Python-Syntax und `git diff --check` bestanden. Hashprüfung bestätigt unveränderte
  RifeShell und RIFE-Binary. SpeedZoom-/ScrollText-Quellen nicht geändert.

Die grafische Prüfung lief offscreen mit Dummy-Audio und echten Widgets. Der
Dialog-Screenshot wurde angesehen; eine laufende Desktop-Sichtprüfung, Hörabnahme,
Lip-Sync-Prüfung, Projektwechsel-Stresstest und native Dateipicker-Bedienung sind
damit nicht vorweggenommen. Für alle diese Fälle ist der isolierte Review-Start bereit.

## Konkrete manuelle Prüfschritte

1. Review-Start oben ausführen, den ersten Timeline-Clip anklicken. Das zweite
   Kontrollsegment beginnt nach vier Sekunden und soll dort bleiben.
2. Werkzeuge → NanoTank RIFE Interpolator. Quelle und Bereich 5,000000–9,000000 s
   kontrollieren. 8× wählen; das manuelle Testprofil zeigt auf das bereits gefüllte
   Ergebnisverzeichnis. Starten: Wiederverwendung und erneuter Wiedergabelistenimport
   müssen ohne RIFE-Berechnung erfolgen. Es gibt nur eine zugehörige Mediendatei.
3. Ein eigenes neues Ergebnisverzeichnis wählen, beispielsweise unter Videos,
   dann 2× oder 8× berechnen. Fortschritt ansehen; Shotcut soll weiter reagieren.
   Anschließend Wiedergabelisteneintrag, Dauer vier Sekunden und erhöhte Framerate
   in dessen Eigenschaften prüfen. Der Timeline-Clip und das zweite Segment bleiben.
4. Ergebnis selbst auf die Timeline legen und Speed: Forward Only hinzufügen.
   Kurve ändern; kein RIFE-Prozess darf dadurch starten. Für eine längere Zeitlupe
   die Timeline selbst passend trimmen/verlängern; das Tool tut dies nicht automatisch.
5. Einen noch nicht berechneten Faktor wählen und während der RIFE-Berechnung
   abbrechen. Nach der Bereinigung sollen weder ein unvollständiger Import noch
   ein `.nanotank-rife-*`-Arbeitsordner dieses Jobs übrig bleiben. Vorhandene fertige
   Dateien müssen erhalten bleiben.
6. Für einen Fehlerfall im Dialog einen nicht vorhandenen RIFE-Pfad eingeben und
   starten. Meldung prüfen, danach den korrekten Pfad wiederherstellen.
7. Originalton und Bewegungsqualität im Zwischenclip prüfen; die zwei Dateien
   `build/rife-phase2-ramp/ramp-pitch0.mkv` und `ramp-pitch1.mkv` erlauben zusätzlich
   den Hörvergleich der vorhandenen Zeitfilter-Modi. Diese Kurve ist nur ein
   Testfixture, kein neues GUI-Preset.

`build/rife-phase2-review/RIFE-Review.desktop` ist zusätzlich als lokaler Starter
vorbereitet; gegebenenfalls im Dateimanager als ausführbar bestätigen. Die
verlässliche Startvariante bleibt das oben angegebene Shellskript.

Alle alten Prüfbäume und Phase-1-/1B-Arbeiten bleiben erhalten. Auf
`feature/rife-interpolator`, keine produktive Installation oder Einstellungen
verändert. Kein Commit, Push, Merge oder Release.
