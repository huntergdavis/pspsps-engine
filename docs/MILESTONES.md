# pspsps engine implementation milestones

Status: Milestones 0-57 implemented and headless-verified.

Current pass scope:

- Saved progress is surfaced through the runtime shell without adding
  multi-level routing yet.
- Committed host replay scripts and golden hashes now run in the host gate.
- Save data now includes compact level progress metadata.
- Difficulty now acts as runtime tuning instead of only a saved preference.
- High-score initials entry now runs between completion and the run-complete
  action screen.
- Pause now has the explicit save path promised by the shell design.
- Save/Load now has an explicit retry path.
- The no-level tiny scene keeps its legacy screen-bounds and flat-ground
  fallback until the static scene is retired.
- Keep validation headless-only; do not launch DuckStation during this pass.

Result: Milestone 57 implemented and headless-verified.

Latest headless verification:

```sh
./scripts/build-all.sh
```

Passed:

- Host CTest suite: `p3_unit_tests`, `p3_replay_tests`, and
  `assetc_initial_sprites`.
- Docker PS1 build: `build-ps1/pspsps.exe` at 72 KB.
- Docker CD image generation: `pspsps.bin` at 200 KB and `pspsps.cue`.
- Artifact validator: executable/image layout, PS1 runtime symbols, generated
  sprite asset artifacts, runtime P2D sprite loading symbols, rejection of
  embedded atlas/CLUT symbols, runtime P2D level loading symbols, PS1
  storage/SPI symbols, tile collision helper symbols, shell/audio symbols, PS1
  resident audio symbols/budget, sprite VRAM budget, and text/data/bss budget,
  plus `P2D` bundle headers/chunks/CRCs/budgets and PS1 CD probe symbols.
- Latest PS1 ELF size: text 70472, data 34, bss 68788, total 139294 bytes.
- Latest resident audio budget: SPU start `0x1010`, 8 voices, 64-byte samples,
  512-byte resident bank.
- Latest resident SFX manifest: 8 slots, 512-byte bank, 64-byte samples,
  committed golden parity.
- Latest sprite asset budget: 15 sprites, 74 frames, 26112-byte atlas,
  480-byte CLUTs, 26592 bytes total VRAM.
- Latest P2D bundle budget: `COMMON.P2D` 34816 bytes / 4 chunks,
  `LEVEL001.P2D` 20480 bytes / 9 chunks.

DuckStation was not launched.

Policy:

- Make a git commit for every plan document, ported skill, and implementation
  slice.
- Do not launch DuckStation while Johnny headless testing is active on this
  machine.
- Prefer Docker/headless validation until emulator access is explicitly clear.
- Keep each step small enough to review by diff.

## Milestone 0: Planning Baseline

Done:

- Repository initialized.
- Design document committed.
- Headless-only testing constraint committed.
- Scamper asset and sprite import strategy committed.
- Title/menu/save/high-score/attract shell requirements committed.

Verification:

```sh
git log --oneline
```

## Milestone 1: Knowledge Port

Goal: bring the Johnny PS1 process knowledge into this repo before copying
patterns from memory.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 1.1 | `.claude/skills/ps1-headless-docker-workflow.md` | Readable skill doc; no DuckStation gate | `skills: add headless docker workflow` |
| 1.2 | `.claude/skills/ps1-build-and-cd-image.md` | Build/CD commands mapped to pspsps names | `skills: add ps1 build workflow` |
| 1.3 | `.claude/skills/ps1-memory-and-debugging.md` | Memory/debug rules captured | `skills: add ps1 memory debugging workflow` |
| 1.4 | `.claude/skills/ps1-shell-storage.md` | Memory card/menu/attract lessons captured | `skills: add shell storage workflow` |

## Milestone 2: Host Core Skeleton

Goal: create a host-buildable C99 core with deterministic input, shell states,
scores, storage fake, and tests.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 2.1 | Root `CMakeLists.txt`; `src/core` library; `tests/unit` executable | `cmake -S . -B build-host && cmake --build build-host` | `build: add host cmake skeleton` |
| 2.2 | `p3_input` button masks and edge tracking | Unit test passes | `core: add deterministic input state` |
| 2.3 | `p3_shell` title/menu/gameplay/attract state machine | 30-second idle and exit tests pass | `core: add shell state machine` |
| 2.4 | `p3_scores` fixed high-score table | Sort/tie tests pass | `core: add high score table` |
| 2.5 | `p3_save` versioned save encode/decode with CRC | Roundtrip/corrupt tests pass | `core: add save serialization` |
| 2.6 | Host fake storage and shell save/load statuses | No-save/corrupt/fail tests pass | `host: add storage fake tests` |

## Milestone 3: Headless Build Scripts

Goal: make the host-only path repeatable from scripts.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 3.1 | `scripts/run-host-tests.sh` | Runs CMake build and `ctest` | `scripts: add host test runner` |
| 3.2 | `config/ps1/Dockerfile.ps1` | Dockerfile lint-by-build when Docker available | `build: add ps1 dockerfile` |
| 3.3 | `scripts/build-docker-image.sh` | Builds named image when Docker available | `scripts: add docker image build` |
| 3.4 | `scripts/validate-artifacts.sh` | Checks expected outputs without emulator | `scripts: add artifact validation` |

## Milestone 4: PS1 Toolchain Skeleton

Goal: build a tiny PS1 executable and CD image in Docker, still without emulator
launch.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 4.1 | `src/ps1/main.c` tiny program | PS1 build compiles in Docker | `ps1: add tiny entry point` |
| 4.2 | PS1 CMake configuration | `scripts/build-ps1.sh clean` | `build: add ps1 cmake target` |
| 4.3 | `SYSTEM.CNF` and `cd_layout.xml` | `scripts/make-cd-image.sh` creates cue/bin | `ps1: add cd image layout` |
| 4.4 | Artifact validator checks exe/map/cue/bin sizes and names | `scripts/validate-artifacts.sh` | `scripts: validate ps1 artifacts` |

## Milestone 5: Scamper Asset Import

Goal: convert the most useful scamper content into PS1-ready intermediate
fixtures.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 5.1 | `tools/assetc` scaffold | Help text runs | `tools: scaffold asset compiler` |
| 5.2 | Parse/export scamper sprite registry fixture | Sprite count/frame tests pass | `tools: import scamper sprite registry` |
| 5.3 | Convert Munchii/prickle/steak/swooper glyph frames to indexed sprites | Palette/size budget tests pass | `tools: convert initial scamper sprites` |
| 5.4 | Parse `yard-romp-1.lvl` into pspsps level IR | Level parser tests pass | `tools: import scamper level fixture` |

## Milestone 6: Render Commands

Goal: generate deterministic render commands on host before PS1 GPU work.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 6.1 | `p3_render_list` command buffer | Unit test covers capacity/failure | `core: add render command list` |
| 6.2 | Shell emits title/menu/high-score render commands | Render-list hash tests pass | `core: render shell screens` |
| 6.3 | Tiny gameplay scene emits HUD/tile/sprite commands | Replay hash tests pass | `core: render tiny scene commands` |

## Milestone 7: Vertical Slice

Goal: one tiny playable scene, fully headless-testable, ready for later manual
emulator/hardware review.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 7.1 | D-pad/Cross player controller | Replay tests pass | `core: add player controller` |
| 7.2 | Fidelity tier switching changes render assets only | State hash unchanged across tiers | `core: add fidelity tier switching` |
| 7.3 | Title -> menu -> game -> pause -> title loop | Shell replay passes | `core: wire vertical slice shell flow` |
| 7.4 | Full headless validation script | `scripts/build-all.sh` without emulator | `scripts: add full headless validation` |

## Milestone 8: Real PS1 Runtime Binding

Goal: make the host-tested shell/gameplay slice execute as a real PS1 runtime
without launching an emulator.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 8.1 | PS1 target links `pspsps_core` instead of only `p3_version` | `./scripts/build-ps1.sh clean` | `ps1: link shared core` |
| 8.2 | Primitive-only PS1 renderer consumes `P3RenderList` | PS1 build produces 24 KB exe; no `FntLoad` path | `ps1: render shell command lists` |
| 8.3 | Timer/SIO SPI controller adapter feeds `P3Input` | PS1 build produces 26 KB exe | `ps1: add controller input loop` |
| 8.4 | Artifact validator checks PS1 runtime symbols and ELF size budget | `./scripts/validate-artifacts.sh` | `scripts: validate ps1 runtime symbols` |
| 8.5 | Runtime render/input lessons captured as a repo skill | Skill doc committed | `skills: add ps1 runtime workflow` |

Implemented runtime behavior:

- Boot initializes the PS1 GPU and renders the real shell title/menu command
  lists through double-buffered ordering tables.
- Text is drawn with a primitive block font, avoiding the Johnny `FntLoad`
  CD-boot risk.
- Cross/Start/Circle/D-pad are mapped from PS1 pad state into core `P3Input`
  edges via the SPI controller poller.
- Gameplay, pause, and title/menu transitions now run from the same core state
  used by host replay tests.

## Milestone 9: PS1 Textured Sprite Assets

Goal: replace primitive sprite stand-ins with generated 4bpp PS1 texture data
for the first scamper sprite set.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 9.1 | `assetc scamper-ps1-sprites` emits atlas, CLUTs, metadata, C/header, and manifest | Host asset test compares manifest and generated symbols | `tools: emit ps1 sprite assets` |
| 9.2 | `p3_ps1_assets` uploads generated atlas and CLUTs into fixed VRAM | `./scripts/build-ps1.sh clean` | `ps1: upload sprite assets` |
| 9.3 | PS1 renderer draws indexed-tier sprites with textured `SPRT`s and keeps primitive fallback | PS1 build succeeds with uploaded assets | `ps1: render textured sprites` |
| 9.4 | Validator checks generated assets, linked atlas/CLUT symbols, sprite VRAM budget, and ELF size | `./scripts/validate-artifacts.sh` | `scripts: validate ps1 sprite assets` |

Implemented runtime behavior:

- `munchii`, `prickle`, `steak`, and `swooper` are generated from scamper glyph
  frames into a scaled 4bpp texture atlas.
- Runtime uploads the atlas to VRAM at `(640, 0)` and four CLUT rows at
  `(640, 240)`.
- Indexed fidelity uses textured sprites; mono/glyph fidelity still uses the
  primitive fallback path.
- Headless validation now fails if the atlas/CLUT data is missing from the map
  or if the generated sprite pack exceeds the declared VRAM/frame budgets.

## Milestone 10: Shell Persistence Wiring

Goal: make the existing title/menu shell perform real core-level save/load,
high-score display, and fidelity option changes through the storage interface.
This is the runtime slice before PS1 memory-card IO.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 10.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan shell persistence slice` |
| 10.2 | `P3Shell` owns save data and can boot-load through injected `P3Storage` | Host unit tests for OK/no-save/corrupt/fail | `core: load shell save data` |
| 10.3 | Save/load menu has selectable Save, Load, Continue actions | Host unit tests prove fake storage roundtrip and failure status | `core: wire save load menu` |
| 10.4 | High-score screen renders actual fixed-table entries | Host render-list tests inspect score rows | `core: render high score records` |
| 10.5 | Options screen cycles the current runtime fidelity tier and persists the setting | Host unit tests prove render-only tier changes are selectable | `core: wire options fidelity` |
| 10.6 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record shell persistence milestone` |

Red-team notes and resolutions:

- Concern: memory-card operations can stall pad polling and gameplay on real
  hardware. Resolution: this slice only invokes storage from boot and menu
  states; gameplay never calls storage.
- Concern: PS1 has no memory-card backend yet. Resolution: storage is injected
  and optional; a `NULL` backend uses defaults and reports no-save/failed
  statuses without blocking the PS1 build.
- Concern: corrupt loads could erase useful in-memory progress. Resolution:
  manual load mutates shell save data only on `P3_STORAGE_OK`; corrupt/no-save
  statuses are rendered but do not overwrite current data.
- Concern: the design document still names a four-tier fidelity ladder while
  the current runtime implements three concrete tiers. Resolution: loaded legacy
  tier values are clamped to the best current tier, and Options writes the
  concrete runtime enum value selected by the player.
- Concern: save bytes must not depend on compiler struct layout. Resolution:
  the existing versioned save encoder/decoder with CRC remains the only storage
  serialization path.

Implemented runtime behavior:

- Boot attempts to load save data through an injected `P3Storage` backend and
  falls back to defaults on no-save, corrupt, failed, or absent storage.
- The Save/Load menu can save, load, or continue; manual load only mutates shell
  save data after a successful CRC-validated decode.
- The high-score menu renders actual fixed-table score rows instead of the old
  placeholder.
- The Options menu cycles concrete runtime fidelity tiers with Cross/D-pad and
  persists the selected tier in save settings.
- Headless validation still builds the PS1 executable and CD image without
  launching DuckStation.

## Milestone 11: PS1 Memory-Card Backend

Goal: make the core save/load shell use a real PS1 memory-card backend while
preserving deterministic core logic and avoiding the controller/card SPI
conflict Johnny exposed.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 11.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan ps1 memory card backend` |
| 11.2 | Ported SPI/memcard lessons in repo skill docs | Skill doc names queue, slow poll, sector/frame rules | `skills: document ps1 memcard backend` |
| 11.3 | Queued PS1 SPI service with 140-byte request capacity | Docker PS1 build compiles service | `ps1: add queued spi service` |
| 11.4 | Controller input refactored onto queued SPI service | Docker PS1 build still links input symbols | `ps1: route input through spi service` |
| 11.5 | PS1 `P3Storage` backend reads/writes one memory-card block | Docker PS1 build links backend symbols | `ps1: add memory card storage backend` |
| 11.6 | PS1 runtime passes storage backend into `P3Shell` | Artifact validator checks storage symbols | `ps1: wire memory card storage` |
| 11.7 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record ps1 memory card milestone` |

Red-team notes and resolutions:

- Concern: BIOS memory-card APIs can install handlers that fight the custom
  controller poller. Resolution: do not use `InitCARD`, `_bu_init`, or BIOS file
  APIs; use a queued SIO/SPI service for both pads and card sectors.
- Concern: current controller SPI path only supports 36-byte pad packets.
  Resolution: first promote it to a 140-byte queued SPI service before any card
  calls exist.
- Concern: memory-card transfers are longer than a controller poll tick.
  Resolution: bracket each card operation with a reduced poll rate, then restore
  the normal pad poll rate.
- Concern: card save data could depend on compiler struct layout. Resolution:
  the card frame stores the existing explicit `P3SV` byte stream at a fixed
  offset inside a standard one-block `SC` memory-card frame.
- Concern: no-card, no-save, corrupt, and write-failure paths could trap the
  player. Resolution: backend maps them to `P3StorageStatus`; the already-wired
  Save/Load menu renders the status and offers Continue.
- Concern: emulator-only proof would conflict with the Johnny long-run test on
  this machine. Resolution: validation remains Docker/headless only; no
  DuckStation launch.

Implemented runtime behavior:

- The PS1 runtime now initializes `P3Ps1Storage`, exposes it as `P3Storage`, and
  passes it into `P3Shell`.
- Controller polling uses a shared queued SPI service with 140-byte request
  capacity, so memory-card sector requests can coexist with pad polling.
- Memory-card load scans directory sectors for the pspsps save, reads one 8 KB
  block, extracts the embedded `P3SV` payload, and validates it with the core
  save CRC before mutating shell state.
- Memory-card save scans for an existing pspsps block or first free block,
  refuses to overwrite another title's block, writes a standard one-block `SC`
  frame with title/icon metadata, and stores the explicit core save payload at a
  fixed offset.
- The backend brackets card batches with slow SPI polling and restores the
  normal controller poll rate afterward.
- Artifact validation now fails if the linked PS1 map lacks storage/SPI backend
  symbols.

## Milestone 12: Deterministic Attract Replay

Goal: make attract mode a deterministic, host-tested gameplay replay that starts
after menu idle, exits on any input, loops by explicit policy, and never writes
persistent data.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 12.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan attract replay slice` |
| 12.2 | Attract state initializes a demo `P3Game` and feeds deterministic replay input | Host test proves game frame/player state advances | `core: run attract replay` |
| 12.3 | Attract loop/exit rules preserve save data and return to title on any button | Host tests compare save snapshots and exit state | `core: harden attract replay tests` |
| 12.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record attract replay milestone` |

Red-team notes and resolutions:

- Concern: autonomous demo input could update high scores or save data.
  Resolution: attract uses only a local `P3Input` fed into `P3Game`; it never
  calls storage or score insertion.
- Concern: attract could become nondeterministic if it depends on live input
  state or random timing. Resolution: replay buttons are derived from
  `attract_frames` and use fixed frame windows.
- Concern: render hashes could hide an attract placeholder. Resolution: host
  tests assert that attract advances the gameplay frame and emits gameplay
  render commands plus an attract label.
- Concern: a never-ending demo could drift into strange state. Resolution: the
  replay loops at a fixed frame count by reinitializing the demo game and
  reapplying saved fidelity settings.

Implemented runtime behavior:

- Title/menu idle still enters attract after 30 seconds, but the state now
  initializes a demo `P3Game` and feeds deterministic replay input derived from
  `attract_frames`.
- Attract render output is the normal gameplay render list plus an attract
  label, so host tests and PS1 runtime exercise the same gameplay renderer.
- Attract exits to title on any pressed button.
- Attract loops every 20 seconds by reinitializing the demo game and reapplying
  the saved fidelity setting.
- Host tests prove attract advances the game frame/player state, preserves the
  encoded save payload, and does not call storage after boot.

## Milestone 13: Initial P2D Bundle Artifacts

Goal: make `assetc` emit the first binary `COMMON.P2D` and `LEVEL001.P2D`
bundles, include them in the CD image, and fail headless validation if the
bundle files or budgets are missing.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 13.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan p2d bundle artifact slice` |
| 13.2 | `assetc p2d-bundles` emits binary chunked bundles and manifest | Tool test parses headers/chunk table and compares manifest | `tools: emit p2d bundles` |
| 13.3 | `scripts/build-assets.sh` generates `build-assets/COMMON.P2D` and `build-assets/LEVEL001.P2D` | Script runs standalone | `scripts: build p2d assets` |
| 13.4 | CD layout packs both bundle files | `mkpsxiso` image includes bundle files | `ps1: pack p2d bundles on cd` |
| 13.5 | Artifact validator enforces bundle files, manifest, sizes, and sector alignment | `./scripts/build-all.sh` | `scripts: validate p2d bundles` |
| 13.6 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record p2d bundle artifact milestone` |

Red-team notes and resolutions:

- Concern: a placeholder file could satisfy the CD layout without usable data.
  Resolution: validator parses `P2D` headers, chunk tables, CRCs, and 2048-byte
  aligned chunk offsets.
- Concern: runtime could become coupled to JSON or scamper source files.
  Resolution: bundles contain binary little-endian chunks; JSON is only an
  external manifest for tests and budget validation.
- Concern: moving runtime loading and bundle format at once makes failures hard
  to isolate. Resolution: this slice only generates and ships bundles; runtime
  CD loading follows after the artifact format is stable.
- Concern: asset sizes could silently grow beyond early RAM/VRAM budgets.
  Resolution: manifest budgets are validated by both asset tests and
  `scripts/validate-artifacts.sh`.

Implemented artifact behavior:

- `assetc p2d-bundles` emits binary, little-endian, sector-aligned `P2D`
  bundles and an external manifest.
- `COMMON.P2D` contains sprite atlas, CLUT, frame table, and sprite asset table
  chunks derived from the same scamper sprite data used by the embedded PS1
  renderer.
- `LEVEL001.P2D` contains level header, tile/entity string tables, tile spans,
  entity rows, checkpoints, and entity property chunks for the yard-romp level.
- `scripts/build-assets.sh` regenerates `build-assets/COMMON.P2D`,
  `build-assets/LEVEL001.P2D`, and `build-assets/p2d_bundles_manifest.json`.
- `config/ps1/cd_layout.xml` packs both bundles into the CD image.
- `scripts/validate-artifacts.sh` fails if bundle files are missing, headers are
  invalid, chunk offsets are not 2048-byte aligned, CRCs mismatch, manifests
  drift from goldens, or bundle budgets are exceeded.

## Milestone 14: PS1 P2D CD Probe

Goal: make the PS1 runtime initialize the CD subsystem, locate `COMMON.P2D` and
`LEVEL001.P2D`, read their first sector, and validate the `P2D` header/chunk
table before entering the normal shell loop.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 14.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan ps1 p2d cd probe` |
| 14.2 | Shared `p3_p2d` header/chunk parser | Host unit tests cover valid/bad headers | `core: add p2d header parser` |
| 14.3 | PS1 CD probe reads first sector of both bundles and validates parser output | Docker PS1 build links CD probe symbols | `ps1: probe p2d bundles from cd` |
| 14.4 | Artifact validator checks CD probe symbols and full headless evidence | `./scripts/build-all.sh` | `docs: record ps1 p2d cd probe milestone` |

Red-team notes and resolutions:

- Concern: runtime CD loading could regress boot if the file lookup path is
  wrong. Resolution: probe only reads one sector per bundle and degrades to a
  status flag; rendering still uses embedded assets in this slice.
- Concern: a host-only parser could diverge from the PS1 runtime. Resolution:
  the parser is C core code with host unit tests and is linked into the PS1
  target.
- Concern: header-only validation might overclaim full asset streaming.
  Resolution: this milestone records only header/chunk-table probing; chunk data
  loading remains explicit follow-up work.
- Concern: CD calls might need exact PSn00bSDK path formatting. Resolution: use
  uppercase ISO names with `\\NAME;1`, matching the CD layout entries.

Implemented runtime behavior:

- Core includes a host-tested `p3_p2d_parse_header` parser for `P2D` file
  headers and chunk records.
- PS1 boot calls `CdInit`, locates `\\COMMON.P2D;1` and `\\LEVEL001.P2D;1`,
  reads one sector from each, validates bundle kind/layout with the shared
  parser, and records file size/chunk count.
- Rendering still uses embedded sprite data in this milestone; only CD
  reachability and header/chunk-table validation moved into runtime.
- Artifact validation now fails if the PS1 map lacks the P2D parser or CD probe
  symbols.

## Milestone 15: Runtime P2D Sprite Chunks

Goal: make the PS1 renderer use sprite payloads loaded from `COMMON.P2D` on the
CD image, while preserving primitive fallback behavior if the CD chunk load
fails.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 15.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan runtime p2d sprite chunks` |
| 15.2 | `p3_ps1_cd_read_common_chunk` reads aligned chunk payloads from `COMMON.P2D` | Docker PS1 build links CD reader symbol | `ps1: read common p2d chunks` |
| 15.3 | `p3_ps1_assets` loads sprite atlas, CLUT, frame table, and sprite table chunks | Docker PS1 build succeeds without embedded sprite data | `ps1: load sprite chunks from cd` |
| 15.4 | PS1 target stops linking generated sprite arrays and validator rejects them in the map | `./scripts/validate-artifacts.sh` | `ps1: drop embedded sprite data` |
| 15.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record runtime p2d sprite chunks` |

Red-team notes and resolutions:

- Concern: a bad CD read could leave the renderer dereferencing partial asset
  metadata. Resolution: the sprite loader stages every chunk into bounded
  buffers, validates counts/strides/ranges, then flips one loaded flag; upload
  and lookup return false until that flag is set.
- Concern: PS1 CD reads must be sector-aligned even when the payload is smaller
  than one sector. Resolution: chunk reads use the sector-aligned offsets from
  the parsed P2D table and require destination capacity for the rounded-up
  transfer size.
- Concern: removing embedded arrays could silently fail if dead data still
  links through the generated object. Resolution: the PS1 CMake target removes
  the generated sprite `.c`, and artifact validation rejects atlas/CLUT symbols
  in the map.
- Concern: this could overclaim level streaming. Resolution: this milestone only
  reads `COMMON.P2D` sprite chunks; level chunks remain packaged and probed but
  are not consumed by gameplay yet.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Boot probes both P2D bundles, then reads `SPAT`, `SPCL`, `SPFR`, and `SPAS`
  chunks from `COMMON.P2D` before uploading sprite data to VRAM.
- Sprite atlas and CLUT transfers are staged in sector-rounded RAM buffers
  because PS1 CD reads operate on full sectors.
- Sprite frame and sprite metadata chunks are parsed with exact count, stride,
  size, and frame-range validation before the renderer can use them.
- If any chunk read or metadata validation fails, `sprites_uploaded` remains
  false and the renderer keeps using the primitive fallback sprites.
- The PS1 target no longer links `src/ps1/generated/p3_ps1_sprite_assets.c`.
  Generated sprite files remain present for host tests and goldens.
- Artifact validation now requires `p3_ps1_assets_load_from_cd` and
  `p3_ps1_cd_read_common_chunk` in the map, and rejects
  `p3_ps1_sprite_atlas_words` / `p3_ps1_sprite_clut_words`.

## Milestone 16: Runtime P2D Level Chunks

Goal: make gameplay consume parsed `LEVEL001.P2D` level chunks instead of only
the compiled-in tiny scene, while preserving deterministic host tests and PS1
primitive fallback behavior.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 16.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan runtime p2d level chunks` |
| 16.2 | Shared `p3_level` parser for level header, tile kinds, entity kinds, tile spans, entities, checkpoints, and props | Host unit tests cover valid and invalid chunks | `core: parse p2d level chunks` |
| 16.3 | Gameplay can render from an installed `P3Level` and falls back to the tiny scene if none is installed | Host gameplay/render tests cover loaded and fallback paths | `core: render loaded level` |
| 16.4 | PS1 runtime reads `LEVEL001.P2D` chunks, validates them through `p3_level`, and installs the level before gameplay | Docker PS1 build links level loader symbols | `ps1: load level chunks from cd` |
| 16.5 | Artifact validator checks level loader symbols and full headless evidence | `./scripts/build-all.sh` | `docs: record runtime p2d level chunks` |

Red-team notes and resolutions:

- Concern: parsing level chunks only on PS1 could diverge from host gameplay
  tests. Resolution: parsing lives in shared core code and is unit-tested on the
  host; PS1 only supplies chunk bytes.
- Concern: partial CD reads could install corrupt or incomplete level state.
  Resolution: chunks are parsed into a staging `P3Level`; gameplay only receives
  the level after every required chunk validates.
- Concern: the level bundle is wider than the current static 320px viewport.
  Resolution: this slice uses a fixed viewport and culls/expands only visible
  tile cells; camera scrolling remains a later gameplay slice.
- Concern: real level entities contain kinds without sprite assets yet.
  Resolution: render commands preserve entity kind ids; known ids use textured
  sprites and unknown ids continue through the existing primitive fallback.
- Concern: render-list overflow could be hidden by expanding tile spans.
  Resolution: level render code checks push return values, culls to the current
  viewport, and host tests assert no overflow for the bundled level.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Shared core now includes `p3_level`, a host-tested parser for `LVHD`, `LTYP`,
  `ETYP`, `LVTL`, `LENT`, `LCHK`, `EPRP`, `PKEY`, and `PVAL` chunks.
- `P3Game` can render from an installed `P3Level`, expanding visible tile spans
  into tile commands and preserving entity kind ids as sprite commands.
- `P3Shell` owns an installed level pointer and reapplies it after Start Game
  and attract-mode resets, so `p3_game_init` no longer loses the loaded level.
- PS1 boot reads all nine `LEVEL001.P2D` chunks with aligned CD reads, validates
  them through shared `p3_level_parse_chunks`, and installs the parsed level
  into the shell only after full success.
- If level loading fails, boot prints a compact status and gameplay keeps using
  the existing tiny hardcoded scene fallback.
- Artifact validation now requires `p3_level_parse_chunks`,
  `p3_shell_set_level`, `p3_ps1_cd_read_level001_chunk`, and
  `p3_ps1_level_load_from_cd` in the PS1 map.

## Milestone 17: Level Camera And Bounds

Goal: make gameplay interpret loaded level coordinates as world-space
coordinates, clamp the player to the loaded level width, and render the current
viewport through a deterministic camera, while preserving the no-level tiny
scene fallback.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 17.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan level camera slice` |
| 17.2 | `P3Game` owns camera state and level-aware player X bounds | Host unit tests prove camera clamp and movement | `core: add level camera bounds` |
| 17.3 | Loaded-level render path subtracts camera X from tiles/entities/player and keeps visible culling bounded | Host render tests prove scrolled viewport commands and no overflow | `core: render level camera viewport` |
| 17.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record level camera slice` |

Red-team notes and resolutions:

- Concern: camera motion could become a hidden gameplay input. Resolution:
  player position remains world-space and input/physics do not read camera
  state; camera is derived after movement and included in the deterministic
  state hash.
- Concern: scrolling could explode render command counts when tile spans are
  expanded. Resolution: tile cells and entities are culled against the 320x240
  viewport after camera transform before render commands are pushed.
- Concern: a loaded level narrower than the screen could produce negative or
  unstable camera bounds. Resolution: camera max clamps to zero when world width
  is less than or equal to the screen width.
- Concern: the tiny fallback scene could regress. Resolution: no-level gameplay
  keeps camera at zero and the existing render hash remains asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- `P3Game` now tracks deterministic `camera_x` / `camera_y` state, derives the
  camera from world-space player position, and includes camera state in
  `p3_game_state_hash`.
- Loaded levels clamp player X to the level world width instead of the one-screen
  fallback bounds.
- Loaded-level tile spans, entities, and the player sprite render through the
  camera transform; the no-level tiny scene keeps camera zero and retains its
  existing render hash.
- The loaded-level renderer culls cells/entities after camera transform so only
  visible viewport commands are pushed.
- Host tests cover narrow-level fallback camera zero, wide-level camera clamp,
  scrolled tile/entity/player screen positions, and no render-list overflow.

## Milestone 18: Core Debug Overlay

Goal: add a deterministic, host-tested debug overlay that can be toggled with
Select, appears in render-list hashes, and gives PS1/runtime diagnostics a
visual path without per-frame logging.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 18.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan core debug overlay` |
| 18.2 | `P3Shell` owns overlay enabled state plus platform-fed debug stats | Host unit tests prove Select toggles overlay independently of gameplay | `core: add debug overlay state` |
| 18.3 | Render-list builder appends overlay text for frame, tier, command count, memory high-water, VRAM pages, and fatal code | Host render/hash tests prove overlay commands appear and change hashes | `core: render debug overlay` |
| 18.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record core debug overlay` |

Red-team notes and resolutions:

- Concern: overlay state could perturb gameplay simulation. Resolution: overlay
  toggle lives in shell state, not `P3Game`, and only affects render-list
  emission.
- Concern: platform-only values like memory high-water and VRAM page use could
  be faked in core. Resolution: core stores explicit debug stats provided by the
  platform; default values are zero and host tests set known values.
- Concern: overlay command count could recursively depend on itself. Resolution:
  command count reports the count before overlay rows are appended.
- Concern: Select already exits attract mode as "any button". Resolution: Select
  toggles overlay first, and attract still exits on the same input after the
  toggle path is recorded.
- Concern: noisy logs could creep back in. Resolution: this slice adds visual
  render commands only; no per-frame `printf` path is introduced.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Select toggles `P3Shell.debug_overlay_enabled` without consuming the input
  from gameplay or shell state transitions.
- `P3DebugStats` carries platform-fed memory high-water bytes, VRAM page use,
  and last fatal code; default stats are zero and can be reset explicitly.
- `p3_shell_build_render_list` appends four debug text rows when enabled:
  frame/base-command count, tier/camera, memory/VRAM, and fatal code.
- Overlay command count reports the pre-overlay render-list count to avoid
  recursive count drift.
- Host tests prove Select toggle behavior, stats reset/set behavior, overlay
  text contents, overlay count delta, and render-list hash changes.
- PS1 feeds the debug stats setter each frame with current sprite VRAM page use,
  and artifact validation now requires `p3_shell_set_debug_stats` in the map.

## Milestone 19: Tile-Kind Floor Collision

Goal: make loaded levels use collision derived from tile kind names for initial
floor landing and falling, while preserving the existing no-level flat-ground
fallback.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 19.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan tile collision slice` |
| 19.2 | Core `p3_level` exposes tile-kind solidity helpers | Host tests cover solid and non-solid names | `core: add tile solidity metadata` |
| 19.3 | `P3Game` resolves loaded-level floor Y from solid tile spans and falls when no floor exists | Host tests cover landing on platform, falling off edge, and fallback ground | `core: collide player with level floors` |
| 19.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record tile collision slice` |

Red-team notes and resolutions:

- Concern: this could overclaim a full collision system. Resolution: this slice
  implements only top-of-tile floor collision for the player; side collision,
  ceilings, slopes, moving platforms, destructible crumble behavior, and entity
  interactions remain later slices.
- Concern: tile names could make gameplay depend on render assets. Resolution:
  collision classification lives in core `p3_level` helpers and consumes tile
  kind names from the parsed level metadata, not renderer colors or textures.
- Concern: the current tiny scene uses a different visual floor height.
  Resolution: no-level gameplay keeps the legacy `P3_PLAYER_GROUND_Y` fallback;
  loaded-level gameplay uses tile spans and a collision height.
- Concern: walking off a loaded-level platform could leave `player_on_ground`
  stuck true. Resolution: each step checks whether a solid floor remains under
  the player's feet and starts falling when it does not.
- Concern: fast falling could tunnel through a one-tile platform. Resolution:
  landing checks compare the previous foot Y and current foot Y against the
  nearest solid floor crossed this frame.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Core `p3_level` classifies `ground`, `brick`, `pipe`, and `crumble` tile
  kinds as solid floor candidates; null, unknown, and decorative kinds remain
  non-solid.
- Loaded-level `P3Game` resolves the player's floor from solid tile spans,
  lands only when the falling foot crosses a solid top surface, and starts
  falling when the floor disappears under the collision footprint.
- No-level gameplay still uses the legacy `P3_PLAYER_GROUND_Y` flat-ground
  fallback and existing deterministic fallback hashes.
- Host tests cover tile solidity names, invalid tile indices, landing on a
  loaded platform, falling off a loaded platform edge, and the no-level ground
  fallback.
- Artifact validation now requires `p3_level_tile_is_solid` in the PS1 map.

## Milestone 20: Loaded-Level Wall And Ceiling Collision

Goal: make loaded-level solid tile spans block player horizontal movement and
upward head movement, while preserving the no-level tiny-scene fallback hashes.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 20.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan wall ceiling collision slice` |
| 20.2 | Core loaded-level AABB span queries for horizontal collision | Host tests cover left/right wall blocking and pass-through gaps | `core: collide player with level walls` |
| 20.3 | Core loaded-level ceiling collision while jumping | Host tests cover head bonk and falling after impact | `core: collide player with level ceilings` |
| 20.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record wall ceiling collision slice` |

Red-team notes and resolutions:

- Concern: this could overclaim a full platformer collision system. Resolution:
  this slice remains axis-aligned tile-span collision for solid tiles only;
  slopes, one-way platforms, moving platforms, crush checks, entity collision,
  and destructible crumble behavior remain later slices.
- Concern: horizontal collision could change legacy tiny-scene replay hashes.
  Resolution: loaded-level collision paths are gated behind an installed
  `P3Level`; the no-level fallback keeps its existing screen-bound clamp and
  flat-ground rules.
- Concern: resolving X before Y can create corner sticking. Resolution: this
  slice uses deterministic axis-separated movement, with X resolved before
  vertical motion and floor/ceiling tests using the resolved X footprint.
- Concern: span-based collision could miss long spans or gaps. Resolution:
  collision queries test expanded span AABBs and host tests cover blocking,
  pass-through when a gap exists, and non-solid names via existing solidity
  metadata.
- Concern: upward collision could leave the player embedded in a ceiling.
  Resolution: ceiling checks compare the previous and current head Y, clamp the
  player below the crossed solid bottom, and clear upward velocity.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Loaded-level `P3Game` now resolves horizontal movement against solid tile-span
  AABBs, clamping rightward and leftward movement to the blocking tile edge and
  clearing horizontal velocity on impact.
- Upward loaded-level movement now checks crossed solid tile bottoms, clamps the
  player below the ceiling, and clears upward velocity so gravity takes over on
  following frames.
- Collision remains deterministic and axis-separated: input sets velocity,
  horizontal movement resolves first, then vertical floor/ceiling checks use the
  resolved X footprint.
- The no-level tiny scene still uses the legacy screen-bound clamp and
  flat-ground fallback; the existing no-level replay hash remains asserted.
- Host tests cover right-wall blocking, left-wall blocking, wall gap
  pass-through, ceiling impact, ceiling gap pass-through, and the existing
  floor/fall/no-level fallback cases.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 21: Loaded-Level Pickup Entities

Goal: make loaded-level direct pickup entities affect gameplay state by updating
score/treat counters once and suppressing collected pickup sprites from future
render lists.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 21.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan pickup entity slice` |
| 21.2 | Core collection state and direct pickup classification | Host tests cover direct pickup score/treat effects and one-shot behavior | `core: collect loaded level pickups` |
| 21.3 | Render path skips collected pickup entities while keeping non-pickups visible | Host tests compare render commands before/after collection | `core: hide collected pickups` |
| 21.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record pickup entity slice` |

Red-team notes and resolutions:

- Concern: this could overclaim full entity gameplay. Resolution: this slice
  only handles direct static pickups (`kibble`, `big_kibble`,
  `zoomies_treat`); enemies, question-block contents, powerups, checkpoints,
  goals, and hazards remain explicit later milestones.
- Concern: collected state could depend on mutable level data. Resolution:
  collection lives in `P3Game` as an entity-index bitset and resets on game
  init or loaded-level install; parsed `P3Level` data remains immutable.
- Concern: repeated overlap could farm score every frame. Resolution: pickups
  check the collected bit before applying score/treat rewards and rendering.
- Concern: hiding collected entities could hide non-pickup actors. Resolution:
  render suppression is gated by both collected bit and direct pickup
  classification.
- Concern: extending the state hash could regress no-level replay checks.
  Resolution: loaded-level collection state is hashed only for installed
  loaded levels; the no-level fallback hash remains asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- `P3Game` now owns a 64-entry loaded-level entity collection bitset that resets
  on game init or loaded-level install without mutating parsed `P3Level` data.
- Direct static pickups classify by entity kind: `kibble` gives 100 points and
  1 treat, `big_kibble` gives 500 points and 5 treats, and `zoomies_treat`
  gives 1000 points and 1 treat.
- Pickup overlap uses the same 16x16 player/entity AABB convention as the
  loaded-level collision slices and applies rewards only once per entity.
- Collected direct pickups are skipped by the loaded-level render path, while
  non-pickup entities remain visible even if they overlap the player.
- Loaded-level state hashes include the collection bitset; no-level gameplay
  skips that hash field so the legacy fallback replay hash remains asserted.
- Host tests cover multi-pickup one-shot rewards, non-pickup overlap, collected
  sprite suppression, non-pickup render preservation, and HUD text after pickup.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 22: Loaded-Level Goal Trigger

Goal: render loaded-level goal coordinates as an in-world marker and latch a
deterministic completion frame when the player overlaps the marker.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 22.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan loaded goal trigger` |
| 22.2 | Core `P3Game` completion state latched from loaded-level goal overlap | Host tests cover first-frame latch and one-shot completion frame | `core: latch loaded level goal` |
| 22.3 | Loaded-level renderer emits a goal marker through camera culling | Host tests cover goal sprite visibility and camera coordinates | `core: render loaded level goal` |
| 22.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record loaded goal trigger` |

Red-team notes and resolutions:

- Concern: this could overclaim a full campaign/session loop. Resolution: this
  slice only exposes core goal completion state; shell high-score insertion,
  victory menus, save prompts, level restart, and next-level routing remain
  later milestones.
- Concern: repeated overlap could update completion timing every frame.
  Resolution: completion state latches once with the current core frame and is
  not changed by later steps.
- Concern: rendering a goal marker could depend on a missing sprite asset.
  Resolution: the render command uses a stable `flag` sprite id and the PS1
  renderer already has a primitive fallback for unknown sprites.
- Concern: camera scrolling could render the marker at the wrong coordinate.
  Resolution: the goal marker uses the same world-to-screen camera transform and
  viewport culling as entities.
- Concern: no-level fallback replay hashes could move. Resolution: goal state
  and marker rendering are loaded-level-only; the no-level replay hash remains
  asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- `P3Game` now exposes loaded-level completion state through `goal_reached` and
  `completion_frame`, both reset on game init or level install.
- Goal overlap uses the same 16x16 AABB convention as entities and pickups, and
  latches the current core frame exactly once.
- Loaded-level state hashes include goal completion state; no-level gameplay
  skips those fields so the existing fallback replay hash remains asserted.
- The loaded-level renderer emits a `flag` sprite command at `goal_x`/`goal_y`
  using the same camera transform and viewport culling as entities.
- The PS1 renderer can display the marker through its existing unknown-sprite
  primitive fallback until dedicated flag art exists.
- Host tests cover one-shot completion latching, reset on level clear, default
  goal marker visibility, and scrolled camera marker coordinates.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 23: Shell Goal Completion Flow

Goal: make the shell consume core goal completion from active gameplay by
recording a deterministic in-memory score entry and routing to High Scores,
without performing memory-card writes during gameplay.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 23.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan shell goal completion flow` |
| 23.2 | Gameplay shell state inserts a `RUN` score and enters High Scores on goal completion | Host tests cover score insertion, routing, and one-shot behavior | `core: route completed runs to scores` |
| 23.3 | Completion flow avoids storage writes and does not affect attract mode persistence | Host tests cover storage call counts and attract save preservation | `core: keep completion flow storage-free` |
| 23.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record shell goal completion flow` |

Red-team notes and resolutions:

- Concern: this could overclaim a finished victory/menu flow. Resolution: this
  slice only routes completed gameplay to the existing High Scores screen;
  victory banners, initials entry, retry/next-level menus, and explicit save
  prompts remain later milestones.
- Concern: gameplay completion could block on memory-card IO. Resolution:
  completion mutates only the in-memory save table; memory-card writes remain
  user-triggered from Save/Load menu states.
- Concern: attract-mode replays could pollute high scores. Resolution: attract
  still steps `P3Game` directly and does not run the gameplay completion handler.
- Concern: repeated shell steps could insert duplicate scores. Resolution: the
  shell leaves gameplay immediately after handling completion, so the insert
  path can run only once for that completed session.
- Concern: large unsigned gameplay scores could overflow the score API.
  Resolution: shell clamps the submitted value to signed 32-bit max before
  calling `p3_scores_insert`.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Active gameplay now consumes `P3Game.goal_reached` after stepping the core,
  inserts the current run score into the in-memory save table as `RUN`, and
  routes immediately to the existing High Scores screen.
- Score submission clamps unsigned gameplay score values to signed 32-bit max
  before calling the fixed high-score table API.
- The completion route does not call memory-card storage; persistence remains a
  user-triggered Save/Load menu action.
- Leaving gameplay after completion prevents duplicate score inserts on later
  shell steps.
- Attract mode still steps `P3Game` directly and does not run the gameplay
  completion handler, so demo goal overlap cannot mutate high scores.
- Host tests cover routing, score row rendering, one-shot insertion, storage
  call counts, signed-score clamp, and attract-mode isolation.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 24: Loaded-Level Checkpoint Respawn

Goal: make parsed loaded-level checkpoints activate deterministic respawn points
and return the player to the active respawn point after falling below the level.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 24.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan checkpoint respawn slice` |
| 24.2 | `P3Game` tracks active checkpoint and respawn coordinates | Host tests cover checkpoint activation and spawn fallback | `core: activate loaded level checkpoints` |
| 24.3 | Loaded-level fall-out respawns player at active checkpoint/spawn | Host tests cover fall respawn, score/pickup preservation, and camera reset | `core: respawn below loaded levels` |
| 24.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record checkpoint respawn slice` |

Red-team notes and resolutions:

- Concern: this could overclaim a lives/death system. Resolution: this slice
  only implements deterministic fall-out respawn; damage, lives, death
  animation, invulnerability, hazards, and continue screens remain later work.
- Concern: respawn could erase collected pickups or score unexpectedly.
  Resolution: respawn resets only player position, velocity, floor state, and
  camera; score, treats, collected pickup bits, and goal state are preserved.
- Concern: checkpoint coordinates might not be on solid ground. Resolution:
  respawn uses the authored checkpoint coordinate, then applies the same
  loaded-level floor snap used by spawn install when a solid floor is present.
- Concern: falling forever could hide bugs in loaded levels. Resolution:
  loaded gameplay now treats player top Y below level pixel height as a
  deterministic fall-out condition and increments a respawn counter.
- Concern: no-level fallback replay hashes could move. Resolution: checkpoint
  and fall-out respawn logic are loaded-level-only; the no-level replay hash
  remains asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- `P3Game` now tracks loaded-level respawn coordinates, active checkpoint index,
  and respawn count, with spawn coordinates as the initial fallback.
- Checkpoint activation uses the same 16x16 AABB convention as pickups and
  goals, and updates respawn coordinates without mutating parsed `P3Level`
  data.
- Loaded-level fall-out treats player top Y below the level pixel height as a
  respawn condition.
- Respawn resets player position, velocity, floor state, and camera, then snaps
  to a solid floor if one exists under the respawn footprint.
- Respawn preserves score, treats, collected pickup bits, active checkpoint, and
  goal state.
- Loaded-level hashes include respawn/checkpoint state; no-level gameplay skips
  those fields so the existing fallback replay hash remains asserted.
- Host tests cover spawn fallback initialization, checkpoint activation, spawn
  fall-out respawn, checkpoint fall-out respawn, preservation of score/treats
  and collected pickups, and camera reset.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 25: Loaded-Level Checkpoint Markers

Goal: render parsed loaded-level checkpoints as visible in-world markers, with a
distinct active marker after checkpoint activation.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 25.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan checkpoint markers` |
| 25.2 | Loaded-level renderer emits checkpoint marker commands through camera culling | Host tests cover marker visibility and scrolled coordinates | `core: render checkpoint markers` |
| 25.3 | Active checkpoint marker uses a distinct render id | Host tests cover marker id change after activation | `core: render active checkpoint marker` |
| 25.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record checkpoint markers` |

Red-team notes and resolutions:

- Concern: marker rendering could overclaim checkpoint UI polish. Resolution:
  this slice only emits stable render commands; dedicated checkpoint art,
  animation, audio, and HUD messaging remain later milestones.
- Concern: unknown checkpoint sprite ids could disappear on PS1. Resolution:
  marker ids are normal sprite commands and the PS1 renderer already draws an
  unknown-sprite primitive fallback.
- Concern: inactive markers could add too many commands on large levels.
  Resolution: markers use the same viewport culling as entities and are bounded
  by `P3_LEVEL_MAX_CHECKPOINTS`.
- Concern: active marker state could perturb no-level hashes. Resolution:
  checkpoint marker rendering and active state are loaded-level-only; no-level
  replay hash remains asserted.
- Concern: marker ordering could affect readability. Resolution: checkpoint
  markers render after tiles and before goal/entities/player, keeping them
  visible without occluding the player command.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is not
  launched.

Implemented runtime behavior:

- Loaded-level render now emits `checkpoint` sprite commands for visible
  inactive checkpoints and `checkpoint_active` for the active checkpoint.
- Checkpoint markers use the same world-to-screen camera transform and viewport
  culling as goal and entity sprites.
- Marker commands render after tiles and before the goal, entities, and player,
  keeping the final player command stable.
- Marker ids intentionally rely on the PS1 renderer unknown-sprite primitive
  fallback until dedicated checkpoint art exists.
- Host tests cover default marker presence, active-marker id switching after
  checkpoint activation, marker screen coordinates, and scrolled camera marker
  coordinates.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 26: Question Block Contents

Goal: make parsed loaded-level `question` entities use their `contains`
property as a one-shot pickup reward when the player jumps into the block from
below.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 26.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan question block contents` |
| 26.2 | Upward head-hit logic reads parsed `contains` props and awards pickup rewards once | Host tests cover kibble/big-kibble rewards, one-shot activation, and non-upward overlap | `core: trigger question block contents` |
| 26.3 | Activated question blocks render as a distinct empty id | Host tests cover `question` to `question_empty` render state | `core: render empty question blocks` |
| 26.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record question block contents` |

Red-team notes and resolutions:

- Concern: this could quietly become full entity collision. Resolution: this
  slice only handles upward player-head crossing against `question` entities;
  side hits, top standing, enemy contact, moving blocks, and spawned contents
  remain out of scope.
- Concern: entity properties could be bypassed with fixture-specific logic.
  Resolution: reward lookup must walk parsed `P3Level.props` and use the
  `contains` key/value tables.
- Concern: repeated bumps could farm score. Resolution: question blocks get a
  separate activated bitmask and reward only once.
- Concern: direct pickup collection could regress. Resolution: existing
  collected-pickup bits stay separate from question-block activation bits.
- Concern: unknown contents could corrupt score/treat state. Resolution:
  unrecognized or missing `contains` values do not award rewards.
- Concern: no-level replay hashes could move. Resolution: question-block state
  is loaded-level-only and the no-level state hash remains asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `P3Game` now tracks loaded-level question block activation bits separately
  from collected direct-pickup bits.
- During upward movement, loaded-level `question` entities detect a player head
  crossing from below, clamp the player below the block, and zero upward
  velocity.
- First activation reads the parsed `contains` property from `P3Level.props`
  and the prop key/value tables, then applies the same reward table as direct
  pickups for `kibble` and `big_kibble`.
- Activated question blocks render as `question_empty`; unactivated blocks
  continue to render as `question`.
- Missing or unrecognized `contains` values do not award score or treats.
- Loaded-level hashes include question activation state; no-level hashes skip
  the field and keep the existing no-level replay assertions.
- Host tests cover kibble reward, big-kibble reward, one-shot activation,
  separate collected/activated bits, non-upward overlap, and render transition
  from `question` to `question_empty`.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 27: Trampoline Entities

Goal: make parsed loaded-level `trampoline` entities provide a deterministic
upward bounce when the player lands on them from above.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 27.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan trampoline entities` |
| 27.2 | Falling movement detects crossed trampoline tops and applies bounce velocity | Host tests cover bounce, strongest/nearest landing choice, and no side/upward trigger | `core: bounce on trampolines` |
| 27.3 | Existing entity render path keeps trampoline sprites visible through camera culling | Host tests cover trampoline render command presence and camera position | `core: render trampoline entities` |
| 27.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record trampoline entities` |

Red-team notes and resolutions:

- Concern: this could become a broad entity physics system. Resolution: this
  slice only treats static `trampoline` entities as landing triggers; moving
  platforms, side collision, top standing, crush checks, and animation remain
  later work.
- Concern: trampoline bounce could fight solid floor landing. Resolution:
  falling movement checks crossed trampoline tops before solid floor spans, so
  an authored trampoline over a floor bounces instead of snapping to ground.
- Concern: side overlap or upward movement could launch the player. Resolution:
  bounce requires the player's feet to cross the trampoline top while moving
  downward.
- Concern: repeated bounce could pin the player. Resolution: bounce sets the
  player just above the trampoline and applies upward velocity, so the next
  frame is in the upward branch.
- Concern: this might alter no-level jump replay hashes. Resolution:
  trampoline handling is loaded-level-only; no-level fallback hashes remain
  asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Loaded-level falling movement now checks crossed `trampoline` entity tops
  before solid floor spans.
- A trampoline bounce clamps the player above the trampoline and applies
  `P3_PLAYER_TRAMPOLINE_VELOCITY`, which is stronger than the normal jump
  velocity.
- Bounce requires downward foot movement and horizontal overlap, so side
  misses and upward motion do not trigger it.
- When one frame crosses multiple trampoline tops, the earliest crossed top is
  selected deterministically.
- Trampoline entities remain visible through the existing loaded-level entity
  renderer and camera culling.
- No-level gameplay skips trampoline logic and keeps the existing no-level
  replay hash assertions.
- Host tests cover falling bounce, post-bounce upward motion, multiple crossed
  trampoline choice, side miss, upward non-trigger, visible trampoline render
  commands, and scrolled camera coordinates.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 28: Static Hazard Contact

Goal: make loaded-level enemy/static hazard entities trigger deterministic
respawn on player contact, using the existing checkpoint/spawn respawn path.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 28.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan static hazard contact` |
| 28.2 | Hazard classification and contact respawn in loaded gameplay | Host tests cover imported hazard ids, checkpoint ordering, and state preservation | `core: respawn on hazard contact` |
| 28.3 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record static hazard contact` |

Red-team notes and resolutions:

- Concern: this could overclaim enemy AI. Resolution: this slice only classifies
  static contact hazards (`prickle`, `boneling`, `chaser`, `springer`, `rollo`,
  and `swooper`); movement, attacks, stomp rules, knockback, animation, and
  invulnerability remain later work.
- Concern: hazard contact could conflict with checkpoint activation. Resolution:
  checkpoint update runs before hazard contact, so touching a checkpoint and a
  hazard in the same frame respawns at that checkpoint.
- Concern: hazard respawn could erase collected progress. Resolution: it reuses
  the existing loaded-level respawn path, preserving score, treats, collected
  pickups, activated questions, active checkpoint, and goal state.
- Concern: overlap with non-hazard entities could become punitive. Resolution:
  contact respawn is gated by explicit hazard ids; pickups, trampolines,
  question blocks, lifts, and powerup-like entities stay non-hazard until their
  own milestones define behavior.
- Concern: respawning directly onto a hazard could loop. Resolution: this slice
  does not add invulnerability or level validation; authored spawn/checkpoint
  placement must remain clear, and invulnerability is a later damage-system
  milestone.
- Concern: no-level replay hashes could move. Resolution: hazard contact is
  loaded-level-only; no-level replay hash assertions remain unchanged.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Loaded-level gameplay now classifies `prickle`, `boneling`, `chaser`,
  `springer`, `rollo`, and `swooper` as static contact hazards.
- Hazard overlap uses the same 16x16 entity/player AABB convention as pickups,
  checkpoints, and goals.
- Hazard contact reuses the existing loaded-level respawn path, increments the
  respawn counter, resets player position/velocity/floor state/camera, and
  preserves score, treats, collected pickups, activated questions, active
  checkpoint, and goal state.
- Checkpoint activation runs before hazard contact, so a same-frame
  checkpoint/hazard overlap respawns at the newly activated checkpoint.
- Hazard contact runs before goal completion, so a same-frame hazard/goal
  overlap cannot complete the run.
- Non-hazard overlap remains non-punitive for pickups, questions, trampolines,
  lifts, and powerup-like entity ids.
- No-level gameplay skips hazard contact and keeps the existing no-level replay
  hash assertions.
- Host tests cover all imported hazard ids, checkpoint-before-hazard ordering,
  state preservation after hazard respawn, and non-hazard overlap.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 29: Powerup Items

Goal: make imported `star_bone` and `flutter_collar` item entities affect
loaded-level gameplay state deterministically.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 29.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan powerup items` |
| 29.2 | `star_bone` grants timed hazard immunity | Host tests cover collection, countdown, hazard suppression, and expiry | `core: add star bone immunity` |
| 29.3 | `flutter_collar` unlocks held-jump glide while falling | Host tests cover collection, fall-speed cap, and no cap before unlock | `core: add flutter collar glide` |
| 29.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record powerup items` |

Red-team notes and resolutions:

- Concern: this could become the full power/lives/damage system. Resolution:
  this slice only implements `star_bone` as timed hazard immunity and
  `flutter_collar` as a glide unlock; size tiers, lives, knockback, audio,
  particles, and HUD redesign remain later work.
- Concern: powerup state could mutate parsed level data. Resolution: collection
  and powerup state live in `P3Game` bitsets/fields; parsed `P3Level` remains
  immutable.
- Concern: star immunity could make goals or pickups inconsistent. Resolution:
  it only suppresses loaded hazard-contact respawn while the timer is nonzero;
  pickups, checkpoints, goal overlap, and fall-out respawn keep their existing
  behavior.
- Concern: glide could change normal jump feel. Resolution: glide only caps
  downward velocity while airborne, falling, Cross is held, and the collar has
  been collected.
- Concern: powerup state could leak into no-level fallback hashes. Resolution:
  powerup collection and hashes are loaded-level-only; no-level replay
  assertions remain unchanged.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `P3Game` now tracks loaded-level `star_frames` and `flutter_unlocked` state,
  both reset on level install/clear and included in loaded-level state hashes.
- `star_bone` direct entities collect once, hide from future render lists, and
  set a 480-frame star immunity timer without adding score or treats.
- Question blocks can now release `star_bone` through the shared collectible
  effect path.
- While the star timer is nonzero, loaded-level hazard overlap does not trigger
  respawn; after expiry, the same hazard overlap uses the existing respawn path.
- `flutter_collar` direct entities collect once, hide from future render lists,
  and unlock glide.
- Glide caps downward velocity to `P3_PLAYER_GLIDE_FALL_SPEED` only while the
  player is airborne, falling, in a loaded level, holding Cross, and has
  collected the collar.
- Normal falling remains unchanged before collar collection or when Cross is not
  held.
- No-level gameplay skips powerup collection/hash fields and keeps the existing
  no-level replay hash assertions.
- Host tests cover direct star collection, question-block star release, star
  sprite hiding, hazard suppression, star expiry, direct collar collection,
  collar sprite hiding, glide fall-speed capping, and glide preconditions.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 30: Lift Platforms

Goal: make imported loaded-level `lift` entities behave as deterministic
vertical moving platforms that the player can land on and ride.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 30.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan lift platforms` |
| 30.2 | Falling movement lands on moving lift tops and grounded players ride their vertical delta | Host tests cover landing, riding upward/downward, side miss, and no-level stability | `core: ride lift platforms` |
| 30.3 | Loaded-level renderer draws `lift` sprites at the same frame-derived moving position as collision | Host tests cover moving lift render coordinates and camera culling | `core: render moving lift platforms` |
| 30.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record lift platforms` |

Red-team notes and resolutions:

- Concern: this could quietly become the full Scamper moving-platform system.
  Resolution: this slice only supports parsed `lift` entities as vertical
  elevators; horizontal trams, side pushing, crush checks, slopes, animation,
  and editor-authored timing remain later work.
- Concern: moving platform state could add save/hash churn. Resolution: lift
  position is derived from `P3Game.frame` and entity index; no mutable per-lift
  state is added.
- Concern: lift collision could fight trampolines or tile floors. Resolution:
  falling movement keeps trampoline bounces first, then checks crossed lift
  tops, then falls back to solid tile floors.
- Concern: riding a lift could keep the player attached after walking off.
  Resolution: grounded carry only applies when the player's feet are exactly
  on the previous lift top and the current horizontal player bounds overlap
  the lift top.
- Concern: collision and render could disagree by one frame. Resolution:
  landing, riding, and rendering all use the same frame-derived lift-position
  helper, with physics using the next frame for the post-step platform top.
- Concern: a moving lift could affect the legacy no-level replay hashes.
  Resolution: all lift behavior is gated to loaded levels; no-level fallback
  hashes remain asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Loaded-level `lift` entities now use a deterministic vertical bob derived
  from `P3Game.frame` and entity index, with 32 pixels of travel over a
  120-frame period.
- Falling movement checks crossed lift tops after trampoline bounce checks and
  before solid tile floors, then lands the player on the post-step lift top.
- Grounded players ride a lift's vertical delta while their feet are exactly on
  the current lift top and their horizontal bounds overlap the lift.
- Walking off the lift clears grounded state through the existing loaded-level
  edge-fall path; side misses do not attach or land on lifts.
- Loaded-level rendering draws `lift` sprites at the same frame-derived moving
  Y position used by collision, including when the camera is scrolled.
- No-level gameplay skips lift behavior and keeps the existing no-level replay
  hash assertions.
- Host tests cover falling landing, upward/downward riding, side miss,
  walk-off release, moving render coordinates, scrolled camera render
  coordinates, and no-level replay stability.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 31: Moving Hazard Positions

Goal: make imported loaded-level enemy hazard ids occupy deterministic moving
positions for contact and render, without adding a broad mutable actor system.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 31.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan moving hazard positions` |
| 31.2 | Hazard contact resolves frame-derived positions for ground patrols, springer hops, and swooper weave | Host tests cover moved contact, static prickle baseline, star suppression, and no-level stability | `core: collide with moving hazards` |
| 31.3 | Loaded-level renderer draws those hazard ids at the same frame-derived positions as contact | Host tests cover ground, springer, swooper, and camera-scrolled render coordinates | `core: render moving hazards` |
| 31.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record moving hazard positions` |

Red-team notes and resolutions:

- Concern: this could become a half-built live actor system. Resolution: this
  slice has no per-entity velocity, facing, health, alert, death, projectile,
  shell, or combat state; positions are pure functions of `P3Game.frame`,
  entity index, entity kind, and authored tile coordinates.
- Concern: source Scamper enemies react to walls, ledges, stomps, and player
  proximity. Resolution: this slice only ports the first visual/runtime motion
  layer: ground hazards patrol, springers hop, and swoopers weave. Chaser alert
  AI, ledge-aware walking, stomp/pounce rules, rollo shell curling, projectile
  attacks, and enemy death rewards remain later milestones.
- Concern: moving hazard contact could disagree with what the player sees.
  Resolution: contact after a gameplay step uses the next-frame hazard
  position, matching the render list after `game->frame` increments.
- Concern: moving an enemy could interfere with collectibles, question blocks,
  lifts, or checkpoints. Resolution: only explicit hazard ids use moving
  contact coordinates; pickups and non-hazard interactions keep their existing
  static or lift-specific paths.
- Concern: star immunity could regress. Resolution: moving hazard overlap still
  flows through the existing star-timer suppression before respawn.
- Concern: no-level replay hashes could move. Resolution: all moving hazard
  resolution is loaded-level-only; no-level fallback hashes remain asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Loaded-level hazard positions can now be resolved as pure frame-derived world
  coordinates without mutating parsed `P3Level` data or adding per-enemy state.
- `boneling`, `chaser`, and `rollo` patrol left from their authored tile and
  return over a 96-frame triangle-wave period.
- `springer` hops vertically above its authored tile over an 84-frame
  triangle-wave period.
- `swooper` weaves left and down from its authored tile over a 120-frame
  triangle-wave period.
- Hazard contact uses the next-frame resolved position so post-step collision
  lines up with the render list seen after `game->frame` increments.
- `prickle` remains static, so spiky hazard behavior does not accidentally gain
  patrol motion.
- Star immunity still suppresses moving hazard respawn through the existing
  timer gate.
- Loaded-level rendering now draws moving hazard ids and lifts through the same
  shared entity-position helper, including camera-scrolled coordinates.
- Pickups, question blocks, trampolines, checkpoints, and goals keep their
  previous static or type-specific collision paths.
- No-level gameplay keeps the existing replay hash assertions.
- Host tests cover moved ground-hazard contact, static prickle baseline,
  springer hop contact, swooper weave contact, star suppression, moving hazard
  render positions, camera-scrolled render coordinates, and no-level replay
  stability.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 32: Yard-Romp Sprite Asset Expansion

Goal: expand `COMMON.P2D` and the PS1 sprite metadata from the four-sprite
starter pack to the registered Scamper art used by the imported `yard-romp-1`
entities.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 32.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan yard romp sprite expansion` |
| 32.2 | `assetc` palette conversion supports the imported entity sprite ids and defaults to the yard-romp registered set | Asset tests cover sprite ids, frame/VRAM budgets, and generated metadata | `tools: expand yard romp sprite assets` |
| 32.3 | Generated sprite fixtures and P2D goldens are refreshed for the expanded common pack | Host asset test and artifact validator compare regenerated manifests | included with implementation commit |
| 32.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record yard romp sprite expansion` |

Red-team notes and resolutions:

- Concern: expanding art could silently exceed PS1 VRAM or metadata budgets.
  Resolution: keep the default set to 15 registered ids, under the existing
  16-sprite, 128-frame, 256-pixel-high atlas, and 64 KB sprite VRAM gates.
- Concern: this could turn into a full campaign asset import. Resolution: this
  slice only covers `yard-romp-1` registered entity art: `munchii`, enemy
  hazards, pickups/powerups, trampoline/lift, and the existing `steak` test
  item. Later worlds, markers, tiles, particles, audio, and boss assets remain
  separate slices.
- Concern: `question`, `question_empty`, `flag`, `checkpoint`, and
  `checkpoint_active` are already visible but not Scamper registry sprites.
  Resolution: they continue through the existing primitive fallback until
  dedicated pspsps marker art is added.
- Concern: changing generated sprite counts could break PS1 runtime chunk
  parsing. Resolution: regenerate the tracked header/golden manifests together;
  runtime `COMMON.P2D` chunk sizes must match the generated constants used by
  `p3_ps1_assets`.
- Concern: expanded sprite art could change gameplay determinism. Resolution:
  only asset compiler outputs, sprite metadata, and render texture lookup
  change; core game state hashes remain tier-independent.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime/tooling behavior:

- `assetc` now defaults to the 15 registered sprite ids used by the imported
  `yard-romp-1` entity set: `munchii`, `boneling`, `rollo`, `kibble`,
  `big_kibble`, `prickle`, `springer`, `flutter_collar`, `swooper`,
  `trampoline`, `lift`, `star_bone`, `steak`, `chaser`, and
  `zoomies_treat`.
- Palette conversion now supports the newly included Scamper palette functions:
  bone, rollo, kibble, springer, flutter collar, trampoline, lift, star bone,
  chaser, and treat.
- The frame parser now scans Rust frame arrays while ignoring brackets inside
  string literals, so glyph art such as `[===]` and `[####]` converts
  deterministically.
- Generated sprite metadata now covers 15 sprites and 74 frames with a
  204-pixel-high 4bpp atlas page and 15 CLUT rows.
- `COMMON.P2D` now carries 26112 bytes of atlas data, 480 bytes of CLUT data,
  and refreshed sprite frame/asset tables; the bundle remains under its
  64 KB common-asset budget.
- `question`, `question_empty`, `flag`, `checkpoint`, and `checkpoint_active`
  continue through primitive fallback because they are pspsps marker ids rather
  than registered Scamper sprite ids.
- Host asset tests compare the expanded sprite pack, PS1 sprite manifest, and
  P2D bundle manifest against regenerated goldens.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 33: Stompable Enemy Defeat

Goal: make loaded-level enemy hazards defeatable when Munchii falls onto them,
without replacing the current deterministic entity helpers with a broad actor
system.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 33.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan stompable enemy defeat` |
| 33.2 | Falling top contact defeats stompable hazard ids and bounces the player | Host tests cover ground, springer, and swooper stomps | `core: stomp enemy hazards` |
| 33.3 | Defeated hazards are hidden and cannot respawn the player; prickle and side contact stay lethal | Host tests cover render hiding, repeat contact, prickle, star, side-contact, and no-level stability | `core: hide defeated enemies` |
| 33.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record stompable enemy defeat` |

Red-team notes and resolutions:

- Concern: this could become a partial enemy actor system. Resolution: this
  slice adds only a fixed 64-bit defeated-entity bitset and derives all enemy
  positions from the existing frame/entity helpers.
- Concern: stomp and hazard contact could disagree by one frame. Resolution:
  both use the same next-frame resolved hazard position already used by
  moving-hazard contact.
- Concern: spiky hazards could accidentally become safe. Resolution: `prickle`
  remains non-stompable and uses the existing respawn path.
- Concern: side or underside contact could be misclassified as a stomp.
  Resolution: stomp requires the player's feet to cross the enemy top while
  moving downward during the step; other overlaps stay lethal.
- Concern: star immunity behavior could change. Resolution: active star
  immunity continues to suppress hazard consequences before stomp/respawn
  handling and does not mutate defeated enemies in this slice.
- Concern: defeated enemies could affect persistent save data or high scores.
  Resolution: defeated state is in `P3Game` only, included in loaded-level
  deterministic hashes, and is not serialized to memory-card saves.
- Concern: no-level replay hashes could move. Resolution: stomp logic is
  loaded-level-only and no-level hashes remain asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `P3Game` now tracks a fixed loaded-level `defeated_entities_mask`, resets it
  on level install/clear, and includes it only in loaded-level deterministic
  state hashes.
- `boneling`, `chaser`, `springer`, `rollo`, and `swooper` can now be defeated
  when the player's feet cross the hazard top while moving downward.
- Stomp checks use the same next-frame resolved entity positions as moving
  hazard contact, so ground patrols, springer hops, and swooper weaves line up
  with what the renderer shows after the step.
- A successful stomp grants 200 score, snaps the player onto the enemy top,
  applies an upward bounce, and keeps the player airborne.
- Defeated hazards are skipped by future hazard-contact checks and are hidden
  from loaded-level render lists.
- `prickle` remains non-stompable and lethal.
- Side, standing, or underside contact with stompable hazards still uses the
  existing respawn path.
- Active star immunity still suppresses hazard consequences before
  stomp/respawn handling and does not mark enemies defeated.
- No-level gameplay keeps the existing replay hash assertions.
- Host tests cover ground-hazard stomp, springer stomp, swooper stomp, defeated
  render hiding, repeat-contact suppression, prickle lethality, side-contact
  lethality, star-immunity non-defeat, and no-level replay stability.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 34: Chaser Proximity Lunge

Goal: make loaded-level `chaser` hazards react to nearby Munchii with a small
deterministic lunge, without introducing mutable enemy AI state.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 34.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan chaser proximity lunge` |
| 34.2 | `chaser` position helper offsets toward nearby player and feeds both collision and render | Host tests cover alert-left/right contact and render coordinates | `core: add chaser proximity lunge` |
| 34.3 | Non-alert and existing hazard rules stay stable | Host tests cover out-of-range, vertical mismatch, stomp, star, non-chasers, and no-level stability | `core: harden chaser lunge rules` |
| 34.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record chaser proximity lunge` |

Red-team notes and resolutions:

- Concern: this could become an unreviewable actor/AI system. Resolution: this
  slice adds no enemy velocity, facing, alert timers, pathfinding, or mutable
  per-enemy state; chaser position remains a pure function of game/player
  state, entity coordinates, and frame.
- Concern: render and collision could diverge. Resolution: the lunge is added
  inside the existing loaded-entity position helper already shared by moving
  hazard contact and render.
- Concern: instant reaction could create unfair off-screen hits. Resolution:
  the alert range and lunge distance are small, horizontal, camera-independent,
  and clamped to level bounds.
- Concern: vertical mismatch could make chasers attack through platforms.
  Resolution: alerting requires the player to be within a small vertical band
  of the chaser's authored row.
- Concern: non-chaser patrol behavior could regress. Resolution: boneling and
  rollo keep the existing triangle patrol; only `chaser` gets proximity lunge
  behavior.
- Concern: stomp/star rules could regress. Resolution: lunge only changes the
  resolved hazard position; existing stomp, defeated, and star-immunity gates
  remain authoritative.
- Concern: no-level replay hashes could move. Resolution: chaser lunge is
  loaded-level-only and no-level hashes remain asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `chaser` no longer uses the generic ground-patrol triangle while alerting;
  it resolves a small horizontal lunge toward the player's center instead.
- Alerting is stateless and bounded: the player must be within 64 horizontal
  pixels and 24 vertical pixels of the chaser's authored row, and the lunge is
  capped at 24 pixels.
- The lunge is applied in the shared loaded-entity position helper, so render,
  hazard contact, stomp checks, defeated hiding, and camera scrolled render
  paths use the same resolved position.
- Chaser positions remain clamped to loaded-level bounds.
- Out-of-range chasers and chasers with vertical player mismatch stay at their
  authored position rather than lunging through platforms.
- `boneling` and `rollo` continue using their previous triangle patrols.
- A lunging chaser can still be stomped from above, can still be suppressed by
  star immunity, and still obeys defeated-entity hiding after a stomp.
- No-level gameplay keeps the existing replay hash assertions.
- Host tests cover left/right alert contact, alert render coordinates,
  out-of-range no-lunge rendering, vertical-band gating, boneling patrol
  stability, lunging-chaser stomp, star-immunity suppression, and no-level
  replay stability.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 35: Ledge-Aware Ground Hazard Patrol

Goal: keep loaded-level ground hazard patrol positions on the solid floor span
they were authored on, without adding mutable walking AI or per-enemy direction
state.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 35.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan ledge aware patrols` |
| 35.2 | `boneling` and `rollo` patrol x positions clamp to the authored support span and feed render/contact | Host tests cover left-edge clamp, contact, and render coordinates | `core: clamp ground hazard patrols` |
| 35.3 | Existing non-ground and no-support behavior stays stable | Host tests cover no support fallback, chaser, springer/swooper, stomp/star, and no-level stability | `core: harden ledge patrol rules` |
| 35.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record ledge aware patrols` |

Red-team notes and resolutions:

- Concern: ledge awareness could quietly become a mutable walker system.
  Resolution: this slice adds no enemy direction, velocity, ledge probe state,
  turn animation, or per-frame AI update; the resolved position remains a pure
  function of entity data, level spans, and frame.
- Concern: clamping to any nearby floor could make enemies jump across
  platforms. Resolution: a ground hazard clamps only to a solid tile span
  directly below the entity's authored tile and containing that authored x
  coordinate.
- Concern: no-support fixtures could disappear or move unexpectedly.
  Resolution: if no matching support span exists, the previous patrol candidate
  is kept and still level-clamped.
- Concern: chaser proximity lunge could regress. Resolution: `chaser` remains
  on its separate lunge path and is not included in generic ground-patrol
  clamping.
- Concern: render and collision could diverge. Resolution: support clamping is
  inside the same loaded-entity position helper used by both paths.
- Concern: stomp/star rules could regress. Resolution: clamping only changes
  resolved position; existing stomp, defeated, and star-immunity gates remain
  authoritative.
- Concern: no-level replay hashes could move. Resolution: support clamping is
  loaded-level-only and no-level hashes remain asserted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Ground-patrol hazards now resolve their frame-derived x position through the
  authored support span directly below their entity tile.
- `boneling` and `rollo` clamp to that support span before the final level
  bounds clamp, so they do not patrol off the left edge of their platform.
- Support matching requires a solid span at `entity.y + 1` containing the
  authored entity x tile; unrelated nearby floors are ignored.
- If no authored support span is found, the previous patrol candidate is kept,
  preserving unsupported test fixtures and future airborne/spawned entities.
- Render, hazard contact, stomp checks, defeated hiding, and star immunity all
  use the same clamped position through the shared loaded-entity helper.
- `chaser` stays on its proximity-lunge path and is not support-clamped.
- `springer`, `swooper`, lifts, pickups, question blocks, checkpoints, and
  goals keep their existing position rules.
- No-level gameplay keeps the existing replay hash assertions.
- Host tests cover ledge-edge render clamping, clamped hazard contact, rollo
  clamping, no-support fallback, chaser isolation, clamped-hazard stomp,
  star-immunity suppression, and no-level replay stability.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 36: Core Gameplay Audio Events

Goal: introduce the deterministic audio command stream required by the design,
starting with gameplay events that the host harness can test and a later PS1 SPU
backend can consume.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 36.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan core audio events` |
| 36.2 | Shared `p3_audio` event-list API and `P3Game` last-step audio buffer | Host tests cover event push, capacity, and retrieval | `core: add audio event stream` |
| 36.3 | Gameplay emits deterministic events for jump, pickup, stomp, respawn, and goal | Host tests cover event order and no event on suppressed/no-op paths | `core: emit gameplay audio events` |
| 36.4 | Audio stream stays cosmetic and does not affect state/render determinism | Host tests cover hashes, no-level replay, loaded replay, and clear-after-read semantics | `core: harden audio event determinism` |
| 36.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record core audio events` |

Red-team notes and resolutions:

- Concern: audio could mutate gameplay timing or determinism. Resolution:
  audio events are an output command stream derived from gameplay transitions;
  they are not inputs, are not serialized, and are not included in state hashes.
- Concern: event emission could require a platform audio backend too early.
  Resolution: this slice adds only shared core events and host tests; PS1 SPU
  upload/playback remains a later backend slice that consumes the same events.
- Concern: event spam could overflow silently. Resolution: `P3AudioList` has a
  fixed capacity and overflow flag matching render-list style; tests cover it.
- Concern: events could be nondeterministic or frame-rate dependent. Resolution:
  events are emitted synchronously during fixed-step state transitions and
  returned as the last-step list.
- Concern: no-level and loaded-level behavior could diverge accidentally.
  Resolution: tests cover both fallback gameplay and loaded-level event paths.
- Concern: audio command strings could exceed PS1-friendly bounds. Resolution:
  event ids use short fixed identifiers copied into fixed-size buffers.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Added shared `p3_audio` with a fixed-capacity `P3AudioList`, short SFX ids,
  volume, pan, overflow reporting, and stable host-test hashing.
- `P3Game` now owns a last-step audio list and exposes it through
  `p3_game_build_audio_list`; reads copy the list and the next gameplay step
  clears it before emitting new events.
- Gameplay emits deterministic `jump`, `pickup`, `stomp`, `respawn`, and
  `goal` SFX events at their existing state-transition points.
- Pickup audio is shared by direct pickups, powerups, and question-block
  contents because all of those paths already use `apply_collectible_effect`.
- Suppressed hazard contact under star immunity emits no respawn or stomp
  event, and already-collected pickups stay silent on later frames.
- Audio events are not serialized, are not part of the state hash, and do not
  affect render-list hashes.
- Host tests cover audio-list capacity, id truncation, hashing, game copy-out,
  clear-on-next-step behavior, jump/pickup ordering, stomp, respawn, goal,
  suppressed/repeat silence, and loaded/no-level state/render independence.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 37: Shell Audio Routing

Goal: make the reusable shell expose deterministic audio events for menu UI and
gameplay/attract transitions, so platform runtimes can consume audio commands
from the same shell boundary that already exposes render commands.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 37.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan shell audio routing` |
| 37.2 | `P3Shell` owns a last-step audio list and forwards gameplay/attract `P3Game` events | Host tests cover gameplay jump, gameplay goal, and attract replay audio forwarding | `core: route gameplay audio through shell` |
| 37.3 | Shell menu/title/save/options/pause states emit deterministic UI SFX events | Host tests cover move, confirm, back, save/load action, pause/resume, and no event on idle | `core: emit shell ui audio events` |
| 37.4 | Shell audio stays cosmetic and deterministic | Host tests cover clear-on-next-step, repeated reads, render/state independence, debug overlay, and storage failure paths | `core: harden shell audio determinism` |
| 37.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record shell audio routing` |

Red-team notes and resolutions:

- Concern: shell audio could become a blocking platform loop. Resolution: shell
  audio is only a fixed-step command list; platform playback remains a later
  consumer and cannot affect state transitions.
- Concern: gameplay audio could be lost when the shell transitions out of
  gameplay after a goal. Resolution: shell copies the game's last-step audio
  before routing completion state.
- Concern: attract audio could mutate saves or scores. Resolution: attract
  still uses replay input and existing persistence isolation; audio forwarding
  only copies the command list.
- Concern: UI sounds could spam while buttons are held. Resolution: UI events
  are tied to `pressed` edges already used by shell navigation.
- Concern: shell audio could perturb render/state hashes. Resolution: events
  live in a separate `P3AudioList`, are not serialized, and are not included in
  state hashes or render lists.
- Concern: adding PS1 SPU playback now could overclaim timing correctness.
  Resolution: this milestone stops at the shared shell command boundary; PS1
  audio backend and SPU assets remain later milestones.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `P3Shell` now owns a last-step `P3AudioList` and exposes it through
  `p3_shell_build_audio_list`, matching the render-list copy-out boundary.
- Shell audio clears at the start of each shell step; repeated reads are stable
  and the next step clears prior events before emitting new events.
- Gameplay shell steps copy `P3Game` audio after the fixed game update and
  before goal-completion routing, preserving `goal` audio on the transition to
  high scores.
- Attract shell steps copy replay-driven gameplay audio while preserving the
  existing save/storage isolation.
- Title, main menu, save/load, high-score, options, gameplay pause, pause
  resume, pause exit, and attract exit paths emit deterministic `ui_confirm`,
  `ui_move`, or `ui_back` events from existing pressed-edge navigation paths.
- Boot, idle frames, held-button repeats, and debug-overlay toggles stay
  silent.
- Shell audio events are cosmetic: they are not serialized, do not affect
  render-list hashes, and do not affect `P3Game` state hashes.
- Storage failure paths still emit confirm audio and surface their existing
  storage status/render text without blocking shell state.
- Host tests cover gameplay jump forwarding, gameplay goal forwarding across
  completion, attract replay forwarding, UI move/confirm/back/save/options/
  pause events, clear and repeated-read semantics, held-input silence,
  render/state independence, debug-overlay silence, and storage failure audio.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 38: PS1 Resident SFX Backend

Goal: make the PS1 runtime consume the deterministic shell audio stream through
a small resident SPU sound-effects backend, proving the runtime path from core
event to SPU voice without adding CD audio streaming or DuckStation dependency.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 38.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan ps1 resident sfx backend` |
| 38.2 | Deterministic mapping from shared audio ids to resident SFX slots | Host tests cover every gameplay/UI id and unknown-id rejection | `core: map audio ids to resident sfx` |
| 38.3 | `P3Ps1Audio` initializes SPU, uploads a tiny resident ADPCM bank, and plays mapped events on round-robin voices | Docker PS1 build links audio init/upload/play symbols | `ps1: add resident sfx backend` |
| 38.4 | PS1 main loop reads shell audio after each shell step and submits it to the backend | Artifact validator checks shell audio and PS1 audio symbols | `ps1: route shell audio to spu backend` |
| 38.5 | Backend budgets and failure behavior are hardened | Host tests cover mapping stability; validator checks SPU bank budget and no streaming symbols | `ps1: harden resident sfx backend` |
| 38.6 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record ps1 resident sfx backend` |

Red-team notes and resolutions:

- Concern: generated placeholder sounds could be mistaken for final audio
  content. Resolution: this milestone explicitly uses a tiny resident synthetic
  ADPCM bank to prove runtime plumbing; final authored SFX conversion remains a
  later asset-pipeline milestone.
- Concern: SPU playback could affect gameplay determinism. Resolution: the
  backend only consumes already-emitted audio commands after `p3_shell_step`;
  playback success/failure cannot feed back into core state.
- Concern: PS1 audio DMA could trample reserved SPU RAM or future banks.
  Resolution: the backend uploads after the PSn00bSDK reserved/dummy region at
  `0x1010`, 64-byte aligns every sample, and exposes compile-time byte budgets
  checked by artifact validation.
- Concern: short samples could be silent on hardware or emulator if ADSR ramps
  too slowly. Resolution: port Johnny's proven direct register pattern:
  key-off before reuse, direct channel pitch/address/volume writes, and
  `ADSR1=0x00FF`, `ADSR2=0x0000` for instant attack.
- Concern: event bursts could exceed available SPU voices. Resolution: use a
  fixed round-robin voice pool and process the bounded `P3AudioList`; overflow
  remains reported by the core list but cannot allocate memory.
- Concern: unsupported event ids could trigger undefined audio state.
  Resolution: shared mapping returns an invalid slot for unknown ids and the
  PS1 backend ignores them.
- Concern: adding CD-loaded SFX or XA now could create seek/timing problems.
  Resolution: no CD audio loading, XA, IRQ streaming, or dynamic bank swapping
  is introduced in this slice.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Added a shared deterministic resident-SFX mapping for every current gameplay
  and UI audio id: `ui_move`, `ui_confirm`, `ui_back`, `jump`, `pickup`,
  `stomp`, `respawn`, and `goal`.
- Unknown or null audio ids resolve to `P3_AUDIO_SFX_SLOT_INVALID`, allowing
  platform backends to ignore unsupported events without mutating core state.
- Added PS1-only `P3Ps1Audio`, initialized from the runtime startup path.
- The backend calls `SpuInit`, sets master volume, disables CD mix volume, keys
  off existing voices, uploads a synthetic 512-byte resident ADPCM bank at
  `0x1010`, and records SPU addresses/pitches for every resident slot.
- The PS1 main loop now builds the shell's audio list after each shell step and
  submits it to the SPU backend before rendering.
- Playback uses an 8-voice fixed round-robin pool with key-off-before-reuse,
  direct channel pitch/address/volume register writes, and Johnny-derived
  instant-attack ADSR values (`ADSR1=0x00FF`, `ADSR2=0x0000`).
- The backend clamps pan, fails closed on partial resident-bank upload, ignores
  invalid slots, and counts dropped events without feeding any result back into
  gameplay or shell state.
- Artifact validation now requires shell-audio and PS1-audio map symbols,
  rejects placeholder streaming/CD audio backend symbols, checks the resident
  SPU start address, voice count, 64-byte sample alignment, and 96 KB
  phase-1 resident-bank budget.
- Host tests cover the shared id-to-slot mapping, reverse lookup, slot count,
  and unknown-id rejection.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 39: Persisted Sound Mute Option

Goal: make the existing saved `sound_muted` setting visible and functional in
the reusable shell, so UI/gameplay audio can be suppressed deterministically
without changing gameplay state or requiring a platform-specific mute toggle.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 39.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan persisted sound mute option` |
| 39.2 | Options state has a selected row for fidelity and sound mute, with render text for both | Host tests cover row navigation and option render output | `core: add options rows` |
| 39.3 | Sound mute toggles from options and shell audio output is suppressed while muted | Host tests cover UI, gameplay, attract, and boot-loaded mute silence | `core: wire shell sound mute` |
| 39.4 | Save/load and determinism behavior is hardened | Host tests cover save persistence, load applying mute, state/render hash independence, and unmute edge behavior | `core: harden persisted sound mute` |
| 39.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record persisted sound mute option` |

Red-team notes and resolutions:

- Concern: muting in the game core could change deterministic event generation
  or hide event bugs. Resolution: `P3Game` continues to emit audio events;
  `P3Shell` suppresses its platform-facing output list when the saved setting
  is muted.
- Concern: a muted options screen could trap the user without feedback.
  Resolution: render text always shows `SOUND ON/OFF`; unmuting may emit a UI
  confirm event after the setting flips back on.
- Concern: changing options navigation could break existing fidelity tests.
  Resolution: fidelity remains the default selected row; existing left/right/
  cross behavior still cycles fidelity unless the sound row is selected.
- Concern: loaded saves could apply fidelity but ignore mute. Resolution:
  boot-loaded save data is already stored in `shell->save`; shell audio output
  reads that setting every step.
- Concern: mute could affect render or gameplay state hashes. Resolution:
  mute only changes shell render text and shell audio output; host tests prove
  `P3Game` hashes stay independent.
- Concern: PS1 backend mute register state could diverge from host behavior.
  Resolution: this slice keeps mute at the shared shell command boundary; the
  backend simply receives no events while muted.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Added an options selected-row state with fidelity and sound rows; fidelity
  remains the default row when entering options.
- Options rendering now shows the current fidelity tier and `SOUND ON/OFF`
  while preserving the existing exact fidelity labels used by host tests.
- Up/Down move between options rows and emit deterministic UI move audio when
  unmuted.
- Cross/Right on the fidelity row still cycles fidelity forward, and Left
  cycles backward.
- Cross/Right/Left on the sound row toggles `save.settings.sound_muted`; muting
  suppresses the toggle sound, and unmuting emits `ui_confirm` after the
  setting flips back on.
- `P3Shell` suppresses platform-facing UI, gameplay, and attract audio while
  muted, but `P3Game` continues to emit its own last-step game audio events.
- Boot-loaded saves with `sound_muted=1` suppress title/menu UI audio
  immediately.
- Save/load persistence uses the existing versioned save payload; toggled mute
  survives storage save and boot load.
- Host tests cover options row rendering/navigation, toggle-on/off audio
  behavior, muted gameplay and attract silence, boot-loaded mute silence,
  save/load persistence, and gameplay/render hash independence.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 40: Generated Resident SFX Bank

Goal: move the PS1 resident sound effects out of hand-written backend code and
into the offline asset pipeline, producing a small generated ADPCM-style bank
and manifest that the PS1 SPU backend consumes without CD streaming.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 40.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan generated resident sfx bank` |
| 40.2 | Source resident-SFX spec plus `assetc resident-sfx-bank` generator emits C/header/manifest | Host asset tests cover ids, byte sizes, rates, CRCs, and budgets | `tools: generate resident sfx bank` |
| 40.3 | PS1 audio backend consumes generated resident bank instead of local sample arrays | Docker PS1 build links generated bank symbols | `ps1: use generated resident sfx bank` |
| 40.4 | Build scripts and validator enforce generated bank/golden parity, SPU budget, no streaming/CD audio tokens, and bank symbol presence | `./scripts/build-all.sh` | `scripts: validate generated sfx bank` |
| 40.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record generated resident sfx bank` |

Red-team notes and resolutions:

- Concern: generated synthetic SFX could be mistaken for final authored audio.
  Resolution: the source spec is named and documented as a phase-1 resident
  placeholder bank; the important runtime change is that content now comes from
  the asset pipeline instead of backend literals.
- Concern: an asset generator could emit a bank whose slot order diverges from
  core audio ids. Resolution: the generator owns a fixed ordered table matching
  `P3_AUDIO_SFX_SLOT_*`, validates every expected id exactly once, and tests
  compare the manifest to a committed golden.
- Concern: sample sizes could stop being SPU DMA aligned. Resolution: generated
  samples are fixed 64-byte ADPCM-style blocks and the manifest/validator both
  reject size or bank budget drift.
- Concern: moving sample structs to generated headers could create duplicate
  type ownership or PS1 include fragility. Resolution: the generated header
  owns only the resident-bank data contract; `p3_ps1_audio.h` maps runtime
  constants to generated bank constants.
- Concern: CD-loaded audio or XA could sneak in with the asset pipeline.
  Resolution: this slice still links a resident C bank, keeps upload at boot,
  and artifact validation continues to reject CD/audio streaming tokens in the
  SPU backend.
- Concern: asset generation after the PS1 build could leave stale committed
  generated files. Resolution: generated C/header files are committed, host
  asset tests regenerate into a temp directory, and validation compares runtime
  build manifests against committed goldens.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime/tooling behavior:

- Added `assets/raw/audio/resident_sfx.json` as the phase-1 source spec for
  the eight resident UI/gameplay SFX ids.
- Added `assetc resident-sfx-bank`, which validates the exact core SFX id set,
  emits fixed 64-byte ADPCM-style sample blocks, writes generated C/header
  files, and records slot/sample CRCs in a manifest.
- Generated `src/ps1/generated/p3_ps1_audio_bank.c/.h` now own the resident
  bank data and expose `p3_ps1_audio_resident_bank`.
- The PS1 audio backend no longer owns hand-written sample arrays; it uploads
  the generated bank and verifies each generated slot id against
  `p3_audio_sfx_id_for_slot` before marking the bank uploaded.
- `scripts/build-assets.sh` regenerates the resident SFX bank manifest alongside
  the P2D bundles.
- Host asset tests compare the generated resident SFX manifest to
  `tests/goldens/ps1_resident_sfx_manifest.json` and assert id order, byte
  sizes, sample rates, and budget fields.
- Artifact validation now requires the generated bank files and map symbols,
  compares generated/golden manifest parity, checks the 512-byte SPU budget,
  and rejects old in-backend placeholder sample tokens.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 41: Run Completion Screen

Goal: replace the immediate gameplay-completion jump to High Scores with a
deterministic shell completion screen that confirms the recorded score and gives
the player explicit retry, high-score, and title routes without writing to
memory card during gameplay.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 41.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan run completion screen` |
| 41.2 | `P3Shell` has a run-complete state that records score once and renders run summary/actions | Host tests cover routing from goal, score insertion, render text, and no duplicate insert | `core: add run completion screen` |
| 41.3 | Completion input actions route to High Scores, retry gameplay, or Title with deterministic UI audio | Host tests cover Cross/Start/Circle, muted silence, storage isolation, and reset behavior | `core: wire completion actions` |
| 41.4 | State names, render/audio determinism, and validation are hardened | Host tests cover state names, render hash stability, audio clear/read behavior, and PS1 map symbols | `core: harden completion screen` |
| 41.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record run completion screen` |

Red-team notes and resolutions:

- Concern: this could overclaim the full victory/menu flow. Resolution: this
  slice adds a simple run-complete screen and action routing only; initials
  entry, next-level routing, explicit save prompts, medals, and celebration
  animation remain separate milestones.
- Concern: adding an intermediate screen could insert duplicate scores on held
  inputs or repeated shell steps. Resolution: score insertion happens exactly
  when gameplay first detects `goal_reached`, before entering the completion
  state; completion-state steps never insert scores.
- Concern: retry could reuse completed game state or collected entity bits.
  Resolution: retry calls the same fresh game initialization and installed-level
  reapply path as Start Game.
- Concern: title exit could accidentally save during gameplay completion.
  Resolution: completion actions mutate only in-memory shell state; memory-card
  writes remain user-triggered through Save/Load.
- Concern: attract mode could start from a completion summary and mutate the
  just-finished save table. Resolution: completion is not an idle-to-attract
  state in this slice.
- Concern: goal audio could be lost when the shell changes states. Resolution:
  gameplay audio is copied before completion handling, preserving the existing
  `goal` event behavior.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Added `P3_SHELL_RUN_COMPLETE` and `run_complete` state naming.
- Gameplay completion now copies the gameplay audio list, inserts the `RUN`
  score once, records the completed score/frame in shell state, and enters the
  run-complete screen instead of jumping directly to High Scores.
- The completion screen renders `RUN COMPLETE`, score, completion frame, and
  explicit Cross/Start/Circle actions inside the existing shell render list.
- Cross routes from completion to High Scores with UI confirm audio.
- Start retries the installed level through the same fresh gameplay init path
  used by Start Game, clearing completed gameplay state and collected run data.
- Circle returns to Title with UI back audio and resets menu selection.
- Completion actions do not call storage; memory-card writes remain limited to
  the Save/Load menu.
- Muted saves suppress completion action audio through the existing shell mute
  boundary.
- Completion does not idle into attract mode.
- Host tests cover one-shot score insertion, score clamping, render text,
  Cross/Start/Circle routing, muted silence, storage isolation, retry reset,
  render hash stability, audio read/clear behavior, and goal-audio preservation.
- Artifact validation now checks that the completion state and render text are
  present in the shared shell sources.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 42: Completion Save Prompt

Goal: add an explicit user-triggered save action to the run-complete screen, so
players can persist the newly recorded high score without autosaving during
gameplay or hiding memory-card failures.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 42.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan completion save prompt` |
| 42.2 | Completion screen renders a Square Save action and save status only after an attempt | Host tests cover render text before/after save attempts | `core: render completion save prompt` |
| 42.3 | Square on completion performs a storage save, stays on completion, and reports status | Host tests cover OK, failed/no-storage, no autosave, and persisted score bytes | `core: wire completion save action` |
| 42.4 | Save prompt determinism and validation are hardened | Host tests cover muted silence, repeated reads, retry/title/scores preserving status semantics, and validator source guards | `core: harden completion save prompt` |
| 42.5 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record completion save prompt` |

Red-team notes and resolutions:

- Concern: a completion save prompt could become autosave by accident.
  Resolution: completion still inserts scores only in memory; storage writes
  happen only on a Square pressed edge in `P3_SHELL_RUN_COMPLETE`.
- Concern: saving during gameplay could stall controller polling on PS1.
  Resolution: the save action is available only after gameplay has left the
  active `P3_SHELL_GAMEPLAY` state.
- Concern: status text could confuse users before any save was attempted.
  Resolution: the completion screen renders the Square Save action always, but
  renders `SAVE <status>` only after a save attempt in that completion state.
- Concern: failed saves could route away and hide the failure.
  Resolution: Square stays on completion and renders the storage status; the
  player can retry, view scores, retry the run, or return to title.
- Concern: retry/new completion could show stale save status. Resolution:
  starting a new gameplay session and completing a new run clear the
  completion-save attempted flag.
- Concern: muted saves could diverge from other shell actions. Resolution: the
  save action uses existing shell UI confirm audio and therefore respects the
  persisted mute boundary.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- The run-complete screen renders `SQUARE SAVE` inside the 320x240-safe shell
  layout.
- Save status text stays hidden until the player attempts a completion-screen
  save.
- Pressing Square on the completion screen writes the current save payload
  through the configured `P3Storage`, stays on the completion screen, and
  reports `SAVE ok` or `SAVE failed`.
- Completion still does not autosave; storage writes are limited to existing
  menu save/load behavior plus the explicit completion Square action.
- New gameplay sessions and newly completed runs clear the completion save
  prompt state so stale failure/success text does not leak between attempts.
- Completion save audio uses the existing shell confirm path and respects mute.
- Host tests cover initial prompt rendering, OK saves, no-storage/fail paths,
  persisted high-score bytes, muted behavior, prompt reset across retry/new
  completion, no autosave, and deterministic render state.
- Artifact validation now checks for the completion save action, save-attempt
  flag, and explicit storage save call in shared shell sources.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 43: Boot Load Status Banner

Goal: make the automatic boot memory-card load visible on the title screen
without leaving stale card status text after the player moves through menus,
attract mode, or later save actions.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 43.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan boot load status banner` |
| 43.2 | Title screen renders a one-shot boot load status after `P3_SHELL_BOOT` | Host tests cover OK, no-save, and corrupt boot statuses | `core: render boot load status` |
| 43.3 | Menu, attract, and return-to-title paths clear stale boot status | Host tests cover clear-on-input and attract exit behavior | `core: harden boot status lifetime` |
| 43.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record boot load status banner` |

Red-team notes and resolutions:

- Concern: the title could imply a new card read happens every frame.
  Resolution: the banner is set only by the boot load step and rendered as
  `BOOT LOAD <status>`.
- Concern: later manual save/load failures could be mistaken for boot status.
  Resolution: menu save/load status remains in the save/load screen; returning
  to title through normal navigation clears the boot banner.
- Concern: no-card or no-save conditions could look fatal.
  Resolution: boot still falls back to default save data and title; the banner
  is informational only.
- Concern: the banner could leak into attract mode screenshots.
  Resolution: attract mode uses the gameplay render path and exits through
  `go_title`, which clears the boot banner.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Boot load now sets a one-shot title banner rendered as
  `BOOT LOAD <status>`.
- Successful, no-save, corrupt, failed, no-card, and full-card statuses reuse
  the existing compact storage status labels.
- The banner is informational only; boot still applies loaded saves on `ok` and
  falls back to defaults on no-save/corrupt/failure paths.
- Any title input clears the banner before the main menu opens or debug overlay
  toggles.
- Entering attract mode clears the banner, and returning to title through
  attract, pause, completion, or menu back paths does not resurrect stale boot
  status.
- Host tests cover OK/no-save/corrupt rendering, default preservation,
  clear-on-title-input, main-menu navigation, title return, and attract
  entry/exit behavior.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 44: Completion Rank Feedback

Goal: show where a completed run landed in the high-score table without
changing the save format, adding name entry, or autosaving.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 44.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan completion rank feedback` |
| 44.2 | Score table exposes an insert helper that returns the inserted rank | Host tests cover rank, stable ties, full-table rejection, and legacy API behavior | `core: return inserted score rank` |
| 44.3 | Completion screen stores and renders the inserted rank or unranked status | Host tests cover ranked/unranked completion render and existing save prompt layout | `core: render completion rank feedback` |
| 44.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record completion rank feedback` |

Red-team notes and resolutions:

- Concern: rank feedback could require a save schema change.
  Resolution: rank is runtime-only shell state derived from the existing
  in-memory score insert.
- Concern: changing `p3_scores_insert` could break existing call sites.
  Resolution: add a rank-returning helper and keep `p3_scores_insert` as the
  compatibility wrapper.
- Concern: stable tie semantics could move.
  Resolution: tests assert ties still insert after existing equal scores.
- Concern: a full table could falsely claim a rank.
  Resolution: rejected inserts render an explicit unranked status and do not
  change the persisted table.
- Concern: the completion screen could crowd the 320x240 layout.
  Resolution: move action rows down by one text row and keep all text within
  the existing safe vertical range.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Added `p3_scores_insert_rank`, which preserves stable score insertion while
  returning a 1-based rank on success and zero on rejection.
- Existing `p3_scores_insert` remains as a compatibility wrapper.
- Run completion stores runtime-only `completed_ranked` and `completed_rank`
  shell state derived from the inserted `RUN` score.
- The run-complete screen renders `RANK NN` for inserted scores and `RANK --`
  for runs that do not enter a full high-score table.
- Completion save/load serialization is unchanged; rank feedback is derived
  from the in-memory table and is not stored in the save payload.
- The completion save prompt layout moved down one row and remains inside the
  320x240-safe shell text area.
- Host tests cover rank-returning insert behavior, stable ties, full-table
  rejection, compatibility insert behavior, ranked completion rendering,
  unranked completion rendering, and save prompt coexistence.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 45: Pause Restart Actions

Goal: make pause behave like a real runtime menu slice by rendering explicit
actions and adding a restart-current-run command, while keeping memory-card IO
out of paused gameplay.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 45.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan pause restart actions` |
| 45.2 | Pause render shows Start Resume, Cross Restart, and Circle Title | Host tests cover render text inside the pause overlay | `core: render pause action text` |
| 45.3 | Cross from pause restarts the installed level through the same gameplay init path | Host tests cover reset state, audio, storage isolation, and level retention | `core: wire pause restart action` |
| 45.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record pause restart actions` |

Red-team notes and resolutions:

- Concern: restart could duplicate or fork gameplay initialization.
  Resolution: pause restart uses the same `start_gameplay` helper as menu start
  and completion retry.
- Concern: pause could become a hidden memory-card save path.
  Resolution: this slice adds no storage calls; pause remains resume, restart,
  or title only.
- Concern: restart could lose the currently installed CD-loaded level pointer.
  Resolution: `start_gameplay` reapplies `shell->level` after reinitializing the
  game.
- Concern: restart could leave stale completion/rank/save-prompt state.
  Resolution: `start_gameplay` already clears completion save and rank runtime
  state.
- Concern: pause text could crowd gameplay or leave the 320x240 safe area.
  Resolution: rows are rendered inside the existing pause overlay area.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Pause now renders `PAUSED`, `START RESUME`, `CROSS RESTART`, and
  `CIRCLE TITLE` inside an enlarged pause overlay.
- Start from pause still resumes gameplay with confirm audio.
- Cross from pause restarts the current run through `start_gameplay`, preserving
  the installed level pointer and reapplying save settings.
- Pause restart resets gameplay frame, score, goal state, spawn position, and
  transient completion rank/save-prompt state.
- Circle from pause still returns to title with back audio.
- Pause restart does not call storage; memory-card writes remain limited to the
  save/load menu and explicit completion save action.
- Host tests cover pause render text, resume audio, restart reset behavior,
  level retention, storage isolation, completion-state cleanup, and title exit.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 46: Pause Options Return Path

Goal: let the player open Options from Pause and return to Pause, without
resuming, restarting, saving, or advancing gameplay while the options screen is
open.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 46.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan pause options return path` |
| 46.2 | Pause render shows Triangle Options inside the safe overlay | Host tests cover pause action text and command count | `core: render pause options action` |
| 46.3 | Options records its caller and Circle returns to Pause or Main Menu appropriately | Host tests cover pause->options->pause, main->options->main, audio, no storage, and frozen gameplay | `core: route options back to caller` |
| 46.4 | Artifact validation and full evidence recorded | `./scripts/build-all.sh` | `docs: record pause options return path` |

Red-team notes and resolutions:

- Concern: Options currently always returns to Main Menu.
  Resolution: `P3Shell` records the options caller and routes Circle back to
  Pause when Options was opened from Pause.
- Concern: options from pause could accidentally resume or advance gameplay.
  Resolution: `P3_SHELL_OPTIONS` still does not step `P3Game`; tests assert the
  frame and player state remain frozen while changing options.
- Concern: pause options could create another memory-card write path.
  Resolution: this slice adds no storage calls; settings remain in memory until
  the explicit save paths are used.
- Concern: adding Triangle Options could crowd the pause overlay.
  Resolution: grow the existing overlay vertically and keep the bottom text row
  inside the 320x240-safe area.
- Concern: main-menu Options behavior could regress.
  Resolution: tests keep Main Menu -> Options -> Circle returning to Main Menu.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Pause now renders `TRIANGLE OPTIONS` inside the enlarged pause overlay.
- `P3Shell` records `options_return_state` when entering Options.
- Main Menu -> Options -> Circle still returns to Main Menu.
- Pause -> Options -> Circle returns to Pause, with UI back audio.
- Triangle from Pause enters Options with UI confirm audio.
- Options opened from Pause do not step gameplay; tests assert frame, score,
  player position, and installed level state remain frozen while options are
  changed.
- Pause Options adds no memory-card calls; storage writes remain limited to the
  explicit save/load and completion save paths.
- Artifact validation now guards the pause options render text, caller-return
  state, and pause-entry route in shared shell sources.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 47: Options Difficulty Row

Goal: expose the existing saved difficulty setting in Options as a deterministic
runtime preference, without changing gameplay balance or save format.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 47.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan options difficulty row` |
| 47.2 | Options menu renders and navigates a Difficulty row | Host tests cover row order, labels, and safe render text | `core: render options difficulty row` |
| 47.3 | Left/Right/Cross cycle difficulty and persist through existing save/load | Host tests cover clamp/wrap, save/load persistence, and no gameplay-balance mutation | `core: wire options difficulty setting` |
| 47.4 | Artifact validation and full evidence recorded | `./scripts/build-all.sh` | `docs: record options difficulty row` |

Red-team notes and resolutions:

- Concern: difficulty is already serialized, so changing its meaning could break
  old saves. Resolution: keep the save schema unchanged and clamp invalid
  runtime values at the options UI boundary.
- Concern: a difficulty row could silently rebalance gameplay before design is
  ready. Resolution: this slice only edits `save.settings.difficulty`; gameplay
  physics, scoring, hazards, and hashes do not consume it yet.
- Concern: options row navigation could regress fidelity or sound controls.
  Resolution: tests cover all three rows and existing controls.
- Concern: labels could overflow the 320x240-safe text area.
  Resolution: use short fixed labels: `DIFF EASY`, `DIFF NORMAL`, and
  `DIFF HARD`.
- Concern: pause-opened Options could start saving settings from gameplay.
  Resolution: difficulty changes remain in memory until existing explicit save
  paths run.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Options now has a third row, `P3_OPTIONS_MENU_DIFFICULTY`, after Fidelity and
  Sound.
- Difficulty renders as `DIFF EASY`, `DIFF NORMAL`, or `DIFF HARD`; invalid
  runtime values render as Normal.
- Cross/Right on the Difficulty row cycles Easy -> Normal -> Hard -> Easy.
- Left on the Difficulty row cycles backward and wraps Easy -> Hard.
- Difficulty is stored in the existing `save.settings.difficulty` byte and
  persists through the existing save/load flow without changing the save format.
- Difficulty remains a runtime preference only in this slice; gameplay state
  hashes stay identical for Easy and Hard with the same input.
- Artifact validation now guards the difficulty enum, render label, and cycling
  helper in shared shell sources.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 48: Submenu Idle Attract Coverage

Goal: make every title/menu subscreen that is part of the idle shell actually
enter attract mode after 30 seconds, while preserving paused gameplay when
Options was opened from Pause.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 48.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan submenu idle attract coverage` |
| 48.2 | Save/Load and main-menu Options run the shared idle timer | Host tests cover 30-second idle to attract from both states | `core: route submenu idle timer` |
| 48.3 | Pause-opened Options is excluded from idle-to-attract | Host tests cover frozen gameplay and no attract transition from pause options | `core: keep pause options out of attract` |
| 48.4 | Artifact validation and full evidence recorded | `./scripts/build-all.sh` | `docs: record submenu idle attract coverage` |

Red-team notes and resolutions:

- Concern: `state_can_idle_to_attract` names Save/Load and Options, but those
  switch cases return before the shared idle timer runs. Resolution: route
  unhandled idle frames in both states through `step_idle_timer`.
- Concern: Options opened from Pause must not abandon paused gameplay and start
  attract. Resolution: make idle eligibility depend on the shell context, not
  just the enum state, and exclude `options_return_state == P3_SHELL_PAUSE`.
- Concern: storage save/load actions could run and then immediately enter
  attract on the same frame. Resolution: any pressed input still resets idle
  before the threshold can advance.
- Concern: failed or missing memory-card status could be hidden by attract.
  Resolution: the status remains visible while the player is active; only 30
  seconds of no input enters attract, matching title/menu policy.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Save/Load now runs the shared shell idle timer on frames with no handled
  input, so it enters attract after the same 30-second timeout as Title and
  Main Menu.
- Options opened from Main Menu now runs the shared shell idle timer and enters
  attract after 30 seconds of no input.
- Options opened from Pause is explicitly excluded from idle-to-attract by the
  shell-aware idle eligibility helper.
- Pressed Save/Load or Options inputs still reset idle; a save/load action at
  the threshold does not immediately enter attract on the same frame.
- Pause-origin Options keeps gameplay frozen at the idle threshold: no attract
  transition, no attract frame advance, and no gameplay frame advance.
- Artifact validation now guards the shell-aware idle helper, the pause-options
  exclusion, and the submenu idle unit test.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 49: Gameplay Jump Control Option

Goal: expose a real controls option by letting gameplay jump use either Cross
or Square, persisted through the existing save payload without changing the save
version or menu confirm/cancel bindings.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 49.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan gameplay jump control option` |
| 49.2 | Save settings use one reserved payload byte for control scheme | Host save tests prove roundtrip and old reserved-zero saves remain standard | `core: persist control scheme setting` |
| 49.3 | Options renders and cycles a jump-button row | Host shell tests cover row order, labels, wrap, and save/load persistence | `core: add options control row` |
| 49.4 | Gameplay maps Square to jump when the option is selected | Host gameplay/shell tests cover Cross-vs-Square behavior and audio | `core: map gameplay jump control option` |
| 49.5 | Artifact validation and full evidence recorded | `./scripts/build-all.sh` | `docs: record gameplay jump control option` |

Red-team notes and resolutions:

- Concern: adding a setting could force a save-format bump.
  Resolution: use the first existing reserved byte in the version-1 fixed
  payload, keeping payload length and version stable; old saves decode as
  standard Cross jump because the reserved byte is zero.
- Concern: a controls option could accidentally remap menu confirm/cancel.
  Resolution: apply the mapping only to gameplay input before `p3_game_step`;
  shell menus continue to consume raw Cross/Circle.
- Concern: attract replay could become dependent on a player's saved controls.
  Resolution: keep attract replay as committed game-action input and do not map
  it through the physical control option.
- Concern: Square jump could also trigger future Square gameplay actions.
  Resolution: scope this slice to the existing gameplay action surface, where
  Square has no core action yet; later action mapping should become semantic
  rather than raw-button based.
- Concern: labels could overflow the 320x240-safe text area.
  Resolution: use short fixed labels: `JUMP CROSS` and `JUMP SQUARE`.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Save settings now include `control_scheme`, encoded in the first reserved
  byte of the existing version-1 fixed payload.
- The save payload length and save version are unchanged; reserved-zero saves
  decode as standard Cross jump.
- Options now has a `P3_OPTIONS_MENU_CONTROLS` row between Sound and
  Difficulty.
- The Controls row renders `JUMP CROSS` or `JUMP SQUARE` and cycles with
  Cross, Left, or Right.
- The control scheme persists through the existing save/load flow and renders
  correctly after boot loading.
- During gameplay only, `P3_CONTROL_SCHEME_SQUARE_JUMP` maps physical Square to
  the core Cross jump action and ignores physical Cross for jumping.
- Menu confirm/cancel bindings stay raw; Cross still opens menus even when the
  gameplay jump scheme is Square.
- Attract replay remains committed game-action input and is not remapped by the
  player's saved physical control scheme.
- Artifact validation now guards the save enum, encoded field, Options controls
  row, render label, gameplay input transform, and mapping unit test.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 50: Reduced Camera Motion Option

Goal: expose a real accessibility setting by letting players disable loaded-
level camera follow motion, persisted through the existing save payload without
changing the save version or gameplay physics.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 50.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan reduced camera motion option` |
| 50.2 | Save settings use another reserved payload byte for reduced camera motion | Host save tests prove default/off, roundtrip/on, and fixed payload compatibility | `core: persist reduced camera motion setting` |
| 50.3 | Options renders and cycles a camera accessibility row | Host shell tests cover row order, labels, wrap, and save/load persistence | `core: add options camera motion row` |
| 50.4 | Gameplay applies camera lock without changing player physics | Host game/shell tests cover loaded-level camera difference, state/render hashes, and no-level fallback preservation | `core: apply reduced camera motion` |
| 50.5 | Artifact validation and full evidence recorded | `./scripts/build-all.sh` | `docs: record reduced camera motion option` |

Red-team notes and resolutions:

- Concern: adding an accessibility setting could force a save-format bump.
  Resolution: use the next existing reserved byte in the version-1 fixed
  payload, keeping payload length and version stable; old saves decode as
  camera follow enabled.
- Concern: camera locking could accidentally change collision or scoring.
  Resolution: route it through `P3Game` camera update only; player position,
  velocity, pickups, hazards, score, and completion logic do not consume camera
  coordinates.
- Concern: no-level fallback behavior is intentionally frozen until the static
  scene is retired. Resolution: no-level fallback already has camera zero, and
  tests continue to assert its replay behavior.
- Concern: attract visuals should respect accessibility settings but not mutate
  persistent data. Resolution: attract already applies save settings to its
  local demo game and remains storage-free.
- Concern: labels could overflow the 320x240-safe text area.
  Resolution: use short fixed labels: `CAM FOLLOW` and `CAM LOCK`.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Save settings now include `reduced_camera_motion`, encoded in the second
  reserved byte of the existing version-1 fixed payload.
- The save payload length and save version are unchanged; reserved-zero saves
  decode as normal camera follow.
- Options now has a `P3_OPTIONS_MENU_CAMERA` row between Controls and
  Difficulty.
- The Camera row renders `CAM FOLLOW` or `CAM LOCK` and cycles with Cross,
  Left, or Right.
- The camera setting persists through the existing save/load flow and renders
  correctly after boot loading.
- `P3Game` now owns `reduced_camera_motion`; when enabled, loaded-level camera
  updates clamp to `(0, 0)` while player physics, score, hazards, pickups, and
  completion logic stay unchanged.
- Toggling the camera row from Options immediately applies to the current shell
  game, including pause-opened Options.
- No-level fallback camera behavior remains zero and unchanged.
- Attract replay applies saved visual accessibility settings through the
  existing `apply_save_settings` path and remains storage-free.
- Artifact validation now guards the save field, Options camera row, render
  label, game camera API/map symbol, and shell/game behavior tests.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 51: Save Load Retry Row

Goal: make the Save/Load screen match the shell design by exposing an explicit
Retry command that repeats the last memory-card action while keeping Continue as
the non-blocking escape path.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 51.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan save load retry row` |
| 51.2 | Save/Load renders and navigates Save, Load, Retry, Continue | Host shell tests cover row order, wrap, render text, and 320x240-safe layout | `core: render save load retry row` |
| 51.3 | Retry repeats the last Save or Load action, defaulting to Load | Host shell/storage tests cover failed load retry success, failed save retry, default retry, status updates, audio, and no accidental exit | `core: wire save load retry action` |
| 51.4 | Artifact validation and full evidence recorded | `./scripts/build-all.sh` | `docs: record save load retry row` |

Red-team notes and resolutions:

- Concern: Retry could hide which operation it will repeat.
  Resolution: track the last card action in `P3Shell`; default it to Load when
  entering Save/Load from the menu, update it on explicit Save/Load actions, and
  keep Retry deterministic.
- Concern: Retry could become a loop that traps the player on no-card/full/
  corrupt states. Resolution: Continue and Circle remain available and tests
  assert Retry does not exit or block.
- Concern: Retry could accidentally write when the last action was Load.
  Resolution: tests cover separate failed-load and failed-save retry paths and
  storage call counts.
- Concern: adding a fourth row could crowd the 320x240 menu.
  Resolution: keep rows at 88/104/120/136 and move status down to 168, still
  inside the safe area.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Save/Load now renders four action rows: `SAVE`, `LOAD`, `RETRY`, and
  `CONTINUE`.
- The status text moved down to y=168, keeping all Save/Load rows and status
  inside the 320x240-safe shell text area.
- Save/Load navigation wraps across all four rows with the existing Up/Down
  logic.
- `P3Shell` tracks `save_retry_menu_item`, defaulting to Load when entering
  Save/Load from Title/Main Menu paths.
- Explicit Save sets the retry action to Save; explicit Load sets the retry
  action to Load.
- Retry repeats the tracked Save or Load action, updates storage status, emits
  the normal confirm SFX, and stays on the Save/Load screen.
- Default Retry on a fresh Save/Load screen attempts Load and reports `no_save`
  without trapping the player.
- Continue and Circle remain non-blocking exits to Main Menu.
- Artifact validation now guards the Retry enum, render text, retry target
  state, action helper, and retry behavior tests.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 52: Pause Explicit Save Action

Goal: make Pause honor the shell design's `save if the game allows it` path by
adding an explicit memory-card save command that stays in the paused runtime
surface.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 52.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan pause explicit save action` |
| 52.2 | Pause overlay renders a Save command and status line | Host render tests cover prompt/status text inside 320x240 | `core: render pause save action` |
| 52.3 | Square from Pause saves the existing save data without resuming gameplay | Host storage/audio/frozen-game tests cover ok, failed, muted, and no hidden writes | `core: wire pause save action` |
| 52.4 | Artifact validation and evidence recorded | `./scripts/build-all.sh` | `docs: record pause explicit save action` |

Red-team notes and resolutions:

- Concern: pause save could become a hidden autosave path. Resolution: this
  slice only saves when Square is pressed from Pause; entering Pause, opening
  Options, resume, restart, and title exit remain storage-free.
- Concern: `save if the game allows it` could overclaim full gameplay-state
  serialization. Resolution: this persists the existing `P3SaveData`
  settings/scores blob only; runtime position, collected items, timers, and
  checkpoint state are not serialized by this slice.
- Concern: a failed memory-card write could resume or step gameplay.
  Resolution: Pause stays active after save attempts, and tests assert frame,
  score, and player position remain unchanged.
- Concern: old boot/completion save statuses could leak into Pause.
  Resolution: Pause owns a separate `pause_save_attempted` visibility flag and
  clears it on new gameplay/pause entry.
- Concern: the added rows could crowd the 320x240 pause overlay.
  Resolution: enlarge the existing pause overlay and keep all action/status
  rows within the safe area.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Pause now renders `SQUARE SAVE` alongside Resume, Restart, Options, and
  Title inside the 320x240-safe overlay.
- The pause overlay grew upward to keep the new Save command and optional
  status row within the safe area.
- `P3Shell` tracks `pause_save_attempted` separately from completion save
  prompts, so boot/completion storage statuses do not appear in Pause until
  the player explicitly tries to save from Pause.
- Entering Pause from gameplay clears the pause save prompt; returning to
  gameplay and pausing again does not resurrect stale save status text.
- Pressing Square from Pause saves the existing `P3SaveData` settings/scores
  blob, updates `storage_status`, emits normal confirm SFX when sound is
  enabled, and remains on Pause.
- Pause save success and failure render `SAVE ok` or `SAVE failed` without
  resuming, restarting, or stepping gameplay.
- Host tests cover prompt rendering, persisted save content, failure/no-storage
  paths, muted audio, frozen gameplay state, and stale prompt clearing.
- Artifact validation now guards the pause save flag and pause save behavior
  tests.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 53: High-Score Initials Entry

Goal: let a completed, ranked run capture three player initials before the
score is inserted into the saved high-score table.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 53.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan high score initials entry` |
| 53.2 | New shell name-entry state renders score, rank, initials, cursor, and actions | Host render/state tests cover qualified and unqualified completion paths | `core: render high score initials entry` |
| 53.3 | Name-entry controls edit three uppercase initials and confirm/skip insertion | Host tests cover Up/Down/Left/Right, Cross/Start confirm, Circle fallback, audio, and saved score names | `core: wire high score initials entry` |
| 53.4 | Artifact validation and evidence recorded | `./scripts/build-all.sh` | `docs: record high score initials entry` |

Red-team notes and resolutions:

- Concern: inserting `RUN` before name entry would duplicate or reorder scores.
  Resolution: completion computes rank with a temporary table; the real score
  table is modified only when initials are confirmed or skipped.
- Concern: a full table/unranked score could trap the player in initials entry.
  Resolution: only rankable runs enter the name-entry state; unranked runs go
  straight to Run Complete with `RANK --`.
- Concern: Circle could accidentally destroy a qualifying score. Resolution:
  Circle skips custom entry but inserts the default `RUN` initials, matching
  the old behavior.
- Concern: name-entry could save automatically. Resolution: no storage calls
  happen in the initials state; the existing explicit Square Save remains on
  Run Complete and Save/Load/Pause.
- Concern: input labels and cursor text could crowd the 320x240 shell.
  Resolution: use fixed three-letter initials, compact action rows, and keep
  all text inside the safe area.
- Concern: attract mode could submit scores or request initials. Resolution:
  attract continues stepping only the demo game and never calls the shell
  completion path.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- A new `P3_SHELL_NAME_ENTRY` state renders `ENTER INITIALS`, score, rank,
  three editable initials, cursor, `CROSS OK`, and `CIRCLE RUN` inside the
  320x240-safe shell area.
- Completed ranked runs preview insertion with a temporary score table, leaving
  the real high-score table unchanged while initials are edited.
- Unranked completed runs still go directly to Run Complete with `RANK --`.
- Default initials are `RUN`, preserving the previous score name when the
  player immediately confirms or skips.
- Up/Down cycle the selected uppercase letter, Left/Right wrap the cursor
  across the three slots, Cross/Start confirm custom initials, and Circle
  inserts the default `RUN` initials.
- Name entry emits deterministic UI move/confirm/back SFX and respects the
  existing mute setting.
- Name entry performs no memory-card IO; explicit saves remain limited to
  Run Complete, Save/Load, and Pause.
- Attract mode still cannot submit scores or enter initials.
- Artifact validation now guards the name-entry enum, render text, rank preview
  helper, finish helper, and name-entry behavior tests.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 54: Difficulty Runtime Tuning

Goal: make the existing Easy/Normal/Hard setting affect deterministic runtime
state while preserving the restored jump feel and explicit-save behavior.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 54.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan difficulty runtime tuning` |
| 54.2 | `P3Game` owns a clamped difficulty value and includes it in state hashing | Host tests cover default/clamp/hash behavior | `core: add gameplay difficulty state` |
| 54.3 | Shell applies saved difficulty on boot/start/options/load/attract and difficulty affects respawn score penalty | Host tests cover Options applying immediately, save/load persistence, easy/normal/hard respawn penalty, and unchanged jump velocity | `core: apply difficulty runtime tuning` |
| 54.4 | Artifact validation and evidence recorded | `./scripts/build-all.sh` | `docs: record difficulty runtime tuning` |

Red-team notes and resolutions:

- Concern: difficulty could re-nerf the jump after the earlier jump-height
  issue. Resolution: this slice does not modify jump velocity, gravity,
  trampoline velocity, or glide constants; tests assert jump velocity is
  unchanged across difficulty values.
- Concern: score multipliers could make high scores ambiguous before separate
  per-difficulty tables exist. Resolution: this slice does not multiply pickup
  or completion scores; only respawn penalty tuning changes by difficulty.
- Concern: toggling Options from Pause could step or restart gameplay.
  Resolution: the setting is applied to the frozen `P3Game` state without
  advancing frames; existing pause-options tests remain in force.
- Concern: saved invalid difficulty bytes from old/dev saves could leak into
  runtime behavior. Resolution: `P3Game` clamps difficulty to Easy/Normal/Hard
  and shell rendering already normalizes invalid labels to Normal.
- Concern: difficulty changes could autosave settings. Resolution: Options
  changes remain in memory until the existing explicit Save paths are used.
- Concern: attract replay could diverge from player settings. Resolution:
  attract already applies saved settings to its local demo game, and now that
  includes difficulty.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `P3Game` now owns a clamped Easy/Normal/Hard difficulty byte and exposes
  `p3_game_set_difficulty`.
- Difficulty participates in `p3_game_state_hash`; fidelity remains render-only.
- Shell `apply_save_settings` now applies saved difficulty on boot, start,
  load, retry/load, attract reset, and gameplay restarts.
- Cycling the Difficulty row in Options immediately updates both
  `save.settings.difficulty` and the current shell game difficulty, including
  pause-opened Options without stepping gameplay.
- Loaded-level respawns now apply score-only penalties by difficulty: Easy
  keeps score unchanged, Normal subtracts 100, Hard subtracts 250, and penalties
  saturate at zero.
- Pickup, stomp, completion scoring, jump velocity, gravity, trampoline bounce,
  and glide constants are unchanged.
- Invalid saved/runtime difficulty bytes clamp to Normal for gameplay.
- Host tests cover difficulty hash state, clamp behavior, immediate shell
  application, save/load persistence, respawn penalties, saturation, and
  unchanged jump velocity.
- Artifact validation now guards the difficulty game API, respawn penalty
  helper, shell hash test, respawn penalty test, and jump-velocity test.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 55: Saved Level Progress Metadata

Goal: persist minimal campaign progress data so future level-select/campaign
work has a stable memory-card contract before multiple levels exist.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 55.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan saved level progress metadata` |
| 55.2 | Save schema encodes/decodes progress metadata with old-save compatibility | Host save tests cover new roundtrip, old fixed payload decode, corrupt lengths, and 256-byte budget | `core: persist save progress metadata` |
| 55.3 | Shell updates last-level/completed progress on start/completion without adding autosave | Host shell/storage tests cover start progress, completion bitmask, explicit save/load persistence, and no attract mutation | `core: update shell progress metadata` |
| 55.4 | Artifact validation and evidence recorded | `./scripts/build-all.sh` | `docs: record saved level progress metadata` |

Red-team notes and resolutions:

- Concern: extending the save payload could invalidate existing memory-card
  saves. Resolution: the decoder accepts both the old 8-byte fixed payload and
  the new extended fixed payload under the same save version, defaulting old
  progress fields to zero.
- Concern: progress metadata could overclaim full campaign support. Resolution:
  this slice stores only `last_level_slot`, `highest_unlocked_level`, and
  `completed_level_mask`; no level-select UI or multi-level routing is added.
- Concern: completion progress could autosave. Resolution: shell progress
  mutates in memory only; explicit save actions remain required for memory-card
  persistence.
- Concern: attract mode could mark progress. Resolution: attract continues to
  step only the demo game and does not call shell completion/progress helpers.
- Concern: save size could creep toward the one-block budget. Resolution: tests
  assert the full score table still encodes within `P3_SAVE_MAX_BYTES`.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `P3SaveData` now includes `P3Progress` with `last_level_slot`,
  `highest_unlocked_level`, and `completed_level_mask`.
- New saves encode a 16-byte fixed payload; the decoder still accepts legacy
  8-byte fixed payloads under save version 1 and defaults progress to zero.
- Full score-table saves remain under `P3_SAVE_MAX_BYTES`.
- Starting gameplay records the current primary level slot as
  `last_level_slot`.
- Completing gameplay marks the primary level bit in `completed_level_mask`
  before name entry/run-complete actions, without performing memory-card IO.
- Explicit Run Complete save/load paths persist and restore the progress
  metadata through the existing storage backend.
- Attract mode still cannot mutate saved progress, scores, or storage.
- Artifact validation now guards the progress struct, legacy fixed-payload
  decoder support, progress fields, save compatibility tests, and shell
  progress persistence tests.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 56: Committed Host Replay Harness

Goal: replace the placeholder `tests/replays` directory with a real committed
replay script, replay golden hashes, and a host replay executable that runs as
part of the headless gate.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 56.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan committed host replay harness` |
| 56.2 | `tests/replays/no_level_jump.replay` captures the existing no-level controller arc as data | Replay script is committed, sequential, and documents the pad-mask format | `tests: add no level jump replay script` |
| 56.3 | `p3_replay_tests` parses replay/golden files and checks final plus aggregate state/render hashes | CTest runs replay harness from committed data/goldens | `tests: add host replay harness` |
| 56.4 | Artifact validation and evidence recorded | `./scripts/build-all.sh` | `docs: record committed host replay harness` |

Red-team notes and resolutions:

- Concern: existing unit tests could be mistaken for a replay harness.
  Resolution: this milestone adds a separate CTest executable that reads
  committed replay files and committed golden hash files from disk.
- Concern: hard-coded replay input in C would not satisfy the design's
  committed replay-script requirement. Resolution: the harness parses
  `tests/replays/*.replay` files using the documented `frame pad_mask` format.
- Concern: checking only the last frame could miss a mid-replay render or state
  regression. Resolution: goldens include both final hashes and aggregate
  per-frame state/render hashes.
- Concern: stale goldens could be updated accidentally without reviewing the
  input script. Resolution: artifact validation guards the replay script,
  golden, harness target, and CTest registration.
- Concern: replay support could accidentally depend on generated PS1 assets.
  Resolution: the first replay uses the no-level tiny scene so it runs in the
  host harness without asset-build ordering dependencies.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- `tests/replays/no_level_jump.replay` is a committed, sequential 62-frame
  `frame pad_mask` script that documents the pad-mask format.
- `tests/goldens/no_level_jump.golden` is committed with frame count, final
  state/render hashes, and aggregate per-frame state/render hashes.
- `p3_replay_tests` parses replay and golden files from disk instead of
  hard-coding input in C.
- CTest now runs `p3_replay_tests` as part of `./scripts/run-host-tests.sh`.
- The replay harness aggregates per-frame state and render hashes so
  mid-replay behavior changes fail even when the final frame matches.
- The first replay uses the no-level tiny scene to avoid generated asset build
  ordering dependencies.
- Artifact validation guards the replay script, golden file, harness target,
  replay parser hashes, and CTest registration.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.

## Milestone 57: Saved Progress Continue Shell

Goal: make the saved progress metadata visible and useful in the runtime shell
without pretending the engine has multi-level campaign routing yet.

Steps:

| Step | Artifact | Verification | Commit |
| --- | --- | --- | --- |
| 57.1 | Milestone plan and red-team notes | Reviewable doc commit | `docs: plan saved progress continue shell` |
| 57.2 | Main Menu gains a `CONTINUE` action and progress status rows | Host tests cover continue routing, progress preservation, menu navigation, and render text | `core: surface saved progress in shell` |
| 57.3 | Artifact validation guards the continue/progress shell contract | `./scripts/validate-artifacts.sh` | `scripts: validate saved progress shell` |
| 57.4 | Full headless validation evidence recorded | `./scripts/build-all.sh` | `docs: record saved progress continue shell` |

Red-team notes and resolutions:

- Concern: a Continue row could overclaim multi-level campaign support.
  Resolution: this slice keeps gameplay routed to the primary level slot only
  and labels progress as `L01`; no level select, multiple bundles, or level
  unlock routing is added.
- Concern: Continue could silently perform memory-card IO or autosave.
  Resolution: Continue consumes the already loaded in-memory save data and
  starts gameplay through the existing `start_gameplay` path; explicit card
  Save/Load remains in the Save/Load menu and run-complete/pause actions.
- Concern: adding a menu row could break existing navigation expectations.
  Resolution: host tests cover Start, Continue, Load, Scores, Options routing
  and wrap behavior after the enum expansion.
- Concern: progress rendering could expose invalid saved level slots from
  old/dev saves. Resolution: this single-level slice clamps displayed and
  resumed progress to the primary level slot.
- Concern: attract mode could start using player progress.
  Resolution: attract continues to step only its deterministic demo game and
  does not route through the Continue action.
- Concern: emulator proof would conflict with the Johnny long-run test.
  Resolution: verification remains host/Docker/headless only; DuckStation is
  not launched.

Implemented runtime behavior:

- Main Menu now includes `CONTINUE L01` between Start and Load.
- Continue starts gameplay through the existing start path, preserving saved
  progress metadata and performing no memory-card load or save.
- Continue clamps this single-level slice to primary slot `L01`; no level
  select, multiple bundles, or unlock routing is added.
- Main Menu and Save/Load render compact progress rows showing `PROGRESS L01`
  and `CLEAR YES/NO`.
- Existing explicit memory-card actions remain in Save/Load, Run Complete, and
  Pause only.
- Host tests cover Continue routing, storage-call isolation, progress
  preservation, menu navigation after enum expansion, and clamped progress
  render rows.
- Artifact validation now guards the Continue enum, progress render helpers,
  Continue label, and focused shell progress tests.
- Full headless validation passed with host tests, Docker PS1 build, CD image
  generation, and artifact validation; DuckStation was not launched.
