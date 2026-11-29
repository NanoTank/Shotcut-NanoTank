# Stream-Copy-Export

Copyright (C) 2026 NanoTank.

## Bedienung

1. Im erweiterten Export unter **Video** die Option **Videostream unverändert
   übernehmen (Stream-Copy)** setzen. **Video deaktivieren** schließt den Stream
   vollständig aus.
2. Unter **Audio** normales Encoding, Stream-Copy für alle Ausgänge oder
   individuelle Einstellungen wählen. Im individuellen Modus zeigt jeder
   Abschnitt die zugeordnete Timeline-Spur und bietet Codec, Bitrate,
   Kanalanzahl und Kanalanordnung. **Diese Audiospur exportieren** steuert die
   Auswahl pro Ausgang. **Audio deaktivieren** schließt sämtliche Audioausgänge
   aus.
3. Namen, ISO-639-2-Sprachen und Kennzeichnungen lassen sich im jeweiligen
   Audioabschnitt bearbeiten. Die Kennzeichnungen verwenden die
   FFmpeg-Schreibweise, beispielsweise `forced+hearing_impaired+comment`.
   `0` entfernt zusätzliche Kennzeichnungen. Die Standardspur hat ein
   eigenes Kontrollkästchen.
4. Im Metadaten-Tab steuert **Original-Metadaten übernehmen**, ob der
   erweiterte Export Quellmetadaten übernimmt. Explizite Exportangaben haben
   Vorrang. **Kapitelmarken einbetten** verwendet die aktiven Kapitelmarker
   der Timeline. Der erweiterte Export übernimmt keine Kapitel aus der
   Quelldatei. Ohne eingebettete Timeline-Kapitel bleibt die Ausgabe
   kapitellos.
5. MKV, MP4 oder MOV wählen und den Dateiexport starten. Eine abgelehnte
   Stream-Kopie nennt den betroffenen Ausgang und den Grund. Die Auswahl
   bleibt erhalten.

Separate Audioausgänge folgen der Timeline-Reihenfolge. Ausgänge mit
expliziten Mischzuordnungen bleiben erhalten. Im Stream-Copy- und
individuellen Modus erhält jede übrige Audioquelle einen eigenen Ausgang.
Die globalen Modi und individuellen Optionen werden im Projekt gespeichert.
Benutzerdefinierte Export-Presets speichern die globalen Modi. Bestehende
Projekte und Presets öffnen standardmäßig im bisherigen Encoding-Modus.

## Implementierung

- `src/docks/encodedock.*` ergänzt die Exportsteuerung und stellt den Auftrag
  aus der unveränderten MLT-Projektstruktur zusammen. Die bestehende
  Kapitelgenerierung und Positionsbindung bleiben der einzige Pfad für
  Timeline-Kapitel.
- `src/streamcopy.*` prüft für jeden kopierten Ausgang die geroutete
  MLT-Struktur, die Originaldatei und den tatsächlichen FFmpeg-Muxer mit
  einem begrenzten Stream-Copy-Probelauf. Der Prüflauf verwendet keine
  Encoder. Aktive Bearbeitungen und nicht eindeutige Zuordnungen werden
  pro Ausgang abgelehnt.
- `src/multiaudio*` erweitert die bestehenden stabilen Track- und
  Ausgangs-IDs und speichert die FFprobe-Streamdaten an den importierten
  Produzenten. Die MLT-Quelldatei und der absolute Stream-Index bleiben
  direkt mit dem Clip verknüpft. Entfernen, Wiederherstellen und Verschieben
  verwenden die bestehende Timeline und Undo-Historie.
- `src/jobs/encodejob.*` verwendet die bestehende Multi-Audio-Jobkette.
  MLT rendert ausschließlich ausgewählte Encoding-Ausgänge. FFmpeg
  ordnet die fertigen oder die ursprünglichen Streams explizit zu und
  führt sie mit `-c copy` zusammen. Die Jobkette beendet einen Abbruch
  oder Fehler ohne Veröffentlichung der temporären Ausgabedatei.
- Das NanoTank-AppImage verwendet FFmpeg und FFprobe aus der gepinnten
  Runtime. `extensions/build/package-appimage.py` prüft beide Launcher beim
  Packen. `translations/shotcut_de.ts` enthält die deutschen Oberflächentexte.

## Grenzen

- Stream-Copy ist für die gesamte Timeline oder einen einzelnen vollständigen
  lokalen Quellclip vorgesehen. Markerbereich-, Stapel-, Aufnahme- und
  Netzwerkexporte verwenden den normalen Pfad. Einzelne Audiospuren
  erfordern die Timeline. Smart Rendering und verlustfreie Videoschnitte
  sind außerhalb des Umfangs.
- Ein kopierter Ausgang braucht einen eindeutig zugeordneten Quellstream.
  Schnitte, Mixing, betroffene Filter, Proxy-Export und unsichere zeitliche
  Abbildungen werden abgelehnt. Eine verschobene vollständige Audioquelle
  kann einen Timeline-Offset erhalten. Ein exportiertes Video mit Stream-Copy
  enthält die Quellframes mit ihren individuellen Präsentationsabständen.
- MP4 und MOV können weniger Kennzeichnungen und Tags speichern als MKV.
  Die Verfügbarkeit von Codec- und Container-Kombinationen wird mit dem
  konkreten FFmpeg geprüft. Quell-Untertitel und Anhänge werden beim
  direkten Stream-Copy nicht zusätzlich übernommen. Zwei-Pass-Encoding ist
  im gemischten Exportpfad deaktiviert.
- Ein einzelner Probelauf bestätigt die Muxer-Unterstützung für die
  gemessene Quelle. Später auftretende Paket- oder Schreibfehler können
  den Auftrag weiterhin abbrechen. Das Ziel wird erst nach erfolgreichem
  Muxen ersetzt.

## Nachweise

`extensions/tests/stream_copy.py` startet die Exportoberfläche in einem
isolierten Testverzeichnis. Die Prüfung vergleicht SHA-256 pro Paket,
Paketreihenfolge und PTS, protokolliert die FFmpeg-Kommandos und zählt
tatsächliche MLT-Renderphasen. Zusätzlich prüft sie Kapitel, Metadaten,
Abbruch, Auftragspublikation und die Zuordnung nach Änderungen an der
Timeline. Kleine Ergebnis- und Job-Protokolle bleiben in den zentralen
Testberichten erhalten.

Ausführung gegen ein entpacktes Review-AppImage:

```sh
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun --fps 30000/1001
python3 extensions/tests/stream_copy.py /path/to/squashfs-root/AppRun --size 3840x2160
```
