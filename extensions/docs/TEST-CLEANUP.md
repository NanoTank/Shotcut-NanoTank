# Aktuelle Speicherpflege (26.10.2026)

Copyright (C) 2026 NanoTank.

[Speicheranalyse und sichere Konsolidierung](STORAGE-MAINTENANCE.md):
6,66GiB netto freigegebene Artefaktblöcke, gemeinsamer portabler SDK-Build,
byteidentische Runtime-Verweise und automatische zentrale Paket-/Testablagen.
Aktuelle Integrationsabnahme und alle fertigen RIFE-Ergebnisse bleiben geschützt.
Neue gezielte Speicher-Schutztests5/5 und bestehende Cleanup-Suite14/14 bestanden.
Die folgenden Abschnitte sind historische Erstimplementierungsnachweise.

---

# Zentrale Testablage und Bereinigung

Copyright (C) 2026 NanoTank. Stand: 25.10.2026.

## Ergebnis der einmaligen Bereinigung

Die Entwicklungsablagen `build/`, `appdata/`, `out/`, `staging/`, `.local-sdk/`,
gegebenenfalls `install/`, `vendor/` und `test-work/` wurden rekursiv inventarisiert,
ohne Symlinks in andere Projekte, System- oder persönliche Verzeichnisse zu verfolgen.
Damit sind SpeedZoom/P1/P2/AE-Warp, sämtliche vorhandenen ScrollText-Prüfbäume,
RIFE-Phasen und die alten Paket-/Buildstände ausdrücklich erfasst.
Quellcode, `.git`, persönliche Videos und produktive Installationen sind keine
Cleanup-Ziele. Die Quelldatei `Test.mp4` wurde nur für Tests gelesen, nie bereinigt.

**5.932 einzeln protokollierte temporäre PNG-Dateien gelöscht.**

| Messgröße | Bytes |
|---|---:|
| logische Größe gelöschter Pfade | 5.233.985.581 |
| tatsächlich freigegebene belegte Blöcke, Hardlinks berücksichtigt | **3.308.724.224** |
| unmittelbar gemessene Zunahme freien Dateisystemplatzes | 3.308.646.400 |

Das sind rund **3,08 GiB** freigegebener belegter Speicher. Der kleine Unterschied
der Dateisystemmessung entsteht durch zeitgleiche Metadaten-/Berichtsschreibvorgänge;
es werden nicht 5,23 GB als tatsächlich frei geworden ausgegeben.

Vorherige Inventarsumme der Entwicklungsablagen: 23.501.201.408 belegte Bytes.
Nachherige Inventarsumme: 20.209.569.792 Bytes; zwischen den Inventuren entstanden
bereits neue Sicherheits-/Regressionstestberichte und wenige kleine Prüfarbeitsdaten.
Der verlässliche Löschbetrag steht deshalb zusätzlich pro Datei/Inode fest.

Beispiele unverändert geschützter bzw. bereinigter Verzeichnisse:

| Verzeichnis | Belegt vorher | Belegt nachher | Entscheidung |
|---|---:|---:|---|
| `build/rife-phase1b-real` | 4.184.031.232 | 1.012.871.168 | ausschließlich generierte Zwischenstufen entfernt |
| `build/rife-phase1` | 948.924.416 | 823.308.288 | ausschließlich generierte Zwischenstufen entfernt |
| `build/scrolltext-phase1c-final` | 444.903.424 | 444.903.424 | Referenz-/Reviewstand erhalten |
| `build/rife-phase2-review` | 1.202.282.496 | 1.202.282.496 | ausstehende manuelle Abnahme geschützt |
| `build/local` | 644.341.760 | 644.341.760 | gemeinsam verwendbarer Build, nicht pauschal gelöscht |
| `build/sdk` | 679.653.376 | 679.653.376 | gemeinsamer SDK-Build, nicht pauschal gelöscht |

Vorheriger Dateitypvergleich umfasst unter anderem 29.639 PNG-Pfade (5.623.965.564
logische Bytes), 595 MKVs (3.400.631.347 Bytes), 33 MOVs (1.970.464.586 Bytes),
9 AppImages (2.018.400.696 Bytes) und 1.211 Objektdateien (1.868.535.216 Bytes).
Nachher exakt 5.932 PNGs weniger; alle 33 MOVs mit derselben gesamten Dateigröße
erhalten. AppImages, Objektdateien und gemeinsam verwendete Bibliotheken wurden
nicht aus Platzgründen pauschal entfernt.

## Nachvollziehbare Dateilisten

Die vollständigen maschinenlesbaren Belege liegen unter:

```text
test-work/reports/initial-cleanup-20261025/
    all-files.jsonl.gz       vollständige Dateiliste mit Größe, Blöcken, UID,
                            Inode, Hardlinks, Git-Zugehörigkeit und Entscheidung
    summary.json            Größen nach Verzeichnis und Dateityp
    safe-delete-plan.json   vorab gespeicherte exakte Löschliste mit Begründung
    proposals.md            zurückgestellte Vorschläge / geschützte Altbestände
    git-status-before.txt
    git-status-after.txt
    cleanup-result.json     tatsächlich entfernte Pfade und Speicherbilanz
test-work/reports/after-cleanup-20261025/
    all-files.jsonl.gz
    summary.json
    safe-delete-plan.json   null verbleibende Kandidaten dieser sicheren Klasse
```

Es wurden nur nummerierte RIFE-Pass-/Delivery-PNGs aus explizit bekannten,
abgeschlossenen Prüfläufen entfernt. Vorher wurden die fertige Ausgabedatei gegen
ihren gespeicherten SHA256 und das Vorhandensein der Quellbild-Anker geprüft.
Die Quellbilder, Originalaudio-Referenz, Modell/Binary und Berichte bleiben erhalten;
die generierten Zwischenstufen sind damit erneut berechenbar. Keine Löschung
einer Quelle, Vorlage, fertigen RIFE-Datei oder eines ganzen Altverzeichnisses.
Dateien, Besitzer, Inodes, Größen und Änderungszeiten wurden vor dem Löschen erneut
verglichen; Git-tracked-Dateien waren ausgeschlossen. Kein tracked Delete im Git-Diff.

Einige Desktop-Prozesse erlauben keine vollständige `/proc`-Inspektion; eine
zusätzliche privilegierte Nur-Lese-Prüfung war ohne lokale Authentifizierung nicht
verfügbar. Statt Annahmen über diese Prozesse zu treffen, wurden **exklusive
Linux-Dateileases für alle Kandidaten vor der ersten Löschung** erworben. Der Kernel
verweigert sie auch bei Lesern, Schreibern oder Mappings in geschützten Prozessen.
So war die Nichtverwendung ohne Rechteerhöhung überprüfbar. Ein neuer Zugriff
während der Bereinigung löst einen Abbruch aus. Die Löschung selbst lief mit den
normalen Dateirechten auf ausschließlich eigenen Dateien.

Unklare SpeedZoom-/ScrollText-Exporte, archivierte Bundles, alte Builds, Debug-/
Referenzbinaries und möglicherweise weiterhin benötigte Vergleichsbilder stehen
ausdrücklich nur als Vorschläge in `proposals.md`. Ihre Provenienz, Abnahme und
gegenseitigen Verweise müssen vor einer weiteren Einzelbereinigung geklärt werden.
Keine automatische Anwendung dieser Vorschläge und kein globales Cache-Purge.

## Dauerhafte gemeinsame Struktur

`test-work/` ist in Git ignoriert und darf **keine produktiven Dateien** enthalten:

```text
test-work/
    .registry/              Besitzdatensätze und aktive Locks, keine Medien
    reports/<run-id>/       begrenzte kleine Berichte / Diagnosen
    speedzoom/<lauf>/       pro Test neu angelegt
    scrolltext/<lauf>/      derselbe Mechanismus für ScrollText und dessen Folgeport
    rife/<lauf>/            pro Test neu angelegt
    <neue-erweiterung>/...  keine eigene Cleanup-Implementierung nötig
```

Zentrale Implementierung: `extensions/tests/workspace.py`, ergänzt um den gemeinsamen
Linux-Lease-Helfer `filelease.py`. Neue Tests verwenden `Workspace` statt globaler
Build-/Appdata-Verzeichnisse. Beispiel für ein Testskript unter `extensions/tests/`:

```python
from workspace import Workspace

workspace = Workspace('scrolltext', 'font-regression')
work = workspace.path
workspace.run(command, check=True, timeout=120)
# Eigentliche Assertions und gegebenenfalls frischen Erfolg-Marker prüfen.
workspace.success()
print('Berichte:', workspace.report_path)
```

Wird `success()` nicht erreicht, ist der Lauf nicht erfolgreich, selbst wenn ein
Watchdog einen Exit-Code 0 liefert. Fehler behalten Diagnoseartefakte. Erfolgreiche
automatische Tests entfernen ihre Medien und Arbeitsdaten; kleine JSON-/Log-/XML-
Belege bleiben zentral erhalten (maximal 5 MiB pro Lauf, Dateien bis 1 MiB).
Die Registry hält zusätzlich Dateizahl und nach Hardlinks berechnete Bereinigungsbytes
fest. Diese absichtlich gespeicherten Auditbelege sind keine temporären Testvideos.

Abbruch über SIGINT/SIGTERM beendet zuerst die eigenen Unterprozesse, einschließlich
Kindprozessen in separaten Sessions; PID-Startzeiten verhindern Verwechslungen mit
später wiederverwendeten PIDs. Erst danach wird das eigene Arbeitsverzeichnis
bereinigt. Kleine Abbruchdiagnosen bleiben. Bei SIGKILL/Stromausfall gibt es keine
laufende Python-Bereinigung: der unbekannte/aktive Rest wird bewusst nicht pauschal
entfernt und muss als Diagnosefall geprüft werden.

Eine aktive Lease, fremder Besitzer, ersetzter Ordner, Symlink-Umleitung, verschobener
Besitzmarker, tracked Datei oder verschachteltes Git-Repository verhindert die
Löschung. Der automatische Mechanismus kann keine beliebigen Altverzeichnisse
adoptieren; er arbeitet nur mit zuvor registrierten eigenen Testläufen innerhalb
dieses Projekts. Ein gerade geöffnetes Artefakt wird auch nach Testende nicht gelöscht.

## Manuelle Abnahme und Freigabe

`Workspace(..., manual=True)` bzw. `--keep-for-review` markiert den erfolgreichen
Lauf als `review`: **keine automatische Löschung**. Ebenso hält `render.py --review`
die geprüften SpeedZoom-Sichtdateien zurück. Diese Markierung ist explizit, nicht
der Default jedes Regressionstests. Ein Lauf mit Diagnose kann nach deren Prüfung
ebenfalls ausdrücklich freigegeben werden.

Übersicht und Dry-Run:

```bash
python3 extensions/tests/workspace.py list
python3 extensions/tests/workspace.py cleanup
```

Erst nach tatsächlicher Freigabe der entsprechenden Testdateien:

```bash
python3 extensions/tests/workspace.py approve --id LAUF_ID
python3 extensions/tests/workspace.py cleanup --id LAUF_ID
python3 extensions/tests/workspace.py cleanup --id LAUF_ID --apply
```

Es wird weder eine manuelle Sicht-/Hörabnahme noch ein Fehlerdiagnoseabschluss
automatisch behauptet. Registrydateien nicht von Hand umschreiben. Aktive und
ungeklärte abgebrochene Läufe bleiben gesperrt. Persistente Benutzerdateien und
RIFE-Ergebnisse außerhalb registrierter Testläufe werden nie automatisch gelöscht.
Die RIFE-GUI verwendet für normale Benutzerergebnisse weiterhin das vom Benutzer
gewählte Verzeichnis; ihr produktiver Auftragsabbruch ist nicht mit dem Test-Cleanup
zu verwechseln. Die Cleanup-Tests benutzen ausdrücklich temporäre Testausgaben.

## Schrittweise Migration und tatsächlich ausgeführte Tests

Bereits umgestellt, ohne Änderung der Render-/Interpolationsalgorithmen:

- `rife_worker.py`: echte RIFE-Faktoren/Cache-/Integritätsprüfung; Erfolg räumt auf.
- `rife_gui.py`: neuer temporärer GUI-Lauf; Default räumt nach Erfolg auf,
  `--keep-for-review` schützt eine ausdrücklich benötigte manuelle Abnahme.
- `application.py`: SpeedZoom-GUI/JobQueue-/Exportregression, eigene Appdaten und
  Default-Cleanup; `--keep-for-review` bei tatsächlichem Prüfbedarf.
- `render.py`: SpeedZoom-Matrix/HD-/4K-Smokes in eigenen Läufen, Erfolg räumt auf.
  `--review` erzeugt die zugehörigen Sichtdateien innerhalb desselben geschützten Laufs.
- `visual.py`: delegiert ohne feste globale Zwischenablage an diesen gemeinsamen
  Review-Lauf. Kein veralteter Renderbaum als stillschweigende Eingabe.
- CI-Konfiguration übernimmt die kleinen zentralen Diagnosen und expliziten Review-
  Artefakte; kein Push und kein Remote-CI-Lauf ausgeführt.

Ältere Benchmark-/Studienwerkzeuge mit festen Referenzpfaden sowie die historische
ScrollText-E2E-Suite werden nicht blind umgeschrieben. ScrollTexts Implementierung
und Prüftreiber liegen im separaten Featurestand; hier findet kein Merge statt.
Ihr Namespace und die gemeinsame API sind vorbereitet. Die nächste Migration
muss ihre Referenz-/Reviewabhängigkeiten gemeinsam umstellen und dann deren
Regressionen ausführen. Diese offenen Schritte sind ausdrücklich keine Behauptung,
dass schon jeder historische Aufruf automatisch aufräumt.

Nachweise:

| Prüfung | Ergebnis |
|---|---|
| Cleanup-Schutztests | **14/14**, inklusive Pfad-/Besitz-/Symlink-/Git-Schutz, aktiver und neu öffnender Leser, Hardlinks, Signale und getrennte Prozess-Sessions |
| tatsächlicher RIFE-Adaptertest | Faktoren2/4/16, Cache-Wiederverwendung und beschädigte Datei bestanden; Arbeitsbaum entfernt |
| tatsächlicher RIFE-GUI-Test | kompletter 8×-Lauf, Import, Wiederverwendung, Fehler und Abbruch bestanden; neuer temporärer Prüfbaum entfernt |
| bereinigter RIFE-GUI-Lauf | 242 Arbeitsdateien, **542.859.264 belegte Bytes** entfernt, Berichte behalten |
| SpeedZoom-Anwendungstest | echte Qt-Steuerung, Undo, Reopen, beide Queue-Prioritäten und Exporte bestanden; Arbeitsbaum entfernt |
| SpeedZoom-Renderregression | 23/23 bewegte Exporte bei25/30/50/60 fps; eingefrorenes Oracle maximal0, Ton identisch; 12.963.840 Bytes Arbeitsdaten entfernt |
| SpeedZoom-Reviewpfad | dieselbe23er-Matrix plus Videos/PNG/HTML erfolgreich; als `review` absichtlich zurückgehalten |

Zentrale Belege unter `test-work/reports/`: `cleanup-kernel-final-proof.log`,
`rife-worker-migrated.log`, `rife-gui-central.log`, `speedzoom-render-central.log`,
`speedzoom-review-central.log` sowie die nachfolgenden Laufberichte:

```text
2e5d98719b234c598d36868d8c2d873a  RIFE-Adaptertest, cleaned
aa5d1bf3cda94e0ea61b28128e74fdc2  RIFE-GUI, cleaned
a26af72e0d214beb95803784ba7f3e26  SpeedZoom-Anwendung, cleaned
3a68052b05454459a6c5d633930cd5cb  SpeedZoom-Matrix, cleaned
7ce0ebb653b648649077ea3117b9826e  SpeedZoom-Review, geschützt
```

Die neue Review-Haltefunktion kann am kleinen SpeedZoom-Sichtprüfbaum
`test-work/speedzoom/render-u2r4z9sf/review/index.html` kontrolliert werden.
Für ihn wurde keine Freigabe fingiert. Der bereits vorbereitete RIFE-Phase-2-
Prüfstand unter `build/rife-phase2-review/`, seine Quell-/Ergebnisdateien unter
`build/rife-gui-0ohlf5ui/` und die Vollrampen unter `build/rife-phase2-ramp/` bleiben
bis NanoTanks tatsächlicher Abnahme erhalten.

Keine persönliche Videoablage, kein anderes Projekt und keine produktive
Shotcut-Installation bereinigt. Kein Commit, Push, Merge oder Release.
