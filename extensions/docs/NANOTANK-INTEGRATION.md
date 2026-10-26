# Gemeinsame ShotcutNanoTank-Integration (26.10.2026)

Copyright (C) 2026 NanoTank.

## Herkunft und Umfang

`feature/nanotank-integration` beginnt bei `origin/main` / `8c5c252`, einschließlich
bereits abgenommenem SpeedZoom. Der ältere lokale `main` bleibt unverändert.
Die beiden zusätzlichen Entwicklungsstände sind echte Merge-Eltern:

- `51d694b`: Merge von Fließtext Phase 1C (`a88e394`).
- `2afe402`: Merge von RIFE Phase 3 / Framerate-Fix / Cleanup / Abnahme (`22e5fca`).

Kein erneuter Merge von SpeedZoom, kein Umschreiben vorhandener Historie und
keine Änderung der bisherigen Featurebranches, von `main` oder `master`.
Konflikte betrafen nur `STATUS.md`, `extensions/README.md` und
`extensions/docs/ARCHITECTURE.md`: beide neuen Vorspänne erhalten, gemeinsamer
älterer Verlauf nur einmal. CMake-/MainWindow-/Main-Einträge automatisch vereinigt
und einzeln auf alle drei Komponenten geprüft. Ein gemeinsames
`libmltnanotank.so` registriert SpeedZoom und Fließtext; RIFE bleibt die vorhandene
eingebettete Python-/CLI-Pipeline im selben Shotcut-Binary.

31 relevante freigegebene Quell-Dateien wurden byteweise mit ihren Branchständen
verglichen: SpeedZoom-Renderer/Bedienung, Fließtext-Renderer/Editor einschließlich
Font-/Längenfix, RIFE-Dialog/Pipeline und zentrale Cleanup-Kernimplementierung
unverändert. Keine Positionssteuerung für Fließtext wieder eingeführt.

Ergänzt wurden ausschließlich gemeinsamer Qt-Test, Playback-Vergleich,
zentrale Wrapper für kurze Regressionen und getrennte Build-/AppImage-Pfade.
Der ScrollText-Test berichtet jetzt den tatsächlichen Branch statt eines festen
historischen Branchnamens. CI behält den bestehenden Cleanup-/SpeedZoom-Ablauf
und ruft zusätzlich den kurzen ScrollText-Regressionstreiber auf. Externe
RIFE-GPU-Tests sind keine Behauptung über GitHub-CI; CI wurde hier nicht gestartet.

## Tatsächlich ausgeführte Prüfungen

- Gepinnter SDK-Build in `build/integration-sdk`, Installation ausschließlich nach
  `build/integration-install`. Vorhandene Builds/Reviewbündel nicht ersetzt.
- Native Regression: **11/11**, einschließlich freigegebenem Warp-Orakel und
  Fließtext-/Shadow-/Motion-Prüfung. Erster Lauf: drei Tests fanden wegen fehlendem
  `QT_PLUGIN_PATH` das vorhandene offscreen-Plugin nicht. Mit explizitem Pfad zur
  gepinnten Laufzeit vollständig bestanden; kein Dependency-/Produktcode-Fix.
- Cleanup-Schutzsuite: **14/14**, einschließlich Locks, Dateileases,
  manueller Retention, Symlink-/Repository-Schutz und Prozessabbruch.
- Vorhandener SpeedZoom-Qt-Test: normaler Übergang, Presets/Custom,
  Undo/Redo, Speichern/Öffnen, Vorschau und tatsächliche normale/niedrige
  JobQueue-Exporte bestanden; Video-/Audiovergleich bestanden.
- Vorhandener kurzer Fließtext-Qt-/HTML-Test: Eigenschaften/Editor, Undo/Redo,
  Speichern/Öffnen, 100-Frame-Queue-/Direktexport bytegleich,
  Hintergrund-PCM unverändert. Die volle alte Phase-1C-Matrix nicht wiederholt.
- Vorhandener kurzer RIFE-Worker-Test: echte Faktoren **2/4/16**, Audio,
  Cache-Wiederverwendung und Erkennung absichtlich beschädigter Ergebnisse bestanden.
- Gemeinsamer echter Qt-Projekttest: normaler SpeedZoom-Überlappungsübergang mit
  Gentle/Reference/Extreme und Custom, Fließtext mit HTML, Credits-/Tickerpreset,
  Loop/Schatten und Undo/Redo; RIFE per echtem Menü-Mausereignis erreichbar.
  Echter 8×-Worker auf synthetischem 30-fps-Video im25-fps-Projekt, Schnitt
  1,56–3,56s; 480 Bilder/240fps/2s und samplegenaues PCM. Danach unveränderte
  Cachedatei wiederverwendet. Native editierbare Rampe mit Pitch an, Verlängerung
  auf243 Frames; Überlappung und Textebene behalten sämtliche Effektparameter.
  Gemeinsames Projekt nach Undo/Redo gespeichert und erneut geöffnet.
- Vollständiger gemeinsamer Export: **343 progressive Frames /13,72s bei25fps**.
  Mit und ohne Textebene jeweils **658560 Samples/Kanal bei48kHz**, Audio-PTS
  kontinuierlich, maximal gemessener Fehler0s. Audiohashes gleich. Drei separate
  Bildstichproben in Übergangs-/Rampenabschnitten (30/50/150) bestätigen sichtbaren
  Fließtext. Das gemeinsame Projekt enthält ausschließlich synthetisches Material.

Der erste gemeinsame Test verglich auch flüchtige MLT-Verwaltungsdaten nach XML-
Reopen; der zweite verlor beim Schließen des Dialogs die referenzierte Ergebnis-
Pfadangabe im Testbericht. Beide Testprobleme wurden ausschließlich im neuen
Testtreiber korrigiert. Der anschließende vollständige Lauf bestand. Ein weiterer
Bildhash-Vorlauf wählte versehentlich auch Audio aus; mit explizitem Videostream
bestanden. Diese Diagnosebestände bleiben als fehlgeschlagene Läufe erhalten.
Keine Wiederholung einer vollständigen Performance-/Frameraten-/Exportmatrix.

## Kubuntu: alte Videoausgabe weiterhin erforderlich

Zwei kurzlebige separate Shotcut-Fenster auf dem tatsächlichen Kubuntu-Desktop
(`xcb`, gleicher gespeicherter Projektstand, eigene Anwendungsdaten) verglichen:

| Ausgabe | Frame-Ereignisse | Producerposition nach3s | sichtbarer Framebuffer |
|---|---:|---:|---|
| Neue Videoausgabe |41|194|einfarbig;1 Farbe im mittleren Prüfausschnitt|
| Alte Videoausgabe |43|194|Testbild/Fließtext sichtbar;289 Farben im Prüfausschnitt|

Beide Framebuffer zusätzlich angesehen. **„Alte Videoausgabe verwenden“ bleibt
für diesen Reviewstand nötig.** Der Launcher setzt sie nur beim ersten Anlegen
seiner eigenen Konfiguration. Keine Videoausgabeänderung implementiert und keine
produktiven Einstellungen geändert. Software-Offscreen-Qt-Tests allein wären
kein Nachweis sichtbarer Videoausgabe gewesen.

## RIFE: weiterhin externe Komponenten

Die AppImage enthält Dialog, Worker und Interpolationsskript, aber keine RIFE-
Binary oder Modelle. Benötigt werden weiterhin Linux/POSIX-Prozessgruppen,
`python3`, `ffmpeg` und `ffprobe` im Host-PATH sowie eine ausführbare kompatible
`rife-ncnn-vulkan`-Binary, das passende Modellverzeichnis und eine funktionierende
Vulkan-GPU-Laufzeit des Hosts. Geprüft wurden die vorhandene RIFE-Binary,
`rife-v2.3` und NVIDIA-GPU; keine Behauptung über andere GPU-/Modellkombinationen.
Binary/Modell lassen sich im unveränderten RIFE-Dialog angeben. Kein Download,
GPU-Treiberwechsel oder produktiver Installationsschritt Bestandteil der Integration.

Bekannte Grenzen bleiben bestehen: tatsächliches VFR im gewählten Bereich wird
abgewiesen; SHA256-Cacheintegrität liest weiterhin die ganzen Quelldateibytes mit
Fortschritt/Abbruch; bestehende Filter-/Link-/Kollisionsgrenzen des RIFE-Dialogs;
keine neue HDR-/10-Bit- oder Echtzeitgarantie. Die bekannte progressive FFV1-
Flaggrenze der gepinnten MLT-Laufzeit wird bei den Testexporten weiterhin mit dem
bestehenden verlustfreien Helfer korrigiert. Keine Laufzeit-Binary verändert.
Details: [RIFE-FRAMERATE-FIX.md](RIFE-FRAMERATE-FIX.md),
[Fließtext Phase1C](SCROLLTEXT-PHASE-1C.md), [SpeedZoom](USER-REVIEW.md).

## Berichte und Retention

Zentrale kleine Berichte unter `test-work/reports/`:

| Prüfung | Bericht-ID |
|---|---|
| Native11/11 |`079abb83498c4594ad70c4a616c3f6cb`|
| Cleanup14/14 |`8a1b358666ba4aa2a5e4aee0b726094a`|
| SpeedZoom Qt/Queue |`f4cf6528086b498a9ca68665cc2f29a2`|
| Fließtext Qt/HTML/Export |`05b7e349c56e4fbcaa8849f632997226`|
| RIFE2/4/16 |`ab3714a471e243619a7d0bea8c498de5`|
| Gemeinsames Projekt/Exporte |`04aad85de49248c2a06502fa383459ea`|
| Videoausgabe auf Desktop |`e8f7662c73ae49179a479c8a8fec13aa`|
| Quellparität |`40895c32e99a469f83ed111b39cf6287`|
| Sichtbare Textebene im Export |`e9ec21089aa94792bd77856baf7d5ba1`|

Automatische Erfolge verwenden `Workspace.success()` und sind zentral bereinigt.
Manuell benötigtes Projekt, synthetische Quellen/RIFE-Datei und beide Exporte:
`test-work/integration/combined-o_p95l4b/`, explizit geschützt bis zur Abnahme.
Auch Desktop-Framebuffer unter `test-work/integration/video-output-i1_3sv13/`
bleiben geschützt. Persönliche Medien, frühere Reviewprojekte, Referenzen und
Caches wurden nicht adoptiert oder gelöscht.

## Gemeinsame Review-AppImage

Paketbau und abschließender Paket-/Launcher-Nachweis folgen nach den bestandenen
Integrationstests. Der vorgesehene Start ist:

```bash
bash extensions/build/run-integration-review.sh
```

Der Launcher startet standardmäßig ein leeres Projekt, verwendet ausschließlich
`build/nanotank-integration-review/appdata` und benötigt kein FUSE. Kein Release,
kein Merge nach main, kein Force-Push. Gemeinsame manuelle Abnahme bleibt offen.
