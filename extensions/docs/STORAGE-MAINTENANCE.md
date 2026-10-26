# Speicheranalyse und sichere Konsolidierung (26.10.2026)

Copyright (C) 2026 NanoTank.

## Gemessene Bilanz

Messung mit `lstat`, tatsächlich allokierten Blöcken (`st_blocks * 512`), ohne
Symlink-Ziele mitzuzählen und mit globaler Deduplizierung nach Gerät/Inode.
Verzeichnis- und Symlink-Blöcke sind enthalten. Damit werden Hardlinks einmal
gezählt; eine mehrfach verlinkte Datei ist nicht mehrfach freigebbarer Platz.

| Kennzahl | Bytes | GiB |
|---|---:|---:|
| Projektordner vor Bereinigung |27.064.774.656|25,21|
| Netto freigegebene Artefaktblöcke |7.151.017.984|6,66|
| Projektordner nach Bereinigung |19.923.689.472|18,56|
| Tatsächliche Abnahme der Ordnerbelegung |7.141.085.184|6,65|

Die Differenz von9.932.800 Bytes zwischen freigegebenen Artefaktblöcken und
Ordnerabnahme entspricht den zusätzlich aufbewahrten Audit-/Diagnosebeständen
und Verzeichnisänderungen. Neue Symlinks belegen75.931.648 Bytes; diese wurden
bereits von der freigegebenen Summe abgezogen. Freier Platz des gesamten
Dateisystems wurde zusätzlich aufgezeichnet, ist wegen anderer Aktivitäten aber
nicht die verlässliche projektbezogene Bilanz. Keine vermeintliche Freigabe nur
wegen Entfernen eines zusätzlichen Hardlinks behauptet.

Die fünf größten verbleibenden Top-Level-Verzeichnisse:

| Verzeichnis | Allokierte Bytes | GiB |
|---|---:|---:|
|`build/`|13.867.102.208|12,91|
|`test-work/`|2.649.501.696|2,47|
|`out/`|2.006.167.552|1,87|
|`.local-sdk/`|885.137.408|0,82|
|`staging/`|206.422.016|0,19|

`appdata/` liegt bei rund159MiB; `.git/` bei rund42MiB. Es wurde keine bestimmte
Zielgröße erzwungen. Die Messung enthält die bis dahin angelegten Belege;
anschließende kleine Markdown-/Berichtsänderungen verändern die Bytezahl geringfügig.

## Was geändert und entfernt wurde

Alle Aktionen hatten zuerst eine gespeicherte per-Datei-Liste mit Pfad,
Eigentümer, Inode, Hardlinkzahl, Größe, Zeitstempel und SHA256. Unmittelbar vor
Anwendung erneute Prüfung. Tracked Dateien ausgeschlossen. Exklusive Linux-
Dateileases prüfen auch Leser/Mappings in Prozessen, deren `/proc` nicht lesbar
ist. Geöffnete oder geänderte Kandidaten werden erhalten. Der Host-Prozesscheck
fand keine Projektdateiverweise; sieben Prozesse waren nicht vollständig lesbar,
weshalb der Kernel-Lease-Schutz maßgeblich blieb. Keine fremden Prozesse beendet.

- **18.602** byteidentische Bibliotheks-/Ressourcenkopien aus neun alten
  Laufzeitbündeln durch relative Symlinks auf die bereits vorhandene gepinnte
  `.local-sdk/runtime/Shotcut.app` ersetzt. Sämtliche alten Reviewpfade und
  Startprogramme bleiben erhalten. Individuelle Shotcut-Binaries, eigene Module,
  Wrapper und veränderte Ressourcen wurden nicht durch andere Versionen ersetzt.
  Kein neuer SDK-/Content-Cache angelegt und keine Hardlink-Schreibkopplung erzeugt.
- Den erzeugten Paketbaum `build/integration-appimage/Shotcut.AppDir` per genauer
  Dateiliste entfernt. Kopien wurden gegen Seed/Installationsbestand und erzeugte
  Metadaten geprüft; die vollständige AppImage war zuvor SHA256-verifiziert.
  Keine eingehenden Symlinks auf diesen Paketbaum vorhanden. Der aktuelle
  Review-Launcher verwendet ausschließlich die selbständige AppImage in `out/`.
- Nur erneut erzeugbare `.o`-Dateien aus `build/local`, `build/sdk`,
  `build/rife-phase2-sdk`, `build/local-before-move` und `build/plain-before-move`
  entfernt. CMake-Provenienz geprüft; bei den umgezogenen Altständen zusätzlich
  ELF-Relocatable-Format. Konfigurationen, alte Programme, Module und Berichte
  bleiben erhalten. Der aktuelle gemeinsame `build/integration-sdk` bleibt vollständig.
- Root-eigene SDK-Objekte in einem getrennten Dry-Run/Anwendungsschritt im selben
  gepinnten Build-Container behandelt; kein Umgehen des Dateieigentümerschutzes.
  Die bekannten erzeugten Integrations-SDK-/Installations-/MLT-Konfigurationsdateien
  danach dem Projektbenutzer zugeordnet. Keine Symlink-Ziele verändert und
  Shotcut-Binärhash vor/nach dieser Eigentümerkorrektur gleich.
- Zwei eindeutig diagnostizierte, überholte native-/Bildhash-Testfehler über
  `Registry.approve()` und `Registry.remove()` bereinigt; kleine Diagnosen erhalten.
  Ein anderer fehlgeschlagener Lauf enthält ein fertiges RIFE-MOV: ausdrücklich
  erhalten, obwohl er sonst ein Bereinigungskandidat gewesen wäre.
- Große genaue Auditpläne verlustfrei als JSON/Gzip archiviert. Komprimierte
  Dateiliste und tatsächliches Aktionsjournal gegeneinander geprüft.

Insgesamt24.504 per-Datei-Aktionen im Buildbestand:18.602 gemeinsame Verweise und
5.902 entfernte Artefaktpfade. Kein pauschales `git clean`, kein Ordner-`rm -rf`,
keine Löschung unbekannter Dateien. Die zentrale Registry verwendet für ihre
zuvor registrierten eigenen Testverzeichnisse weiterhin ihren bestehenden
Lease-/Token-/Pfad-/Git-Schutz.

## Bewusst erhaltene große Bestände

- Aktuelle AppImage `out/nanotank-integration/Shotcut-NanoTank-05e8806e-x86_64.AppImage`
  samt Pointer, Prüfsumme und Manifest; der Review-Launcher bleibt unverändert.
- Gemeinsames manuelles Projekt, synthetische Quelle, verwendetes RIFE-Ergebnis
  und Exporte unter `test-work/integration/combined-o_p95l4b/`; auch die
  Desktop-Vergleichsbilder und anderen ausdrücklich gehaltenen Reviewläufe.
- Alle fertigen RIFE-Ergebnisse, bisherigen RIFE-Prüfprojekte und Vergleichsexporte.
  Persönliche Videos und verwendete RIFE-Binary/Modelle außerhalb des Repositorys
  wurden weder verändert noch bereinigt. Keine Modell-/GPU-/Docker-Cache-Purge.
- Alte komprimierte Review-AppImages in `out/`, besondere Referenzbinaries,
  freigegebene Vergleichsvideos/-bilder sowie alte Phase-1C-/SpeedZoom-/RIFE-
  Reviewprogramme. Ihre Medien und Hashreferenzen bleiben nachvollziehbar.
  `build/` bleibt deshalb trotz Konsolidierung mit Abstand der größte Bestand.
- Eine vollständige gepinnte portable Qt-/MLT-/FFmpeg-Laufzeit sowie Downloads,
  MLT-Header und kleiner Host-SDK-Bestand unter `.local-sdk/`. Letzterer hat eine
  andere Qt-/MLT-ABI als der portable SDK und wird nicht damit vermischt.
- Ein vollständiger gemeinsamer portabler Build-/Installationsbestand:
  `build/integration-sdk` und `build/integration-install`. Alte native Host-Programme,
  `staging/`, Anwendungsdaten, Quellcode und gesamte Git-Historie bleiben erhalten.

Die Laufzeit-Symlinks der alten Reviewbündel benötigen nun den gemeinsamen
`.local-sdk/runtime/Shotcut.app`-Bestand. Diesen nicht separat löschen.
Die aktuelle Integrations-AppImage ist davon unabhängig.

## Dauerhafte Maßnahmen

`extensions/build/sdk-build.sh` und der bisher separate Integrationseinstieg
verwenden jetzt beide denselben `build/integration-sdk`-/`integration-install`-
Bestand. Der Integrationseinstieg delegiert nur noch. Direkte Containeraufrufe
wechseln zum Projektbenutzer, damit keine weiteren root-eigenen Buildbäume
entstehen. CI und paketbezogene Testdefaults zeigen auf denselben SDK-Pfad.
Der bestehende lokale Host-Build bleibt ein expliziter alternativer ABI-Prüfweg;
er startet nicht automatisch zusätzlich zum portablen Build.

`package-appimage.py` verwendet standardmäßig `Workspace('packaging', 'appimage')`:
Paketbaum nach erfolgreichem Packen zentral bereinigen, AppImage/Manifest in `out/`
behalten. Unterprozesse über die vorhandene Workspace-Prozessverwaltung.
`--keep-for-review` hält ausdrücklich einen manuellen Paketbaum; ein expliziter
`--appdir` muss frisch/leer sein. Vorhandene AppImages werden nicht überschrieben; die Prüfung erfolgt vor dem
Anlegen eines neuen großen Paketbaums, damit ein wiederholter Aufruf nicht
jedes Mal einen weiteren Diagnose-Paketbaum hinterlässt.

Auch direkte Aufrufe von `scrolltext_e2e.py` verwenden ohne explizites `--output`
jetzt Workspace, zentrale Prozessverwaltung und `success()`. Der bisherige
Regressionstreiber verwaltet seinen bereits registrierten Ausgabeordner weiter.
Für manuelle Prüfläufe `--keep-for-review` verwenden. Bestehende Referenzpfade
werden nicht stillschweigend adoptiert oder automatisch gelöscht.

Die neue Speicheranalyse/-konsolidierung erweitert die bestehende
`cleanup_inventory.py`, verwendet denselben Lease-Helfer und speichert komprimierte
per-Datei-Pläne. Zuerst Dry-Run, anschließend ausschließlich den geprüften Plan:

```bash
python3 extensions/tests/cleanup_inventory.py --storage-report test-work/reports/NEUER-NAME
python3 extensions/tests/cleanup_inventory.py --apply-storage-plan test-work/reports/NEUER-NAME/storage-plan.json.gz
```

Manuelle/fehlgeschlagene Läufe und persistent gewählte Benutzerergebnisse bleiben
bewusst prüfpflichtig. Keine zeitgesteuerte Löschung unbekannter Daten. Erfolgreiche
automatische Tests und Paketbäume sammeln standardmäßig keine Medien mehr an;
gewollt gehaltene Reviews dürfen erst nach ausdrücklicher Freigabe bereinigt werden.
Registry-Übersicht und geschützter Dry-Run: `python3 extensions/tests/workspace.py list`
und `python3 extensions/tests/workspace.py cleanup`.

## Tatsächliche Nachprüfung und Belege

- Neue gezielte Speicher-Schutztests5/5: veränderte/geöffnete Dateien erhalten,
  aktueller SDK geschützt, genaue Objektlöschung und inhaltsgleicher Laufzeitverweis.
- Bestehende Cleanup-Schutzsuite14/14 bestanden. Eine zuerst gefundene Abrechnung
  leerer Listen bei übersprungenen Dateien korrigiert und gezielt erneut geprüft.
- Direkter Fließtext-Qt-/HTML-/100-Frame-Exporttest mit dem neuen Standardpfad
  bestanden; Arbeitsdaten anschließend automatisch entfernt. Keine Produktänderung.
- Shell-/Python-Syntax, CLI-Hilfe und `git diff --check` geprüft. Kein neuer
  vollständiger SDK-/AppImage-Build und keine neue Render-/Frameratenmatrix.
- Unveränderte aktuelle AppImage nach Bereinigung **über den echten Review-Launcher**
  auf dem Kubuntu-Desktop gestartet: Version26.10.26, gemeinsames Projekt geöffnet,
  beide Mediendateien vorhanden, Audio-Consumer geöffnet; nach18s ausschließlich
  eigenen Testprozess beendet. Alte Videoausgabe weiterhin in den isolierten
  Einstellungen aktiv. Kein vollständiger erneuter Funktionstest behauptet.
- AppImage-SHA256 unverändert:
  `697a0699bc2f9a42decfb0fade81db3c069f69339e328f5e703889ce64b22dfc`.

Zentrale Belege unter `test-work/reports/`:

- `storage-before-20261026/`: vollständige Vorher-Dateiliste, Größen, Host-Prozess-
  prüfung und genaue SDK-Eigentümerkorrektur.
- `storage-consolidation-final-20261026/`: komprimierter Einzelplan,
  tatsächliches Journal, Ergebnis und Nettoabrechnung einschließlich Symlinkblöcken.
- `storage-sdk-owned-v3-20261026/`, `storage-relocated-objects-20261026/`:
  gesonderte Objektpläne und tatsächliche Ergebnisse. Frühere abgebrochene
  reine SDK-Dry-Runs wegen Git-Eigentümerprüfung/Python-Version ebenfalls erhalten.
- `storage-registered-20261026/`: genaue Registry-Freigabe-/Bereinigungsliste.
- `storage-after-20261026/`, `storage-final-20261026/`: Nachher-Inventar und Gesamtbilanz.
- `9f6d16115c2f447daf3da5d4d85e4c38`:5/5 Speicher-Schutztests.
- `84196cb3af8d4199a4764f2307163ee4`:14/14 Cleanup-Schutztests.
- `5665f637e71045cf9ba5f2bcb3962a6b`: neuer direkter Fließtext-Cleanup-Pfad.
- `aa28fe60b27942c3a82f5e760376b5f9`: AppImage-/Launcher-Nachprüfung.

Keine Änderungen an SpeedZoom, Fließtext- oder RIFE-Produktcode. Produktive
Installation und Projekte unverändert. Keine Git-Historie gelöscht; beim
Bereinigungslauf kein Commit, Push, Merge, Release oder Force-Push.

## Umfang der anschließenden Git-Sicherung

Auf ausdrücklichen Folgeauftrag werden ausschließlich Build-/Paketverwaltung,
die zugehörigen CI-Pfade, das Verwaltungswerkzeug `cleanup_inventory.py` und
dieser Bericht auf `feature/nanotank-integration` committiert und gepusht.
Testdateien und Testtreiber (`storage_selftest.py`, `render.py`,
`scrolltext_e2e.py`) bleiben dabei ebenso wie die übrigen lokalen
Dokumentationsänderungen uncommittet. Die oben beschriebenen direkten
Fließtext-Cleanup-Anpassungen und ihre Prüfungen dokumentieren daher den lokalen
Bereinigungslauf; sie sind nicht Bestandteil dieses Speicherverwaltungscommits.
Keine erneuten Tests, Builds oder Bereinigungen für diese Git-Sicherung.
