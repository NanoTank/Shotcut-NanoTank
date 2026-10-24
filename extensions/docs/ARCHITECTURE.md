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

Die ursprüngliche ±20-%-Fensterdefinition ist nach manueller Abnahme aufgehoben.
Der Blur folgt der gesamten Zoombewegung. Für Peak k, FPS f und Z=Zoom gelten
`TA=k/f`, `TB=(N-1-k)/f`. Innerhalb der aktiven Phase ist t der P1-Phasenfortschritt
(0 am äußeren Endpunkt, 1 am Wechsel). Die tatsächliche absolute Ableitung des
quadratischen Zooms ist `v=t*2*(Z-1)/Tphase`. Bei asymmetrischen Phasen wären die
beiden einseitigen Peak-Geschwindigkeiten verschieden. Um einen sichtbaren
Stärkesprung am Schnitt zu vermeiden, wird kontinuierlich zum schnelleren Peak
angeglichen: `vEffective=t*((1-t)*2*(Z-1)/Tphase+t*2*(Z-1)/min(TA,TB))`.
Die Stärke ist auf beiden Seiten monoton und am Schnitt identisch maximal.
Dauer und FPS gehen tatsächlich in Sekunden ein; doppelte Dauer reduziert den
Blur. Z=1, äußere Endframes, <=2 Frames oder Amount=0 ergeben exakt keinen Blur.

Der räumliche Shutter-Span in logarithmischen Zoom-Einheiten ist
`span=amount*2.5*vEffective/(vEffective+4)` (Amount 0–1). Das ist eine bewusst
kräftige räumliche Näherung, keine physikalisch exakte Kamera-Belichtungszeit.
Beim Referenzfall 75 Frames/25 FPS/Z=8/50 % liegt der maximale Span ungefähr
bei 1,76 (100 %) bzw. 1,05 (60 %). Der Faktor 2,5 ist die feste Gestaltungsgrenze,
4 Zoom-Einheiten/s die weiche Geschwindigkeitskalibrierung; keine neue UI-Kurve.

Für Sample j=0..S-1 gilt `reciprocal=min(1,exp(+/-span*j/(S-1))/scale)`.
Plus für A stellt frühere, kleinere Zooms dar (Bewegung nach außen, innere Spur);
minus für B stellt größere Zooms dar (Bewegung nach innen, äußere Spur). Samples
bleiben vollständig im Quellbild. Logarithmischer Bereich statt des früheren
linearen Faktors 0,35 erzeugt wesentlich längere Spuren. S ist adaptiv auf
`clamp(ceil(4+8*span),4,24)` begrenzt. Die Abtastung ist zeitlich deterministisch;
keine Zufallsjitter oder Bildhistorie, kein Crossfade. Sehr lange Spuren können
bei harten Kontrasten weiterhin diskrete Sample-Echos zeigen.

Wie P1: ein eigener MLT-Pool-Ausgabebuffer, gepacktes straight RGBA8. Blur 0
verwendet unverändert den eingefrorenen P1-Resampler und wird bytegenau getestet.
Im Blurpfad werden RGB mit Alpha multipliziert akkumuliert und abschließend
einmal entpremultipliziert; opake Quellen verwenden den geprüften schnellen Weg.
Bis zu acht MLT-Zeilenaufträge teilen nur unveränderliche Eingabe. Der Frame
besitzt Snapshots von Zoom, Span und Richtung, auch bei späteren Parameteränderungen.
Keine eigenen Threads oder Vollbild-Zwischenpuffer. Die Mitte und homogene
Farbflächen können einen harten Inhaltswechsel nicht vollständig kaschieren.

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
