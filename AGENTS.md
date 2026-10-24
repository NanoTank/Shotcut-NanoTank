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
  `NanoTank/shotcut`. `NanoTank/ShotcutPlugins` is historical reference only.
- Work in `feature/*` based on `main`; do not change `master`, merge a PR,
  overwrite `main`, or publish a release without explicit authorization.
- Read `STATUS.md`, `extensions/README.md`, and
  `extensions/docs/ARCHITECTURE.md` before continuing implementation.
- Record substantive decisions and test results in the repository for later
  sessions. Do not report tests that were not actually performed as passing.
- Never modify the productive Shotcut installation or its settings. Keep build
  outputs and test application data isolated and out of Git.
