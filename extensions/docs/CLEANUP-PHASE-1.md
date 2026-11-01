# NanoTank Cleanup – Phase 1

Copyright (C) 2026 NanoTank.

## Basis und Trennung

Branch `feature/nanotank-cleanup` basiert auf dem sauberen `main`/`origin/main`
798552b nach erfolgreichem Fetch am 30.10.2026. PR #4 enthält die gemeinsame
SpeedZoom-, ScrollText- und RIFE-Integration. Kein Push, Merge oder Release.
Die bestehenden Berichte am Anfang von STATUS/README enthalten auch historische
Freigabezustände; der tatsächlich geprüfte Git-Graph ist für diese Basis maßgeblich.

`extensions/cleanup/` ist die native Benutzerwerkstatt; sie hat keine Verbindung
zur internen Cache-/Testbereinigung in `workspace.py`, `filelease.py` oder RIFE.
Keine neuen MLT-Dienste: die Werkstatt verwendet bestehende avformat-Producer,
Qt Widgets/QProcess und die mit der AppImage gebündelten FFmpeg-Werkzeuge.
SpeedZoom ist ein nativer Transition-Service mit eigener Undo-State-Verwaltung;
ScrollText ein Producer mit Qt-Richtext-Editor; RIFE ein asynchroner Dialog mit
Originalquellenauflösung, Worker und abgesicherter Timeline-Ersetzung. Cleanup
nutzt diese Integrationspunkte, übernimmt aber keinen RIFE-Cache und keine
Geschwindigkeits- oder Rendererlogik.

## Analysevertrag und Risiken

Genau ein lokaler Videoclip in der Timeline; Originalauflösung durch
`Util::GetFilenameFromProducer(..., true)`, niemals Vorschau-/Proxyanalyse.
Nicht erreichbare Originale und nicht unterstützte Producer werden abgewiesen.
Asynchrone Metadatenanalyse und vollständiger dekodierter Zeitstempeldurchlauf;
Fortschritt aus Laufzeit/Framezeit, Abbruch durch Beenden des eigenen Prozesses.
Metadatenausgabe auf 8 MiB begrenzt; Zeitstempel werden zeilenweise aggregiert.
Prozessfehler, unvollständige Analyse und Quellenänderungen sperren Übernahme.

Rohbericht: Container, Codec, Raster, Dauer, r_frame_rate, avg_frame_rate,
SAR/DAR, alle Streams mit Audio-Startzeiten, Zeitbasen und Dispositionen.
Zeitstempel: Anzahl, fehlende PTS/DTS/best-effort-Werte, nicht steigende
best-effort-Zeitstempel, kleinste/größte positive Abstände, Frame-/Stream-SAR-
Abweichungen. Unterschiedliche Abstände sind VFR-Indizien, keine Fehlerdiagnose.
DTS kann bei B-Frames legitim fehlen. Best-effort-Werte können fehlende PTS
rekonstruieren. Keine automatische Aussage zur inhaltlichen A/V-Synchronität.

FFprobe liefert effektive Decoderwerte und zeigt nicht zuverlässig beide
widersprüchlichen Container-/Bitstream-Quellen separat. Deshalb kein behaupteter
vollständiger Widerspruchsdetektor; Diagnose nennt diese Einschränkung. Ein
späterer Containerparser/Bitstreamparser muss Herkunft und Vorrang belegen.
Anamorphie ist verdächtig im Sinne einer Sichtprüfung, häufig aber korrekt.
Ungewöhnliche DARs dürfen absichtlich gewählt werden.

## AspectRepair

4:3, 16:9, exakt 21:9 sowie freie positive Dezimalrelation (Punkt als
Dezimaltrenner; DAR 0,1–10). Vorher/Nachher zeigt das erste Originalbild ohne
Projektfilter. Keine bewegte oder frei navigierbare Einzelbildvorschau in Phase 1.
Die Vorschau ist geometrisch, kein Beweis für korrektes Motivseitenverhältnis.

Explizite Übernahme setzt auf einer XML-Kopie `force_aspect_ratio = DAR * H/W`
und Shotcuts DAR-Eigenschaften. Bestehendes Timeline::UpdateCommand übernimmt
Projektänderung, Undo/Redo und XML-Persistenz. Analyse allein verändert nichts.
Projekt-/Clip-/Dateizustand vor Übernahme erneut prüfen; bei Proxybetrieb nur
Analyse/Vorschau, Übernahme erst nach Abschalten und erneutem Öffnen. Kein
Originalüberschreiben, keine Neukodierung, keine automatische Timelineänderung.
JSON-Diagnose auf Wunsch separat speicherbar und bei Korrektur im Projekt.

Datei-AspectRepair bleibt bewusst ohne freigegebene Codec-/Container-Kombination.
Ein reines Container-DAR-Remuxing kann im Decoder vom VUI überstimmt werden;
H.264/H.265-Bitstreamänderung benötigt zusätzliche Qualifikation. Eine Freigabe
muss vollständige dekodierte Bild-/Audioidentität, Stream-/Kapitel-/Tag-Erhalt,
Zeitstempel, Rotation, Playerverhalten und widerspruchsfreie Metadaten nachweisen.
Die Phase enthält dafür keine unbewiesene Reparaturschaltfläche.

## Verbindlicher FrameRepair-Entwurf (spätere Phase)

Analyse speichert je Originalframe Identität, PTS/DTS/Dauer, exakten Hash,
normalisierte Ähnlichkeitsmaße und Szenenindikatoren. Exakt gleiche Bilder sind
getrennt von nahezu gleichen Bildern zu behandeln; Standbilder sind keine
Fehlerbeweise. Regelmäßige 25→30-/25→50-Kadenzen, wechselnde Wiederholungsmuster,
Szenenwechsel, VFR, Rauschen und unzuverlässige Zeitstempel gehören in die Matrix.
Ohne eindeutige Entscheidung lautet der Befund ausdrücklich „nicht sicher
entscheidbar“. In Phase 1 keine automatische Löschung oder Zeitkorrektur.

Neben sicher qualifizierter Automatik muss ein ausdrücklich **experimenteller
manueller Modus** existieren. Unsichere Vorschläge dürfen nach ausdrücklichem
Benutzerwunsch ausgeführt werden, auch gegen die Analyseempfehlung. Alle
Bedienelemente bleiben in Shotcut: Schwellen, Muster und Zeitkorrekturen;
synchronisierte Vorher-/Nachher-Einzelbildnavigation mit Quellframe/PTS/Dauer.
Kein externer CLI-Arbeitsschritt für Benutzer.

Analysebericht, Reparaturplan und Ergebnisvariante sind getrennte, versionierte
Objekte. Jede Variante referenziert Originalidentität, Parameter, manuelle
Entscheidungen, Frame-/Zeitabbildung und Werkzeugstand. Ergebnisse sind neue
Dateien oder reversible Projektzustände. Verwerfen, Undo/Redo und Ersetzen durch
andere Varianten dürfen Original und andere Varianten nicht verändern. Der
experimentelle Modus hebt niemals den Schutz der Originaldatei auf. Diese
Anforderung erweitert ausdrücklich nicht die Implementierung von Phase 1.

## Prüfstand und Abnahme

`extensions/tests/cleanup_media.py` verwendet ausschließlich registrierte
`test-work/cleanup-media/`-Läufe, isolierte Anwendungsdaten und die vorhandene
SDK-Laufzeit. Erfolgreiche Läufe rufen Workspace.success auf; mit
`--keep-for-review` bleiben nur ausdrücklich zur manuellen Abnahme bestimmte
Läufe erhalten. Keine produktive Installation oder deren Einstellungen ändern.
Tatsächliche Ergebnisse und offene Grenzen werden nach dem Lauf ergänzt.

## Vergleichsvorschau für 4K/8K (verbindlich, spätere Phase)

Analyse, Reparatur und Vorschau laufen als unabhängige, abbrechbare Aufgaben.
Die Original-Frameanalyse erhält ausschließlich Originaldaten mit vollständiger
Zeitabbildung; Preview-Skalierung oder Proxy-Decodierung dürfen ihre Messwerte
nicht beeinflussen. Kurze frei wählbare Originalzeitbereiche werden als
Testvarianten vorgerendert; Vorschauauflösung unabhängig wählbar, etwa
540p/720p/1080p. Erst nach abgeschlossener Parametereingabe bzw. explizitem
„Testbereich berechnen“ startet eine teure Neuberechnung.

Variantencache-Schlüssel: Originalidentität, Originalstream, Bereich,
Reparaturplan/Parameter, Algorithmus-/Werkzeugversion und Vorschauprofil.
Mehrere Varianten bleiben gleichzeitig vergleichbar, ohne erneute Berechnung.
Original und Varianten werden über die gespeicherte Quellframe-/PTS-Abbildung
positionssynchron umgeschaltet; bei Löschungen/Interpolation muss die Zuordnung
im UI sichtbar sein. Originalauflösende Einzelbilder werden bei Bedarf separat
angefordert, begrenzt zwischengespeichert und eindeutig als Original markiert.
Cacheverwaltung dieser Benutzerergebnisse bleibt von Testartefaktbereinigung
getrennt; keine automatische Adoption persönlicher Dateien.

Vorhandene Ansatzpunkte geprüft: `ProxyManager::resource` und
`Util::GetFilenameFromProducer(..., true)` unterscheiden Original/Proxy;
`Settings.playerPreviewScale()` und die Producer-Rekonstruktion im
AvformatProducerWidget bedienen die vorhandene skalierte Projektvorschau.
Das lässt sich für die Wiedergabe prüfen und wiederverwenden, ist aber kein
geeigneter Datenpfad für Original-Frameanalyse. Die konkrete Wiederverwendung
für zwei gekoppelte Player und Variantencaches ist noch zu qualifizieren;
kein bestehender Shotcut-Proxy darf ohne Varianten-/Zeitzuordnung als repariertes
Ergebnis gelten. Keine zusätzliche 4K-/8K-Vorschauimplementierung in Phase 1.

Die Zustandsprüfung normalisiert ausschließlich passive Decoder-Metadaten,
Format-/Streamcaches und automatisch erzeugte Caption/Hash-Einträge. Filter,
Links, Ressourcen, Trims und Bearbeitungseigenschaften bleiben im Vergleich.
Übernahme serialisiert den aktuellen Clip neu, statt veraltete Decoderwerte aus
dem Zeitpunkt des Öffnens zurückzuschreiben. Ausgewählter Videostream wird
explizit aus dem Original geprüft; fehlender passender Stream sperrt Analyse.

## Bisherige Fehlerdiagnosen (keine bestandenen Läufe)

Der erste Host-Prüflauf konnte containerinterne /work-Modulsymlinks nicht laden;
ein eigener Repository-Baum mit Hostpfaden behebt dies. Die erste GUI-Übernahme
zeigte die passive Metadatenänderung und führte zur beschriebenen Normalisierung.
Die erste native CTest-Ausführung erreichte 8/11; drei ScrollText-Prozesse fanden
mangels QT_PLUGIN_PATH das offscreen-Plugin nicht. Wiederholung mit dem vorhandenen
Runtime-Pluginpfad ist erforderlich. Diese Fehlläufe bleiben als Diagnose erhalten.

Für H.264 und HEVC ergänzt Phase 1 eine unabhängige, lesende
`trace_headers`-Probe an Extradata und erstem Videopaket. Gemeldete
aspect_ratio_idc-/Extended-SAR-Werte werden mit Belegzeilen protokolliert und mit
dem effektiven Stream-SAR verglichen. So wird der synthetische MP4-Fall
Container-pasp 64:45 gegen H.264-SPS 16:15 erkannt, den FFprobe auch auf
Frameebene als 64:45 meldet. Nicht verfügbare Headerdaten und spätere
Parameterwechsel bleiben explizite Diagnosegrenzen. Keine Bitstreamänderung.

Die Zeitstempelbewertung berücksichtigt einen Tick der Stream-Zeitbasis plus
1 µs Rundungstoleranz. Beispielsweise sind 33/34-ms-Abstände eines 30-fps-
Matroska-Clips bei 1/1000-Zeitbasis kein eigenständiges VFR-Indiz. Rohabstände
bleiben sichtbar. Dies ersetzt keine vollständige CFR/VFR-Klassifikation;
kleinere echte Variationen bleiben nicht sicher entscheidbar.

## Grenzen der Abnahme

Automatisierte AspectRepair-Fälle benutzen lokale synthetische FFV1-Quellen
und den gesonderten H.264-MP4-Widerspruch. HEVC-Headerdiagnose ist implementiert,
aber nicht separat qualifiziert. Proxybetrieb, ungewöhnliche Rotation,
mehrere Videostreams, defekte/abgebrochene Dateien, alle Filter-/Linkkombinationen
und große Realmedien benötigen weitergehende manuelle bzw. spätere Regression.
Die Quellenauflösung verwendet den bestehenden Shotcut-Originalpfad; bei
Proxybetrieb ist Projektübernahme gesperrt. 21:9/freie Ziele sind implementiert,
bei freier Eingabe ist die Validierung automatisiert; endgültige Sichtprüfung
aller Zielverhältnisse bleibt manuell. Keine Aussage über Echtzeitfähigkeit bei
4K/8K, keine bewegte Vergleichsvorschau und keine inhaltliche A/V-Sync-Prüfung.

## Bereits ausgeführte Regressionen

- Gepinnter SDK-Bau erfolgreich; Ausgabe `build/cleanup-phase1-build.log`.
- Bestehende native Suite nach Korrektur des Qt-Pluginpfads: **11/11**,
  3,84 s, `build/cleanup-phase1-ctest-corrected.log`. SpeedZoom-/ScrollText-
  Rendererquellen und RIFE-Implementierung sind unverändert.
- Bestehende interne Cleanup-Schutzsuite: **14/14**;
  zentraler Bericht `test-work/reports/88648fa911874ea2b69a7e13c1e0219e/`.
- Gemeinsame GUI-Regression an der finalen AppImage: SpeedZoom, ScrollText,
  RIFE, übergreifendes Undo/Redo und Speichern/Laden bestanden;
  `test-work/reports/102ac0e7772b4354a203a84bb1a7fe04/`.
  RIFE verwendete qualifizierte vorhandene Ergebnisse. Kein neuer vollständiger
  Drei-Erweiterungs-Masterexport und kein neuer GPU-Interpolationslauf behauptet.
- clang-format 14.0.6 für neuen C++-Code und mainwindow geprüft;
  Python-Syntax und git diff --check bestanden.

Finales Reviewpaket:
`out/cleanup-phase1/Shotcut-NanoTank-798552b4-wip-654ac18e-x86_64.AppImage`
(SHA-256 `e867a3a7766664efe356eea519259e55055fed30f8498aaa128debf8cd9ae3f1`).
Paketmanifest-Quellhash
`654ac18ef1d47c1ce8792acdd0c9a345c119bb50dc3ec80c593442046b97f5ad`
stimmt mit den aktuellen Nicht-Markdown-Quellen überein. Installiertes Binary
und natives Modul sind bytegleich mit dem extrahierten Paket. Das Build-Binary
vor Installation hat wegen der üblichen RPATH-Anpassung einen anderen Hash.

## Abschluss von Phase 1: manuelle Abnahme ausstehend

Paketbezogener Lauf **bestanden**: acht FFV1-Anamorphiefälle (4:3/16:9 bei
25/30/50/60 fps) sowie ein H.264-MP4 mit nachgewiesenem Container-/SPS-
Widerspruch. Echte Qt-Analyse, Erstbildvergleich, Projektkorrektur, Trimerhalt,
Undo/Redo, Speichern/Laden, fortschreitende Wiedergabe und Abbruch bestanden.
MLT-Exporte enthalten Video und Audio; korrigierte 4:3-/16:9-Quellen sind je
FPS in dekodiertem Video und Audio identisch. Original-SHA-256 unverändert.
CFR-Zeitbasisquantisierung erzeugt in diesen Fällen kein VFR-Indiz.

Hauptbericht: `test-work/reports/bfdf8bb997a6494bb22a277d5a540549/`.
Zusammenfassung mit SDK-/CTest-Logs: `test-work/reports/5ce3c12a81e146c0b06f6373e24d3696/`.
Reviewmedien, Projekte, Screenshots und extrahiertes echtes Paket bleiben
registriert unter `test-work/cleanup-media/phase1-wrdbovvy/` bis zur expliziten
Freigabe erhalten. Frühere manuelle Prüfläufe und Fehldiagnosen wurden nicht
ungefragt entfernt. Synthetische FrameRepair-Clips sind nur Testdaten; keine
Frame-Löschlogik implementiert.

Isolierter Start aus dem Repository:

```bash
python3 extensions/build/run-cleanup-review.py
```

Der Launcher prüft den Paket-SHA-256, verwendet einen neuen registrierten
manuellen Prüfstand und eigene deutsche Einstellungen mit alter Videoausgabe.
Standardmäßig öffnet er das synthetische 4:3-Ausgangsprojekt nach 16:9-Korrektur.
Optional lässt sich ein anderes Projekt als Argument übergeben. In Shotcut einen
Videoclip auswählen und **Werkzeuge → NanoTank Cleanup…** öffnen. Original
analysieren, alle Ziel-DARs und Erstbildvergleich prüfen, Korrektur übernehmen,
Undo/Redo sowie Speichern/Laden und gewünschten Export manuell abnehmen.
Diagnoseexport-Schaltfläche und Proxy-Verhalten ebenfalls manuell prüfen.

**Hier stoppen.** Keine weitere Phase, kein Commit/Push/Merge/Release und keine
produktive Installation vorgenommen. main und origin/main bleiben 798552b;
Arbeitsstand ausschließlich auf feature/nanotank-cleanup. Experimenteller Modus,
Einzelbildnavigation und skalierbare 4K/8K-Variantenvorschau bleiben Architektur.
