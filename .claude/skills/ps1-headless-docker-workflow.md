# PS1 Headless Docker Workflow

Use this workflow when building or validating `pspsps-engine` while emulator
access is unavailable or reserved for another long run.

## Emulator Status

The Johnny PS1 long-run constraint was cleared 2026-07-05 — DuckStation may be
launched for smoke tests. The headless Docker loop below remains the fast
per-commit gate; DuckStation is layered on top for visual/boot confirmation and
validates logic only (see `docs/HARDWARE_HARDENING.md`).

Allowed validation surfaces:

- Host CMake build.
- Host unit tests and replay tests.
- Docker PS1 build.
- Docker CD image generation.
- Artifact checks for executable, map, cue/bin, CD layout, and generated logs.

## Standard Loop

From the repository root:

```sh
./scripts/run-host-tests.sh
./scripts/build-ps1.sh clean
./scripts/make-cd-image.sh
./scripts/validate-artifacts.sh
```

Until those scripts exist, use the milestone ledger in `docs/MILESTONES.md` and
build only the currently implemented subset.

## Docker Rules

- Use the project scripts, not hand-written one-off Docker commands.
- Keep PS1 builds in the `pspsps-engine-ps1-dev:amd64` image.
- Always run Docker with `--platform linux/amd64`.
- Mount the repo at `/project`.
- Keep build output in `build-*`, `generated/`, or `scratch/`.

## Headless Acceptance

A step is acceptable without an emulator when:

- The host tests pass.
- The PS1 target compiles in Docker, if that target exists.
- Generated PS1 artifacts have the expected names and nonzero sizes.
- The map file stays within the budget declared in `docs/DESIGN.md`.
- Logs are bounded and do not include per-frame spam.

## Debugging

Prefer deterministic evidence over emulator observation:

- Replay input scripts.
- State hashes.
- Render-list hashes.
- Budget checks.
- Map-file section sizes.
- Generated artifact manifests.

Only use gated TTY tokens or visual overlay work once emulator/hardware review is
available again.

