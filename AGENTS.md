# Permanent project instructions

## Privacy and identity

- Refer to the repository owner exclusively as **NanoTank**.
- Never include the owner's real name or private email address in code, comments,
  documentation, PRs, issues, commit messages, Git author/committer metadata,
  build manifests, or other published artifacts.
- Use Git author and committer name `NanoTank` and email
  `2279938+NanoTank@users.noreply.github.com` for this project.
- Do not retrieve, infer, or copy the owner's personal name from GitHub profile
  data or earlier history. Check staged changes for accidental personal data.
- Existing published history may contain older identity metadata. Do not rewrite
  shared history or force-push without explicit authorization.

## Repository and continuity

- All active development, including native MLT extensions, belongs in
  `NanoTank/Shotcut-NanoTank`. `NanoTank/ShotcutPlugins` is historical reference only.
- Work in `feature/*` based on `main`; do not change `master`, merge a PR,
  overwrite `main`, or publish a release without explicit authorization.
- Read `STATUS.md`, `extensions/README.md`, and
  `extensions/docs/ARCHITECTURE.md` before continuing implementation.
- Record substantive decisions and test results in the repository for later
  sessions. Do not report tests that were not actually performed as passing.
- Never modify the productive Shotcut installation or its settings. Keep build
  outputs and test application data isolated and out of Git.

## Verbindliche Git- und Snapshot-Strategie

- Größere Entwicklungsphasen in sinnvoll abgegrenzte, eigenständig prüfbare
  Teilphasen unterteilen.
- Nach jeder abgeschlossenen und erfolgreich geprüften Phase oder Teilphase
  eigenständig einen Git-Commit mit aussagekräftiger Commit-Nachricht erstellen.
  Den Commit unmittelbar auf den zugehörigen Remote-Entwicklungsbranch pushen.
  Dafür ist keine zusätzliche Bestätigung von NanoTank erforderlich.
- Vor Beginn einer neuen Phase sicherstellen, dass der vorherige
  Entwicklungsstand vollständig committet und gepusht wurde. Den Push anhand
  der Remote-Ref verifizieren.
- Fremde oder aufgabenfremde Änderungen vor der Aufnahme prüfen. Generierte
  Testvideos, Build-Artefakte, Cache-Dateien, Zugangsdaten und temporäre Dateien
  gehören nicht in Git.
- Vor jedem Commit und Push die wirksame Identität mit `git var GIT_AUTHOR_IDENT`
  und `git var GIT_COMMITTER_IDENT` prüfen. Beide Rollen müssen exakt NanoTank
  und `2279938+NanoTank@users.noreply.github.com` ergeben. Bei Abweichung
  abbrechen. Vor dem Push die zu übertragenden Inhalte, Metadaten und Refs auf
  private Angaben prüfen.
- Keine automatischen Merges nach `main`, keine automatischen Releases und
  keine Force-Pushes.
- Fehlgeschlagene Tests und Push-Vorgänge ausdrücklich melden. In jedem
  Abschlussbericht Branch, Commit-Hash, Testergebnisse und Push-Status angeben.

## Central test artifact policy

- New tests use `extensions/tests/workspace.py` and `test-work/<component>/`.
  Use component names such as `speedzoom`, `scrolltext`, or `rife`; do not create
  another ad hoc cleanup implementation or write transient media into shared builds.
- A successful test calls `Workspace.success()`: temporary artifacts are removed
  and small diagnostic reports retained centrally. Use `manual=True` / the
  `--keep-for-review` option only for an explicitly pending manual review.
- Manual-review runs remain until explicit approval. Failed runs retain diagnosis;
  cancelled runs stop owned descendants before cleanup. Respect active locks and
  exclusive file leases. Never delete shared caches/builds while tests run.
- User media and intentionally persistent RIFE results belong outside `test-work/`
  and must never be adopted for automatic cleanup. Never delete tracked sources,
  templates, regression references or documentation. Legacy directories require a
  saved per-file dry-run and verified provenance; unclear files are proposals only.
- See `extensions/docs/TEST-CLEANUP.md` for the registry, approval and audit workflow.

## Existing upstream workspace guidance

The privacy rules above and the current fork STATUS.md take precedence over
outdated upstream statements about tests or build setup below. Explicit user
instructions take precedence over all repository guidance.

# Shotcut — Workspace Instructions

Shotcut is a free, open-source, cross-platform video editor built on Qt 6 and the [MLT multimedia framework](https://www.mltframework.org/).

## Build and Run

```bash
# Configure (from repo root; output goes to build/cc-debug)
cmake --preset cc-debug

# Reformat code with clang-format
cmake --build build/cc-debug --target clang-format

# Build
cmake --build build/cc-debug

# Run directly from build tree
build/cc-debug/src/shotcut
```

The default preset `cc-debug` (defined in `CMakePresets.json`) uses Ninja, gcc or clang from `$PATH` and Qt 6.10.3 from `~/Qt/6.10.3`, and produces a Debug build.

To properly debug on Windows you must set the environment variable `QSG_RHI_BACKEND=d3d11` to prevent running as a child process detached from the debugger.

## Architecture

| Singleton | Macro | Role |
|-----------|-------|------|
| `Mlt::Controller` | `MLT` | Media engine: producer/consumer/seek/profile |
| `MainWindow` | `MAIN` | Central hub; owns all docks, undo stack, layout |
| `ShotcutActions` | `Actions` | Global `QAction` registry keyed by string |
| `ShotcutSettings` | `Settings` | `QSettings`-backed properties; bindable from QML |

**Data flow**: UI events → `Actions["someKey"]` → undoable `QUndoCommand` in `src/commands/` → `MLT` producer/filter mutation → Qt signals → model updates → QML views re-render.

**QML views** (in `src/qml/views/`): Timeline, Filter, and Keyframes panels are QML; individual filter parameter UIs live in `src/qml/filters/<filter-name>/`.

**Docks** (`src/docks/`): All panels are `QDockWidget` subclasses — Timeline, Playlist, Encode, Filters, Keyframes, Markers, Subtitles, Jobs, Recent, Files, Scope, Notes.

**Models** (`src/models/`): Qt item models bridge C++ data to QML. `MultitrackModel` is the timeline; `PlaylistModel` is the source bin.

## Code Conventions

- **Member variables**: `m_` prefix (e.g., `m_position`, `m_gridButton`)
- **Class naming**: `PascalCase`; methods/variables: `camelCase`
- **Slot naming**: `on<ObjectName><SignalName>()` (e.g., `onGridToggled`, `onFrameDisplayed`)
- **Header guards**: `#ifndef CLASSNAME_H` / `#define CLASSNAME_H`
- **Signal/slot style**: Do not replace old `SIGNAL()`/`SLOT()` macros unless the entire containing block is already using the new-style pointer syntax — do not mix old macros and new-style function pointers in the same block. Use new-style `QObject::connect()` with function pointers or lambdas for all new code.
- **Action registration**: Add new actions in `setupActions()` or analogous setup functions; register with `Actions.add("keyName", action, tr("Group"))`.
- **Grid/zoom data encoding**: Integer `data()` on `QAction` encodes the grid type:

	| # | Type | Range / Values | Examples |
	|---|------|---------------|----------|
	| 1 | Pixel grids | `>= 10000` | `10010` = 10 px, `10020` = 20 px |
	| 2 | Safe-area presets | specific values | `8090`, `95` |
	| 3 | Aspect-ratio frame overlays | `20001`–`29999` | `20001` = 1:1, `20043` = 4:3, `20169` = 16:9, `20916` = 9:16 |
- Update the copyright year in all modified files.

## Key Entry Points

- `src/main.cpp` — application entry
- `src/mainwindow.cpp` — central UI coordination
- `src/player.cpp` — video player widget with transport/zoom/grid controls
- `src/mltcontroller.cpp` — MLT wrapper
- `src/actions.cpp` — global action registry
- `src/settings.cpp` — persistent settings

## No Automated Tests

There are no C++ unit tests. The only automated tests are JavaScript tests for EDL/chapters export:

```bash
node src/qml/export-edl/test-node.js
node src/qml/export-chapters/test-node.js
```

## Dependencies

Qt 6.4+, MLT++ ≥ 7.36.0 (via pkg-config), FFTW, FFmpeg, Frei0r, SDL2. See `CMakeLists.txt` for the full list.

### Missing or Incompatible Dependencies

If configure or build fails due to missing or incompatible dependencies:

1. Report the missing/incompatible package name and required version in the error output.
2. Suggest installing or upgrading the package using the platform package manager.
3. Re-run configure:

```bash
cmake --preset cc-debug
```

4. If Qt is not found, verify Qt 6.10.3 is installed and available at `~/Qt/6.10.3`, or set `CMAKE_PREFIX_PATH` to the correct Qt location.
5. If MLT is not found, verify `pkg-config --modversion mlt++` works and reports version `7.36.0` or newer.

When dependency checks fail, stop and provide a clear remediation message instead of continuing with partial setup.
