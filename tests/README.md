# Test layout

Planned test split:

- `unit/`: fixed-point, input, collision, animation, allocator, and pack parser
  tests.
- `replays/`: deterministic input scripts consumed by host and PS1 builds.
- `goldens/`: committed state hashes, render-list hashes, and occasional tiny
  reference frames.

The host harness is the primary headless test target.

