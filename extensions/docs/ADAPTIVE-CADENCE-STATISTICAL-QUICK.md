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
