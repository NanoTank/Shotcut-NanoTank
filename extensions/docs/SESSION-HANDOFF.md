# SpeedZoom P2 – Warp-Streak-Korrektur (24.10.2026)

Checkout `~/Projekte/ShotcutNanoTank`, ausschließlich `feature/speedzoom-p2` und
PR #3. Basis main `f67db69`. Kein Merge/Release. NanoTank hat P1 und das letzte
Zoom-Timing abgenommen; die bisherige weiche 55/45-Integration war visuell zu schwach.

Aktuell: frühe P1-Geometrie plus räumlicher, quellbildabhängiger Peak-Transport;
zum Peak geht das gesamte Bild in radial verzerrte Streifen über. Kein lesbarer
P1-Kern als separate Ebene am Peak (bei 100 % vollständig ersetzt). Lange gerichtete Trails, adaptive 3–10 Halbauflösungs-Durchgänge,
Premultiplied-Alpha und Screen-Komposition. Kein künstlicher Lichtstrahl und
kein Crossfade. Die gültige P1-Belichtung misst reale Bewegung, extrapoliert aber
keine historischen Zoomzustände. Architektur enthält Formeln und Grenzen.

- `cmake --build build/local --parallel 6`, `cmake --install build/local`,
  `ctest --test-dir build/local --output-on-failure`.
- `python3 extensions/tests/render.py [--bundle ...]`: bisherige P1-YUV-Tests,
  neue unabhängige räumliche RGB-Referenz, Audio und vier FPS.
- `python3 extensions/tests/application.py [--appdir ...]`: außerhalb restriktiver
  Sandbox; echte JobQueue-Exporte normal/niedrig, OS nice=0/3, Video-/Audioidentität,
  UI-Position, Undo/Redo, Speichern/Öffnen. Nur frischer Marker plus vollständig
  dekodierbare Dateien gelten als Erfolg. Ein lokaler Lauf lieferte eine leere
  Low-Datei trotz Exit 0; die Dateiprüfung fing das ab. Wiederholung bestand.
- `python3 extensions/tests/prepare-visual.py --download`, danach
  `visual.py --bundle ...`: synthetische und echte fotografische Vergleiche,
  3 s / 8x / 50 %, 0/60/100, volle erste 25 %, Peak-/Richtungsvergleich.
  Lokale neue Vergleiche: `build/p2-dissolve-final-visual`, CI: `build/p2-visual`.
- Frühe weiße Kernposition am hellsten Plateau prüfen; Halbhelligkeitskontur
  darf durch lange Trails wachsen. Am Peak muss sich der Kern tatsächlich
  auflösen. Tests weisen die frühere reine Auflage zurück. Normierte radiale
  Advektion: A schaut nach innen und streckt nach außen, B umgekehrt;
  dissolve=amount^0.6*phase^6, bei 100 % am Switch exakt 1.
- Die frühere Fassung cda7eae erhielt den ganzen Kern und ist nach der finalen
  Zieldefinition überholt. Deren CI/Artefakt ist kein aktueller Abnahmenachweis.
- `benchmark.py --bundle ... --exports`: FPS-/HD-/4K-Matrix und kurze Exporte.
  Kernelbenchmark über `extension_blur_image ... --benchmark`. Keine reine
  Renderwandzeit als interaktive Echtzeitgarantie ausgeben.
- ASan/UBSan/LSan außerhalb ptrace-Sandbox; Valgrind separat.
  Native `extension_blur_image <module-dir> --stress` prüft ungerade HD-/4K-
  Alpha-Puffer bei allen FPS/Wechselpunkten; auch als CTest `extension_blur_stress`. Aktuelle Ergebnisse
  und AppImage-/Diagnoselinks in STATUS.md prüfen.

Blur 0 ist bytegleich P1, Zoom 1/Endpunkte/<=2 Frames scharf. Parameter/UI,
Projektformat und Linux-Exportfix bleiben erhalten: direkte Renderer-Ausführung,
setpriority im Kind, kein Host-nice mit gebündelter libsystemd. Produktive
Installation und Einstellungen sowie neue Videoausgabe nicht verändern.
Dichte helle Motive können Fächer erzeugen; starke Inhaltssprünge bleiben sichtbar.
Keine P3-Mischung ohne Auftrag. Artefakt vor Abschluss vollständig testen.
Git-Identität ausschließlich NanoTank mit festgelegter Noreply-Adresse.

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
