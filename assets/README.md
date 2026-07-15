# Asset layout

Planned asset split:

- `raw/`: source art and audio.
- `branding/`: release and emulator-library artwork kept at presentation size.
- `packed/`: tiny checked-in packs used by tests or bootstrapping.

Most generated packs should stay out of git and be rebuilt into `generated/`.
