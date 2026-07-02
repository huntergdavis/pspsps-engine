# PS1 Shell, Save, and Storage Workflow

Use this workflow when implementing title screens, menus, high scores, attract
mode, save/load, or memory-card behavior in `pspsps-engine`.

## Shell Is Core Logic

The shell is a deterministic core state machine, not a blocking platform loop.

Required states:

- Boot.
- Title.
- Main menu.
- Save/load menu.
- High-score menu.
- Options menu.
- Attract mode.
- Gameplay.
- Pause.

Host tests must cover transitions before PS1 UI work lands.

## Input Rules

- Menus consume pressed/released edges, not raw held buttons.
- Held-button repeat must be explicit and deterministic.
- Any button exits attract mode.
- Start pauses gameplay.
- Cross confirms.
- Circle cancels.

## Attract Mode

Attract mode starts after 30 seconds of no input on title/menu screens.

Rules:

- Driven by committed replay input.
- Uses a fixed RNG seed.
- Does not write saves.
- Does not submit high scores.
- Exits on any button.
- Either returns to title when the replay ends or loops by explicit policy.

## High Scores

- Use a fixed-size table.
- Games define score semantics.
- Ties have stable insertion order.
- Serialization uses explicit little-endian fields.
- Corrupt score data falls back to defaults.

## Save Data

Initial save payload:

- Magic.
- Version.
- Settings.
- High-score table.
- CRC.

Rules:

- Do not serialize raw structs across host and PS1.
- Decode unknown or corrupt saves as "no valid save".
- Do not fatal on missing card, full card, or corrupt save.
- Menus must offer continue-without-saving where appropriate.

## Memory Card Lessons From Johnny

Johnny's PS1 port avoided casual BIOS card-file usage because card IO can fight
controller/SPI polling. `pspsps-engine` should keep card IO behind a platform
service:

- Core calls `P3Storage`, not PS1 card APIs.
- Host tests use a fake storage backend.
- PS1 backend owns card polling, timeouts, and status messages.
- Card operations expose pending/success/failure to the shell.
- Synchronous saves are allowed only from menu states in phase 1.
- Gameplay must not block unpredictably on card IO.

Concrete PS1 backend rules:

- Do not call `InitCARD`, `StartCARD`, `_bu_init`, or BIOS file APIs while the
  custom SPI pad poller is installed.
- Use one queued SPI/SIO service for controller polls and memory-card sector
  requests.
- The SPI request buffer must hold 140 bytes: pad polls are small, card reads
  need 140 bytes and card writes need 138 bytes.
- Reduce SPI poll rate before each card read/write batch and restore the normal
  controller poll rate afterward.
- Store one 8 KB memory-card block initially. Directory sector `1` describes
  block `1`; data sectors are `64..127`.
- Use a standard `SC` frame with a title/icon header so the BIOS card manager
  can see the save. Store engine save bytes at a fixed offset inside that
  frame.
- Keep `P3SV` versioning and CRC as the actual payload validator; the card frame
  is transport/UI packaging, not the schema.

## Test Matrix

Host tests should cover:

- First boot with no save.
- Valid save load.
- Corrupt save load.
- Save failure.
- Continue without saving.
- High-score insertion and ties.
- Title idle timeout to attract mode.
- Any-button attract exit.
- Attract does not mutate persistent data.
