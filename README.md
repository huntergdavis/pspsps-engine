# pspsps engine

`pspsps engine` is a planned PlayStation 1 native 2D game engine. It carries
forward the useful engine ideas from scamper, especially deliberate graphics
fidelity degradation, but it does not branch scamper's terminal/runtime
architecture.

The current repository state is a design-first skeleton. Start here:

- [Design document](docs/DESIGN.md)
- [Implementation milestones](docs/MILESTONES.md)
- [Source layout](src/README.md)
- [Test layout](tests/README.md)
- [Asset layout](assets/README.md)

## Current Decision

Build a new PS1-native C99 engine using PSn00bSDK, Docker, a shared host/PS1
logic core, native sprite/tile rendering, and a host-first headless replay
harness. The scamper concept of "backend degradation" becomes PS1-appropriate
render and asset fidelity tiers.

## First Implementation Milestone

The first code milestone is a bootable 320x240 PS1 executable that loads a
tiny bundled asset pack, reads a digital controller, advances a deterministic
fixed-point player controller, renders a tile floor plus one sprite, and passes
the same replay through the host harness.
