# SpeedZoom P1 – aktueller Einstieg (24.10.2026)

Checkout `~/Projekte/ShotcutNanoTank`, Branch `feature/speedzoom-p1`, Basis
`main` nach Merge von PR #1 (`5560c98`). Native Bildtransformation und UI sind
implementiert. `STATUS.md` und den P1-Abschnitt in `ARCHITECTURE.md` lesen.
Lokaler Build ist nach Umzug neu konfiguriert; archivierte `*-before-move`-Caches
nicht wiederverwenden. SDK-Pfade `/work` sind absichtlich containerbezogen.

P1-Tests: `ctest --test-dir build/local --output-on-failure`,
`python3 extensions/tests/render.py`, `python3 extensions/tests/application.py`.
Qt-Test außerhalb restriktiver Sandbox mit isolierten Appdaten ausführen.
Valgrind-Pixeltest: `valgrind --error-exitcode=99 --leak-check=full
build/local/extensions/extension_zoom_image build/local/extensions`.
Keine produktive Installation oder deren Einstellungen verändern.

AppImage-CI vollständig bis zum Testartefakt verfolgen. Kein Merge/Release.
Identität für Autor UND Committer: NanoTank mit der festgelegten Noreply-Adresse.
Historische P0-Hinweise folgen; Merge-/Branch-/Pfadangaben darin sind überholt.

# Wiederaufnahme einer Codex-/ChatGPT-Sitzung

1. Im Checkout **NanoTank/shotcut** arbeiten. `git remote -v` und
   `git status --short --branch` prüfen. Aktiver Entwicklungsbranch:
   `feature/speedzoom`; Ausgangsbasis `main`, nicht `master`.
2. `STATUS.md`, `extensions/README.md` und `extensions/docs/ARCHITECTURE.md`
   vollständig lesen. Der ursprüngliche README-Teil darunter stammt von Upstream.
3. `extensions/docs/PR1-REVIEW.md` nennt übernommene und korrigierte Teile aus
   `ShotcutPlugins` PR #1. Dieses Repository ist nur noch historische Quelle.
4. Keine Entwicklungen zurück ins alte Repository kopieren. Alle aktiven nativen
   Dienste, UI-Helfer, Tests und Buildtreiber haben ihre Quelle in `extensions/`.
5. Vor P1 zuerst die P0-Tests ausführen und den Stand des Fork-PRs prüfen.
   P0 schneidet A/B; fehlender Zoom ist derzeit bewusst und kein bestandener P1.
6. Nach wesentlichen Änderungen Tests, Befunde und Blocker in `STATUS.md`
   aktualisieren und prüfbare Zwischenstände im Featurebranch committen/pushen.
   Architekturentscheidungen hier oder in `ARCHITECTURE.md` ergänzen.
7. `master` nicht verändern, `main` nicht direkt überschreiben, keine
   automatischen Releases oder Upstream-Merges. Änderungen per PR vorlegen.

Die lokalen SDKs, Laufzeitpakete und Artefakte sind ignoriert. Ihre unveränderlichen
Eingaben stehen in `extensions/build/*.lock.json`. Fehlen lokale Dateien, die
zugehörigen Vorbereitungsbefehle mit `--download` verwenden; keine systemweite
Installation als stillschweigende Abkürzung durchführen.

Aktueller Review: [NanoTank/shotcut PR #1](https://github.com/NanoTank/shotcut/pull/1).
Nicht mit dem historischen PR #1 in `ShotcutPlugins` verwechseln.
Die neuen [AppImage-Checks](https://github.com/NanoTank/shotcut/actions/workflows/nanotank-linux.yml)
müssen anhand ihres tatsächlichen letzten Ergebnisses beurteilt werden.

Geprüfte lokale Remotes: `origin` zeigt auf `NanoTank/shotcut` (HTTPS zum Lesen,
SSH zum Pushen). Der vorhandene SSH-Zugang wurde verwendet, weil der CLI-
HTTPS-Token keine Workflow-Dateien schreiben darf. `upstream` zeigt zum Lesen
auf `mltframework/shotcut`; seine Push-URL ist lokal auf `DISABLED` gesetzt.
Keine globalen Git-Einstellungen oder GitHub-Berechtigungen wurden geändert.
