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

Der Stand `75e89f140a93d54c8d247895e922301cb1a08faf` wurde aus einem frischen
versionierten Quellexport gebaut: kein Downloadcache, kein extrahiertes SDK,
kein MLT-Overlaycache, keine kompilierten Projektdateien übernommen. Nur das
bereits per Digest fixierte SDK-Containerimage wurde wiederverwendet. Die Lesezugriffe
auf Git-Metadaten bezogen sich explizit auf denselben sauberen Commit; keine neue
oder umgeschriebene Historie im isolierten Quellbaum.

Tatsächlich bestanden:
- Alle vier Downloads mit vollständiger Hashprüfung; separate Offline-Nachprüfung.
- Negative Probe: beschädigte Runtime wird vor Verarbeitung abgewiesen.
- Vollständiger frischer SDK-/AppImage-Bau und Extraktion mit der neuen Runtime.
- Native Suite im SDK **11/11**, anschließend **11/11** gegen privaten Overlaypfad.
- Paketprüfung des echten AppImage: **643 Frames**, 134/135 → **204/205**,
  Audio mit und ohne Pitchkorrektur identisch zur bisherigen Referenz.
- **23** bewegte Video-/Audioexporte bei 25/30/50/60 fps: maximaler
  Kanalfehler **0** gegen den eingefrorenen Warp-Oracle, Audio identisch.
- Reale Qt-/Timeline-/JobQueue-Regression, ScrollText-HTML-/Bewegungs-/GUI-Tests,
  Vergleich mit dem vorhandenen Phase-1C-Projekt.
- Zusätzlicher nativer HTML-Test gegen das frische Paketmodul.
- SpeedZoom: **1391** native Blend-Prüfframes sowie GUI, Undo/Redo,
  Speichern/Laden, JobQueue und referenzgleiche Vorschau bei 0 Frames.
- Gemeinsames Projekt aller drei Erweiterungen mit vorhandenem synthetischem
  RIFE-Ergebnis sowie Undo/Redo und Speichern/Laden.
- Je ein fünf Frames langer HD- und 4K-Smoke-Export, Oraclefehler 0,
  Audio unverändert. Keine erneute vollständige HD-/4K-Masterexportserie und
  keine neue native 4K-RIFE-Inferenz behauptet.

Der frische MLT-Core hat weiterhin den abgenommenen SHA-256
`93f08f958ffcad843af91d315b89a36c632c102dd94c33158e8c8278c6e8f988`.
Weder Rendererquellen noch MLT-Patch wurden geändert.

Lokales Paket: `out/ci-repair/Shotcut-NanoTank-75e89f14-x86_64.AppImage`,
Manifest `dirty=false`, SHA-256
`14a5912f545aec8c777449447b7840149e53ddd56401862bb5144fdda213cc66`.
Zentrale Prüfnachweise:
- `test-work/reports/49096087876a49138cb513b9bb78845c/fresh-build.json`
- `test-work/reports/8f456c57ec3643378a9fbe8f34d97e7f/` (nativer HTML-Test)

Automatische frische Build-/Testarbeitsverzeichnisse wurden nach Erfolg entfernt;
Paket und zentrale Diagnosen bleiben erhalten. Der bestehende Workflow-Reviewtreiber
hat zusätzlich Vergleichsbilder unter `test-work/speedzoom/render-3myex4n4/review/`
erhalten. Diese sind keine neuen Renderanforderungen und werden nicht committed.
Vorhandene Reviewbestände/Quellmedien bleiben unverändert.

GitHub-CI wird nach dem Push separat geprüft; dieser Ergebnisnachtrag verändert
nur Dokumentation. Bekannte Legacy-Videoausgabe-/HTML-/RIFE- und lokale
Fixture-Einschränkungen bleiben bestehen. Keine Merge-/Releasefreigabe.


## Erster GitHub-Nachlauf und bislang verdeckte CI-Voraussetzung

Nach Push von d50ba23 bestehen beide Format- und beide Linux-Buildläufe. Im
[AppImage-Lauf 40956950336](https://github.com/NanoTank/shotcut/actions/runs/40956950336)
bestehen nun frischer Download, Hashprüfung, SDK-/Paketbau, Extraktion,
23 Oracleexporte (Fehler0) und echte Qt-/JobQueue-Tests. Danach scheitert der
ScrollText-Untertreiber bereits beim Start; sein separates driver.log war wegen
des ebenfalls fehlgeschlagenen Diagnoseuploads nicht abrufbar. Kein Nachweis
einer Rendererregression.

Der Untertreiber verwendet ffmpeg/ffprobe als Hostkommandos. Der Workflow hatte
nur den direkten Paket-FFmpeg-Pfad verwendet und diese Kommandos nicht für den
Untertreiber bereitgestellt. Das Runner-Softwareinventar Ubuntu24/20261025.353
weist FFmpeg ebenfalls nicht als vorinstalliertes Werkzeug aus. Fehlendes
ffmpeg wurde lokal exakt reproduziert (FileNotFoundError); derselbe unveränderte
ScrollText-Phase1B-/Qt-/Exporttest besteht mit den bereits verifizierten
Paketwerkzeugen im PATH. Bericht:
`test-work/reports/018498ce155946a69ade6811681d0373/`.

Der Workflow setzt deshalb ausschließlich im Testschritt den Paket-Werkzeugpfad
vor den Host-PATH und protokolliert beide Auflösungen. Kein weiterer Download,
keine andere Interpolations-/Renderqualität und keine geänderte Testassertion.
Der Wrapper gibt bei einem Fehler driver.log direkt auf stderr aus und löst den
Fehler weiterhin aus. Der nächste CI-Nachlauf prüft die konkrete Runnerumgebung.

Zusätzlich meldet GitHub beim Diagnoseupload **Artifact storage quota has been
hit**. Reine Inventur: 44 vorhandene Artefakte, zusammen 4.495.840.397 Bytes,
ausschließlich gelesen, nichts gelöscht:
`test-work/reports/085475300468426989e46e5d89ab169b/artifact-inventory.json`.
Kein Artefakt des fehlgeschlagenen neuen Laufs wurde gespeichert. Kontingent oder
explizit freigegebene Artefaktbereinigung müssen separat geklärt werden. Uploads
werden nicht übersprungen, Fehler nicht mit continue-on-error verborgen und
bestehende Artefakte nicht ohne Freigabe gelöscht. Auch nach erfolgreichen Tests
kann deshalb der Workflow bis zur Freigabe von Speicher noch rot bleiben.


## Freigegebener Cherry-pick und manuelle AppImage-Politik

Nach erneutem Fetch blieb der Remote-HEAD unverändert bei 42bbf32. NanoTank hat
die sichere Übernahme des unveröffentlichten Zusatzfixes ausdrücklich freigegeben:
ff44ee4 bleibt auf `feature/ci-backup-ff44ee4` erhalten; Cherry-pick auf 42bbf32
ergab `0c1afaa`. Normalisierter vollständiger Patch identisch, Testtreiber und
Dokumentationsblob bytegleich; 42bbf32 und sämtliche vorherigen veröffentlichten
Commits sind Vorfahren. Kein Rebase, kein Squash und kein Mergecommit.

Die neue ausdrückliche Vorgabe ersetzt den bisherigen automatischen PR-Bau:
Der vollständige AppImage-Workflow hat ausschließlich `workflow_dispatch` als
Ereignis. Sein Job erlaubt nur
`github.event_name == 'workflow_dispatch' && github.ref == 'refs/heads/main'`.
Damit kein Start durch Pull Requests oder Pushes, und ein manueller Aufruf auf
einem anderen Ref führt den Baujob nicht aus. Ein vollständiger main-Nachlauf
wird hier weder ausgelöst noch vor dem Merge als bestanden behauptet.

Build-/Paket-/Testschritte, Hashprüfungen und Uploadfehlerverhalten bleiben
unverändert. 7 Tage Paket- und 3 Tage Diagnoseaufbewahrung aus 42bbf32 erhalten.
YAML-Ereignismenge, Jobbedingung und unveränderte restliche Jobstruktur geprüft;
alle eingebetteten Shellskripte bestehen `bash -n`. Cherry-pick-/Politiknachweis:
`test-work/reports/b54b7d1083124ea58a51a21465421d08/verification.json`.
Frühere automatische AppImage-Läufe sind historische Befunde; sie enthalten den
nun übernommenen Testpfad-Fix noch nicht. Bestehende Renderer-/MLT-/GUI-Prüfbelege
bleiben gültig, weil der Fix nachweislich unverändert übernommen wurde.

NanoTank meldete inzwischen die Bereinigung alter GitHub-Artefakte. Es wurden
von diesem Agenten keine Remote-Artefakte gelöscht. Verfügbarkeit des GitHub-
Kontingents ist beim nächsten ausdrücklich gestarteten main-Bau erneut zu prüfen.
Kein Merge nach main, Release oder Branchlöschen freigegeben.
