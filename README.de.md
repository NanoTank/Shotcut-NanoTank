# Shotcut NanoTank

[English](README.md)

Shotcut NanoTank ist eine inoffizielle, erweiterte Linux-Version des Videoeditors Shotcut. NanoTank pflegt zusätzliche Werkzeuge für Schnitt, Materialkorrektur und Export. Die Mitwirkenden von Shotcut und MLT haben den Editor und das Medienframework entwickelt, auf denen das Projekt aufbaut. [Offizielles Shotcut](https://shotcut.org/) · [Upstream-Quellcode](https://github.com/mltframework/shotcut) · [Shotcut-Credits](https://shotcut.org/credits/)

## NanoTank-Erweiterungen

- **Numerische Geschwindigkeitsrampen.** Vorwärtsgeschwindigkeit und Keyframes numerisch einstellen. Quellzeitbasierte Rampen können die Clipdauer an die Rampe anpassen. [Hinweise zu SpeedRamp](STATUS.md#quellzeitbasierte-speedramp-mit-automatischer-clipverkürzung)
- **RIFE-Interpolation.** Mit einem externen RIFE-Programm und Modell Zeitlupenmaterial berechnen. Das Timeline-Werkzeug kann das Ergebnis mit Brems- und Beschleunigungsphase sowie optionaler Tonhöhenkorrektur einsetzen. [RIFE-Arbeitsablauf](extensions/docs/RIFE-PHASE-3.md)
- **Übergänge und Foto-Blitz.** SpeedZoom unterstützt Bewegungsunschärfe und optionales Überblenden nach Frames. Die Farbblende verwendet eine frei wählbare Farbe. Foto-Blitze können einer Clipposition folgen oder absolut auf der Timeline liegen. Sie sind standardmäßig stumm und können eine lokale PCM-WAV mit dem Blitz synchronisieren. [SpeedZoom-Überblendung](extensions/docs/SPEEDZOOM-BLEND.md) · [Farbblende](extensions/docs/FADE-THROUGH-WHITE.md) · [Foto-Blitz](extensions/docs/CAMERA-FLASH.md)
- **ScrollText.** Laufende Titel und Abspänne mit formatiertem Text, HTML-Import, Bewegungseinstellungen und optionalen Schatten erstellen. [ScrollText](extensions/docs/SCROLLTEXT-PHASE-1C.md)
- **Timeline-Marker und Kapitel.** Marker an Quellframes binden, eingebettete Kapitel als bearbeitbare Timeline-Marker importieren und aktive Kapitel in unterstützten Formaten exportieren. [Marker und Kapitel](extensions/docs/CHAPTER-MARKERS.md)
- **Multi-Audio-Import und -Export.** Quellstreams als separate Timeline-Spuren importieren. Einzelne Ausgänge, Mischungen, Namen, Sprachen und unterstützte Spurkennzeichnungen konfigurieren. Vor dem Encoding lassen sich Shotcut-Filter wie RNNoise anwenden. [Import](extensions/docs/MULTI-AUDIO-IMPORT.md) · [Export](extensions/docs/MULTI-AUDIO-EXPORT.md)
- **Stream-Copy und Codec-Suche.** Geeignete Video- und Audiostreams ohne erneutes Encoding kopieren, kopierte und encodierte Ausgänge kombinieren und nach Encodernamen oder Codec-Familie suchen. [Stream-Copy](extensions/docs/STREAM-COPY-EXPORT.md)
- **NanoTank Cleanup.** Material analysieren, Originalframes inspizieren, Seitenverhältnisse korrigieren und Frame-Reparaturen vergleichen. Unterstützte Reparaturen erzeugen eine eigene Ausgabedatei und lassen sich in geeigneten Fällen in die Timeline übernehmen. Der Entwicklungsbranch `feature/adaptive-frame-repair` implementiert zusätzlich adaptive Kadenzerkennung. [Cleanup](extensions/docs/CLEANUP-PHASE-2C.md)

## Lokales AppImage bauen

Vorausgesetzt wird Linux x86_64 mit Docker Engine (lokaler Dienst im Standardmodus, für den eigenen Benutzer zugänglich), Git, curl, Python 3.12+ oder einem Backport mit Tar-Extraktionsfiltern und `flock` aus util-linux. Compiler, Qt und MLT-SDK auf dem Host entfallen. Ubuntu 24.04 und 26.04 stellen die Buildvoraussetzungen bereit. Für andere Distributionen gelten entsprechende Pakete. Der erste Build benötigt Zugriff auf GitHub und Docker Hub.

```bash
git clone https://github.com/NanoTank/Shotcut-NanoTank.git
cd Shotcut-NanoTank
./build.sh
```

Das Skript lädt das gepinnte offizielle SDK, die portable Shotcut-Laufzeit und die Paketwerkzeuge, prüft die Eingabehashes, baut den ausgecheckten Quellstand und führt die SDK-Tests aus. Die ausführbare Datei `out/Shotcut-NanoTank-<Commit>-x86_64.AppImage`, ihre `.AppImage.sha256` und `out/nanotank-build.json` entstehen lokal. Prüfe die Prüfsumme in `out/` mit `sha256sum -c <Dateiname>.AppImage.sha256` und starte das zugehörige AppImage. Es verwendet den separaten Anwendungsdatenordner `shotcut-nanotank`, einstellbar über `SHOTCUT_NANOTANK_APPDATA`.

Führe nach `git pull` erneut `./build.sh` aus. Git-Stände, die diesen Einstieg enthalten, verwenden ihre jeweilige Lockdatei. Downloads und entpackte Eingaben in `.local-sdk/`, das Docker-SDK-Image und die inkrementelle Kompilierung in `build/` werden wiederverwendet. Für eine saubere Neukompilierung kannst du nach Abschluss laufender Builds und Tests `build/integration-sdk`, `build/mlt-timeremap` und `.local-sdk/mlt-config` löschen. Erfolgreiche Paketierung räumt temporäre Dateien automatisch auf. Fehlgeschlagene Läufe können Diagnosedateien in `build/appimage-install.*` oder `test-work/packaging/` hinterlassen. Behalte `.local-sdk/downloads/` für weitere Builds. Die fertigen Dateien liegen in `out/`. Die Parallelität ist mit `SHOTCUT_JOBS` einstellbar (Standardwert sechs).

Der Direktstart erfordert funktionierendes FUSE. Unter Ubuntu 24.04/26.04 stellt `libfuse2t64` die FUSE-2-Bibliothek bereit. Falls FUSE fehlt, starte das AppImage mit `--appimage-extract` in einem beschreibbaren Verzeichnis und verwende danach `./squashfs-root/AppRun`. Die portable Laufzeit benötigt die Grafikbibliotheken des Hosts. Auf minimalen Ubuntu-Installationen lassen sich fehlende Pakete mit `libva2 libva-drm2 libva-x11-2 libopengl0 libegl1 libgl1 libglx0` ergänzen. Der grafische Start erfordert eine Desktop-Sitzung. [Build- und Testanleitung](extensions/README.md) · [Lockdatei für SDK und Laufzeit](extensions/build/appimage.lock.json)

## Bekannte Einschränkungen

- Die NanoTank-Integration wurde unter Linux x86_64 geprüft. Codec- und Hardware-Encoding hängen vom FFmpeg-Build, dem Gerät und den Treibern ab.
- Stream-Copy setzt geeignete Streams mit kompatiblem Zeitverlauf und Container voraus. Schnitte, Mixing, Filter, Proxys oder Geschwindigkeitsänderungen können Encoding erfordern. Die Unterstützung für Kapitel und Spurmetadaten hängt vom Container ab.
- RIFE setzt ein separat installiertes kompatibles Programm und Modell voraus. Berechnetes Material benötigt Speicherplatz. Cleanup übernimmt Reparaturen nur in verifizierten Fällen mit konstanter Bildrate in die Timeline. Für variable Bildraten stehen Diagnose und experimentelle Reparaturpfade zur Verfügung.
- Bewahre Quellmaterial und Projektdateien auf. Eine eigene Foto-Blitz-WAV bleibt eine externe Datei, auf die das Projekt verweist.

## Lizenz und Anerkennung

Für die von Shotcut abgeleitete Anwendung gilt gemäß den jeweiligen Quellhinweisen die GNU General Public License Version 3 oder später. Drittcode und Ressourcen behalten ihre eigenen Hinweise und Bedingungen. Für ein weitergegebenes AppImage sind die anwendbaren Lizenzhinweise und der entsprechende Quellcode der enthaltenen Komponenten erforderlich, einschließlich der nach den jeweiligen Lizenzen nötigen Build- und Paketierungsmaterialien. [GPL-Lizenztext](COPYING) · [Upstream-Credits](https://shotcut.org/credits/)

Die 21 übernommenen Sonniss-Sounds behalten ihre Upstream-Lizenz. Die eigenständige Weitergabe im Fork, Quellarchiv oder AppImage ist ungeklärt. Dieser Build führt seine Eingaben lokal zur eigenen Nutzung zusammen.

Nenne bei Fehlerberichten zum Fork Version oder Commit, Linux-Distribution und reproduzierbare Schritte. Verwende synthetische oder lizenzierte Beispiele und entferne private Pfade, Zugangsdaten und Projektdaten aus Logs. Fehler, die sich auch in der offiziellen Version reproduzieren lassen, können über deren Anlaufstellen gemeldet werden. [Offizielle Shotcut-Hilfe](https://shotcut.org/howtos/)
