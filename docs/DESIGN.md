# pspsps engine design

Status: implementation-ready design skeleton.

Red-team status: zero unresolved blocking concerns. Remaining work is
implementation and verification, not open design debate.

## Executive Recommendation

Create `pspsps-engine` as a new repository, not a branch of scamper-engine.

The engine should reuse scamper ideas at the concept level only:

- Degraded graphics quality becomes PS1 render and asset tiers.
- Deterministic gameplay remains a first-class engineering constraint.
- Small playable examples remain the proving ground.

The implementation should be PS1-native from day one:

- C99 runtime.
- PSn00bSDK toolchain.
- Docker-pinned build image.
- 320x240 progressive display target.
- Fixed-point simulation.
- Native GPU sprite/tile primitives.
- Host-side headless test harness sharing the same core code.

This avoids paying for abstractions that were useful in a terminal engine but
wrong for PS1 hardware.

## Locked Decisions

| Area | Decision |
| --- | --- |
| Repository | New repo named `pspsps-engine` |
| Primary language | C99 |
| Build system | CMake driven from Docker |
| PS1 SDK | PSn00bSDK, initially pinned to v0.24 |
| Compiler | `gcc-mipsel-none-elf` from PSn00bSDK release bundle |
| Target display | NTSC 320x240 progressive, full HUD included inside 320x240 |
| Game tick | 60 Hz fixed timestep for NTSC |
| Math | Signed fixed-point, initially 16.16 for world values |
| Rendering | PS1 GPU sprite/tile/primitive command packets |
| Asset loading | Offline-converted PS1-ready bundles; no runtime PNG decoding |
| Tests | Docker-run host replay harness first; emulator smoke deferred/manual |
| Memory policy | Region allocators; no general-purpose heap after boot |
| Input baseline | Standard digital PlayStation controller |
| Fidelity concept | Runtime-selectable render/asset tiers, not swappable terminal backends |

## Resolved Question Ledger

| Question | Resolved Answer |
| --- | --- |
| Is this a scamper-engine branch? | No. It is a new PS1-native repo. |
| What carries over from scamper? | Concepts: deterministic small games and intentional visual degradation. |
| What is the first platform? | NTSC PlayStation 1. |
| What resolution? | 320x240 progressive, including HUD inside the same 320x240 frame. |
| What language? | C99 for runtime and shared core. |
| What SDK? | PSn00bSDK, initially pinned to v0.24 in Docker. |
| What build environment? | Docker, `linux/amd64`, Ubuntu 22.04, CMake, PSn00bSDK toolchain. |
| What test strategy? | Docker-run host headless replay harness first; emulator smoke deferred/manual. |
| How do we avoid host/PS1 divergence? | Shared C99 core, fixed-point math, serialized hashes, no raw struct hashing. |
| How are graphics degraded? | By swapping renderable asset tiers and optional cosmetic primitives. |
| Does fidelity affect gameplay? | No. Collision, physics, input, RNG, and camera are tier-independent. |
| What memory model? | Region allocators with map-file gates and runtime high-water checks. |
| How are assets loaded? | Offline-built PS1-ready `P2D` bundles, preloaded for phase 1. |
| Can we reuse scamper assets? | Yes. Scamper levels, sprite registry, Munchii frames, tile art, palettes, and scratch captures are bootstrap inputs to `assetc`. |
| Does the engine include a title/menu shell? | Yes. Title screen, start menu, high scores, save/load prompts, and attract mode are engine services. |
| What triggers attract mode? | 30 seconds of no input on the title/start menu. |
| How are saves handled? | Through a platform memory-card service with host fakes and PS1 card implementation later. |
| Is CD streaming required at launch? | No. Streaming is deferred until preload and deterministic play are proven. |
| What controls are assumed? | Standard digital PS1 controller. |
| Is audio in scope? | Small resident SFX banks in phase 1; long music/XA later. |
| What is the first proof? | Bootable PS1 executable plus matching host replay for one tiny scene. |
| Are there open design blockers? | No. Remaining questions are implementation measurements behind explicit gates. |

## Current Test Constraint

The Johnny PS1 headless long-run that reserved this machine has been cleared
(2026-07-05); DuckStation smoke tests are available again. The headless Docker
methodology remains the fast per-commit gate:

- Build the PS1 toolchain image.
- Run host unit and replay tests inside Docker.
- Build the PS-EXE inside Docker.
- Build the CD image inside Docker.
- Validate produced artifacts, map budgets, replay hashes, and generated logs.

DuckStation is now layered on top for visual/boot confirmation. It validates
logic only, never hardware timing — real-hardware discipline is tracked
separately in `HARDWARE_HARDENING.md`, and hardware gates still require silicon.

## Goals

- Make a practical 2D PS1 game engine suitable for platformers, arcade games,
  small puzzle games, and experiments.
- Keep the first vertical slice small enough to finish quickly and test deeply.
- Prove every gameplay rule on the host before chasing emulator or hardware
  symptoms.
- Treat PS1 memory, VRAM, SPU RAM, CD latency, and CPU budget as design inputs,
  not late optimization problems.
- Preserve the fun scamper idea of making the game look worse on purpose, but
  translate it into hardware-friendly asset and primitive choices.

## Non-Goals

- No dependency on Sony's original SDK.
- No direct port of scamper-engine's terminal renderer.
- No SDL runtime on the PS1 target.
- No runtime image decoding for PNG, GIF, JPEG, or Aseprite files.
- No analog-controller requirement.
- No generalized 3D engine.
- No immediate CD streaming requirement for the first bootable milestone.
- No hardware-only test strategy.

## Project Lineage Decision

Two paths were considered.

| Path | Upside | Failure Mode | Verdict |
| --- | --- | --- | --- |
| Branch scamper-engine | Reuses existing game loop ideas and degraded backend vocabulary | Drags terminal, desktop, and backend abstractions into a machine where GPU packets, VRAM, and CD layout dominate | Reject |
| New PS1-native engine | Matches PS1 constraints from the first file and can still borrow concepts | Requires recreating some structure and tooling | Accept |

The core issue is not whether scamper has useful ideas. It does. The issue is
that PS1 degradation is not "swap a graphical backend." It is:

- Use fewer colors.
- Use smaller or fewer texture atlases.
- Use fewer animation frames.
- Replace sprites with silhouette/block variants.
- Drop parallax layers.
- Keep gameplay deterministic while visuals degrade.

That belongs in the asset system and renderer, not in a terminal/backend
abstraction.

## Hardware Baseline

Target machine:

- CPU: MIPS R3000A at about 33.8688 MHz.
- Main RAM: 2 MB.
- VRAM: 1 MB.
- SPU RAM: 512 KB.
- CD-ROM: 2x, high seek latency, sector-oriented.
- Controller: standard digital PlayStation pad.

The first target is NTSC. PAL support is planned as a compatibility mode after
the NTSC vertical slice is stable.

## Display Model

The default display mode is 320x240 progressive.

Coordinate policy:

- Logical screen is exactly `0..319` by `0..239`.
- HUD is part of that 320x240 surface.
- The first platformer-style demo reserves a top HUD band, likely 16 pixels.
- The gameplay viewport begins below the HUD, likely `y = 16`.
- CRT-safe placement is a content guideline, not a different coordinate space.

Reasoning:

- 320x240 is a better starting point for an action 2D engine than Johnny's
  640x480 interlaced target.
- Double-buffered 320x240 16-bit framebuffers cost about 300 KB total, leaving
  meaningful VRAM for textures and CLUTs.
- A smaller target helps sprite readability and keeps command counts realistic.

## Build Environment

The build environment should mirror the successful Johnny PS1 pattern, with
the project name and scripts cleaned up for a reusable engine.

Initial Docker image:

```dockerfile
FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    git \
    make \
    ninja-build \
    python3 \
    python3-pil \
    unzip \
    wget \
    && rm -rf /var/lib/apt/lists/*

RUN mkdir -p /opt/psn00bsdk
RUN cd /tmp && \
    wget -q https://github.com/Lameguy64/PSn00bSDK/releases/download/v0.24/PSn00bSDK-0.24-Linux.zip && \
    wget -q https://github.com/Lameguy64/PSn00bSDK/releases/download/v0.24/gcc-mipsel-none-elf-12.3.0-linux.zip && \
    unzip -q PSn00bSDK-0.24-Linux.zip -d /opt/psn00bsdk && \
    unzip -q gcc-mipsel-none-elf-12.3.0-linux.zip -d /opt/psn00bsdk && \
    rm PSn00bSDK-0.24-Linux.zip gcc-mipsel-none-elf-12.3.0-linux.zip

ENV PSN00BSDK=/opt/psn00bsdk/PSn00bSDK-0.24-Linux
ENV PATH="/opt/psn00bsdk/bin:/opt/psn00bsdk/PSn00bSDK-0.24-Linux/bin:${PATH}"

WORKDIR /project
```

Planned scripts:

| Script | Purpose |
| --- | --- |
| `scripts/build-docker-image.sh` | Builds `pspsps-engine-ps1-dev:amd64` |
| `scripts/build-ps1.sh [clean]` | Configures and builds PS-EXE in Docker |
| `scripts/make-cd-image.sh` | Uses `mkpsxiso` with `config/ps1/cd_layout.xml` |
| `scripts/run-host-tests.sh` | Builds and runs host unit and replay tests |
| `scripts/validate-artifacts.sh` | Checks PS-EXE, CD image, map budgets, and expected generated outputs without launching an emulator |
| `scripts/run-emulator-smoke.sh` | Later/manual: boots the CD image in DuckStation when available |
| `scripts/build-all.sh` | Runs Docker host tests, PS1 build, CD image creation, and artifact validation |

Docker policy:

- Pin the SDK version in the Dockerfile.
- Build for `linux/amd64`.
- Mount the repository at `/project`.
- Keep generated build output under `build-*`.
- Do not require global host toolchain setup beyond Docker for PS1 builds.

## Repository Layout

```text
pspsps-engine/
  assets/
    raw/              # Source art/audio under normal repo review
    packed/           # Checked-in tiny packs only when needed for tests
  config/
    ps1/              # SYSTEM.CNF, cd_layout.xml, emulator scripts later
  docs/
    DESIGN.md
  generated/          # Rebuildable generated outputs, gitignored
  scripts/            # Build/test/launch commands
  src/
    core/             # Shared deterministic engine/gameplay core
    host/             # Host harness/platform implementation
    ps1/              # PS1 platform, renderer, input, audio, cdrom
  tests/
    unit/             # Host unit tests
    replays/          # Deterministic input scripts
    goldens/          # Hashes or tiny reference frames
  tools/
    assetc/           # Offline asset compiler
```

## Runtime Architecture

The runtime is split into three layers.

| Layer | Builds On Host | Builds On PS1 | Responsibility |
| --- | --- | --- | --- |
| Core | Yes | Yes | Time step, input interpretation, entity state, animation state, collisions, render packet generation |
| Platform | Yes | Yes | File access, pad polling, timing, fatal errors, logging |
| Backend | Yes | Yes | Host software renderer for tests; PS1 GPU/SPU/CD implementations |

The core may not call PSn00bSDK directly. It consumes plain input snapshots and
emits plain render/audio/load requests. That is the seam that makes deterministic
host replay tests possible.

Frame flow:

1. Poll platform input into `P3Input`.
2. Advance fixed-timestep core with `p3_step()`.
3. Core writes render commands into a bounded `P3RenderList`.
4. PS1 backend converts commands to GPU packets.
5. Audio backend applies queued SFX/music commands.
6. Platform presents the frame and swaps buffers.

## Naming and Prefixes

Use `p3_` for C symbols. It is short, avoids `ps` ambiguity, and gives the
engine a stable prefix independent of project title casing.

Examples:

- `p3_init()`
- `p3_step()`
- `p3_render_list`
- `P3Input`
- `P3Arena`
- `P3PadState`

## Fixed-Point and Determinism

The PS1 CPU has no FPU. Core gameplay uses fixed-point math only.

Initial policy:

- World positions and velocities: signed 16.16 fixed point.
- Tile coordinates: integer pixels or tile units, converted at boundaries.
- Angles: integer lookup tables only if needed.
- Randomness: explicit seeded PRNG owned by the core state.
- No dependency on wall-clock time inside the core.
- No pointer-order iteration in deterministic systems.
- No undefined signed overflow, implementation-defined shifts, or unaligned
  struct reads in shared code.

Host tests must compile with warnings that catch accidental float use in core
files. PS1 builds should also fail on accidental libc calls that pull in too
much runtime.

## Memory Model

Main RAM is 2 MB. The first implementation uses region allocators and hard
budget gates.

Target main RAM budget:

| Region | Target | Hard Rule |
| --- | ---: | --- |
| EXE text/rodata/data/bss | 384 KB | Warn above 448 KB, fail above 512 KB |
| Engine persistent state | 192 KB | Fail above 256 KB |
| Level arena | 384 KB | Fail above 512 KB |
| Asset RAM cache | 384 KB | Fail above 512 KB |
| CD staging and decode scratch | 128 KB | Fail above 192 KB |
| Frame scratch, render packets, ordering tables | 192 KB | Fail above 256 KB |
| Stack and toolchain margin | 64 KB | Keep stack probes enabled in debug |
| Required free guard | 320 KB | Fail if below 128 KB at boot or level load |

Allocator policy:

- Boot may allocate persistent systems.
- Level load may reset the level arena.
- Frame scratch resets every frame.
- No general-purpose heap allocation in active gameplay.
- All arenas track high-water marks.
- Debug builds draw memory watermarks on the overlay.
- Release builds keep cheap guard checks around arena bounds.

Failure policy:

- In debug: halt on a colored fatal screen with a short code and optional gated
  TTY line.
- In release: fail closed to the lowest asset tier if the failure is asset
  budget related; otherwise fatal screen.

## VRAM Model

VRAM is 1 MB. The first renderer reserves two 320x240 16-bit framebuffers and
uses the rest for CLUTs and texture pages.

Target VRAM budget:

| Region | Target |
| --- | ---: |
| Two framebuffers | about 300 KB |
| Common HUD/font/control glyphs | 32 KB |
| Common sprites | 64 KB |
| Level texture atlas | 384 KB |
| Dynamic upload scratch | 128 KB |
| CLUTs | 32 KB |
| VRAM guard/future | about 84 KB |

VRAM policy:

- No arbitrary runtime texture allocation in the first renderer.
- Atlases are built offline.
- Each level declares the VRAM pages it needs.
- CLUT ownership is explicit.
- Dynamic uploads use a fixed scratch page.
- The engine can drop to a lower fidelity tier by loading a smaller atlas, not
  by fragmenting VRAM.

## Rendering

The renderer emits PS1-native primitives:

- 4bpp and 8bpp CLUT textured sprites.
- Tile quads from packed tile maps.
- Solid-color rectangles for debug, low-tier graphics, wipes, and simple UI.
- Optional line primitives for collision/debug overlays.

Avoid:

- Full-frame CPU software rendering.
- Per-pixel alpha.
- Runtime palette quantization.
- Arbitrary scaling of all sprites.
- Sorting strategies that require large dynamic allocations.

Initial command budgets:

| Item | Phase 1 Budget |
| --- | ---: |
| Render commands per frame | 512 |
| Textured sprite/tile primitives | 384 |
| Dynamic actors | 64 |
| Parallax/background layers | 2 |
| Active animation clips | 64 |

These are conservative starting budgets. They should be raised only after map
file checks, host replay metrics, and later emulator/hardware measurements prove
headroom.

## Fidelity Tiers

The scamper "degrade graphics quality" idea becomes a renderable content tier.

| Tier | Name | PS1 Implementation |
| --- | --- | --- |
| 4 | Full | Full color 4bpp/8bpp atlases, normal animation, parallax enabled |
| 3 | Lean | Reduced palette count, fewer animation frames, fewer particles |
| 2 | Chunky | Smaller atlases, silhouette sprites, tile-sized motion hints |
| 1 | Block | Solid-color blocks, glyph-like sprites, no parallax |

The gameplay core is identical across tiers. Tier changes may affect only:

- Sprite IDs.
- Atlas selection.
- Animation frame tables.
- Optional cosmetic particles.
- Palette/CLUT selection.
- Debug overlay detail.

Tier changes must not affect:

- Collision.
- Physics.
- Enemy logic.
- RNG sequence.
- Input handling.
- Camera rules.

Dev builds should allow cycling tiers from the controller. Retail game code can
choose whether the mechanic is exposed to players.

## Asset Pipeline

Source assets live in `assets/raw/`. The PS1 never decodes those directly.

Scamper-engine is the initial bootstrap source for content. The conversion path
should ingest:

- `engine/src/sprite.rs`: sprite registry, roles, dimensions, animation ids,
  and glyph-frame data for critters/items.
- `engine/src/munchii.rs`: Munchii player animation frames and palette mapping.
- `engine/src/level/art.rs`: tile kind list, theme palettes, and procedural
  16x16 tile patterns.
- `games/supermunchii/levels/*.lvl`: authored level fixtures.
- `games/supermunchii/slices.pack`: existing slice corpus for conversion tests.
- `imported/lvl/**/*.lvl`: imported level fixtures for parser coverage, not
  default shipping content.
- `scratch/*.png`: visual references only; useful for checking scale and pose.

These are source/reference inputs. The PS1 runtime still consumes only converted
bundles, not Rust code, text level files, terminal glyph backends, or PNGs.

The offline compiler in `tools/assetc/` produces:

- Texture atlases in PS1-ready indexed formats.
- CLUT tables.
- Sprite and animation metadata.
- Tile maps.
- Collision maps.
- Audio banks.
- A small table of contents for CD lookup.

Scamper sprite conversion:

- Parse or export the registry into an intermediate `sprites.json`.
- Normalize every glyph frame to declared width/height.
- Convert each glyph to opaque/transparent pixels using the sprite palette.
- Build one or more 4bpp CLUT atlases for tier 4 and tier 3.
- Build silhouette/block variants for tier 2 and tier 1 from the same frames.
- Preserve sprite ids and animation names so existing level entity names remain
  useful.
- Fail conversion if any sprite exceeds declared dimensions, palette limits,
  atlas budgets, or animation frame budgets.

Scamper tile conversion:

- Reimplement the final tile pattern output in `assetc` or export rendered 16x16
  tiles from scamper during conversion.
- Quantize each theme to PS1 CLUTs.
- Preserve tile kind names used by `.lvl` files.
- Produce collision metadata from tile kind, not from pixels.

On-disc files use ISO-friendly uppercase 8.3 names:

- `COMMON.P2D`
- `LEVEL001.P2D`
- `AUDIO001.P2D`
- `ASSETS.TOC`

`P2D` bundle policy:

- Little-endian chunks.
- 2048-byte alignment for CD-friendly reads.
- Chunk headers include type, uncompressed size, compressed size, CRC, and
  required memory region.
- Compression is opt-in per chunk and must be PS1-cheap.
- First implementation should ship uncompressed chunks until loading,
  profiling, and correctness are stable.

The asset compiler should fail the build if a pack exceeds declared RAM, VRAM,
SPU, CLUT, or primitive-count budgets.

## CD and Storage

The first milestone can boot from a CD image but should preload all required
assets before gameplay begins.

CD policy:

- Use `mkpsxiso`.
- Keep `SYSTEM.CNF` and `cd_layout.xml` under `config/ps1/`.
- Align bundle chunks to sectors.
- Prefer sequential reads.
- Avoid gameplay-critical cold seeks.
- Add async streaming only after the first deterministic vertical slice works.

Future streaming use cases:

- Long music through XA.
- Loading next level while showing a transition.
- Optional cosmetic packs.

Not allowed in phase 1:

- Streaming collision or gameplay-critical sprite data mid-action.

## Audio

Initial audio scope is intentionally small.

SPU RAM budget:

| Region | Target |
| --- | ---: |
| Common UI/player SFX | 96 KB |
| Level SFX bank | 128 KB |
| Music or ambience placeholder | 128 KB |
| SPU guard/future | 160 KB |

Audio policy:

- Convert source audio offline to PS1-friendly ADPCM/VAG-style assets.
- Keep all phase 1 SFX resident during gameplay.
- Avoid mid-level SPU bank churn until asset loading and timing are proven.
- Use CD-XA later for long music if needed.
- Host harness records audio events as deterministic commands; it does not need
  sample-perfect SPU emulation for phase 1.

## Input and Controls

Baseline controller is the standard digital PlayStation pad.

Engine-level default mapping:

| Button | Engine Meaning |
| --- | --- |
| D-pad left/right | Move |
| D-pad up/down | Climb, aim, menu navigation, or game-defined |
| Cross | Jump / confirm |
| Circle | Action / cancel |
| Square | Dash / run / secondary action |
| Triangle | Swap / inspect / game-defined |
| L1/R1 | Dev tier cycle or game-defined shoulder actions |
| L2/R2 | Dev camera/debug modifiers or game-defined |
| Start | Pause |
| Select | Debug overlay in dev builds |

Input data model:

- Store raw button down, pressed, and released masks.
- Support one controller in phase 1.
- Reserve structure fields for controller port and future multitap support.
- Treat analog controllers as digital-compatible until a game explicitly opts
  into analog reads.

## Game Shell

The engine includes a reusable shell before gameplay. This is not game-specific
glue. PS1 games need a stable no-mouse front end for boot, save, scores, and
idle behavior.

Shell states:

| State | Purpose |
| --- | --- |
| Boot | Initialize platform, load common assets, attempt save load if enabled |
| Title | Draw title treatment and prompt |
| Main Menu | Start Game, Load Game, High Scores, Options |
| Save Load | Memory card status, save, load, retry, continue without saving |
| High Scores | Local score table, best times, or game-defined records |
| Options | Sound, controls, difficulty, fidelity tier in dev builds |
| Attract | Deterministic demo playback after title/menu idle timeout |
| Gameplay | Active game scene |
| Pause | Resume, restart, options, save if the game allows it, quit to title |

Default flow:

1. Boot common assets.
2. Try to load saved settings and high scores from memory card.
3. Show title.
4. Cross opens Main Menu.
5. Start Game begins a new session.
6. No title/menu input for 30 seconds starts attract mode.
7. Any button during attract mode returns to title.

Attract mode:

- Uses committed replay input, not live AI.
- Runs through the normal core and renderer.
- Must not mutate persistent high scores or save data.
- Resets RNG seed at attract start.
- Exits on any button press.
- Returns to title after the replay ends or loops by explicit policy.

Menu implementation rules:

- Menus are fixed-timestep states, not blocking modal loops inside platform code.
- Menus consume `pressed` edge input, not raw held input, except for deliberate
  repeat handling.
- Menus emit render commands like gameplay.
- Text rendering uses the common font atlas.
- Host replay tests cover state transitions and idle timeout.

## Persistence, Memory Card, and High Scores

Persistence is a platform service with a host fake and a PS1 implementation.

Saved data initially includes:

- Version and magic.
- Settings: sound, default fidelity tier, difficulty, accessibility toggles.
- High scores or best times.
- Last selected level or campaign progress once games need it.
- CRC over the payload.

Save file policy:

- One block initially, 8 KB budget.
- Small fixed schema with explicit version migration.
- No raw struct serialization across compiler targets.
- Little-endian field encoding.
- Corrupt save loads as "no valid save", not fatal.
- No-card and full-card paths are user-visible menu statuses, not crashes.

Memory-card implementation policy:

- Host tests use an in-memory or file-backed fake.
- PS1 implementation is isolated behind `P3Storage`.
- Do not call card APIs directly from menu/gameplay state.
- PS1 card access can temporarily adjust controller/SPI polling if needed,
  following the Johnny lesson that card IO can interfere with pad polling.
- Card operations report pending/success/failure status to the shell.
- Gameplay does not block on save IO; phase 1 may perform synchronous saves only
  from menu states where the UI can show a status.

High scores:

- Engine provides a fixed table type.
- Games decide score semantics: points, time, distance, medals, or mixed records.
- Insertions are deterministic and stable on ties.
- Host tests cover sorting, tie behavior, serialization, corruption handling,
  no-save fallback, and menu navigation.

## Headless Test Harness

The primary headless harness is a host executable, not an emulator.

It compiles:

- `src/core/*`
- Host platform shims from `src/host/*`
- Test code under `tests/*`

It runs:

- Fixed-point unit tests.
- Collision tests.
- Animation-state tests.
- Asset pack parser tests.
- Replay tests.

Replay format:

```text
# frame pad_mask
0 0000
1 0010
2 0010
3 0000
```

Headless replay flow:

1. Load a tiny test level bundle.
2. Apply one input mask per frame.
3. Step the core at fixed 60 Hz.
4. Capture core state hashes.
5. Capture render command list hashes.
6. Optionally rasterize a software 320x240 PPM for visual debugging.
7. Compare hashes to committed goldens.

Golden policy:

- State hash catches gameplay regressions.
- Render-list hash catches ordering and asset selection regressions.
- Optional image goldens are used sparingly because they are noisier to review.

Hashing:

- Use a small dependency-free hash, likely FNV-1a or xxHash implemented in-tree.
- Hash explicit serialized fields only.
- Never hash raw structs with padding.

## Emulator and Hardware Verification

The emulator path proves the PS1 build boots and the backend honors the core's
command stream. The Johnny PS1 long-run constraint that previously reserved this
machine has been cleared (2026-07-05), so DuckStation smoke tests are available
again. DuckStation validates *logic only* — see `HARDWARE_HARDENING.md` for why an
emulator-perfect change tells you nothing about real silicon.

Current gate:

- Build PS-EXE and CD image in Docker.
- Validate artifact existence, size, map budgets, CD layout, and embedded
  milestone strings from scripts.
- Trust host replay hashes for deterministic gameplay.
- DuckStation smoke test allowed: boot the cue, confirm first frame and milestone
  tokens, screenshot at a known frame. No per-frame logging.

Later/manual DuckStation smoke test:

- Build PS-EXE.
- Build CD image.
- Launch the cue if DuckStation is installed.
- Enable TTY/file logging only for gated milestones.
- Look for milestone tokens: boot, asset load, first frame, replay finished.
- Never print every frame.

Future emulator regression:

- Boot a deterministic replay build.
- Capture screenshot or VRAM dump at known frame.
- Compare against a small golden.

Hardware gate:

- Not required for every commit.
- Required before claiming a renderer, CD streaming, or audio timing milestone
  is complete.
- Governed by `HARDWARE_HARDENING.md`: DMA channel-busy (CHCR bit 24) is the only
  trustworthy completion signal, every wait is bounded in frames, IRQ result
  buffers are `static`, active DMA channels are never reprogrammed, and I/O
  failure degrades rather than halts. Any milestone touching GPU/SPU/CD/DMA
  transfers is not "done" on emulator evidence alone.

## Debugging and Observability

Debug output should be visual first.

Tools:

- On-screen debug overlay for frame count, tier, memory high-water, render
  command count, VRAM page use, and last fatal code.
- Controller toggle for overlay in dev builds.
- Colored fatal screen with compact code.
- Gated TTY breadcrumbs for boot/load/replay milestones.
- Map file parsing in CI to enforce code/data budgets.
- Failure-space-partitioning counters shown on-screen with explicit zeros (GPU
  quiesce/queue expiry, DMA-drain expiry, GPU un-wedges, CD failures, shell
  lifecycle) — see `HARDWARE_HARDENING.md`. Their value is the mechanisms each
  clean report excludes; a counter stuck at zero is a smell, not a comfort.

Avoid:

- Per-frame `printf`.
- Large log files from timing-sensitive loops.
- Debug-only heap behavior that hides release memory bugs.

## C API Sketch

The first public headers should stay small.

```c
typedef struct P3Engine P3Engine;

typedef struct {
    unsigned held;
    unsigned pressed;
    unsigned released;
} P3Input;

typedef struct {
    int frame;
    int tier;
    int memory_free_bytes;
    int render_command_count;
} P3FrameStats;

int p3_init(P3Engine *engine, const P3InitConfig *config);
int p3_load_level(P3Engine *engine, const P3LevelBundle *bundle);
void p3_step(P3Engine *engine, const P3Input *input);
void p3_build_render_list(P3Engine *engine, P3RenderList *out);
P3FrameStats p3_get_frame_stats(const P3Engine *engine);
```

The actual first implementation can collapse these if needed, but it should not
let platform code invade gameplay state.

## Build Acceptance Gates

Current no-emulator gate before the first playable demo is considered ready for
manual emulator/hardware review:

- `scripts/run-host-tests.sh` passes.
- `scripts/build-ps1.sh clean` passes in Docker.
- `scripts/make-cd-image.sh` produces a cue/bin pair.
- `scripts/validate-artifacts.sh` passes without launching an emulator.
- Map parser reports memory under budget.
- Host replay and PS1 replay assets use the same input script.
- Debug overlay commands appear in the render-list hash path.

Deferred manual gate:

- Emulator or hardware boots to first frame.
- Debug overlay visibly shows frame, tier, command count, and memory high-water.
- No per-frame logging is needed to diagnose the boot path.

## Milestones

### Milestone 0: Design Skeleton

Done when:

- New repo exists.
- This design is committed.
- Source, asset, tools, scripts, tests, config, and docs directories exist.

### Milestone 1: Toolchain Build

Done when:

- Docker image builds.
- Empty PS1 program builds.
- CD image is generated and artifact validation passes without DuckStation.
- Fatal-screen and gated-TTY code paths compile.
- Host-side fatal callback test passes.

### Milestone 2: Shared Core

Done when:

- Host and PS1 compile the same fixed-point core.
- Host unit tests cover fixed math and input edge detection.
- Core can step a player controller with gravity and jump arcs.

### Milestone 3: Shell Core

Done when:

- Title and main-menu state transitions are host-tested.
- 30-second idle timeout enters attract mode.
- Any button exits attract mode back to title.
- High-score table insertion, tie handling, serialization, and corruption
  fallback are host-tested.
- Storage fake covers load success, no save, corrupt save, save failure, and
  continue-without-save.
- Shell emits render commands for title/menu/score/status screens.

### Milestone 4: First Render Packet

Done when:

- Core emits render commands.
- Host harness hashes render commands.
- PS1 backend draws tile floor, HUD row, and one sprite at 320x240.

### Milestone 5: Scamper Asset Import

Done when:

- `assetc` exports or parses scamper sprite registry data.
- Munchii, prickle, steak, and swooper frames convert into PS1-ready sprite
  metadata and atlases.
- One scamper `.lvl` file converts to the engine level bundle.
- Budget checker rejects oversized sprite, palette, atlas, and level packs.

### Milestone 6: Asset Pack

Done when:

- `assetc` builds one tiny `COMMON.P2D` and one tiny `LEVEL001.P2D`.
- PS1 loads bundle from CD image.
- Budget checker rejects oversized packs.

### Milestone 7: Vertical Slice

Done when:

- One tiny playable scene runs.
- D-pad and Cross feel correct.
- Fidelity tiers 4 through 1 can be cycled in dev mode.
- Title, start menu, high-score menu, save/load menu, and attract mode route to
  and from gameplay correctly.
- Host replay reproduces the same state and render-list hashes.
- Headless Docker validation passes without per-frame logging.

## Red-Team Pass

The following concerns were raised against the design and resolved before
implementation.

| Concern | Initial Risk | Resolution | Residual Status |
| --- | --- | --- | --- |
| Branching scamper will import the wrong abstractions | High | New repo; borrow concepts only | Closed |
| "Backend swapping" does not map cleanly to PS1 | High | Reframed as asset/render fidelity tiers | Closed |
| Toolchain drift could break reproducibility | Medium | Docker pins PSn00bSDK v0.24 and toolchain bundle | Closed |
| Headless tests could pass while PS1 rendering fails | High | Host harness is primary for logic; artifact validation is immediate; emulator smoke is a later/manual backend proof | Closed |
| Emulator tests could be flaky, unavailable, or occupied by Johnny runs | Medium | Host tests and Docker artifact validation are mandatory; emulator smoke is not an immediate gate | Closed |
| Host and PS1 behavior could diverge | High | Shared C99 core, fixed-point math, serialized hashes, no raw struct hashing | Closed |
| C undefined behavior could poison determinism | High | Ban risky patterns in core; warnings and focused tests around fixed math | Closed |
| 2 MB main RAM budget could be optimistic | High | Region budgets, map-file gate, high-water overlay, free guard floor | Closed |
| VRAM fragmentation could ruin tier swapping | High | Offline atlases, declared VRAM pages, fixed dynamic scratch page | Closed |
| CD latency could stall gameplay | High | Phase 1 preloads gameplay-critical assets; streaming deferred | Closed |
| SPU RAM could disappear quickly | Medium | Small resident SFX banks; XA/music deferred | Closed |
| 60 Hz could be too expensive | Medium | Conservative primitive budgets and command-count overlay; reduce content before changing core timing | Closed |
| Input design could require DualShock | Medium | Digital pad baseline; analog treated as optional | Closed |
| Asset compiler could become bigger than the game | Medium | Phase 1 compiler supports only atlas, sprite metadata, tile map, and budget checks | Closed |
| Debugging could rely on noisy logs | Medium | Visual overlay and fatal screens first; gated TTY only | Closed |
| Lower fidelity tiers might accidentally change gameplay | High | Tier may affect only renderable asset selections and cosmetic commands | Closed |
| Legal/tooling risk from proprietary SDK assumptions | High | PSn00bSDK only; no BIOS or proprietary assets committed | Closed |
| Overdesign could delay the first sprite | Medium | Milestones split toolchain, core, shell, render, import, pack, and vertical slice work | Closed |
| Reusing scamper assets could couple runtime to Rust/terminal formats | High | Scamper data is conversion input only; runtime consumes `P2D` bundles | Closed |
| Scamper sprite glyphs may exceed PS1 palette/atlas budgets | Medium | `assetc` must normalize dimensions and fail on palette/atlas budget overflow | Closed |
| Menus could become blocking platform loops that cannot be headless-tested | High | Shell states are fixed-timestep core states with render commands and input snapshots | Closed |
| Attract mode could mutate save/high-score data | High | Attract uses replay input, fixed seed, and persistent writes are disabled | Closed |
| Memory-card IO could interfere with controller polling | High | Card access is isolated behind `P3Storage`; PS1 backend can bracket polling rate like Johnny | Closed |
| No-card/full-card/corrupt-card states could crash or trap the player | High | Shell exposes retry/continue/status paths; corrupt save falls back to no valid save | Closed |
| High-score tie handling could become nondeterministic across host/PS1 | Medium | Fixed table, explicit stable insertion, serialized fields only | Closed |

## Red-Team Iteration Notes

Iteration 1 found three blockers:

- The design still sounded like a scamper backend port.
- The test story over-relied on emulator automation.
- Memory budgets were stated but not enforceable.

Changes made:

- Repository and architecture now explicitly reject a scamper branch.
- Host replay harness is the mandatory headless test path.
- Map parsing, region high-water marks, and budget failure rules are gates.

Iteration 2 found three material risks:

- Fidelity tiers could change gameplay if tier data leaks into collision.
- VRAM tier swapping could fragment memory.
- CD streaming could become a premature source of bugs.

Changes made:

- Tier impact is limited to render/audio cosmetics.
- VRAM is atlas/page based, not arbitrary allocation based.
- Phase 1 preloads all gameplay-critical assets.

Iteration 3 found no blockers. It requested clearer implementation boundaries,
which are now captured in the layer split, API sketch, and milestones.

Double red-team pass for the expanded shell found six likely PS1 failure modes:

- Blocking menu/card IO would be hard to test and could fight pad polling.
- Save corruption could turn into a boot failure.
- Attract mode could accidentally submit scores or advance progress.
- High-score sorting could diverge if it depends on unstable ordering.
- Scamper glyph sprites could silently overflow PS1 palette limits.
- Title/menu requirements could bloat Milestone 1 and delay the toolchain proof.

Changes made:

- Shell is a core state machine with host replay coverage.
- Storage is an injected platform service with host fake and PS1 backend later.
- Persistent writes are explicitly disabled in attract mode.
- Save data uses a versioned schema, CRC, and no raw struct serialization.
- `assetc` owns scamper sprite normalization and budget failures.
- Milestones split shell logic from PS1 card IO so the first build can stay
  headless and small.

Consensus:

- The design is implementation-ready.
- There are no open design questions blocking Milestone 1.
- Verification gates remain mandatory because they are how the design proves
  itself in code.

## Source Verification

The initial toolchain direction is based on the existing Johnny PS1 project and
official public tooling:

- PSn00bSDK official repository: https://github.com/Lameguy64/PSn00bSDK
- PSn00bSDK releases: https://github.com/Lameguy64/PSn00bSDK/releases
- DuckStation official repository: https://github.com/stenzek/duckstation
