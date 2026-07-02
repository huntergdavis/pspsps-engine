# PS1 Runtime Render and Input Workflow

Use this workflow when binding host-tested pspsps core code to the real PS1
runtime.

## Runtime Lessons Ported From Johnny

- Do not depend on `FntLoad`/`FntOpen` for first-boot UI. Johnny hit CD-boot
  hangs on that path, so pspsps uses a primitive block font until the texture
  font pipeline is explicitly validated.
- Do not assume the BIOS pad driver is good enough for gameplay input.
  Johnny's PSn00bSDK 0.24 path used direct timer/SIO SPI polling after BIOS pad
  auto-polling froze in emulator validation.
- Keep controller polling isolated from memory-card work. The first pspsps SPI
  adapter polls pads only; card operations remain behind the later platform
  storage service.

## Renderer Rules

- Build host render commands first, then translate them to PS1 primitives.
- Use double-buffered draw/disp environments and ordering tables.
- Keep text, tiles, and placeholder sprites primitive-only until texture upload
  and CLUT assets have their own budgeted tests.
- Treat primitive-buffer overflow as a platform bug to surface in validation or
  debug overlay, not as a silent render failure.

## Input Rules

- Convert PS1 active-low pad bits to `P3Input` active-high held/pressed/released
  state at the platform boundary.
- Fold analog stick directions into D-pad buttons with a conservative dead zone.
- Menus and gameplay consume `P3Input`, never `PADTYPE` directly.

## Headless Validation

- Build the PS1 target in Docker.
- Rebuild the cue/bin image after every PS1 runtime change.
- Validate the map contains the runtime symbols that prove the executable is not
  just a boot stub.
- Validate text/data/bss against the design-document budget.
- Do not launch DuckStation while the Johnny long-run constraint is active.
