# AE-Warp-v2 – freigegebene Offline-Referenz

Die Studie v2 und die native SpeedZoom-Integration sind durch NanoTank visuell
freigegeben, einschließlich erfolgreicher Review-AppImage mit eigenen Clips.
Dieser Ordner enthält reproduzierbare Offline-Werkzeuge, keine externe Bedien-
oberfläche für Shotcut. Die Produktionsimplementierung liegt in
`extensions/mlt/speedzoom/warp_v2.c`; Bedienung über normale Übergangseigenschaften.

## Aktuelle Werkzeuge

- settings.py: aufgelöste, validierte Presets gentle/reference/extreme und Custom.
- reference.py: inverse Abtastung, getrennte A/B-Kurven, Transform-Shutter,
  Premultiplied-RGBA/Mipmaps, Linse nach Transform und virtuelle Randspiegelung.
- study.py: lokale kleine Studie mit Frames/Video/CSV/JSON und HTML-Review;
  der HTML-Editor verändert Konfiguration, nicht live die Vorschau.
- prepare_reference.py/calibrate_lens.py: optionale Analyse der bereits lokal
  bereitgestellten Tutorialaufnahme. Keine privaten Quellen oder extrahierten
  Bilder veröffentlichen; Ausgaben ausschließlich unter ignoriertem build/.
- check.py: gezielte Geometrie-/Parameter-/Alpha-/Konvergenzprüfungen. Das frühere
  gleichförmige Fixture wurde sinnvoll strukturiert; der Renderer blieb erhalten.

Referenz: A 1→3, B 0,25→1 mit Key-Vorlauf; Shutter 360°/−180°, FOV 160 mit
kalibriertem atan-Modell, sharp-progress-Kurven, Mirror und automatische Ausdehnung.
Modell/Phase sind die akzeptierten Prototypwerte, keine verifizierte Adobe-Formel.
Originalmaterial bewegt sich; diese Offline-Studie verwendet statische Quellen.
Die native Verarbeitung des jeweils aktuellen bewegten Frames wurde getrennt geprüft.

```bash
python3 extensions/prototypes/ae-warp/check.py
python3 extensions/prototypes/ae-warp/study.py --presets reference --samples 48 --output build/ae-warp-study
```

study.py erwartet die lokal vorbereiteten Quellbilder unter build/ae-reference-analysis.
Die Referenzmedien werden nicht heruntergeladen oder mitgeliefert.
compare_mlt.py ist ein historischer v1-Vergleich und erwartet die alte v1-Struktur;
nicht als aktuelle V2-Regression verwenden. Aktuelle native Referenz ist unabhängig
unter extensions/tests/approved-warp-v2 eingefroren. Tests render.py/warp_contract.c
prüfen die endgültige Produktion; Details in ../../docs/USER-REVIEW.md.

Kein Crossfade, keine Streak-/Screen-/Advektionsschicht. Weitergehende Performance-
Experimente zurückgestellt: neue Funktionen vor Performanceoptimierung.
