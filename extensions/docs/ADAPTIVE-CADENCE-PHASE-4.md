# Adaptive Frame Repair · Phase 4

Copyright (C) 2026 NanoTank.

Der kumulative Integrationsbranch baut auf dem stabilen `main` bei `711bc0bf`
und dem verifizierten Timeline-Performance-Stand `8ec572f5` einschließlich
Phase 2 auf. Die Kadenzmodule und Regressionen stammen aus `023f2b4c`.

## Bedienung in Shotcut

1. Einen lokalen Videoclip in der Timeline auswählen. **Extras → NanoTank
   Cleanup…** öffnen und im Reiter **Video bereinigen** auf **Schnellanalyse
   starten** klicken.
2. Für eine Vorgabe vorher die Kadenz auswählen. Verfügbar sind die Perioden
   2, 3, 5 und 6, benutzerdefinierte Perioden von 2 bis 30 und zwei
   alternierende Abstände. Die Oberfläche prüft dieselbe Vorgabe auf der
   Originaldatei, die der Benutzer ausgewählt hat.
3. Unter **Hypothese und Stichproben ansehen…** stehen die nativen Zeitbereiche,
   Hypothesen und beobachteten Widersprüche. Die Schnelldiagnose zeigt die
   geschätzte Bildrate und Wiederholungsquote, sofern die Evidenz ausreicht.
4. **Vollständig verifizieren** liest den gesamten ausgewählten Videostream.
   Anschließend erstellt **Reparaturplan erstellen** einen Vorschlag für native
   Framepositionen. Die Tabelle nennt Frameindex, Original-PTS, Dauer,
   Begründung und Referenzframes. Vorschläge beginnen ohne Auswahl.
5. Gewünschte Zeilen in der Tabelle markieren oder **Alle Vorschläge auswählen**
   verwenden. **Ausgewählte Frames freigeben** speichert eine ausdrückliche
   Auswahl im Dialog. **Plan und Freigabe speichern…** schreibt `plan.json` und
   `approval.json` gemeinsam in einen neuen Ordner am gewählten Ziel.

**Abbrechen** steht während jedes Arbeitsschritts zur Verfügung. Beim Schließen
während eines aktiven Schritts wird dieser zuerst abgebrochen. Der Reiter
**Analyse / AspectRepair** bleibt für Seitenverhältnisse verfügbar.

Die Kadenzansicht erstellt Diagnose, Plan und Freigabe. Die spätere
Reparaturausführung ist in dieser Phase noch nicht verfügbar. Ein Plan enthält
keine Anweisung zur Framerate-Konvertierung. Seine Vertragsdaten binden eine
spätere Ausführung an die native Zeitachse, Dauer, Audiosynchronität und die
unveränderten Originalframes außerhalb der freigegebenen Positionen.

## Laufzeit und Verifikation

Das Linux-x86_64-AppImage enthält CPython 3.13.18, NumPy 2.3.5 und OpenCV
5.1.0 Headless. Die Archive sind in `extensions/build/appimage.lock.json`
mit SHA-256 fixiert. Der Worker startet den eingebetteten Interpreter im
isolierten Modus und verwendet die mitgelieferten FFmpeg-Werkzeuge. Analyse
und Verifikation erhalten den tatsächlichen Videostreamindex der ausgewählten
Quelle. Der Worker und seine Medienprozesse laufen in einer gemeinsamen,
von Shotcut abbrechbaren Prozessgruppe.

Die Schnellanalyse verwendet vier CPU-Decoderthreads und dieselben verteilten
Stichproben wie Phase 3.1. Sie liest weder die vollständige Zeitstempelliste
noch den Dateihash. Die Statuszeile meldet tatsächlich ausgewertete Frames,
Stichproben und Evidenz. Der Balken ist bei unbekannter Gesamtarbeit unbestimmt.

Die separate Vollprüfung liest Originalzeitstempel und native Metadaten in
einem `ffprobe`-Durchlauf. Ein FFmpeg-Durchlauf vergleicht seine PTS mit dem
Protokoll und liefert die Bildmerkmale. Plan und Freigabe verwenden das im
privaten Dialog-Arbeitsordner erzeugte und an sein Siegel gebundene Ergebnis.
Bei jedem der beiden Schritte wird die Quelle erneut anhand ihres Inhalts
identifiziert. Eine zweite vollständige Bilddekodierung ist dafür nicht nötig.
Der bestehende externe Phase-3-Validierungsvertrag für gespeicherte Pläne und
Freigaben bleibt strikt und reproduziert die Evidenz vor einer späteren Nutzung.

## Bekannte Einschränkungen

- Eine Schnelldiagnose belegt nur die untersuchten Fenster. Teilweise statische
  Quellen, lange GOPs, nicht entscheidbare Bildähnlichkeit und häufige lokale
  Wechsel können die Evidenz begrenzen. Ohne verlässliche Containerdauer ist
  keine verteilte Schnellprüfung möglich.
- FrameRepair bewertet den gewählten Originalstream. Die In- und Out-Punkte
  des Timeline-Clips begrenzen die Analyse der Quelldatei nicht. Die Anwendung
  verändert das Projekt und die Originaldatei durch diese Arbeitsschritte nicht.
- Timeline-Performance Phase 2 hat die angestrebten Commit-Zielwerte verfehlt.
  Der sporadische Sprung beim Ziehen unter KDE und der Split-Undo-Fall mit
  gemeinsamem MLT-Parent bleiben offen.
  [Timeline-Performance Phase 2](TIMELINE-PERFORMANCE-PHASE-2.md)

## SDK-Vorprüfung

Der SDK-Build bestand 11 von 11 CTest-Prüfungen. Die installierte Anwendung mit
vorgesehener Paketlaufzeit bestand zehn GUI-Szenarien. Darunter waren der
2160p60-Clip automatisch und mit manueller Periode 2, eine falsche Vorgabe,
die Abstände 5/6, ein Phasenwechsel, intaktes CFR und VFR, eine statische Szene,
Abbruch mit erneuter Analyse sowie Vollprüfung mit Plan und Einzelfreigabe.
Die Vorprüfung nutzte den Bereinigungsreiter mit isolierten Anwendungsdaten.
