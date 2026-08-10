# pspsps engine

`pspsps` is a PlayStation 1 native 2D game engine written in C99, built on
[PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK). Its defining idea, carried
forward from the earlier *scamper* experiment, is **graphics fidelity as a game
mechanic**: instead of a health bar, the game degrades how it *draws itself*.
Full health looks like a finished game; near death it collapses into console
text.

The engine keeps a **shared host/PS1 logic core** so the simulation is
deterministic and testable off-console: the same input replay runs on the PS1
target and in a headless host harness, and rendering is expressed as a
platform-neutral command list that the PS1 renderer consumes. Sprites are drawn
procedurally (run-length rectangles, no VRAM texture upload), which keeps the
runner inside a hardened no-DMA path suitable for real hardware.

## Zoomies — the first game

**Zoomies** is a rooftop infinite-runner and the first game built on the engine.
You play Munchii, a beagle sprinting across a parallax city skyline, jumping
gaps and hazards. The twist: **your fidelity *is* your health.** Take a hit and
the whole game visibly drops a rendering tier; collect and survive to climb back
up.

The four fidelity tiers (health 4 → 1):

| Health | Tier | How the beagle is drawn |
|-------:|------|-------------------------|
| 4 | sprite | full-colour, 12-frame hand-animated beagle spritesheet |
| 3 | pixels | solid colour blocks (the original art, stretched to the sprite's box) |
| 2 | colour text | the frame drawn as actual coloured font characters — console mode |
| 1 | b&w text | the same, in monochrome — the game reduced to "the matrix" |

The visual identity, art pipeline, and animation-frame guidance live in
[`docs/ART_BIBLE.md`](docs/ART_BIBLE.md). Each visual era has its own licensed
soundtrack track; see [`docs/MUSIC_CREDITS.md`](docs/MUSIC_CREDITS.md). Debris
physics is a fixed-point port of Kazade's picophysics; see
[`docs/PHYSICS_CREDITS.md`](docs/PHYSICS_CREDITS.md).
Release packages also include a high-resolution Munchii preview and the PS1
disc stores the same artwork as `COVER.PNG`.

## Building & running

Host (headless logic + tests):

```sh
cmake -S . -B build-host && cmake --build build-host
(cd build-host && ctest)
```

PS1 target (produces a bootable `.exe` and CD image):

```sh
./scripts/build-ps1.sh clean      # build the PS1 executable
./scripts/make-cd-image.sh        # bundle it into Zoomies.cue/.bin
./scripts/run-duckstation.sh      # boot it in DuckStation
```

## Documentation

- [Design document](docs/DESIGN.md)
- [Implementation milestones](docs/MILESTONES.md)
- [Art bible](docs/ART_BIBLE.md)
- [Hardware hardening notes](docs/HARDWARE_HARDENING.md)
- [Source layout](src/README.md) · [Tests](tests/README.md) · [Assets](assets/README.md)

## Tech

C99 · PSn00bSDK · mkpsxiso · CMake · deterministic fixed-point sim · host replay
harness · procedural run-length rendering.
