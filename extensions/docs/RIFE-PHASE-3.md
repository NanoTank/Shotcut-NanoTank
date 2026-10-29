# NanoTank RIFE Phase 3 – automatische vollständige SpeedRamp

Copyright (C) 2026 NanoTank.

## Erfolgreiche Benutzerabnahme (26.10.2026)

NanoTank hat die aktuelle Phase 3 einschließlich Framerate-Bugfix mit echtem
Videomaterial manuell getestet und für den getesteten Workflow freigegeben:

- RIFE-Interpolation funktioniert.
- Abbremsen und Beschleunigen funktionieren sauber.
- Tonhöhenkorrektur funktioniert.
- Automatische SpeedRamp und Clipverlängerung funktionieren.

Aktueller Stand und bekannte Einschränkungen:
[Framerate-Bugfix und Testbelege](RIFE-FRAMERATE-FIX.md).
Implementierung einschließlich abgeschlossener zentraler Cleanup-Verwaltung bereits
in Commit `086b662`; keine erneute Implementierung oder umfangreiche Testmatrix.
Die Benutzerabnahme gilt für den getesteten Workflow. Sie ersetzt keine Prüfung
weiterer Workflows und hebt die dokumentierten Einschränkungen nicht auf.
Die folgenden Prüfstandangaben beschreiben den ursprünglichen Phase-3-Stand.

## Bedienung im isolierten Prüfstand

Start aus dem Repository:

```bash
bash build/rife-phase3-review/open-review.sh
```

Der Launcher verwendet ausschließlich das separate Phase-3-Bundle und eigene
Anwendungsdaten. Die produktive Installation und gespeicherte Benutzerprojekte
werden nicht verändert. `input.mlt` ist eine eigens angelegte Test-Timeline:
Quellbereich 5–9 Sekunden aus `~/Videos/Test.mp4`, 25-fps-Projekt. Der Folgeclip
liegt auf V2 und ist für die Sicht-/Hörprüfung ausgeblendet und stummgeschaltet.

1. Den viersekündigen Clip auf V1 auswählen.
2. **Werkzeuge → NanoTank RIFE Interpolator** öffnen.
3. Zeitlupe **8×**, Bremsphase **20 Ausgabe-Frames**, Beschleunigungsphase
   **25 Ausgabe-Frames** einstellen; Tonhöhenkorrektur nach Wunsch.
4. Ein dauerhaftes Ergebnisverzeichnis wählen. Zum Wiederverwenden des vorhandenen
   Phase-2-Ergebnisses kann `build/rife-gui-0ohlf5ui/results` verwendet werden.
   Eigene bewusst gespeicherte Ergebnisse gehören nicht unter `test-work/`.
5. **Berechnen** drücken. Nach Abschluss steht auf V1 ein einzelner Clip mit
   **643 Frames / 25,72 Sekunden**. Andere Clips werden nicht verschoben.
6. Den Clip auswählen und im Filterfenster **Speed: Forward Only** öffnen.
   Die vier Keyframes sind im vorhandenen Keyframe-Editor weiter bearbeitbar.
   Das öffnet oder startet RIFE nicht erneut.
7. Undo stellt Quell-In 125 / Out 224 und 100 Frames wieder her. Redo stellt die
   vollständige Rampe samt Tonhöhenoption wieder her. Für einen neuen Versuch mit
   den NanoTank-Parametern Undo verwenden und den Dialog neu öffnen; die unveränderte
   Interpolation wird aus dem Cache wiederverwendet.

Die automatische Längenberechnung erfolgt beim Drücken von **Berechnen**.
Spätere manuelle Keyframeänderungen im Shotcut-Filter verlängern den Clip nicht
automatisch erneut; dabei gelten Shotcuts normale Bearbeitungsregeln.

Bei eigenem Material erst den gewünschten Ausschnitt schneiden und genau diesen
Clip auswählen. Platz auf derselben Spur muss frei sein; folgende Clips selbst
verschieben. Lücken dürfen verbraucht werden. Ein überlappender belegter Bereich
oder eine gesperrte Spur wird vor dem Start und nochmals vor dem Ersetzen abgewiesen.
Ein bereits zeitveränderter Clip wird nicht erneut interpoliert.

## Kleinster Eingriff in die vorhandene Architektur

`extensions/rife/rifedialog.*` nutzt weiterhin den asynchronen QProcess-Adapter und
die eingebettete kanonische Phase-1-CLI. Faktor und Quell-In/Dauer bestimmen weiterhin
das RIFE-Ergebnis. Brems-/Beschleunigungsframes und Tonhöhenkorrektur sind **keine**
Cacheparameter. Originalaudio wird in der Zwischen-MOV unverändert kopiert; erst
MLTs Zeitfilter verarbeitet es zusammen mit dem Bild.

`rampplan.h` erzeugt lediglich vier `speed_map`-Keyframes und die notwendige
Clipdauer. Es rendert keine Bilder oder Audiosamples. Beide Phasen verwenden die
native MLT-Interpolation `sinusoidal_in_out` (`c=`), ohne Überschwingen. Die beiden
Phasenlängen sind unabhängig und zählen jeweils beide Endpunkte mit; mindestens
zwei Ausgabe-Frames pro Phase. Dazwischen steht die Geschwindigkeit auf 1/Faktor.
Kurvencharakteristiken können später im Planer ergänzt werden, ohne RIFE zu ändern.
Zu lange Phasen, die bereits mehr Quellzeit verbrauchen als der Ausschnitt enthält,
werden erklärt abgewiesen.

Der Planer wertet die Rampen mit MLT selbst aus und ergänzt die kleinste ganze Zahl
an langsamen Plateauframes, deren aufsummierte Quellzeit den gesamten Ausschnitt
abdeckt. Die letzte Ausgabeperiode darf wegen der Framerundung geringfügig über
Quellende reichen. Im Abnahmebeispiel:

- Keyframes: `0c=1;19=0.125;618c=0.125;642=1`.
- 598 zusätzliche Plateauframes zwischen den Phasen; insgesamt 643 Frames.
- Quellposition des letzten Ausgabebilds: 3,9625 s; Ende seiner Zeitperiode:
  4,0025 s. Das letzte Originalbild gehört zum Bereich, kein künstlicher langer Endhalt.
- RIFE bleibt ein gleichmäßiger 8×-Durchlauf über die vollen vier Quellsekunden:
  100 → 800 Frames, 25 → 200 fps, vier Sekunden Video.

Das Ergebnis wird als normale MLT-Chain mit nativem `timeremap`-Link und
`shotcut:filter=speedForward` eingerichtet. Links folgen Shotcuts Clipbereich;
der vorhandene QmlFilter-Editor erhält die gesamte verlängerte Dauer. Ein normales
`Timeline::OverwriteCommand` ersetzt den Bereich als **einen Undo-Schritt**.
Keine Änderungen an Timeline-/Filter-Grundklassen und keine neue Zeitrender-Engine.
Vor dem Commit werden Projekt und Projektframerate, ursprüngliche Spur,
Quellkennung, Position, Schnittpunkte und relevante Bearbeitungseigenschaften
nochmals geprüft. Asynchron nachgeladene Decoder-Metadaten gehören nicht zu diesem
Vergleich. Quellkennungen überleben Undo, Schnittobjekt-Kennungen hingegen nicht;
die Spurbindung verhindert Verwechslungen zwischen mehreren Schnitten derselben Datei.

Aktuelle bewusst sichere Begrenzung: Clips mit bereits vorhandenen Benutzerfiltern
oder Benutzerlinks werden abgewiesen. Ihre bestehenden Keyframes ließen sich nicht
ohne zusätzliche Semantik auf die verlängerte Dauer übertragen. Filter nach der
Interpolation/Rampenerzeugung hinzufügen. Vorhandene Projekte werden nicht migriert.
Bei Fehler/Abbruch oder veränderter Auswahl bleibt die Timeline unangetastet;
eine bereits fertig veröffentlichte RIFE-Datei bleibt als Benutzerergebnis erhalten.
Undo löscht ebenfalls keine persistenten Ergebnisse.

## Prüfung und bekannte Grenzen

Der automatisierte Treiber ist `extensions/tests/rife_gui.py`, der Test läuft
innerhalb der tatsächlichen Qt-Anwendung (`rife_selftest.cpp`).
`rife_ramp_oracle.py` vergleicht Stichproben der exportierten Rampe mit separaten
nativen 200-fps-MLT-Seeks. Die Prüfkurve wird unabhängig analytisch ausgewertet;
zum Export wird ausschließlich die tatsächlich erzeugte GUI-Chain verwendet.

```bash
python3 extensions/tests/rife_gui.py --source "$HOME/Videos/Test.mp4" \
  --bundle build/rife-phase3-review/bundle --keep-for-review
```

Ohne `--keep-for-review` entfernt die zentrale Testverwaltung erfolgreiche
Arbeitsdaten. Mit dieser Option bleiben die zwei Rampenexporte und das Testprojekt
bis zur manuellen Sicht-/Hörabnahme geschützt. `--cache-from <Verzeichnis>` kann
vorhandene unveränderliche Cache-Ergebnisse über private Hardlinks im eigenen
Testbereich bereitstellen; Originaldateien werden weder verändert noch entfernt.
Kleine Berichte bleiben unter `test-work/reports/<Lauf-ID>/` erhalten.

Die progressive FFV1-Nachbehandlung der Testexporte bleibt erforderlich: Der
gepinnten MLT-Version fehlt im timeremap-Ausgabeframe die progressive Property.
`setfield=prog`/explizite Field Order beheben ausschließlich die Kennzeichnung;
alle decodierten Bildhashes und Audio-Pakethashes werden vor/nachher verglichen.
Das ist keine Änderung an MLT oder an der produktiven Installation. Direkte GUI-
FFV1-Exporte ohne diesen Helfer haben weiterhin die bekannte Metadatenbegrenzung.

Das bekannte einzelne doppelte Bild durch MLT-Gleitkomma-/Frameabrundung wird
weiter dokumentiert. Es wird kein zusätzlicher Korrekturalgorithmus eingeführt.
Die genaue Zahl identischer Nachbarbilder für die neue Kurve steht im jeweiligen
`frame-oracle.json`; sie muss von einem alten Kurvenverlauf nicht identisch übernommen werden.
Eine technische Prüfung ersetzt nicht die manuelle Bewertung von RIFE-Artefakten,
Bewegungseindruck, Audioqualität und Tonhöhenkorrektur.

Die konkrete abschließende Testbilanz und die Dateipfade sind unten festgehalten. Frühere Phase-2-Anleitungen beschreiben den damaligen Playlist-Import;
Phase 3 ersetzt ausdrücklich den ausgewählten Timeline-Clip.

## Abschließende Testbilanz – tatsächlich ausgeführt

Isolierter Fork-Build **Shotcut 26.10.25**, mit dem SDK-/MLT-Runtime des bisherigen
26.9.27-Prüfstands (MLT7.41, Qt6.10.3). Der Launcher wurde mit `--version` geprüft.
Es wird kein Test der unveränderten produktiven Installation behauptet.

| Datei/Verarbeitung | Video | Audio |
|---|---|---|
| RIFE-Zwischen-MOV | 800 Frames, 200fps, 4,000s; ProRes HQ, 1440×1080 | AAC kopiert, 4,003s; Paketpayloads identisch zum Quellausschnitt |
| Rampe ohne Tonhöhenkorrektur | 643 Frames, 25fps, 25,720s; FFV1, 1920×1080 Projektformat | 1234560 Samples, 48kHz, 25,720s |
| Rampe mit Tonhöhenkorrektur | identische decodierte Videobilder | dieselbe Dauer/Samplezahl, andere Audiosamples |

Alle Video-PTS liegen auf dem 25-fps-Raster. Beide FFV1-Dateien:
`field_order=progressive`, **0/643 interlaced**, **0/643 top-field-first**.
Audio beginnt bei0 und hat in beiden Modi lückenlose Zeitstempel ohne gemessene
Abweichung zum Samplezähler (`audio-pts.json`). Die progressive Neukennzeichnung
hat weder decodierte Bilder noch Audio-Pakete verändert. Die Tonhöhenqualität
wurde nicht durch Hören abgenommen.

14 unabhängige native200-fps-Seeks stimmen mit der exportierten Rampe überein,
einschließlich Ausgabe0 → Quellframe0 und Ausgabe642 → Quellframe792
(letzter Originalframe99). Mehrere gemessene Treffer sind echte Zwischenbilder,
z.B. Ausgabe150 → Quellframe219. Genau ein identisches Nachbarbildpaar bei den
**nullbasierten Ausgabeindizes134/135**; dokumentiert, nicht korrigiert.

Tatsächlich ausgeführte Abläufe/Belege:

- Neuer realer 8×-RIFE-Durchlauf **ohne vorbereiteten Cache**, anschließend beide
  vollständigen Exporte/Bildreferenzen und automatisches Cleanup:
  `test-work/reports/49731e9ec6b849a7bcb25eee6857bd73/`.
  Zwischen-MOV byteidentisch zum vorhandenen geprüften Cache
  (SHA256 `14e7737407d5a70acafc5eac58d73d1ca0fe87a6f3f1a4f9147de70fa2c86d44`).
- Vollständiger GUI-/Exporttest mit regulär geöffnetem Projekt, aktivem
  Projektplayer, Cache, Undo/Redo beider Pitchvarianten, Sperre, Platzkonflikt,
  fehlendem RIFE-Programm, echter Schnittänderung während des Jobs und realem
  Prozessabbruch: `test-work/reports/6ff6d48c471c42ffb9e394a92ff4adbb/`.
  Frames und Zeitcodes als Keyframepositionen werden vom Bildprüfer verstanden.
- Nach der abschließenden Absicherung gegen verspätete Abbrüche erneuter GUI-Test:
  `test-work/reports/413883b1276f422a9ec1c55f460b6a17/`.
  Zusätzlich deterministisch injizierter Abbruch vor Behandlung eines bereits
  erfolgreichen Worker-Endes (Exit0): **kein Timeline-Commit**. In diesem letzten
  GUI-Lauf wurden die Exporte nicht erneut gerendert. Profil, Dauer, Ressource und
  sämtliche Linkparameter seiner erzeugten Chains wurden mit den vollständig
  auditierten Export-Chains verglichen: identisch (`final-build-consistency.json`).
- Bestehende native Regressionen: **8/8 bestanden**,
  `build/rife-phase3-ctest.log`. Build und `git diff --check` erfolgreich.

### Dateien zur manuellen Sicht-/Hörprüfung

Primärer geschützter Prüflauf: `test-work/rife/gui-qcm31skj/`.

- `ramp-pitch0.mkv` – ohne Tonhöhenkorrektur.
- `ramp-pitch1.mkv` – mit Tonhöhenkorrektur.
- `project.mlt` – tatsächlich gespeichertes GUI-Ergebnis, vollständig editierbar.
- `ramp-pitch0.mlt`, `ramp-pitch1.mlt` – tatsächlich erzeugte Einzelclip-Chains.
- `gui-passed.json`, `frame-oracle.json`, `audio-pts.json` und beide
  `*.progressive.json` – technische Nachweise.

`build/rife-phase3-review/open-review.sh` öffnet standardmäßig den Originalausschnitt
zur eigenen Prüfung des **Berechnen**-Vorgangs. Das fertige editierbare Ergebnis
lässt sich ohne Neuberechnung so öffnen:

```bash
bash build/rife-phase3-review/open-review.sh build/rife-phase3-review/review.mlt
```

Die Ergebnis-Projektkopie verweist auf den bereits geprüften persistenten Cache
außerhalb `test-work/`; alle Mediaverweise beider manuellen Projekte wurden geprüft.
Im Originalausschnitt-Dialog ist dieses Cacheverzeichnis bereits eingestellt.
Eigene Projekte unter eigenem Namen speichern; die gelieferten Projektdateien sind
Testkopien. Im Filterfenster/Keyframe-Editor Kurvenverlauf prüfen, dann mit/ohne
Tonhöhenkorrektur vollständig abspielen. Besonders Anfang, Übergänge, letztes
Quellbild sowie hörbare Synchronität beurteilen. Danach Undo/Redo prüfen und
bei Bedarf die zweite Audio-Exportdatei zum Vergleich öffnen.

### Bereinigungsbilanz dieser Phase

Der frische erfolgreiche Volltest löschte automatisch259 Dateien und gab
**1126891520 belegte Bytes** frei. Der abschließende erfolgreiche GUI-Test wurde
ebenfalls automatisch aufgeräumt; kleine Berichte bleiben archiviert.
Acht vollständig diagnostizierte Fehlversuche wurden erst nach vollständigen
Datei-/Größenlisten, Git-/Besitzprüfung und Archivierung über dieselbe zentrale
Registry-/Lease-Verwaltung freigegeben. Zusammen **7701053440 belegte Bytes** frei:
`test-work/reports/phase3-diagnosed-failures-{dry-run,cleanup}.json` und
`phase3-timecode-parser-{dry-run,cleanup}.json`. Das ist keine Freigabe einer
manuellen Sicht-/Hörabnahme. Unklare Altbestände/produktive Dateien wurden nicht berührt.

Der primäre Prüflauf (ID `6ff6d48c471c42ffb9e394a92ff4adbb`) und der erste erfolgreiche
Phase-3-Cache-Prüfstand (`ce4a1132cc3840349cfd39e27fc2e7fb`) bleiben bis zur manuellen
Abnahme geschützt. Nach tatsächlicher Freigabe können sie über die zentrale
`workspace.py approve`/`cleanup --id … --apply`-Schnittstelle entfernt werden.
Die bewusst persistenten Cachedateien außerhalb dieser Testläufe werden dabei
niemals gelöscht. Keine pauschale Bereinigung gemeinsam verwendeter Builds/SDKs.
