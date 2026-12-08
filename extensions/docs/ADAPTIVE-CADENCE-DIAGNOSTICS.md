# Lokale Kadenzdiagnose

Copyright (C) 2026 NanoTank.

## Start

Unter Linux x86_64 im Projektordner ausführen.

```bash
./out/NanoTank-Kadenzdiagnose/start.sh
```

Der Starter verwendet das beim Ausliefern festgelegte Shotcut-AppImage
neben dem Diagnoseordner und prüft dessen SHA-256. Er entpackt die Laufzeit
für die Sitzung in einen temporären Ordner und entfernt sie beim regulären
Beenden. Beim gezielten Entpacken werden vorübergehend rund 0,88 GB
benötigt. Python, Tk, NumPy, OpenCV, FFmpeg und FFprobe stammen aus dem
vorhandenen Paket. Die Linux-Desktop-Sitzung stellt X11 beziehungsweise
XWayland und `libseccomp.so.2` bereit. Der lokal ausgelieferte Starter
verwendet `out/Shotcut-NanoTank.AppImage`.

## Bedienung

1. **Videodatei auswählen…** öffnet die Datei ausschließlich für diese Sitzung.
2. **Analyse starten** untersucht standardmäßig 240 aufeinanderfolgende
   native Videoframes. Optional sind ein Start in Sekunden ab Videobeginn,
   2 bis 1200 Frames je Stichprobe, bis zu fünf verteilte Stichproben und
   eine Periode von 2 bis 30 einstellbar. Bei kurzen Dateien kann eine
   Stichprobe weniger verfügbare Frames enthalten.
3. Das Diagramm zeigt den Luminanzunterschied zum jeweils vorherigen Frame.
   Bei manueller Periode kennzeichnen Farben den Frameindex modulo Periode.
   Eine Tabellenzeile zeigt die Messwerte und die bisherige Begründung.
4. **Bericht einsehen…** öffnet das vollständige JSON vor der Weitergabe.
   **JSON speichern…** schreibt den vollständigen Bericht.
   **CSV speichern…** schreibt die Bildpaartabelle. Für beide Formate wird
   einzeln ein neuer Zielname gewählt. **Abbrechen** verwirft den laufenden
   Messlauf.

## Inhalt und Auswertung

Das JSON enthält die Auflösung, den Codec, das Pixelformat, die deklarierte
und mittlere Framerate als Bruch sowie Hinweise auf CFR oder VFR aus den
beobachteten PTS. Jeder abgeleitete Frameindex und Präsentationszeitpunkt
beginnt relativ zur eigenen Stichprobe. Die Quelldauer und die absoluten
Stichprobenpositionen stehen nicht im Bericht.

Die Bildpaartabelle enthält den mittleren absoluten Luminanzunterschied
in 8-Bit-Stufen, denselben Wert geteilt durch 255, das Verhältnis zum Median
der benachbarten Paare, mittlere und maximale optische Flussstärke in Pixeln
des Messrasters sowie den mittleren SSIM. Die bisherige Klassifizierung wird
mit ihrer Begründung, ihren Messgrößen und maßgeblichen Schwellen protokolliert.
Ein leerer Messwert steht für beispielsweise fehlende Bewegungsevidenz oder
eine Division durch null. JSON verwendet dafür `null`, CSV ein leeres Feld.

Die Periodenstatistik wertet die normierte Luminanzdifferenz unabhängig von den
Entscheidungen der bisherigen Kadenzerkennung aus. Sie enthält Mittelwert,
Median, Standardabweichung, Quantile, gemeinsame Histogrammgrenzen und deren
Häufigkeiten je Phase, das Medianverhältnis zu den übrigen Phasen und die
Pearson-Autokorrelation für überlappende Reihen. Alle Phasen für Perioden 2 bis
12 und die optionale Vorgabe werden verglichen. Auch zwei ungleiche Abstände
innerhalb eines Zyklus werden geprüft. Die relative Trennung der Phasen und
ihre Autokorrelation liefern die Hinweise. Das Ergebnis setzt keine
Pixelgleichheit voraus. Mehrere Stichproben liefern Hinweise für eine
durchgängige Kadenz. Der Bericht zählt dafür die unterstützenden Fenster je
Periode beziehungsweise Abstandspaar. Phasennummern beziehen sich auf die
jeweils eigene Stichprobe. Shotcut verwendet dieselbe statistische Auswertung
mit absoluten nativen Framepositionen. Details stehen in der
[Dokumentation zur Schnellprüfung](ADAPTIVE-CADENCE-STATISTICAL-QUICK.md).

## Datenschutz

Nur der Benutzer wählt und analysiert private Videos. Die Videodatei wird
lesend geöffnet. FFmpeg erhält ausschließlich den offenen Dateideskriptor,
ausgewählte Containerformate und den Videostream. Die Oberfläche erlaubt
Unix-Sockets für die lokale Anzeige. Beim Analyseprozess und seinen
Kindprozessen sind Sockets gesperrt. Die Anwendung bricht ab, wenn die
Linux-Prozessisolierung nicht eingerichtet werden kann.

Bilder bleiben in Arbeitsspeicher und Prozess-Pipes. Die Anwendung zeigt keine
Bilder, erzeugt keine Mediendateien oder Vorschauen und dekodiert keinen Ton.
Das JSON und CSV enthalten nur freigegebene skalare Werte, feste
Klassifizierungskennungen und technische Streamfelder. Dateinamen, Pfade,
Prüfsummen, Tags und Bilddaten werden nicht exportiert.
Der Benutzer prüft und teilt die Berichte selbst.

## Reproduktion und Nachweise

Für die Reproduktion wird aus dem Checkout ein neuer Auslieferungsordner
neben einem AppImage mit versionsgebundenem Dateinamen angelegt.

```bash
python3 -B extensions/tools/cadence-diagnostics/stage.py out/NanoTank-Kadenzdiagnose \
  --image "$image"
python3 -B extensions/tests/cadence_diagnostics.py \
  --image "$image" \
  --tool out/NanoTank-Kadenzdiagnose --gui
```

Bei der ursprünglichen Auslieferung mit `8e97bbdb` prüften zwei kontrollierte
Medienfälle 1200 native Frames, drei verteilte
Fenster, CFR-Zeitpunkte und native VFR-Zeitpunkte in H.264. Skalartests
prüften eine gemeinsame Periode 2, alternierende Abstände 3/4 und eine
konstante Reihe ohne Periodenhinweis. Der KDE-Test prüfte den ausgelieferten
Starter, Abbruch während der Analyse, erneuten Start, Phasenfarben,
Berichtsvorschau, JSON, CSV und Schutz vor Überschreiben des Originals.
Die Prüfungen für blockierte Sockets und Wiedergabelisten,
fehlende private Testkennungen im Bericht und unveränderte Quellbytes
bestanden. Es wurden ausschließlich selbst erzeugte Prüfdateien verwendet.

Der kompakte Prüfbericht steht unter
`test-work/reports/a09e2b936137439e98688015ce7cbcaf/checks.json`.

Die abschließende Projektbereinigung reduzierte die Belegung von
6.455.918.592 auf 3.635.957.760 Byte. Die Reduktion betrug
2.819.960.832 Byte. Gelöscht wurden diagnostizierte, reproduzierbare
Prüfumgebungen und die vor dem Auftrag zur Offline-Diagnose verwendete
Versuchslaufzeit. Erfolgreiche Läufe räumen die temporäre Laufzeit und
Prüfmedien über die Test-Registry ab. Der Arbeitsbaum für die Fortsetzung
umfasst rund 106 MB Quellcode und Prüfnachweise. Die Auslieferung umfasst
118.784 belegte Byte und verwendet das bereits vorhandene AppImage mit
375.099.392 belegten Byte. Die vorher zur Abnahme erhaltenen Pakete blieben
bei dieser Auslieferung für ihre gesonderte Abnahme erhalten.
