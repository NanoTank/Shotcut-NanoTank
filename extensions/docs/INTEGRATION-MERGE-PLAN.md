# Ausführung der freigegebenen Commit-Gruppen (29.10.2026)

Copyright (C) 2026 NanoTank.

NanoTank hat den Integrations-/Optimierungsstand technisch und visuell abgenommen
und G1–G7 ausdrücklich zur lokalen Erstellung freigegeben. Keine Freigabe für Push,
tatsächlichen Merge, Rebase oder Release. Der ursprüngliche Plan folgt unverändert
als datierter Planungsstand; dessen offene Commit-/Sichtfreigaben sind hiermit ersetzt.

| Gruppe | tatsächlich erstellter Commit / Stand |
|---|---|
|G1 Speicherpflege|b67b307|
|G2 RIFE-Dauerhinweis|4643b4f|
|G3 MLT-Core und Bauweg|e7c009c|
|G4 SpeedZoom|e34e1a7|
|G5 ScrollText|7c23528|
|G6 Regressionen|f334de8|
|G7 Dokumentation|dieser Dokumentationscommit; endgültige ID im Git-Log/Abschlussbericht|

`git fetch origin` wurde ausgeführt. origin/main8c5c252 ist weiterhin gemeinsamer
Vorfahr, der entfernte Integrationsbranch bleibt5d523043. Unerwartete Remoteänderungen
wurden nicht festgestellt. Vor den neuen Commits betrug Ahead/Behind12/0. Nach G7
wird der tatsächliche Endstand erneut ermittelt; bei unverändertem origin/main sind
19/0 zu erwarten. Lokaler mainf67db69 bleibt unverändert und 15 Commits älter.

Jede Gruppe wurde vor dem Commit anhand des tatsächlichen Index geprüft: explizite
Dateimenge, Hashvergleich zur freigegebenen Baseline, Artefakt- und Identitätsprüfung,
separater gespeicherter Staging-Diff. Autor und Committer sind explizit NanoTank /
2279938+NanoTank@users.noreply.github.com. Keine Hooks umgangen. Leere Kontextzeilen
des Unified-MLT-Patches bleiben bytegenau erhalten; nur für dessen Format wurden die
Whitespace-Checks für solche Kontext-/EOF-Zeilen separat behandelt.

G1 enthält ausschließlich die Speicher-/Workspace-Hunks von scrolltext_e2e.py,
G6 dessen übrige HTML-Test-Hunks. Die komplette Arbeitsdatei wurde nicht ersetzt.
G1–G6 ergeben dieselben Nicht-Doku-Dateibytes wie der abgenommene Ausgangsstand.
Baseline/Prüfhilfe: test-work/reports/8357a827c13e40f1aa3f45efc400f517/.

**Nach diesem Commit auszuführen:** frischer commitbezogener SDK-/AppImage-Bau,
relevante Schlussregression und Merge-Vorprüfung ohne Branchveränderung. Resultate
werden nach tatsächlicher Durchführung zentral unter test-work/reports und im
Abschlussbericht erfasst; sie werden hier nicht vorab als bestanden ausgegeben.
Das spätere commitbezogene Paket ersetzt den WIP-Nachweis als Bauidentifikation,
ohne das alte Reviewpaket zu löschen. Kein neues Release.

Die bereits dokumentierten Fixture-Abhängigkeiten lokaler Reviewtests bleiben:
RIFE-Referenzcache, Phase-1C-Vergleich und alte SpeedZoom-Modulbaseline sind lokale,
ignorierte Testeingaben. Sie sind nicht Voraussetzung für den grundsätzlichen
gepinnten SDK-/Patchbau und werden nicht in Git aufgenommen. Noch keine Erweiterung
der CI auf alle GPU-/Desktop-/Reviewfälle vorgenommen.

---

# Commit- und Merge-Plan für die gemeinsame Integration

Copyright (C) 2026 NanoTank. Stand: 29.10.2026.

**Vorbereitung, keine Ausführungsfreigabe.** Es wurden weder Index noch Branches verändert, keine Commits angelegt, kein Push, Merge oder Release ausgeführt. Vorgeschlagen sind sieben neue Commit-Gruppen. Die endgültige Freigabe durch NanoTank steht aus.

## 1. Tatsächlich geprüfter Git-Stand

| Bezug | Stand |
|---|---|
| aktiver Branch / HEAD | `feature/nanotank-integration` / `5d52304302b0f12e69152b5cc17d968e9476f9e2` |
| GitHub `main`, lesend mit `git ls-remote` verifiziert | `8c5c25239167e37319999eada39d548ee858c9a4` |
| GitHub Integrationsbranch, ebenfalls lesend verifiziert | gleicher HEAD wie lokal |
| Verhältnis zu tatsächlicher GitHub-main | 0 fremde / 12 zusätzliche bereits vorhandene Branchcommits; main ist Vorfahr |
| lokaler `main` | `f67db69d972d8bc6a7bb98f7cda83fafdc20313c`, 15 Commits hinter GitHub-main |
| Index | leer, nichts gestaged |
| Arbeitsstand zu Beginn | 25 modifizierte und 25 neue Dateien |
| vorbereiteter Umfang einschließlich dieses Plans | 25 modifizierte und 26 neue Dateien, insgesamt 51 |
| bereits committed gegenüber GitHub-main | 79 betroffene Dateien in den vorhandenen 12 Commits |
| gesamter geplanter PR-Dateiumfang | 111 unterschiedliche Pfade einschließlich dieses Plans |

Es erfolgte kein Fetch und damit auch keine Aktualisierung der lokalen Referenzen. Die lesende Remote-Abfrage bestätigt, dass die gespeicherte origin/main in diesem Fall aktuell ist. Vor späteren Git-Aktionen erneut prüfen; das ist keine Zusage für einen künftig unveränderten Remote.

**Wichtig:** Ein Vergleich nur gegen den veralteten lokalen main würde bereits auf GitHub integrierte SpeedZoom-P2-Historie erneut in den vermeintlichen Mergeumfang einrechnen. PR-Basis ist die tatsächliche GitHub-main. Die vorhandenen zwölf Branchcommits bleiben erhalten und werden nicht erneut als neue WIP-Commits angelegt.

## 2. Vollständige Zuordnung des aktuellen WIP

| Gruppe | vorgeschlagener Commit-Titel | betroffene Pfade |
|---|---|---:|
|G1|test: complete storage safety guards and central test paths|3|
|G2|fix(rife): explain clip duration after ramp keyframe edits|1|
|G3|fix(mlt): stabilize timeremap mapping and require the pinned core overlay|5|
|G4|feat(speedzoom): add optional frame-based crossfade|5|
|G5|fix(scrolltext): preserve imported HTML formatting and original source|4|
|G6|test: cover optimized extensions and the shared AppImage|21|
|G7|docs: record quality results, integration limits and merge preparation|13|

Die Summe enthält einen bewusst geteilten Pfad: `scrolltext_e2e.py` gehört mit unterschiedlichen Hunks zu G1 und G6. Alle übrigen 50 Pfade sind genau einer Gruppe zugeordnet. Die Dateipartition wurde maschinell auf Lücken und unbeabsichtigte Doppelzuordnung geprüft.

Die Titel sind Vorschläge. Jede Gruppe muss nach späterer Freigabe separat geprüft und mit ausschließlich der vereinbarten NanoTank-Identität committed werden.

### G1 – test: complete storage safety guards and central test paths

Vorhandenen Speicherpflege-WIP getrennt abschließen; keine neue Löschaktion an echten Artefakten.

```text
extensions/tests/render.py
extensions/tests/scrolltext_e2e.py
extensions/tests/storage_selftest.py
```

Nur die Speicherpflege-/Infrastrukturanteile von `scrolltext_e2e.py`: Workspace-Import, Standardpfad `build/integration-sdk`, zentrale Ausgabeablage/Review-Option, Workspace-basierter Prozessaufruf und Erfolgscleanup. Nicht die neue HTML-Testoption und ihre Umgebung/Launcher-Erweiterung. `render.py` ändert nur den bereits konsolidierten Standardbuildpfad. Der neue Storage-Test arbeitet ausschließlich mit eigenen synthetischen Fixtures.

### G2 – fix(rife): explain clip duration after ramp keyframe edits

Bestehende Dauerplanung erklären; keine automatische Timeline-Verlängerung und keine Interpolationsänderung.

```text
extensions/rife/rifedialog.cpp
```

### G3 – fix(mlt): stabilize timeremap mapping and require the pinned core overlay

Numerischer Core-Patch und sämtliche für Bau, Installation und Paketprüfung notwendigen Schritte atomar.

```text
extensions/mlt-patches/timeremap-frame-precision.patch
extensions/build/mlt_overlay.py
extensions/build/sdk-build.sh
extensions/build/repository.py
extensions/build/package-appimage.py
```

Diese fünf Dateien nicht auseinanderreißen: Ohne Patch/Builder scheitert der SDK-Bau, ohne Paket-/Repository-Verifikation fehlt die gesicherte Auswahl des korrigierten Moduls. Noch keine neuen CTest-Registrierungen; die bisherige Suite bleibt 11 Tests. Technische Patchpflege-Dokumentation folgt in G7.

### G4 – feat(speedzoom): add optional frame-based crossfade

Optionale Überblendung mit Default 0 und unverändertem Nullblend-Renderpfad; Presets und Custom erhalten.

```text
extensions/mlt/speedzoom/transition_speedzoom.c
extensions/mlt/speedzoom/speedzoom_blend.h
extensions/transitions/videotransition.cpp
src/widgets/lumamixtransition.cpp
src/widgets/lumamixtransition.h
```

### G5 – fix(scrolltext): preserve imported HTML formatting and original source

Zeichenabstände, HTML-Semantik, Kodierungen, konkrete Hinweise und undo-fähige Originalvorlage.

```text
extensions/scrolltext/scrolltextdocument.h
extensions/scrolltext/scrolltexthtml.h
extensions/scrolltext/scrolltextproducerwidget.cpp
extensions/scrolltext/scrolltextproducerwidget.h
```

### G6 – test: cover optimized extensions and the shared AppImage

Neue native Ziele, GUI-/Paket-/Core-/Seek-/Exporttests und reine Diagnoseprogramme; hängt von G1–G5 ab.

```text
extensions/CMakeLists.txt
extensions/tests/shotcut_selftest.cpp
extensions/tests/speedzoom_blend.c
extensions/tests/speedzoom_blend_review.py
extensions/tests/speedzoom_preview.c
extensions/tests/scrolltext_e2e.py
extensions/tests/scrolltext_selftest.cpp
extensions/tests/scrolltext_html.cpp
extensions/tests/scrolltext_html_review.py
extensions/tests/rife_gui.py
extensions/tests/rife_selftest.cpp
extensions/tests/rife_quality_regression.py
extensions/tests/rife_time_probe.c
extensions/tests/rife_timing_diagnosis.py
extensions/tests/mlt_rounding_candidate.py
extensions/tests/mlt_overlay_regression.py
extensions/tests/mlt_package_regression.py
extensions/tests/integration.py
extensions/tests/integration_selftest.cpp
extensions/tests/integration_acceptance.py
extensions/tests/integration_core_rebuild.py
```

Die zwei neuen SpeedZoom-CMake-Blöcke und der neue ScrollText-HTML-Block gehören zu diesen Testdateien in denselben Commit. Der Rest von `scrolltext_e2e.py` umfasst `--html-optimization`, dessen Selftest-Umgebung und das zugehörige Launcher-Unset. Einzelne Hunks bei Bedarf nach Freigabe mit interaktivem Split/Edit aufteilen; niemals eine komplette Datei aus einer älteren Baseline zurückkopieren.

`mlt_rounding_candidate.py` und `rife_timing_diagnosis.py` sind nachvollziehbare Diagnose-/Regressionsquellen. Der optionale private LD_PRELOAD-Kandidatenpfad ist ausdrücklich kein Produktbauweg. Erzeugte Kandidatenbibliotheken werden nicht committed.

### G7 – docs: record quality results, integration limits and merge preparation

Gemeinsamer aktueller Status und nachvollziehbare historische Einzelberichte; keine Testmedien.

```text
STATUS.md
extensions/README.md
extensions/docs/ARCHITECTURE.md
extensions/docs/SESSION-HANDOFF.md
extensions/docs/TEST-CLEANUP.md
extensions/docs/QUALITY-OPTIMIZATION-PLAN.md
extensions/docs/RIFE-QUALITY-PHASE-1.md
extensions/docs/RIFE-QUALITY-PHASE-2.md
extensions/docs/SPEEDZOOM-BLEND.md
extensions/docs/SCROLLTEXT-HTML-OPTIMIZATION.md
extensions/docs/INTEGRATION-ACCEPTANCE.md
extensions/mlt-patches/README.md
extensions/docs/INTEGRATION-MERGE-PLAN.md
```

## 3. Herkunft und Schutz vor fremden Änderungen

Die ersten fünf WIP-Pfade aus der früheren Speicherpflege sind im damaligen Qualitätsplan ausdrücklich dokumentiert: STATUS.md, TEST-CLEANUP.md, render.py, scrolltext_e2e.py und storage_selftest.py. Die Treiber-/Testanteile werden mit G1, die historischen Speicherhinweise mit G7 erfasst. Sie werden weder verworfen noch irrtümlich als SpeedZoom-/ScrollText-Funktionsarbeit ausgegeben.

Die übrigen Dateien sind den in dieser Session beauftragten RIFE-Qualitätsphasen, SpeedZoom-/ScrollText-Optimierungen und der anschließenden Integration zugeordnet. Keine unzugeordnete Datei und keine fremde Änderung wurde zur Aufnahme vorgeschlagen. Die Zuordnung stützt sich auf Diffs, frühere Baseline-Hashes und Projektdokumentation, nicht auf private Autoren-/Profildaten.

Git-Konfiguration für Name und E-Mail entspricht NanoTank / 2279938+NanoTank@users.noreply.github.com. Bei späteren Commits Autor UND Committer zusätzlich ausdrücklich auf diese Identität setzen. Keine historischen Autorenmetadaten ändern, kein Rebase bereits veröffentlichter Historie und kein Force-Push.

Die vorbereitete Gruppierung ist noch nicht gestaged oder als Einzelcommit-Baum umgesetzt. Baubarkeit der Zwischenstände ist aus den Abhängigkeiten geplant, nicht durch erfundene Zwischencommits behauptet: G1 setzt die bereits versionierte Workspace-Infrastruktur voraus; G2–G5 ergänzen Funktionen/Buildpfad ohne neue Testdateien vorauszusetzen; G6 folgt erst nach allen Funktionsgruppen. Nach Freigabe jeden tatsächlich hergestellten Zwischenstand prüfen.

## 4. Was ausdrücklich nicht in Git kommt

Die 50 ursprünglich vorliegenden Kandidaten sind Text-/Quell-/Patch-/Dokumentdateien, keine Symlinks und keine NUL-haltigen Binärdateien. Zusammen rund 747 kB vollständiger Dateiinhalte; größte neue Datei etwa22 kB. Auch die 79 Dateidifferenzen der bereits vorhandenen Branchhistorie enthalten keine Binärdateien.

Keine neuen Kandidaten unter `test-work/`, `build/`, `out/`, `.local-sdk/` oder `appdata/`. Die bestehenden Ignore-Regeln schließen SDK, Modelle/Buildcaches, AppImages, extrahierte AppDirs, Python-Caches und Testmedien aus. Das reale Paket, RIFE-Resultate, Renderdateien, Testprojekte und geschützte Referenzbäume bleiben lokal erhalten. Nicht `git add .` oder `git add -f` verwenden; spätere Dateifreigabe nach obiger expliziter Liste.

Bereits im Upstream-Repository vorhandene unveränderte Binärdateien, beispielsweise Stimmen/Windows-Libraries, sind kein neuer Bestandteil dieses Diffs und werden nicht gelöscht. Keine allgemeinen Erweiterungs- oder Cleanup-Regeln ändern, um solche Dateien nachträglich aus der Historie zu entfernen.

Neue Diffzeilen und unversionierte Quelltexte wurden auf E-Mail-Adressen, private Homepfade und typische Credential-Literale geprüft: keine abweichende Identität, kein privater Homepfad, kein entsprechender Credential-Treffer. Das ersetzt nicht die erneute Prüfung des tatsächlich gestagten Diffs nach Freigabe.

## 5. Reproduzierbarer MLT-/AppImage-Bau

Bestehenden, bereits qualifizierten Bauweg beibehalten: `appimage.sh` → gepinnter SDK-Container → `sdk-build.sh` → `mlt_overlay.py` → verifiziertes eigenes Repository/Installationsoverlay → `package-appimage.py`.

Der Builder prüft Archiv, MLT-Commit, Patch-, Rezept- und SDK-Fingerabdrücke, wendet den Patch ohne Fuzz im separaten Baum an und baut den Core mit den qualifizierten FP-Einstellungen. Paketbau verlangt gültigen Overlaynachweis; alter Core oder falsches Manifest werden zurückgewiesen. Offizielle Runtime und produktive Installation bleiben unangetastet. Patch und alle vier Bauwegdateien (zusammen fünf Dateien) deshalb atomar in G3.

Frischer Neubau und Negativguards sind bereits dokumentiert bestanden; die abschließende neue Paketregression bestätigt den tatsächlich ausgelieferten Core erneut. Die Berechnung ist für Linux x86_64 qualifiziert; Bitidentität verschiedener absoluter Buildpfade oder andere Plattformen wird nicht zugesagt.

Das bestehende Reviewpaket `5d523043-wip-73c80aeb` ist der technisch geprüfte WIP-Nachweis. Nach Freigabe und Erstellung der echten Commits ist ein neuer commitbezogener Bau und dessen Paketprüfung nötig. Ein alter WIP-Dateiname darf nicht als Beleg eines späteren main-/Commit-Pakets umetikettiert werden.

## 6. Abschließende tatsächlich ausgeführte Regression

An diesem vorbereiteten Produktstand keine Codeänderung vorgenommen; nachfolgende Läufe sind neu ausgeführt, nicht nur aus früheren Berichten übernommen:

| Prüfung | Ergebnis |
|---|---|
| native Suite gegen verifiziertes Core-Overlay |11/11 bestanden|
| Storage-Schutztests / Cleanup- und Abbruchschutz |5/5 und14/14 bestanden|
| tatsächliches AppImage-Paket: MLT-Framezuordnung und Pitch-Audio |643 Frames;134/135→204/205; beide Pitch-Audios zur Baseline identisch|
| SpeedZoom-GUI einschließlich neuer Blendfunktion |native1391 Fälle, Undo/Redo, Presets/Custom, Speichern/Neuladen und Queue-Exporte bestanden|
| ScrollText-GUI/HTML/Originalbytes/Encoding/Paste/Motion |bestehende native und echte GUI-/Exportprüfungen samt acht Richtungs-/Loopfällen bestanden|
| zusätzlicher nativer HTML-/Spacing-Test gegen Paketmodule |Format-/Encoding-/Warnungs-/Langtext-/Schatten-/Loop-/Seek-/Trim-/XML- und25/30/50/60-fps-Fälle bestanden|
| gemeinsamer echter GUI-/8×-RIFE-Ablauf |Cross-Undo/Redo und Neuladen bestanden|
| vorhandene vollständige1080p25/30/60- und4K-Referenzmaster |alle vier SHA-256 stimmen weiterhin mit dem vollständigen vorherigen Exportaudit überein|

Neue Reports: `test-work/reports/ae6a8a8d6ccf4c1abf62adfc3d06d55c/` (Gesamtregression mit sieben Befehlen) und `test-work/reports/4ed78da5a937424d8c8991cc210ca39f/` (zusätzlicher nativer HTML-Test). Es wurden in dieser Vorbereitung keine weiteren vollständigen HD-/4K-Exporte behauptet oder angefordert; deren vorherige vollständige Prüfung und jetzige Unverändertheit sind getrennt belegt.

Datei-/Herkunftsaudit: `test-work/reports/8688fc1cd2134b6b999b35630d1b0c53/`.
Maschinelle Schlussprüfung der sieben Gruppen, aller51 WIP-/111 Mergepfade,
unveränderter vorheriger WIP-Inhalte, HEAD und leerem Index:
`test-work/reports/5716eb0962e5438eafbf44c46a768738/`.

### Lokale Vergleichstests gegenüber voraussetzungsfreier CI

Einige Quellen sind absichtlich lokale Review-/Diagnosetreiber: `mlt_package_regression.py` und `integration_acceptance.py` verweisen derzeit auf den geschützten realen RIFE-Referenzbaum; `scrolltext_html_review.py` benötigt den alten Phase-1C-Vergleich; `speedzoom_blend_review.py` verlangt eine alte Modulbaseline. Diese ignorierten Medien gehören keinesfalls ersatzweise in Git.

Die vorhandene CI baut den gepinnten Core und führt die registrierte native Suite sowie ihre bestehenden Paket-/GUI-/ScrollTextprüfungen aus. Sie startet derzeit nicht automatisch alle neuen Reviewtreiber und die zwei zusätzlichen nativen Blend-/HTML-Ziele. GPU-/Desktop-/Artefakt-Voraussetzungen der lokalen Gesamtprüfung sind damit nicht durch einen grünen CI-Lauf ersetzt.

Vor einer späteren Erweiterung der CI sollten lokale Referenzpfade als explizite Fixture-Parameter bzw. synthetisch reproduzierbare Inputs angeboten werden; dies ist hier ein dokumentierter Folgepunkt, keine bereits implementierte Änderung. Die vorhandene CI darf für den PR in einem frischen Runner separat laufen. Keine externen GPU-Modelle oder großen Referenzvideos committen, um CI scheinbar vollständig zu machen.

## 7. Projektstatus und bekannte Grenzen

Der aktuelle Integrationsbericht und Status erfassen die technischen Erfolge vollständig. Nach wie vor offen bzw. begrenzt:

- Finale Sicht-/Hörabnahme des konkreten Pakets durch NanoTank ist nicht aus der technischen Abnahme abgeleitet.
- Unter dem geprüften Linux-Desktop alte Videoausgabe verwenden; neue Ausgabe weiterhin einfarbig. Teilweise englische Texte bleiben bestehen.
- RIFE benötigt externe Binary/Modell, Host-Python/FFmpeg und Vulkan. Spätere Rampenkeyframes ändern die Timeline-Cliplänge nicht automatisch.
- Der4K-Nachweis betrifft Komposition/Export mit HD-RIFE-Referenz, keine neue native4K-Inferenz; große MKV-Dateien wurden hier nicht erneut qualifiziert.
- Qt-HTML-Teilumfang, relative Heading-/Fontmetriken, geringe Alpha-Rundungen und vorhandene RGB-/YUV-Vorschaudifferenz bleiben dokumentiert.
- Keine ASan-/Valgrind-Prüfung, kein zusätzlicher FUSE-Doppelklicktest, keine Plattformqualifikation außerhalb Linux x86_64.

Details und konkrete Medien: [Integrationsabnahme](INTEGRATION-ACCEPTANCE.md). Alte Berichte behalten ihre damals gültigen Aussagen; neue Statusvorspänne dürfen sie nicht stillschweigend in heutige Abnahmen umdeuten.

## 8. Geplanter Ablauf nach ausdrücklicher Freigabe

1. Remote-IDs und vollständigen Status erneut prüfen. Bei neuen fremden Änderungen stoppen und sauber neu zuordnen; keine Pauschalaufnahme. Vorhandene Review-/Cachebestände erhalten.
2. Nur die freigegebenen Gruppen G1–G7 in obiger Reihenfolge herstellen. Den geteilten ScrollText-Treiber hunkweise aufteilen. Jede Staging-Auswahl gegen die Dateiliste und auf unbeabsichtigte Artefakte/Identitätsdaten prüfen. Dann erst die jeweils ausdrücklich autorisierten Commits mit NanoTank als Autor und Committer.
3. Zwischenstände passend prüfen, Gesamtbaum nach letzter Gruppe gegen den vorbereiteten Inhalt vergleichen. Aktuellen STATUS auf den dann tatsächlich erreichten Commit-/PR-Stand fortschreiben; heutige offene Freigaben nicht rückwirkend als erteilt markieren.
4. Frischen commitbezogenen SDK-/AppImage-Bau und Paket-/Kernregression ausführen. Bei erforderlicher separater Push-/PR-Freigabe diese abwarten; kein Push aus dieser Planfreigabe ableiten.
5. Falls autorisiert, Integrationsbranch normal ohne Force-Push veröffentlichen; vorhandenen PR prüfen oder PR mit Ziel GitHub-main öffnen. Der PR umfasst auch die zwölf bereits existierenden Branchcommits, nicht nur diese sieben Gruppen.
6. GitHub-PR-CI, inhaltlichen Review und finale Sicht-/Hörabnahme abwarten. Empfohlen ist ein normaler Merge-Commit, um die vorhandene publizierte Historie und die nachvollziehbaren Gruppen zu erhalten; kein eigenmächtiger Squash/Rebase.
7. Merge nach main ausschließlich nach expliziter Mergefreigabe. Falls main zwischenzeitlich fortschreitet, Aktualisierung/Konflikte separat prüfen und erneut testen. Lokalen alten main nicht resetten oder als maßgeblichen Stand verwenden. Kein Release ohne eigenen Auftrag.

**Heutiger Endpunkt:** Plan und Dateizuordnung liegen vor, abschließende Regression bestanden, Staging-Area weiterhin leer. Keine der obigen Git-Mutationen ist bereits autorisiert oder ausgeführt.

## Anhang A – Gesamte betroffene Dateiliste

„Historie“ bedeutet bereits in den zwölf Branchcommits gegenüber aktueller GitHub-main enthalten; diese Dateien werden nicht erneut komplett committed. Eine zusätzliche Gruppenangabe bezeichnet den heutigen WIP-Anteil. „nur Historie“ hat keinen neuen WIP-Anteil. Die neue Plan-Datei selbst gehört zu G7.

| Datei | vorhandene Branchhistorie | neue Commit-Gruppe/Hunks |
|---|---|---|
|`.github/workflows/nanotank-linux.yml`|ja|nur Historie|
|`.gitignore`|ja|nur Historie|
|`AGENTS.md`|ja|nur Historie|
|`STATUS.md`|ja|G7|
|`extensions/CMakeLists.txt`|ja|G6|
|`extensions/README.md`|ja|G7|
|`extensions/build/integration-sdk.sh`|ja|nur Historie|
|`extensions/build/mlt_overlay.py`|nein|G3|
|`extensions/build/package-appimage.py`|ja|G3|
|`extensions/build/repository.py`|nein|G3|
|`extensions/build/run-integration-review.sh`|ja|nur Historie|
|`extensions/build/sdk-build.sh`|ja|G3|
|`extensions/docs/ARCHITECTURE.md`|ja|G7|
|`extensions/docs/INTEGRATION-ACCEPTANCE.md`|nein|G7|
|`extensions/docs/INTEGRATION-MERGE-PLAN.md`|nein|G7|
|`extensions/docs/NANOTANK-INTEGRATION.md`|ja|nur Historie|
|`extensions/docs/PRODUCT-VISION.md`|ja|nur Historie|
|`extensions/docs/QUALITY-OPTIMIZATION-PLAN.md`|nein|G7|
|`extensions/docs/RIFE-FRAMERATE-FIX.md`|ja|nur Historie|
|`extensions/docs/RIFE-PHASE-1.md`|ja|nur Historie|
|`extensions/docs/RIFE-PHASE-1B-REAL.md`|ja|nur Historie|
|`extensions/docs/RIFE-PHASE-1B.md`|ja|nur Historie|
|`extensions/docs/RIFE-PHASE-2.md`|ja|nur Historie|
|`extensions/docs/RIFE-PHASE-3.md`|ja|nur Historie|
|`extensions/docs/RIFE-PROGRESSIVE-EXPORT.md`|ja|nur Historie|
|`extensions/docs/RIFE-QUALITY-PHASE-1.md`|nein|G7|
|`extensions/docs/RIFE-QUALITY-PHASE-2.md`|nein|G7|
|`extensions/docs/RIFE-RANGE-ANALYSIS-FIX.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-ARCHITECTURE.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-BACKLOG.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-FONTSIZE-FIX.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-HTML-OPTIMIZATION.md`|nein|G7|
|`extensions/docs/SCROLLTEXT-LENGTH-FIX.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-PHASE-1A.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-PHASE-1B.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-PHASE-1B1.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-PHASE-1C.md`|ja|nur Historie|
|`extensions/docs/SCROLLTEXT-POSITION.md`|ja|nur Historie|
|`extensions/docs/SESSION-HANDOFF.md`|ja|G7|
|`extensions/docs/SPEEDZOOM-BLEND.md`|nein|G7|
|`extensions/docs/STORAGE-MAINTENANCE.md`|ja|nur Historie|
|`extensions/docs/TEST-CLEANUP.md`|ja|G7|
|`extensions/mlt-patches/README.md`|nein|G7|
|`extensions/mlt-patches/timeremap-frame-precision.patch`|nein|G3|
|`extensions/mlt/factory.c`|ja|nur Historie|
|`extensions/mlt/scrolltext/producer_scrolltext.cpp`|ja|nur Historie|
|`extensions/mlt/speedzoom/speedzoom_blend.h`|nein|G4|
|`extensions/mlt/speedzoom/transition_speedzoom.c`|nein|G4|
|`extensions/prototypes/rife/README.md`|ja|nur Historie|
|`extensions/prototypes/rife/check_ramp.py`|ja|nur Historie|
|`extensions/prototypes/rife/export_existing.py`|ja|nur Historie|
|`extensions/prototypes/rife/ffv1.py`|ja|nur Historie|
|`extensions/prototypes/rife/gui_worker.py`|ja|nur Historie|
|`extensions/prototypes/rife/interpolate.py`|ja|nur Historie|
|`extensions/prototypes/rife/review.py`|ja|nur Historie|
|`extensions/prototypes/rife/verify_mlt.py`|ja|nur Historie|
|`extensions/rife/rampplan.h`|ja|nur Historie|
|`extensions/rife/rife.qrc`|ja|nur Historie|
|`extensions/rife/rifedialog.cpp`|ja|G2|
|`extensions/rife/rifedialog.h`|ja|nur Historie|
|`extensions/scrolltext/scrolltextdocument.h`|ja|G5|
|`extensions/scrolltext/scrolltexthtml.h`|nein|G5|
|`extensions/scrolltext/scrolltextmotion.h`|ja|nur Historie|
|`extensions/scrolltext/scrolltextproducerwidget.cpp`|ja|G5|
|`extensions/scrolltext/scrolltextproducerwidget.h`|ja|G5|
|`extensions/scrolltext/scrolltextshadow.h`|ja|nur Historie|
|`extensions/tests/application.py`|ja|nur Historie|
|`extensions/tests/cleanup_inventory.py`|ja|nur Historie|
|`extensions/tests/cleanup_selftest.py`|ja|nur Historie|
|`extensions/tests/filelease.py`|ja|nur Historie|
|`extensions/tests/integration.py`|ja|G6|
|`extensions/tests/integration_acceptance.py`|nein|G6|
|`extensions/tests/integration_core_rebuild.py`|nein|G6|
|`extensions/tests/integration_playback.py`|ja|nur Historie|
|`extensions/tests/integration_selftest.cpp`|ja|G6|
|`extensions/tests/mlt_overlay_regression.py`|nein|G6|
|`extensions/tests/mlt_package_regression.py`|nein|G6|
|`extensions/tests/mlt_rounding_candidate.py`|nein|G6|
|`extensions/tests/render.py`|ja|G1|
|`extensions/tests/rife_framerate.py`|ja|nur Historie|
|`extensions/tests/rife_gui.py`|ja|G6|
|`extensions/tests/rife_quality_regression.py`|nein|G6|
|`extensions/tests/rife_ramp_oracle.py`|ja|nur Historie|
|`extensions/tests/rife_range.py`|ja|nur Historie|
|`extensions/tests/rife_selftest.cpp`|ja|G6|
|`extensions/tests/rife_time_probe.c`|nein|G6|
|`extensions/tests/rife_timing_diagnosis.py`|nein|G6|
|`extensions/tests/rife_worker.py`|ja|nur Historie|
|`extensions/tests/scrolltext-formatted.html`|ja|nur Historie|
|`extensions/tests/scrolltext.cpp`|ja|nur Historie|
|`extensions/tests/scrolltext_e2e.py`|ja|G1 + G6|
|`extensions/tests/scrolltext_html.cpp`|nein|G6|
|`extensions/tests/scrolltext_html_review.py`|nein|G6|
|`extensions/tests/scrolltext_motion.cpp`|ja|nur Historie|
|`extensions/tests/scrolltext_regression.py`|ja|nur Historie|
|`extensions/tests/scrolltext_selftest.cpp`|ja|G6|
|`extensions/tests/scrolltext_shadow.cpp`|ja|nur Historie|
|`extensions/tests/shotcut_selftest.cpp`|nein|G6|
|`extensions/tests/speedzoom_blend.c`|nein|G6|
|`extensions/tests/speedzoom_blend_review.py`|nein|G6|
|`extensions/tests/speedzoom_preview.c`|nein|G6|
|`extensions/tests/storage_selftest.py`|nein|G1|
|`extensions/tests/visual.py`|ja|nur Historie|
|`extensions/tests/workspace.py`|ja|nur Historie|
|`extensions/transitions/videotransition.cpp`|nein|G4|
|`src/main.cpp`|ja|nur Historie|
|`src/mainwindow.cpp`|ja|nur Historie|
|`src/models/audiolevelstask.cpp`|ja|nur Historie|
|`src/openotherdialog.cpp`|ja|nur Historie|
|`src/widgets/lumamixtransition.cpp`|nein|G4|
|`src/widgets/lumamixtransition.h`|nein|G4|

## Anhang B – Bereits vorhandene, nicht umzuschreibende Branchcommits

Nur Commit-IDs und sachliche Betreffe; keine Autoren-/Committer-Identitäten aus der Historie abgerufen.

```text
5d52304 Consolidate storage management and document safe maintenance
9b096c6 Record verified integration AppImage and manual review instructions
05e8806 Verify combined NanoTank extensions and isolate review packaging
2afe402 Merge accepted RIFE SpeedRamp and cleanup alongside ScrollText
51d694b Integrate accepted ScrollText Phase 1C
22e5fca Document successful RIFE Phase 3 user acceptance
086b662 Integrate approved RIFE SpeedRamp with independent source framerates
a88e394 Complete accepted ScrollText Phase 1C with font size and timeline length fixes
51a53d7 Add accepted ScrollText rich text editing and optional native shadow
bac794f Fix ScrollText generator menu and complete default credits duration
061bf95 Add native ScrollText phase 1A integration and handoff
a46a595 Document ScrollText phase 0 architecture and phase 1A handoff
```
