# Aktuell: AE-Warp-Prototyp vor visueller Freigabe

NanoTank verlangt jetzt die tatsächliche Wirkung des konkreten AE-Tutorials.
Die bisherige Peak-/Advektionsarchitektur gilt dafür als nicht geeignet.
Zuerst `extensions/prototypes/ae-warp/README.md` lesen. Nur eine kleine Offline-
Studie; bestehender nativer Code/Projekte bleiben unverändert. A 1→3, B 0,25→1,
26 Frames / 30 FPS, Transform-Shutter 360°, Mirror Tile 400 %, Lens bis FOV 160.
Noch unbestätigte Referenzdetails ausdrücklich nicht als rekonstruiert ausgeben.

**Keine endgültige Integration, Optimierung oder volle CI-/AppImage-Matrix vor
NanoTanks visueller Freigabe.** Prototyp-Push mit `[skip ci]`, bestehender PR #3,
kein Merge/Release. Danach Rückwärtskompatibilität über expliziten versionierten
Stil prüfen; keine automatische Umdeutung bestehender Legacy-Projekte.
Vergleichsdaten: `build/ae-warp-prototype/index.html` sowie
`{card,photo}/review.html`, `comparison-loop.mp4` und `review-bundle.zip`.
Kleine Prüfungen und vier native Baseline-Renders bestanden; acht Offline-
Varianten gerendert, 248,9 s NumPy bei 640×360 (kein nativer Benchmark).
Noch kein bestätigter Original-Tutorial-/AE-Framevergleich. Nicht als visuell
freigegeben oder endgültig integriert ausgeben.
Die bisherigen Abschnitte/Artefakte darunter sind historische P2-Iterationen,
keine Abnahme des jetzt verlangten AE-Stils.

---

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

## Abgeschlossene Prüfung dieser Fassung

Implementierung `4b37580`, AppImage-CI #26 vollständig erfolgreich:
https://github.com/NanoTank/shotcut/actions/runs/40116582857

Getestete AppImage (inklusive SHA-Datei/Manifest):
https://github.com/NanoTank/shotcut/actions/runs/40116582857/artifacts/12570397316

`Shotcut-NanoTank-0d25534a-x86_64.AppImage`, SHA-256
`23f7c3b81905c60e5c329dded8b9a796171168b81bcd3147e7424f18459fc056`.
0d25534a ist der synthetische CI-Prüfmerge aus main f67db69 und Feature 4b37580,
kein tatsächlicher Merge. Manifest sauber. Native Tests 6/6, ASan/UBSan/LSan
auch mit ungeraden HD-/4K-Puffern, Valgrind 0 Fehler/0 Bytes, volle Exportmatrix
und 36 Leistungsfälle/acht HD-/4K-Exporte erfolgreich. Zwei echte isolierte
AppImage-Anwendungs-/Auftragsläufe auf Kubuntu plus komplette Paket-Exportmatrix
erfolgreich; normale/niedrige Priorität mit vollständiger Video-/Audioidentität.

Lokale Host-MLT-7.36.1-Läufe hatten sporadische Leerausgaben/Timeouts; diese sind
als fehlgeschlagen dokumentiert und nicht als behoben ausgegeben. Der gebündelte
Renderer bestand seine gesonderten Pakettests. Node.js fehlt für die nicht
lokal ausgeführten Upstream-JavaScript-Tests. Präzise Messwerte, Logs und
weitere Grenzen in STATUS.md. Bei 100 %: 3-s-Referenz etwa 1,1 s/540p,
3,4 s/1080p, 10,9 s/4K; keine 4K-Echtzeitgarantie. Keine produktiven Änderungen.

CI-Fotografie-/Videodiagnosen:
https://github.com/NanoTank/shotcut/actions/runs/40116582857/artifacts/12569407515
Lokal `build/p2-final-diagnostics/build/p2-visual/photographic/review.html`.
Die Bilder am Peak wirklich ansehen: ganze Bildstruktur wird radial transportiert,
100 % hat dort keinen unverzerrten Kern. Keine P3-Überblendung implementieren.
PR #3 nicht mergen; visuelle Kubuntu-Abnahme durch NanoTank steht aus.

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
