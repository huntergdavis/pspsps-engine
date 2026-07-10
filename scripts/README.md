# Script layout

Planned scripts:

- `build-docker-image.sh`
- `build-assets.sh`
- `build-ps1.sh`
- `make-cd-image.sh`
- `run-host-tests.sh`
- `validate-artifacts.sh`
- `run-duckstation.sh` — boot the built `pspsps.cue` in DuckStation (kills stale
  instances, `setsid` + `-fastboot -fullscreen -batch`, verifies it stays up)
- `run-pixel-review.sh` — open the Level 1 bezel in the reusable pixel-mask editor
- `run-emulator-smoke.sh` later/manual only
- `build-all.sh`

Scripts should run from the repository root and keep generated files under
`build-*`, `build-assets/`, `generated/`, or `scratch/`.
