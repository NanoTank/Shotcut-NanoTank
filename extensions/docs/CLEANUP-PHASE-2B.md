# NanoTank Cleanup – Phase 2B

Copyright (C) 2026 NanoTank.

Phase 2A wurde vor Beginn vollständig lokal als `f391f92` gesichert. Phase 1
bleibt in `9b295f4`. Ausschließlich `feature/nanotank-cleanup`, kein Push, Merge
oder Release. Die Testversion verändert weder produktive Installation noch deren
Einstellungen. Dieser Phase-2B-Arbeitsstand wartet auf manuelle Abnahme.

## Vertrag und bewusst begrenzte Unterstützung

| Fall | Unterstützung |
| --- | --- |
| Exakte Einzelduplikate, unregelmäßige und wechselnde Kadenzen in fortlaufendem CFR-Eingaberaster | VFR-Dateiausgabe mit ursprünglichen PTS; konservative Vorschläge und frei bestätigbare Entscheidungen |
| Regelmäßige Kadenzen der Phase 2A | Bisherige geprüfte CFR-Reparatur weiterhin unverändert verfügbar; zusätzlich VFR-Plan im Inspektor |
| PCM und qualifizierte Quellen ohne Audio | FFV1/Matroska nur bei exakt darstellbaren Original-PTS; alle Audiopakete und decodierten Samples bleiben erhalten |
| H.264, 8 Bit, `yuv420p`/`yuv422p`/`yuv444p`/`gbrp`, AAC-LC, Audio-/Videostart 0 | Verlustfreies H.264 in MP4, AAC unverändert kopiert; jede Ausgabe wird auf Sample-, Paket-, Zeitstempel- und Priming-Identität geprüft. RGB und YUV420 separat getestet; weitere gelistete Pixelraster unterliegen derselben zwingenden Dateiprüfung |
| Unterschiedliche, nur ähnliche oder gezielt verworfene Bewegungsbilder | Ausschließlich ausdrücklich experimentell; sichtbarer Inhalt geht verloren, Zeitpunkte/Ton dürfen sich trotzdem nicht verschieben |
| Längere Standbild-/Ruhephasen, Schnittnähe | Absicht unentscheidbar; standardmäßig behalten. Manuelle Bestätigung exakter Wiederholungen ist möglich |
| VFR-Eingabe, fehlende/ersetzte PTS, Startversatz, Zusatzstreams, wechselnde Formate, HDR/Rotation/Interlace, unqualifizierte Audiocodecs | Analyse/Inspektion, keine technische Reparaturfreigabe. Experimenteller Zugriff übergeht diese Integritätsgrenzen nicht |
| Fehlende Bewegungszustände, Kamerabewegung gegenüber Schnitt/absichtlichem Halten | Nicht sicher aus Bildern ableitbar; keine vorgetäuschte Rekonstruktion und keine RIFE-Interpolation |
| Präzise VFR-Präsentation nach MLT-Reimport | **Nicht qualifiziert:** MLT kann im festen Projektraster ein nachfolgendes Bild vorziehen. Datei-PTS sind korrekt; Frame-Inspektor verwendet direkt Originalbilder und Original-PTS |

Die letzte Grenze ist praktisch nachgewiesen, nicht hypothetisch. Im Qt-Prüffall
wird ein identisches Bild bei Original-PTS `11/30 s` entfernt. Beim Suchen im
25-fps-Projekt kann MLT bereits bei Projektbild 9 das folgende Bewegungsbild
anzeigen. `frame-gui.json` protokolliert diese Abweichungen gesondert und setzt
`mlt_exact_vfr_presentation_supported=false`. Öffnen, Decodieren, Seek und Trim
funktionieren; eine pixel-/zeitidentische VFR-Präsentation im festen MLT-Raster
wird ausdrücklich **nicht** als bestanden behauptet. Kein globaler MLT-Patch
und keine Änderung der früheren RIFE-Rundungskorrekturen. Auch ein späterer
CFR-Export kann zwangsläufig neue Wiederholungen erzeugen.

## Architektur und Zeitrekonstruktion

`framerepair_worker.py` behält den abgenommenen Phase-2A-Pfad. Das eigene Modul
`framerepair_vfr.py` ergänzt `inspect`, `timeline-plan`, `frame-view`,
`vfr-preview` und `vfr-repair`. Beide Skripte sind Qt-Ressourcen; ihre Byte-Hashes,
Quellinhalt, Videostream, Schwelle und FFmpeg/FFprobe-Bytes bestimmen den Cache.
Cacheintegrität wird vor Wiederverwendung geprüft. Die alten Felder `eligible`,
`technical_eligible` und `problems` beschreiben weiterhin ausschließlich den
CFR-Vertrag der Phase 2A; `timeline_eligible` und `timeline_blockers` beschreiben
den getrennten Phase-2B-Vertrag. Dadurch bleibt die ursprüngliche Diagnose
vollständig erhalten, ohne beispielsweise den alten PCM-only-CFR-Vertrag
irrtümlich auf den neuen AAC/MP4-Pfad zu übertragen. Originalanalyse bleibt
vollständiges Decodieren nativer Originalpixel plus separate native PTS und
vollflächige Bewegungs-/Schnittindizien; kein Proxy, Vorschauraster oder
`mpdecimate` als Entscheidungsersatz.

Globale Pixel-IDs zeigen auch später erneut auftauchende identische Bilder.
Kurze identische Läufe zwischen bewegten Bildern erhalten einen konservativen
Entfernungsvorschlag. Läufe über drei Bilder oder ab 0,2 Sekunden gelten als
mögliche Standbilder; Schnittnähe und nur ähnliche Bilder bleiben zunächst
unverändert. Sekundenweise Abschnitte unterscheiden Einzelwiederholungen,
regelmäßige Abstände und Ruhephasen. Identität ist sicher messbar, Absicht und
Fehlerursache nicht. Fehlende Bilder werden nicht aus einem großen Bildwechsel
als erwiesen abgeleitet.

Der separate Plan enthält Quellenhash, Bereich, Vorschläge, individuelle
Behalten-/Entfernen-Entscheidungen und explizit unsichere Entnahmen. Bei jeder
Entnahme wird mit dem **letzten tatsächlich behaltenen Bild** verglichen,
nicht nur mit dem direkten Vorgänger im Original. So wird eine Kette manueller
Entnahmen nicht irrtümlich als pixelidentisch akzeptiert. Erstes und letztes
Originalbild bleiben technische Zeitanker. Bereiche sind halb offen
`[Start, Ende)`; außerhalb bleiben sämtliche Bilder erhalten.

Für `A A B C C D` mit Original-PTS `0,1,2,3,4,5` wird beispielsweise `A B C D`
mit PTS `0,2,3,5` ausgegeben. Die erste A-Präsentation dauert zwei Zeiteinheiten,
C ebenfalls zwei. Kein `setpts=N`, keine gleichmäßige neue Rate, kein `-r`,
keine künstliche Ergänzung von Frames. FFmpeg arbeitet mit `-copyts`, nativer
Encoder-Zeitbasis und `-fps_mode passthrough`. Der Paketfilter `setts` übernimmt
die Dauer bis zum nächsten PTS und erhält am Ende das ursprüngliche deklarierte
Videoende. Bei Matroska entfernt `setpts=PTS:strip_fps=1` ausschließlich das
widersprüchliche nominelle CFR-Dauerfeld; die PTS werden dabei nicht geändert.
Nicht deklarierte Matroska-Paketdauern gelten als implizite Haltezeit bis zum
nächsten PTS bzw. bis zum geprüften Track-Ende. Sie werden im Nachweis als
solche ausgewiesen, statt FFprobes nachträglich geschätzte CFR-Dauern als
native Angaben auszugeben (`+nofillin` bei der Paketprüfung). Explizite
Paketdauern müssen exakt passen; auch Video-Track-Ende und Containerende
müssen exakt mit dem Original übereinstimmen. Brüche bleiben Python-`Fraction`;
Dezimalwerte dienen nur der UI-Eingabe. Geerbte Container-Zeitquantisierung wird
nicht durch ein neu erfundenes Raster ersetzt. Für die endgültige Ausgabe gilt exakte
PTS-Gleichheit, keine Toleranz für neu gerundete Zeitpunkte. FFV1/Matroska kann
nur Millisekunden-Blöcke darstellen: feinere nicht exakt abbildbare Original-PTS
(z. B. aus NUT) werden bereits vor der Reparatur ausdrücklich abgelehnt. Der
bisherige Phase-2A-CFR-Pfad bleibt davon getrennt und unverändert.

Vor Veröffentlichung werden **alle** Ausgabeframes gegen den expliziten Plan,
alle nativen PTS, die monotone Folge, Darstellungsmetadaten, Endlaufzeit,
sämtliche decodierten F64-Audiosamples und sämtliche nativen Audiopakete geprüft.
AAC-Paket-Hashes, PTS/DTS, Paketdauer und Skip-/Discard-/Priming-Seitendaten
müssen identisch bleiben. Danach erneute Originaldatei-Identitätsprüfung.
Fehlerhafte/abgebrochene Ausgaben und eigene Teilberichte werden verworfen;
vorhandene Dateien/Berichte werden nie überschrieben. Die finale Datei wird
per exklusivem Hardlink veröffentlicht. Quellen werden niemals beschrieben.

`*.frames.jsonl` ordnet jeden Ausgabeframe einer Originalposition und Original-PTS
zu, einschließlich tatsächlichem Ausgabe-PTS, Pixelhash und geplanter Haltezeit.
`*.framerepair.json` enthält Analyse, alle Entscheidungen, behaltene/entfernte
Positionen, unsichere Eingriffe, Audioprüfungen und Integritätsnachweise. Der Plan
und die Originalzeitintervalle sind der spätere Anschluss für RIFE; noch kein
Interpolationsaufruf oder RIFE-Parameter.

## Bedienung und Vorschau

Cleanup → FrameRepair → **Bildfolge analysieren** → **Frame-Inspektor / VFR-Reparatur**.
Die virtuelle, scrollbar dargestellte Tabelle enthält Originalindex ab 0,
exakten PTS-Bruch, Bild-ID, Messung, Vorschlag, manuelle Entscheidung und
Sicherheit. Einzelbild vor/zurück, direkter Index und Abschnittsauswahl springen
ohne Neuberechnung. Grund und lokaler Original-/Entwurfsverlauf sind sichtbar.

**Entfernung bestätigen**, **Bild behalten / ablehnen**, lokale Undo/Redo-
Entscheidungen und **Alle Entscheidungen verwerfen** betreffen nur den Entwurf.
Der Projekt-Undo-Verlauf bleibt unverändert. Ein optionaler Zeitbereich
beschränkt die Entnahmen. Für unterschiedliche Bilder ist der experimentelle
Modus erforderlich; vor tatsächlicher Ausgabe/Vorschau erfolgt eine ausdrückliche
Warnung mit Vorgabe Nein. Schwellenänderungen verlangen erneute Analyse; ein
alter Plan wird nicht unter einer anderen Schwelle stillschweigend angewendet.

**Entscheidungen prüfen** berechnet nur Metadaten. **Einzelbildvergleich berechnen**
zeigt Originalbild und das am exakt selben Originalzeitpunkt gehaltene
Variantenbild. Keine MLT-Projektvorschau zur Bildentscheidung. Navigation und
Parameteränderung lösen keine Decodierung aus. Bilder werden quell-/parameter-
gebunden und mit Prüfsummen gecacht. Im Inspector kann jede Verarbeitung
abgebrochen werden; beim Schließen der Werkstatt werden eigene Prozesse beendet.

Unter **Kurzer Testbereich** im Cleanup-Fenster Start, Länge und 360p/540p/720p/
1080p wählen; anschließend im Inspektor **Testbereich berechnen**. Beide kurzen
FFV1-Vorschauen verwenden gemeinsame Originalzeitpunkte und erhalten je ein
Randbild als Zeitanker. Die fünf Vergleichszeitpunkte sind dokumentiert; auch bei mehrfach gehaltenem
gleichem Bild bleiben alle fünf Felder gefüllt. Skalierte Matroska-Testclips
verwenden gemeinsam quantisierte Millisekunden-Zeitpunkte; der direkt aus
Originalframes erstellte Inspektor bleibt für feinere Einzelbildzeitpunkte maßgeblich.
Vorschauen sind stumm; die eigentliche Ausgabedatei erhält verifizierten Ton.
Varianten werden anhand von Bereich, Entscheidungen und Auflösung gecacht und
bei erneutem Aufruf nach Prüfsummenprüfung wiederverwendet. Die positionssynchrone
**Einzelbildansicht** ist die maßgebliche Sichtkontrolle; getrennt im Shotcut-
Player geöffnete Vorschauclips sind wegen des oben genannten MLT-Verhaltens
keine präzise gekoppelte VFR-Doppelwiedergabe. Eine solche Doppelwiedergabe und
eine Mehrvarianten-Verwaltung sind hier nicht implementiert.

Analyse/Encoding werden in eigenen Prozessen seriell und mit begrenzter
Threadzahl durchgeführt; es wird kein Array vollständiger Originalframes
gehalten. Metadaten höchstens 100.000 Frames. Lossless-x264 verwendet
`zerolatency`, um Lookahead-Puffer zu begrenzen. Späte Einzelbilder werden
korrekt durch Decodieren des Präfixes gewonnen; noch kein optimierter Keyframe-
Index. Sehr große unregelmäßige Selektionsausdrücke werden mit der Aufforderung
zu einem kleineren Bereich abgelehnt. Keine Echtzeit-Neuberechnung.

## Prüfbefehle

Alle Medien/GUI-Daten gehören registrierten `Workspace`-Läufen. Pending Review
bleibt mit `manual=True`/`--keep-for-review` erhalten. Interne Testartefakt-
Bereinigung ist ausdrücklich eine andere Funktion als NanoTank Cleanup.

```sh
python3 extensions/tests/framerepair_vfr.py --keep-for-review
python3 extensions/tests/framerepair.py --keep-for-review
python3 extensions/tests/framerepair_gui.py --phase2b --source ORIGINAL.mp4 --image APPIMAGE --keep-for-review
python3 extensions/tests/framerepair_gallery2b.py --reference ABGENOMMENE_30FPS_REFERENZ.mkv
python3 extensions/build/run-cleanup-review.py --phase2b
```

Die neue unabhängige RGB-/PTS-/Audio-Referenzreihe prüft 25/30/50/60 und
24000/1001, 30000/1001, 60000/1001, Einzel-/unregelmäßige/wechselnde Duplikate,
Standbilder, Schnitte, fehlerfreie Bewegung, VFR-Sperre, Schwellen, unsichere
manuelle Entnahmen, AAC RGB und YUV420, einen 60,06-s-Clip mit Tonmarken,
Wiederholbarkeit, Bereiche, veränderte Quellen und absichtlich falsche
Encoder-Ausgabe. Für jede positive Reparatur werden Originalpixel, Zuordnung,
Original-PTS, Dauer, volle Audiosamples, Seek/Trim und erneutes Öffnen geprüft.

Ein zusätzlich aufgezeichneter Unterschied: FFmpegs schneller eingangsseitiger
Seek (`-ss` vor `-i`) kann bei identischen Matroska-/PCM-Audiopaketen infolge
des geänderten Video-Keyframe-Index abweichenden Preroll liefern. Im Prüfstand
wurden bis 320 Samples (6,67 ms) beobachtet; die Grenze im Test ist ein
Originalbild. Vollständig decodierte Audiosamples, native Paketzeitpunkte und
präziser ausgangsseitiger Seek sind identisch. MP4/AAC war auch beim schnellen
Seek sampleidentisch, einschließlich spätem Tonmarker bei 58,98 s. Diese
Preroll-Eigenschaft ist kein geänderter Audiostream, aber für externe schnelle
Seek-/Trim-Verfahren zu berücksichtigen.

Konkrete finale Paketpfade, Prüfsummen und Laufbelege: siehe
[CLEANUP-PHASE-2B-TESTS.md](CLEANUP-PHASE-2B-TESTS.md).
