# FrameRepair Phase 2A – manuelle Sichtabnahmegalerie

Copyright (C) 2026 NanoTank.

Nur Testmedien und Prüfdokumentation erstellt. Keine Anwendungsfunktion,
kein Phase-1-Code, keine produktive Installation oder Einstellungen verändert.
Kein Commit, Push, Merge oder Release. Die Quellen der Test-AppImage bleiben
bytegleich zum Quellmanifest d227c43851b46bc9880a53e2908747475210922eb63d44bfe052bbde916014cd.

## Galerie

Registrierter manueller Prüfstand (bis zur ausdrücklichen Abnahme erhalten):
`test-work/framerepair/acceptance-gallery-8_vnj__x/`.

- `index.html`: kleine Übersicht mit stummen, bereits vierfach verlangsamten MP4-Sichtvorschauen.
- `README.md`: Anleitung für native Einzelbildkontrolle, erwartete Nummernfolgen und Dateiliste.
- `results.json`, `commands.json`, `SHA256SUMS.txt`, `generate.py`: Messwerte, nachvollziehbare Erzeugung und Integritätsnachweise.
- Zentraler Prüfbericht: `test-work/reports/86bec0bca91f482dae487f9df1684b31/`.

Alle eigentlichen Testvideos: 640×360, sechs Sekunden, FFV1/Matroska,
PCM S16LE Mono 48 kHz (288000 Samples). Kontinuierliche Testmusterbewegung,
weiße wandernde Kugel, große Bewegungsbildnummer und gelbe TAKT-/Tonmarke zu
Beginn jeder vollen Sekunde. Zähler wurde vor Duplikation eingebrannt:
wiederholte Bilder sind einschließlich ihrer Nummer exakt identisch.

| Ordner | Original | Unabhängige Sollreferenz | Erwartung |
|---|---|---|---|
| `01_60_zu_30/` | `01_original.mkv`, 360 Frames/60 fps | `02_erwartet.mkv`, 180 Frames/30 fps | 180 redundante Frames; Nummer jeweils zweimal, dann im Soll pro Schritt neu |
| `02_50_zu_25/` | `01_original.mkv`, 300 Frames/50 fps | `02_erwartet.mkv`, 150 Frames/25 fps | 150 redundante Frames; Nummer jeweils zweimal, dann im Soll pro Schritt neu |
| `03_30_zu_24/` | `01_original.mkv`, 180 Frames/30 fps | `02_erwartet.mkv`, 144 Frames/24 fps | 36 Wiederholungen, Phase 3 je Fünferblock; Nummern 0,1,2,2,3,4,5,6,6,7,… |
| `04_kontrolle_60fps/` | `01_original_fehlerfrei.mkv`, 360 Frames/60 fps | Original unverändert | 360 unterschiedliche Bilder, 0 exakte Doppler, keine Reparatur |

Die ersten drei Ordner enthalten zusätzlich `03_cleanup_geprueft.mkv`, mit dem
unveränderten Worker aus der aktuellen Test-AppImage erzeugt. Jedes decodierte
Bild stimmt mit der unabhängig erzeugten Sollreferenz überein. Original,
Sollreferenz und Cleanup-Ausgabe enthalten alle exakt dieselben 288000 PCM-
Samples bei unverändert sechs Sekunden. `soll_zuordnung.jsonl` dokumentiert die
unabhängige Referenzzuordnung; `.frames.jsonl` und `.framerepair.json` neben dem
Cleanup-Ergebnis dokumentieren den tatsächlich ausgeführten Plan.

## Einzelbild und Zeitlupe

`original_4x_langsam.mkv` und `erwartet_4x_langsam.mkv` haben jeweils exakt die
Original-/Sollbildfolge, aber vierfache Haltezeiten (24 Sekunden, ohne Audio).
Die Kontrolle hat `kontrolle_4x_langsam.mkv`. Gleichheit und Reihenfolge sämtlicher
decodierter Bilder der Zeitlupen sind geprüft. Die MP4-Vorschauen sind verlustbehaftet
und nur für Sichtorientierung; FrameRepair immer am normalen Original-MKV testen.

In Echtzeit dürfen 60→30 und 50→25 gleich aussehen: es werden redundante Bilder
entfernt, keine neuen Bewegungsbilder erfunden. Unterschied mit passendem nativen
Videomodus beim Einzelbildfortschritt prüfen. Shotcuts Projekt-/Vorschauraster
kann sonst zusätzliche Wiederholungen erzeugen oder Originalframes überspringen.
30→24 hat bewusst regelmäßige Bildzeiten statt der alten ungleichen Haltezeiten;
lokale Verschiebung maximal 0,017 s im geprüften Clip, keine aufsummierte Drift.

Isolierter Start z. B. mit dem Original (aus dem Repository):

```bash
python3 extensions/build/run-cleanup-review.py --phase2a test-work/framerepair/acceptance-gallery-8_vnj__x/01_60_zu_30/01_original.mkv
```

Bei Bedarf in die Timeline ziehen und auswählen → Werkzeuge → NanoTank Cleanup
→ FrameRepair. Eigene neue Ausgabedatei wählen, Referenzen nicht überschreiben.

## Wiederverwendung und Erzeugungsgrenzen

Die vorhandenen 21-Test-Dateien unter `test-work/framerepair/phase2a-v8uo0r31/`
zeigen überwiegend 32×24-Pixel-Farbmuster und sind für die verlangte Sichtkontrolle
zu abstrakt. Originale, geprüfte Ergebnisse und Kontrolle werden unverändert
über `zusatz_aus_21_tests/` verlinkt. Es wurde nichts aus alten Reviewläufen gelöscht.

Die neuen 60→30-/50→25-Sichtmedien wurden nach erfolgreicher Prüfung wiederverwendet;
30→24 wurde über explizite decodierte Frameindizes erzeugt. Ein erster Versuch mit
einem generischen FPS-Filter erzeugte durch Zeitstempelquantisierung ein wechselndes
Muster und wurde vom unveränderten Cleanup korrekt nicht freigegeben. Dieser
Fehllauf bleibt als Diagnose erhalten. Es wurde kein Detektor geändert, um die
neuen Medien zu akzeptieren.

Zum Einbrennen der Beschriftung kam der vorhandene Host-FFmpeg mit drawtext zum
Einsatz, weil die gebündelte Version diesen Filter nicht enthält. Weitere
Verarbeitung und sämtliche Reparaturprüfungen verwenden die gepinnten gebündelten
Werkzeuge und den unveränderten Paket-Worker. Keine Installation oder Aktualisierung.
