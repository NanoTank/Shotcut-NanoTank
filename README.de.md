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

## Unter Linux installieren

Das getestete Paketformat ist ein Linux-x86_64-AppImage. Sobald ein Release verfügbar ist, lade das AppImage und die passende Datei mit der Endung `.AppImage.sha256` aus den Releases des Projekts herunter. Setze `image` im Downloadverzeichnis auf den tatsächlichen Dateinamen.

```bash
image='DURCH_DEN_HERUNTERGELADENEN_DATEINAMEN_ERSETZEN.AppImage'
sha256sum -c "$image.sha256" && chmod +x "$image" && "./$image"
```

Falls FUSE fehlt, führe `"./$image" --appimage-extract` in einem beschreibbaren Verzeichnis aus und starte `./squashfs-root/AppRun`. Das AppImage nutzt einen separaten Datenordner `shotcut-nanotank` unter dem XDG-Datenverzeichnis. Mit `SHOTCUT_NANOTANK_APPDATA` lässt sich ein anderer Ort wählen.

## Aus dem Quellcode bauen

Verwende einen Linux-x86_64-Checkout mit Docker, Python 3 mit Filtern zur Tar-Archivextraktion und curl. Lade im Repository-Hauptverzeichnis das SDK-Image aus der Lockdatei und starte das Build-Skript. Es lädt und prüft die festgelegte Laufzeit und die Werkzeuge, baut das MLT-Timeremap-Overlay und die Anwendung, führt die SDK-Tests aus und erstellt das Paket.

```bash
sdk_image=$(python3 -c 'import json; print(json.load(open("extensions/build/appimage.lock.json"))["sdk_image"])')
docker pull "$sdk_image"
bash extensions/build/appimage.sh --download
```

Das AppImage, seine Prüfsumme und die Herkunftsnachweise liegen unter `out/`. Die Build-Anleitung beschreibt auch native Entwicklungsbuilds und isolierte Starter. [Build- und Testanleitung](extensions/README.md) · [Lockdatei für SDK und Laufzeit](extensions/build/appimage.lock.json)

## Bekannte Einschränkungen

- Die NanoTank-Integration wurde unter Linux x86_64 geprüft. Codec- und Hardware-Encoding hängen vom FFmpeg-Build, dem Gerät und den Treibern ab.
- Stream-Copy setzt geeignete Streams mit kompatiblem Zeitverlauf und Container voraus. Schnitte, Mixing, Filter, Proxys oder Geschwindigkeitsänderungen können Encoding erfordern. Die Unterstützung für Kapitel und Spurmetadaten hängt vom Container ab.
- RIFE setzt ein separat installiertes kompatibles Programm und Modell voraus. Berechnetes Material benötigt Speicherplatz. Cleanup übernimmt Reparaturen nur in verifizierten Fällen mit konstanter Bildrate in die Timeline. Für variable Bildraten stehen Diagnose und experimentelle Reparaturpfade zur Verfügung.
- Bewahre Quellmaterial und Projektdateien auf. Eine eigene Foto-Blitz-WAV bleibt eine externe Datei, auf die das Projekt verweist.

## Lizenz und Anerkennung

Für die von Shotcut abgeleitete Anwendung gilt gemäß den jeweiligen Quellhinweisen die GNU General Public License Version 3 oder später. Drittcode und Ressourcen behalten ihre eigenen Hinweise und Bedingungen. Für ein weitergegebenes AppImage sind die anwendbaren Lizenzhinweise und der entsprechende Quellcode der enthaltenen Komponenten erforderlich, einschließlich der nach den jeweiligen Lizenzen nötigen Build- und Paketierungsmaterialien. [GPL-Lizenztext](COPYING) · [Upstream-Credits](https://shotcut.org/credits/)

Nenne bei Fehlerberichten zum Fork Version oder Commit, Linux-Distribution und reproduzierbare Schritte. Verwende synthetische oder lizenzierte Beispiele und entferne private Pfade, Zugangsdaten und Projektdaten aus Logs. Fehler, die sich auch in der offiziellen Version reproduzieren lassen, können über deren Anlaufstellen gemeldet werden. [Offizielle Shotcut-Hilfe](https://shotcut.org/howtos/)
