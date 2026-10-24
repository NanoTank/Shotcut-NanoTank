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
bleiben dauerhaft in `NanoTank/shotcut`, einschließlich nativer MLT-Erweiterungen.**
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

### Korrigierte P2-Bewegungsdefinition (24.10.2026)

Die P1-Zoomkurve und der Switch-Frame bleiben unverändert. Der zuvor aus der
Geschwindigkeit berechnete unabhängige logarithmische Span wird nicht mehr zur
Positionierung von Samples verwendet: Er überschritt früh die tatsächlich
zurückgelegte Bewegung und klemmte viele Samples auf 1x. Das überdeckte die
aktuelle Vergrößerung. Die alte Fassung scheitert am neuen Marker-Regressionsfall.

`speedzoom_blur()` gibt jetzt eine simulierte Belichtungs-Halbbreite in Frames
zurück: `amount * min(0.45*fps, 0.25*distanceFromOuterEndpoint)`. Sie ist an jedem
inneren Bewegungsframe positiv, ohne künstliches Einsetzfenster. Die Zeitgrenze
ist in Sekunden; die zusätzliche Fortschrittsgrenze verhindert einen gegenüber
der bereits verfügbaren Bewegung zu großen Shutter. Anfang/Ende, Z=1, <=2 Frames
und Amount=0 bleiben ohne Blur.

Der Belichtungszeitraum liegt vollständig in [in, peak] für A bzw. [peak, out]
für B. Er wird am Wechsel als Ganzes in die gültige Phase verschoben und nie über
sie hinaus extrapoliert. So bleiben auch direkt am Schnitt kräftige Spuren:
A verwendet nahe dem Peak die gültige Vergangenheit, B die gültige simulierte
Zukunft seiner Zoom-out-Phase. Im Phaseninneren liegt die Belichtung um den
aktuellen Frame. Chronologische Sample-Zooms steigen für A und fallen für B.
Es werden keine historischen Videoframes abgerufen, sondern das ausgewählte
aktuelle Quellbild räumlich entlang dieser Bewegung integriert. Kein A/B-Blend.

`speedzoom_sample_scale()` ist ausschließlich die kontinuierliche Auswertung der
unveränderten P1-Formel für gebrochene Samplezeiten. Bei ganzzahligen Zeiten wird
Gleichheit mit P1 getestet. Samplekoordinaten sind `1/sampleScale` und benötigen
kein Clamping auf 1x. An inneren Frames wird der äußere 1x-Endpunkt nie erreicht.

55 % Gewicht liegen fest auf dem aktuellen P1-Zoomzustand, 45 % werden gleichmäßig
über die simulierte Belichtung verteilt. Damit kann die Summe kleinerer Zooms
den aktuellen Bildkern nicht dominieren. Im frühen zentrierten Abschnitt ist
die gewichtete mittlere Vergrößerung wegen der konvexen Kurve mindestens P1.
Die adaptive Zahl (inklusive aktuellem Kernsample) ist
`clamp(ceil(4+24*abs(log(lastSampleScale/firstSampleScale))),4,24)`.
Der Logarithmus dient nur der Abtastdichte, nicht einer erfundenen Zoomposition.

Wie P1: ein MLT-Pool-Ausgabebuffer, straight RGBA8, unveränderliche Quellpixel.
Blur 0 benutzt exakt den ursprünglichen Double-Resampler. Der Blurpfad integriert
Premultiplied-RGB/Alpha mit den Shutter-Gewichten und normalisiert einmal. Opake
Quellen nutzen den schnellen Pfad. Der Frame besitzt einen begrenzten Snapshot
mit Samplekoordinaten und Gewichten; spätere Parameteränderungen beeinflussen
ihn nicht. Bis zu acht disjunkte MLT-Zeilenaufträge, keine eigenen Threads oder
Vollbild-Zwischenpuffer. Die Mitte und große Farbflächen können den Inhaltswechsel
weiterhin sichtbar lassen; Crossfade bleibt P3 vorbehalten.

Der visuelle Test verwendet ein statisches Detail-/Ringraster mit weißem Marker
für 3 s / 8x / 50 %. Alle 19 Frames des ersten Viertels werden bei 0/60/100 %
verlustlos gespeichert. Der weiße Halbhelligkeitskern muss sich monoton bewegen
und innerhalb von zwei Pixeln zur P1-Position bleiben. Bilder, CSV und HTML-Bericht
werden in CI als Diagnoseartefakt gesichert. Das ist eine gezielte geometrische
Regressionsprüfung plus visuell inspizierte Bildfolge, keine automatische
ästhetische Abnahme beliebiger Inhalte.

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
