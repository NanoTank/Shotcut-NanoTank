# NanoTank Cleanup Phase 2A – FrameRepair

Copyright (C) 2026 NanoTank.

## Gesicherte Basis und Umfang

Phase 1 einschließlich Diagnoseoberfläche von NanoTank manuell abgenommen;
vollständiger lokaler Sicherungscommit **9b295f4**, NanoTank-Projektidentität,
auf feature/nanotank-cleanup. Kein Push, Merge oder Release. Folgende Änderungen
betreffen FrameRepair und seine Integration/Prüfungen; bestehendes AspectRepair
und andere Renderer bleiben erhalten.

## Analyse und Freigabevertrag

Eigener Qt-Tab im vorhandenen Cleanup-Fenster; Worker wie bei RIFE über Python 3
(Standardbibliothek), aber ausschließlich gebündelte FFmpeg-/FFprobe-Werkzeuge.
Kein mpdecimate. Vollständig decodierte Originalframes im nativen Pixelformat
werden SHA-256-gehasht. Zusätzlich volle Originalauflösung für Y/U/V-Bewegungs-
differenzen und Szenenwechsel messen; die dafür verwendete 8-Bit-YUV-Konversion
beeinflusst nur Ähnlichkeitsindizien, niemals die exakte Identitätsentscheidung.
Keine Projekt-, Proxy- oder skalierte Vorschau als Analysedaten.

Benachbarte identische Hashes = exakte Wiederholung; kleine Bewegungsdifferenzen
bei unterschiedlichen Hashes = ähnliche Bilder. Ganze Bildfolgen und native
Frame-PTS werden gemeinsam ausgewertet. Eine Empfehlung verlangt komplette
Musterzyklen, mindestens acht Zyklen, keine unerwarteten Wiederholungen, mindestens
90 % bewegte Übergänge und mindestens 90 % verschiedene Bewegungsbilder.
Standbilder, nahezu gleiche Frames und wechselnde Muster sind keine normale
Reparaturfreigabe. Zeitstempellücken sind markiert; fehlende Bildinhalte lassen
sich aus Bewegung allein nicht zuverlässig beweisen. Wiederholungsabsicht ist
grundsätzlich nicht aus Pixeln beweisbar und bleibt ein ausdrücklicher Hinweis.

Qualifizierte Muster: 60→30, 50→25, 60000/1001→30000/1001 sowie ein Wiederholungs-
bild je fünf Frames bei 30→24 und 30000/1001→24000/1001. Ganzer Clip muss in
vollständige Zyklen passen; nur Wiederholungspositionen 1 bis Periode−1, erstes
Originalbild bleibt erhalten. Keine automatische Behandlung unvollständiger
Zyklen, verschobener Ränder, komplexer Mischmuster oder VFR.

Alle Rechnungen mit Fraction und expliziter Frame-Zuordnung. Aus nativen PTS
wird das gemeldete Raster innerhalb eines halben Container-Ticks plus 1 µs
geprüft; genau ein passendes bekanntes rationales Raster kann eine approximierte
Ratenmeldung ersetzen. Dadurch können approximierte FFprobe-
Raten erkannt werden; bei unklarer Rasterlage keine unbewiesene Ratenschnappung.
Gemeldete und geprüfte Rasterrate werden getrennt im Bericht gespeichert.

## Verifizierte Ausgabe

Separate FFV1/Matroska-Datei; Original niemals überschreiben oder löschen.
Zunächst ein progressiver Videostream und unveränderter PCM-Ton (auch mehrere
PCM-Streams). Komprimiertes Audio, Nebenstreams, Rotation und nicht qualifizierte
Zeitkonstellationen bleiben Diagnosefälle. Das ist eine bewusst enge erste
Freigabe; insbesondere AAC-Remuxing/Priming wird nicht ungeprüft freigegeben.

Auswahl über explizite periodische Frameindizes, neue PTS = Ausgabeframeindex
im rationalen Ausgabe-Framezeitmaß. Encoder-Zeitbasis genau 1/Ausgaberate;
CFR-Ausgabepipeline ausdrücklich durch vollständige Nachdekodierung kontrolliert.
Die erste NTSC-Implementierung mit zu feinem Encoder-Zeitmaß erzeugte 48047 statt
48 Frames; der unabhängige Prüfschritt hat sie abgewiesen und vor Veröffentlichung
entfernt. Korrigierter Zeitmaßstab wird eigens durch die NTSC-Fälle geprüft.

Vor Veröffentlichung: jeder decodierte Ausgabeframe gegen ausgewählten Original-
Hash, genaue Framezahl, rational geplante Gesamtlaufzeit, native Ausgabe-PTS,
Containerlaufzeit, jedes PCM-Sample einschließlich Samplezahl und Kanälen/Rate
sowie Audiopaket-Hashes und kontinuierliche Sample-Zeitzuordnung prüfen.
Matroska speichert PTS mit Millisekundenauflösung; native Zeitstempel werden
innerhalb eines halben Ticks geprüft, rationale Sollzeiten verlustfrei im Bericht
festgehalten. Keine MLT-Timeremap oder Float-Integration für die Reparatur.

Ausgabe zunächst als zufällig benannte partial-Datei im Zielverzeichnis. Erst
nach allen Prüfungen Veröffentlichung per atomarem No-overwrite-Link. Bei
Fehler/Abbruch eigene unvollständige Ausgabe verwerfen. Existierende Ziel- oder
Berichtsdateien niemals ersetzen. Neben der Datei werden .frames.jsonl (jeder
Ausgabeindex → Originalindex/PTS/Soll-PTS/Hash) und .framerepair.json erzeugt.
Reproduzierbarkeit betrifft decodierte Bildfolge, Ton und Zeitplan; bytegleiche
Matroska-Dateien werden wegen Container-IDs nicht behauptet.

## Experimenteller manueller Modus

Bewusstes Überschreiben der Bewegungs-/Musterempfehlung mit manueller Periode
und Entfernungsposition, einschließlich ähnlicher oder unterschiedlicher Frames.
Dafür ausdrückliche Bestätigung im Qt-Dialog, Standard Nein. Eigene Schwelle
beeinflusst die Analyse erst nach erneutem Klick. Zeitraster-, Audio-, Format-
und Vollständigkeitsgrenzen bleiben auch experimentell verbindlich; Verifikation
prüft exakt den gewählten Plan, nicht eine erfundene Duplikatgarantie. Original
bleibt erhalten. Kein automatisches Ersetzen des Timeline-Clips; Ergebnis als
neue Quelle in Shotcut öffnen. Daher keine eigene Undo-/Projektmutation nötig.

## Vergleich und Lebenszyklus

Frei wählbarer kurzer Testbereich (höchstens zehn Sekunden im UI), auf ganze
Musterblöcke ausgerichtet. Auflösung 360/540/720/1080p unabhängig vom Original.
Erst explizites Berechnen startet Verarbeitung. Zwei kurze vorgerenderte Clips
und fünf zeitlich zugeordnete Vergleichsbilder; Vorschau ohne Audio, Ausgabe mit
unverändertem Audio. Öffnen beider Vorschauclips innerhalb Shotcut. Keine
vollständige Live-Mehrvarianten- oder RIFE-Vorschau in dieser Phase.

Cache-Schlüssel aus Original- und Werkzeugbytes, Workerbytes, Stream und
Schwelle; Bereich/Periode/Position/Auflösung separat. Cache-Integrität durch
Hashes geprüft, exklusiver Lock gegen parallele Schreiber. Keine Löschung von
Usermedien oder Adoption in interne Test-Cleanup-Verwaltung. Tests verwenden
Workspace und test-work/framerepair; Benutzerergebnisse werden außerhalb des
Test-Cleanup erzeugt. Einzelbilder bleiben im FFmpeg-Prozess, Python hält nur
Metadaten; explizite Grenze 100000 Frames pro Originalclip. Keine unbegrenzte
Vorhaltung von 4K-Bildfolgen im Arbeitsspeicher.

Worker hat eigenen Prozessverband; Abbruch beendet aktive Werkzeuge und räumt
nur eigene temporäre Dateien auf. Anwendungs-Shutdown stoppt Worker vor Shotcuts
_Exit-Pfad. Analyse, Vorschau und Reparatur sind unabhängig abbrechbar.

## Testnachweise

Die folgenden tatsächlichen Paketprüfungen bilden den Abschlussstand. Frühere
Fehlläufe bleiben im zentralen Prüfstand als Diagnose erhalten.

## Präzisierungen vor Paketprüfung

Lokale Bildzeitverschiebung wird für jeden Plan exakt ausgewiesen und auf ein
Eingabe-Frameintervall plus Container-Tick begrenzt. Bei 30→24 kann die gleichmäßige
24-fps-Folge innerhalb dieses Bereichs von den alten 30-fps-Haltezeiten abweichen;
keine aufsummierte Zeitverschiebung und keine Änderung der Audio-Samplezeitachse.
Späterer Shotcut-Export muss die vorgeschlagene Ausgaberate verwenden; ein höheres
Projektraster kann naturgemäß erneut Wiederholungsbilder erzeugen. FrameRepair
ändert daher weder Projektprofil noch Timeline eigenmächtig.

FrameRepair-Bericht bleibt getrennt vom für AspectRepair gespeicherten Producer-
Zustand. Vollständige Rohansicht/Kopieren/JSON-Export führen beide Berichte erst
auf Wunsch zusammen; große Frame-Listen werden nicht unbeabsichtigt durch eine
AspectRepair-Änderung ins Projekt eingebettet.

Zusätzlich qualifiziert: H.264/RGB-MP4 ohne Audio. AAC bleibt ausdrücklich nur
Diagnose. Nachweisfälle: exakte und ähnliche Wiederholungen, einzelne/unregelmäßige
Doppler, statische Szenen, Standbild, Szenenwechsel, native Bewegung, VFR,
24000/1001 und 30000/1001 sowie 60000/1001; AVI, NUT, Matroska und MP4.
Die sechs Kernkadenzfälle werden zweimal mit identischen decodierten Bild-/
Tonfolgen geprüft; H.264 kommt als zusätzlicher Codecnachweis hinzu.
Cache-Puffer und Ausgabe-Publikation werden auf absichtliche Beschädigung getestet.

Qt-Tests starten jetzt direkt über SHOTCUT_WATCHDOG=1 und verwenden Shotcuts
normalen Fenster-Schließen-Pfad statt künstlicher Destruktorreihenfolge durch
QCoreApplication::exit. Damit verdeckt der Watchdog keinen Fehler durch einen
zweiten Lauf oder einen bereits geschriebenen Erfolgsmarker. Die inhaltlichen
AspectRepair-Prüfungen bleiben erhalten. Der neue FrameRepair-Test kopiert die
tatsächlich eingebettete Worker-Ressource und prüft ihren Hash gegen die Quellen;
die unabhängige Testsuite kann genau diese Paketressource verwenden.

Weitere Integritätsgrenzen: Original-PTS müssen vorhanden sein und mit den
best-effort-PTS übereinstimmen. Rekonstruktion verdeckt keinen fehlenden PTS.
Worker- und Werkzeug-Hashes werden in der Provenienz gespeichert. Analysis-
und Framecache haben separat geprüfte SHA-256-Integrität. Vorschau/Reparatur
bekommen die in der UI bestätigte Original-Dateihash; eine nachträgliche
Quellenänderung verlangt eine erneute Analyse. Nur zeitlich geprüfte
vollständige Raster werden repariert, niemals unsichere Zeitkonstellationen.

Auch native Frame-Haltedauern gehen in die VFR-Prüfung ein. Ein ungewöhnlich
langes oder verkürztes letztes Bild darf nicht allein wegen zuvor regelmäßiger
PTS als vollständiges CFR-Raster gelten. Dieser Abschlussrandfall wird durch
eine gesonderte Metadaten-Fehlerinjektion geprüft. Unbekannte Haltedauern werden
protokolliert; ist zugleich das tatsächliche Videoende unklar, bleibt Reparatur
gesperrt. Audiotests verwenden 16-Bit-PCM-Mono; weitere PCM-Konfigurationen müssen
in jedem Lauf dieselben vollständigen Sample-/Paketprüfungen bestehen, wurden
aber nicht als eigener Mehrkanal-Testfall qualifiziert.

Vorberechnung stoppt nach der genau benötigten Framezahl des Testbereichs.
Für framegenaue Zuordnung wird vorerst vom Originalanfang bis zur Bereichsgrenze
decodiert; erste Berechnung später Bereiche kann deshalb dauern. Ein ungeprüfter
Fast-Seek wird nicht als genau ausgegeben. Wiederholter Vergleich desselben
Bereichs verwendet den geprüften Cache und muss nicht erneut decodieren.

Native Bildgeometrie, Pixelformat, SAR und Farbangaben werden zusätzlich für
jeden Frame erhoben. Wechsel oder Widersprüche zu den Streamangaben sperren
Reparatur, damit eine implizite rawvideo-Normalisierung keine Pixeländerungen
als Originalidentität ausgibt. HDR-Transferfunktionen bleiben ausdrücklich
unqualifiziert. Der native Formatwechsel hat einen eigenen Fehler-Injektionstest.

Containerfreigabe ist auf eigenständige MKV/WebM-, AVI-, NUT- und MOV/MP4-Dateien
begrenzt. Wiedergabelisten mit extern referenzierten Frames (z. B. HLS) werden
abgewiesen: der Hash einer Playlist identifiziert nicht den Inhalt ihrer Segmente.
Auch dies hat einen eigenen Fehler-Injektionstest. Andere Container bleiben für
Phase 2A unqualifiziert statt stillschweigend denselben Cachevertrag anzunehmen.

## Abschließende Paketprüfung: bestanden, manuelle Abnahme offen

| Prüfung | Tatsächliches Ergebnis |
|---|---|
| Eigene Muster-/Reparatursuite mit aus dem Paket extrahiertem Worker | 21 Fälle bestanden; reine Python-RGB-Referenz und unabhängiger Audiovergleich |
| Kernkadenzen | 60→30, 50→25, 30→24 (Phasen 3/4), 30000/1001→24000/1001, 60000/1001→30000/1001; je zwei vollständige Reparaturen |
| Zusätzlicher Codec | H.264/RGB-MP4 ohne Audio, vollständige Ausgabefolge gegen Original-RGB geprüft |
| Vorsichtsfälle | Einzel-/Mischduplikate, Standbild, statische Szene, Szenenwechsel, native Bewegung, native 24000/1001, VFR, ähnliche Bilder und AAC ohne normale Reparaturfreigabe |
| Gezielte Fehlerinjektionen | Fehlende Original-PTS, abweichende letzte Haltedauer, native Formatwechsel und Playlistcontainer korrekt gesperrt |
| Integrität | Experimenteller Plan exakt verifiziert; beschädigte Ausgabe verworfen; beschädigter Cache abgewiesen; falsche Quellenidentität abgewiesen; Abbruch bestanden |
| 4K | Originalanalyse von 32 Frames bei 3840×2160 bestanden; keine Behauptung einer vollständigen 4K-Reparatur-/8K-/Echtzeitqualifikation |
| Tatsächliche Qt-AppImage | Tab, Analyse, Vorschau, separate verifizierte Datei, Frame-Zuordnung, experimenteller Warnstandard Nein, Abbruch, unveränderte Timeline bestanden |
| Phase-1-Regression | Acht Anamorphie/FPS-Fälle plus H.264-MP4-Widerspruch; sämtliche Diagnosewerte wie zuvor (nur Dateipfade normalisiert), acht Exporte bild-/audiodatengleich |
| Native bestehende Erweiterungssuite | 11/11 bestanden (3,84 s) |
| Interne Artefakt-Cleanup-Schutztests | 14/14 bestanden; ausdrücklich andere Funktion als Benutzer-FrameRepair |
| SpeedZoom/ScrollText/RIFE-GUI | Gemeinsame Undo-/Redo-/Speicher-/Laderunde bestanden; RIFE-Cache wiederverwendet, kein neuer GPU-Lauf oder gemeinsamer Masterexport |

Nachweise:

- FrameRepair: `test-work/reports/3ad605c22d614195b5fa858f8501a631/`.
- Qt/Paket: `test-work/reports/bc446f8e03bb4dddbde00087f74a4af7/`.
- AspectRepair: `test-work/reports/b5f6f6e3d1fc4403b5be17e5fbd4ff72/`.
- Gemeinsame Erweiterungs-GUI: `test-work/reports/99845568d19b4f8da4f0a781f8e9f8d9/`.
- Schutztests: `test-work/reports/8fe0c4f7f5f845b783799fa9dcaa91aa/`.
- Zentrale Zusammenfassung samt Build-/CTest-Logs:
  `test-work/reports/2507335bfaf74629af2f74aeca73fe79/`.

Finale Datei: `out/cleanup-phase2a/Shotcut-NanoTank-9b295f47-wip-d227c438-x86_64.AppImage`.
SHA-256: `9e3b0d09d39a3751887efe1b18c6866643660f82cd252ac389aa082a5c360b07`.
Quellmanifest: `d227c43851b46bc9880a53e2908747475210922eb63d44bfe052bbde916014cd`.
Paket-Worker: `8442cf35ac499171c76d47fdd23bd5f1ad7d29e1ab09257f23472bbf451d0dcd`.
Manifest stimmt mit dem aktuellen Nicht-Markdown-Arbeitsstand überein; Binary,
natives Modul und gepinnter MLT-Core sind bytegleich zum installierten Prüfstand.
Andere Erweiterungsrenderer sind unverändert.

## Isolierte manuelle Abnahme

```bash
python3 extensions/build/run-cleanup-review.py --phase2a
```

Der bisherige Start ohne --phase2a bleibt bei der abgenommenen Phase-1-Version.
Der neue Start prüft den Paket-SHA-256, verwendet neue isolierte Anwendungsdaten
und öffnet ein echtes von Qt gespeichertes Originalprojekt. Kein produktiver
Settings-Pfad wird benutzt. Datei/Projekte und Screenshot:
`test-work/framerepair/gui-yvf7yb6x/`; vollständige Reparatur-Testdaten und
Frame-Zuordnungen: `test-work/framerepair/phase2a-v8uo0r31/`. Beide sind registriert
und bis zur ausdrücklichen Abnahme erhalten. Vorherige Review-/Fehlläufe nicht
ungefragt gelöscht.

Im Projekt Videoclip auswählen → Werkzeuge → NanoTank Cleanup → FrameRepair.
Originaldatei steht sichtbar im Tab. „Bildfolge analysieren“, Testbereich und
Auflösung wählen, „Testbereich berechnen“, Bilder bzw. beide Clips in Shotcut
prüfen. Danach „Bereinigte Datei erzeugen…“ mit neuem Dateinamen. Geprüfte Datei,
.frames.jsonl und .framerepair.json gemeinsam kontrollieren. Vollständiger
Framebericht ist im Rohbericht/Kopieren/Export auf dem Analyse-/AspectRepair-Tab
enthalten. Für echte AAC-/VFR-/HDR-/Mischquellen zunächst Diagnose beachten;
experimenteller Modus nur bewusst für die freigegebenen technischen Raster.

**Jetzt stoppen.** Phase 1 ist in 9b295f4 gesichert, Phase 2A bleibt bis zur
manuellen Abnahme als vollständiger Arbeitsstand auf feature/nanotank-cleanup.
Kein Phase-2A-Commit, Push, Merge oder Release, main/origin/main unverändert bei
798552b. Produktive Installation, Originaldateien und ihre Einstellungen bleiben
unverändert. Volle Mehrvarianten-Vorschau und RIFE-Interpolation bleiben spätere
Phasen. Schnelle Sprünge zu späten Testbereichen sowie gezielte Mehrkanal- und weitere
Codecprüfungen bleiben offen.
