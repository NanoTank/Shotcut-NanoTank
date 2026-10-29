# PR #4: CI-Korrektur

Copyright (C) 2026 NanoTank. Stand: 29.10.2026.

## Umfang und Formatprüfung

Keine Renderer-, Effektparameter- oder MLT-Patchänderung. Drei bestehende
Integrationsdateien wurden mit clang-format **14.0.6** formatiert:
`src/openotherdialog.cpp`, `src/widgets/lumamixtransition.cpp`,
`src/mainwindow.cpp`. Nur Einrückung, Umbrüche und die vom Formatter verlangte
Sortierung zweier benachbarter Includes. Der vollständige Workflow-Selektor
(395 src-Dateien, dieselben Ausschlüsse) besteht im sauberen Quellexport.
Lokaler Bericht: `test-work/reports/332d2e7f86b44df29b362242d94e8438/`.

## Ursache des Downloadfehlers und geprüfte Herkunft

Der alte Lockfile-Hash war korrekt für die damals heruntergeladene Datei.
Die URL unter `releases/download/continuous` wurde danach ersetzt. Das
korrekte Fail-closed-Verhalten der Hashprüfung verursachte den CI-Abbruch.
Kein Fehler des Compilers, der Erweiterungen oder des MLT-Patches.

| Werkzeug | Herkunft / beobachtete Version | SHA-256 |
|---|---|---|
| bisheriges lokales appimagetool | continuous, 854e19e, Build 313, 2026-10-04 14:58:08 UTC | `95cbe7cce9717fce90c484e34052ee7c7f1d7635b33c12525b4776826a7d29b6` |
| aktueller continuous-Download (nur Diagnose) | b082d2e, Build 333, 2026-10-29 19:15:25 UTC | `793fca0ce4bcc309dc65d3f66669f58e3755643e4dadbe03932e7b436128494f` |
| gewähltes appimagetool | offizielles Release **1.9.1**, Asset 324406736, Commit `8c8c91f762b412a19f4e8d2c4b35afb98f2d7c81` | `ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0` |
| bisherige Runtime, continuous | fedfad51acc2860b2916a1eef32ba4a500ff31ef, Asset 657374641 | `617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46` |
| gewählte Runtime | offizielles Release **20251108**, Asset 326011592, Commit `dd6cebedcbddde9c82f89b011e8e1d40b6e43868` | `2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d` |

Die beiden neuen Dateien wurden von den offiziellen AppImage-Repositories
heruntergeladen. Ihre berechneten Hashes stimmen mit den separat abgefragten
GitHub-Release-Asset-Digests überein. Das 1.9.1-Binary meldet intern
„continuous build“, Commit 8c8c91f, Build 296, gebaut 2025-12-04 17:55:56 UTC;
maßgeblich ist das feste Release-Asset mit genau dem oben geprüften Hash,
nicht allein seine Versionszeichenkette. Versionsdiagnose:
`test-work/reports/da3f1aa2ba474e01bebd0acdbda31656/`.

Quellen:
- https://github.com/AppImage/appimagetool/releases/tag/1.9.1
- https://api.github.com/repos/AppImage/appimagetool/releases/assets/324406736
- https://github.com/AppImage/type2-runtime/releases/tag/20251108
- https://api.github.com/repos/AppImage/type2-runtime/releases/assets/326011592

## Dauerhafter Bauweg

Beide continuous-URLs sind durch feste Release-URLs ersetzt. Lockfile enthält
Version, Quellcommit, Asset-ID und SHA-256. Versionsbezogene Dateinamen erhalten
vorhandene alte lokale Binärdateien; deren Löschen ist nicht erforderlich.
Die extrahierte appimagetool-Kopie wird zusätzlich unter dem vollständigen
Image-Hash abgelegt, damit ein zuvor extrahiertes anderes Werkzeug nicht
versehentlich wiederverwendet wird. Eine unverifizierte Datei wird nie ausgeführt.

`prepare-appimage.py --download` beschafft und prüft alle Eingaben vor dem Bau.
Der Paketierer ruft dieselbe Prüfung **ohne** Downloadfreigabe auf und verwendet
`--runtime-file` explizit; kein impliziter Runtime-Download. Fehlt eine Datei
oder weicht ihr Hash ab, stoppt der Bau unverändert. Der fixierte SDK-Digest und
der MLT-Overlay-Patch/Bauweg bleiben unverändert.

Auch feste Releases sind auf GitHub nicht als immutable markiert. Sollte ein
Asset entfernt oder ersetzt werden, bricht die Prüfung ab; sie akzeptiert keine
neuen Bytes automatisch. Langfristige Offline-Wiederholbarkeit benötigt weiterhin
einen erhaltenen verifizierten Downloadcache oder einen vertrauenswürdigen
Archivspiegel exakt derselben Bytes. Kein Vertrauensversprechen durch eine bloße
Versionsnummer und keine Behauptung bitidentischer Pakete über andere Buildpfade.

## Validierung

Frischer vollständiger Download-/SDK-/Paketbau und die bestehenden Regressionen
werden vor dem Push ausgeführt. Tatsächliche Ergebnisse folgen nach Durchführung;
GitHub-CI wird nach dem Push separat geprüft. Keine Merge-/Releasefreigabe.
