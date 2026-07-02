# Source layout

Planned source split:

- `core/`: deterministic engine and gameplay code shared by host and PS1.
- `ps1/`: PSn00bSDK platform, GPU, SPU, CD-ROM, input, and fatal-screen code.
- `host/`: headless test harness platform and optional software renderer.

The core must not include PSn00bSDK headers.

