# Adaptive Frame Repair · Phase 4

Copyright (C) 2026 NanoTank.

Der kumulative Integrationsbranch baut auf dem stabilen `main` bei `711bc0bf`
und dem verifizierten Timeline-Performance-Stand `8ec572f5` einschließlich
Phase 2 auf. Die Kadenzmodule und Regressionen stammen aus `023f2b4c`.

## Bedienung in Shotcut

1. Einen lokalen Videoclip in der Timeline auswählen. **Werkzeuge → NanoTank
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

## Abnahme-AppImage

| Merkmal | Wert |
| --- | --- |
| Datei | `out/Shotcut-NanoTank-8e97bbdb-x86_64.AppImage` |
| Paketcommit | `8e97bbdbc751b2d0ae7c3dc466cdf03fae86c37e` |
| SHA-256 | `0ceadd6bd16cf103b3c75de9f338a3bcc526a20ccb87361c71a55a9b73e79076` |
| Dateigröße | 375.093.752 Bytes |

Das AppImage startete mit `APPIMAGE_EXTRACT_AND_RUN=1`, isolierten
Anwendungsdaten, einem Suchpfad ohne externes Python und absichtlich
ungültigen externen `PYTHONHOME`- und `PYTHONPATH`-Werten. Der GUI-Test klickte
die echten Schaltflächen im Bereinigungsreiter. Gemessen wurde vom Klick bis
zur ersten im GUI-Ereignisstrom gemeldeten Hypothese und bis zum sichtbaren
Diagnosetext auf einem Ryzen 9 7950X. Die Messungen verwenden synthetische
Clips und die Softwaredarstellung der isolierten Qt-Prüfung.

| GUI-Fall | Erste Hypothese s | Sichtbares Ergebnis s | Befund |
| --- | ---: | ---: | --- |
| 2160p60 H.264, automatische Analyse | 0,736 | 2,910 | Periode 2, geschätzte 30 fps |
| 2160p60 H.264, manuelle Periode 2 | 0,723 | 2,897 | Periode 2 bestätigt |
| 2160p60 H.264, falsche Periode 6 | 0,744 | 2,947 | Periode 6 widerlegt, Periode 2 bestätigt |
| Abstände 5 und 6 | 0,422 | 1,050 | Alternierendes Muster bestätigt |
| Wechselnde Phase | 0,402 | 1,518 | Zwei lokale Phasen bestätigt |
| Intaktes CFR | – | 0,633 | Keine belastbare Kadenz |
| Intaktes VFR | – | 0,689 | Keine belastbare Kadenz |
| Statische Szene | – | 1,215 | Keine belastbare Kadenz |
| Abbruch und Wiederanlauf | – | 0,509 | Ohne Ergebnis abgebrochen, Wiederanlauf erfolgreich |
| Prüffall für Plan und Freigabe | 0,301 | 0,444 | Schnelldiagnose, danach explizite Vollprüfung und Plan |

Beim 2160p60-Fall werteten automatische und manuelle Diagnose jeweils 240
Frames aus. Der GUI-Timer registrierte höchstens 53 ms Abstand zwischen zwei
10-ms-Ticks über die zehn Fälle. Die Auswertung ließ Quelle, Timeline-Clip
und Undo-Historie unverändert. Im Workflow-Fall enthielt der Plan 76
Vorschläge. Die ausdrückliche Auswahl gab eine native Position frei. Der
Prüflauf hinterließ keine Kadenz-Arbeitsordner.

Die vorherigen 56 Phase-3-Medienvergleiche und die separaten Evidenz-, Modell-,
Plan-, Quellenbindungs- und Freigabeprüfungen bestanden auf dem integrierten
Stand. Die aufgezeichneten Ergebnisse stehen unter `test-work/reports/`.

| Prüfung | Lauf-ID |
| --- | --- |
| Zehn reale GUI-Abläufe im AppImage | `968c9fcaa4aa4306af841937e9a0ea74` |
| 56 Phase-3-Medienvergleiche | `7a03d95d72b1455eaf3da6a6e4d08f79` |
| Phase-3-Plan- und Freigabevertrag | `987103b8488d48c78982c0fdc3d98be3` |

## Kumulative Regressionen

Alle neun gezielten Paketprüfungen bestanden. Sie umfassten das MLT-Overlay
mit Abgleich der enthaltenen Shotcut-Binärdatei, die nativen RIFE-/Timeremap-
Zeitpositionen und PCM-Daten, Timeline-Zustände in `c100`, `transitions` und
`mixed-edit`, Audio-Drags, AspectRepair, SpeedRamp, SpeedZoom und Blende über
Farbe, Foto-Blitz, Kapitelmarker sowie Mehrspur-Audioexport.

Die fünf ergänzenden Kadenzregressionen für 25 → 30, 25 → 29,97, 2160p-H.265,
AV1 und eine VFR-Zeitkadenz bestanden mit den gepinnten Python-Modulen. Es
gab in diesen gezielten Schlussaudits keine falschen Bildbestätigungen.

| Prüfung | Lauf-ID |
| --- | --- |
| Neun kumulative Paketregressionen | `90264aac74ed465cb43a6a8288e74147` |
| Fünf ergänzende Kadenzfälle | `eddb099bedcc4f2c9ec5a418d8c32a87` |
| SDK-CTest und Abnahmeübergabe | `phase4-8e97bbdb-delivery` |

## Speicherbilanz und Abnahme

| Messpunkt | Belegte Bytes |
| --- | ---: |
| Projekt und Integrationsworktree vor der abschließenden Bereinigung | 6.490.812.416 |
| Projekt und Integrationsworktree nach der Bereinigung der generierten Verzeichnisse | 3.631.255.552 |
| Dabei freigegebene Bytes | 2.859.556.864 |
| Verbleibender temporärer Quellworktree unmittelbar nach diesem Schritt | 101.933.056 |

Die registrierten Prüfläufe hatten zuvor bereits 8.470.700.032 Bytes
freigegeben. Die abschließende Bereinigung entfernte den SDK-Build,
Installationsstand, heruntergeladene Eingaben, Python-Prüfmodule, temporäre
Paketkopien und Arbeitsdaten. Die kompakten Prüfberichte liegen zentral im
Projekt. Der separat angelegte Integrationsworktree wird nach der Git-Sicherung
entfernt. Das neue Abnahme-AppImage, seine Prüfsumme und sein eindeutiges
Manifest bleiben in `out/` zur manuellen Abnahme erhalten.

Die Übernahme nach `main` und die anschließende Bereinigung der überholten
Abnahmepakete warten auf NanoTanks ausdrückliche Abnahme.
