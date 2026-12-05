# Gepinnte MLT-Patches

Copyright (C) 2026 NanoTank.

`timeremap-frame-precision.patch` gilt für MLT
`0926a754fcb85b0a1a61a89c56e2a03ff3ea8270` (7.41.0).
Er verbessert ausschließlich numerische Integration/Frameauswahl bei speed_map
und deren Cacheinvalidierung. LGPL-Quellheader und öffentliche ABI bleiben erhalten.
Kein Epsilon, keine Änderung an Speedwerten oder RIFE-Bildern.

Details, verworfene Kandidaten und konkrete Prüfnachweise:
[RIFE Qualitätsphase2](../docs/RIFE-QUALITY-PHASE-2.md).

`qtext-render-thread.patch` gilt für denselben Quellcommit. Der Rich-Text-Filter
speichert Textlayouts in einem begrenzten Cache je Renderthread. So bleibt kein
Layout mit threadgebundenen FreeType-Schriften in den MLT-Filtereigenschaften
zurück, wenn Shotcut den Wiedergabethread neu startet.

## Bauweg

Der normale `extensions/build/appimage.sh`-Bauweg benutzt den in
`appimage.lock.json` gepinnten offiziellen Container. Innerhalb dieses Containers
führt `sdk-build.sh` als Projektbenutzer `mlt_overlay.py` aus:

1. Archivchecksumme aus dem Lockfile prüfen; in einen eigenen versionierten
   Buildcache entpacken. Gemeinsame `.local-sdk`-Quellen nie patchen.
2. Beide Patches ohne Fuzz anwenden. Core- und Qt-6-Modul im Release-Modus bauen.
   Die exportierten MLT-Qt-Dienste mit dem gepinnten Paket abgleichen.
   Nur für timeremap Fast-Math/Reassoziation deaktivieren.
3. Ergebnis mit Quellcommit, SDK-Image, Patch-/Rezept-/Modulhash und Compiler
   protokollieren. Fehlgeschlagene/invollständige Builds behalten, nicht blind löschen.
4. Gepatchtes `libmltcore.so` und `libmltqt6.so` im eigenen Union-Repository
   und lokalen Installationsbaum verwenden. Der Paketbau verifiziert beide
   Modul-Prüfsummen und übernimmt sie ins Manifest.

Die Quelle enthält irrationale Easing-Auswertungen als doubles; vollständige
rationale Kurvenarithmetik wäre deshalb kein kleiner Ersatz. Kahan plus
getrennter Restklassifikation und rationalen Profilraten vermeidet die belegten
Fehlentscheidungen, ohne das gewollte floor-Verhalten zu ersetzen.
Der aktuelle Bauweg verlangt Linux x86_64 und mindestens64 Mantissenbits in
long double. Andere Ziele sind nicht automatisch qualifiziert.

## Wiederholbare Regression

Den tatsächlichen Overlaypfad aus `mlt_overlay.py` verwenden, beispielsweise
für den geprüften Stand `build/mlt-timeremap/cbe85141c7be28ca`:

```bash
python3 extensions/tests/mlt_rounding_candidate.py --overlay <Overlaypfad>
python3 extensions/tests/mlt_overlay_regression.py --overlay <Overlaypfad>
python3 extensions/tests/rife_quality_regression.py --mlt-overlay <Overlaypfad> --compare-baseline
python3 extensions/tests/mlt_package_regression.py --image <neue-lokale-AppImage>
python3 extensions/tests/qtext_thread_restart.py --appdir <entpacktes-AppImage>
```

Ohne `--overlay` kann der erste Test ein privates Kandidatenobjekt per LD_PRELOAD
prüfen. Das ist ausschließlich ein Diagnoseweg, kein Paket-/Produktionsmechanismus.
Alle Tests verwenden zentrale Workspaces und erhalten kleine Berichte.

Nach Änderung von Patch, Rezept, SDK oder Quelle entsteht ein neuer Buildcache.
Ein bestehender nicht mehr passender Union-Repository-Eintrag wird absichtlich
nicht blind ersetzt: frischen Build-/Repositorybestand verwenden oder den alten
Eintrag erst nach Provenienzprüfung gezielt erneuern. Keine gemeinsamen Caches,
aktiven Builds, produktiven Plugins oder geschützten Reviewbündel bereinigen.
Ein späterer MLT-Wechsel benötigt erneute Regression; ein Patch, der noch
anwendbar ist, ist dadurch nicht automatisch qualifiziert.

Der Ansatz eignet sich für Upstream-Review. Bis zur geeigneten Übernahme bleibt
ein lokaler Modul-Overlay erforderlich.
Es wurde kein Upstream-PR eröffnet und keine Upstream-Unterstützungszusage behauptet.
