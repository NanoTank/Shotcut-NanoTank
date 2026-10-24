# SpeedZoom – abgeschlossene Benutzerabnahme und Bedienhinweise

Stand 24.10.2026. Neue Funktionen vor Performanceoptimierung. Kein Merge/Release.
Native extreme-Bildwirkung und vereinfachte Bedienung sind bereits freigegeben.
Dieser Stand ergänzt einfache pixelidentische Optimierungen und funktionale QA.

## Abnahme und bekannte Kubuntu-Einschränkung

NanoTank hat dieses Review-Paket erfolgreich mit eigenen Clips geprüft.
Effekt und Bildqualität sind freigegeben. Die untenstehende Prüfliste bleibt
als Bedien-/Regressionsempfehlung erhalten und ist keine ausstehende Abnahmesperre.

Unter **Einstellungen → Player** ist zurzeit **„Alte Videoausgabe verwenden“**
erforderlich; danach Shotcut neu starten. Der Eintrag kann im deutschen Programm
noch **“Use Old Video Output”** heißen. Die neue Videoausgabe ist unter Kubuntu
nicht freigegeben; sie wurde nicht durch SpeedZoom behoben. Bestehende produktive
Einstellungen werden von unseren Tests nicht verändert.

**Sprache:** Einstellungen → Sprache → Deutsch; gegebenenfalls neu starten.
shotcut_de.qm lädt bei de_DE korrekt. Vorhandene Texte wie „Übergang“/„Vorschau“
sind deutsch; neue SpeedZoom-Regler, Preset/Custom/Advanced und der alte-Videoausgabe-
Eintrag sind noch nicht übersetzt. Lokaler Katalog-/Ladetest:
build/ae-warp-german-check.json. In diesem Abschluss keine Lokalisierungsänderung.

## Genau dieses lokale Paket verwenden

- Datei: `out/Shotcut-NanoTank-01d9028f-wip-d65102ad-x86_64.AppImage`
- SHA-256: `d2a596dba6ed11f3abe436b0a27a3bb68cdc04565aa224cd0eba66a85d0652a1`
- Quellfingerabdruck: `d65102ad4ff314642cbc2e77376a5479377d99a19d768cbf10606c0eb8c74091`
- Git HEAD: `01d9028f92183b5d8589704b956f2c1a05a64f29`, **dirty=true**. Enthält den erhaltenen lokalen
  WIP, nicht nur den alten Commit. Das sind die historischen Builddaten des
  abgenommenen Pakets; der fertige Stand wird anschließend in PR #3 veröffentlicht.
- Manifest: `out/nanotank-build.json`; SHA-Datei neben der AppImage.
- Payloadvergleich/Prüfbericht: `build/ae-warp-review/package-verification.json`.

Isoliert starten (aus dem Projektverzeichnis):

```bash
SHOTCUT_NANOTANK_APPDATA="$PWD/appdata/final-review" ./out/Shotcut-NanoTank-01d9028f-wip-d65102ad-x86_64.AppImage
```

Ohne FUSE, mit demselben geprüften Paketinhalt:

```bash
SHOTCUT_NANOTANK_APPDATA="$PWD/appdata/final-review" build/ae-warp-review-package/squashfs-root/AppRun
```

Keine produktive Installation oder deren Einstellungen werden dafür verändert.
Die erfolgreiche eigene Clipprüfung durch NanoTank ist erfolgt; Desktop/FUSE
wird nicht über den Umfang dieses Nutzerberichts hinaus als separat getestet behauptet.

## Kurze Prüfung mit eigenen Clips

1. Zwei Clips mit Bild und Ton auf derselben Spur überlappen. In den normalen
   Übergangseigenschaften SpeedZoom wählen. Keine Versionsauswahl; reference
   ist der neue Standard.
2. gentle/reference/extreme durchgehen, Vorschau und eigene extreme-Bildwirkung
   prüfen. A/B-Skalen, Blur und Linse ändern: Custom erscheint. Weitere Werte
   unter Advanced sind frei editierbar. Presetwechsel erhält Dauer/Wechselpunkt.
3. Einzeländerung und Presetwahl rückgängig machen/wiederholen. Überlappung von
   beiden Seiten trimmen, entfernen und wiederherstellen; Audio bleibt erhalten.
4. Unter neuem Dateinamen speichern, schließen und öffnen; Custom-Werte und
   Übergang kontrollieren. Einen vollständigen Export mit Bild und Ton beurteilen.
5. Falls relevant eine Kopie eines alten V1-Projekts öffnen: es wird bewusst zu
   V2-Custom übernommen. A 1→Zoom, B 1/Zoom→1, alter Blur, Rest reference.
   Die UI zeigt die geänderte Bildwirkung an. Originalprojekt nicht überschreiben.

Lokale synthetische Vorschau: `build/ae-warp-review/index.html`, vier Videos und
Frames vor/nach Schnitt. Ausschließlich selbst erzeugte bewegte Testmotive;
keine privaten Clips und keine Tutorialbilder im Paket oder in Git.

## Tatsächlich abgeschlossene technische Prüfungen

- Beide Optimierungsschritte jeweils 182 vollständige RGBA-Frames bytegleich
  zum separat eingefrorenen nativen Renderer; freigegebene SHA-256 unverändert.
- Native CTests lokal und im gepinnten SDK: jeweils 8/8. Alpha/unsichtbares RGB,
  alle Presets, Custom, Migration, nicht sequenzielle Frameanforderungen,
  1×1/1×17/17×1 und 257×129, echter Mixgraph, Undo und XML-Zyklen.
- 23 echte Exporte bewegter FFV1-/PCM-Clips mit gepacktem MLT 7.41 bei
  25/30/50/60 FPS: **0 Kanalabweichung** zum eingefrorenen nativen Oracle.
  gentle/reference/extreme, Custom mit clamp/asymmetrischem Switch, V1-Migration,
  1/2/3-Frame-Übergänge und Switch 0/100 %. Audio bytegleich zu normalem Luma/Mix.
- Zusätzlich echte fünf-Frame-extreme-Exporte 1920×1080 und 3840×2160 bei
  30 FPS: vollständig dekodiert, **0 Kanalabweichung**, Audio bytegleich.
- Echte gepackte Qt-Anwendung: Presets einschließlich atomarem Undo/Redo,
  Custom, stabile Liste, Trimmen/Entfernen/Undo beidseitig, Save/Reopen,
  Preview-Start/Stop und voller 75-Frame-Timeline-Export bestanden.
  Echte EncodeJobs normal/low in JobQueue: nice 0/3, beide Ausgaben vollständig,
  dekodiertes Video und PCM-Audio bytegleich. Frischer Erfolgsmarker.
- ASan/UBSan/LSan mit 182 Frames bei 257×129: Host-Lauf ohne Meldung.
- Der finale AppImage-Payload wird gegen den tatsächlich getesteten Paketinhalt
  geprüft; nur das Provenienzmanifest darf sich ändern. SHA-Datei verifiziert.
- Workflow auf V2-Oracle, HD-/4K-Smokes und synthetische Review-Videos umgestellt.
  GitHub-CI beim veröffentlichten PR separat prüfen; kein automatischer Merge/Release.

Logs: build/ae-warp-functional-ctest.log,
build/ae-warp-appimage-final-build.log,
build/ae-warp-package-{render,application,hd,4k,visual}.log,
build/ae-warp-sanitizers/contract-host.log.
Anwendungsdaten: appdata/application-test-crl4qy0t/.

## Grenzen und fehlgeschlagene Versuche

Host-MLT 7.36.1 hing in einem 30-FPS-gentle-Kurzexport (45-s-Timeout). Nicht als
behoben ausgeben, kein automatischer Retry. Die vollständig bestandene Paketprüfung
verwendet getrennt den gepinnten MLT-7.41-Renderer. Das Review-Paket ist der
maßgebliche Auslieferungsstand; lokale Hostprobleme bleiben dokumentiert.

Der neue Paketteststarter benötigte zunächst den richtigen Qt-Pluginpfad. Danach
wurde die FFmpeg-Launcher-Umgebung korrigiert: dessen Host-readlink/dirname dürfen
nicht vorher gebündelte libsystemd laden. Nur dieser Launcher startet mit sauberem
LD_LIBRARY_PATH und setzt anschließend selbst seine gepinnten Bibliotheken;
der MLT-Renderer behält seine Paketumgebung. Der betroffene Erstlauf ist kein
Erfolgsnachweis; der korrigierte Lauf bestätigt FFmpeg n9.0.2 und alle 23 Fälle.

Das neue Tone-Fixture verlangte zunächst für 1/2 Frames fälschlich hörbaren Ton.
Die normale MLT-Baseline kann hier Stille liefern. Gültiger Audiostream und exakte
Baselineidentität werden auch dort verlangt, nichtstiller Ton zusätzlich für
längere Fälle. Keine Audioverarbeitung im Effekt dafür verändert.

LSan konnte im Sandbox-Tracing nicht arbeiten; nur der separate Host-Lauf zählt
als bestanden. Keine generelle Echtzeitgarantie, keine CUDA-/Thread-Benchmarkreihe,
keine neue HDR-/10-Bit-Verarbeitung (weiterhin der freigegebene RGBA8-Pfad).
