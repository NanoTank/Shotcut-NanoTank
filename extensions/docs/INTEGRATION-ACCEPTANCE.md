# Ergänzung zur Abnahme (29.10.2026)

Copyright (C) 2026 NanoTank.

NanoTank hat den im nachfolgenden Bericht beschriebenen gemeinsamen Integrations-
und Optimierungsstand inzwischen ausdrücklich technisch und visuell abgenommen.
Die lokalen Commit-Gruppen G1–G7 sind freigegeben; Push, Merge und Release bleiben
untersagt. Technische Einschränkungen und die genaue Reichweite der Tests bleiben
unverändert. Die untenstehenden Aussagen zur damals ausstehenden Sichtabnahme sind
historisch; die ursprünglichen Prüfergebnisse werden nicht umgeschrieben.
[Commitphase und Mergevorprüfung](INTEGRATION-MERGE-PLAN.md).

---

# Gemeinsame Integrationsabnahme (29.10.2026)

Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later

**Ergebnis:** Die technische Integrationsprüfung der drei optimierten Erweiterungen
ist bestanden. Kein neuer Produktfehler wurde belegt; geändert wurden ausschließlich
QA-Treiber/Testhooks und Dokumentation. Finale Sicht-/Hörabnahme durch NanoTank offen.

## 1. Getestetes Paket und Build

Branch `feature/nanotank-integration`, HEAD `5d52304302b0f12e69152b5cc17d968e9476f9e2`,
vorhandener uncommitteter WIP vollständig erhalten. Keine Commits/Pushes/Merges/Releases.

Getestete gemeinsame Linux-x86_64-AppImage:

`out/integration-acceptance/Shotcut-NanoTank-5d523043-wip-73c80aeb-x86_64.AppImage`

| Identifikation | Wert |
|---|---|
| angezeigte Shotcut-Version | 26.10.26, SDK-Versionskennung |
| Paket-SHA-256 | `50950758dee7c3212482e43f8594119e28a2ad6c164d268bfa2da82281f93b76` |
| Quellfingerabdruck beim Paketbau | `73c80aebcb1e82a4b419a7bbf9c9422165a586e257f066bfa040f0367ecdf0cf` |
| gemeinsames natives Modul | `48725d7602bd30dc02fc30d035931d5c487828ae4fbb8bd4cc2383fc4b9bd3c9` |
| tatsächlich gepackter MLT-Core | `93f08f958ffcad843af91d315b89a36c632c102dd94c33158e8c8278c6e8f988` |
| MLT-Patch | `e766daed18f62303f6791e67de9fe27a9494b3445ce69976691e2ffdebc183a6` |
| Qt / MLT | 6.10.3 / gepinnte 7.41-Quelle `0926a754fcb85b0a1a61a89c56e2a03ff3ea8270` |

Das Paket enthält SpeedZoom und ScrollText in `libmltnanotank.so`, den RIFE-Dialog
und eingebetteten Worker im selben Shotcut-Binary sowie den gepatchten Core in
`lib/mlt-7/libmltcore.so`. RIFE bleibt entsprechend der vorhandenen Architektur
von externer Binary, Modell, Host-Python/FFmpeg und Vulkan abhängig. Die tatsächlichen
8×-Workerläufe wurden durch dieses Paket gestartet, nicht durch ein anderes Binary.

`build/integration-acceptance-sdk.log`: SDK-Bau und bestehende native Suite **11/11**,
3,93 s. Paketbau: `build/integration-acceptance-package-final.log`.
Geprüft wurden das wirklich extrahierte Paket und zusätzlich der tatsächliche
AppImage-Runtime-Start mittels `APPIMAGE_EXTRACT_AND_RUN=1 --version` mit isolierten
Daten. Ein FUSE-Mount-/Desktop-Doppelklickstart ist damit nicht gesondert qualifiziert.

Paket-Binary und Modul wurden bytegleich zum SDK-Installationsbaum geprüft.
Nach Paketbau wurden nur externe QA-Treiber und Dokumentation weiter ergänzt;
die getesteten Produktdateien änderten sich nicht. Das vorläufige Paket
`…wip-a50e6717…` gehört zum korrigierten Testzwischenstand und ist nicht das hier
empfohlene Reviewpaket. Es wurde nicht überschrieben oder gelöscht.

## 2. MLT-Patch und Neubausicherheit

Die bestehende Pipeline wurde unverändert geprüft: `sdk-build.sh` baut/verifiziert
das Overlay anhand von MLT-Archiv, Commit, Patch, Buildrezept und gepinntem SDK.
Es überlagert nur den eigenen Build-/Installationsbaum. Der Paketbau verifiziert
das installierte Manifest und kopiert zuerst die offizielle Laufzeit, danach
das eigene Installationsoverlay. Ein alter Core kann somit nicht unbemerkt das
geprüfte Overlay überschreiben. Offizielle gemeinsame Laufzeit und produktive
Installation wurden nicht verändert.

Zusätzlich tatsächlich ausgeführt:

- Frischer Core-Bau aus dem gepinnten Archiv in einem neuen zentralen Testworkspace,
  ohne Benutzung des vorhandenen Buildcaches. Bekannter Fall erneut **204/205**.
- Negative Prüfungen: installierter alter Core bei gültigem Manifest wird
  zurückgewiesen; falscher Patchfingerabdruck wird zurückgewiesen.
- Frisch gebautes Modul und Cachemodul haben dieselben qualifizierten Eingaben,
  aber unterschiedliche Binärhashes. **Bitidentischer Neubau unter beliebigen
  Buildpfaden wird nicht behauptet.** Der Cache-Core enthält beispielsweise absolute
  Quellpfade in seinen Strings. Qualifiziert sind Patch-/Rezeptbindung und korrekte
  Frameauswahl; Linux x86_64 mit mindestens 64 Long-double-Mantissenbits bleibt die
  bereits dokumentierte Plattformgrenze. Keine neue Portabilitätszusage.
- Paketprüfung auf der echten neuen AppImage: 643 Bilder vollständig exportiert;
  Ausgabe **134/135 ist bildgleich zu nativer Quelle 204/205** und nicht gleich
  zueinander. Audio beider Pitchmodi samplegleich zum bisherigen Core.
- Paket-Core bei 25/30/60 fps gegen exakte Fraction-Summen der tatsächlich von MLT
  ausgewerteten Geschwindigkeiten geprüft; aufsteigende, rückwärts und wechselnde
  Seekreihenfolgen liefern dieselben korrekten Quellindizes. Keine alten fehlerhaften
  Framezuordnungen als Referenz benutzt.

| Projekt-fps | Rampenframes | falsche Indizes | beabsichtigte wiederholte Quellindizes |
|---|---:|---:|---:|
|25|643|0|0|
|30|771|0|120|
|60|1542|0|849|

Die Wiederholungen bei höheren Projektbildraten sind korrekt: 200-fps-RIFE-Datei
bei 0,125× verlangt bei 60 fps beispielsweise weniger als einen Quellframe pro
Ausgabeframe. Sie werden nicht entfernt. Gewollte Sprünge während schnellerer
Abschnitte bleiben ebenfalls erhalten. Statische Bildinhalte werden nicht über
Hashgleichheit als Fehler klassifiziert.

## 3. Gemeinsame Projekte und Bedienung

Zwei sich ergänzende echte Projektabläufe wurden geprüft:

1. **Gemeinsamer GUI-/Workerlauf:** normale Timeline-Überlappung, Presetwechsel,
   SpeedZoom-Überblendung, formatierter vertikaler HTML-Abspann mit Originalvorlage
   und Schatten sowie neu erzeugte 8×-RIFE-Datei. 30-fps-Quelle mit Quellausschnitt
   1,56–3,56 s in einem 25-fps-Projekt, RIFE-Ausgabe 240 fps/480 Frames.
   Projekt hat 343 Frames einschließlich Einleitung. RIFE-Undo/Redo,
   SpeedZoom-Änderung und Texttempoänderung wurden tatsächlich über die drei
   Erweiterungen hinweg zurückgenommen und wiederhergestellt. Originalzustände
   und Parameter nach Speichern/Neuladen geprüft.
2. **Großes Überlappungsprojekt für die Exporte:** V1 mit echter, bereits geprüfter
   8×-RIFE-Referenz (200 fps/800 Frames, 1440×1080); beidseitige native editierbare
   Rampen von 1× auf 0,125× und zurück. V2 zeigt sechs native SpeedZoom-Übergänge
   als transparente Einblendung, deren Clip A selbst eine RIFE-Rampe ist. V3 ist
   vertikaler formatierter ScrollText über dem Video. Zusätzlich A1/A2 mit getrennten
   48-kHz-Tönen und der Ton der RIFE-Videospur. Damit drei Video- und mehrere
   Audioquellen und tatsächlich zeitlich überlappende Wirkungsbereiche.

SpeedZoom-Abschnitte benutzen gentle/reference/extreme als Basis mit
Überblendungswerten **0/3/5/8/12/0**. Nonzero-Varianten sind korrekt als Custom
gespeichert. Die Presetwerte bleiben diejenigen der freigegebenen Referenz.
Sehr kurze Abschnitte verkürzen Blendfenster entsprechend der bestehenden Regel.
HTML enthält Schriftstile, Zeichenabstände, Farbe, Unicode und mark/del/ins;
Original-HTML und Bytes sind im Projekt eingebettet. Positionierung erfolgt über
gewöhnliche MLT-Komposition, ohne neue Produktfunktionen.

Die Rampen wurden je Projektbildrate auf deren Raster geplant: 0,8 s Brems- und
1 s Beschleunigungsphase. Unterschiedliche ganze Frameanzahlen ergeben 25,72 s
bei 25 fps bzw. 25,70 s bei 30/60 fps; dies sind vollständige jeweilige Projekte,
keine verlorenen Exportframes. Die letzten dichten Zwischenbilder müssen am
1×-Endpunkt nicht sämtlich angezeigt werden; die vollständige Quellzeitabdeckung
und erwartete Abtastung sind maßgeblich.

Das große 25-fps-Projekt wurde in **zwei getrennten Paketprozessen** geöffnet,
abgespielt und gespeichert. Sämtliche Warp-/Blend-/ScrollText-/HTML-/Originalbyte-/
Speedmap-/Pitchparameter nach beiden GUI-Rundläufen erhalten; Frame-/Zeitnotationen
werden beim Vergleich sachgerecht kanonisiert. Der vollständige erneute Export
der zuletzt von der GUI geschriebenen Datei ist zu den 643 ursprünglichen Bildern
**bildbytegleich**, Audio **samplegleich**.

Die ursprüngliche `Test.mp4` des älteren realen RIFE-Referenzlaufs ist inzwischen
nicht mehr vorhanden. Die weiter vorhandene Referenzdatei wurde per bekanntem
SHA-256 `14e7737407d5a70acafc5eac58d73d1ca0fe87a6f3f1a4f9147de70fa2c86d44`
geprüft und nicht verändert oder neu erzeugt. Neue Worker-/Abbruchtests benutzen
zusätzlich eigene synthetische 25-/30-fps-Quellen. Die 4K-Prüfung qualifiziert
4K-Komposition, Texte, Warp und Export, **keine native 4K-RIFE-Neuberechnung**.

## 4. Exporte und tatsächlich ausgeführte Qualitätsprüfungen

Verlustfreie FFV1/yuv422p-Master im bisherigen Native8Cpu-Projektpfad, PCM24/48 kHz.
Die bestehende FFV1-Progressivnormalisierung wurde benutzt; dekodierte Bilder und
Audiopakete bleiben dabei nachweislich gleich. Raw-Ausgaben ebenfalls erhalten.
Bei diesen gemeinsamen Raw-Exporten waren bereits alle Frames progressiv; teils
fehlte nur die explizite Stream-Feldordnungsangabe. Keine Deinterlacing-Verarbeitung
oder Absenkung der RIFE-/Warp-Qualitätsparameter.

| Ausgabe | Umfang | Audio-Samples je Kanal | Ergebnis |
|---|---|---:|---|
|1920×1080 /25|643 Frames /25,72 s, vollständig|1.234.560|bestanden|
|1920×1080 /30|771 Frames /25,70 s, vollständig|1.233.600|bestanden|
|1920×1080 /60|1542 Frames /25,70 s, vollständig|1.233.600|bestanden|
|3840×2160 /25|150 Frames /6 s Überlappungs-/Rampen-Ausschnitt|288.000|bestanden|
|1080p25 nach zwei GUI-Speicher-/Laderunden|643 Frames, zum Ausgangsexport identisch|1.234.560|bestanden|

Alle Master vollständig decodiert; Auflösung, Bildrate, Frameanzahl, Reihenfolge/
PTS, Dauer und progressive Flags geprüft. Maximale Audio-PTS-Abweichung 0 bzw.
0,333 ms entsprechend Matroska-Zeitraster. PCM stimmt in jedem Profil zum separaten
Audio-only-Export desselben Mehrspurmixes überein. Damit keine Änderung des
gemischten Tons durch Bildfilter und keine technische Zeitstempeldrift nachgewiesen.
Dies ersetzt keine subjektive Hör-/Lippensynchronitätsabnahme.

Zusätzliche Interaktionskontrolle bei Frames40 und131: vollständiger gemeinsamer
Frame gegen Varianten ohne ScrollText bzw. ohne Warp. Text verändert 78.717 bzw.
290.997 Pixel; 96,20 % bzw. 85,97 % des Hintergrunds bleiben exakt erhalten.
Warp verändert 366.832 bzw. 344.523 Pixel; **0 Pixel außerhalb des vorgesehenen
Einblendungsbereichs**. Ausgewählte PNGs tatsächlich gesichtet: beide Effekte sind
sichtbar, Hintergrund bleibt durch die nicht beschrifteten Bereiche sichtbar.
Keine universelle Artefaktfreiheit über sämtliche denkbaren Medien behauptet.

Native Ergänzungen gegen die Paketmodule: bestehender SpeedZoom-Blendtest mit
**1391 Fällen**, neuer HTML-/Zeichenabstands-/Unicode-/FPS-/Seek-/Trim-/XML-Test
bestanden. Die übrige native SDK-Suite blieb unverändert.

## 5. Abbruch, Cache, Vorschau und Einschränkungen

Der unveränderte vollständige RIFE-GUI-Test wurde am Paket ausgeführt: 8×,
Pitchvarianten und Cache-Wiederverwendung, Undo/Redo, Wiederöffnen, fehlende Binary,
gesperrter/geänderter Zielclip, verspäteter Abbruch vor Commit, tatsächlicher
16×-Abbruch und Bereinigung der eigenen temporären Arbeitsverzeichnisse bestanden.
Ein weiterer Paketprozess wurde **nach diesem Abbruch** mit dem erhaltenen
unveränderten 8×-Cache erfolgreich ausgeführt. Keine fremden Caches gelöscht oder
produktiven Dateien übernommen. Ein Abbruch eines GUI-Videoexportjobs wurde hier
nicht zusätzlich qualifiziert; der tatsächlich ausgeführte Abbruchtest betrifft RIFE.

Deutsche Einstellungen `language=de` aus den isolierten Appdaten tatsächlich
geladen; deutsche Menüs im separaten GUI-Screenshot tatsächlich gesichtet. Der
Desktop-Backendvergleich selbst lief mit unveränderter Systemlocale C und prüfte
die Bildausgabe. Schon dokumentierte teilweise
englische Integrationstexte bleiben bestehen; keine neue Lokalisierungsphase.

**Bekannt, weiterhin reproduziert:** Neue Videoausgabe meldet Frames, liefert im
Desktop-Framebuffer aber nur eine Farbe. Alte Videoausgabe zeigt das Projekt:
42 dargestellte Frames, Position188 nach Start120; 469 Farben im gemessenen
Framebufferausschnitt. Neue Ausgabe:39 Frames/Position188, nur1 Farbe.
Review-Launcher setzt ausschließlich in seinen eigenen Einstellungen die alte
Videoausgabe. Offscreen-Zähler alleine wurden nicht als sichtbare Vorschau gewertet.
Kein Echtzeit-FPS-Benchmark und keine neue Backendkorrektur.

Andere bekannte Grenzen bleiben bestehen: Qt-HTML-Teilumfang/Heading-Metriken und
kleine RGBA-Rundungen, frühere RGB-Vorschau/YUV-Export-Farbabweichung, kein dynamischer
Timeline-Dauerabgleich nach späteren Rampenkeyframes. Große MKV-/native4K-RIFE-
Neuberechnungen und andere Plattformen wurden in dieser gemeinsamen Phase nicht
erneut qualifiziert. Externe RIFE/Vulkan-Abhängigkeiten bleiben erforderlich.

Keine Abstürze oder beschädigten vollständigen Ausgaben in den erfolgreichen
Abnahmeläufen beobachtet. **Keine ASan-/Valgrind-Speicherfehleranalyse durchgeführt**;
native Lebensdauer-/Snapshotprüfungen und tatsächliche Prozess-/Exportabschlüsse
sind die hier vorliegenden Belege.

## 6. Fehlgeschlagene Prüfung und Produktänderungen

Erster neuer gemeinsamer Test (`combined-rkh4qxer`, Paket `…a50e6717…`) scheiterte
an „cross-extension blend redo“. Ursache war ausschließlich der Test: Er öffnete
den SpeedZoom-Editor, während der RIFE-Clip in der Timeline ausgewählt blieb.
Die vorhandene MainWindow-Anbindung richtet Änderungen nach der ausgewählten
Timelineposition aus. Korrektur **nur im Test**: passenden Clip auswählen und
sofort prüfen, dass dessen Blendwert geändert wurde. Danach kompletter Cross-Undo-
Lauf bestanden. Kein Produktbug und keine Änderung an Renderern/Produktbedienung.

QA-Änderungen: opt-in Acceptance-Variante in `integration_selftest.cpp` und
`integration.py`, neue externe Treiber `integration_acceptance.py` und
`integration_core_rebuild.py`, dieser Bericht und Kontinuitätsdokumentation.
Alle zuvor vorhandenen uncommitteten Änderungen bleiben erhalten.

## 7. Projekte, Downloads und Belege

Pfade relativ zur Repositorywurzel, Testmedien außerhalb von Git:

- [AppImage](../../out/integration-acceptance/Shotcut-NanoTank-5d523043-wip-73c80aeb-x86_64.AppImage)
  mit gleichnamiger `.sha256`-Datei und `out/integration-acceptance/nanotank-build.json`.
- [Exportgalerie](../../test-work/integration/acceptance-exports-414yqs47/index.html):
  vier MP4-Sichtkopien. Gleichnamige `.mkv` sind verlustfreie Master, `*-raw.mkv`
  die tatsächlichen unbearbeiteten MLT-Ausgaben; `.framehash`/`.progressive.json`
  und `exports.json` enthalten Prüfergebnisse. Die Sichtkopien sind auf1280×720
  verkleinert; die Master besitzen die oben angegebenen Auflösungen.
- [Hauptprojekt1080p25](../../test-work/integration/acceptance-uuiqt50s/1080p25.mlt),
  daneben `1080p30.mlt`, `1080p60.mlt`, `4k25-6s.mlt`, `projects.json`,
  `rife-reference.json` und `frame-mapping.json`.
- Sicher isoliert starten:
  `bash test-work/integration/acceptance-uuiqt50s/open-review.sh`
  (optional Projektpfad als Argument; standardmäßig leer). Die Projektdateien
  verweisen auf geschützte Testmedien/Caches, daher Reviewbäume gemeinsam behalten.
- Tatsächlich von der GUI wieder gespeichertes Projekt:
  `test-work/integration/acceptance-uuiqt50s/playback1/reopened.mlt`.
  Vollständiger Reexport: `test-work/integration/reopened-export-shn10nym/`.
- Layer-Vergleiche: `test-work/integration/layer-interactions-csgzsepi/`.
  Desktopvergleich: `test-work/integration/video-output-5tuhnm4_/`.
- Vorheriger WIP gesichert: `test-work/integration/acceptance-baseline-057l8wk_/`.

| Beleg | zentraler Report unter `test-work/reports/` |
|---|---|
| Vorbereitung/Paket/Projektparameter | `41c575ab4a3d4fe5a51c9ced2552b7ac` |
| gemeinsamer echter GUI-/8×-Workerlauf | `2348c243f61e43d9a78416716321a64e` |
| Paket-134/135 und Pitchaudio | `c96ee023578341feab7f62d737e9c3fe` |
| alle vier vollständigen Exporte | `c12ac83649714997b818a6268092dfc6` |
| erneuter GUI-Projektexport | `69c7a839b3ab4998b7796dee42a419a1` |
| Paket-Core-Seeking exakt | `559cbc9514f44152a67190c94da0bac3` |
| Layer-Interaktion | `5f1ebe897eee4dacbdcc2ab30ad0fe27` |
| Desktop: alte/neue Ausgabe | `37eb1db847b34d58b3857b11a3b2ef62` |
| frischer Core-Neubau/negative Guards | `ff7aaf1693364881b1543449622cb6cc` |
| Neustart nach Abbruch mit Cache | `2e8a0853071f413eaaf94f1a7d504824` |
| echter AppImage-Runtime-Start | `8d81352d8af6485d965b03e356a0442b` |
| vorheriger WIP, HEAD, leere Staging-Area und unveränderte offizielle Runtime gegen Archiv | `6cf55776e04f42878792286c12da9976` |

Wiederholung mit vorhandenem Paket (GPU-/Desktopfreigaben gegebenenfalls nötig):

```sh
python3 extensions/tests/integration_acceptance.py --image <AppImage> --keep-for-review
python3 extensions/tests/integration_acceptance.py --image <AppImage> \
  --render-from <erfolgreicher Vorbereitungsworkspace> --keep-for-review
```

Zentrale Workspaces und Lease-/Cleanup-Verwaltung verwendet. Manuelle Reviewdaten
bleiben bis zur ausdrücklichen Freigabe geschützt. Keine produktiven Einstellungen,
Installationen oder vorhandenen Referenzen überschrieben.

## 8. Merge-Empfehlung

**Technisch bereit zur abschließenden Prüfung eines Merge nach `main` auf der
qualifizierten Linux-x86_64-Plattform**, unter Beibehaltung der bekannten alten
Videoausgabe. Keine neue Integrationsregression offen. Vor dem tatsächlichen Merge
noch Sicht-/Hörabnahme des konkreten Pakets/Projekts durch NanoTank und anschließend
ausdrückliche Commit-/Mergefreigabe. Diese QA ist keine Freigabe für neue Funktionen,
ein Release, andere Plattformen oder die neue Videoausgabe. Kein Merge ausgeführt.
