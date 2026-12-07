# Adaptive Frame Repair · Phase 3

Copyright (C) 2026 NanoTank.

Basis ist der verifizierte Phase-2-Commit
`4cccf4605b90c64133ffe20983fff214df1568f6`. Die Abschlussberichte der
vorherigen Phasen dokumentieren die Testkorpora und den unveränderten
Phase-2-Detektor. [Phase 1](ADAPTIVE-CADENCE-PHASE-1.md) ·
[Phase 2](ADAPTIVE-CADENCE-PHASE-2.md)

## Gesicherter Zwischenstand der Bildrekonstruktion

Die Entwicklung des Renderers wurde zugunsten der Kadenzerkennung
unterbrochen. Der lokale RIFE-v4.6-Einzelbildtest auf der RTX 4070
erzeugte bei den Faktoren 1/4 und 3/4 die erwarteten Objektzentren x=90
und x=110. Bei T02 FFV1/NUT wurden 12 Bilder und bei T06 H.264/MP4
10 Bilder in den ersten drei Sekunden ersetzt. Der T06-Lauf verwarf
einen Kandidaten anhand der Qualitätsprüfung. Die verifizierten
Ausgaben hatten jeweils alle 599 Bilder, exakte PTS, Bilddauern und
Audiopakete. Der Timestep- und Teilbereichstest liegt lokal unter
`test-work/reports/825fa187341744f9abd5b93237fb6080/`.

Der vollständige zusätzliche VFR-NUT-Transporttest V01 ersetzte 19
Bilder. Der danach getestete VFR-MP4-Clip V02 mit gesetztem BT.709 und
zwei Audiospuren scheiterte am Pixelprüfsummenvergleich der verlustfreien
Ausgabe. Das Werkzeug verweigerte die Veröffentlichung der Zieldatei.
Dieser Befund bleibt für die spätere Rendererphase offen.

## Hypothesenanalyse

Phase 2 nutzt lokale Luminanz- und Strukturähnlichkeit, bei Bedarf
optischen Fluss, native PTS sowie Schnitt- und Ruheindikatoren.
`detect.cadences` wird anschließend aus den bereits bestätigten
Bildpaaren aufgebaut. Es fasst aufeinanderfolgende ähnliche Abstände
zusammen. Ein abweichender Abstand begrenzt den Abschnitt. Es gibt
dort keine eigenständige Vorhersageprüfung in zurückgehaltenen Fenstern.
Die Gitterprüfung in `plan.original_rate` verwendet dieselben
Clipbeobachtungen für Anpassung und Bewertung eines optionalen CFR-Plans.

Der abgesicherte Phase-2-Detektor bleibt erhalten. Der neue CPU-Analysator
wendet auf dieselben dekodierten Beobachtungen ein separates Verfahren an.

1. Pro Frame bleiben PTS, Phase-2-Klassifikation, native Bildgleichheit,
   Luminanz-, SSIM- und Flussindizien, relative Bewegung sowie Schutzgrenzen
   unveränderlich gespeichert. Bildverifikation unterscheidet bestätigte
   Paare, deutlich unterschiedliche bewegte Originale und Unentscheidbares.
2. Verteilte Blöcke werden vorab als Ableitung, Zwischenprüfung oder
   Schlussaudit festgelegt. An jeder Blockgrenze werden fünf Frames
   Kontext ausgespart. Parameter und Phasen werden ausschließlich aus den
   Ableitungsbeobachtungen geschätzt. Regelmäßige ganzzahlige Abstände,
   gebrochene Frameabstände, wiederkehrende Abstandsmotive und periodische
   PTS-Weiten werden als unterschiedliche Modelle ausgedrückt.
3. Die Modellwahl bevorzugt bei vergleichbarer Anpassung die einfachere
   Struktur. Beobachtete Vielfache stützen kürzere mögliche Grundabstände.
   Benachbarte Lückenlängen und langsam wandernde Phasen stützen ein
   rationales Modell. Wiederkehrende Gruppen unterschiedlicher Abstände
   stützen ein Motiv. Bei verteilten PTS-Abständen wird auch ein Modell
   auf der tatsächlichen Zeitachse geprüft.
4. Eine Zwischenprüfung analysiert verfehlte und widersprochene
   Projektionen. Ein wiederholter gleichgerichteter Ein-Frame-Fehler
   bevorzugt Ableitungskandidaten mit passender Verschiebungsrichtung.
   Lokal gehäufte Widersprüche erlauben eine Kombination separat
   abgeleiteter Teilmodelle mit einem Schutzbereich um die geschätzte
   Grenze. Ein einzelner Widerspruch genügt zur Ablehnung nicht. Alle
   Zwischenprüfungen bleiben im Ledger.
5. Zwischenprüfung und Schlussaudit benötigen jeweils mindestens drei
   visuell bestätigte Positionen in mindestens zwei zeitlich getrennten
   Zeitfenstern. Bestätigungsanteil und Abdeckung beobachteter
   Wiederholungen müssen mindestens 82 % beziehungsweise 70 % erreichen.
   Jedes lokale Teilmodell braucht eigene Bestätigung. Nicht überprüfbare
   Vorhersagen werden separat erfasst. Der Evidenzscore ist deskriptiv
   und unkalibriert.
6. Das Schlussaudit wird genau einmal nach einer geeigneten Zwischenprüfung
   geöffnet. Sein Ergebnis beendet die Suche, damit seine Widersprüche
   nicht zur Anpassung eines weiteren Modells dienen. Ohne gerechtfertigten
   Alternativkandidaten oder nach der konfigurierten Zahl von Verfeinerungen
   bleibt die Diagnose ohne Freigabe. Die Voreinstellung erlaubt drei
   Verfeinerungen zusätzlich zur ersten Hypothese.
7. Auch eine bestätigte Hypothese muss jede vorgesehene Position mit den
   Bildmerkmalen einzeln bestätigen. Der native Plan übernimmt danach die
   Phase-2-Qualifikation für Anker und Stillstände. Szenengrenzen und
   eindeutig unterschiedliche Originalbilder sind ausgeschlossen.
   Phase-2-Befunde ohne bestätigte Hypothese bleiben Diagnose. Der
   Analysepfad liest Medien und erzeugt ausschließlich Berichte. Ein eigener
   Planungsschritt erstellt Vorschläge für vorhandene native Slots.

## CLI für reale Clips und persistente Pläne

Vorausgesetzt wird dieselbe lokale Python-Umgebung mit OpenCV, NumPy,
FFmpeg und ffprobe wie für Phase 2.

```bash
tool=extensions/prototypes/adaptive-cadence-phase3/analyze_cadence.py
python3 -B "$tool" analyze /pfad/clip.mp4 --report /tmp/cadence-analysis.json
python3 -B "$tool" plan /pfad/clip.mp4 \
  --analysis /tmp/cadence-analysis.json --output /tmp/cadence-native-plan.json
python3 -B "$tool" validate /pfad/clip.mp4 --plan /tmp/cadence-native-plan.json
python3 -B "$tool" inspect --plan /tmp/cadence-native-plan.json --slot 42
```

`analyze` schreibt nur Analyse-JSON und einen Markdown-Bericht.
`--markdown` setzt den Textberichtspfad und `--max-refinements` die maximale
Zahl späterer Hypothesenverfeinerungen. Der separate Befehl `plan`
überprüft die Analyse mit einem erneuten Nur-Lese-Lauf. Er schreibt
einen Plan mit fehlender Benutzerfreigabe. Mit `--exclude INDEX` lassen
sich technisch vorgeschlagene Slots bei der Planung deaktivieren.
Frameindizes sind nullbasiert.

Das Format `nanotank.cadence.repair-plan` Version 1 enthält einen
SHA-256-basierten Medienbezeichner, Dateigröße, Stream und native
Darstellungseigenschaften, genaue rationale PTS, Displayintervalle und
dekodierte Frame-Dauern. Es enthält die Algorithmusversion und
deren Quellfingerabdruck, Parameter, sämtliche Versuche, Bildverifikation,
Abweichungen und lokale Modelle. Pro Slot sind seine Disposition, der
Ausschlussgrund und gegebenenfalls die Interpolationsanker dokumentiert.
Ein ausgeschlossener Vorschlag bleibt als frühere Entscheidung sichtbar.
Der Ausgabezeitvertrag enthält verpflichtende native Framezahl, Zeitpunkte,
Dauern, Clipgrenzen, Rateklasse, Audiouhr und Schutz der Originalbilder.
Dateinamen und lokale Pfade werden für die Identifikation nicht benötigt.

Der kanonische SHA-256-Siegelwert erkennt Dateiveränderungen. `validate`
bindet den Plan zusätzlich an die tatsächlichen Quellbytes, reproduziert
die Analyse und vergleicht den vollständig neu aufgebauten Plan.
Eine neue Prüfsumme über einen manipulierten Plan genügt damit nicht.
Ein byteidentischer Clip an einem anderen Pfad bleibt verwendbar.
`inspect` prüft das Artefaktsiegel und zeigt einzelne Entscheidungen
mit tatsächlichen PTS und Hypothesenprüfungen. Der Befehl führt keine
Medienprüfung durch. Der Analyse- und Planpfad lädt RIFE nicht. Der
historische Renderer-Einstieg ist in diesem Stand gesperrt.

### Separate Benutzerfreigabe

Die technische Qualifikation eines Slots bleibt ein Vorschlag. Eine
ausdrückliche Auswahl erzeugt ein eigenes Artefakt vom Typ
`nanotank.cadence.repair-approval` Version 1. Die Auswahl ist an den
Quellhash, das Plansiegel, den Ausgabezeitvertrag und die PTS der
ausgewählten Frames gebunden.

```bash
python3 -B "$tool" approve /pfad/clip.mp4 --plan /tmp/cadence-native-plan.json \
  --slot 42 --output /tmp/cadence-approval.json
python3 -B "$tool" validate-approval /pfad/clip.mp4 \
  --plan /tmp/cadence-native-plan.json --approval /tmp/cadence-approval.json
```

Der Frameindex im Beispiel muss aus den vorgeschlagenen Slots des
eigenen Plans stammen. `--slot` ist wiederholbar. `--all-proposed`
wählt ausdrücklich alle verbleibenden Vorschläge. `--none` speichert
eine deaktivierte Auswahl in einer neuen Datei. Ein späterer Auftrag
wählt genau das gewünschte Freigabeartefakt. Vorherige Dateien bleiben
zur Nachvollziehbarkeit und erneuten Auswahl bestehen. Vorschau und
spätere manuelle Auswahl können den unveränderten Plan samt exakten
Ankerindizes verwenden.

Die Freigabe und ihre Validierung führen erneut die Quellen- und
Planprüfung durch. Sie schreiben ausschließlich Metadaten.
Die Integritätssiegel sind Inhaltsprüfsummen und dienen keiner
Identitätsbeglaubigung. Ein späterer Renderer muss Quelle, Plan und
gewähltes Freigabeartefakt prüfen und darf ausschließlich die darin
ausgewählten Slots verarbeiten. Die aktuelle CLI bietet dafür noch
keinen Renderbefehl. Die ursprüngliche Zeitachse und der Schutz der
Quelldatei gehören zum gespeicherten Vertrag.

Den Medienvergleich führt
`python3 -B extensions/tests/adaptive_cadence_hypotheses.py` aus.
`--suite phase1|holdout|focused` grenzt die Auswahl ein. Das Werkzeug
vergleicht Phase 3 mit dem originalen Phase-2-Analyseeinstieg und prüft
den Quellhash beider Pfade gegen das Testmanifest.

## Validierung der Kadenzerkennung

56 Kodierungen wurden auf dem unveränderten Quellvideo mit beiden
Analysepfaden geprüft. T sind die Phase-1-Clips in drei Kodierungen,
H die unabhängigen Phase-2-Clips in drei Kodierungen und P die
hypothesenspezifischen Medien in FFV1 und niedrigbitratigem H.264.
Die analytische Ground Truth wurde jeweils erst nach beiden Analysen
eingelesen. Die ausgegebenen Pläne wurden mit allen nativen PTS und
Dauern der Phase-2-Baseline sowie dem Eingabehash verglichen.

Die Zellen zeigen **Treffer / Fehlalarme / übersehen**. In dieser
Matrix waren die Phase-3-Gesamtdiagnosen identisch mit den
Phase-2-Diagnosen. Die zusätzliche Hypothesen- und Bildprüfung
liefert eine strengere Freigabe und ihre nachvollziehbare Begründung.

| Serie | Codec | Bestätigte Modelle | Phase 2 Diagnose | Phase 3 Bildprüfung | Phase 2 Freigabe | Phase 3 Freigabe |
| --- | --- | --- | --- | --- | --- | --- |
| T01–T08 | FFV1 | 2 | 543 / 0 / 23 | 173 / 0 / 393 | 511 / 0 / 55 | 172 / 0 / 394 |
| T01–T08 | H.264 hoch | 2 | 530 / 0 / 36 | 150 / 0 / 416 | 499 / 0 / 67 | 150 / 0 / 416 |
| T01–T08 | H.264 niedrig | 2 | 524 / 2 / 42 | 168 / 0 / 398 | 493 / 0 / 73 | 167 / 0 / 399 |
| H01–H04 | FFV1 | 0 | 67 / 2 / 9 | 0 / 0 / 76 | 58 / 0 / 18 | 0 / 0 / 76 |
| H01–H04 | H.264 hoch | 0 | 67 / 2 / 9 | 0 / 0 / 76 | 58 / 0 / 18 | 0 / 0 / 76 |
| H01–H04 | H.264 niedrig | 0 | 67 / 2 / 9 | 0 / 0 / 76 | 61 / 0 / 15 | 0 / 0 / 76 |
| P01–P10 | FFV1 | 6 | 579 / 0 / 68 | 510 / 0 / 137 | 572 / 0 / 75 | 507 / 0 / 140 |
| P01–P10 | H.264 niedrig | 6 | 577 / 0 / 70 | 508 / 0 / 139 | 571 / 0 / 76 | 506 / 0 / 141 |

In keinem der 56 Fälle wurde ein intaktes Original oder eine
natürliche Wiederholung zur Reparatur freigegeben. Kein Auftrag
überspannt einen annotierten Schnitt. Auch die Phase-2-Freigaben
hatten in diesen Daten keine falschen Treffer. Die strengere Freigabe
sank von 2.823 auf 1.502 Slots. Alle 177 früheren Freigaben in H bleiben
im neuen Modus Diagnose. Die unabhängige Prüfung belegt die zusätzliche Freigabebedingung.
Die beobachtete Zahl falscher Freigaben blieb in beiden Verfahren
null. Ein numerischer Gewinn an Erkennungstreffern ist in diesem
Korpus nicht nachgewiesen.

### Gezielte Fälle

| Fall | Aufbau | Künstliche Kopien je Codec | Bestätigtes Modell | Freigaben FFV1 / H.264 niedrig |
| --- | --- | --- | --- | --- |
| P01 | 7 Frames mit Einzelausfall und Zusatzwiederholung | 78 | integer | 76 / 76 |
| P02 | Lückenfolge 4, 7, 5 | 102 | pattern | 101 / 100 |
| P03 | Gebrochener Abstand 31/7 | 122 | fractional | 119 / 119 |
| P04 | 7 Frames mit Phasenwechsel | 77 | integer → integer | 73 / 73 |
| P05 | Periodische PTS auf unregelmäßiger Framefolge | 71 | time → time | 65 / 65 |
| P06 | Nichtperiodische Fehler | 59 | no_initial_hypothesis | 0 / 0 |
| P07 | Intaktes CFR und natürliche periodische Bewegung | 0 | no_initial_hypothesis | 0 / 0 |
| P08 | Intaktes VFR | 0 | no_initial_hypothesis | 0 / 0 |
| P09 | Künstliche Kopien in visuell statischem Material | 59 | no_initial_hypothesis | 0 / 0 |
| P10 | Lokaler Wechsel von 8 auf 6 Frames | 79 | integer → integer | 73 / 73 |

P01 bestätigt Periode 7 auch mit einer klaren Widerlegung im
Schlussaudit. Frame 157 bei PTS 157/30 s wurde vorhergesagt, anhand
seines Bildes widerlegt und aus dem Plan ausgeschlossen. Dieser Verlauf
ist im Ledger für beide Kodierungen nachweisbar. Der Zusatzbefund
außerhalb der Kadenz bleibt Diagnose.

P04 findet die beiden Modulo-7-Phasen 3 und 6. P10 bestätigt zwei
lokale Perioden von 8 und 6 Frames. Die Übergangszonen sind nur
eingrenzbar. Die Modellgrenzen werden als geschätzte Abschnitte
berichtet. In P05 besteht eine Kombination zweier lokaler
Zeitmodelle. Beide schätzen ungefähr 0,270 s. Der synthetische
Generator verwendet durchgehend 0,270 s. Das Beispiel zeigt
die begrenzte Identifizierbarkeit von Zeitphase und lokaler
Modelldrift bei unregelmäßiger Abtastung.

P06, P07, P08 und P09 liefern keine Aufträge. Auch die zwei
beabsichtigten Einzelwiederholungen in H04 bleiben bei allen
Kodierungen ohne Freigabe. Die Phase-2-Diagnose zählt sie weiterhin
als Verdachtspositionen.

### Vorhersage auf zuvor ungesehenen Positionen

Die folgenden Zahlen messen die Projektion **vor** ihrer Bildprüfung
im versiegelten Schlussaudit. Fehlprojektionen in natürlichen Holds
zählen in der Ground Truth als Fehler. Die Bildprüfung kann solche
Positionen als nicht überprüfbar kennzeichnen und beibehalten.

| Serie | Schlussaudits | Treffer / Fehlprognosen / übersehen | Precision Projektion | Recall Projektion | Nicht bildbestätigte Gesamtprojektionen |
| --- | --- | --- | --- | --- | --- |
| T01–T08 | 6 | 102 / 27 / 0 | 79,07 % | 100,00 % | 166 |
| H01–H04 | 0 | 0 / 0 / 0 | – | – | 0 |
| P01–P10 | 12 | 210 / 8 / 2 | 96,33 % | 99,06 % | 66 |

Unter den 232 nicht bildbestätigten Gesamtprojektionen waren
40 eindeutig verschiedene Bilder und
192 nicht überprüfbare Positionen. Sie blieben alle
außerhalb der freigegebenen Reparaturslots.

Kein H-Clip erreichte die unabhängige Schlussprüfung. Bei H02
und H03 reichten die lokalen Muster im hier verwendeten
Prüffenstervertrag für keine globale Freigabe. Die Methode kann
auch auf realen kurzen Clips, in langen Holds und bei seltenen
Wiederholungen früh abbrechen. Die Suche prüft kleine Motivlängen
und wenige durch Beobachtungen gebundene Alternativen. Sie kann
subtile Änderungen und lange Motive daher übersehen. Visuell
gleichartige absichtliche und künstliche Wiederholungen bleiben
grundsätzlich nicht immer unterscheidbar.

### Laufzeit und Prüfnachweise

Die CPU-Messung lief auf dem Ryzen 9 7950X mit FFmpeg 8.0.1
und OpenCV 5.1.0. Wall-Time enthält Decoding, Detektor und
Berichtsausgabe. Die Läufe überlappten teilweise. Die Vorhersage
arbeitet auf den Bildmerkmalen aus dem CPU-Scan, ohne RIFE.
RSS bezeichnet den größten Einzelprozesswert über die Serie.

| Serie | Methode | Wall-Median s | Wall-Spanne s | RSS max. MiB |
| --- | --- | --- | --- | --- |
| T01–T08 | phase2 | 2,40 | 1,74–3,63 | 124,79 |
| T01–T08 | phase3 | 2,65 | 1,72–5,44 | 124,82 |
| H01–H04 | phase2 | 1,11 | 0,90–1,73 | 126,59 |
| H01–H04 | phase3 | 1,08 | 0,95–1,77 | 127,36 |
| P01–P10 | phase2 | 0,93 | 0,55–1,05 | 74,75 |
| P01–P10 | phase3 | 1,07 | 0,62–2,02 | 74,38 |

Der zusätzliche T02-Test mit `--max-refinements 0` protokolliert
genau einen Versuch und verweigert den Plan. Die reinen Modelltests
prüfen vier Familien, unveränderte Ableitung bei Manipulation zurückgehaltener
Beobachtungen, Einzelwiderspruch, geschützte Holds, lokale Verfeinerung,
Ledger-Erhalt und Abbruch nach widersprochenem Schlussaudit.

| Nachweis | Lokaler Bericht unter `test-work/reports/` |
| --- | --- |
| T01–T08 | `b98bb93ee0414ec68655dd3b0bf3458d/00-results.json` |
| H01–H04 | `e85dd0018be648369c47cc2ee1df82de/00-results.json` |
| P01–P10 | `2d95b3441a1844c1bb6ffdfeeb5dfa47/00-results.json` |
| Begrenzung auf einen Versuch | `ed04af3b15ed43adb46f2dd2b89e3b13/00-results.json` |

In den ersten T02-Integrationstests fehlte zunächst ein geeignetes
Modell und später blieb die Episode an der Verfeinerungsgrenze hängen.
Die Phasendrift über Ableitungsfenster wurde als Evidenz ergänzt und
die Richtung wiederkehrender Widersprüche berücksichtigt. Danach
bestand T02 die unabhängige Prüfung. Der bekannte Rendererfehler V02
bleibt offen. Die Validierung beschreibt synthetisches Material.
Reale Clips können jetzt mit dem reinen Analysemodus abgenommen werden.

### Entwicklungs-Snapshots

Branch `feature/adaptive-cadence-phase3`. Die folgenden Snapshots
wurden auf dem SSH-Origin gepusht und anhand ihrer Remote-Ref verifiziert.

| Teilphase | Commit |
| --- | --- |
| Gesicherter Renderer-Zwischenstand | `59a1874616877a266461680cce2a13435ceb8b03` |
| Evidenz und Hypothesenmodell | `e0bc1be7d6c1db50d0a5a77d4777e8674d01d9d2` |
| Initiale Ableitung | `1b4fed998b7e97c7e92458e505b90b2526c541a9` |
| Widerspruchsanalyse und Verfeinerung | `5e347534eb7d984b160acde7361e490597a150b4` |
| Unabhängige Validierung | `06212a1c` |
| Entscheidungsprotokoll und CLI | `c0ae8c57f4219141a9f962a503a474093d6a7f9d` |

### Prüfung des persistenten Planformats

Der CLI-Vertragstest mit T02 und T04 prüft die Trennung von Analyse und
Planung, Wiederladen, byteidentische Quellen an neuem Pfad, falsche Quellen,
Slot-Inspektion, Ausschlüsse, Dateikollisionen sowie Manipulation von
Analyse und Plan mit neu berechnetem Siegel. Er prüft außerdem das
Sicherheitsverhalten des zurückgestellten Renderer-Einstiegs und den
unveränderten VFR-Plan. Der erste JSON-Rundlauf scheiterte an der
Sortierung numerischer Ledger-Schlüssel. Nach Normalisierung auf
JSON-Schlüssel bestand der Vertragstest. Lokaler Nachweis
`test-work/reports/d6596308cff54458b0f306eeff0f372f/contract.json`.


### Regression nach der Trennung der Planungsstufen

Die 56 Medienvergleiche wurden mit dem getrennten Analyse- und Planformat
erneut ausgeführt. Bestätigte Modelle, projektierte Schlussaudits,
Phase-2-Befunde, Freigabeindizes und Abbruchentscheidungen waren in allen
Fällen identisch mit der vorherigen Matrix. Die Vergleichsläufe stehen
unter `test-work/reports/`.

| Korpus | Regeneration des Plans aus der separaten Analyse |
| --- | --- |
| T01–T08 | `cf61ce05d4a744d2b7c4707940dad781/00-results.json` |
| H01–H04 | `faf2064b1c564a40a6e9aa4a4507bdd9/00-results.json` |
| P01–P10 | `f877a322386949d4b8fd5e52e9043c98/00-results.json` |

Die Medianwerte des getrennten Analysebefehls einschließlich nativer
Metadaten und JSON-Siegel betragen 3,39 s, 1,44 s und 1,11 s. Die
separate Quellenprüfung bei Planung oder Freigabe enthält eine
erneute Nur-Lese-Analyse. Die vorherige Wall-Time-Tabelle bezieht sich
auf den davor verifizierten CLI-Stand.

Das persistente Planformat wurde in `708c6a1590b67b7510829dff5d6d1c3eaa578de4`
gesichert und auf `origin/feature/adaptive-cadence-phase3` verifiziert.
Der erste Commitversuch wurde durch die Leerzeilenprüfung abgebrochen.
Der korrigierte Stand bestand den CLI-Vertragstest und den folgenden
Push.

Der Freigabevertragstest prüft die ausdrückliche Auswahl einzelner
Slots, die erforderliche Auswahloption, die Bindung an Quelle und
Plan, Deaktivierung und erneute Auswahl. Er prüft sämtliche
verbleibenden Slots eines Plans mit Ausschlüssen, die Ablehnung eines
intakten Frames und eines neu versiegelten manipulierten Datensatzes.
Der Quellhash und die vorherigen Plan- und Freigabedateien blieben
unverändert. Lokaler Nachweis
`test-work/reports/023513acd2144997baea7b754b4d2e49/contract.json`.
