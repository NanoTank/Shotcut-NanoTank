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
   visuell bestätigte Positionen in mindestens zwei räumlich getrennten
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
   Analysepfad liest Medien und erzeugt ausschließlich Berichte und
   gegebenenfalls einen Plan für vorhandene native Slots.

## CLI für reale Clips

Vorausgesetzt wird dieselbe lokale Python-Umgebung mit OpenCV, NumPy,
FFmpeg und ffprobe wie für Phase 2.

```bash
python3 -B extensions/prototypes/adaptive-cadence-phase3/analyze_cadence.py \
  /pfad/clip.mp4 --report /tmp/cadence-analysis.json \
  --plan /tmp/cadence-native-plan.json --max-refinements 3
```

Der Befehl erzeugt zusätzlich `cadence-analysis.md`. `--markdown`
legt den Pfad explizit fest. Die JSON-Datei enthält Beobachtungen,
Ableitungsfenster, Projektionen, einzelne Widersprüche samt PTS, die
Diagnose der nächsten Hypothese und den unveränderten Quellhash. Der
optionale native Plan hält Framezahl, Quell-PTS und Dauern fest. Der
Analysepfad hat keine RIFE- oder Rendererabhängigkeit.

Den Medienvergleich führt
`python3 -B extensions/tests/adaptive_cadence_hypotheses.py` aus.
`--suite phase1|holdout|focused` grenzt die Auswahl ein. Das Werkzeug
vergleicht Phase 3 mit dem originalen Phase-2-Analyseeinstieg und prüft
den Quellhash beider Pfade gegen das Testmanifest.
