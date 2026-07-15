# Script layout

Primary scripts:

- `build-docker-image.sh`
- `build-assets.sh`
- `build-ps1.sh`
- `make-cd-image.sh`
- `run-host-tests.sh`
- `validate-artifacts.sh`
- `run-duckstation.sh` — boot the built `Zoomies.cue` in DuckStation (kills stale
  instances, `setsid` + `-fastboot -fullscreen -batch`, verifies it stays up)
- `install-duckstation-cover.sh` — install the serial-keyed Zoomies cover once,
  without overwriting custom DuckStation artwork
- `run-pixel-review.sh` — open a fidelity-tier bezel in the reusable pixel-mask editor
- `run-emulator-smoke.sh` later/manual only
- `build-all.sh`
- `release.sh` — patch-bump the project version, run the full release build,
  create release notes and an annotated `vX.Y.Z-ps1` tag, push the current
  branch/tag, and publish `Zoomies.bin`/`Zoomies.cue` through GitHub Releases

Release from a clean branch that is synchronized with its upstream:

```sh
./scripts/release.sh --notes-file scratch/release-notes.md "Release summary"
```

By default the patch component is incremented (`0.1.0` to `0.1.1`). Use
`--version X.Y.Z` only when intentionally selecting a different later version.

Scripts should run from the repository root and keep generated files under
`build-*`, `build-assets/`, `generated/`, or `scratch/`.
