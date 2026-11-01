# NanoTank Cleanup: verständliche Diagnoseansicht

Copyright (C) 2026 NanoTank.

## Umfang

Auf bestehendem `feature/nanotank-cleanup`, vorhandenen Phase-1-Arbeitsstand
erhalten. NanoTank hat Analyse und projektinternes AspectRepair manuell als
funktionierend bestätigt. Diese Änderung betrifft ausschließlich Darstellung,
Berichtsbedienung und zugehörige Prüfungen; keine neue Analyse, Reparaturlogik,
FrameRepair oder Änderung der produktiven Installation.

## Bedienung

Standardmäßig erscheinen Status, wichtigste Videodaten, tatsächlich erkannte
Probleme oder Verdachtsfälle und konkrete Handlungsempfehlungen. „Unauffällig“
gilt ausschließlich für untersuchte Messwerte. Anamorphie und variable Bildrate
sind keine automatischen Defekte. Nicht untersuchte Eigenschaften werden als
„Nicht untersucht“ benannt; allgemeine Grenzen erscheinen getrennt von Fehlern.

**Details anzeigen / Details ausblenden** schaltet im vorhandenen Diagnosebereich
zwischen Zusammenfassung und scrollbaren technischen Details um. Das Hauptfenster
wächst dadurch nicht; AspectRepair und Vorschau behalten ihren Platz.
**Rohbericht anzeigen…** öffnet auf ausdrücklichen Wunsch einen separaten
scrollbaren Dialog mit dem vollständigen JSON. **Diagnosebericht kopieren**
kopiert genau das aktuelle vollständige JSON in die Zwischenablage, einschließlich
aller erfassten FFprobe-Felder und einer eventuell übernommenen Projektkorrektur.
Der vorhandene JSON-Dateiexport bleibt erhalten.

`cleanupreport.h` erzeugt ausschließlich eine Präsentation aus einer konstanten
JSON-Eingabe. Die Analysebedingungen, Rohdaten, bisherigen findings_de und die
AspectRepair-Implementierung bleiben erhalten. Technische Felder werden in der
kompakten Ansicht verborgen, nicht aus dem Diagnosebericht entfernt. Bei
Zeitstempelproblemen wird ausdrücklich erklärt, dass Phase 1 keine passende
Reparatur anbietet; bei Seitenverhältnisproblemen führt die Empfehlung zur
bestehenden Auswahl/Vorschau und reversiblen Projektübernahme.

## Prüfung

Bestehende acht Anamorphie-/FPS-Fälle, MP4/SPS-Widerspruch, Vorschau,
AspectRepair, Trimerhalt, Undo/Redo, Speichern/Laden, Wiedergabe, Abbruch und
Export bleiben im Testtreiber erhalten. Zusätzlich prüft der echte Qt-Test:
Standardansicht ohne JSON, Detailschalter und unveränderte Fenstergröße,
vollständige Rohansicht, JSON-identische Zwischenablage vor/nach Korrektur,
unverändertes Analyseobjekt und getrennte Bewertung von Normal-/Problem-/
untersuchten bzw. nicht untersuchten Eigenschaften.

Testresultate und isolierter Reviewstart folgen nach dem tatsächlichen Lauf.

## Bereits ausgeführt

SDK-Bau und Paketbau erfolgreich. Native Regression **11/11** bestanden
(`build/cleanup-diagnosis-ui-ctest.log`, 3,83 s). clang-format 14.0.6 und
git diff --check bestanden. Zusammenfassung und technische Detailansicht am
echten Qt-Prüfstand als Screenshots geprüft: keine JSON-Wand im Standard,
gleiche Dialoggröße, sichtbar beschriftete Details-/Rohbericht-/Kopierbuttons.
Die übrigen Testresultate werden erst nach Abschluss als bestanden vermerkt.

## Ergebnis: zur manuellen Abnahme bereit

Die echte neue AppImage besteht sämtliche vorhandenen acht Anamorphie-/FPS-
Fälle und den zusätzlichen H.264-MP4-Widerspruch einschließlich aller neuen
UI-Prüfungen. Vorherige Analysewerte, sämtliche FFprobe-Daten (nur Dateipfad
normalisiert), findings_de, Zeitstempelmessungen und Headerbefunde sind in allen
neun Fällen identisch zur vorherigen Reviewversion. Die acht AspectRepair-
Exporte bleiben in dekodiertem Video und Audio bytegleich zu dieser Version.
Originalquellen unverändert; bisherige Undo-/Redo-/Save-/Reopen-/Playback-/
Abbruchprüfungen bestehen weiterhin.

- UI-/AspectRepair-Bericht: `test-work/reports/3cdec7ad96984cfa828e0f1dd1930ff0/`.
- Gemeinsame GUI-Regression: `test-work/reports/7fb63c1cfa174e2cb0e292a0adc93257/`;
  SpeedZoom, ScrollText, RIFE, Undo/Redo und Speichern/Laden bestanden.
  RIFE-Cache wiederverwendet; kein neuer GPU-Lauf oder gemeinsamer Masterexport.
- Interne Cleanup-Schutzsuite: **14/14**, Bericht
  `test-work/reports/8d065247510d4bffa59958181cb5be8a/`.
- Zentrale Zusammenfassung und Build-/CTest-Logs:
  `test-work/reports/71da3efc9290416b963250aa90ef31ab/`.
- Manueller Prüfstand mit Screenshots `comparison.png` und `details.png`,
  Projekten und tatsächlichem extrahiertem Paket:
  `test-work/cleanup-media/phase1-cusiu5ph/` (bis zur Freigabe erhalten).

Aktuelle AppImage:
`out/cleanup-phase1/Shotcut-NanoTank-798552b4-wip-a64a0130-x86_64.AppImage`.
SHA-256: `97d6cb56af07f07294e90ac3f2014f012268e5d257432308a70339d8149b4cad`.
Quellmanifest stimmt mit dem Arbeitsstand überein; installiertes Binary ist
bytegleich mit dem echten Paket. Frühere Reviewpakete bleiben erhalten.

Start wie bisher, jetzt mit der neuen UI-Version:

```bash
python3 extensions/build/run-cleanup-review.py
```

Manuell prüfen: Clip auswählen → Werkzeuge → NanoTank Cleanup → Original
analysieren. Standardzusammenfassung, Details anzeigen/ausblenden, scrollbarere
Details, Rohbericht anzeigen, Diagnosebericht kopieren und bestehenden
JSON-Export prüfen. Die bestehende AspectRepair-Bedienung bleibt unverändert.
Danach bewusst erneut zur manuellen Abnahme stoppen. Kein Commit, Push, Merge
oder Release, keine produktiven Einstellungen verändert.
