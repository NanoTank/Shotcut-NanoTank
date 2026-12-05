# SpeedZoom und Blende über Farbe: Absturzdiagnose und Abnahme

## Betroffenes Paket

Das bei der Meldung laufende AppImage war bytegleich mit dem Paket zum
Quellstand `ea199d3f551859e027c7de294ec3d84cb33839eb`. SHA-256 des
betroffenen Pakets:

```text
70feccc962dc426d99251164c7a6bb3088ed861fe5d23d93e174c3e33ca412b5
```

Die Fehlerkorrektur liegt auf `fix/speedzoom-crash`.
`feature/adaptive-cadence-phase3` war vor dem Wechsel sauber und auf dem
Remote bei `c2301971eae56a5c5a9fcd74d524fabf53b3d6b7` gesichert.

Die beiden älteren Testpakete zu `51f9d1ca8736b90303eadfaf69850f7ed057a017`
und `2d7986d8` waren laut damaliger Dokumentation WIP-Builds. Die
ursprünglichen Paketdateien und die beiden Git-Objekte waren im aktiven
Checkout nicht verfügbar. Das aktive Remote lieferte für beide Abfragen
HTTP 422 und der Archivzugriff war nicht verfügbar. Damit ist kein
fehlerfreier historischer Vergleichspunkt mit diesen Paketen belegt. Ein
verursachender NanoTank-Commit und ein belastbarer Bisect bleiben offen.

## Gemeinsame Ursache

Die beiden gespeicherten SIGSEGV-Dumps wurden offline mit den Bibliotheken
aus dem betroffenen Paket ausgewertet. Beide zeigen denselben Aufrufpfad
bis zum MLT-Read-ahead-Thread.

```text
QtGui  QFontEngineFT::shouldUseDesignMetrics        +0x10
QtGui  QFontEngineFT::recalcAdvances
QtGui  QTextEngine::shapeTextWithHarfbuzzNG
QtGui  QTextLayout::draw
QtGui  QTextDocument::drawContents
MLT Qt filter_qtext.cpp, filter_get_image
MLT Qt qtblend, get_image
MLT    consumer_read_ahead_thread
```

In beiden Dumps ist `FT_Face` null. Im getrennten Experiment verwendete
`filter_qtext` dasselbe `QTextDocument` in zwei aufeinanderfolgenden
Renderthreads. GDB zeigte die Freigabe der FreeType-Faces beim Ende des
ersten Threads. Qt hält die Faces in Thread Local Storage. MLT hielt das
Dokument mit seinen Layouts in den langlebigeren Filtereigenschaften.
Die bestehende Sperre serialisierte das Zeichnen, konnte die
threadgebundenen Qt-Objekte aber nur während des Zeichnens schützen.

SpeedZoom, die Farbblende und Undo ändern die Timeline und lösen neue
Bildanforderungen aus. Der gemeinsame Absturzpunkt liegt beim Rich-Text-
Rendering im Wiedergabethread. In den beiden Fehlerstacks gibt es keinen
Hinweis auf eine fehlerhafte Freigabe der Übergangsobjekte oder auf eine
ungültige Referenz in der Undo-Historie.

## Korrektur

`qtext-render-thread.patch` führt im gepinnten MLT-Qt-Modul einen
Cache mit höchstens 32 Dokumenten je Renderthread ein. Ein Dokument bleibt
bei dem Thread, der es erstellt hat. Gleicher Text und dieselbe Seitengröße
können innerhalb dieses Threads weiterhin das Layout wiederverwenden.
Der Overlay-Bau gleicht die exportierten MLT-Qt-Dienste mit dem
Ausgangspaket ab und der Paketbau verifiziert die Prüfsummen von
`libmltcore.so` und `libmltqt6.so`. Die offiziellen Framework-
Bibliotheken und der Shotcut-Programmcode stammen aus dem identifizierten
Ausgangsstand. Das Test-AppImage wurde aus dem geprüften Anwendungsbestand
dieses Pakets und den neu gebauten Overlay-Modulen zusammengesetzt.

## Geprüfte Ergebnisse

| Prüfung | Ergebnis |
|---|---|
| Neuer Rich-Text-Lebensdauertest | Originalpaket Exit 1. Das MLT-Filterobjekt hielt ein Dokument eines beendeten Renderthreads. Korrektur Exit 0 mit identischen Pixeln nach erneutem Threadwechsel und korrekt sichtbarer Textänderung. |
| SpeedZoom-Mischfenster | Je 1.391 geprüfte Frames mit dem alten und dem neuen Paket. Werte 0, 3, 5, 8, 12 und 20 Frames, vier Bildraten, verschiedene Schnittpositionen, kurze Übergänge, unabhängiger Pixelvergleich und MLT-Objektlebensdauer. |
| Shotcut-Anwendungstest | SpeedZoom und Farbblende, Eigenschaften, Undo/Redo, Trimmen, Timeline-Wiedergabe, Speichern, erneutes Öffnen und Export bestanden. Die zwei JobQueue-Prioritäten lieferten identische Video- und Audiodekodierung. |
| Foto-Blitz | AppImage-Test einschließlich Shotcut-Dialog, positionsgebundenen Bearbeitungen, Projekt-Roundtrip und Export bestanden. |
| SpeedRamp und numerische Geschwindigkeit | AppImage-Test bei 25 und 30000/1001 fps mit Timeline- und Exportprüfungen bestanden. |
| Gepacktes MLT und Audio | Beide Overlay-Prüfsummen, 643 Ausgabeframes, Frameauswahl an der kritischen SpeedRamp-Grenze und bitgleiches PCM für beide Pitch-Modi bestanden. |
| Gepaarte Exporte mit Rich Text | Für SpeedZoom und Farbblende jeweils identische SHA-256-Werte der dekodierten Video- und Audioströme vor und nach dem Patch. |
| Isolierter GUI-Test mit sichtbarer Vorschau | SpeedZoom und Blende über Farbe jeweils per Maus aktiviert und per Undo auf die normale Überblendung zurückgesetzt. Beide Abläufe waren im abschließenden Lauf stabil. |
| Manuelle Abnahme von `f5487205` | Erfolgreich. Beide ursprünglich gemeldeten Abstürze traten bei der manuellen Prüfung nicht mehr auf. Die Abnahme deckte die geprüften Abläufe ab. |

Für den Laufzeitvergleich wurden je fünf Exporte eines 320 × 180-
Testprojekts pro Übergang und Paket auf zwei logischen CPUs ausgeführt.

| Übergang | Laufzeit vorher | Laufzeit nachher | Maximaler RSS vorher | Maximaler RSS nachher |
|---|---:|---:|---:|---:|
| SpeedZoom | 1,21 s | 1,20 s | 96.772 KiB | 90.244 KiB |
| Blende über Farbe | 0,14 s | 0,14 s | 95.320 KiB | 89.072 KiB |

Die Werte sind jeweils Mediane der fünf Messungen. Die Stichprobe zeigt
keine messbare Verschlechterung für diese beiden Exportprojekte.

Den neuen Test mit einem entpackten Test-AppImage ausführen:

```bash
python3 extensions/tests/qtext_thread_restart.py --appdir <entpacktes-AppImage>
```

## Test-AppImage

| Nachweis | Wert |
|---|---|
| Branch | `fix/speedzoom-crash` |
| Quellcommit des Pakets | `f5487205e22d7c528d65ff8a75fc1668513435ce` |
| Push | Paketcommit auf `origin/fix/speedzoom-crash` verifiziert |
| Lokaler Abnahmepfad | `/tmp/Shotcut-NanoTank-f5487205-x86_64.AppImage` |
| SHA-256 | `501f0116efcf20064c0722f22daebb46afa6ac120bca420a38f1a403564be4e1` |

Der Lebensdauertest reproduziert im Ausgangspaket die fehlerhafte Weitergabe
des Rich-Text-Dokuments. Die synthetische GUI-Abfolge löste die gemeldeten
Abstürze im Ausgangspaket nicht zuverlässig aus. Ein zusätzlicher Absturz
in einem isolierten Zwischenlauf ließ sich ohne verwertbaren Stacktrace
keiner Ursache zuordnen und trat in den abschließenden GUI-Läufen nicht
erneut auf.

Die aktive Instanz wurde zur Paketidentifikation ausschließlich lesend
geprüft. GUI-Tests liefen mit eigenem X11-Display, eigenem IPC-Pfad, eigener
Konfiguration und synthetischen Projektkopien. Das manuell abgenommene Paket
ist die ausführbare Vergleichsbasis für die Stabilität der beiden Funktionen.
Die Übernahme des Bugfixes nach `main` wurde ausdrücklich freigegeben.
Adaptive Frame Repair bleibt zurückgestellt.
