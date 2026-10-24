# SpeedZoom P2 – aktueller Einstieg (24.10.2026)

Checkout `~/Projekte/ShotcutNanoTank`, Branch `feature/speedzoom-p2`, Basis
`main` nach Merge von PR #2 (`f67db69`). Die aktuelle P2-Fassung nimmt Shutter-Zooms ausschließlich aus der echten
P1-Kurve innerhalb gültiger Phasen. 55 % aktueller Bildkern, 45 % Belichtung,
adaptiv 4–24 Samples. Kein unabhängiger Span oder 1x-Clamping mehr.
P1 wurde von NanoTank unter Kubuntu
abgenommen. P2 fügt nur radialen Motion Blur hinzu; keine Kurven/Presets/Blend.
`STATUS.md` und die P2-Architektur lesen; sie enthalten Ergebnisse und Grenzen.

- Native P1-/P2-Tests: `ctest --test-dir build/local --output-on-failure`.
- Blur-off ist bytegleich zur eingefrorenen P1-Referenz in `tests/reference_p1.c`.
- `python3 extensions/tests/render.py` bzw. mit `--bundle` für das Paket:
  P1-Oracle plus phasenbegrenzte Belichtung/Richtung/Audio bei allen vier FPS.
- Qt-Anwendungstest mit isolierten Daten außerhalb restriktiver Sandbox:
  `python3 extensions/tests/application.py` (oder `--appdir`); echte normale/
  niedrige EncodeJobs, OS-Priorität und identische Video-/Audio-Prüfsummen.
- `visual.py --bundle ...` erzeugt 3-Sekunden-/8×-Videos sowie alle 19 frühen
  Vergleichsframes, early-review.html und early-tracking.csv; Kern folgt P1. `benchmark.py --bundle ...
  --exports` misst Decode+Transition und exportiert kurze HD-/4K-Fälle.
- Reiner Kernel: `build/local/extensions/extension_blur_image
  build/local/extensions --benchmark`; JSON-Zeilen, keine Echtzeitgarantie.
- Valgrind: `valgrind --error-exitcode=99 --leak-check=full
  build/local/extensions/extension_blur_image build/local/extensions`.

Blur 0 % erhält exakt P1. Dienststandard 60 % gilt auch beim Öffnen alter Projekte
ohne Property. Zoom 1 und <=2 Frames bleiben scharf. Bei stark verschiedenen
Inhalten bleibt der harte Schnitt sichtbar; keine Mischung ohne Abstimmung.
Linux-Auftragspriorität wird vor exec im Kindprozess gesetzt, ohne Host-nice
mit gebündeltem LD_LIBRARY_PATH. Neue Videoausgabe und produktive
Installation/Einstellungen nicht verändern.
Alte `*-before-move`-Buildcaches nicht benutzen; SDK `/work` ist beabsichtigt.
AppImage-CI bis zum getesteten Artefakt verfolgen; aktuelle Links in `STATUS.md`.
Commits nur als NanoTank mit Noreply-Adresse; kein Merge/Release.

Historische P0-Hinweise darunter sind hinsichtlich Branch/Merge/Phase überholt.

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
