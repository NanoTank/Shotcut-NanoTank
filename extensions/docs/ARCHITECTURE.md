# Phase 2C: einfacher Ablauf, getrennte Kompatibilitätsentscheidung

Copyright (C) 2026 NanoTank.

Standardansicht führt durch Analyse, eine empfohlene automatische Dateireparatur
und separate Ergebnisentscheidung. Unveränderte Phase-2A-/2B-Reparaturpfade;
Automatik übernimmt keine manuellen Entwürfe. Expertenwerkzeuge bleiben hinter
einem scrollbaren erweiterten Bereich vollständig erhalten.

`nanotank-cleanup-verify` läuft als eigener lesender Prozess mit gepinntem MLT:
Originalraster, Projekt-FPS, vollständige Bild-/Längen- und fortlaufende
Tonprüfung sowie eigenständige Seeks. Dateiintegrität und MLT-Wiedergabe sind
getrennte Aussagen. Alle Abweichungen bleiben dokumentiert. VFR erhält keine
Timeline-Freigabe; keine globale Änderung an avformat oder Timeremap/RIFE.

`result-view` decodiert die tatsächliche Ergebnisdatei am Originalzeitpunkt;
`validate-result` prüft unmittelbar vor expliziter Übernahme erneut Datei- und
Mapping-Identität. Projekt-/Clip-/Profil-Guard und undo-fähiger Ressourcenwechsel
bewahren In/Out und Filter. Abbruch darf kein verspätetes Ergebnis übernehmen.
[Vertrag und Grenzen](CLEANUP-PHASE-2C.md).

---

# FrameRepair Phase 2B: Original-PTS und prüfbarer Entscheidungsentwurf

Copyright (C) 2026 NanoTank.

`framerepair_vfr.py` ergänzt den unveränderten Phase-2A-Reparaturpfad um
Inspektionsdaten, einzelne Entscheidungen und separate VFR-Dateien. Plan,
Originalanalyse und Vorschau bleiben getrennt. Nur identische Entnahmen sind
normal freigegeben; Vergleich mit dem letzten tatsächlich behaltenen Bild
verhindert unsichere Kettenentscheidungen. Unterschiedliche Bilder erfordern
bewusstes Experiment. Lokale Entwurfs-Undo/Redo-Kommandos betreffen kein Projekt.

Behaltene PTS müssen exakt übereinstimmen; feinere nicht darstellbare Uhren
werden vor Matroska-Ausgabe abgelehnt. AAC wird ausschließlich in MP4 mit
verlustfreiem H.264 qualifiziert und nach Samples, Paketen, Priming/Discard und
Zeitstempeln vollständig nachgeprüft. Veröffentlichung erst nach vollständiger
Bild-/Ton-/Zeitkontrolle; Originale sind unveränderlich.

MLT-VFR-Reimport ist keine präzise Sichtreferenz: das feste Projektraster kann
nachfolgende Bilder vorziehen. Inspektor decodiert Original/Variantenbild am
Original-PTS direkt und unabhängig davon. Keine Änderung am MLT-Kern oder an
RIFE-Rundungen. Planintervalle und Haltezeiten bilden den späteren RIFE-Anschluss,
noch keine Interpolation. [Vertrag und Tests](CLEANUP-PHASE-2B.md).

---

# FrameRepair: geprüfter Dateiplan statt MLT-Zeitmapping

Copyright (C) 2026 NanoTank.

Eigener Cleanup-Tab und abbrechbarer Worker mit nativen Originalframe-Hashes,
vollflächigen Ähnlichkeits-/Szenenmessungen und originalen PTS. Rationaler Plan
und unabhängige Prüfung jedes Ausgabeframes sowie sämtlicher PCM-Samples/
Audiopakete vor No-overwrite-Veröffentlichung. Keine Timeline-/Profilmutation,
keine RIFE-Interpolation, keine neue MLT-Framerundung. Vorschau separat skaliert
und in kurzen Bereichen gecacht. Bewusst bestätigter experimenteller Modus
übergeht nur die Bildmusterempfehlung, keine technischen Integritätsgrenzen.
[Konkreter Vertrag und Einschränkungen](CLEANUP-PHASE-2A.md).

---

# Cleanup-Diagnose: Darstellung getrennt von Analyse

Copyright (C) 2026 NanoTank.

`cleanupreport.h` erzeugt aus konstanten Diagnosewerten kompakte Zusammenfassung
und lesbare Detailansicht. Der Detailschalter ersetzt die Ansicht innerhalb des
bestehenden Bereichs; Rohbericht wird separat auf Wunsch geöffnet. Zwischenablage
und Dateiexport verwenden das vollständige aktuelle JSON. Analysebedingungen,
Rohdaten und AspectRepair bleiben erhalten. [Prüfbelege](CLEANUP-DIAGNOSIS-UI.md).

---

# NanoTank Cleanup – neue Benutzerwerkstatt (30.10.2026)

Copyright (C) 2026 NanoTank.

`extensions/cleanup/` integriert Qt-Dialog und eigenständige FFprobe-/FFmpeg-
Analyseprozesse. Projektkorrektur nutzt vorhandene MLT-SAR-Eigenschaften und
Timeline::UpdateCommand. Interne Cache-/Testbereinigung bleibt unabhängig.
Analyse, Reparaturplan, Ergebnisvariante und skalierbare Vergleichsvorschau
sind getrennte Verantwortlichkeiten. Experimenteller manueller Modus und
Originalframe-/PTS-Zuordnung sind verbindliche Voraussetzungen späterer
FrameRepair-Implementierung. Keine Vorschauproxies als Analysedaten.
[Vertrag, Risiken, 4K/8K-Vorschau und Phasengrenzen](CLEANUP-PHASE-1.md).

---

# Abgenommener Integrationsstand wird getrennt versioniert (29.10.2026)

Copyright (C) 2026 NanoTank.

Keine Architektur- oder Rendereränderung in der Commitphase. Technische und visuelle
Abnahme durch NanoTank liegt vor. Die freigegebenen Gruppen trennen Speicher-Tests,
RIFE-Hinweis, atomaren MLT-Patch/Bauweg, SpeedZoom, ScrollText, Regressionen und Doku.
Patch, gepinnter Builder, SDK-, Repository- und Paketprüfung sind gemeinsam in G3;
alle benötigten Patch-/Rezeptdateien sind damit versioniert. Externe gepinnte
SDK-/Quellarchive werden weiterhin über das bestehende Lockfile bezogen.
Lokale Reviewtests und ihre ignorierten Fixture-Voraussetzungen bleiben dokumentiert;
keine vollständige GPU-/Desktop-CI-Abdeckung oder Bitreproduzierbarkeit behauptet.
[Commitphase und Mergevorprüfung](INTEGRATION-MERGE-PLAN.md). Ältere Stände folgen.

---

# Gemeinsame AppImage: Integration qualifiziert (29.10.2026)

Copyright (C) 2026 NanoTank.

Keine neue Produktarchitektur. Bestehende SDK-/Installations-/Paketpipeline enthält
verifiziertes Core-Overlay, natives SpeedZoom-/ScrollText-Modul und RIFE-UI/Worker.
Neuer frischer Core-Bau und negative Manifest-/Modulprüfungen bestätigen die Patchbindung;
kein bitidentischer Neubau unter verschiedenen absoluten Buildpfaden behauptet.
Gemeinsamer Test benutzt echte native Rampen, teilweise darin eingebettete SpeedZoom-
Übergänge, transparenten vertikalen HTML-Text und mehrere Audiospuren.
Nur QA-Testhooks/Treiber ergänzt. Native11/11, Paketframe204/205, Seeking, Desktop-
Legacy-Ausgabe und alle angeforderten Ausgaberastern technisch bestanden.
[Artefaktidentifikation, Plattform-/Backendgrenzen und Belege](INTEGRATION-ACCEPTANCE.md).
Vorherige Architekturstände folgen unverändert.

---

# ScrollText: begrenzte HTML-Importoptimierung (29.10.2026)

Copyright (C) 2026 NanoTank.

Renderer/Quellzeit/Loop/Schatten bleiben unverändert. Neuer Importhelfer ergänzt
HTML-Semantik, explizite Kodierungsprüfung und diagnostische Qt-Selektorproben.
Öffentliche QTextDocument-APIs erhalten absolute Zeichenabstände über temporär
markierte Textläufe beim Export; ohne solche Läufe bleibt toHtml() unverändert.
scrolltext.import.original und scrolltext.import.bytes ergänzen den bestehenden
undo-fähigen State; der Renderer benutzt weiterhin ausschließlich scrolltext.html.
Projekt hält die Originalvorlage ohne Ressourcenladen. Keine Browserengine und
keine neue Positionierungs-/Timeline-Architektur. RIFE/SpeedZoom/Core-Patch erhalten.
[Entscheidungen, Belege und Diagnosegrenzen](SCROLLTEXT-HTML-OPTIMIZATION.md).
Historische Architekturstände folgen.

---

# SpeedZoom: optionale Zwei-Quellen-Mischung (28.10.2026)

Copyright (C) 2026 NanoTank.

`warp_blend_frames` ergänzt den bestehenden Übergangszustand, Default 0, UI 0–20.
Nur innerhalb des Blendfensters besitzt der verzögerte Bildcallback zusätzlich
eine Referenz auf den Partnerframe. Beide aktuellen Quellen durchlaufen separat
den unveränderten Warp-Kernel, mit am Wechselmaximum begrenzter Gegenphase.
Smoothstep-Gewichte und premultiplizierte Alpha-Mischung, keine Zeitumrechnung.
Bei 0 und außerhalb des Fensters bleibt der bisherige Ein-Quellen-Callback aktiv.
Kurze Fenster werden unter Erhalt reiner Endframes verkürzt. Bestehende
Undo-/Projekt-/Exportarchitektur bleibt erhalten; keine RIFE-/Core-Änderung.
[Details, Regressionen und Grenzen](SPEEDZOOM-BLEND.md). Frühere Abschnitte folgen.

---

# Numerischer MLT-Core-Patch im SDK-Paketbau (28.10.2026)

Copyright (C) 2026 NanoTank.

Ein versionierter Patch auf gepinnter MLT7.41-Quelle verbessert timeremap-
speed_map-Integration und gemeinsame Frameindexauswahl, ohne neue Services,
Projektproperties oder RIFE-/Timeline-Architektur. Framezeit wird kompensiert in
Projektframes integriert und mit rationalen Profilraten samt getrenntem Rest
klassifiziert. Pro-Frame-Snapshot enthält den einmal bestimmten Quellframeindex.
Die vier Frameverbraucher verwenden denselben Index; Domainänderungen setzen
die Integration zurück. Strikte FP-Optionen nur für link_timeremap.c.

mlt_overlay.py baut im gepinnten SDK einen eigenen verifizierten Core-Modulcache;
das offizielle Framework und der gemeinsame Runtimebestand bleiben unverändert.
sdk-build.sh nutzt das Overlay im lokalen Repository/Installationsbaum, der
Paketbau prüft Modul-/Quell-/Patch-/Rezeptfingerabdrücke und protokolliert sie.
Nur Linux x86_64 mit64 Long-double-Mantissenbits qualifiziert.
[Begründung, konkrete Tests und Auswirkungen](RIFE-QUALITY-PHASE-2.md).
Die folgenden Abschnitte dokumentieren die bisherigen Architekturstände.

---

# Gemeinsame ShotcutNanoTank-Integration (26.10.2026)

Copyright (C) 2026 NanoTank.

SpeedZoom, Fließtext Phase1C und RIFE SpeedRamp Phase3 einschließlich Cleanup
sind gemeinsam integriert. Freigegebene Renderer/Parameter/Bedienung bleiben
unverändert. Separate SDK-/Installations-/Paketpfade und ein gemeinsamer Qt-Test
prüfen das Zusammenwirken mit Undo/Redo, Save/Reopen, Videoexport und Audio.
[Prüfbelege, Paketstart und bekannte Einschränkungen](NANOTANK-INTEGRATION.md).
Die folgenden Abschnitte dokumentieren die bisherigen Einzelstände.

---

# Produktentscheidung zum Phase-1C-Abschluss

Phase 1C einschließlich Schriftgrößen- und Längenfix von NanoTank manuell
abgenommen. Keine eigene Positionssteuerung; der vorhandene Filter „Größe,
Position & Drehen“ ist praktisch als ausreichend bestätigt. Freiformmasken und
Objektverdeckungen zunächst ebenfalls über vorhandene Shotcut-Filter. Der frühere
Zukunftsbacklog bleibt historische Planung, keine Implementierungsfreigabe.
[Entscheidung und gezielte Rücknahme](SCROLLTEXT-POSITION.md).
[Phase-1C-Abschluss](SCROLLTEXT-PHASE-1C.md). Folgende Architekturstände bleiben erhalten.

---

# ScrollText Phase 1C: Layout und Bewegung getrennt

Original-HTML bleibt unverändert; horizontale Richtungen erzeugen eine abgeleitete
einzeilige QTextDocument-Kopie aus formatierten Fragmenten. Gemeinsamer Zustands-/
Frame-Snapshot erweitert um Richtung, Loop und Gap. Absolute Quellzeit, direkte
Zyklus-/Restphasenberechnung, nur sichtbare Kopien mit Schattenbounds. Keine
akkumulierte Animation und kein Zurücksetzen bei Trim/Split. Bisheriger vertikaler
Pfad und Schattenkernel unverändert. Details und geprüfte Grenzen:
[SCROLLTEXT-PHASE-1C.md](SCROLLTEXT-PHASE-1C.md). Masken/Perspektive bleiben
Zukunftsplanung; SpeedZoom unverändert.

---

# ScrollText Phase 1B.1: native Schattenebene

Optionale `scrolltext.shadow.*`-Werte erweitern den vorhandenen Zustands-/
Frame-Snapshot. Fehlendes enabled bedeutet aus, der alte Renderpfad bleibt
bytegleich. Native QTextDocument-Alpha-Abdeckung, endlicher separierbarer
Gauß-Blur und farbige Schattenebene vor SourceOver der originalen Schrift.
Projektpixel-Versatz/-Radius werden mit der Ausgabeauflösung skaliert.
Kein externer Filter und kein zusätzlicher Producer. Details:
[SCROLLTEXT-PHASE-1B1.md](SCROLLTEXT-PHASE-1B1.md). Masken/Occlusion/Perspektive
bleiben Zukunftsplanung, SpeedZoom bleibt unverändert.

---

# ScrollText Phase 1B: editierbarer Clipzustand

Aktuelle ScrollText-UI verwendet QTextEdit/QTextCursor mit derselben
QTextDocument-Semantik wie Shotcuts QML-RichText-Kern. Das QML-Filter-VUI bleibt
filtergebunden; das eigene Widgets-Eigenschaftenpanel wird direkt im gemeinsamen
Shotcut-Target gebaut. Gemeinsamer Offline-Dokumenttyp für Import/Editor/Renderer,
HTML und Tempo als Zustand, atomare Service-Lock-Updates und UUID-basierte
Projekt-Undo-Kommandos. Bestehende Frame-Snapshots und Quellzeit unverändert.

Umfang, Implementierungsentscheidung und tatsächlich geprüfte Grenzen:
[SCROLLTEXT-PHASE-1B.md](SCROLLTEXT-PHASE-1B.md). SpeedZoom unverändert.
Spätere unabhängige Masken-/Occlusion-/Perspektivkomponenten sind nur im
[ScrollText-Backlog](SCROLLTEXT-BACKLOG.md) geplant und nicht implementiert.

# RIFE: exakte Projektgrenzen auf anderem Quellraster (26.10.2026)

Copyright (C) 2026 NanoTank.

Die rationale Timeline-Zeit bleibt maßgeblich. Die CLI deckt sie durch lokal
PTS-verifizierte CFR-Originalframes plus Randkontext ab; RIFE verdoppelt weiterhin
gleichmäßig. Bei rasterfremden Grenzen wird ausschließlich die dichte Bildfolge
um den Schnittversatz verschoben und auf `ceil(Dauer * Quell-fps * Faktor)`
Bilder bei `Bildzahl / Dauer` fps abgetastet. Der ausgewählte Zeitraum bleibt
exakt erhalten. Der Worker wählt dann PCM mit unabhängigem Samplevergleich;
quellframe-genaue Schnitte behalten bisherigen CFR-/Audiocopy-Pfad.
Keine Änderung an nativer Rampenplanung, Timeline-Undo, Oberfläche oder Cache-
Lebenszyklus. Metadaten-/Bereichsanalyse und Prozessgruppenabbruch bleiben erhalten.
VFR wird im benötigten Bereich weiterhin abgewiesen.
[Entscheidung, Original-MKV-/GUI-Nachweise und Grenzen](RIFE-FRAMERATE-FIX.md).
Die nachfolgenden Abschnitte beschreiben frühere Prüfstände.

---

# RIFE Phase 3: nativer Zeitfilter und Timeline-Undo (25.10.2026)

Copyright (C) 2026 NanoTank.

Aktueller RIFE-Quellzugriff: reine Metadaten ohne implizite Framezählung,
`ffprobe -read_intervals` und direktes zeit-/framebegrenztes FFmpeg-Seeking.
Absolute Präsentationszeitstempel, Containerbeginn und MKV-Tickrundung werden
vor/nach PNG-Extraktion abgeglichen; VFR im benötigten Bereich wird abgewiesen.
Der Worker meldet Phasen/Heartbeats und den weiterhin vollständigen Cache-Hash
mit Bytefortschritt. [Gezielter Fix und Nachweise](RIFE-RANGE-ANALYSIS-FIX.md).

Der vorhandene Qt-Dialog und CLI-Worker bleiben die einzige Interpolationspipeline.
`extensions/rife/rampplan.h` plant vier sinusförmige native `speed_map`-Keyframes
und eine vollständige ganzzahlige Ausgabelänge durch MLT-Animationsevaluation.
Der resultierende ProRes-Quellbereich bleibt unverändert vier Sekunden lang;
MLTs `timeremap` verarbeitet Bild und Originalton mit optionaler Tonhöhenkorrektur.
Ein vorhandenes `Timeline::OverwriteCommand` ersetzt/verlängert den Zielclip als
einen Undo-Schritt. Andere belegte Bereiche dürfen nicht überschrieben werden;
keine Ripple-Operation und keine Änderung an Timeline-/Filter-Grundklassen.

Projekt/Profil, ursprüngliche Spur/Quellkennung/Position/In/Out und relevante
Quelloptionen werden vor/nach dem Hintergrundjob geprüft. Flüchtige Decoder-
Metadaten sind davon ausgenommen. Vorhandene Benutzerfilter/-links werden abgewiesen.
Spätere native Keyframe-Edits starten keinen Worker; eine erneute Längenplanung
findet erst über einen neuen Berechnen-Vorgang auf dem Originalausschnitt statt.
Rampen-/Pitchparameter ändern den RIFE-Cachekey nicht. Undo löscht Benutzerergebnisse nicht.

[Bedienung, Rahmenbedingungen und Testnachweise](RIFE-PHASE-3.md).
Die folgenden Phase-2-/Prototypabschnitte beschreiben frühere Implementierungsstände.

---

# RIFE Interpolator: Offline-Vorverarbeitung (25.10.2026)

Copyright (C) 2026 NanoTank.

Projektweite Testartefakte werden schrittweise auf `extensions/tests/workspace.py`
und `test-work/<component>/` umgestellt. Registry/Token/Inode/UID, aktive Locks,
Prozess-Startzeiten, Git-/Symlink-Grenzen und exklusive Dateileases begrenzen
Bereinigung auf eindeutig eigene, nicht benutzte Testdaten. Erfolg räumt auf;
Diagnose und ausdrücklich manuelle Reviewläufe bleiben geschützt. SDKs und
persistente Benutzer-RIFE-Dateien werden nicht adoptiert. [Regeln und Nachweise](TEST-CLEANUP.md).

RIFE Phase 2: Qt-Dialog unter `extensions/rife/`, QAction in MainWindow,
asynchroner QProcess-Adapter für die bestehende eingebettete CLI. Exakte rationale
In-/Dauer aus Timeline-ClipInfo und Projektprofil, originale Quelldatei; keine
Timeline-Mutation. Hashcache und atomare persistente Veröffentlichung, undobarer
Playlist-Import, Projektidentitätsprüfung und Prozessgruppenabbruch. UI nicht modal.
[Bedienung und vollständige Testnachweise](RIFE-PHASE-2.md). Prüfstand bis Abnahme schützen.

FFV1-Export: gemeinsamer Helfer korrigiert die fehlende progressive Frame-Property
des gepinnten timeremap im CLI-Ausgabepfad per verlustfreier FFV1-Neukodierung mit
`setfield=prog`, expliziter Field Order und Audio-Streamcopy. Vollständige Bildhash-/
Audio-Paket-/Field-Flag-Prüfung. Keine Deinterlace-Operation oder MLT-Binaryänderung.
`--full-source` berechnet nur die Testprojektlänge bis zum Quellende; MLT bleibt
alleiniger Zeitrenderer. [Nachweise und Grenzen](RIFE-PROGRESSIVE-EXPORT.md).

Phase 1B ergänzt `review.py` als Orchestrierung des bestehenden Prototyps:
Dateipfad/Startzeit, vier Sekunden/8×, Audio-Paketvergleich, generische echte
MLT-Rampenexporte mit Originalauflösung und isolierter Launcher. Optionaler nächster
Quellframe als Endkontext; die Eingabebildsequenz wird vor dem Muxen auf exakt N×F
Samples begrenzt, damit keine Video-Framegrenze das Audio vorzeitig beendet.
Kein eigener Zeitfilter. [Nachweise und Realmedienstatus](RIFE-PHASE-1B.md).

Phase 1 ist ein eigenständiger Python-CLI unter `extensions/prototypes/rife/`.
Bestehende lokale RIFE-ncnn-Binary, rekursive konstante Verdopplung aller Frames,
Originalbilder explizit erhalten, letzter Frame ohne Extrapolation gehalten.
N×F Samples bei F-facher nomineller Framerate, Dauer N/fps bleibt konstant.
All-intra ProRes HQ/MOV, PNG/RGB8 als RIFE-Eingabe; keine HDR-Erhaltgarantie.
Audio wird kopiert oder ausdrücklich samplegenau nach PCM dekodiert, nie hier
zeitgestreckt. Kein neues MLT-Modul und keine Änderungen am Shotcut-Core.

Speed Ramping ausschließlich durch Shotcuts bestehenden Link `timeremap`,
`speed_map`, Metadatenkennung `speedForward`. Separater Verifier exportiert mit
der unveränderten entpackten 26.9.27-Laufzeit, gleicher Farbraumpipeline und
200-fps-Bildoracle. Explizite Chain-Länge für einen vollständigen 32-s-Slow-Test.
Kein Produktionsinstallationszugriff, keine JobQueue-/GUI-Abnahme behauptet.
[Testnachweise und bekannte Rundungsgrenze](RIFE-PHASE-1.md).
Die folgenden Architekturentscheidungen bleiben historische Referenz.

---

# Aktuelle technische Grenze: Funktionalität vor Performance (24.10.2026)

Zwei kleine pixelidentische Optimierungen sind abgeschlossen. warp_job hält
48 vorberechnete Sample-Metadaten (Levelzeiger, Skala, Mixgewichte). Bildzentrum
und Koordinatensummen werden wiederverwendet. fmod wird nur außerhalb der ersten
positiven Spiegelperiode aufgerufen; dieselbe Reflexions-/Rundungsfolge bleibt.
Kein globaler Cache, keine reziproken Näherungen, keine neuen Matheflags oder
geänderten Shutter-/Mipmap-/Presetwerte. Weiterhin acht disjunkte Zeilenslices.
Weitere Thread-/CUDA-/Performanceexperimente sind ausdrücklich zurückgestellt.

V2-Regression verwendet den eingefrorenen nativen Renderer als separates Oracle:
182 Frames je Änderung, Rand-/Alpha-/Seekfälle, echte Exporte aller Presets,
Custom und Migration bei 25/30/50/60 FPS; Audio gegen normale Mix-Baseline.
Gepackte Anwendung und echte JobQueue ebenfalls geprüft. AppImage-Provenienz
enthält einen Quellfingerabdruck für dirty Review-Builds; Paketname enthält ihn.
Keine privaten Identitätsdaten oder Quellclips. Details in USER-REVIEW.md.

---

# SpeedZoom ausschließlich AE-Warp (24.10.2026, aktuelle Entscheidung)

Native extreme-Bildwirkung freigegeben. Keine Versionswahl mehr; der einzige
Produktionsrenderer ist warp_v2.c, dessen Mathematik unverändert bleibt.
Die Property `warp_style=ae-warp-v2` bleibt interne Formatkennung, keine UI-Wahl.
Neue Dienste haben speedzoom_version=2. Neue UI-Übergänge verwenden reference.

warp_v2_read_settings() ist die gemeinsame zustandslose Auflösung für Renderer
und UI. Alte Version/zoom/motion_blur ohne aufgelöste V2-Werte ergeben Migration
v1-to-v2-1: A 1→Zoom, B 1/Zoom→1, Blur übernommen, übrige reference-Werte.
Vorhandene V2-Properties haben Vorrang. readState liefert kanonische V2-Werte,
Custom und Herkunftskennung; applyState speichert sie über den normalen Undo-/
XML-Pfad. Nur lesendes Öffnen verändert keine Datei und keinen Live-Dienst.
Die frühere Zusage bytegleicher V1-Ausgabe ist durch die ausdrückliche neue
Produktentscheidung ersetzt; UI und Produktvision benennen geänderte Bildwirkung.

Dependency-Audit: alte Bildfunktionen waren dateilokal, keine externen Aufrufer.
Produktions-Legacy-Code entfernt. Altes Timing und historische Pixeltestquellen
bleiben erhalten, aber die alte P1-/P2-Pixelwirkung ist kein aktueller CTest-Vertrag.
Neuer unabhängiger Vertrag gegen eingefrorenen Renderer inklusive Migration.

Referenzsicherung und nächste Performancegrenze: AE-WARP-PERFORMANCE.md.
Die folgenden Einträge sind historische Entscheidungen und wurden hier ersetzt.

---

# Native AE-Warp-v2: Integrationsentscheidung (24.10.2026)

Die in PRODUCT-VISION.md dokumentierte visuelle Prototypfreigabe ist erteilt.
`warp_style=ae-warp-v2` aktiviert den portierten Renderer; ohne diese Kennung
bleibt Legacy unverändert. `warp_*`-Properties speichern aufgelöste Einstellungen,
`warp_preset` ist nur die UI-Kennung gentle/reference/extreme/custom. Der bestehende
State-/Undo-/XML-Pfad trägt alle Properties; Presetwahl ist ein einzelner Befehl.
Dauer bleibt In/Out, Wechselpunkt bleibt `switch_point`. UI im normalen
LumaMixTransition-Panel, keine zusätzlichen Filter/Spuren/externen Fenster.

`warp_v2.c` übernimmt Settings-Kurven, 48 Samples, Premultiplied-Float-Mipmaps und
kalibriertes Linsenmodell des akzeptierten Python-v2. Quellen bleiben unverändert;
MLT liefert das aktuelle bewegte Quellframe. Die Belichtungsintegration betrifft
wie im Prototyp die Transformation, ohne neue Quellzeit-Seeks. Das optische
Linsenmodell und die Shutter-Phase sind die akzeptierten Prototypwerte, keine
Behauptung über Adobes interne Implementierung. Randspiegelung virtuell;
Mipmaps je Frame lokal. Zunächst Referenztreue, noch keine Performancegarantie.

Native PNG-Parität <=1/255 und kleiner echter bewegter Videoexport geprüft;
Details, Grenzen, Logs und nächster manueller Prüfschritt im aktuellen STATUS.
Die folgenden P2-Abschnitte beschreiben den weiterhin vorhandenen Legacy-Code.

---

# Fork-Architektur und Buildentscheidungen

## Ausgangsbasis

Fork: `NanoTank/shotcut`, Basis von `feature/speedzoom` ist `main` bei
`34dde4fce394652c00d8f7af9ac2ce37dab1ed92` (22.10.2026).
Die frühere Untersuchung betraf den Tag 26.9.27 bei
`325c2cc6422d93567d4edb57f1fee401f73beea1`. Die relevanten Widget-, Mix-Tractor-
und Trim-Schnittstellen sind weiterhin vorhanden. Der Fork wurde nicht downgradet.
`master` wird nicht verändert. Nur ein PR nach `main` soll fertige Änderungen
zusammenführen.

Historische Quellen im bisherigen Repository:
[README](https://github.com/NanoTank/ShotcutPlugins/blob/main/README.md),
[STATUS](https://github.com/NanoTank/ShotcutPlugins/blob/main/STATUS.md),
[Architektur](https://github.com/NanoTank/ShotcutPlugins/blob/main/docs/ARCHITEKTUR-UEBERGANG.md).
Alle drei Dokumente wurden für die Übernahme vollständig gelesen; sie beschreiben
den früheren Filter-Versuch und die Planung, nicht den aktuellen Fork-Stand.

## Eine eindeutige Quelle pro Komponente

Die aktiven Erweiterungen liegen **im Fork unter `extensions/`**. Ein zusätzliches
Submodule oder ein beweglicher Abruf aus `ShotcutPlugins` würde getrennte
Revisionsstände für zusammengehörige UI-, ABI- und Teständerungen erzeugen.
Der Monorepo-Ansatz erlaubt stattdessen atomare Änderungen und ein gemeinsames
Artefakt. Das alte Repository bleibt historische Referenz; dessen Filter wird
nicht als zweite Bedienlösung in diesen Fork eingebaut.

- `extensions/mlt/factory.c`: gemeinsame MLT-Service-Registrierung.
- `extensions/mlt/speedzoom/`: nativer Videoübergang und reine Zeitlogik.
- `extensions/transitions/`: Zustand und Austausch des Video-Dienstes sowie
  wiederverwendbares Undo-Kommando.
- `extensions/tests/`: Zeit-/Frame-, Graph-, Render- und Anwendungstests.
- `extensions/build/`: lokale SDK-Vorbereitung, gepinnte Paket-/SDK-Eingaben,
  AppImage-Packaging und isolierte Launcher.

`libmltnanotank.so` kann weitere native Dienste registrieren. Die gemeinsame
UI-Hilfsbibliothek wird in das normale Shotcut-Binary gelinkt. Zusätzliche
Erweiterungen erhalten eigene Unterverzeichnisse; sie erzeugen keine weiteren
Shotcut-Binaries. `SHOTCUT_OWN_EXTENSIONS=OFF` erlaubt einen Build ohne eigene
Komponenten. Die Erweiterungen sind derzeit auf Linux geprüft; unter Windows
sind sie standardmäßig aus, bis Build und Packaging dort validiert wurden.

## MLT und UI

Shotcuts bestehende Mix-Region enthält interne A-/B-Tracks sowie unabhängige
Video- und Audio-Transition-Dienste. SpeedZoom ersetzt ausschließlich den
Video-Dienst. Die Benutzeroberfläche bleibt `LumaMixTransition` in den normalen
Übergangseigenschaften. SpeedZoom wird nach den bestehenden Wipes angehängt,
sodass deren historische Ressourcenindizes erhalten bleiben.

P0 gibt vor beziehungsweise nach dem Wechsel den geliehenen A-/B-Frame zurück.
MLT unterstützt diese Auswahl im eigenen Transition-Framework und maskiert nur
den anderen Videostream. SpeedZoom besitzt und schließt diese Frames nicht und
verändert keine Audio-/Bildbuffer. Das wurde mit gerenderten Dateien geprüft.
P1 muss für Zoom eigene Ausgabebuffer und eine verzögerte Bildverarbeitung
hinzufügen; dafür reicht ein Pointer-Test nicht aus.

`switch_point` und `speedzoom_version` liegen direkt am Transition-Dienst.
Die Dauer stammt aus den aktuellen In-/Out-Punkten; es gibt keinen zweiten
Dauer- oder FPS-Parameter. Für mindestens drei Frames ist der Wechselindex
`clamp(round(point * (N - 1)), 1, N - 2)`. Ein Frame zeigt B, zwei Frames A/B.
Die Begrenzung erhält die Endpunkte für die spätere Zoomkurve.

Beim Dienstewechsel werden Consumer und eingebettete Vorschau angehalten.
Der neue Video-Dienst wird vor dem Entfernen des alten erzeugt und verbunden;
der Audio-Dienst bleibt dasselbe Objekt. Undo-Kommandos adressieren die aktuell
vorhandene Region über das Timeline-Modell. Nach Graph-Rekonstruktion liest das
Widget den neuen Producer ein.

Beim Entfernen durch Trimmen stellen wir für eigene Übergänge den gespeicherten
Mix-Tractor wieder her, einschließlich Audio und Parametern. Die bisherige
Upstream-Wiederherstellung erzeugt zunächst normale Dienste und übernimmt nur
Properties gleicher Dienstnamen; dabei ginge ein eigener Dienst verloren.
Außerdem kann `mix_in` bei kurzen linken Clips deren Playlist-Eintrag entfernen.
Der neue Modellpfad stellt stattdessen die Clipgrenzen und die gespeicherte
Mix-Region wieder her und verknüpft die Live-Mix-Referenzen neu.

Ein aus `xml-string` geladener Container muss vor dem Einbetten wieder
`mlt_service=tractor` tragen und die öffentliche `xml`-Markierung verlieren.
Andernfalls serialisiert MLT beim nächsten Speichern nur einen externen
Producer mit dem vermeintlichen Dateinamen `<tractor>`. Der Anwendungstest
prüft deshalb ausdrücklich den Zyklus Entfernen → Undo → Speichern → Öffnen.

## Zwei getrennte Buildumgebungen

**Inkrementelle Kubuntu-Entwicklung:** Host-Qt 6.10.2 und MLT 7.36.1, ergänzt
um ausschließlich lokal entpackte, versionsgleiche Entwicklungspakete. Die
Paketversionen und SHA-256-Werte stehen in `kubuntu-26.04.lock.json`. Private
Qt-Header und Laufzeit müssen exakt zusammenpassen. Kein AppImage-Qt wird in
diesen Build gemischt.

**Portable AppImage:** offizielles Upstream-SDK mit Qt 6.10.3, über OCI-Digest
fixiert. Die ebenfalls per SHA-256 fixierte portable Shotcut-Laufzeit enthält
MLT 7.41.0 und FFmpeg; ihre `versions`-Datei identifiziert:

- MLT `0926a754fcb85b0a1a61a89c56e2a03ff3ea8270`.
- FFmpeg `c867e135494d97b27158d17837d254bbbb8d4f7b`.

Passende MLT-Header werden aus genau diesem Quellstand bezogen; der reguläre
MLT-CMake-Schritt erzeugt den Export-Header. Der aktuelle Fork und unser Modul
werden gegen diese Header/Laufzeit gebaut. Der alte Shotcut-Code der portablen
Basis wird nicht übernommen. Die Basis dient nur als geprüfter Abhängigkeitssatz.

Wir verwenden die offiziellen SDK- und AppDir-Bausteine, ersetzen jedoch nicht
allein ein Host-Qt-Binary in einer fremden Qt-Laufzeit. Die umfangreichen
Upstream-Skripte `scripts/build-shotcut.sh` bleiben für vollständige
Abhängigkeits-Neubauten erhalten. Dieser Entwicklungsstand baut **MLT und FFmpeg
nicht komplett aus Quellen neu**, sondern verwendet deren fixierte offizielle
Binärbasis. Alle enthaltenen Quellstände werden im Buildmanifest dokumentiert.

`appimagetool` und Type-2-Runtime sind ebenfalls per SHA-256 festgelegt. Trotz
`continuous` in deren Download-URL akzeptiert das Skript keine geänderten Bytes;
ein neues Werkzeug erfordert eine bewusste Lock-Aktualisierung. Auch GitHub-
Actions sind auf Commit-IDs gepinnt. Byteidentische Reproduzierbarkeit wurde
nicht nachgewiesen; reproduzierbar festgelegt sind die Eingaben und Versionen.

## Veröffentlichung und nächste Phasen

Actions liefern nur getestete Review-Artefakte. Stabile Releases erfordern einen
expliziten Freigabeschritt und sollen vorhandene Releases nicht ersetzen.
Neue Upstream-Versionen werden in einem Integrationsbranch geprüft, einschließlich
ABI-/SDK-Lock, UI-Verhalten, Projekt-Roundtrips, Audio und Export.

P1: Zoom 1–12, Bildmitte, Maximum und Clipwechsel im selben Frame, deterministische
Kurve, noch kein Blur. P2: radialer Blur, zusätzliche Kurven, Presets und Messungen
für 4K/hohe FPS. Die P0-Bedienoberfläche zeigt keine wirkungslosen Zoom-/Blur-Regler.

## Verbindliche Festlegung vom 24.10.2026

Der Projektauftrag bestätigt ausdrücklich: **Alle zukünftigen Eigenentwicklungen
bleiben im aktiven Repository `NanoTank/Shotcut-NanoTank`, einschließlich
nativer MLT-Erweiterungen.** Der vorherige Entwicklungsstand ist im
privaten Archiv `NanoTank/shotcut` erhalten.
`NanoTank/ShotcutPlugins` ist nur noch historische Übernahmequelle und wird später
archiviert. Neue Implementierungen dort fortzuführen oder den aktiven MLT-Code
in zwei Repositories zu spiegeln, würde dieser Festlegung widersprechen.
Wichtige Entscheidungen und prüfbare Zwischenstände werden regelmäßig hier
beziehungsweise in `STATUS.md` dokumentiert. `SESSION-HANDOFF.md` ist der Einstieg
nach Kontextkomprimierung oder einer neuen Sitzung.

## SpeedZoom P1 (24.10.2026)

P1 fordert über MLT gepacktes RGBA8 an. MLT übernimmt Format-/Farbraumkonversion
und das Zusammenführen von Alpha; der native Resampler arbeitet mit dem definierten
RGBA-Stride `width * 4`. Andere Formate werden niemals als RGBA interpretiert.
Die Transformation liest den Quellbuffer ausschließlich und ersetzt das Bild erst
nach vollständiger Berechnung durch einen eigenen MLT-Poolbuffer. Dimensionen und
Multiplikation werden vor der Allokation auf den int-basierten MLT-Größenbereich
geprüft. Es gibt keinen globalen Bild-/Zeitcache. Der Skalierungswert wird bei
`process()` am Frame eingefroren; die verzögerte Bildanforderung hängt daher weder
von späteren Parameteränderungen noch der Seek-Reihenfolge ab. Frame-Properties
besitzen diese Snapshots auch dann, wenn kein Bild angefordert wird.

Der Wechselindex bleibt die P0-Definition. Für N >= 3 und Peak k gilt lokal:
`t = n/k` bis k, anschließend `t = (N-1-n)/(N-1-k)`;
`scale = 1 + (clamp(zoom, 1, 12)-1) * t²`. Somit liegt das Maximum exakt auf
dem ersten B-Frame; die Endframes haben Faktor 1. Für N <= 2 haben Endpunkte
Vorrang und es gibt keinen Zoom. Die Bewegung beschleunigt zum Schnitt und
verlangsamt sich danach. Der Richtungswechsel im Peak ist bewusst der Schnitt;
es gibt keine Pause oder Plateau. Pixelkoordinaten beziehen sich auf Bildmitte
`((w-1)/2, (h-1)/2)`. Faktoren >= 1 benötigen keine Randauffüllung.
Bilineare Interpolation gewichtet RGB mit Alpha und entpremultipliziert danach;
das verhindert Farbsäume transparenter Quellpixel. Ausgabe bleibt straight RGBA.
Der Dienst verändert keine Audio-Callbacks oder Audio-Transition.

`zoom` wird direkt am Transition-Dienst gespeichert (Default 3); die bestehende
State-/Undo-/XML-Verarbeitung übernimmt ihn vollständig. Ältere P0-Projekte ohne
`zoom` erhalten den P1-Standard 3. Das Panel behält seinen reservierten Platz
unterhalb der Übergangsliste. Videoausgabe-Backends werden nicht verändert.

Grenzen: RGBA8-Verarbeitung, kein zusätzlicher HDR-/10-Bit-Erhalt, CPU-Resampling,
keine Echtzeitgarantie für 4K/60. Ein-/Zwei-Frame-Übergänge können keinen separaten
Zoompeak zwischen unvergrößerten Endpunkten darstellen. Blur/Presets/weitere Kurven
sind ausdrücklich nicht Bestandteil von P1.

## SpeedZoom P2: räumlicher radialer Motion Blur

`motion_blur` ist eine normalisierte Transition-Property (0–1, Standard 0,6).
Die bestehende State-/XML-/Undo-Verarbeitung trägt sie ohne separaten Sonderpfad.
Auch alte Projekte ohne diese Property erhalten den neuen Dienststandard 0,6;
für das bisherige P1-Bild ausdrücklich Motion Blur 0 % setzen. Zoom- und
Wechselpunktdefinitionen bleiben unverändert. Das UI zeigt nur diesen einen
zusätzlichen Parameter unter den vorhandenen Parametern im reservierten Panel.

### P2: Bildauflösung in radiale Warp-Streaks (24.10.2026, aktuelle Definition)

P1-Zoomkurve und Switch-Frame bleiben unverändert. Der verworfene 55/45-Mittelwert
verteilte Lichtdetails auf viele schwache Kopien. Der aktuelle Effekt transportiert
stattdessen tatsächliche Bildspitzen radial, mit abnehmender Helligkeit. Es ist ein
künstlerischer Warp-Stil, keine fotometrisch energieerhaltende Langzeitbelichtung.
Es entstehen keine unabhängig vom Quellbild erzeugten Strahlen und kein A/B-Blend.

`speedzoom_blur()` behält die bereits korrigierte phasenbegrenzte Belichtung:
`amount * min(0.45*fps, 0.25*distanceFromOuterEndpoint)` Frames Halbbreite. Der
vollständige Zeitraum bleibt in [in, peak] bzw. [peak, out]. Die kontinuierliche
unveränderte P1-Kurve bestimmt darin die Bewegungsgröße
`motion = abs(log(lastScale/firstScale))`. Der räumliche Streak-Span ist
`motion * (0.9 + 1.8*amount)`, die Stärke `sqrt(amount)`. Diese künstlerische
Verlängerung bestimmt **keine historischen Zoomzustände**: Sie transportiert
Bilddetails aus dem aktuellen P1-Bild. Es gibt keine 1x-Samples und keine
Extrapolation von Belichtungszeiten. Dauer/FPS und asymmetrische Phasen wirken
über die tatsächliche Kurve; jeder innere Bewegungsframe kann Trails beitragen.

Zuerst wird der vollständige P1-Zoom in einem eigenen MLT-Pool-RGBA8-Puffer
berechnet, mit unveränderter Double-/Premultiplied-Interpolation. Blur 0 bleibt
bytegleich zur eingefrorenen P1-Referenz. Zoom 1, Endpunkte und <=2 Frames bleiben
scharf. Alle Kern-/Streak-Stufen verwenden höchstens acht disjunkte Zeilenslices;
keine eigenen Threads, keine frameübergreifenden Zustände oder Quellbildänderungen.

Der Streakpfad hat drei zusätzliche RGBA8-Puffer mit halber Breite/Höhe:
2x2-Peak-Pooling in Premultiplied-RGBA erhält kleine reale Lichtpunkte; Seed plus
zwei wechselnde Arbeitsflächen. Adaptiv
`clamp(ceil(log2(1+span*max(width,height)/8)),3,10)` rekursive Durchgänge.
Durchgang k transportiert um `span*2^k/(2^passes-1)` logarithmische Radialdistanz,
mit `exp(-(1.6-0.7*amount)*step/span)` Abfall. Maximum statt Summe/Mittelwert
bewahrt deutliche Trails, ohne eine große Vollbild-Samplezahl. Floor-Quantisierung
verhindert einen künstlichen vollhellen Schweif neben dem aktuellen weißen Kern.

A zoomt nach außen: Lookup weiter außen, Schwanz zum Zentrum. B zoomt nach innen:
Lookup weiter innen, Schwanz nach außen. Ungültige äußere Lookups tragen nichts
bei; kein wiederholtes Randpixel und kein schwarzer Ersatz im bestehenden Bild.
Mittelpunkt und Rückprojektion berücksichtigen Halb-Pixel-Lagen, ungerade Größen
sowie Breite/Höhe 1. Bilineare Interpolation nur in gültigen Puffern.

Nach Hochskalierung wird der Seed vom transportierten Signal abgezogen. Dadurch
entstehen keine statischen Pooling-Halos oder Strahlen auf konstanten Flächen.
In der frühen Bewegung ergänzt Premultiplied-Screen das positive Trailsignal
zum aktuellen P1-Kern. Zum Peak hin wird jedoch das **gesamte** Bild radial
transportiert; der aktuelle Kern bleibt dort ausdrücklich nicht als lesbare
Ebene erhalten. Die Transport-Alpha umfasst mindestens alle
transportierten premultiplizierten Farbkanäle; erst am Ende wird entpremultipliziert.
Die Bildauflösung verwendet `dissolve = amount^0.6 * phaseProgress^6`, wobei
phaseProgress für A von 0 auf 1 steigt und für B von 1 auf 0 fällt. Bei 100 %
ist der unverzerrte Kern am Switch vollständig ersetzt; bei 60 % sind bereits
73,6 % der Ausgabe räumlich transportiert. Die erste Hälfte jeder Phase bleibt
überwiegend lesbar, während die schon aktive Streak-Verarbeitung mit der
Zoombewegung wächst. Keine Verzögerung oder Änderung der P1-Zoomkurve.

Der normierte Radius `q=max(abs(dx)/cx,abs(dy)/cy)` liegt auf jedem Bildstrahl
zwischen Zentrum und Bildrand in [0,1]. A verwendet `q/(1+5*span*q)` als
Lookup-Radius und streckt damit Konturen nach außen. B verwendet
`q^(1/(1+6*span))` und zieht sie nach innen. Beide sind stetig, monoton und
bleiben vollständig im Bild. Am Peak komprimiert dies die abgetasteten
Radialbereiche zu langen Streifen aus echten Bilddetails. Eine gemeinsame
1025-Einträge-Tabelle begrenzt die CPU-Kosten (keine Potenz pro Pixel). Danach
bilinearer Lookup im bereits gerichteten premultiplizierten Streak-Bild und
Intensitätsinterpolation innerhalb desselben ausgewählten Clips, **kein A/B-Blend**.
Für Breite/Höhe 1 werden die degenerierten Achsen ohne Division behandelt.

Unsichtbare Quellfarben erzeugen keine Trails; rote transparente Kanten behalten
ihre Farbe ohne dunkle/bläuliche Säume. Der Frame besitzt einen unveränderlichen
kleinen Parameter-Snapshot; sämtliche Zwischenpuffer werden vor Rückgabe freigegeben.
Zusätzlicher Peak-Speicher bei 4K: 3 × 1920 × 1080 × 4 = 23,73 MiB, plus der
P1-Ausgabe 31,64 MiB; MLT-Pool/Decoder/Consumer haben eigenen Speicherbedarf.

Abnahme: unabhängige skalare räumliche RGB-Referenz für tatsächliche Exporte,
native P1-Bytegleichheit, gerichtete Lichtpunkt-Spurlängen, verstecktes RGB/Alpha,
Randpixel, kurze/asymmetrische Übergänge und beliebige Seeks. Das frühe weiße
Markerzentrum wird am hellsten Plateau verfolgt: Lange helle Trails verschieben
absichtlich die Halbhelligkeitskontur. Die Kernposition bleibt in den ersten
25 % P1-treu; der Kern darf zum Peak hin verblassen und sich räumlich auflösen.
Ein separater Test muss den Erhalt einer bloß überlagerten hellen P1-Struktur
am Peak zurückweisen und den räumlichen Transport nachweisen.
Alle 19 frühen Frames bleiben als Bilder/CSV/HTML prüfbar.

`visual.py` erzeugt zusätzlich echte fotografische Vergleiche (Nachtstadt und
Startturm-Lichter, 3 s / 8x / 50 % / 0/60/100 %) inklusive Peak-Frames vor/nach
Schnitt, Videos und Quellenangaben. SHA-256-gepinnte NASA-Fotos werden separat
unter `build/visual-assets` vorbereitet (`prepare-visual.py --download`). Keine
Fotodateien in Git oder AppImage. Quellen, Credits und Hashes in
`tests/visual-media.json`; Bild-/Videodiagnosen in CI. Dichte Konturen können zu
hellen Fächern werden, Halbauflösung kann feine Trails verbreitern. Dunkle Motive
mit wenigen Details erzeugen weniger Spuren; das Zentrum und ein starker
Motiv-/Farbwechsel bleiben sichtbar. Kein Crossfade vor P3.

### Linux-Auftragspriorität ohne Host-Wrapper

Der bisherige `AbstractJob` startete `nice -n 3 <renderer>` mit der bestehenden
Prozessumgebung. In der AppImage erbt das Host-`nice` damit `LD_LIBRARY_PATH`
und lädt eine inkompatible gebündelte libsystemd (`LIBSYSTEMD_254` fehlt).
Unter Linux wird nun `QProcess::setChildProcessModifier` verwendet: ausschließlich
getpriority/setpriority vor exec, Low +3, High -3 (best effort wie bisher), Grenzen
-20..19. Der Renderer wird direkt mit seiner unveränderten Bibliotheksumgebung
geexec't. Kein globales Entfernen von LD_LIBRARY_PATH und keine produktive
Software-/Bibliotheksänderung. Andere Plattformen behalten ihren bisherigen Weg.

Der Qt-Selbsttest erzeugt echte EncodeJobs mit normaler/niedriger Einstellung,
fügt sie JobQueue hinzu und prüft den tatsächlich laufenden Prozess mit getpriority.
Auftragsstatus, realer Exit-Code, Dateierzeugung, dekodierte Frameprüfsummen und
PCM-SHA-256 werden geprüft. Der frische Erfolg-Marker entsteht erst nach beiden
Aufträgen. Damit ersetzt ein bloßer direkter melt-Test den Auftragstest nicht mehr.

## Neuausrichtung: AE-Referenz erst visuell validieren

Die aktuelle Offline-Studie ist in
[ae-warp/README.md](../prototypes/ae-warp/README.md) beschrieben. Sie vergleicht
die bisherige Max-/Screen-/Advektionsarchitektur kritisch mit Transform-Shutter,
getrennten A-/B-Skalierungen, Mirror Tile und optischer Projektion. Die bisherigen
P2-Abschnitte oben dokumentieren den existierenden Legacy-Code, nicht die neue
Zielwirkung. Kein Produktions-/Projektpfad wurde für die Studie geändert.
Erst nach visueller Freigabe durch NanoTank wird ein expliziter versionierter
Stil integriert; fehlende Stil-Property muss die bestehende Semantik erhalten.
Keine neue globale Default-Änderung, keine P3-Überblendung.

## Phase 1C: Quellkapazität und Clipauswahl

`nanotank_scrolltext` trennt die endliche virtuelle Generator-Kapazität
(vier Stunden wie Shotcuts normale Generatoren) von der anfänglichen In-/Out-
Auswahl. Alte kurze XML-Längen werden ohne Änderung der Clipauswahl erweitert;
Parent-`ignore_points=1` erhält absolute Seeks jenseits des initialen Out. Cuts
behalten ihre normalen Grenzen. Keine Vorberechnung der virtuellen Quelle,
keine Wellenformanalyse für den stummen Producer. Scrollbewegung, Schatten und
ursprüngliche Dauerberechnung unverändert. Echter15→120-Sekunden-Kanten-/Undo-/
Reopen-Test und vollständiger Export bestanden; Details:
[SCROLLTEXT-LENGTH-FIX.md](SCROLLTEXT-LENGTH-FIX.md).
