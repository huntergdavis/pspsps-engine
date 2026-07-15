# PS1 Build and CD Image Workflow

Use this workflow when adding or fixing PS1 build, CMake, Docker, or CD image
integration in `pspsps-engine`.

## Script Contract

Build and packaging commands should be wrapped in project scripts:

```sh
./scripts/build-docker-image.sh
./scripts/build-ps1.sh clean
./scripts/make-cd-image.sh
./scripts/validate-artifacts.sh
```

Do not encode one-off Docker, `make`, or `mkpsxiso` commands in chat-only
instructions. If a command is needed more than once, make or update a script.

## Docker Image

Initial image:

- Name: `pspsps-engine-ps1-dev:amd64`
- Platform: `linux/amd64`
- Base: Ubuntu 22.04
- SDK: PSn00bSDK v0.24
- Compiler: `gcc-mipsel-none-elf` 12.3.0 release bundle
- Mount point: `/project`

## CMake Rules

- Keep host and PS1 builds separate.
- Host builds use normal `add_library` and `add_executable`.
- PS1 builds include PSn00bSDK's CMake support before defining the PS1 target.
- Set `CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY` for cross builds.
- Use C99.
- Keep core files platform-neutral.
- Put PS1-only source under `src/ps1/`.

## CD Image Rules

- Use `mkpsxiso`.
- Keep `SYSTEM.CNF` and `cd_layout.xml` under `config/ps1/`.
- Use uppercase ISO-friendly 8.3 filenames for PS1 runtime assets.
- Remove old cue/bin outputs before rebuilding to avoid stale artifact confusion.
- Validate artifact existence and size without launching an emulator.

Expected first outputs:

- `build-ps1/pspsps.elf`
- `build-ps1/pspsps.exe`
- `build-ps1/pspsps.map`
- `Zoomies.bin`
- `Zoomies.cue`

## Emulator Rule

The Johnny headless long-run constraint was cleared 2026-07-05, so DuckStation
smoke tests are allowed after artifact validation: boot the cue, confirm first
frame / milestone tokens, screenshot at a known frame, no per-frame logging.
DuckStation validates logic only — real-hardware claims are governed by
`docs/HARDWARE_HARDENING.md` and still require silicon.

## Failure Handling

When the PS1 build fails:

- Report the first compiler/linker error.
- Keep the build directory for inspection.
- Do not clean unrelated generated files.
- Do not change SDK versions unless the design doc is updated first.

When CD image generation fails:

- Check `SYSTEM.CNF` boot filename.
- Check `cd_layout.xml` source paths.
- Check uppercase names and path separators.
- Check that `mkpsxiso` is being run from the Docker image.
