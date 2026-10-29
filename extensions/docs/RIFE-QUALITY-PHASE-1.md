# RIFE Qualitätsphase 1: Zeitabbildung und nachträgliche Clipdauer

Copyright (C) 2026 NanoTank.

Stand 28.10.2026 auf `feature/nanotank-integration`, Basis `5d52304` plus
erhaltener Speicher-/Test-WIP und Optimierungsplan. Keine Commits/Pushes/Merges.

## Ergebnis und tatsächliche Produktänderung

Beide gemeldeten Verhaltensweisen reproduziert und voneinander abgegrenzt.
Der Bilddoppler ist **nicht behoben**: seine Ursache liegt in MLT7.41s
`timeremap`, nicht im RIFE-Modell oder im Rampenplan. Kein numerischer Workaround
in die freigegebene Rampe eingebaut. Automatische Clipanpassung nach beliebigen
Keyframeänderungen wird ebenfalls nicht eingeführt.

Einzige Produktänderung ist ein dauerhaft sichtbarer Hinweis im RIFE-Dialog:
Die einmalige Dauerplanung gilt beim Berechnen. Spätere Keyframeänderungen können
Quellinhalt abschneiden oder einen Endhalt erzeugen; für eine erneut geplante
Länge zum Originalausschnitt zurückkehren und Brems-/Beschleunigungsphase dort
neu einstellen. Unveränderte Interpolation wird aus dem Cache wiederverwendet.
Kein zusätzlicher Timelineeingriff und keine Änderung an Renderer, Worker,
Rampenplan, Audio, Cacheformat oder Projektformat. SpeedZoom und ScrollText
unverändert. Keine neue AppImage oder manuelle Sicht-/Hörabnahme.

## 1. Doppelbilder: genaue Ursache

Erhaltene Originalreferenz:
`test-work/rife/gui-qcm31skj/ramp-pitch0.mlt`, 25fps, vier Quellsekunden,
8×-RIFE/200fps, Bremsphase20, Beschleunigung25, Ausgabe643 Frames.
Neu exportiert mit unveränderter Quelle/Kurve, kleiner Diagnoseauflösung160×90.
Unabhängige native200-fps-Seeks auf Quellframes203/204/205/206 liefern vier
verschiedene Bildhashes. Die Ausgabefolge133–137 entspricht dagegen
**203,204,204,205,206**. Der Test verändert weder Referenzprojekt noch Medien.

Zusätzlich direkt gegen das installierte MLT-Modul geprüft:
`rife_time_probe.c` verwendet einen Producer, dessen Bildpixel die eindeutige
Quellframenummer enthalten. Er liest `timeremap`-Quellzeit und tatsächliche
Bildauswahl aus demselben Ausgabeframe. Damit ist die Ursache unabhängig von
ProRes, Decoder, Motivbewegung und RIFE reproduzierbar.

MLTs `integrate_source_time()` summiert `speed / link_fps` in double.
Im Plateau sind dies0,005 Sekunden pro Ausgabeperiode. `link_get_frame()` und
`link_get_image_nearest()` wählen anschließend `floor(source_time * source_fps)`.

| Ausgabeframe (nullbasiert) | berechnete Quellposition | gewählter Quellframe |
|---|---|---|
|134|204,0|204|
|135|204,99999999999997|204|
|136|205,99999999999997|205|

Die ideale Plateaufolge steigt jeweils um genau ein dichtes Quellbild.
Das Überqueren der Ganzzahlgrenze durch Gleitkommafehler verursacht den Doppler.
In weiteren Plateauframes kann die Auswahl um ein dichtes Quellbild zurückliegen;
das bedeutet nicht, dass jedes solche Bild ein Doppler ist.
Vorwärts-, Rückwärts- und alternierende Seekreihenfolge reproduzieren den
kanonischen Doppler. Der Fehler liegt mitten im Plateau; bei den Rampengrenzen
18/19/20 und617/618/619 ist in diesem Fall kein eigener Kurvenbruch nachgewiesen.

Die 78 begrenzten Diagnoseszenarien umfassen:

- Quellraten25/30/50/60 sowie30000/1001 und60000/1001, jeweils als bereits
  interpolierte dichte8×-Quelle; Projektraten25/30/50/60.
- Phasen2/2,20/25 und eine projektbildratenabhängige längere/kürzere Kombination.
- Zusätzlich Faktoren2/4/16 und die genannten Seekreihenfolgen.
- Statisches Bild: alle643 Ausgabeframes bleiben erhalten,642 identische
  Nachbarpaare sind ausdrücklich zulässig.
- Analytische sinusförmige Kurve/Decimal-Akkumulation gegen native MLT-Zeiten,
  tatsächlich ausgewählte Bildnummern, Phasenränder und vollständige Quellabdeckung.

Diese Matrix prüft **MLT-Zeitabbildung**, nicht78 neue GPU-Interpolationen oder
subjektive Artefaktfreiheit. Bei dichter Quellrate unter der erforderlichen
Projekt-Abtastrate sind wiederholte Auswahlpositionen auch mathematisch korrekt.
Der Bericht trennt Wiederholungszahlen von Rundungsabweichungen nahe Ganzzahlen.

### Warum kein lokaler Rendererfix

Ein höherer Plateauspeed, Zeitoffset oder veränderte Rampenwerte wären numerische
Umgehungen: Sie ändern die freigegebene Zeitabbildung und lösen allgemeine
Seek-/Rundungsfälle nicht verlässlich. `image_mode=blend` würde die Bildqualität
ändern und verwendet ebenfalls die native Frameauswahl. Keine dieser Varianten
ist ein akzeptierter Fix. Identische Bilder werden an keiner Stelle entfernt.

Die saubere nächste Arbeit wäre ein separat abgegrenzter MLT-Fix für stabile
Integration und begründete Behandlung von Werten an Ganzzahlgrenzen. Er betrifft
Framebeschaffung, Bildauswahl und gegebenenfalls Audio; eine alleinige Änderung
von `floor()` in nur einem Callback wäre unvollständig. Die unveränderte gepinnte
Laufzeit wird hier weder überschrieben noch durch eine private timeremap-Kopie
ersetzt. Das entspricht der MLT-Freigabegrenze im Optimierungsplan.

## 2. Clipdauer nach Keyframeänderungen

`planRamp()` berechnet beim Start die minimale ganzzahlige Ausgabelänge für
die vier erzeugten Schlüssel. `RifeDialog::finish()` prüft freie Spurfläche
erneut und ersetzt den Clip durch genau einen `Timeline::OverwriteCommand`.
Chain-/Linklänge und Cut-Out werden dabei ausdrücklich gesetzt.

Der spätere normale Speed-Editor setzt dagegen über `QmlFilter::set()` nur die
animierte `speed_map`. MLT invalidiert seine Zeitintegration, verändert aber
weder Linklänge noch Playlist-Cut. `QmlFilter::duration()` ist Out−In+1 und
keine Integration der Speedkurve. Die Diagnose senkt einen Keyframewert:
Quellabdeckung wird kleiner, die Länge bleibt in allen78 Fällen unverändert.
Der echte Qt-Test bestätigt die Änderung am normalen Editoradapter bei
unveränderter Cliplänge und unverändertem Clip auf der anderen Spur; danach
wird die Originalkurve exakt wiederhergestellt und die bestehenden Undo-/
Exportprüfungen fortgesetzt. Dieser Diagnoseschritt selbst startet keine neue
Undoaufzeichnung; daraus wird kein neuer Keyframe-Undo-Nachweis abgeleitet.

Eine automatische Neuberechnung ist grundsätzlich entwickelbar, aber nicht
sicher als kleiner Callback an beliebige Keyframeänderungen anzuhängen:

- Speed Forward erlaubt0×. Bei abschließendem Stillstand muss das Quellende
  nicht in endlicher Zeit erreichbar sein.
- Endschlüssel und einfache Animation hängen an der aktuellen Cliplänge;
  eine Größenänderung kann die zu integrierende Kurve selbst verändern.
- Manuelle Trims können beabsichtigt sein. „Vollständiger Originalbereich“
  und „derzeitiger Timeline-Cut“ sind dann unterschiedliche Ziele.
- Eine Verlängerung kann auf belegte Clips/Übergänge treffen. Ein Filterparameter-
  Undo ist kein atomarer Befehl für Filter, Playlistlänge und Kollisionsprüfung.

Deshalb keine automatische Verschiebung, Überschreibung oder Verkürzung.
Bestehende Bedienlösung: Originalausschnitt erhalten; zur ursprünglichen
RIFE-Erzeugung zurückgehen (Undo oder gespeicherte Projektkopie), Phasen im
RIFE-Dialog einstellen und erneut berechnen. Nicht bloß die interpolierte Datei
erneut interpolieren. Platzprüfung/Undo bleiben erhalten; Cache spart die
unveränderte Interpolation.

Geeignete spätere Komfortlösung wäre ein **expliziter** Befehl „Rampendauer neu
planen“ mit angezeigter alter/neuer Dauer, eindeutigem Quellbereich, Validierung
der aktuellen Kurve, Ablehnung bei Platzkonflikt und einem gemeinsamen Undo-
Schritt. Kein Ripple und kein stilles Umsetzen anderer Clips. Das ist ein
Vorschlag, keine bereits implementierte oder freigegebene Funktion.

## Tatsächlich ausgeführte Prüfungen

- Isolierter SDK-Build erfolgreich; Log `build/rife-quality-phase1-build.log`.
  Neue Builddateien wieder dem Projektbenutzer zugeordnet.
- Native Suite im gepinnten SDK: **11/11**,3,82s.
- `python3 extensions/tests/rife_timing_diagnosis.py`: **78 Diagnoseszenarien
  bestanden**, einschließlich frisch gerendertem Originalfall. „Bestanden“
  bezeichnet den Nachweis des weiterhin vorhandenen Fehlers, keinen Bugfix.
  Bericht `test-work/reports/09e16dd311c64a12ac0f90c38e751b12/timing-diagnosis.json`.
- `python3 extensions/tests/rife_quality_regression.py`: echte Qt-Anwendung
  aus aktuellem Build, neuer synthetischer96×64/25-fps-Quellclip mit PCM-Ton;
  echter8×-Worker100→800 Frames/200fps/4s. Beide vollständigen Rampenexporte
  mit643 Frames/25,72s, Pitch an/aus; Videos identisch, Audios verschieden,
  je1234560 Samples/Kanal bei48kHz, maximale Audio-PTS-Abweichung0s.
  Bestehender verlustfreier FFV1-Progressive-Helfer unverändert genutzt.
  13 native Bildreferenzen, letzter Quellframe, Quellabdeckung, sichtbarer
  Hinweis, Keyframeänderung ohne Resize, Projekt speichern, Undo/Redo,
  Cachewiederverwendung, fehlende Binary, Spur-/Platz-/Auswahländerung,
  Prozessabbruch, temporäre Ablage und verspäteter Abbruch geprüft.
  GUI-/Exportbericht `test-work/reports/1987ee0643134c159fefef764751f7b5/`;
  Wrapperbericht `test-work/reports/7b41767107514ac6a11a835becf5df76/`.
- Das gespeicherte alte GUI-Projekt wurde durch den neuen Diagnoseexport
  tatsächlich geladen. Kein gesonderter neuer UI-Reopen-Test des neu gespeicherten
  Projekts; keine manuelle Sicht-/Hörabnahme oder neue subjektive Qualitätszusage.
- `git diff --check` erfolgreich. Keine Referenzanforderungen abgeschwächt.

Vorläufe transparent: erster C-Probe-Build benötigte GNU-C11 für MLTs locale_t;
ein erster Qt-Wrapper zeigte wegen eines symlinkaufgelösten Launchers auf die
unveränderte Seed-Binary und wurde abgebrochen. Privaten Launcher kopiert,
anschließend vollständiger Lauf erfolgreich. Ein früher Diagnosebericht war
für das zentrale Einzeldateilimit zu groß; Bericht auf begrenzte Fehlerbeispiele
mit Gesamtzählern verkleinert und vollständig erneut ausgeführt. Diese Vorläufe
sind keine Produktfehler oder Erfolgsaussagen über die späteren Prüfungen.

Alle neuen Testtreiber verwenden Workspace und rufen bei Erfolg success() auf.
Erfolgreiche temporäre Medien/Bündel entfernt, kleine Berichte erhalten;
alte manuelle Referenzen, Benutzerergebnisse und produktive Installation unberührt.
Die GUI-Testquelle endet bei9s: dort ist die dokumentierte Endframeauffüllung
ohne rechtes Kontextbild zulässig und vom Plateau-Rundungsdoppler zu unterscheiden.

## Auswirkungen auf bestehende Projekte

Keine Migration, keine Parameter-/Kurvenänderung, keine neue RIFE-Berechnung
für alte Ergebnisse erforderlich. Bisherige Render-Ergebnisse bleiben durch
diese reine UI-Ergänzung unverändert; der bekannte Doppler bleibt ebenfalls.
Automatische Daueranpassung bei späteren Keyframeänderungen bleibt offen.
Keine Auswirkungen auf SpeedZoom oder ScrollText.
