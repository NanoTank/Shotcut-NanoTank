# Adaptive Kadenzerkennung in Frame Repair

Copyright (C) 2026 NanoTank.

## Bedienung

1. Einen lokalen Videoclip in der Timeline auswählen und **NanoTank Cleanup**
   öffnen.
2. Unter **Video bereinigen** das Analyseverfahren auswählen und **Clip
   analysieren** starten. **Adaptive Kadenzerkennung** ist voreingestellt.
   **Klassischer Bildvergleich** verwendet den bisherigen Ablauf einschließlich
   Frame-Inspektor und experimenteller VFR-Ausgabe.
3. **Kadenztreffer ansehen** öffnet die Quellframes mit Zeitstempel, Befund und
   Abschnitt. Ein gefüllter Kreis kennzeichnet einen visuell gestützten Treffer,
   eine Raute eine Vorhersage der Kadenz und ein Dreieck Unsicherheit oder
   einen Widerspruch. Der Balken darüber ordnet die Treffer auf drei Spuren
   und hinterlegt die erkannten Abschnitte. Ein Klick springt im Projekt zur Stelle im gewählten
   Clip. Die Einzelbildnavigation läuft anschließend über den Shotcut-Player.
4. In **Erweiterte Einstellungen** stehen die vollständigen
   Kadenzabschnitte mit Periode, Phasen und geschätzter Ursprungsbildrate.
   Nach Änderung der maximalen Periode **Clip analysieren** erneut wählen.
   Die Messwerte bleiben für die Dauer des Cleanup-Dialogs zwischengespeichert.

Die Analyse verwendet die ganze Originalquelle und deren native
Präsentationszeitstempel. Beim Springen wird der Zeitstempel relativ zum
ersten Quellbild auf das Projektraster gerundet. Clip-In und Timeline-Start
werden berücksichtigt. Befunde außerhalb des aktuell geprüften Ausschnitts
werden nicht angesprungen. Eine niedrigere Projektbildrate kann einzelne
Quellframes für die Wiedergabe auslassen. Clips mit Proxy, erzwungener
Quellbildrate oder Videozeitversatz benötigen für den Sprung die unveränderte
Originalwiedergabe.

## Reparatur

**Video automatisch bereinigen** erzeugt bei qualifiziertem Material eine
separate verlustfreie CFR-Datei. Eine Sektion muss das vollständige Raster
über mindestens acht Zyklen erklären. Bildidentität wird beim Schreiben
unabhängig mit SHA-256 am nativen Raster nachgeprüft, auch für Duplikate am
Cliprand, für die dem Detektor Bewegungskontext fehlt. Eine Vorhersage,
ein ähnliches Bild oder eine widersprüchliche Position allein reicht
für die CFR-Reparatur nicht aus. Die vorhandenen Format-, Zeitraster-,
Laufzeit-, Audio- und maximalen Bildzeitverschiebungsprüfungen gelten
weiterhin.

**Ergebnis ansehen** zeigt die tatsächliche Ausgabedatei. Der reparierte
Clip kann als Quelle abgespielt werden. **Ergebnis übernehmen** wird erst
nach erfolgreicher, profilabhängiger MLT-Wiedergabeprüfung freigegeben.
Die ausdrückliche Übernahme ersetzt die Quelle des gewählten Timeline-Clips
unter Beibehaltung von In/Out und Filtern und ist rückgängig zu machen.
Die Originaldatei bleibt erhalten. Die separate Datei bleibt für spätere
Projektöffnungen erforderlich.

Wechselnde oder unvollständige Kadenzen, VFR, komprimiertes Audio und weitere
im klassischen CFR-Worker gesperrte Formatkombinationen können diagnostiziert
werden. Die adaptive Pipeline erzeugt dafür derzeit keine freigegebene
Timeline-Reparatur. Ein höheres Projektraster kann Wiederholungen bei der
Wiedergabe oder beim erneuten CFR-Export wieder einführen. Die
[Prototyp-Dokumentation](../prototypes/adaptive-cadence/README.md) beschreibt
die Grenzen der Detektion bei natürlichen Stops, geringer Bewegung und
wechselnder Kadenz.

## Lokale Verarbeitung

Der bestehende asynchrone Cleanup-Worker führt die Bewegungsmessung und
Auswertung aus. Die AppImage-Version enthält CPython, NumPy, OpenCV Headless
sowie FFmpeg und ffprobe. Die Build-Datei pinnt die Laufzeitkomponenten
anhand von SHA-256; die Laufzeit installiert und lädt keine Pakete aus dem
Netz nach. Die Medienwerkzeuge sind auf Datei- und Pipe-Protokolle
beschränkt. Die adaptive Analyse speichert ihre Bewegungsmessungen im
temporären Dialogverzeichnis und erzeugt keine Vorschau-Einzelbilder.
Die bestehende Ergebnisansicht decodiert ihre Vergleichsbilder lokal.
Bei Übernahme bleiben die Datei und die Prüfberichte im lokalen
Shotcut-Datenverzeichnis.

## Prüfnachweise

- Die 18 synthetischen Fälle aus dem Prototyp und der präparierte
  Realfilm-Ausschnitt liefern im Worker dieselben Quellframe-Zahlen,
  Markierungen, Zeitstempel, Perioden und Abschnitte wie im CLI.
- Die adaptive CFR-Reparatur wurde mit Periode 2 (50 → 25 Bilder/s) und
  Periode 13 (26 → 24 Bilder/s) geprüft. Die Frame-Zuordnung entspricht
  der Grundwahrheit und die Quelldateien haben dieselbe SHA-256-Prüfsumme
  wie vor dem Test.
- Der Qt-Test mit gebündelter Python-Laufzeit prüft Abbruch, Cache bei
  geänderter Suchperiode, Klicknavigation mit getrimmtem Clip und Vorlauf,
  getrennte Darstellung der Vorhersagen sowie den tatsächlichen
  Ergebnisvergleich und Undo/Redo der CFR-Übernahme.
- Klassische Worker-Regressionen bestanden mit 21 CFR- und 22 VFR-Fällen.
  Im gepinnten SDK bestanden 11/11 CTest-Tests.
- Das private Abnahmematerial wurde für Entwicklung und Tests nicht verwendet.
