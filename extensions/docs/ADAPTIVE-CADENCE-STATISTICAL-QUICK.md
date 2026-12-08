# Adaptive Frame Repair · Statistische Schnellanalyse

Copyright (C) 2026 NanoTank.

Für einen visuell überprüften 2160p60-AV1-Clip meldete die Offline-Diagnose
Periode 2 in drei Fenstern zu je 240 nativen Frames. Die Medianverhältnisse
betrugen 11,5 / 136,1 / 56,9. An 347 von 355 überprüfbaren erwarteten
Positionen war der Unterschied kleiner als bei beiden unmittelbaren
Nachbarn. Shotcut 8e97bbdb wertete insgesamt 240 Frames in 11,19 s aus
und fand keine belastbare Kadenz. Diese Zahlen sind NanoTanks übermittelte
Zusammenfassung. Private Videos und Rohdaten wurden für die Integration
und ihre Tests nicht geöffnet.

Shotcut und die Offline-Diagnose verwenden dieselbe Auswertung der
Luminanzdifferenzen auf dem 320 Pixel breiten Analyseraster. Die Mediane
je Phase, ihre relative Trennung und die Autokorrelation bestimmen die
Rangfolge. Es gelten weiterhin mindestens drei Paare je Phase, eine
Autokorrelation von 0,25 und ein Phasenkontrast von 0,20. Automatisch
werden Perioden 2 bis 12 sowie zwei ungleiche Abstände innerhalb dieser
Perioden betrachtet. Eine manuelle Vorgabe kann weitere Perioden und
Abstandsfolgen einbeziehen.

Die erste Stichprobe umfasst standardmäßig 240 zusammenhängende native
Frames. Kurze Quellen reservieren einen Teil der verfügbaren Frames für
die unabhängigen Prüfungen. Die Prüfung umfasst im üblichen Fall zwei
weitere getrennte Fenster mit je 120 Frames. Bis zu zwei zusätzliche
Fenster ersetzen Stichproben mit zu wenig Bewegung oder ohne
auswertbare Periodizität. Das 90. Perzentil der mittleren
Luminanzdifferenz muss mindestens 0,05 auf der 8-Bit-Skala erreichen.
Bis zu drei begründete Hypothesen werden anhand der unabhängigen
Fenster geprüft. Die Stichproben desselben Laufs werden dafür
wiederverwendet.

Zeitstempel relativ zum nativen Streambeginn liefern den absoluten
Frameindex. Die Zuordnung setzt ein messbar konsistentes Frameraster
voraus und erlaubt die Rundung auf der Container-Zeitbasis. Maßgeblich
für die Phase ist die Position des zweiten Frames eines Paars.
Abweichende Phasen oder Perioden widerlegen eine Hypothese. Die
Schnellanalyse setzt eine durchgehende Kadenz voraus. Bei fehlendem
Frameraster oder schwankender Phasenlage bleibt die Schnellschätzung
offen.

Die Schnellprüfung benötigt weder native Bildprüfsummen noch
Einzelbildklassifizierung, SSIM oder optischen Fluss. Sie zeigt die
Anzahl stützender Prüffenster und in den Details Phasenkontrast und
Autokorrelation. **Vollständig verifizieren** ist der eigene Schritt
für konkrete native Wiederholungspositionen. Dessen Ergebnis trägt
weiterhin Reparaturplan und Freigabe.

## Test-AppImage

| Merkmal | Wert |
|---|---|
| Datei | `out/Shotcut-NanoTank-30dc582f-x86_64.AppImage` |
| Quellcommit | `30dc582f` |
| SHA-256 | `e1b15bad3ecdbcc2cee7b47fe698196ab1d75505c4ba27ecf5a264277e66df66` |
| Dateigröße | 371.816.952 Bytes |

Der Paketquellstand basiert auf `8e97bbdb` und schließt
`8ec572f5` mit Timeline-Performance Phase 2 ein. Die Paketprüfung
verglich die eingebettete Shotcut-Binärdatei mit dem SDK-Build und
prüfte das gepinnte MLT-Overlay, 643 Ausgabeframes, die native Framewahl
204/205 und identisches PCM für beide Pitch-Modi.

| Prüfung | Ergebnis |
|---|---|
| Statistischer Skalartest | 240 ruhige Startframes übersprungen, absolute Phase 1 über gerade und ungerade Fensterstarts bestätigt. Wiederholungspaare hatten eine Luminanzdifferenz größer als null. |
| Gezielte CLI-Regression | Erzeugter 1080p60-AV1-Clip mit erwarteter Periode und Phase in 0,79 s. Statischer Clip und Phasenwechsel ohne globale Diagnose. |
| GUI im Test-AppImage | 2160p60 H.264. Erste Hypothese nach 0,83 s, sichtbares Ergebnis nach 1,43 s. 480 Frames in drei Fenstern. Periode 2, Phase 1, geschätzte 30 fps. |
| Falsche manuelle Vorgabe | Periode 6 in der unabhängigen Prüfung widerlegt, anschließend Periode 2 bestätigt. |
| Separater GUI-Ablauf | Vollprüfung und Plan mit 76 Vorschlägen. Eine native Position ausdrücklich freigegeben. |
| SDK-CTest | 11 von 11 bestanden. |
| Offline-Diagnosestarter | Start mit verifizierter Laufzeit des neuen AppImages und Aufräumen beim Schließen geprüft. |

Die oben aufgeführten automatisierten Medienprüfungen verwendeten
erzeugte Dateien.

Die kompakten Nachweise liegen unter `test-work/reports/`. CLI
`674b926f118c491b8a760b0841125c47`, GUI
`fddd6439711d454aa2e175c3548a24ed`, MLT-Paket
`d2a05adccf22466fa5a33859138b5160`, Starter
`9dce572c9e754010a2146748102a52c0` sowie SDK und Bereinigung
`cadence-statistical-delivery/`.

## Speicherbilanz

| Messpunkt | Belegte Bytes |
|---|---:|
| Projekt vor der abschließenden Bereinigung | 6.446.530.560 |
| Projekt nach der Bereinigung | 3.113.635.840 |
| Freigegebener Speicher im Projekt | 3.332.894.720 |

Entfernt wurden der SDK-Build, die temporäre Installation, die
reproduzierbaren Paketeingaben, fünf freigegebene registrierte Prüfläufe
und die abgelösten Test-AppImages `513bb351`, `22d606ce` und
`8e97bbdb`. Der Diagnoseordner ist dem neuen Test-AppImage zugeordnet.
Das produktive AppImage mit der abgenommenen Audio-Exportoberfläche
`be5df469` belegt 265.617.408 Bytes. Das neue Test-AppImage belegt
371.822.592 Bytes und bleibt bis zur manuellen Abnahme erhalten.
Vorhandene Git-Checkouts sowie registrierte Fehlerdiagnosen und
manuelle Prüfläufe bleiben für deren Entwicklung und Abnahme verfügbar.

## Manuelle Abnahme und produktives AppImage

NanoTank hat die 2er-Kadenz im kumulativen Test-AppImage `30dc582f`
manuell abgenommen und den vollständigen Integrationsstand ausdrücklich
für die Übernahme nach `main` per Fast-Forward freigegeben. Weitere
Kadenzen werden bei konkretem praktischem Bedarf geprüft.

Das abgenommene Paket wurde zu `out/Shotcut-NanoTank.AppImage` umbenannt.
Die SHA-256-Prüfung vor und nach der Umbenennung ergab
`e1b15bad3ecdbcc2cee7b47fe698196ab1d75505c4ba27ecf5a264277e66df66`.
Paketinhalt und Paketversion entsprechen dem abgenommenen Build. Prüfsumme
und Buildmanifest liegen neben dem Produktivpaket. Der lokale Diagnosestarter
verwendet dessen Dateinamen und dieselbe Prüfsumme.

| Speicherbilanz der Abnahme | Belegte Bytes |
|---|---:|
| Projekt vor der Bereinigung | 3.113.746.432 |
| Projekt nach der Bereinigung | 2.796.232.704 |
| Freigegebener Speicher im Projekt | 317.513.728 |

Die Bereinigung entfernte das abgelöste AppImage `be5df469`, überholte
Paketbegleitdateien und die reproduzierbaren SDK-Reste der Audio-Export-Abnahme.
Das produktive AppImage belegt 371.822.592 Bytes. Git-Checkouts,
kompakte Prüfnachweise und geschützte manuelle Prüfläufe bleiben erhalten.
Das Bereinigungsprotokoll liegt unter
`test-work/reports/cadence-main-acceptance/`.
