# RIFE Phase 2: MLT-Zeitabbildung korrigiert

Copyright (C) 2026 NanoTank.

Stand 28.10.2026, `feature/nanotank-integration`, HEAD weiterhin `5d52304`.
Vorhandener WIP vollständig erhalten. Kein Commit/Push/Merge/Release.
Fortsetzung von [Phase 1](RIFE-QUALITY-PHASE-1.md).

## Ergebnis und Geltungsbereich

Der dokumentierte Doppler ist in einer isoliert gebauten und geprüften
Linux-x86_64-AppImage behoben. Ausgabe134/135 wählt jetzt Quellframe204/205.
Kein Epsilon-Zuschlag, kein generelles Runden zum nächsten Bild, keine
Bildlöschung und keine Änderung an Speedkurven oder RIFE-Interpolation.

Der Patch betrifft MLT7.41s `speed_map`-Zeitintegration und konsistente
Frameauswahl in `timeremap`. `time_map`, der Pfad ohne Mapping und der separate
`timewarp`-Producer werden nicht algorithmisch verändert. Andere Benutzer des
Speed-Forward-/Speed-Forward-Reverse-Links können dieselben numerischen
Korrekturen erhalten. Ein allgemeiner Fix sämtlicher MLT-Zeitumrechnungen wird
nicht behauptet. SpeedZoom und ScrollText bleiben im Quellcode unverändert.

## Exakte Ursache und zusätzlich belegte Sprünge

Gepinnte Quelle: MLT `0926a754fcb85b0a1a61a89c56e2a03ff3ea8270`,
`src/modules/core/link_timeremap.c`.

- `integrate_source_time()` addierte für jedes Bild `speed / link_fps` als double.
  Im Plateau ist das0,125/25=0,005s; dieser Bruch ist binär nicht exakt darstellbar.
  Rundung bei Division und wiederholter Addition verschiebt die akkumulierte Zeit.
- `link_get_frame()`, `link_get_image_nearest()`, `link_get_image_blend()` und
  `link_get_audio()` verwendeten jeweils `floor(source_time * source_fps)`.
  Auch die erneute Multiplikation kann eine ganzzahlige Grenze unterschreiten.
- Ausgabe135 erhält so204,99999999999997 statt205. Die unterschiedlichen
  RIFE-Quellbilder sind nicht Ursache des Dopplers.

Neuer vollständiger Bildindexaudit des Originalfalls, jeweils vorwärts,
rückwärts und mit alternierenden Seeks, gegen das gebaute Release-Modul:

| Ausgabeschritt | vorherige Quellbildfolge | korrigierte Quellbildfolge |
|---|---|---|
|18→19|87→88|87→89|
|21→22|90→92|91→92|
|134→135|204→204|204→205|
|619→620|688→690|689→690|

Die alten Sprünge90→92 und688→690 überspringen zusätzliche Bilder gegenüber der
korrekten Zeitabbildung. Gewolltes Überspringen bei höherer Geschwindigkeit
bleibt erhalten, beispielsweise87→89. Identische Szenenbilder werden nicht
als Fehler interpretiert.

## Mathematisch begründete Korrektur

Versionierter Patch:
`extensions/mlt-patches/timeremap-frame-precision.patch`.

1. Kahan-Summation der unveränderten, von MLT ausgewerteten Geschwindigkeiten
   in Projektframe-Einheiten. Dadurch entfällt die Division durch die Bildrate
   vor jeder einzelnen Addition. Der Kompensationsrest bleibt erhalten.
2. Direkte Umrechnung in Quellframes mit den rationalen Profilbildraten.
   Ganzzahlige Zähler/Nenner werden vor der Rechnung per GGT gekürzt.
3. Fehlerfreie TwoSum-Zerlegung beim Addieren des In-Punkts; Produktrest über
   `fmal`. Ganzzahlanteil und Rest bleiben bis zur Abrundungsentscheidung getrennt.
   Das ist wichtig für echte Werte knapp unter einer Ganzzahl, insbesondere
   nach einem großen Trim-Offset. Ein vorläufiger Quotient wird nur anhand
   seines vorzeichenbehafteten Rechenrests korrigiert, nicht anhand einer Toleranz.
4. Der einmal bestimmte Frameindex wird im jeweiligen Frame-Snapshot abgelegt
   und von Beschaffung, Nearest, Blend und Audio konsistent verwendet.
5. Änderung von `speed_map`, In/Out oder Länge invalidiert die Integration.
   Damit bleibt die gecachte Summe nach einer Domain-/Trimänderung nicht veraltet.
6. MLT aktiviert im Release-Build `-ffast-math`. Ausschließlich für
   `link_timeremap.c` werden deshalb `-fno-fast-math -ffp-contract=off`
   beziehungsweise `/fp:strict` gesetzt. Ein GNU-Fast-Math-Guard verhindert
   versehentlich falsch optimierte Builds dieses Codes.

Es handelt sich weiterhin um endliche Gleitkommaarithmetik, nicht um eine exakte
symbolische Integration beliebiger Kurven. Der Oracle benutzt exakte Fraction-
Summen der tatsächlich von MLT gelieferten double-Geschwindigkeiten und rationale
Profilraten; kein Snap-/Epsilon-Oracle aus Phase1. Damit werden auch absichtlich
knapp unter Ganzzahlen liegende Werte geprüft. Die native Kurvenauswertung und
ihre ursprüngliche Genauigkeit werden nicht verändert.

Ein einfacherer Kandidat hatte zwar den Originaldoppler behoben, verlor aber
bei Trim3000 und Werten wie0,3 oder0,12499999999999999 die entscheidende
Nachkommastelle. Dieser Kandidat wurde verworfen. Der endgültige Restvergleich
besteht auch diese Gegenbeispiele. Eine bloße Kahan-Summe ohne erhaltenen Rest
war ebenfalls unzureichend.

## Tatsächlich ausgeführte Tests des endgültigen Moduls

Alle neuen Testtreiber verwenden Workspace; erfolgreiche Arbeitsmedien und
private Laufzeitbündel wurden entfernt. Kleine Belege bleiben zentral erhalten.

| Prüfung | Ergebnis / Beleg unter `test-work/reports/` |
|---|---|
|108 Rampenfälle:25/30/50/60 und24000/1001,30000/1001 als Quell-/Projektraten, drei Phasenlängen|keine Abweichung zum exakten Oracle; `21108ff0c424407496bdec3ee1e38624`|
|66 konstante Speedfälle, auch0,0,1,0,3,1,5 und Werte unmittelbar unter/über Grenzen|keine Abweichung; gleicher Bericht|
|24 Seek-/Warmcache-/Trimfälle, zusätzlich24 gezielte Trim-Grenzfälle einschließlich negativer Geschwindigkeiten|keine Abweichung; gleicher Bericht|
|12 Vergleichsfälle ohne Speed-Mapping: kein Mapping bzw. absolutes time_map|Bildindexfolgen unverändert; gleicher Bericht|
|Statisches Bild|alle643 Frames und642 zulässige identische Nachbarpaare erhalten; gleicher Bericht|
|Zusätzlich Faktoren2/4/16 bei allen sechs Projektraten|18/18 ohne Abweichung; `6a61aae08ec34e2a858ab32df08dfcaf`|
|Vollständiger Originalfall in drei Seekreihenfolgen, inklusive zusätzlicher Sprünge|kein falscher Frameindex/Schritt; `08dfb2bf26bb4479a980ab4d2ac1b2fe`|
|Unveränderte native Suite mit privatem gepatchtem Repository|11/11, einschließlich Warp-Oracle/ScrollText/Shadow/Motion/Graph; `c0ab4eb08640453890f1f36463442726`|
|Regulärer SDK-Bauweg mit Overlay, CTest und isoliertem Installationsbaum|Build erfolgreich,11/11 in3,79s; `build/rife-quality-phase2-sdk.log`|
|Echte Qt-Anwendung und neuer8×-Worker, Undo/Redo, Keyframeänderung, Cache, Sperre/Kollision/Zieländerung, Abbruch, Save/Reopen|bestanden; `e373975237b04ea9afc11e9c167644eb`, Wrapper `a28d1f29149546159c1cb8e15f9493d0`|
|Zwei vollständige neue Rampenexporte, Pitch an/aus|je643 progressive Frames/25,72s und1234560 Samples/Kanal bei48kHz; Audio-PTS-Fehler0s; gleiche Videobilder; gleicher GUI-Bericht|
|Vollständiger Exportvergleich zum unveränderten Core-Modul|bekannter Doppler entfernt, keine identischen Nachbarn im bewegten Fixture; Audio ohne Pitch samplegleich; gleicher GUI-Bericht|
|Tatsächliches Installationsbinary erneut in privater Qt-Anwendung|Save/Reopen/Undo/Cache/Abbruch bestanden; `50076c2f2543494c886649c6bbd969b5`, Wrapper `05722816f23d4fc7a9ec769cb300ad58`|
|Tatsächliche AppImage extrahiert, AppRun gestartet, Payloadhashes, Originalprojekt neu exportiert und native200-fps-Seeks verglichen|643 Frames; Ausgabe134/135 identisch zu Quell204/205; `6cea6b35222245f380938761b4b4ac5b`|
|Audio des Originalprojekts aus tatsächlichem Paket gegen alten Core, beide Pitchmodi|dekodierte Samples jeweils identisch; gleicher Paketbericht|

Die FPS-Matrix arbeitet mit kleinen eindeutigen Bildmarkern und bereits dichter
Interpolation, nicht mit Hunderten neuer GPU-Läufe. Zusätzlich sind echte
bewegte RIFE-Ergebnisse und Exporte geprüft. Keine Performance-/Benchmarkreihe.
Der vorhandene FFV1-Progressive-Helfer bleibt unverändert erforderlich.
Keine neue manuelle Sicht-/Hörabnahme oder Distributions-/GPU-Gesamtmatrix.

Erwartete Wiederholungen bleiben möglich, wenn die dichte Quelle zu wenige
zeitliche Abtastpunkte für die Projektbildrate bereitstellt:25-fps-Quelle,
8×-Interpolation und1/8-Geschwindigkeit liefern25 unterschiedliche Quellbilder
pro Ausgabesekunde, auch in einem60-fps-Projekt. Dieser Matrixfall enthält
zulässige wiederholte Frameauswahlen bei null Abweichungen vom exakten Oracle.
Eine an die Projektbildrate angepasste, vom Zeitlupenfaktor entkoppelte
Interpolationsdichte ist ein separates Funktionsthema und wurde nicht eingeführt.

Vorläufe und Einschränkungen sind nicht als Erfolge umgedeutet:
Erste Kandidaten scheiterten an den genannten Grenzwerten. Ein anfänglicher
Markerproducer hatte MLTs implizite15000-Frame-Grenze; er besitzt jetzt explizite
große Kapazität, damit das Fixture keine EOF-Doppler vorgibt. Host-CTest ließ
Docker-Kommandos ohne vorhandenen `/work`-Pfad im JSON weg; der Treiber liest
nun die erzeugten Testkommandos. Eine fehlende relative HTML-Fixture im privaten
Test-CWD wurde durch einen nur lesenden Fixturelink ergänzt. Keine Änderung an
den vorhandenen nativen Referenzanforderungen. Diagnosebestände bleiben geschützt.

## Auswirkungen auf bestehende Projekte und Ergebnisse

- Projektformat, Kurvenwerte, Faktoren, Cliplänge, RIFE-Ergebnisdateien und
  Cacheformat unverändert; bestehende Projekte öffnen ohne Migration.
- **Rampenbilder können sich absichtlich ändern.** Im geprüften643-Frame-Fall
  ändern sich488 Bilder:19–21 und135–619. Der bisherige Fehler ließ dort teilweise
  ein dichtes Quellbild aus bzw. wählte es zu spät. Anfang/Ende und Ausgabedauer
  bleiben identisch. Es wird keine Bytegleichheit fehlerhafter alter Rampen behauptet.
- Kein Entfernen identischer Bilder; ruhende Szenen bleiben unverändert gültig.
- Beide Pitchmodi des Originalprojekts sind zum alten Modul samplegleich.
- SpeedZoom-/ScrollText-Quellen und freigegebene Referenzen unverändert.
  Originaler RIFE-Referenzcache nochmals gegen den alten gespeicherten Bericht
  geprüft: SHA256 weiterhin
  `14e7737407d5a70acafc5eac58d73d1ca0fe87a6f3f1a4f9147de70fa2c86d44`.
- Automatische Clipdauer bei späteren Keyframeänderungen bleibt wie in Phase1
  begrenzt; der dort ergänzte Hinweis bleibt erhalten.

## Reproduzierbarer Paketbau und Pflege

`extensions/build/mlt_overlay.py` prüft Archiv-/Patch-/Rezeptfingerabdruck,
baut im gepinnten SDK einen separaten Core-Modulbestand und schreibt ein Manifest.
Nur `libmltcore.so` wird in den eigenen Installations-/Paketbaum übernommen.
Die originale portable Laufzeit, die Referenzquellen, `libmlt-7` und `libmlt++-7`
bleiben unverändert. Die vollständige MLT-Frameworkbibliothek wird nicht ersetzt.

Der reguläre `sdk-build.sh` baut/prüft das Overlay, nutzt es im eigenen Union-
Repository und installiert es unter `build/integration-install`.
`package-appimage.py` lehnt fehlende/veraltete Overlaynachweise ab und speichert
den tatsächlichen Modul-/Patchnachweis in `nanotank-build.json`.
Anleitung und Grenzen: [MLT-Patchpflege](../mlt-patches/README.md).

Geprüfter Bestand:

- Patch SHA256 `e766daed18f62303f6791e67de9fe27a9494b3445ce69976691e2ffdebc183a6`.
- Core-Modul SHA256 `93f08f958ffcad843af91d315b89a36c632c102dd94c33158e8c8278c6e8f988`.
- Buildcache `build/mlt-timeremap/cbe85141c7be28ca/`.
- Lokales Paket
  `out/rife-timeremap-phase2/Shotcut-NanoTank-5d523043-wip-774eaced-x86_64.AppImage`.
- AppImage SHA256 `85896c31836433e0c5c781d37798f68c28cb99060124c8b9457112433666a737`.
- Paketbinary SHA256 `6c66f1a65df1c48fd3ee94ccc2873af597e4dfd017c965a01d1431f8085c2f27`,
  identisch zum zusätzlich geprüften Installationsbinary. Der SDK-Buildbaum hat
  wegen des Installations-RPATHs einen anderen Dateihash.

Das Paketmanifest bezeichnet den tatsächlich gebauten WIP; nachträglich ergänzte
Prüf-/Berichtsdateien ändern seinen Payload nicht. Alte Review-AppImages und
der bisherige Integrationslauncher wurden nicht ersetzt. Produktive Installation
und Einstellungen unberührt. Kein Release veröffentlicht.

Bis zu einer geeigneten Upstream-Übernahme muss NanoTank diesen kleinen
**MLT-Core-Patch** mitführen und bei SDK-/MLT-Wechseln neu prüfen. Ein Fork der
gesamten Frameworkbibliothek ist dafür nicht nötig. Die Änderung ist unabhängig
von RIFE/Shotcut-APIs und als Upstream-Beitrag geeignet; es wurde nichts eingereicht.
Aktuell qualifiziert ist Linux x86_64 mit mindestens64 Long-double-Mantissenbits;
der eigene Bauweg weist andere Ziele ab. Windows/macOS/andere Architekturen und
weitere extreme Zeitbereiche müssen vor einer plattformübergreifenden
Upstream-Zusage separat geprüft werden. Keine unbegrenzte Exaktheitsgarantie.
