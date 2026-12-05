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
