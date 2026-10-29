# SpeedZoom: optionale Überblendung (28.10.2026)

Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later

Stand: `feature/nanotank-integration`, HEAD `5d52304`, uncommittet.
Die folgende Erweiterung ist implementiert und technisch getestet; die endgültige
visuelle Abnahme durch NanoTank steht aus. Vorhandener RIFE-/MLT-/Cleanup-WIP bleibt erhalten.

## Bedienung und Kompatibilität

Neues Feld **Überblendung**, 0–20 Frames, Standard 0. Gespeichert wird die
MLT-Property `warp_blend_frames`; fehlende Properties bedeuten 0. Bei 0 wird
derselbe bisherige Bildcallback benutzt. `warp_v2.c/h` sind unverändert.
`gentle`, `reference` und `extreme` behalten sämtliche alten Werte und setzen
die Überblendung auf 0. Eine Änderung des Feldes führt zu `Custom` und benutzt
die bestehende undo-fähige Übergangszustandsverwaltung.

Frames sind Projektframes: 5 Frames dauern bei 25 fps 200 ms, bei 60 fps rund
83 ms. Es gibt absichtlich keine fps-abhängige automatische Umrechnung.
Das Fenster liegt um den vorhandenen gerundeten Wechselpunkt. Gerade Fenster
liegen zwischen letztem A-/erstem B-Frame, ungerade um den ersten B-Frame;
die unvermeidbare Quantisierung beträgt einen halben Frame. Der Wert zählt
tatsächlich anteilig gemischte Bilder. Bei kurzen Übergängen oder randnahen
Wechselpunkten wird das Fenster symmetrisch verkürzt, damit erstes und letztes
Bild rein bleiben. Bei nur 1–2 Übergangsframes gibt es keine Überblendung.

## Rendererentscheidung

Innerhalb des Fensters werden beide aktuellen Quellbilder mit ihrer jeweiligen
Warp-Transformation gerendert und erst anschließend gemischt. Die Geometrie der
jeweils gegenüberliegenden Phase wird am Warp-Maximum des Wechselpunkts gehalten;
Quellzeiten werden dabei weder angehalten noch umgerechnet. Der freigegebene
Warp-Kernel einschließlich Linsenverzerrung, Spiegelrändern und Motion-Blur-Samples
bleibt unverändert. Außerhalb des Fensters wird weiterhin nur die bisherige
ausgewählte Quelle verarbeitet. Partnerframes werden bis zum verzögerten
Bildabruf referenziert und anschließend freigegeben.

Gewichtung: Smoothstep `t²(3−2t)` über die Framezentren, mit verschwindender
Steigung an beiden Fensterenden. Straight RGBA wird über gewichtete Alpha-
Coverage und premultiplizierte Farben kombiniert und wieder unpremultipliziert;
unsichtbare RGB-Werte erzeugen dadurch keine zusätzlichen Farbsäume.
Es wird im bestehenden RGBA-Farbraum gemischt, ohne neue Farbmanagement-Pipeline.

Alternativen, nicht als eigene Renderer implementiert oder visuell verglichen:

- Lineare Gewichtung wäre einfacher, setzt die Mischgeschwindigkeit aber abrupt ein.
- Unverzerrte Clips nachträglich einzublenden schwächt gerade am Wechselpunkt die
  charakteristische Warp-Wirkung; deshalb beide Quellen unabhängig warpen.
- Optical Flow könnte passende Motive ausrichten, wäre bei verschiedenen Szenen
  unzuverlässig und für diese begrenzte Erweiterung ein erheblicher Umbau.
- Längere Fenster beseitigen Doppelkonturen nicht: unterschiedliche Motive sind
  zeitweise gleichzeitig sichtbar. Ein kurzer einstellbarer Bereich ist die
  bewusst gewählte Bedienlösung; der Standard bleibt 0.

## Tatsächlich ausgeführte Tests

- Isolierter SDK-Bau: `build/speedzoom-blend-sdk.log`, bestehende native Suite
  **11/11 bestanden**. Die vorhandene RIFE-Testregistrierung wurde nicht geändert.
- Neuer nativer Test `extension_speedzoom_blend`: **1391 Bildfälle bestanden**,
  unabhängige Gewichts-/Alpha-Referenz und freigegebener eingefrorener Warp-Kernel.
  Referenz-/Extreme-Parameter, 25/30/50/60 fps, Viertel-Wechselpunkte, 0/3/5/8/12/20,
  Längen 1–7, Grenzen 0/1, negative/zu große/nicht endliche Propertywerte,
  1×1-Bilder, transparente/statische Inhalte, identische Frameobjekte und
  verzögerter Abruf nach Freigabe von Transition/Partner inklusive Lebensdauerprüfung.
- Vollständiger Treiber `speedzoom_blend_review.py`: **152 neue Exporte**
  (120 FPS-/Preset-/Wechselpunktfälle, 12 kurze Fälle, 20 größere Sichtvergleiche)
  und 40 Exporte mit dem gesicherten alten Modul. 28 vollständige neue
  Nullblend-Exporte bildbytegleich zum alten Modul. Audio überall unverändert.
  Alle neuen Exporte gegen direkten Modulabruf geprüft (maximal 1 Kanalstufe);
  dieser Vergleich prüft Integration, die unabhängige Mathematik prüft der native Test.
- Echter Qt-Test: Custom, Presetreset, Undo/Redo, Speichern/Neuladen, eingebettete
  Vorschau, normale und niedrig priorisierte JobQueue-Exporte bestanden.
  Beide Queue-Ergebnisse bild- und audiosamplegleich.
- Bisheriger vollständiger GUI-Test `application.py` mit Nullblendung ebenfalls
  bestanden, einschließlich beider Trimmrichtungen, Undo/Redo, Reopen und Export.
- Direkte Vorschau und Export bei gleichem RGBA-Format und gleicher Größe für
  Foto-/Videofälle geprüft: maximal 1 Kanalstufe Unterschied.
- Alle 20 ausgelieferten MP4 vollständig decodiert: jeweils 60 durchgehende
  Frames, PTS 0–59; SHA-256 im separaten Lieferbericht.

Nicht behauptet: universelle Artefaktfreiheit, Echtzeit-Sichtabnahme,
GPU-/plattformübergreifende Qualifikation oder neue AppImage-Paketabnahme.
Unterschiedliche native Quellauflösungen/Pixel-Seitenverhältnisse und besondere
Consumer-Scaling-Hints wurden nicht als eigene Matrix qualifiziert. Es wurde
dafür keine spekulative Änderung an MLTs Skalierungs-/Hintweitergabe vorgenommen.

### Bestehende Vorschau-Farbabweichung

Der erste GUI-Vergleich scheiterte bewusst an einer maximalen RGB-Abweichung von
21 Stufen zwischen verkleinerter RGB-Vorschau und YUV-Queue-Export des Rot/Blau-
Fixtures. Das Problem ist auch mit altem Modul und 0 Frames reproduziert:
Vorschau-Rot 233/0/2. Neue und alte Nullblend-Vorschau sind bytegleich.
Es wurde weder eine Toleranz angehoben noch der allgemeine Konverter verändert.
Bei 5 Frames stimmen die aus den jeweiligen reinen Endpunkten abgeleiteten
Mischgewichte bis auf weniger als 0,01 überein; absolute Farbgleichheit dieses
GUI-Fixtures besteht weiterhin nicht. Die identischen RGBA-Pfade bestehen dagegen
den oben genannten direkten Vergleich. Diese Einschränkung bleibt offen.

## Konkrete Ergebnisse und Wiederholung

Alle Pfade relativ zur Repositorywurzel; `test-work/` ist absichtlich nicht versioniert.

- [Vergleichsgalerie](../../test-work/speedzoom/blend-review-szkh6wsp/index.html)
  mit Foto/Geometrie × reference/extreme × 0/3/5/8/12 Frames.
- Reviewverzeichnis: `test-work/speedzoom/blend-review-szkh6wsp/`;
  `review-{photo,geometry}-{reference,extreme}-{0,3,5,8,12}.mp4` sind kompakte
  Sichtkopien mit je 0,5 s Standbild vor/nach dem eigentlichen 1-s-Übergang.
  Gleichnamige `.mkv` sind verlustfreie BGRA-/PCM-Master ohne Standbildzugabe,
  `.mlt` sind die konkreten Exportgraphen, PNGs zeigen fünf Wechselpunktumgebungen.
- Privates Testprogramm: `test-work/speedzoom/blend-review-szkh6wsp/open-review.sh`
  (optional Projektpfad als Argument), eigenes AppDir und isolierte Einstellungen.
  Keine Änderung an produktiver Installation; es wurde keine neue AppImage gebaut.
- Technischer Gesamtbericht: `test-work/reports/a8c7e04f113a4d88881adcea707760d3/`.
  Alter voller GUI-Test: `c06cb63ae38e434c9e650f0bc4d5f647`.
  MP4-Decodierung/Hashes: `42cd320a5182469d929bb4bab0de59b5`.
- Gesicherte alte Modul-/WIP-Referenz:
  `test-work/speedzoom/blend-baseline-bh222w5s/`.
- Erster fehlgeschlagener Farbvergleich bleibt zur Diagnose erhalten:
  `test-work/speedzoom/blend-review-b7vdewzk/`.
  Farbdiagnoseberichte: `4c32f3dde5c349dda462583b0a25813e` und
  `06fe498f88994da9bd6f5e773c633141`.
- Vier tatsächlich gesichtete Kontaktbögen in
  `test-work/speedzoom/blend-contact-gjzfae7t/` (Foto) und
  `test-work/speedzoom/blend-contact-geometry-e8rg6z7x/` (Geometrie).

Wiederholung nach SDK-Bau:

```sh
python3 extensions/tests/speedzoom_blend_review.py \
  --baseline test-work/speedzoom/blend-baseline-bh222w5s --keep-for-review
python3 extensions/tests/application.py \
  --appdir test-work/speedzoom/blend-review-szkh6wsp/Shotcut.AppDir
```

Alle neuen Läufe benutzen den zentralen Workspace-Mechanismus. Sichtvergleiche und
Referenzmodul sind wegen ausstehender manueller Abnahme geschützt aufzubewahren.

## Vorläufige visuelle Empfehlung

Aus den gesichteten synchronen Bildfolgen: **5 Frames** als allgemeiner Startwert
für fotografisches Material mit reference. **3 Frames** für einen knackigeren
Wechsel, insbesondere extreme oder kontrastreiche Grafik. Bei **8/12 Frames**
stehen Doppelkonturen und entsättigte Mischfarben länger; 12 war in diesen
Beispielen am wenigsten überzeugend. In den Stichproben keine neuen Rand-/
Linsennähte oder Alpha-Farbsäume beobachtet. Dies ersetzt keine Sichtung der
laufenden Videos und keine endgültige Abnahme durch NanoTank.

RIFE, ScrollText, der MLT-Core-Patch und sämtliche vorherigen Arbeitsstände sind
erhalten. Keine Commits, Pushes, Merges oder Releases.
